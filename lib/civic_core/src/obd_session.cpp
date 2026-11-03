#include "civic/obd_session.h"

#include <cstring>

namespace civic {

namespace {
struct InitCmd {
  const char* cmd;
  bool long_timeout;
};
// Somente comandos de configuracao do adaptador (nada que escreva na ECU).
const InitCmd kInit[] = {
    {"ATZ", true},    // reset
    {"ATE0", false},  // sem eco
    {"ATL0", false},  // sem line feed
    {"ATS0", false},  // sem espacos
    {"ATH0", false},  // sem cabecalhos
    {"ATAT1", false}, // temporizacao adaptativa
    {"ATSP0", false}, // protocolo automatico
};
constexpr uint8_t kInitCount = sizeof(kInit) / sizeof(kInit[0]);
}  // namespace

ObdSession::ObdSession(IObdAdapter& adapter, VehicleStore& store, const SessionConfig& cfg)
    : adapter_(adapter), store_(store), cfg_(cfg) {}

void ObdSession::begin(uint32_t now_ms) {
  state_ = State::WaitReconnect;
  req_ = Req::None;
  ecu_ok_ = false;
  reconnect_.reset();
  rate_start_ms_ = now_ms;
  rate_count_ = 0;
  store_.update([](Snapshot& s) {
    s.discovered = false;
    s.paused = false;
  });
  setLink(LinkState::Disconnected, now_ms);
}

void ObdSession::setLink(LinkState l, uint32_t now_ms) {
  store_.update([&](Snapshot& s) {
    if (s.link != l) {
      s.link = l;
      s.link_since_ms = now_ms;
    }
  });
}

void ObdSession::countCompletion(uint32_t now_ms) {
  rate_count_++;
  (void)now_ms;
}

void ObdSession::service(uint32_t now_ms) {
  const bool want_pause = pause_req_.load();
  if (want_pause && state_ != State::Paused) {
    adapter_.disconnect();
    adapter_.release();
    req_ = Req::None;
    ecu_ok_ = false;
    invalidateReadings(false);
    setLink(LinkState::Disconnected, now_ms);
    store_.update([](Snapshot& s) {
      s.paused = true;
      s.next_attempt_in_ms = 0;
    });
    state_ = State::Paused;
    return;
  }
  if (!want_pause && state_ == State::Paused) {
    store_.update([](Snapshot& s) { s.paused = false; });
    reconnect_.reset();  // retoma tentando conectar de imediato
    state_ = State::WaitReconnect;
  }
  if (state_ == State::Paused) return;

  // taxa efetiva de consultas concluidas, atualizada a cada segundo
  if ((uint32_t)(now_ms - rate_start_ms_) >= 1000) {
    const float dt = (float)(uint32_t)(now_ms - rate_start_ms_) / 1000.0f;
    const float r = (float)rate_count_ / dt;
    store_.update([&](Snapshot& s) { s.queries_per_s = r; });
    rate_start_ms_ = now_ms;
    rate_count_ = 0;
  }

  switch (state_) {
    case State::WaitReconnect: {
      const uint32_t rem = reconnect_.remainingMs(now_ms);
      store_.update([&](Snapshot& s) { s.next_attempt_in_ms = rem; });
      if (reconnect_.due(now_ms)) {
        reconnect_.noteAttempt();
        store_.update([&](Snapshot& s) {
          s.connect_attempts++;
          s.next_attempt_in_ms = 0;
        });
        setLink(LinkState::Connecting, now_ms);
        state_ = State::BtConnecting;
        adapter_.connect(now_ms);
      }
      break;
    }
    case State::BtConnecting: {
      const AdapterLink l = adapter_.link();
      if (l == AdapterLink::Connected) {
        state_ = State::Init;
        init_step_ = 0;
        init_retries_ = 0;
        timeout_streak_ = 0;
        startInit(now_ms);
      } else if (l == AdapterLink::Disconnected) {
        connectFailed(now_ms);
      }
      break;
    }
    default: {
      if (adapter_.link() != AdapterLink::Connected) {
        linkLost(now_ms);
        break;
      }
      if (req_ != Req::None) {
        const ReqState rs = adapter_.poll(now_ms);
        if (rs == ReqState::Pending) break;
        if (rs == ReqState::Done) {
          handleDone(now_ms);
        } else {
          handleTimeout(rs, now_ms);
        }
        break;
      }
      if (state_ == State::Init) {
        startInit(now_ms);
      } else if (state_ == State::Discover) {
        startDiscover(now_ms);
      } else {
        scheduleNext(now_ms);
      }
      break;
    }
  }
}

bool ObdSession::send(const char* cmd, uint32_t timeout_ms, uint32_t now_ms) {
  return adapter_.start(cmd, timeout_ms, now_ms);
}

void ObdSession::startInit(uint32_t now_ms) {
  if (init_step_ >= kInitCount) {
    state_ = State::Discover;
    discover_base_ = 0;
    for (int i = 0; i < 3; ++i) {
      have_bitmap_[i] = false;
      bitmap_[i] = 0;
    }
    setLink(LinkState::AdapterOnly, now_ms);
    startDiscover(now_ms);
    return;
  }
  const InitCmd& c = kInit[init_step_];
  if (send(c.cmd, c.long_timeout ? cfg_.reset_timeout_ms : cfg_.at_timeout_ms, now_ms)) req_ = Req::Init;
}

void ObdSession::startDiscover(uint32_t now_ms) {
  char q[8];
  formatQuery(q, sizeof q, discover_base_, cfg_.response_count);
  if (send(q, discover_base_ == 0 ? cfg_.discover_timeout_ms : cfg_.query_timeout_ms * 2, now_ms)) req_ = Req::Discover;
}

void ObdSession::scheduleNext(uint32_t now_ms) {
  if (!ecu_ok_ && (int32_t)(now_ms - next_discover_ms_) >= 0) {
    state_ = State::Discover;
    discover_base_ = 0;
    for (int i = 0; i < 3; ++i) have_bitmap_[i] = false;
    startDiscover(now_ms);
    return;
  }
  sched_.setWantedMask(wanted_.load());
  Param p;
  if (!sched_.next(now_ms, ecu_ok_, p)) return;
  const ParamInfo& info = paramInfo(p);
  char q[8];
  if (info.source == Source::Adapter) {
    strcpy(q, "ATRV");
  } else {
    formatQuery(q, sizeof q, info.pid, cfg_.response_count);
  }
  if (send(q, cfg_.query_timeout_ms, now_ms)) {
    req_ = Req::Query;
    req_param_ = p;
  }
}

void ObdSession::handleDone(uint32_t now_ms) {
  timeout_streak_ = 0;
  countCompletion(now_ms);
  const Req kind = req_;
  req_ = Req::None;
  switch (kind) {
    case Req::Init:
      init_step_++;
      init_retries_ = 0;
      break;
    case Req::Discover:
      handleDiscover(now_ms);
      break;
    case Req::Query:
      handleQuery(now_ms);
      break;
    default:
      break;
  }
}

void ObdSession::handleTimeout(ReqState rs, uint32_t now_ms) {
  countCompletion(now_ms);
  const Req kind = req_;
  req_ = Req::None;
  const bool timeout = (rs == ReqState::Timeout);
  if (timeout) timeout_streak_++;
  store_.update([&](Snapshot& s) {
    s.queries_total++;
    s.queries_failed++;
    if (timeout) s.timeouts++;
  });

  if (timeout_streak_ >= cfg_.adapter_dead_timeouts) {
    // varios timeouts seguidos de qualquer comando: enlace meio-aberto ou adaptador travado
    adapter_.disconnect();
    linkLost(now_ms);
    return;
  }
  switch (kind) {
    case Req::Init:
      if (++init_retries_ > 2) {
        adapter_.disconnect();
        linkLost(now_ms);
      }
      break;
    case Req::Discover:
      discoveryFailed(now_ms);
      break;
    case Req::Query:
      queryFailed(req_param_, ParseStatus::Invalid, now_ms);
      break;
    default:
      break;
  }
}

void ObdSession::handleDiscover(uint32_t now_ms) {
  uint32_t bm = 0;
  const ParseStatus st = parseSupportedBitmap(adapter_.text(), discover_base_, bm);
  store_.update([&](Snapshot& s) {
    s.queries_total++;
    if (st == ParseStatus::Ok) s.queries_ok++; else s.queries_failed++;
    s.last_status = (uint8_t)st;
  });
  if (st == ParseStatus::Ok) {
    const int slot = discover_base_ / 0x20;
    bitmap_[slot] = bm;
    have_bitmap_[slot] = true;
    // O bit do proprio PID base+0x20 indica que existe o proximo bloco.
    if (discover_base_ < 0x40 && bitmapSupports(bm, discover_base_, (uint8_t)(discover_base_ + 0x20))) {
      discover_base_ = (uint8_t)(discover_base_ + 0x20);
      return;  // proxima consulta de bloco
    }
    finishDiscovery(now_ms);
    return;
  }
  if (discover_base_ > 0 && st == ParseStatus::NoData) {
    finishDiscovery(now_ms);  // a ECU respondeu que nao tem esse bloco
    return;
  }
  discoveryFailed(now_ms);
}

void ObdSession::finishDiscovery(uint32_t now_ms) {
  sched_.clearSupport();
  bool sup[kParamCount];
  for (int i = 0; i < kParamCount; ++i) {
    const ParamInfo& info = paramInfo(i);
    sup[i] = false;
    if (info.source != Source::Ecu) continue;
    const uint8_t base = (uint8_t)((info.pid - 1) & 0xE0);
    const int slot = base / 0x20;
    sup[i] = have_bitmap_[slot] && bitmapSupports(bitmap_[slot], base, info.pid);
    sched_.setSupported(static_cast<Param>(i), sup[i] && info.queried);
  }
  store_.update([&](Snapshot& s) {
    for (int i = 0; i < kParamCount; ++i) {
      if (paramInfo(i).source == Source::Ecu) s.readings[i].unsupported = !sup[i];
    }
  });
  sched_.reset();
  ecu_ok_ = true;
  ecu_fail_streak_ = 0;
  last_ecu_ok_ms_ = now_ms;
  state_ = State::Running;
  store_.update([](Snapshot& s) { s.discovered = true; });
  setLink(LinkState::EcuOk, now_ms);
}

void ObdSession::discoveryFailed(uint32_t now_ms) {
  // Adaptador responde, mas a ECU nao: segue consultando so o AT RV e tenta de novo depois.
  ecu_ok_ = false;
  next_discover_ms_ = now_ms + cfg_.rediscover_interval_ms;
  state_ = State::Running;
  invalidateReadings(true);
  setLink(LinkState::AdapterOnly, now_ms);
}

void ObdSession::handleQuery(uint32_t now_ms) {
  const Param p = req_param_;
  const ParamInfo& info = paramInfo(p);
  const uint32_t lat = adapter_.latencyMs();
  const char* text = adapter_.text();

  if (info.source == Source::Adapter) {
    float v;
    const bool ok = parseAtrv(text, v);
    store_.update([&](Snapshot& s) {
      s.queries_total++;
      s.adapter_latency.add(lat);
      Reading& r = s.readings[(int)p];
      if (ok) {
        r.addSample(v, now_ms, (uint16_t)lat);
        s.queries_ok++;
      } else {
        r.errors++;
        s.queries_failed++;
      }
    });
    sched_.report(p, ok, now_ms);
    return;
  }

  const PidResponse pr = parsePidResponse(text, info.pid, info.data_bytes);
  float v = 0, v2 = 0;
  bool has2 = false;
  const bool ok = pr.status == ParseStatus::Ok && decodeParam(p, pr.data, pr.len, v, v2, has2);
  if (ok) {
    store_.update([&](Snapshot& s) {
      s.queries_total++;
      s.queries_ok++;
      s.last_status = (uint8_t)ParseStatus::Ok;
      s.ecu_latency.add(lat);
      s.readings[(int)p].addSample(v, now_ms, (uint16_t)lat);
      if (has2 && p == Param::LambdaWide) s.readings[(int)Param::LambdaWideVolt].addSample(v2, now_ms, (uint16_t)lat);
    });
    sched_.report(p, true, now_ms);
    ecu_fail_streak_ = 0;
    last_ecu_ok_ms_ = now_ms;
  } else {
    store_.update([&](Snapshot& s) {
      s.queries_total++;
      s.queries_failed++;
      s.ecu_latency.add(lat);
    });
    queryFailed(p, pr.status == ParseStatus::Ok ? ParseStatus::Invalid : pr.status, now_ms);
  }
}

void ObdSession::queryFailed(Param p, ParseStatus st, uint32_t now_ms) {
  store_.update([&](Snapshot& s) {
    s.readings[(int)p].errors++;
    if (st != ParseStatus::Ok) s.last_status = (uint8_t)st;
    // queries_failed de timeouts ja foi contado em handleTimeout
  });
  sched_.report(p, false, now_ms);
  if (paramInfo(p).source == Source::Adapter) return;
  if (ecu_fail_streak_ < 250) ecu_fail_streak_++;
  const bool unable = (st == ParseStatus::UnableToConnect);
  if (unable || (ecu_fail_streak_ >= cfg_.ecu_lost_failures &&
                 (uint32_t)(now_ms - last_ecu_ok_ms_) >= cfg_.ecu_lost_after_ms)) {
    ecuLost(now_ms);
  }
}

void ObdSession::ecuLost(uint32_t now_ms) {
  ecu_ok_ = false;
  next_discover_ms_ = now_ms + cfg_.rediscover_interval_ms;
  invalidateReadings(true);
  setLink(LinkState::AdapterOnly, now_ms);
}

void ObdSession::invalidateReadings(bool ecu_only) {
  store_.update([&](Snapshot& s) {
    for (int i = 0; i < kParamCount; ++i) {
      if (ecu_only && paramInfo(i).source != Source::Ecu) continue;
      s.readings[i].invalidated = true;  // nunca parecer atual apos perda de comunicacao
    }
  });
}

void ObdSession::linkLost(uint32_t now_ms) {
  req_ = Req::None;
  ecu_ok_ = false;
  invalidateReadings(false);
  setLink(LinkState::Disconnected, now_ms);
  reconnect_.reset();
  reconnect_.onFailure(now_ms);  // espera um intervalo antes de tentar de novo
  state_ = State::WaitReconnect;
}

void ObdSession::connectFailed(uint32_t now_ms) {
  req_ = Req::None;
  setLink(LinkState::Disconnected, now_ms);
  reconnect_.onFailure(now_ms);
  state_ = State::WaitReconnect;
}

void ObdSession::requestReconnect(uint32_t now_ms) {
  adapter_.disconnect();
  req_ = Req::None;
  ecu_ok_ = false;
  invalidateReadings(false);
  setLink(LinkState::Disconnected, now_ms);
  reconnect_.reset();  // tenta imediatamente
  state_ = State::WaitReconnect;
}

}  // namespace civic

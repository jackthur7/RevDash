#include "civic/poll_scheduler.h"

namespace civic {

namespace {
constexpr uint32_t kMaxBackoffMs = 10000;
}

PollScheduler::PollScheduler() {
  clearSupport();
  reset();
}

void PollScheduler::reset() {
  for (int i = 0; i < kParamCount; ++i) {
    last_query_ms_[i] = 0;
    queried_once_[i] = false;
    fail_[i] = 0;
  }
  last_was_rpm_ = false;
}

void PollScheduler::clearSupport() {
  for (int i = 0; i < kParamCount; ++i) supported_[i] = false;
  supported_[idx(Param::AdapterVoltage)] = true;  // AT RV nao depende da ECU
}

void PollScheduler::setSupported(Param p, bool s) { supported_[idx(p)] = s; }

bool PollScheduler::eligible(Param p, bool include_ecu) const {
  const ParamInfo& info = paramInfo(p);
  if (!info.queried || !supported_[idx(p)]) return false;
  if (((wanted_ >> idx(p)) & 1ull) == 0) return false;
  if (info.source == Source::Ecu && !include_ecu) return false;
  return true;
}

uint32_t PollScheduler::effectivePeriod(Param p) const {
  const uint32_t base = paramInfo(p).period_ms;
  const uint8_t f = fail_[idx(p)];
  if (f < 3) return base;  // ate 2 falhas seguidas: sem recuo
  const uint32_t factor = 1u << (f > 6 ? 3 : (f - 2));  // 2,4,8
  const uint32_t period = (base ? base : 500) * factor;
  return period > kMaxBackoffMs ? kMaxBackoffMs : period;
}

bool PollScheduler::next(uint32_t now_ms, bool include_ecu, Param& out) {
  const bool rpm_ok = eligible(Param::Rpm, include_ecu);

  // RPM tem prioridade: depois de qualquer outra consulta, volta ao RPM.
  if (rpm_ok && !last_was_rpm_) {
    out = Param::Rpm;
    return true;
  }

  // Entre os demais, o mais atrasado (maior excesso sobre o prazo).
  bool found = false;
  int64_t best_late = 0;
  Param best = Param::Rpm;
  for (int i = 0; i < kParamCount; ++i) {
    const Param p = static_cast<Param>(i);
    if (p == Param::Rpm || !eligible(p, include_ecu)) continue;
    int64_t late;
    if (!queried_once_[i]) {
      late = 1000000;  // nunca consultado: urgente
    } else {
      late = (int64_t)(uint32_t)(now_ms - last_query_ms_[i]) - (int64_t)effectivePeriod(p);
    }
    if (late >= 0 && (!found || late > best_late)) {
      found = true;
      best_late = late;
      best = p;
    }
  }
  if (found) {
    out = best;
    return true;
  }
  if (rpm_ok) {
    out = Param::Rpm;  // nada vencido: continua insistindo no RPM
    return true;
  }
  return false;
}

void PollScheduler::report(Param p, bool ok, uint32_t now_ms) {
  const int i = idx(p);
  last_query_ms_[i] = now_ms;
  queried_once_[i] = true;
  if (ok) {
    fail_[i] = 0;
  } else if (fail_[i] < 250) {
    fail_[i]++;
  }
  last_was_rpm_ = (p == Param::Rpm);
}

}  // namespace civic

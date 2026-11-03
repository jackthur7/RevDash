#include "civic/sim_adapter.h"

#include "civic/params.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace civic {

namespace {

constexpr float kTwoPi = 6.2831853f;

struct ScenarioInfo {
  Scenario id;
  const char* key;
  const char* name;
};
const ScenarioInfo kScenarios[] = {
    {Scenario::Drive, "drive", "Ciclo de uso"},
    {Scenario::Idle, "idle", "Marcha lenta"},
    {Scenario::Sweep, "sweep", "Sobe e desce"},
    {Scenario::OscShift, "osc-shift", "Oscila no limite de troca"},
    {Scenario::OscFrames, "osc-frames", "Oscila nas fronteiras dos quadros"},
    {Scenario::RpmZero, "rpm-zero", "RPM válido = 0"},
    {Scenario::EcuDropout, "ecu-dropout", "ECU sem dados (dado antigo)"},
    {Scenario::AdapterStall, "adapter-stall", "Adaptador sem resposta (timeout)"},
    {Scenario::AdapterNoEcu, "adapter-no-ecu", "Adaptador sem ECU"},
    {Scenario::Reconnect, "reconnect", "Queda e retorno do Bluetooth"},
    {Scenario::Unsupported, "unsupported", "Parâmetros não suportados"},
    {Scenario::AllParams, "all-params", "Todos os parâmetros (lambda)"},
};

// Interpolacao linear de uma tabela (t_ms, rpm) com periodo.
float table(const float (*pts)[2], int n, float t_ms) {
  const float period = pts[n - 1][0];
  float t = std::fmod(t_ms, period);
  for (int i = 1; i < n; ++i) {
    if (t <= pts[i][0]) {
      const float f = (t - pts[i - 1][0]) / (pts[i][0] - pts[i - 1][0]);
      return pts[i - 1][1] + f * (pts[i][1] - pts[i - 1][1]);
    }
  }
  return pts[n - 1][1];
}

float driveRpm(float t) {
  static const float pts[][2] = {{0, 850},     {3000, 860},   {9000, 3500},  {13000, 3600}, {17000, 5800},
                                 {19000, 5900}, {21000, 2500}, {24000, 850}};
  return table(pts, 8, t) + 12.0f * std::sin(t / 90.0f);
}

}  // namespace

const char* scenarioName(Scenario s) { return kScenarios[(int)s].name; }
const char* scenarioKey(Scenario s) { return kScenarios[(int)s].key; }
bool scenarioFromKey(const char* key, Scenario& out) {
  for (const auto& e : kScenarios) {
    if (strcmp(e.key, key) == 0) {
      out = e.id;
      return true;
    }
  }
  return false;
}

SimAdapter::SimAdapter() {}

void SimAdapter::setScenario(Scenario s, uint32_t now_ms) {
  scenario_ = s;
  t0_ = now_ms;
  // O adaptador volta a ser conectado do zero no novo cenario (simula religar o conjunto).
  pending_ = false;
  if (link_ == AdapterLink::Connected) link_ = AdapterLink::Disconnected;
  connecting_ = false;
}

void SimAdapter::setOscillationTargets(const uint16_t* b, uint8_t n, uint16_t shift_rpm) {
  n_bounds_ = n > 16 ? 16 : n;
  for (uint8_t i = 0; i < n_bounds_; ++i) bounds_[i] = b[i];
  shift_rpm_ = shift_rpm;
}

SimAdapter::Physical SimAdapter::physicalAt(uint32_t now_ms) const {
  Physical p;
  const float t = (float)scenarioTime(now_ms);
  switch (scenario_) {
    case Scenario::Idle:
      p.rpm = 850.0f + 25.0f * std::sin(t / 400.0f) + 10.0f * std::sin(t / 130.0f);
      break;
    case Scenario::Sweep: {
      static const float pts[][2] = {{0, 800}, {7000, 6800}, {14000, 800}};
      p.rpm = table(pts, 3, t);
      break;
    }
    case Scenario::OscShift:
      p.rpm = (float)shift_rpm_ + 150.0f * std::sin(kTwoPi * t / 1600.0f);
      break;
    case Scenario::OscFrames: {
      const uint8_t n = n_bounds_ ? n_bounds_ : 1;
      const uint8_t k = (uint8_t)((uint32_t)(t / 5000.0f) % n);
      const float center = n_bounds_ ? (float)bounds_[k] : 3000.0f;
      p.rpm = center + 80.0f * std::sin(kTwoPi * t / 1200.0f);
      break;
    }
    case Scenario::RpmZero:
      p.rpm = 0.0f;
      break;
    default:
      p.rpm = driveRpm(t);
      break;
  }
  if (p.rpm < 0) p.rpm = 0;

  const bool running = p.rpm > 0.5f;
  p.coolant = scenario_ == Scenario::RpmZero ? 28.0f : std::fmin(92.0f, 70.0f + t / 3000.0f);
  p.ecu_v = running ? 13.9f + 0.1f * std::sin(t / 900.0f) : 12.4f;
  p.adapter_v = p.ecu_v - 0.2f;  // valor deliberadamente diferente: sao medicoes distintas
  p.speed = running && scenario_ != Scenario::Idle ? p.rpm / 60.0f : 0.0f;
  p.iat = 33.0f;
  p.map = 30.0f + p.rpm / 90.0f;
  p.stft = 3.0f * std::sin(t / 1100.0f);
  p.ltft = -1.5f;
  p.lambda = 1.0f + 0.03f * std::sin(t / 700.0f);
  p.wb_v = 1.5f + 0.1f * std::sin(t / 700.0f);
  p.cmd_eq = 1.0f;
  p.narrow_v = 0.45f + 0.4f * std::sin(t / 300.0f);

  switch (scenario_) {
    case Scenario::EcuDropout:
      if (t >= 5000 && t < 14000) p.ecu = Physical::Ecu::NoData;
      break;
    case Scenario::AdapterStall:
      p.adapter_silent = (t >= 5000 && t < 12000);
      break;
    case Scenario::AdapterNoEcu:
      p.ecu = Physical::Ecu::Unable;
      break;
    case Scenario::Reconnect:
      p.bt_up = !(t >= 6000 && t < 14000);
      break;
    default:
      break;
  }
  return p;
}

bool SimAdapter::pidSupported(uint8_t pid) const {
  switch (pid) {
    case 0x05: case 0x06: case 0x07: case 0x0C: case 0x0D: case 0x42:
      return true;
    case 0x0B: case 0x0F: case 0x44:
      return scenario_ != Scenario::Unsupported;
    case 0x04: case 0x11: case 0x33: case 0x46:  // outros PIDs comuns (somente no perfil simulado)
      return scenario_ != Scenario::Unsupported;
    case 0x14: case 0x24: case 0x0A: case 0x0E: case 0x10: case 0x1F: case 0x2C: case 0x2F: case 0x3C: case 0x43:
    case 0x45: case 0x49: case 0x4A: case 0x4C: case 0x52: case 0x5A: case 0x5C: case 0x5E:
      return scenario_ == Scenario::AllParams;  // lambda/sondas e demais so no cenario completo
    default:
      return false;
  }
}

void SimAdapter::tick(uint32_t now_ms) {
  if (connecting_ && (int32_t)(now_ms - connect_done_ms_) >= 0) {
    connecting_ = false;
    link_ = connect_will_succeed_ ? AdapterLink::Connected : AdapterLink::Disconnected;
  }
  if (link_ == AdapterLink::Connected && !physicalAt(now_ms).bt_up) {
    link_ = AdapterLink::Disconnected;  // queda do enlace
    pending_ = false;
  }
}

void SimAdapter::connect(uint32_t now_ms) {
  if (link_ == AdapterLink::Connected || connecting_) return;
  connecting_ = true;
  link_ = AdapterLink::Connecting;
  connect_done_ms_ = now_ms + 600;
  connect_will_succeed_ = physicalAt(now_ms).bt_up;
}

void SimAdapter::disconnect() {
  link_ = AdapterLink::Disconnected;
  connecting_ = false;
  pending_ = false;
}

bool SimAdapter::start(const char* cmd, uint32_t timeout_ms, uint32_t now_ms) {
  if (link_ != AdapterLink::Connected || pending_) return false;
  strncpy(cmd_, cmd, sizeof cmd_ - 1);
  cmd_[sizeof cmd_ - 1] = '\0';
  pending_ = true;
  start_ms_ = now_ms;
  timeout_ms_ = timeout_ms;
  const Physical ph = physicalAt(now_ms);
  silent_ = ph.adapter_silent;
  uint32_t lat;
  if (strcmp(cmd_, "ATZ") == 0) {
    lat = 450;
  } else if (strncmp(cmd_, "AT", 2) == 0) {
    lat = 30;
  } else if (strncmp(cmd_, "0100", 4) == 0) {
    lat = ph.ecu == Physical::Ecu::Unable ? 1500 : 150;
  } else if (ph.ecu == Physical::Ecu::NoData) {
    lat = 200;  // o ELM327 espera o tempo limite do barramento antes de dizer NO DATA
  } else {
    lat = 45 + (cmd_count_ % 4) * 5;
  }
  cmd_count_++;
  ready_ms_ = now_ms + lat;
  return true;
}

ReqState SimAdapter::poll(uint32_t now_ms) {
  if (!pending_) return ReqState::Done;
  const uint32_t waited = now_ms - start_ms_;
  if (!silent_ && (int32_t)(now_ms - ready_ms_) >= 0 && ready_ms_ - start_ms_ <= timeout_ms_) {
    formatResponse(cmd_, now_ms);
    latency_ = waited;
    pending_ = false;
    return ReqState::Done;
  }
  if (waited >= timeout_ms_) {
    pending_ = false;
    latency_ = waited;
    text_[0] = '\0';
    return ReqState::Timeout;
  }
  return ReqState::Pending;
}

namespace {
uint32_t blockBitmap(const SimAdapter& a, uint8_t base) {
  uint32_t bm = 0;
  for (int pid = base + 1; pid <= base + 0x20; ++pid) {
    if (a.pidSupported((uint8_t)pid)) bm |= 1u << (32 - (pid - base));
  }
  // bit do PID base+0x20: ha PIDs suportados nos blocos seguintes
  if (base < 0x40) {
    for (int pid = base + 0x21; pid <= 0x60; ++pid) {
      if (a.pidSupported((uint8_t)pid)) {
        bm |= 1u;
        break;
      }
    }
  }
  return bm;
}
}  // namespace

void SimAdapter::formatResponse(const char* cmd, uint32_t now_ms) {
  const Physical p = physicalAt(now_ms);
  text_[0] = '\0';
  if (strcmp(cmd, "ATZ") == 0) {
    snprintf(text_, sizeof text_, "ELM327V1.5");
    return;
  }
  if (strcmp(cmd, "ATRV") == 0) {
    snprintf(text_, sizeof text_, "%.1fV", p.adapter_v);
    return;
  }
  if (strncmp(cmd, "AT", 2) == 0) {
    snprintf(text_, sizeof text_, "OK");
    return;
  }
  if (strncmp(cmd, "01", 2) != 0 || strlen(cmd) < 4) return;  // desconhecido: resposta vazia
  const char hexpid[3] = {cmd[2], cmd[3], '\0'};
  const uint8_t pid = (uint8_t)strtoul(hexpid, nullptr, 16);

  if (p.ecu == Physical::Ecu::Unable) {
    snprintf(text_, sizeof text_, "UNABLETOCONNECT");
    return;
  }
  if (p.ecu == Physical::Ecu::NoData) {
    snprintf(text_, sizeof text_, "NODATA");
    return;
  }
  if (pid == 0x00 || pid == 0x20 || pid == 0x40 || pid == 0x60) {
    snprintf(text_, sizeof text_, "41%02X%08X", pid, (unsigned)blockBitmap(*this, pid));
    return;
  }
  if (!pidSupported(pid)) {
    snprintf(text_, sizeof text_, "NODATA");
    return;
  }
  // Itens do catalogo com formula linear: codifica o valor fisico simulado nos bytes brutos.
  for (int i = 0; i < kParamCount; ++i) {
    const ParamInfo& pi = paramInfo(i);
    if (pi.source != Source::Ecu || pi.pid != pid || !pi.queried) continue;
    const float t_s = (float)scenarioTime(now_ms) / 1000.0f;
    uint8_t data[4] = {0, 0, 0, 0};
    if (static_cast<Param>(i) == Param::LambdaWide) {
      const unsigned a = (unsigned)(p.lambda / paramInfo(Param::LambdaWide).scale + 0.5f);
      const unsigned b = (unsigned)(p.wb_v / paramInfo(Param::LambdaWideVolt).scale + 0.5f);
      data[0] = (uint8_t)(a >> 8); data[1] = (uint8_t)a; data[2] = (uint8_t)(b >> 8); data[3] = (uint8_t)b;
    } else {
      float v;
      switch (static_cast<Param>(i)) {
        case Param::Rpm: v = p.rpm; break;
        case Param::Coolant: v = p.coolant; break;
        case Param::EcuVoltage: v = p.ecu_v; break;
        case Param::Speed: v = p.speed; break;
        case Param::IntakeAir: v = p.iat; break;
        case Param::Map: v = p.map; break;
        case Param::FuelTrimShort: v = p.stft; break;
        case Param::FuelTrimLong: v = p.ltft; break;
        case Param::CmdEquivRatio: v = p.cmd_eq; break;
        case Param::NarrowVolt: v = p.narrow_v; break;
        case Param::EngineLoad: v = 15.0f + p.rpm / 100.0f; break;
        case Param::Throttle: v = 12.0f + p.rpm / 120.0f; break;
        case Param::Baro: v = 93.0f; break;
        case Param::AmbientTemp: v = 26.0f; break;
        case Param::RunTime: v = t_s; break;
        default: v = 0.5f * (pi.typ_min + pi.typ_max) + 0.1f * (pi.typ_max - pi.typ_min) * std::sin(t_s / 2.0f); break;
      }
      float raw = (v - pi.offset) / pi.scale + 0.5f;
      if (raw < 0) raw = 0;
      if (pi.val_bytes == 2) {
        const unsigned r = raw > 65535.0f ? 65535u : (unsigned)raw;
        data[0] = (uint8_t)(r >> 8);
        data[1] = (uint8_t)r;
      } else {
        data[0] = (uint8_t)(raw > 255.0f ? 255 : (unsigned)raw);
        if (pi.data_bytes > 1) data[1] = 0xFF;  // ex.: 0x14, byte B sem uso
      }
    }
    int n = snprintf(text_, sizeof text_, "41%02X", pid);
    for (int k = 0; k < pi.data_bytes && k < 4; ++k) n += snprintf(text_ + n, sizeof text_ - (size_t)n, "%02X", data[k]);
    return;
  }
  snprintf(text_, sizeof text_, "NODATA");
}

}  // namespace civic

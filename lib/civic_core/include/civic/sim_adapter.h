#pragma once
// Emulador do ELM327 + veiculo simulado, em nivel de texto (mesmo contrato do transporte real).
// Usado pelo simulador desktop, pelo firmware DEMO e pelos testes. NAO testa Bluetooth,
// ELM327 real nem ECU real: apenas a logica do painel diante de respostas plausiveis.
#include <cstdint>

#include "civic/obd_adapter.h"

namespace civic {

enum class Scenario : uint8_t {
  Drive = 0,     // marcha lenta, aceleracao e retorno em ciclo (padrao do DEMO)
  Idle,          // marcha lenta estavel
  Sweep,         // sobe e desce de RPM
  OscShift,      // oscila em torno do limite do shift light (teste de histerese)
  OscFrames,     // oscila em torno de cada fronteira de quadro da animacao
  RpmZero,       // RPM valido igual a zero (motor desligado, ECU respondendo)
  EcuDropout,    // ECU para de responder (NO DATA) por alguns segundos: dado antigo
  AdapterStall,  // adaptador para de responder (timeouts) e volta
  AdapterNoEcu,  // adaptador conectado, ECU sem resposta (UNABLE TO CONNECT)
  Reconnect,     // enlace Bluetooth cai e volta
  Unsupported,   // ECU nao suporta MAP nem outros parametros
  AllParams,     // ECU suporta tambem lambda wideband e sonda estreita
  Count
};

const char* scenarioName(Scenario s);
const char* scenarioKey(Scenario s);                 // identificador curto para a linha de comando
bool scenarioFromKey(const char* key, Scenario& out);

class SimAdapter : public IObdAdapter {
 public:
  SimAdapter();

  void setScenario(Scenario s, uint32_t now_ms);
  Scenario scenario() const { return scenario_; }
  // Fronteiras (rpm) usadas por OscFrames e centro de OscShift.
  void setOscillationTargets(const uint16_t* frame_bounds, uint8_t n, uint16_t shift_rpm);
  // Avanca o relogio simulado (enlace). Chamar antes de session.service().
  void tick(uint32_t now_ms);

  // IObdAdapter
  void connect(uint32_t now_ms) override;
  void disconnect() override;
  AdapterLink link() override { return link_; }
  bool start(const char* cmd, uint32_t timeout_ms, uint32_t now_ms) override;
  ReqState poll(uint32_t now_ms) override;
  const char* text() const override { return text_; }
  uint32_t latencyMs() const override { return latency_; }

  // Estado "fisico" simulado em t (ms desde o inicio do cenario); exposto para testes.
  struct Physical {
    float rpm = 0, coolant = 20, ecu_v = 13.9f, adapter_v = 13.7f, speed = 0, iat = 30, map = 35;
    float stft = 0, ltft = 0, lambda = 1.0f, wb_v = 1.5f, cmd_eq = 1.0f, narrow_v = 0.45f;
    bool bt_up = true;
    enum class Ecu : uint8_t { Normal, NoData, Unable } ecu = Ecu::Normal;
    bool adapter_silent = false;
  };
  Physical physicalAt(uint32_t now_ms) const;
  bool pidSupported(uint8_t pid) const;

 private:
  void formatResponse(const char* cmd, uint32_t now_ms);
  uint32_t scenarioTime(uint32_t now_ms) const { return now_ms - t0_; }

  Scenario scenario_ = Scenario::Drive;
  uint32_t t0_ = 0;
  AdapterLink link_ = AdapterLink::Disconnected;
  bool connecting_ = false;
  uint32_t connect_done_ms_ = 0;
  bool connect_will_succeed_ = true;

  bool pending_ = false;
  bool done_ = false;
  bool silent_ = false;
  uint32_t start_ms_ = 0, ready_ms_ = 0, timeout_ms_ = 0;
  char cmd_[16] = {0};
  char text_[48] = {0};
  uint32_t latency_ = 0;
  uint32_t cmd_count_ = 0;

  uint16_t bounds_[16] = {0};
  uint8_t n_bounds_ = 0;
  uint16_t shift_rpm_ = 5000;
};

}  // namespace civic

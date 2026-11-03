#pragma once
// Estado compartilhado entre a aquisicao OBD (tarefa propria) e a interface.
// A aquisicao nunca depende da pagina aberta; a UI so le copias (snapshot).
#include <cstdint>
#include <cstring>
#include <mutex>

#include "civic/link_state.h"
#include "civic/params.h"
#include "civic/reading.h"

namespace civic {

struct LatencyStat {
  float ema_ms = 0.0f;
  uint32_t max_ms = 0;
  uint32_t last_ms = 0;
  uint32_t count = 0;
  void add(uint32_t ms) {
    last_ms = ms;
    if (ms > max_ms) max_ms = ms;
    ema_ms = count == 0 ? (float)ms : 0.9f * ema_ms + 0.1f * (float)ms;
    count++;
  }
};

struct Snapshot {
  LinkState link = LinkState::Disconnected;
  uint32_t link_since_ms = 0;
  Reading readings[kParamCount];
  bool simulated = false;        // DEMO/simulador: leituras vem do SimAdapter
  bool discovered = false;       // a descoberta de PIDs desta sessao ja foi concluida (disponibilidade verificada)
  bool paused = false;           // aquisicao OBD pausada de proposito (ex.: durante a personalizacao)
  uint32_t connect_attempts = 0;
  uint32_t next_attempt_in_ms = 0;
  uint32_t queries_total = 0;    // consultas concluidas (qualquer resultado)
  uint32_t queries_ok = 0;
  uint32_t queries_failed = 0;   // inclui timeouts
  uint32_t timeouts = 0;
  float queries_per_s = 0.0f;    // taxa efetiva de consultas concluidas
  LatencyStat ecu_latency;       // consulta de PID: ESP32 -> ELM327 -> ECU -> ESP32
  LatencyStat adapter_latency;   // AT RV: ESP32 <-> ELM327 apenas (sem ECU)
  uint8_t last_status = 0;       // ultimo ParseStatus de consulta ECU
  uint32_t now_ms = 0;           // instante em que o snapshot foi tirado (relogio do chamador)
};

class VehicleStore {
 public:
  // Altera o estado sob o mutex. 'fn' recebe Snapshot&.
  template <typename F>
  void update(F&& fn) {
    std::lock_guard<std::mutex> g(m_);
    fn(s_);
  }
  Snapshot snapshot(uint32_t now_ms) const {
    std::lock_guard<std::mutex> g(m_);
    Snapshot c = s_;
    c.now_ms = now_ms;
    return c;
  }

 private:
  mutable std::mutex m_;
  Snapshot s_;
};

}  // namespace civic

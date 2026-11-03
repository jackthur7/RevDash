#pragma once
// Estado da ligacao e politica de reconexao.
#include <cstdint>

namespace civic {

enum class LinkState : uint8_t {
  Disconnected,  // sem enlace Bluetooth com o adaptador
  Connecting,    // tentando conectar ao adaptador
  AdapterOnly,   // adaptador responde (AT), mas sem comunicacao valida com a ECU
  EcuOk,         // recebendo respostas validas da ECU
};

inline const char* linkStateName(LinkState s) {
  switch (s) {
    case LinkState::Disconnected: return "Desconectado";
    case LinkState::Connecting: return "Conectando";
    case LinkState::AdapterOnly: return "Adaptador sem ECU";
    case LinkState::EcuOk: return "ECU comunicando";
  }
  return "?";
}

// Intervalo entre tentativas de conexao: primeira imediata, depois 4 s, 8 s (a partir da 4a
// falha) e 15 s (a partir da 8a). Nunca tenta em laco apertado.
class ReconnectPolicy {
 public:
  void reset() {
    attempts_ = 0;
    failures_ = 0;
    next_ms_ = 0;
    armed_ = false;
  }
  void noteAttempt() { attempts_++; }
  void onFailure(uint32_t now_ms) {
    failures_++;
    next_ms_ = now_ms + intervalMs();
    armed_ = true;
  }
  bool due(uint32_t now_ms) const { return !armed_ || (int32_t)(now_ms - next_ms_) >= 0; }
  uint32_t remainingMs(uint32_t now_ms) const {
    if (!armed_ || (int32_t)(now_ms - next_ms_) >= 0) return 0;
    return next_ms_ - now_ms;
  }
  uint32_t attempts() const { return attempts_; }
  uint32_t intervalMs() const { return failures_ >= 8 ? 15000 : (failures_ >= 4 ? 8000 : 4000); }

 private:
  uint32_t attempts_ = 0;
  uint32_t failures_ = 0;
  uint32_t next_ms_ = 0;
  bool armed_ = false;
};

}  // namespace civic

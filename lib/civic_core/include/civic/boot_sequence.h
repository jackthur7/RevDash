#pragma once
// Apresentacao inicial (Honda + Gengar): dura 'duration_ms' ou termina com um toque.
// Executa uma unica vez por energizacao: reconexoes Bluetooth nunca a repetem.
#include <cstdint>

namespace civic {

class BootSequence {
 public:
  enum class State : uint8_t { NotStarted, Showing, Done };
  enum class EndReason : uint8_t { None, Timeout, Touch };

  explicit BootSequence(uint32_t duration_ms = 2500) : duration_(duration_ms) {}

  void start(uint32_t now_ms) {
    if (state_ != State::NotStarted) return;  // nunca repete
    state_ = State::Showing;
    t0_ = now_ms;
  }
  void update(uint32_t now_ms) {
    if (state_ == State::Showing && (uint32_t)(now_ms - t0_) >= duration_) finish(EndReason::Timeout);
  }
  // Toque em qualquer ponto. Retorna true se este toque encerrou a apresentacao
  // (o chamador deve consumi-lo, sem repassa-lo ao painel).
  bool onTouch() {
    if (state_ != State::Showing) return false;
    finish(EndReason::Touch);
    return true;
  }

  State state() const { return state_; }
  bool showing() const { return state_ == State::Showing; }
  bool done() const { return state_ == State::Done; }
  EndReason reason() const { return reason_; }
  uint32_t durationMs() const { return duration_; }

 private:
  void finish(EndReason r) {
    state_ = State::Done;
    reason_ = r;
  }
  uint32_t duration_;
  uint32_t t0_ = 0;
  State state_ = State::NotStarted;
  EndReason reason_ = EndReason::None;
};

}  // namespace civic

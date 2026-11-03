#pragma once
// Shift light: avisa quando o RPM atinge o limite configurado, com histerese.
// Desativado se o aviso estiver desligado ou se o RPM for invalido/antigo.
#include <cstdint>

namespace civic {

struct ShiftParams {
  bool enabled = true;
  uint16_t shift_rpm = 5000;
  uint16_t hysteresis_rpm = 200;  // o aviso so apaga abaixo de shift_rpm - hysteresis_rpm
};

struct ShiftResult {
  bool active = false;      // aviso aceso
  bool suppressed = false;  // desativado por configuracao ou por RPM invalido/antigo
};

class ShiftLight {
 public:
  ShiftResult update(const ShiftParams& p, bool rpm_valid, float rpm) {
    ShiftResult r;
    if (!p.enabled || !rpm_valid) {
      active_ = false;
      r.suppressed = true;
      return r;
    }
    const float off_below = (float)p.shift_rpm - (float)p.hysteresis_rpm;
    if (!active_) {
      if (rpm >= (float)p.shift_rpm) active_ = true;
    } else if (rpm < off_below) {
      active_ = false;
    }
    r.active = active_;
    return r;
  }
  bool active() const { return active_; }

 private:
  bool active_ = false;
};

// Fracao [0,1] da barra de RPM para uma escala 0..bar_max_rpm.
inline float rpmBarFraction(float rpm, float bar_max_rpm) {
  if (bar_max_rpm <= 0.0f || rpm <= 0.0f) return 0.0f;
  const float f = rpm / bar_max_rpm;
  return f > 1.0f ? 1.0f : f;
}

}  // namespace civic

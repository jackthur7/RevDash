#include "civic/settings.h"

namespace civic {

void sanitize(Settings& s) {
  if (s.shift_rpm < kShiftRpmMin) s.shift_rpm = kShiftRpmMin;
  if (s.shift_rpm > kShiftRpmMax) s.shift_rpm = kShiftRpmMax;
  s.shift_rpm = (uint16_t)(((s.shift_rpm + kShiftRpmStep / 2) / kShiftRpmStep) * kShiftRpmStep);
  if (s.shift_rpm > kShiftRpmMax) s.shift_rpm = kShiftRpmMax;
  if (s.brightness_pct < kBrightnessMin) s.brightness_pct = kBrightnessMin;
  if (s.brightness_pct > kBrightnessMax) s.brightness_pct = kBrightnessMax;
}

void SettingsManager::load() {
  Settings s;
  if (store_.load(s)) {
    sanitize(s);
    cur_ = s;
  } else {
    cur_ = Settings();
  }
  saved_ = cur_;
}

void SettingsManager::changed(const Settings& before, uint32_t now_ms) {
  sanitize(cur_);
  if (cur_ != before) last_change_ms_ = now_ms;
}

void SettingsManager::setShiftRpm(uint16_t rpm, uint32_t now_ms) {
  const Settings before = cur_;
  cur_.shift_rpm = rpm;
  cur_.shift_user_set = true;
  sanitize(cur_);
  // clicar no limite do intervalo sem alterar o valor nao conta como "definido pelo usuario"
  if (cur_.shift_rpm == before.shift_rpm) cur_.shift_user_set = before.shift_user_set;
  changed(before, now_ms);
}

void SettingsManager::setShiftEnabled(bool on, uint32_t now_ms) {
  const Settings before = cur_;
  cur_.shift_enabled = on;
  changed(before, now_ms);
}

void SettingsManager::setBrightness(uint8_t pct, uint32_t now_ms) {
  const Settings before = cur_;
  cur_.brightness_pct = pct;
  changed(before, now_ms);
}

bool SettingsManager::service(uint32_t now_ms) {
  if (cur_ == saved_) return false;
  if ((uint32_t)(now_ms - last_change_ms_) < debounce_) return false;
  if (store_.save(cur_)) {
    saved_ = cur_;
    saves_++;
    return true;
  }
  last_change_ms_ = now_ms;  // falhou: tenta de novo apos novo intervalo
  return false;
}

}  // namespace civic

#include "nvs_store.h"

#include <Preferences.h>

namespace {
constexpr const char* kNs = "civic";
}

bool NvsSettingsStore::load(civic::Settings& out) {
  Preferences p;
  if (!p.begin(kNs, /*readOnly=*/false)) return false;  // abre em leitura/escrita: cria o namespace na 1a execucao
  const bool has = p.isKey("shift");
  if (has) {
    out.shift_rpm = p.getUShort("shift", out.shift_rpm);
    out.shift_enabled = p.getBool("shift_on", out.shift_enabled);
    out.shift_user_set = p.getBool("shift_usr", out.shift_user_set);
    out.brightness_pct = p.getUChar("bright", out.brightness_pct);
  }
  p.end();
  return has;
}

bool NvsSettingsStore::save(const civic::Settings& s) {
  Preferences p;
  if (!p.begin(kNs, false)) return false;
  bool ok = true;
  ok &= p.putUShort("shift", s.shift_rpm) == sizeof(uint16_t);
  p.putBool("shift_on", s.shift_enabled);
  p.putBool("shift_usr", s.shift_user_set);
  p.putUChar("bright", s.brightness_pct);
  p.end();
  return ok;
}

bool nvsLoadTouchCalibration(touch_calibration_data_t* out) {
  Preferences p;
  if (!p.begin(kNs, false)) return false;
  const bool has = p.isKey("tcal") && p.getBytesLength("tcal") == sizeof(touch_calibration_data_t);
  if (has) p.getBytes("tcal", out, sizeof(*out));
  p.end();
  return has && out->valid;
}

bool nvsSaveTouchCalibration(const touch_calibration_data_t& cal) {
  Preferences p;
  if (!p.begin(kNs, false)) return false;
  const bool ok = p.putBytes("tcal", &cal, sizeof(cal)) == sizeof(cal);
  p.end();
  return ok;
}

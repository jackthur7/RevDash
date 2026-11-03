#pragma once
// Persistencia em NVS (flash): configuracoes do painel e calibracao do toque.
#include <esp32_smartdisplay.h>

#include "civic/settings.h"

class NvsSettingsStore : public civic::ISettingsStore {
 public:
  bool load(civic::Settings& out) override;
  bool save(const civic::Settings& s) override;
};

// Calibracao de toque de 3 pontos (gravada pelo firmware HWTEST). Retorna false se nao houver.
bool nvsLoadTouchCalibration(touch_calibration_data_t* out);
bool nvsSaveTouchCalibration(const touch_calibration_data_t& cal);

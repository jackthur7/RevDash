#pragma once
// Configuracoes persistentes. Gravadas somente quando mudam (com atraso de agrupamento
// para nao desgastar a flash enquanto o usuario toca em +/-).
#include <cstdint>

namespace civic {

// Valor DEMONSTRATIVO. Nao e um RPM de troca validado para o Civic: o usuario deve definir o seu.
constexpr uint16_t kDemoShiftRpm = 5000;
constexpr uint16_t kShiftRpmMin = 1500;
constexpr uint16_t kShiftRpmMax = 9000;
constexpr uint16_t kShiftRpmStep = 100;
constexpr uint16_t kShiftHysteresisRpm = 200;
constexpr uint8_t kBrightnessMin = 10;
constexpr uint8_t kBrightnessMax = 100;

struct Settings {
  uint16_t shift_rpm = kDemoShiftRpm;
  bool shift_enabled = true;
  bool shift_user_set = false;  // false: o limite ainda e o valor demonstrativo
  uint8_t brightness_pct = 70;

  bool operator==(const Settings& o) const {
    return shift_rpm == o.shift_rpm && shift_enabled == o.shift_enabled && shift_user_set == o.shift_user_set &&
           brightness_pct == o.brightness_pct;
  }
  bool operator!=(const Settings& o) const { return !(*this == o); }
};

// Corrige valores fora da faixa (dados corrompidos ou de versao antiga).
void sanitize(Settings& s);

class ISettingsStore {
 public:
  virtual ~ISettingsStore() = default;
  virtual bool load(Settings& out) = 0;       // false se nao ha dados salvos
  virtual bool save(const Settings& s) = 0;   // false em falha de gravacao
};

class MemorySettingsStore : public ISettingsStore {
 public:
  bool load(Settings& out) override {
    if (!has_) return false;
    out = data_;
    return true;
  }
  bool save(const Settings& s) override {
    data_ = s;
    has_ = true;
    saves_++;
    return true;
  }
  uint32_t saves() const { return saves_; }

 private:
  Settings data_;
  bool has_ = false;
  uint32_t saves_ = 0;
};

class SettingsManager {
 public:
  explicit SettingsManager(ISettingsStore& store, uint32_t debounce_ms = 1500)
      : store_(store), debounce_(debounce_ms) {}

  void load();
  const Settings& get() const { return cur_; }

  void setShiftRpm(uint16_t rpm, uint32_t now_ms);  // marca como definido pelo usuario
  void setShiftEnabled(bool on, uint32_t now_ms);
  void setBrightness(uint8_t pct, uint32_t now_ms);

  // Grava se houve mudanca e ja passou o atraso. Retorna true se gravou agora.
  bool service(uint32_t now_ms);
  bool dirty() const { return cur_ != saved_; }
  uint32_t saveCount() const { return saves_; }

 private:
  void changed(const Settings& before, uint32_t now_ms);
  ISettingsStore& store_;
  uint32_t debounce_;
  Settings cur_;
  Settings saved_;
  uint32_t last_change_ms_ = 0;
  uint32_t saves_ = 0;
};

}  // namespace civic

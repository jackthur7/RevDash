#pragma once
// Ligacao do simulador: SimAdapter (ELM327/veiculo simulados) -> ObdSession -> VehicleStore -> App (LVGL).
// E a MESMA logica e a MESMA interface do firmware; so o adaptador e os servicos de hardware mudam.
#include <cstdint>
#include <memory>
#include <string>

#include "civic/obd_session.h"
#include "civic/settings.h"
#include "civic/sim_adapter.h"
#include "civic/vehicle_store.h"
#include "civic_ui/app.h"

namespace sim {

// Persistencia das configuracoes em arquivo texto simples (apenas no simulador).
class FileSettingsStore : public civic::ISettingsStore {
 public:
  explicit FileSettingsStore(std::string path) : path_(std::move(path)) {}
  bool load(civic::Settings& s) override;
  bool save(const civic::Settings& s) override;

 private:
  std::string path_;
};

class SimCore {
 public:
  // settings_file vazio: configuracoes so em memoria.
  SimCore(civic::Scenario scenario, const std::string& settings_file, uint32_t boot_ms = civic::theme::kSplashMs);

  // Cria o App (requer LVGL inicializado com display e entrada).
  void begin(uint32_t now_ms);
  // Avanca adaptador e sessao OBD ate 'now_ms'. Chamar com frequencia (a cada 1-5 ms).
  void step(uint32_t now_ms);
  void setScenario(civic::Scenario s, uint32_t now_ms);

  uint32_t now() const { return now_; }
  uint8_t backlightPct() const { return backlight_; }
  uint32_t reconnectRequests() const { return reconnects_; }

  civic::VehicleStore store;
  civic::SimAdapter adapter;
  civic::ObdSession session;
  civic::MemorySettingsStore mem_store;
  std::unique_ptr<FileSettingsStore> file_store;
  civic::SettingsManager settings;
  std::unique_ptr<civic::App> app;

 private:
  static uint32_t svcNow(void* u);
  static void svcBacklight(void* u, uint8_t pct);
  static void svcReconnect(void* u);

  uint32_t now_ = 0;
  uint8_t backlight_ = 0;
  uint32_t reconnects_ = 0;
  uint32_t boot_ms_;
  civic::Scenario scenario_;
};

}  // namespace sim

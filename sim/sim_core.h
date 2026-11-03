#pragma once
// Ligacao do simulador: SimAdapter (ELM327/veiculo simulados) -> ObdSession -> VehicleStore -> App (LVGL).
// E a MESMA logica e a MESMA interface do firmware; so o adaptador e os servicos de hardware mudam.
#include <cstdint>
#include <memory>
#include <string>

#include <functional>

#include "civic/api.h"
#include "civic/file_store.h"
#include "civic/layout_store.h"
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
  // settings_file vazio: configuracoes em memoria. fs nullptr: arquivos do usuario so em memoria (testes).
  SimCore(civic::Scenario scenario, const std::string& settings_file, civic::IFileStore* fs = nullptr, uint32_t boot_ms = 0);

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
  std::unique_ptr<civic::MemoryFileStore> own_fs;
  civic::IFileStore* fs;
  civic::LayoutStore layouts;
  civic::LayoutBridge bridge;
  std::unique_ptr<civic::ApiService> api;
  std::unique_ptr<civic::App> app;
  // O simulador nao tem Wi-Fi: quem inicia/encerra o servidor HTTP local registra aqui.
  std::function<bool(civic::CustomizeInfo*)> on_customize_start;
  std::function<void()> on_customize_stop;

 private:
  static uint32_t svcNow(void* u);
  static void svcBacklight(void* u, uint8_t pct);
  static void svcReconnect(void* u);
  static bool svcCustStart(void* u, civic::CustomizeInfo* i);
  static void svcCustStop(void* u);
  static void svcWanted(void* u, uint64_t m);
  static void svcPaused(void* u, bool p);

  uint32_t now_ = 0;
  uint8_t backlight_ = 0;
  uint32_t reconnects_ = 0;
  uint32_t boot_ms_;
  civic::Scenario scenario_;
};

}  // namespace sim

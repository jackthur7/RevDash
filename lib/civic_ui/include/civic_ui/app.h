#pragma once
// Interface do painel (LVGL). Mesmo codigo no firmware e no simulador. As paginas vem de um Layout (JSON) e so
// os servicos de hardware (relogio, brilho, reconexao, Wi-Fi) sao injetados por quem cria o App.
#include <lvgl.h>

#include <memory>
#include <string>
#include <vector>

#include "civic/api.h"
#include "civic/boot_sequence.h"
#include "civic/file_store.h"
#include "civic/layout.h"
#include "civic/settings.h"
#include "civic/shift_light.h"
#include "civic/vehicle_store.h"
#include "civic_ui/theme.h"

namespace civic {

struct CustomizeInfo {
  char ssid[32] = {0};
  char password[24] = {0};
  char url[48] = {0};
  char note[96] = {0};  // explicacao quando nao foi possivel iniciar (ex.: memoria insuficiente)
};

struct UiServices {
  uint32_t (*now_ms)(void* user) = nullptr;
  void (*set_backlight)(void* user, uint8_t pct) = nullptr;
  void (*request_reconnect)(void* user) = nullptr;
  // Personalizacao (editor web). start retorna false se nao foi possivel (info->note explica).
  bool (*customize_start)(void* user, CustomizeInfo* info) = nullptr;
  void (*customize_stop)(void* user) = nullptr;
  // Consultas sob demanda: itens que as telas precisam (mascara por indice do catalogo).
  void (*set_wanted)(void* user, uint64_t mask) = nullptr;
  void (*set_obd_paused)(void* user, bool paused) = nullptr;
  int (*heap_kb)(void* user) = nullptr;  // < 0: indisponivel
  void* user = nullptr;
};

enum class View : uint8_t { Boot, Layout, Diagnostics, Settings, Customize, Count };

// Encaminha pedidos de outras threads (servidor web) para o contexto do LVGL.
class LayoutBridge : public ILayoutHost {
 public:
  bool applyLayout(const Layout& l, bool persistent, std::string& err) override;
  void revertPreview() override;
  void requestExit() { exit_requested_ = true; }
  // Executa tudo na propria thread de quem chama (testes headless, quando API e UI usam a mesma thread).
  void setDirect(bool d) { direct_ = d; }

 private:
  friend class App;
  struct Cmd;
  void service(class App& app);  // chamado pelo App no contexto do LVGL
  struct Impl;
  std::shared_ptr<Impl> impl_ = makeImpl();
  static std::shared_ptr<Impl> makeImpl();
  class App* app_ = nullptr;
  bool direct_ = false;
  volatile bool exit_requested_ = false;
};

class App {
 public:
  App(VehicleStore& store, SettingsManager& settings, const UiServices& svc, bool simulated);
  ~App();

  void setLayout(const Layout& l);               // antes de begin(); padrao: defaultLayout()
  void setMediaStore(IFileStore* fs) { fs_ = fs; }  // imagens do usuario (R:/arquivo.bin)
  void setBootMsOverride(uint32_t ms) { boot_override_ms_ = ms; }
  void attachBridge(LayoutBridge* b);

  // Cria a apresentacao e inicia. Chamar apos lv_init(), display e entrada de toque.
  void begin();

  // ---- estado (testes/capturas) ----
  View view() const { return page_; }
  const std::string& pageId() const { return cur_id_; }   // id do layout, "@diag", "@settings", "@customize" ou "@boot"
  const Layout& layout() const { return *layout_; }
  bool previewActive() const { return preview_; }
  bool shiftActive() const { return shift_res_.active; }
  uint8_t frameIndex() const;
  bool frameNeutral() const;
  const BootSequence& boot() const { return boot_; }
  uint32_t settingsSaveCount() const { return settings_.saveCount(); }
  const char* rpmText() const;           // texto do primeiro valor de RPM da pagina atual
  uint64_t wantedMask() const { return wanted_; }
  bool customizing() const { return customizing_; }
  const CustomizeInfo& customizeInfo() const { return cinfo_; }

  // ---- navegacao e layout (contexto do LVGL) ----
  void showPageId(const std::string& id);
  bool applyLayoutNow(const Layout& l, bool persistent, std::string& err);
  void revertPreviewNow();
  void exitCustomizeNow();

  // chamado pelos widgets
  void dispatchAction(const std::string& action);
  lv_obj_t* newScreenPublic() { return newScreen(); }
  IFileStore* mediaStore() const { return fs_; }

 struct PageRt;  // widgets da pagina atual (definido em layout_ui.h)

 private:
  friend class LayoutBridge;

  lv_obj_t* newScreen();
  void update();
  void pump();
  void goPending();
  void buildPage(const std::string& id);
  void buildBoot();
  void buildDiagnostics();
  void buildSettings();
  void buildCustomize();
  void updateStatusBar();
  void updateDiagnostics();
  void updateSettings();
  void updateCustomize();
  void updateOverlay();
  void applyBrightness(uint8_t pct);
  void recomputeWanted();
  void swapScreen(lv_obj_t* scr);
  void startCustomize();

  static void onTimer(lv_timer_t* t);
  static void onBootPressed(lv_event_t* e);
  static void onNav(lv_event_t* e);
  static void onDiagPage(lv_event_t* e);
  static void onReconnect(lv_event_t* e);
  static void onShiftStep(lv_event_t* e);
  static void onShiftSwitch(lv_event_t* e);
  static void onBrightSlider(lv_event_t* e);
  static void onCustomize(lv_event_t* e);
  static void onKeepObd(lv_event_t* e);

  VehicleStore& store_;
  SettingsManager& settings_;
  UiServices svc_;
  bool simulated_;
  BootSequence boot_;
  ShiftLight shift_;
  ShiftResult shift_res_;
  View page_ = View::Boot;
  std::string cur_id_ = "@boot";
  std::string return_id_;        // pagina do layout para onde "Voltar" leva
  std::string pending_id_;       // navegacao adiada para fora do callback do LVGL
  bool brightness_applied_ = false;
  uint32_t boot_override_ms_ = 0;
  lv_timer_t* timer_ = nullptr;
  IFileStore* fs_ = nullptr;
  LayoutBridge* bridge_ = nullptr;

  std::shared_ptr<const Layout> layout_;
  std::shared_ptr<const Layout> saved_;
  bool preview_ = false;
  uint64_t wanted_ = ~0ull;

  Snapshot snap_;
  uint32_t now_ = 0;
  bool rpm_valid_ = false;
  float rpm_ = 0.0f;

  lv_obj_t* scr_ = nullptr;       // tela atual
  std::unique_ptr<PageRt> rt_;    // widgets da pagina atual do layout

  // status (paginas internas)
  lv_obj_t* st_dot_ = nullptr;
  lv_obj_t* st_link_ = nullptr;

  // diagnostico
  struct DiagRow { lv_obj_t *name = nullptr, *value = nullptr, *origin = nullptr, *age = nullptr, *hz = nullptr; };
  static constexpr int kDiagRows = 7;
  lv_obj_t* g_stat_a_ = nullptr;
  lv_obj_t* g_stat_b_ = nullptr;
  lv_obj_t* g_pagebtn_ = nullptr;
  DiagRow g_row_[kDiagRows];
  uint8_t g_page_ = 0;

  // ajustes
  lv_obj_t* s_shift_val_ = nullptr;
  lv_obj_t* s_shift_note_ = nullptr;
  lv_obj_t* s_switch_ = nullptr;
  lv_obj_t* s_slider_ = nullptr;
  lv_obj_t* s_bright_val_ = nullptr;

  // personalizar
  bool customizing_ = false;
  bool keep_obd_ = false;
  CustomizeInfo cinfo_;
  lv_obj_t* c_obd_ = nullptr;
  lv_obj_t* c_switch_ = nullptr;

  // aviso de troca e indicacao de simulacao (camada superior: visiveis em qualquer pagina, fora do controle do tema)
  lv_obj_t* o_frame_ = nullptr;
  lv_obj_t* o_banner_ = nullptr;
  lv_obj_t* o_text_ = nullptr;
  lv_obj_t* o_sim_ = nullptr;
};

}  // namespace civic

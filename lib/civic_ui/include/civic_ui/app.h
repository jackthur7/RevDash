#pragma once
// Interface do painel (LVGL). Mesmo codigo no firmware e no simulador: so os servicos de
// hardware (relogio, brilho, reconexao) sao injetados por quem cria o App.
#include <lvgl.h>

#include "civic/boot_sequence.h"
#include "civic/frame_selector.h"
#include "civic/settings.h"
#include "civic/shift_light.h"
#include "civic/vehicle_store.h"
#include "civic_ui/theme.h"

namespace civic {

struct UiServices {
  uint32_t (*now_ms)(void* user) = nullptr;
  void (*set_backlight)(void* user, uint8_t pct) = nullptr;
  void (*request_reconnect)(void* user) = nullptr;
  void* user = nullptr;
};

enum class Page : uint8_t { Boot, Dashboard, Diagnostics, Animation, Settings, Count };

class App {
 public:
  // simulated: DEMO/simulador (mostra a indicacao SIMULACAO nas paginas funcionais).
  App(VehicleStore& store, SettingsManager& settings, const UiServices& svc, bool simulated,
      uint32_t boot_ms = theme::kSplashMs);

  // Cria as telas e inicia a apresentacao. Chamar apos lv_init(), display e entrada de toque.
  void begin();

  Page page() const { return page_; }
  void showPage(Page p);
  bool shiftActive() const { return shift_res_.active; }
  uint8_t frameIndex() const { return frames_.index(); }
  bool frameNeutral() const { return frames_.neutral(); }
  const BootSequence& boot() const { return boot_; }
  uint32_t settingsSaveCount() const { return settings_.saveCount(); }

  // Texto atual de widgets para testes/capturas.
  const char* rpmText() const;

 private:
  struct StatusBar {
    lv_obj_t* dot = nullptr;
    lv_obj_t* link = nullptr;
    lv_obj_t* badge = nullptr;
  };
  struct DiagRow {
    lv_obj_t* name = nullptr;
    lv_obj_t* value = nullptr;
    lv_obj_t* origin = nullptr;
    lv_obj_t* age = nullptr;
    lv_obj_t* hz = nullptr;
  };
  static constexpr int kDiagRows = 7;

  // construcao
  lv_obj_t* newScreen();
  StatusBar makeStatusBar(lv_obj_t* parent, const char* title);
  lv_obj_t* makeNavButton(lv_obj_t* parent, int x, int y, int w, int h, const char* text, void (*cb)(lv_event_t*));
  void buildBoot();
  void buildDashboard();
  void buildDiagnostics();
  void buildAnimation();
  void buildSettings();
  void buildOverlay();

  // atualizacao
  void update();
  void updateStatusBar(StatusBar& sb);
  void updateDashboard();
  void updateDiagnostics();
  void updateAnimation();
  void updateSettings();
  void updateOverlay();
  void positionShiftMarkers();
  void applyBrightness(uint8_t pct);
  void endBoot();

  // callbacks LVGL
  static void onTimer(lv_timer_t* t);
  static void onBootPressed(lv_event_t* e);
  static void onNav(lv_event_t* e);
  static void onBrightness(lv_event_t* e);
  static void onDiagPage(lv_event_t* e);
  static void onReconnect(lv_event_t* e);
  static void onShiftStep(lv_event_t* e);
  static void onShiftSwitch(lv_event_t* e);
  static void onBrightSlider(lv_event_t* e);

  VehicleStore& store_;
  SettingsManager& settings_;
  UiServices svc_;
  bool simulated_;
  BootSequence boot_;
  FrameSelector frames_;
  ShiftLight shift_;
  ShiftResult shift_res_;
  Page page_ = Page::Boot;
  bool brightness_applied_ = false;
  lv_timer_t* timer_ = nullptr;

  Snapshot snap_;
  uint32_t now_ = 0;
  bool rpm_valid_ = false;
  float rpm_ = 0.0f;

  lv_obj_t* scr_[(int)Page::Count] = {nullptr};
  StatusBar bar_[(int)Page::Count];

  // painel
  lv_obj_t* d_rpm_bar_ = nullptr;
  lv_obj_t* d_shift_mark_ = nullptr;
  lv_obj_t* d_rpm_ = nullptr;
  lv_obj_t* d_rpm_unit_ = nullptr;
  lv_obj_t* d_rpm_warn_ = nullptr;
  lv_obj_t* d_temp_title_ = nullptr;
  lv_obj_t* d_temp_ = nullptr;
  lv_obj_t* d_volt_title_ = nullptr;
  lv_obj_t* d_volt_ = nullptr;
  lv_obj_t* d_bright_ = nullptr;

  // diagnostico
  lv_obj_t* g_stat_a_ = nullptr;
  lv_obj_t* g_stat_b_ = nullptr;
  lv_obj_t* g_pagebtn_ = nullptr;
  DiagRow g_row_[kDiagRows];
  uint8_t g_page_ = 0;

  // animacao
  lv_obj_t* a_img_ = nullptr;
  lv_obj_t* a_rpm_ = nullptr;
  lv_obj_t* a_state_ = nullptr;
  lv_obj_t* a_frame_ = nullptr;
  lv_obj_t* a_bar_ = nullptr;
  lv_obj_t* a_mark_ = nullptr;
  int a_shown_frame_ = -1;
  bool a_shown_neutral_ = false;

  // ajustes
  lv_obj_t* s_shift_val_ = nullptr;
  lv_obj_t* s_shift_note_ = nullptr;
  lv_obj_t* s_switch_ = nullptr;
  lv_obj_t* s_slider_ = nullptr;
  lv_obj_t* s_bright_val_ = nullptr;

  // aviso de troca (camada superior, visivel em qualquer pagina)
  lv_obj_t* o_frame_ = nullptr;
  lv_obj_t* o_banner_ = nullptr;
  lv_obj_t* o_text_ = nullptr;
};

}  // namespace civic

#include "civic_ui/app.h"

#include "civic_ui/anim_config.h"
#include "ui_common.h"

namespace civic {

using namespace ui;

namespace {
constexpr uint32_t kUpdateMs = 50;  // periodo da atualizacao da UI (nao e a taxa de aquisicao)
}

App::App(VehicleStore& store, SettingsManager& settings, const UiServices& svc, bool simulated, uint32_t boot_ms)
    : store_(store), settings_(settings), svc_(svc), simulated_(simulated), boot_(boot_ms) {}

const char* App::rpmText() const { return d_rpm_ ? lv_label_get_text(d_rpm_) : ""; }

lv_obj_t* App::newScreen() {
  lv_obj_t* s = lv_obj_create(nullptr);
  lv_obj_remove_flag(s, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(s, C(kBg), 0);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
  lv_obj_set_style_pad_all(s, 0, 0);
  lv_obj_set_style_border_width(s, 0, 0);
  return s;
}

App::StatusBar App::makeStatusBar(lv_obj_t* parent, const char* title) {
  StatusBar sb;
  sb.dot = box(parent, 8, 7, 12, 12, kDim, 6);
  sb.link = label(parent, &civic_font_16, kText, "", 26, 3, 170);
  (void)title;
  sb.badge = box(parent, 230, 3, 86, 19, kWarn, 4);
  lv_obj_t* t = label(sb.badge, &civic_font_12, 0x000000, "SIMULAÇÃO", 0, 2, 86, LV_TEXT_ALIGN_CENTER);
  (void)t;
  if (!simulated_) lv_obj_add_flag(sb.badge, LV_OBJ_FLAG_HIDDEN);
  return sb;
}

lv_obj_t* App::makeNavButton(lv_obj_t* parent, int x, int y, int w, int h, const char* text,
                             void (*cb)(lv_event_t*)) {
  return button(parent, x, y, w, h, text, cb, this);
}

void App::begin() {
  buildBoot();
  buildDashboard();
  buildDiagnostics();
  buildAnimation();
  buildSettings();
  buildOverlay();

  frames_.configure(kAnimBounds, (uint8_t)(kAnimBoundCount + 1 < kRpmFrameCount ? kAnimBoundCount + 1 : kRpmFrameCount),
                    kAnimHysteresisRpm);

  now_ = svc_.now_ms ? svc_.now_ms(svc_.user) : 0;
  boot_.start(now_);
  page_ = Page::Boot;
  lv_screen_load(scr_[(int)Page::Boot]);
  timer_ = lv_timer_create(onTimer, kUpdateMs, this);
}

void App::onTimer(lv_timer_t* t) { static_cast<App*>(lv_timer_get_user_data(t))->update(); }

void App::showPage(Page p) {
  page_ = p;
  lv_screen_load(scr_[(int)p]);
  update();
}

void App::endBoot() {
  if (page_ == Page::Boot) showPage(Page::Dashboard);
}

void App::onBootPressed(lv_event_t* e) {
  App* self = static_cast<App*>(lv_event_get_user_data(e));
  if (self->boot_.onTouch()) {
    // Consome o toque: o painel so reage depois que o dedo for solto.
    lv_indev_t* indev = lv_indev_active();
    if (indev) lv_indev_wait_release(indev);
    self->endBoot();
  }
}

void App::applyBrightness(uint8_t pct) {
  if (svc_.set_backlight) svc_.set_backlight(svc_.user, pct);
}

void App::update() {
  now_ = svc_.now_ms ? svc_.now_ms(svc_.user) : 0;
  if (!brightness_applied_) {  // liga o backlight so depois do primeiro quadro desenhado (sem lixo na tela)
    applyBrightness(settings_.get().brightness_pct);
    brightness_applied_ = true;
  }

  boot_.update(now_);
  if (boot_.done() && page_ == Page::Boot) endBoot();

  settings_.service(now_);
  snap_ = store_.snapshot(now_);

  const Reading& r = snap_.readings[(int)Param::Rpm];
  rpm_valid_ = r.quality(now_, paramInfo(Param::Rpm).stale_ms) == Quality::Valid;
  rpm_ = rpm_valid_ ? r.value : 0.0f;

  const Settings& st = settings_.get();
  ShiftParams sp;
  sp.enabled = st.shift_enabled;
  sp.shift_rpm = st.shift_rpm;
  sp.hysteresis_rpm = kShiftHysteresisRpm;
  shift_res_ = shift_.update(sp, rpm_valid_, rpm_);
  frames_.update(rpm_valid_, rpm_);

  updateOverlay();
  switch (page_) {
    case Page::Dashboard: updateDashboard(); break;
    case Page::Diagnostics: updateDiagnostics(); break;
    case Page::Animation: updateAnimation(); break;
    case Page::Settings: updateSettings(); break;
    default: break;
  }
}

void App::updateStatusBar(StatusBar& sb) {
  uint32_t color;
  const char* text = linkStateName(snap_.link);
  switch (snap_.link) {
    case LinkState::EcuOk: color = kOk; break;
    case LinkState::AdapterOnly: color = kWarn; break;
    case LinkState::Connecting: color = kInfo; text = "Conectando..."; break;
    default: color = kErr; break;
  }
  setBgColor(sb.dot, color);
  setText(sb.link, text);
  setTextColor(sb.link, color);
}

// ---------------------------------------------------------------------------------------
// Apresentacao inicial: SOMENTE Honda + Gengar. Sem texto, indicador ou barra.
void App::buildBoot() {
  lv_obj_t* s = newScreen();
  scr_[(int)Page::Boot] = s;
  lv_obj_add_flag(s, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(s, onBootPressed, LV_EVENT_PRESSED, this);

  lv_obj_t* honda = lv_image_create(s);
  lv_image_set_src(honda, &img_boot_honda);
  lv_obj_align(honda, LV_ALIGN_CENTER, theme::kSplashLeftX, theme::kSplashY);
  lv_obj_remove_flag(honda, LV_OBJ_FLAG_CLICKABLE);

  lv_obj_t* gengar = lv_image_create(s);
  lv_image_set_src(gengar, &img_boot_gengar);
  lv_obj_align(gengar, LV_ALIGN_CENTER, theme::kSplashRightX, theme::kSplashY);
  lv_obj_remove_flag(gengar, LV_OBJ_FLAG_CLICKABLE);
}

// ---------------------------------------------------------------------------------------
// Aviso de troca na camada superior: aparece sobre qualquer pagina e nao captura toques.
void App::buildOverlay() {
  lv_obj_t* top = lv_layer_top();
  o_frame_ = lv_obj_create(top);
  lv_obj_set_size(o_frame_, 320, 240);
  lv_obj_set_pos(o_frame_, 0, 0);
  lv_obj_remove_flag(o_frame_, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(o_frame_, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_opa(o_frame_, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_color(o_frame_, C(kErr), 0);
  lv_obj_set_style_border_width(o_frame_, 6, 0);
  lv_obj_set_style_radius(o_frame_, 0, 0);
  lv_obj_set_style_pad_all(o_frame_, 0, 0);
  lv_obj_add_flag(o_frame_, LV_OBJ_FLAG_HIDDEN);

  o_banner_ = box(top, 36, 0, 188, 30, kErr, 0);
  lv_obj_set_style_radius(o_banner_, 8, 0);
  o_text_ = label(o_banner_, &civic_font_20, kText, "TROCAR!", 0, 4, 188, LV_TEXT_ALIGN_CENTER);
  lv_obj_add_flag(o_banner_, LV_OBJ_FLAG_HIDDEN);
}

void App::updateOverlay() {
  const bool on = shift_res_.active && page_ != Page::Boot;
  setHidden(o_frame_, !on);
  setHidden(o_banner_, !on);
  if (on) {
    const bool phase = ((now_ / 160) & 1) != 0;  // pisca ~3 Hz
    setBgColor(o_banner_, phase ? kErr : kWarn);
    setTextColor(o_text_, phase ? kText : 0x000000);
    lv_obj_set_style_border_color(o_frame_, C(phase ? kErr : kWarn), 0);
  }
}

void App::positionShiftMarkers() {
  const int x_full = 304;
  const uint16_t srpm = settings_.get().shift_rpm;
  const int bx = 8 + (int)((uint32_t)x_full * (srpm > kRpmBarMax ? kRpmBarMax : srpm) / kRpmBarMax);
  if (d_shift_mark_) lv_obj_set_x(d_shift_mark_, bx - 1);
}

}  // namespace civic

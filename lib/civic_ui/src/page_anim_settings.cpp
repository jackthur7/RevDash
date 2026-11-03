// Pagina de animacao por RPM e pagina de ajustes (limite de troca, aviso, brilho, reconexao).
#include <cmath>

#include "civic_ui/anim_config.h"
#include "civic_ui/app.h"
#include "ui_common.h"

namespace civic {

using namespace ui;

// ---------------------------------------------------------------------------- animacao
void App::buildAnimation() {
  lv_obj_t* s = newScreen();
  scr_[(int)Page::Animation] = s;
  bar_[(int)Page::Animation] = makeStatusBar(s, nullptr);

  // quadro atual (imagem na flash; so um quadro por vez e referenciado)
  a_img_ = lv_image_create(s);
  lv_image_set_src(a_img_, kRpmFrames[0]);
  lv_obj_set_pos(a_img_, 6, 26);
  lv_obj_remove_flag(a_img_, LV_OBJ_FLAG_CLICKABLE);

  label(s, &civic_font_12, kDim, "rotação", 172, 30, 140);
  a_rpm_ = label(s, &civic_num_36, kText, "----", 164, 44, 152, LV_TEXT_ALIGN_LEFT);
  a_state_ = label(s, &civic_font_16, kWarn, "", 172, 92, 144);
  a_frame_ = label(s, &civic_font_12, kDim, "", 172, 116, 144);

  a_bar_ = lv_bar_create(s);
  lv_obj_set_pos(a_bar_, 172, 142);
  lv_obj_set_size(a_bar_, 140, 10);
  lv_bar_set_range(a_bar_, 0, kRpmBarMax);
  lv_obj_set_style_bg_color(a_bar_, C(kPanelHi), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(a_bar_, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_radius(a_bar_, 3, LV_PART_MAIN);
  lv_obj_set_style_bg_color(a_bar_, C(kAccent), LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(a_bar_, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_radius(a_bar_, 3, LV_PART_INDICATOR);
  a_mark_ = box(s, 0, 139, 3, 16, kText, 1);

  makeNavButton(s, 4, 198, 100, 40, "Voltar", onNav);
}

void App::updateAnimation() {
  updateStatusBar(bar_[(int)Page::Animation]);
  const Settings& st = settings_.get();
  const int mx = 172 + (int)(140u * (st.shift_rpm > kRpmBarMax ? kRpmBarMax : st.shift_rpm) / kRpmBarMax);
  lv_obj_set_x(a_mark_, mx - 1);

  const bool neutral = frames_.neutral();
  const int idx = frames_.index();
  if (idx != a_shown_frame_) {
    lv_image_set_src(a_img_, kRpmFrames[idx]);
    a_shown_frame_ = idx;
  }
  if (neutral != a_shown_neutral_) {
    // estado neutro: quadro 0 esmaecido, sem inventar rotacao
    lv_obj_set_style_image_opa(a_img_, neutral ? LV_OPA_30 : LV_OPA_COVER, 0);
    a_shown_neutral_ = neutral;
  }

  char buf[48];
  if (neutral) {
    setText(a_rpm_, "----");
    setTextColor(a_rpm_, kDim);
    setText(a_state_, "SEM DADOS");
    setText(a_frame_, "animação neutra");
    lv_bar_set_value(a_bar_, 0, LV_ANIM_OFF);
  } else {
    snprintf(buf, sizeof buf, "%d", (int)std::lround(rpm_));
    setText(a_rpm_, buf);
    setTextColor(a_rpm_, shift_res_.active ? kErr : kText);
    setText(a_state_, "");
    snprintf(buf, sizeof buf, "quadro %d/%d", idx + 1, (int)frames_.count());
    setText(a_frame_, buf);
    lv_bar_set_value(a_bar_, (int32_t)rpm_, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(a_bar_, C(shift_res_.active ? kErr : kAccent), LV_PART_INDICATOR);
  }
}

// ----------------------------------------------------------------------------- ajustes
void App::buildSettings() {
  lv_obj_t* s = newScreen();
  scr_[(int)Page::Settings] = s;
  bar_[(int)Page::Settings] = makeStatusBar(s, nullptr);

  // limite de troca
  label(s, &civic_font_16, kText, "Limite de troca (rpm)", 8, 30, 220);
  lv_obj_t* minus = button(s, 8, 52, 64, 44, "-", onShiftStep, this, &civic_font_28);
  s_shift_val_ = label(s, &civic_font_28, kText, "", 78, 57, 110, LV_TEXT_ALIGN_CENTER);
  lv_obj_t* plus = button(s, 194, 52, 64, 44, "+", onShiftStep, this, &civic_font_28);
  s_shift_note_ = label(s, &civic_font_12, kWarn, "", 8, 98, 304);
  // manter pressionado repete o passo
  lv_obj_add_event_cb(minus, onShiftStep, LV_EVENT_LONG_PRESSED_REPEAT, this);
  lv_obj_add_event_cb(plus, onShiftStep, LV_EVENT_LONG_PRESSED_REPEAT, this);

  // aviso de troca
  label(s, &civic_font_16, kText, "Aviso de troca", 8, 120, 160);
  s_switch_ = lv_switch_create(s);
  lv_obj_set_pos(s_switch_, 236, 114);
  lv_obj_set_size(s_switch_, 64, 32);
  lv_obj_set_style_bg_color(s_switch_, C(kPanelHi), LV_PART_MAIN);
  lv_obj_set_style_bg_color(s_switch_, C(kAccent), (lv_style_selector_t)LV_PART_INDICATOR | LV_STATE_CHECKED);
  lv_obj_set_style_bg_color(s_switch_, C(kText), LV_PART_KNOB);
  lv_obj_add_event_cb(s_switch_, onShiftSwitch, LV_EVENT_VALUE_CHANGED, this);

  // brilho
  label(s, &civic_font_16, kText, "Brilho", 8, 156, 70);
  s_slider_ = lv_slider_create(s);
  lv_obj_set_pos(s_slider_, 84, 164);
  lv_obj_set_size(s_slider_, 150, 14);
  lv_slider_set_range(s_slider_, kBrightnessMin, kBrightnessMax);
  lv_obj_set_style_bg_color(s_slider_, C(kPanelHi), LV_PART_MAIN);
  lv_obj_set_style_bg_color(s_slider_, C(kAccent), LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(s_slider_, C(kText), LV_PART_KNOB);
  lv_obj_set_style_pad_all(s_slider_, 6, LV_PART_KNOB);
  lv_obj_add_event_cb(s_slider_, onBrightSlider, LV_EVENT_VALUE_CHANGED, this);
  s_bright_val_ = label(s, &civic_font_16, kDim, "", 248, 156, 64, LV_TEXT_ALIGN_RIGHT);

  makeNavButton(s, 4, 198, 100, 40, "Voltar", onNav);
  button(s, 112, 198, 204, 40, "Reconectar OBD", onReconnect, this);
}

void App::onShiftStep(lv_event_t* e) {
  App* self = static_cast<App*>(lv_event_get_user_data(e));
  lv_obj_t* btn = lv_event_get_target_obj(e);
  const bool plus = lv_label_get_text(lv_obj_get_child(btn, 0))[0] == '+';
  const int cur = self->settings_.get().shift_rpm;
  int next = cur + (plus ? (int)kShiftRpmStep : -(int)kShiftRpmStep);
  if (next < (int)kShiftRpmMin) next = kShiftRpmMin;
  if (next > (int)kShiftRpmMax) next = kShiftRpmMax;
  self->settings_.setShiftRpm((uint16_t)next, self->now_);
  self->update();
}

void App::onShiftSwitch(lv_event_t* e) {
  App* self = static_cast<App*>(lv_event_get_user_data(e));
  lv_obj_t* sw = lv_event_get_target_obj(e);
  self->settings_.setShiftEnabled(lv_obj_has_state(sw, LV_STATE_CHECKED), self->now_);
  self->update();
}

void App::onBrightSlider(lv_event_t* e) {
  App* self = static_cast<App*>(lv_event_get_user_data(e));
  const int v = lv_slider_get_value(lv_event_get_target_obj(e));
  self->settings_.setBrightness((uint8_t)v, self->now_);
  self->applyBrightness(self->settings_.get().brightness_pct);
  self->update();
}

void App::updateSettings() {
  updateStatusBar(bar_[(int)Page::Settings]);
  const Settings& st = settings_.get();
  char buf[48];
  snprintf(buf, sizeof buf, "%u", (unsigned)st.shift_rpm);
  setText(s_shift_val_, buf);
  setText(s_shift_note_, st.shift_user_set
                             ? "Definido por você. Apaga 200 rpm abaixo do limite."
                             : "DEMONSTRATIVO: ajuste ao seu limite de troca.");
  setTextColor(s_shift_note_, st.shift_user_set ? kDim : kWarn);
  const bool checked = lv_obj_has_state(s_switch_, LV_STATE_CHECKED);
  if (checked != st.shift_enabled) {
    if (st.shift_enabled) lv_obj_add_state(s_switch_, LV_STATE_CHECKED); else lv_obj_remove_state(s_switch_, LV_STATE_CHECKED);
  }
  if (lv_slider_get_value(s_slider_) != st.brightness_pct && !lv_obj_has_state(s_slider_, LV_STATE_PRESSED)) {
    lv_slider_set_value(s_slider_, st.brightness_pct, LV_ANIM_OFF);
  }
  snprintf(buf, sizeof buf, "%u%%", (unsigned)st.brightness_pct);
  setText(s_bright_val_, buf);
}

}  // namespace civic

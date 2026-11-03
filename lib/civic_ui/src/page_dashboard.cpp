// Painel principal: RPM em destaque, temperatura, tensao, estado da conexao, navegacao e brilho.
#include <cmath>

#include "civic_ui/anim_config.h"
#include "civic_ui/app.h"
#include "ui_common.h"

namespace civic {

using namespace ui;

namespace {
constexpr uint8_t kBrightnessSteps[] = {20, 40, 60, 80, 100};
}

void App::buildDashboard() {
  lv_obj_t* s = newScreen();
  scr_[(int)Page::Dashboard] = s;
  bar_[(int)Page::Dashboard] = makeStatusBar(s, nullptr);

  // barra de RPM com marca do limite de troca
  d_rpm_bar_ = lv_bar_create(s);
  lv_obj_set_pos(d_rpm_bar_, 8, 30);
  lv_obj_set_size(d_rpm_bar_, 304, 12);
  lv_bar_set_range(d_rpm_bar_, 0, kRpmBarMax);
  lv_obj_set_style_bg_color(d_rpm_bar_, C(kPanelHi), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(d_rpm_bar_, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_radius(d_rpm_bar_, 4, LV_PART_MAIN);
  lv_obj_set_style_bg_color(d_rpm_bar_, C(kAccent), LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(d_rpm_bar_, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_radius(d_rpm_bar_, 4, LV_PART_INDICATOR);
  lv_bar_set_value(d_rpm_bar_, 0, LV_ANIM_OFF);
  d_shift_mark_ = box(s, 0, 27, 3, 18, kText, 1);
  positionShiftMarkers();

  // RPM em destaque
  d_rpm_ = label(s, &civic_num_72, kDim, "----", 0, 44, 250, LV_TEXT_ALIGN_CENTER);
  d_rpm_unit_ = label(s, &civic_font_16, kDim, "rpm", 254, 96, 64, LV_TEXT_ALIGN_LEFT);
  d_rpm_warn_ = label(s, &civic_font_16, kWarn, "", 0, 112, 320, LV_TEXT_ALIGN_CENTER);

  // cartoes: temperatura e tensao
  box(s, 6, 138, 152, 50, kPanel, 8);
  box(s, 162, 138, 152, 50, kPanel, 8);
  d_temp_title_ = label(s, &civic_font_12, kDim, "Líq. arrefecimento", 12, 142, 140);
  d_temp_ = label(s, &civic_font_28, kText, "--", 12, 154, 140);
  d_volt_title_ = label(s, &civic_font_12, kDim, "Tensão", 168, 142, 140);
  d_volt_ = label(s, &civic_font_28, kText, "--", 168, 154, 140);

  // navegacao e brilho
  makeNavButton(s, 4, 194, 76, 44, "Diag.", onNav);
  makeNavButton(s, 84, 194, 76, 44, "Anim.", onNav);
  makeNavButton(s, 164, 194, 76, 44, "Ajustes", onNav);
  lv_obj_t* b = makeNavButton(s, 244, 194, 72, 44, "Brilho", onBrightness);
  lv_obj_t* l = lv_obj_get_child(b, 0);
  d_bright_ = l;
}

void App::onNav(lv_event_t* e) {
  App* self = static_cast<App*>(lv_event_get_user_data(e));
  lv_obj_t* btn = lv_event_get_target_obj(e);
  const char* txt = lv_label_get_text(lv_obj_get_child(btn, 0));
  if (!strcmp(txt, "Diag.")) self->showPage(Page::Diagnostics);
  else if (!strcmp(txt, "Anim.")) self->showPage(Page::Animation);
  else if (!strcmp(txt, "Ajustes")) self->showPage(Page::Settings);
  else self->showPage(Page::Dashboard);  // "Voltar"
}

void App::onBrightness(lv_event_t* e) {
  App* self = static_cast<App*>(lv_event_get_user_data(e));
  const uint8_t cur = self->settings_.get().brightness_pct;
  uint8_t next = kBrightnessSteps[0];
  for (uint8_t v : kBrightnessSteps) {
    if (v > cur) {
      next = v;
      break;
    }
  }
  self->settings_.setBrightness(next, self->now_);
  self->applyBrightness(self->settings_.get().brightness_pct);
  self->update();
}

void App::updateDashboard() {
  updateStatusBar(bar_[(int)Page::Dashboard]);
  positionShiftMarkers();

  // --- RPM ---
  char buf[32];
  const Settings& st = settings_.get();
  if (rpm_valid_) {
    snprintf(buf, sizeof buf, "%d", (int)std::lround(rpm_));
    setText(d_rpm_, buf);
    setTextColor(d_rpm_, shift_res_.active ? kErr : kText);
    setHidden(d_rpm_unit_, false);
    setHidden(d_rpm_warn_, true);
    lv_bar_set_value(d_rpm_bar_, (int32_t)rpm_, LV_ANIM_OFF);
    const uint32_t zone = shift_res_.active ? kErr : (rpm_ >= (float)st.shift_rpm - 500.0f && st.shift_enabled ? kWarn : kAccent);
    lv_obj_set_style_bg_color(d_rpm_bar_, C(zone), LV_PART_INDICATOR);
  } else {
    setText(d_rpm_, "----");
    setTextColor(d_rpm_, kDim);
    const Quality q = snap_.readings[(int)Param::Rpm].quality(now_, paramInfo(Param::Rpm).stale_ms);
    setHidden(d_rpm_unit_, true);
    setText(d_rpm_warn_, q == Quality::Unsupported ? "RPM NÃO SUPORTADO" : "SEM DADOS DE RPM");
    setHidden(d_rpm_warn_, false);
    lv_bar_set_value(d_rpm_bar_, 0, LV_ANIM_OFF);
  }

  // --- temperatura do liquido ---
  const Reading& t = snap_.readings[(int)Param::Coolant];
  if (t.quality(now_, paramInfo(Param::Coolant).stale_ms) == Quality::Valid) {
    snprintf(buf, sizeof buf, "%d °C", (int)std::lround(t.value));
    setText(d_temp_, buf);
    setTextColor(d_temp_, t.value >= 105.0f ? kErr : kText);
  } else {
    setText(d_temp_, "--");
    setTextColor(d_temp_, kDim);
  }

  // --- tensao: ECU (PID 42) se valida; senao a do adaptador (AT RV). A origem fica no titulo ---
  const Reading& ve = snap_.readings[(int)Param::EcuVoltage];
  const Reading& va = snap_.readings[(int)Param::AdapterVoltage];
  if (ve.quality(now_, paramInfo(Param::EcuVoltage).stale_ms) == Quality::Valid) {
    snprintf(buf, sizeof buf, "%.1f V", ve.value);
    setText(d_volt_title_, "Tensão (ECU)");
    setText(d_volt_, buf);
    setTextColor(d_volt_, kText);
  } else if (va.quality(now_, paramInfo(Param::AdapterVoltage).stale_ms) == Quality::Valid) {
    snprintf(buf, sizeof buf, "%.1f V", va.value);
    setText(d_volt_title_, "Tensão (adaptador)");
    setText(d_volt_, buf);
    setTextColor(d_volt_, kText);
  } else {
    setText(d_volt_title_, "Tensão");
    setText(d_volt_, "--");
    setTextColor(d_volt_, kDim);
  }

  snprintf(buf, sizeof buf, "Brilho\n%d%%", st.brightness_pct);
  setText(d_bright_, buf);
}

}  // namespace civic

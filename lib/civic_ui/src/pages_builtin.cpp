// Paginas internas (nao personalizaveis): diagnostico, ajustes e personalizacao.
#include <algorithm>
#include <cmath>
#include <cstring>

#include "civic/catalog.h"
#include "layout_ui.h"
#include "ui_common.h"

namespace civic {

using namespace ui;

namespace {
constexpr int kRowH = 18;
constexpr int kRowsTop = 66;
constexpr int kColName = 2, kColValue = 132, kColOrigin = 204, kColAge = 244, kColHz = 284;
}  // namespace

// ---------------------------------------------------------------------------------- comuns
void App::onNav(lv_event_t* e) {
  App* self = static_cast<App*>(lv_event_get_user_data(e));
  const char* txt = lv_label_get_text(lv_obj_get_child(lv_event_get_target_obj(e), 0));
  if (!strcmp(txt, "Voltar")) {
    self->pending_id_ = self->return_id_.empty() ? self->layout_->start : self->return_id_;
    if (self->page_ == View::Customize) self->pending_id_ = "@settings";
    lv_timer_ready(self->timer_);
  }
}

void App::onReconnect(lv_event_t* e) {
  App* self = static_cast<App*>(lv_event_get_user_data(e));
  if (self->svc_.request_reconnect) self->svc_.request_reconnect(self->svc_.user);
}

static void makeStatus(lv_obj_t* scr, lv_obj_t** dot, lv_obj_t** txt) {
  *dot = box(scr, 8, 7, 12, 12, kDim, 6);
  *txt = label(scr, fontFor(1), kText, "", 26, 3, 190);
}

// -------------------------------------------------------------------------------- diagnostico
void App::buildDiagnostics() {
  lv_obj_t* s = newScreen();
  makeStatus(s, &st_dot_, &st_link_);
  g_stat_a_ = label(s, fontFor(0), kDim, "", 4, 24, 312);
  g_stat_b_ = label(s, fontFor(0), kDim, "", 4, 37, 312);
  box(s, 0, 51, 320, 14, kPanel, 0);
  label(s, fontFor(0), kDim, "Parâmetro", kColName, 51, 128);
  label(s, fontFor(0), kDim, "Valor", kColValue, 51, 66, LV_TEXT_ALIGN_RIGHT);
  label(s, fontFor(0), kDim, "Origem", kColOrigin, 51, 40);
  label(s, fontFor(0), kDim, "Idade", kColAge, 51, 38, LV_TEXT_ALIGN_RIGHT);
  label(s, fontFor(0), kDim, "Hz", kColHz, 51, 32, LV_TEXT_ALIGN_RIGHT);
  for (int i = 0; i < kDiagRows; ++i) {
    const int y = kRowsTop + i * kRowH;
    DiagRow& r = g_row_[i];
    r.name = label(s, fontFor(0), kText, "", kColName, y, 128);
    r.value = label(s, fontFor(0), kText, "", kColValue, y, 66, LV_TEXT_ALIGN_RIGHT);
    r.origin = label(s, fontFor(0), kDim, "", kColOrigin, y, 40);
    r.age = label(s, fontFor(0), kDim, "", kColAge, y, 38, LV_TEXT_ALIGN_RIGHT);
    r.hz = label(s, fontFor(0), kDim, "", kColHz, y, 32, LV_TEXT_ALIGN_RIGHT);
  }
  button(s, 4, 196, 90, 42, "Voltar", onNav, this);
  lv_obj_t* pb = button(s, 98, 196, 120, 42, "Pág. 1/1", onDiagPage, this);
  g_pagebtn_ = lv_obj_get_child(pb, 0);
  button(s, 222, 196, 94, 42, "Reconectar", onReconnect, this);
  swapScreen(s);
}

void App::onDiagPage(lv_event_t* e) {
  App* self = static_cast<App*>(lv_event_get_user_data(e));
  self->g_page_++;  // o numero de paginas e recalculado na atualizacao
  self->update();
}

void App::updateDiagnostics() {
  updateStatusBar();
  char a[96], b[96];
  const uint32_t since = (uint32_t)(now_ - snap_.link_since_ms) / 1000;
  if (snap_.ecu_latency.count == 0) {
    snprintf(a, sizeof a, "Lat. ECU -- · adapt. %u ms · %.1f cons./s", (unsigned)std::lround(snap_.adapter_latency.ema_ms), snap_.queries_per_s);
  } else {
    snprintf(a, sizeof a, "Lat. ECU %u ms (máx %u) · adapt. %u ms · %.1f cons./s", (unsigned)std::lround(snap_.ecu_latency.ema_ms),
             (unsigned)snap_.ecu_latency.max_ms, (unsigned)std::lround(snap_.adapter_latency.ema_ms), snap_.queries_per_s);
  }
  snprintf(b, sizeof b, "estado há %us · tent. %u · falhas %u · timeouts %u", (unsigned)since, (unsigned)snap_.connect_attempts,
           (unsigned)snap_.queries_failed, (unsigned)snap_.timeouts);
  setText(g_stat_a_, a);
  setText(g_stat_b_, b);

  // ordem: com leitura/disponiveis primeiro, depois sem dado, nao suportados por ultimo (catalogo completo, sem lista fixa)
  int order[kParamCount];
  int n = 0;
  auto rank = [&](int i) {
    const Quality q = snap_.readings[i].quality(now_, staleMs(static_cast<Param>(i)));
    return q == Quality::Valid ? 0 : q == Quality::Stale ? 1 : q == Quality::NoData ? 2 : 3;
  };
  for (int i = 0; i < kParamCount; ++i) order[n++] = i;
  std::stable_sort(order, order + n, [&](int x, int y) { return rank(x) < rank(y); });

  const int pages = (n + kDiagRows - 1) / kDiagRows;
  if (g_page_ >= pages) g_page_ = 0;
  char pg[16];
  snprintf(pg, sizeof pg, "Pág. %d/%d", g_page_ + 1, pages);
  setText(g_pagebtn_, pg);

  for (int i = 0; i < kDiagRows; ++i) {
    DiagRow& r = g_row_[i];
    const int pos = g_page_ * kDiagRows + i;
    const bool present = pos < n;
    setHidden(r.name, !present);
    setHidden(r.value, !present);
    setHidden(r.origin, !present);
    setHidden(r.age, !present);
    setHidden(r.hz, !present);
    if (!present) continue;
    const int idx = order[pos];
    const ParamInfo& pi = paramInfo(idx);
    const Reading& rd = snap_.readings[idx];
    const Quality q = rd.quality(now_, staleMs(static_cast<Param>(idx)));
    char v[32], ag[16], hz[16];
    uint32_t vcol = kText, acol = kDim;
    ag[0] = hz[0] = '\0';
    switch (q) {
      case Quality::Unsupported: snprintf(v, sizeof v, "N/SUP."); vcol = kDim; break;
      case Quality::NoData: snprintf(v, sizeof v, "sem dado"); vcol = kDim; break;
      default:
        snprintf(v, sizeof v, "%.*f%s%s", pi.decimals, (double)rd.value, pi.unit[0] ? " " : "", pi.unit);
        if (q == Quality::Stale) {
          vcol = kWarn;  // dado antigo: ultimo valor retido, nunca confundido com atual
          acol = kWarn;
        }
        if (pi.source == Source::Ecu || pi.source == Source::Adapter) snprintf(ag, sizeof ag, "%.1fs", (double)rd.ageMs(now_) / 1000.0);
        if (q == Quality::Valid && (pi.source == Source::Ecu || pi.source == Source::Adapter))
          snprintf(hz, sizeof hz, "%.1f", (double)rd.rateHz(now_, staleMs(static_cast<Param>(idx))));
        break;
    }
    setText(r.name, pi.name);
    setText(r.value, v);
    setTextColor(r.value, vcol);
    setText(r.origin, pi.origin);
    setText(r.age, ag);
    setTextColor(r.age, acol);
    setText(r.hz, hz);
  }
}

// ------------------------------------------------------------------------------------- ajustes
void App::buildSettings() {
  lv_obj_t* s = newScreen();
  makeStatus(s, &st_dot_, &st_link_);
  label(s, fontFor(1), kText, "Limite de troca (rpm)", 8, 30, 220);
  lv_obj_t* minus = button(s, 8, 52, 64, 44, "-", onShiftStep, this, fontFor(3));
  s_shift_val_ = label(s, fontFor(3), kText, "", 78, 57, 110, LV_TEXT_ALIGN_CENTER);
  lv_obj_t* plus = button(s, 194, 52, 64, 44, "+", onShiftStep, this, fontFor(3));
  s_shift_note_ = label(s, fontFor(0), kWarn, "", 8, 98, 304);
  lv_obj_add_event_cb(minus, onShiftStep, LV_EVENT_LONG_PRESSED_REPEAT, this);
  lv_obj_add_event_cb(plus, onShiftStep, LV_EVENT_LONG_PRESSED_REPEAT, this);

  label(s, fontFor(1), kText, "Aviso de troca", 8, 120, 160);
  s_switch_ = lv_switch_create(s);
  lv_obj_set_pos(s_switch_, 236, 114);
  lv_obj_set_size(s_switch_, 64, 32);
  lv_obj_set_style_bg_color(s_switch_, C(kPanelHi), LV_PART_MAIN);
  lv_obj_set_style_bg_color(s_switch_, C(kAccent), (lv_style_selector_t)LV_PART_INDICATOR | LV_STATE_CHECKED);
  lv_obj_set_style_bg_color(s_switch_, C(kText), LV_PART_KNOB);
  lv_obj_add_event_cb(s_switch_, onShiftSwitch, LV_EVENT_VALUE_CHANGED, this);

  label(s, fontFor(1), kText, "Brilho", 8, 156, 70);
  s_slider_ = lv_slider_create(s);
  lv_obj_set_pos(s_slider_, 84, 164);
  lv_obj_set_size(s_slider_, 150, 14);
  lv_slider_set_range(s_slider_, kBrightnessMin, kBrightnessMax);
  lv_obj_set_style_bg_color(s_slider_, C(kPanelHi), LV_PART_MAIN);
  lv_obj_set_style_bg_color(s_slider_, C(kAccent), LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(s_slider_, C(kText), LV_PART_KNOB);
  lv_obj_set_style_pad_all(s_slider_, 6, LV_PART_KNOB);
  lv_obj_add_event_cb(s_slider_, onBrightSlider, LV_EVENT_VALUE_CHANGED, this);
  s_bright_val_ = label(s, fontFor(1), kDim, "", 248, 156, 64, LV_TEXT_ALIGN_RIGHT);

  button(s, 4, 198, 80, 40, "Voltar", onNav, this);
  button(s, 88, 198, 112, 40, "Personalizar", onCustomize, this);
  button(s, 204, 198, 112, 40, "Reconectar", onReconnect, this);
  swapScreen(s);
}

void App::onCustomize(lv_event_t* e) {
  App* self = static_cast<App*>(lv_event_get_user_data(e));
  self->pending_id_ = "@customize";
  lv_timer_ready(self->timer_);
}

void App::onShiftStep(lv_event_t* e) {
  App* self = static_cast<App*>(lv_event_get_user_data(e));
  const bool plus = lv_label_get_text(lv_obj_get_child(lv_event_get_target_obj(e), 0))[0] == '+';
  const int cur = self->settings_.get().shift_rpm;
  int next = cur + (plus ? (int)kShiftRpmStep : -(int)kShiftRpmStep);
  next = std::max<int>(kShiftRpmMin, std::min<int>(kShiftRpmMax, next));
  self->settings_.setShiftRpm((uint16_t)next, self->now_);
  self->update();
}

void App::onShiftSwitch(lv_event_t* e) {
  App* self = static_cast<App*>(lv_event_get_user_data(e));
  self->settings_.setShiftEnabled(lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED), self->now_);
  self->update();
}

void App::onBrightSlider(lv_event_t* e) {
  App* self = static_cast<App*>(lv_event_get_user_data(e));
  self->settings_.setBrightness((uint8_t)lv_slider_get_value(lv_event_get_target_obj(e)), self->now_);
  self->applyBrightness(self->settings_.get().brightness_pct);
  self->update();
}

void App::updateSettings() {
  updateStatusBar();
  const Settings& st = settings_.get();
  char buf[48];
  snprintf(buf, sizeof buf, "%u", (unsigned)st.shift_rpm);
  setText(s_shift_val_, buf);
  setText(s_shift_note_, st.shift_user_set ? "Definido por você. Apaga 200 rpm abaixo do limite." : "DEMONSTRATIVO: ajuste ao seu limite de troca.");
  setTextColor(s_shift_note_, st.shift_user_set ? kDim : kWarn);
  const bool checked = lv_obj_has_state(s_switch_, LV_STATE_CHECKED);
  if (checked != st.shift_enabled) {
    if (st.shift_enabled) lv_obj_add_state(s_switch_, LV_STATE_CHECKED);
    else lv_obj_remove_state(s_switch_, LV_STATE_CHECKED);
  }
  if (lv_slider_get_value(s_slider_) != st.brightness_pct && !lv_obj_has_state(s_slider_, LV_STATE_PRESSED))
    lv_slider_set_value(s_slider_, st.brightness_pct, LV_ANIM_OFF);
  snprintf(buf, sizeof buf, "%u%%", (unsigned)st.brightness_pct);
  setText(s_bright_val_, buf);
}

// -------------------------------------------------------------------------------- personalizar
void App::buildCustomize() {
  lv_obj_t* s = newScreen();
  makeStatus(s, &st_dot_, &st_link_);
  label(s, fontFor(2), kText, "Personalizar", 8, 24, 200);
  if (customizing_) {
    label(s, fontFor(1), kDim, "Wi-Fi", 8, 50, 70);
    label(s, fontFor(1), kText, cinfo_.ssid, 84, 50, 228);
    label(s, fontFor(1), kDim, "Senha", 8, 70, 70);
    label(s, fontFor(1), kText, cinfo_.password, 84, 70, 228);
    label(s, fontFor(1), kDim, "Abrir", 8, 90, 70);
    label(s, fontFor(1), kAccent, cinfo_.url, 84, 90, 228);
    lv_obj_t* note = label(s, fontFor(0), kDim, "Conecte o celular ou PC à rede acima e abra o endereço no navegador.", 8, 116, 304);
    lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
    c_obd_ = label(s, fontFor(0), kWarn, "", 8, 144, 304);
    lv_label_set_long_mode(c_obd_, LV_LABEL_LONG_WRAP);
    label(s, fontFor(1), kText, "Manter OBD ativo", 8, 172, 200);
    c_switch_ = lv_switch_create(s);
    lv_obj_set_pos(c_switch_, 244, 166);
    lv_obj_set_size(c_switch_, 56, 28);
    lv_obj_set_style_bg_color(c_switch_, C(kPanelHi), LV_PART_MAIN);
    lv_obj_set_style_bg_color(c_switch_, C(kAccent), (lv_style_selector_t)LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(c_switch_, C(kText), LV_PART_KNOB);
    lv_obj_add_event_cb(c_switch_, onKeepObd, LV_EVENT_VALUE_CHANGED, this);
    button(s, 4, 198, 312, 40, "Sair da personalização", [](lv_event_t* e) {
      App* self = static_cast<App*>(lv_event_get_user_data(e));
      self->pending_id_ = "@exit";
      lv_timer_ready(self->timer_);
    }, this, fontFor(1), kPanelHi);
  } else {
    label(s, fontFor(1), kErr, "Não foi possível iniciar.", 8, 60, 304);
    label(s, fontFor(0), kDim, cinfo_.note[0] ? cinfo_.note : "Verifique a memória e tente novamente.", 8, 86, 304);
    button(s, 4, 198, 312, 40, "Voltar", onNav, this);
  }
  swapScreen(s);
}

void App::onKeepObd(lv_event_t* e) {
  App* self = static_cast<App*>(lv_event_get_user_data(e));
  bool keep = lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED);
  const int kb = self->svc_.heap_kb ? self->svc_.heap_kb(self->svc_.user) : -1;
  if (keep && kb >= 0 && kb < 70) {  // memoria insuficiente para manter Bluetooth + Wi-Fi: recusa em vez de arriscar
    lv_obj_remove_state(lv_event_get_target_obj(e), LV_STATE_CHECKED);
    keep = false;
  }
  self->keep_obd_ = keep;
  if (self->svc_.set_obd_paused) self->svc_.set_obd_paused(self->svc_.user, !keep);
  self->update();
}

void App::updateCustomize() {
  updateStatusBar();
  if (!c_obd_) return;
  if (keep_obd_) setText(c_obd_, "OBD ativo (experimental): Wi-Fi e Bluetooth dividem o rádio; a latência pode piorar.");
  else setText(c_obd_, "OBD pausado durante a edição; volta ao sair.");
}

}  // namespace civic

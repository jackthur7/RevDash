// Diagnostico: parametros realmente disponiveis, origem, idade das leituras e frequencia efetiva.
#include <cmath>

#include "civic_ui/app.h"
#include "ui_common.h"

namespace civic {

using namespace ui;

namespace {
constexpr int kRowH = 18;
constexpr int kRowsTop = 66;
constexpr int kColName = 2, kColValue = 132, kColOrigin = 204, kColAge = 244, kColHz = 284;
}  // namespace

void App::buildDiagnostics() {
  lv_obj_t* s = newScreen();
  scr_[(int)Page::Diagnostics] = s;
  bar_[(int)Page::Diagnostics] = makeStatusBar(s, nullptr);

  g_stat_a_ = label(s, &civic_font_12, kDim, "", 4, 24, 312);
  g_stat_b_ = label(s, &civic_font_12, kDim, "", 4, 37, 312);

  // cabecalho da tabela
  box(s, 0, 51, 320, 14, kPanel, 0);
  label(s, &civic_font_12, kDim, "Parâmetro", kColName, 51, 128);
  label(s, &civic_font_12, kDim, "Valor", kColValue, 51, 66, LV_TEXT_ALIGN_RIGHT);
  label(s, &civic_font_12, kDim, "Origem", kColOrigin, 51, 40);
  label(s, &civic_font_12, kDim, "Idade", kColAge, 51, 38, LV_TEXT_ALIGN_RIGHT);
  label(s, &civic_font_12, kDim, "Hz", kColHz, 51, 32, LV_TEXT_ALIGN_RIGHT);

  for (int i = 0; i < kDiagRows; ++i) {
    const int y = kRowsTop + i * kRowH;
    DiagRow& r = g_row_[i];
    r.name = label(s, &civic_font_12, kText, "", kColName, y, 128);
    r.value = label(s, &civic_font_12, kText, "", kColValue, y, 66, LV_TEXT_ALIGN_RIGHT);
    r.origin = label(s, &civic_font_12, kDim, "", kColOrigin, y, 40);
    r.age = label(s, &civic_font_12, kDim, "", kColAge, y, 38, LV_TEXT_ALIGN_RIGHT);
    r.hz = label(s, &civic_font_12, kDim, "", kColHz, y, 32, LV_TEXT_ALIGN_RIGHT);
  }

  makeNavButton(s, 4, 196, 90, 42, "Voltar", onNav);
  lv_obj_t* pb = button(s, 98, 196, 120, 42, "Pág. 1/2", onDiagPage, this);
  g_pagebtn_ = lv_obj_get_child(pb, 0);
  button(s, 222, 196, 94, 42, "Reconectar", onReconnect, this, &civic_font_16);
}

void App::onDiagPage(lv_event_t* e) {
  App* self = static_cast<App*>(lv_event_get_user_data(e));
  const int pages = (kParamCount + kDiagRows - 1) / kDiagRows;
  self->g_page_ = (uint8_t)((self->g_page_ + 1) % pages);
  self->update();
}

void App::onReconnect(lv_event_t* e) {
  App* self = static_cast<App*>(lv_event_get_user_data(e));
  if (self->svc_.request_reconnect) self->svc_.request_reconnect(self->svc_.user);
}

void App::updateDiagnostics() {
  updateStatusBar(bar_[(int)Page::Diagnostics]);
  char a[96], b[96];

  const uint32_t since = (uint32_t)(now_ - snap_.link_since_ms) / 1000;
  snprintf(a, sizeof a, "Lat. ECU %u ms (máx %u) · adapt. %u ms · %.1f cons./s",
           (unsigned)std::lround(snap_.ecu_latency.ema_ms), (unsigned)snap_.ecu_latency.max_ms,
           (unsigned)std::lround(snap_.adapter_latency.ema_ms), snap_.queries_per_s);
  if (snap_.ecu_latency.count == 0) {
    snprintf(a, sizeof a, "Lat. ECU -- · adapt. %u ms · %.1f cons./s", (unsigned)std::lround(snap_.adapter_latency.ema_ms),
             snap_.queries_per_s);
  }
  snprintf(b, sizeof b, "estado há %us · tent. %u · falhas %u · timeouts %u", (unsigned)since,
           (unsigned)snap_.connect_attempts, (unsigned)snap_.queries_failed, (unsigned)snap_.timeouts);
  setText(g_stat_a_, a);
  setText(g_stat_b_, b);

  const int pages = (kParamCount + kDiagRows - 1) / kDiagRows;
  char pg[16];
  snprintf(pg, sizeof pg, "Pág. %d/%d", g_page_ + 1, pages);
  setText(g_pagebtn_, pg);

  for (int i = 0; i < kDiagRows; ++i) {
    DiagRow& r = g_row_[i];
    const int idx = g_page_ * kDiagRows + i;
    const bool present = idx < kParamCount;
    setHidden(r.name, !present);
    setHidden(r.value, !present);
    setHidden(r.origin, !present);
    setHidden(r.age, !present);
    setHidden(r.hz, !present);
    if (!present) continue;

    const ParamInfo& pi = paramInfo(idx);
    const Reading& rd = snap_.readings[idx];
    const Quality q = rd.quality(now_, pi.stale_ms);
    char v[32], ag[16], hz[16];
    uint32_t vcol = kText, acol = kDim;
    ag[0] = hz[0] = '\0';
    switch (q) {
      case Quality::Unsupported:
        snprintf(v, sizeof v, "N/SUP.");
        vcol = kDim;
        break;
      case Quality::NoData:
        snprintf(v, sizeof v, "sem dado");
        vcol = kDim;
        break;
      default:
        snprintf(v, sizeof v, "%.*f%s%s", pi.decimals, rd.value, pi.unit[0] ? " " : "", pi.unit);
        if (q == Quality::Stale) {
          vcol = kWarn;  // dado antigo: ultimo valor retido, nunca confundido com atual
          acol = kWarn;
        }
        snprintf(ag, sizeof ag, "%.1fs", (double)rd.ageMs(now_) / 1000.0);
        if (q == Quality::Valid) snprintf(hz, sizeof hz, "%.1f", (double)rd.rateHz(now_, pi.stale_ms));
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

}  // namespace civic

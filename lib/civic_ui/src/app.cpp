#include "civic_ui/app.h"

#include <condition_variable>
#include <deque>
#include <mutex>

#include "civic/catalog.h"
#include "layout_ui.h"
#include "ui_common.h"

namespace civic {

using namespace ui;

namespace {
constexpr uint32_t kUpdateMs = 50;  // periodo da atualizacao da UI (nao e a taxa de aquisicao)

void setPalette(const Style& s) {
  Palette& p = pal();
  p.bg = s.bg; p.panel = s.panel; p.panelHi = s.panel_hi; p.text = s.text; p.dim = s.dim;
  p.ok = s.ok; p.warn = s.warn; p.err = s.err; p.info = s.info; p.accent = s.accent;
}
}  // namespace

// ============================================================================ LayoutBridge
struct LayoutBridge::Cmd {
  int kind = 0;  // 0 aplicar, 1 reverter
  Layout layout;
  bool persistent = false;
  bool done = false;
  bool ok = true;
  std::string err;
};
struct LayoutBridge::Impl {
  std::mutex m;
  std::condition_variable cv;
  std::deque<std::shared_ptr<Cmd>> q;
};
std::shared_ptr<LayoutBridge::Impl> LayoutBridge::makeImpl() { return std::make_shared<Impl>(); }

bool LayoutBridge::applyLayout(const Layout& l, bool persistent, std::string& err) {
  if (!app_) {
    err = "interface ainda não iniciada";
    return false;
  }
  if (direct_) return app_->applyLayoutNow(l, persistent, err);
  auto c = std::make_shared<Cmd>();
  c->layout = l;
  c->persistent = persistent;
  std::unique_lock<std::mutex> lk(impl_->m);
  impl_->q.push_back(c);
  if (!impl_->cv.wait_for(lk, std::chrono::seconds(4), [&] { return c->done; })) {
    err = "a tela não respondeu a tempo";
    c->kind = 2;  // descartado
    return false;
  }
  err = c->err;
  return c->ok;
}

void LayoutBridge::revertPreview() {
  if (!app_) return;
  if (direct_) {
    app_->revertPreviewNow();
    return;
  }
  auto c = std::make_shared<Cmd>();
  c->kind = 1;
  std::unique_lock<std::mutex> lk(impl_->m);
  impl_->q.push_back(c);
  impl_->cv.wait_for(lk, std::chrono::seconds(4), [&] { return c->done; });
}

void LayoutBridge::service(App& app) {
  for (;;) {
    std::shared_ptr<Cmd> c;
    {
      std::lock_guard<std::mutex> g(impl_->m);
      if (impl_->q.empty()) break;
      c = impl_->q.front();
      impl_->q.pop_front();
    }
    if (c->kind == 0) c->ok = app.applyLayoutNow(c->layout, c->persistent, c->err);
    else if (c->kind == 1) app.revertPreviewNow();
    {
      std::lock_guard<std::mutex> g(impl_->m);
      c->done = true;
    }
    impl_->cv.notify_all();
  }
  if (exit_requested_) {
    exit_requested_ = false;
    app.exitCustomizeNow();
  }
}

// ==================================================================================== App
App::App(VehicleStore& store, SettingsManager& settings, const UiServices& svc, bool simulated)
    : store_(store), settings_(settings), svc_(svc), simulated_(simulated), boot_(theme::kSplashMs) {
  layout_ = std::make_shared<const Layout>(defaultLayout());
  saved_ = layout_;
}

App::~App() = default;

void App::setLayout(const Layout& l) {
  layout_ = std::make_shared<const Layout>(l);
  saved_ = layout_;
}

void App::attachBridge(LayoutBridge* b) {
  bridge_ = b;
  if (b) b->app_ = this;
}

uint8_t App::frameIndex() const { return rt_ && rt_->anim ? rt_->anim->frameIndex() : 0; }
bool App::frameNeutral() const { return rt_ && rt_->anim ? rt_->anim->frameNeutral() : false; }
const char* App::rpmText() const { return rt_ && rt_->rpm_label ? lv_label_get_text(rt_->rpm_label) : ""; }

lv_obj_t* App::newScreen() {
  lv_obj_t* s = lv_obj_create(nullptr);
  lv_obj_remove_flag(s, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(s, C(kBg), 0);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
  lv_obj_set_style_pad_all(s, 0, 0);
  lv_obj_set_style_border_width(s, 0, 0);
  return s;
}

void App::swapScreen(lv_obj_t* scr) {
  lv_obj_t* old = scr_;
  scr_ = scr;
  lv_screen_load(scr);
  if (old && old != scr) lv_obj_delete(old);  // a tela anterior deixa de ocupar RAM
}

void App::begin() {
  setPalette(layout_->style);
  if (fs_) registerMediaFs(fs_);
  boot_ = BootSequence(boot_override_ms_ ? boot_override_ms_ : layout_->splash.ms);

  // aviso de troca e indicacao de simulacao na camada superior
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
  o_banner_ = box(top, 36, 0, 188, 30, kErr, 8);
  o_text_ = label(o_banner_, fontFor(2), kText, "TROCAR!", 0, 4, 188, LV_TEXT_ALIGN_CENTER);
  lv_obj_add_flag(o_banner_, LV_OBJ_FLAG_HIDDEN);
  o_sim_ = box(top, 230, 3, 86, 19, 0xFFB300, 4);
  label(o_sim_, fontFor(0), 0x000000, "SIMULAÇÃO", 0, 2, 86, LV_TEXT_ALIGN_CENTER);
  lv_obj_add_flag(o_sim_, LV_OBJ_FLAG_HIDDEN);  // so apos a apresentacao

  now_ = svc_.now_ms ? svc_.now_ms(svc_.user) : 0;
  boot_.start(now_);
  page_ = View::Boot;
  cur_id_ = "@boot";
  buildBoot();
  recomputeWanted();
  timer_ = lv_timer_create(onTimer, kUpdateMs, this);
}

void App::onTimer(lv_timer_t* t) { static_cast<App*>(lv_timer_get_user_data(t))->update(); }

// ------------------------------------------------------------------------------- apresentacao
void App::buildBoot() {
  lv_obj_t* s = newScreen();
  lv_obj_add_flag(s, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(s, onBootPressed, LV_EVENT_PRESSED, this);
  const Splash& sp = layout_->splash;
  const bool two = !sp.right.empty();
  auto put = [&](const std::string& src, int dx) {
    lv_obj_t* img = lv_image_create(s);
    lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
    if (src == "builtin:honda") lv_image_set_src(img, &img_boot_honda);
    else if (src == "builtin:gengar") lv_image_set_src(img, &img_boot_gengar);
    else if (src.rfind("file:", 0) == 0) lv_image_set_src(img, ("R:/" + src.substr(5)).c_str());
    lv_obj_align(img, LV_ALIGN_CENTER, dx, theme::kSplashY);
  };
  put(sp.left, two ? theme::kSplashLeftX : 0);
  if (two) put(sp.right, theme::kSplashRightX);
  scr_ = nullptr;
  swapScreen(s);
}

void App::onBootPressed(lv_event_t* e) {
  App* self = static_cast<App*>(lv_event_get_user_data(e));
  if (self->boot_.onTouch()) {
    // Consome o toque: o painel so reage depois que o dedo for solto.
    lv_indev_t* indev = lv_indev_active();
    if (indev) lv_indev_wait_release(indev);
    self->pending_id_ = self->layout_->start;
    lv_timer_ready(self->timer_);
  }
}

// ------------------------------------------------------------------------------------ paginas
void App::buildPage(const std::string& id) {
  const Page* p = layout_->findPage(id);
  if (!p) p = layout_->findPage(layout_->start);
  if (!p) p = &layout_->pages.front();
  std::unique_ptr<PageRt> rt = buildLayoutPage(*this, *layout_, *p);
  std::unique_ptr<PageRt> old = std::move(rt_);
  rt_ = std::move(rt);
  lv_obj_t* oldscr = scr_;
  scr_ = rt_->scr;
  lv_screen_load(scr_);
  if (oldscr && oldscr != scr_) lv_obj_delete(oldscr);
  cur_id_ = p->id;
  return_id_ = p->id;
  page_ = View::Layout;
}

void App::showPageId(const std::string& id) {
  pending_id_.clear();
  if (id == "@diag") {
    rt_.reset();
    g_page_ = 0;
    buildDiagnostics();
    page_ = View::Diagnostics;
    cur_id_ = id;
  } else if (id == "@settings") {
    rt_.reset();
    buildSettings();
    page_ = View::Settings;
    cur_id_ = id;
  } else if (id == "@customize") {
    rt_.reset();
    if (!customizing_) startCustomize();
    buildCustomize();
    page_ = View::Customize;
    cur_id_ = id;
  } else {
    buildPage(id);
  }
  recomputeWanted();
  update();
}

void App::dispatchAction(const std::string& a) {
  if (a == "home") pending_id_ = layout_->start;
  else if (a.rfind("page:", 0) == 0) pending_id_ = a.substr(5);
  else if (a == "diag") pending_id_ = "@diag";
  else if (a == "settings") pending_id_ = "@settings";
  else if (a == "reconnect") {
    if (svc_.request_reconnect) svc_.request_reconnect(svc_.user);
  } else if (a == "brightness") {
    static const uint8_t steps[] = {20, 40, 60, 80, 100};
    const uint8_t cur = settings_.get().brightness_pct;
    uint8_t next = steps[0];
    for (uint8_t v : steps) {
      if (v > cur) {
        next = v;
        break;
      }
    }
    settings_.setBrightness(next, now_);
    applyBrightness(settings_.get().brightness_pct);
  }
  if (timer_) lv_timer_ready(timer_);
}

void App::goPending() {
  if (pending_id_ == "@exit") {
    pending_id_.clear();
    exitCustomizeNow();
    return;
  }
  if (pending_id_.empty()) return;
  const std::string id = pending_id_;
  showPageId(id);
}

void App::applyBrightness(uint8_t pct) {
  if (svc_.set_backlight) svc_.set_backlight(svc_.user, pct);
}

// ------------------------------------------------------------------------------ layout em uso
void App::recomputeWanted() {
  uint64_t m = 1ull;
  if (cur_id_ == "@diag") {
    m = ~0ull;  // o diagnostico mostra tudo: consulta todos os itens suportados enquanto estiver aberto
  } else {
    for (const Page& p : layout_->pages) {
      for (const Widget& w : p.widgets) {
        const int i = paramIndexByKey(w.item.c_str());
        if (i >= 0) m |= 1ull << i;
      }
    }
    m = withDependencies(m);
  }
  wanted_ = m;
  if (svc_.set_wanted) svc_.set_wanted(svc_.user, m);
}

bool App::applyLayoutNow(const Layout& l, bool persistent, std::string& err) {
  Report rep;
  ValidateCtx ctx;
  ctx.files = fs_;
  validateLayout(l, ctx, rep);
  if (!rep.ok()) {
    err = rep.issues.empty() ? "layout inválido" : rep.issues.front().msg;
    return false;
  }
  layout_ = std::make_shared<const Layout>(l);
  if (persistent) {
    saved_ = layout_;
    preview_ = false;
  } else {
    preview_ = true;
  }
  setPalette(l.style);
  recomputeWanted();
  if (page_ == View::Layout) {
    std::string id = cur_id_;
    if (!layout_->findPage(id)) id = layout_->start;
    buildPage(id);
    update();
  }
  return true;
}

void App::revertPreviewNow() {
  if (!preview_) return;
  preview_ = false;
  layout_ = saved_;
  setPalette(layout_->style);
  recomputeWanted();
  if (page_ == View::Layout) {
    std::string id = cur_id_;
    if (!layout_->findPage(id)) id = layout_->start;
    buildPage(id);
    update();
  }
}

// ----------------------------------------------------------------------------- personalizacao
void App::startCustomize() {
  cinfo_ = CustomizeInfo();
  bool ok = false;
  if (svc_.customize_start) ok = svc_.customize_start(svc_.user, &cinfo_);
  else snprintf(cinfo_.note, sizeof cinfo_.note, "Personalização indisponível nesta compilação.");
  customizing_ = ok;
  keep_obd_ = false;
  if (ok && svc_.set_obd_paused) svc_.set_obd_paused(svc_.user, true);  // padrao seguro: nao dividir o radio nem a memoria
}

void App::exitCustomizeNow() {
  if (svc_.customize_stop) svc_.customize_stop(svc_.user);  // idempotente: tambem encerra um editor aberto por outro caminho
  if (customizing_) {
    customizing_ = false;
    if (svc_.set_obd_paused) svc_.set_obd_paused(svc_.user, false);
  }
  revertPreviewNow();  // alteracoes nao salvas sao descartadas
  if (page_ == View::Customize) showPageId("@settings");
}

// ----------------------------------------------------------------------------------- atualizacao
void App::pump() {
  if (bridge_) bridge_->service(*this);
}

void App::update() {
  now_ = svc_.now_ms ? svc_.now_ms(svc_.user) : 0;
  pump();
  boot_.update(now_);
  if (boot_.done() && page_ == View::Boot && pending_id_.empty()) pending_id_ = layout_->start;
  goPending();

  if (!brightness_applied_) {
    // liga o backlight so depois do primeiro quadro desenhado (sem lixo na tela)
    applyBrightness(settings_.get().brightness_pct);
    brightness_applied_ = true;
  }

  settings_.service(now_);
  snap_ = store_.snapshot(now_);
  DerivedExtras ex;
  if (svc_.heap_kb) ex.heap_free_kb = svc_.heap_kb(svc_.user);
  fillDerived(snap_, now_, ex);

  const Reading& r = snap_.readings[(int)Param::Rpm];
  rpm_valid_ = r.quality(now_, paramInfo(Param::Rpm).stale_ms) == Quality::Valid;
  rpm_ = rpm_valid_ ? r.value : 0.0f;

  const Settings& st = settings_.get();
  ShiftParams sp;
  sp.enabled = st.shift_enabled;
  sp.shift_rpm = st.shift_rpm;
  sp.hysteresis_rpm = kShiftHysteresisRpm;
  shift_res_ = shift_.update(sp, rpm_valid_, rpm_);

  updateOverlay();
  switch (page_) {
    case View::Layout:
      if (rt_) {
        UiCtx c;
        c.snap = &snap_;
        c.now = now_;
        c.settings = &st;
        c.shift = shift_res_;
        c.rpm_valid = rpm_valid_;
        c.rpm = rpm_;
        c.layout = layout_.get();
        c.app = this;
        for (auto& w : rt_->widgets) w->update(c);
      }
      break;
    case View::Diagnostics: updateDiagnostics(); break;
    case View::Settings: updateSettings(); break;
    case View::Customize: updateCustomize(); break;
    default: break;
  }
}

void App::updateStatusBar() {
  if (!st_dot_) return;
  setBgColor(st_dot_, linkColor(snap_.link));
  setText(st_link_, snap_.paused ? "OBD pausado" : linkText(snap_.link));
  setTextColor(st_link_, snap_.paused ? kWarn : linkColor(snap_.link));
}

void App::updateOverlay() {
  const bool on = shift_res_.active && page_ != View::Boot;
  setHidden(o_frame_, !on);
  setHidden(o_banner_, !on);
  setHidden(o_sim_, !(simulated_ && page_ != View::Boot));
  if (on) {
    const bool phase = ((now_ / 160) & 1) != 0;  // pisca ~3 Hz
    setBgColor(o_banner_, phase ? kErr : kWarn);
    setTextColor(o_text_, phase ? kText : 0x000000);
    lv_obj_set_style_border_color(o_frame_, C(phase ? kErr : kWarn), 0);
  }
}

}  // namespace civic

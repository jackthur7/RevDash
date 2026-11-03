#include "layout_ui.h"

#include <algorithm>
#include <cmath>

#include "civic/catalog.h"

namespace civic {

using namespace ui;

const char* linkText(LinkState s) {
  switch (s) {
    case LinkState::EcuOk: return "ECU comunicando";
    case LinkState::AdapterOnly: return "Adaptador sem ECU";
    case LinkState::Connecting: return "Conectando...";
    default: return "Desconectado";
  }
}
uint32_t linkColor(LinkState s) {
  switch (s) {
    case LinkState::EcuOk: return kOk;
    case LinkState::AdapterOnly: return kWarn;
    case LinkState::Connecting: return kInfo;
    default: return kErr;
  }
}

namespace {

IFileStore* g_media = nullptr;  // arquivos do usuario (driver "R:" e imagens giradas)

uint32_t pick(int32_t c, uint32_t dflt) { return c == kInherit ? dflt : (uint32_t)c; }

struct Val {
  int idx = -1;
  Quality q = Quality::NoData;
  float v = 0;
  const Reading* r = nullptr;
};

Val getVal(const UiCtx& c, const Widget& w, int idx) {
  Val o;
  o.idx = idx;
  if (idx < 0) return o;
  o.r = &c.snap->readings[idx];
  o.q = o.r->quality(c.now, staleMs(static_cast<Param>(idx)));
  o.v = o.r->value * w.scale + w.offset;
  return o;
}

uint32_t zoneColor(const Widget& w, float v, uint32_t dflt) {
  if (w.zones.empty()) return dflt;
  for (const Zone& z : w.zones) {
    if (v <= z.upto) return pick(z.color, dflt);
  }
  return pick(w.zones.back().color, dflt);
}

std::string fmt(float v, int dec) {
  char b[24];
  if (dec <= 0) snprintf(b, sizeof b, "%ld", std::lround(v));
  else snprintf(b, sizeof b, "%.*f", dec, (double)v);
  return b;
}

lv_obj_t* transparentBox(lv_obj_t* parent, const Widget& w, uint32_t bgcolor, bool filled, int radius) {
  lv_obj_t* o = box(parent, w.x, w.y, w.w, w.h, bgcolor, radius);
  if (!filled) lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
  return o;
}

lv_obj_t* flexRow(lv_obj_t* parent) {
  lv_obj_t* row = lv_obj_create(parent);
  lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(row, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(row, 0, 0);
  lv_obj_set_style_pad_all(row, 0, 0);
  lv_obj_set_style_pad_column(row, 4, 0);
  lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
  return row;
}

const char* hintFor(Quality q) {
  switch (q) {
    case Quality::NoData: return "sem dados";
    case Quality::Unsupported: return "não suportado";
    case Quality::Stale: return "dado antigo";
    default: return "";
  }
}

// ------------------------------------------------------------------------------- Value
struct ValueW : WidgetRt {
  Widget w;
  int idx;
  lv_obj_t *box_ = nullptr, *lbl_ = nullptr, *val_ = nullptr, *unit_ = nullptr, *hint_ = nullptr;
  std::string base_label;
  ValueW(lv_obj_t* parent, const Widget& wi, const Layout& L, const Page& P) : w(wi), idx(paramIndexByKey(wi.item.c_str())) {
    const bool filled = w.bg != kInherit;
    const int padx = filled ? 8 : 0;
    box_ = transparentBox(parent, w, filled ? (uint32_t)w.bg : effectiveBg(L, P, w), filled, 8);
    base_label = w.label;
    if (!w.label.empty()) lbl_ = label(box_, fontFor(0), kDim, w.label.c_str(), padx, filled ? 4 : 0, w.w - 2 * padx);
    lv_obj_t* row = flexRow(box_);
    const lv_align_t al_lbl[3] = {LV_ALIGN_BOTTOM_LEFT, LV_ALIGN_BOTTOM_MID, LV_ALIGN_BOTTOM_RIGHT};
    const lv_align_t al_mid[3] = {LV_ALIGN_LEFT_MID, LV_ALIGN_CENTER, LV_ALIGN_RIGHT_MID};
    const int a = std::min<int>(w.align, 2);
    if (!w.label.empty()) lv_obj_align(row, al_lbl[a], a == 0 ? padx : (a == 2 ? -padx : 0), -3);
    else lv_obj_align(row, al_mid[a], a == 0 ? padx : (a == 2 ? -padx : 0), w.show_state ? -6 : 0);
    val_ = label(row, fontFor(w.size), pick(w.color, kText), "--", 0, 0);
    lv_label_set_long_mode(val_, LV_LABEL_LONG_CLIP);
    unit_ = label(row, fontFor(w.size >= 3 ? 1 : 0), kDim, "", 0, 0);
    if (w.show_state) {
      hint_ = label(box_, fontFor(0), kWarn, "", 0, 0, w.w, LV_TEXT_ALIGN_CENTER);
      lv_obj_align(hint_, LV_ALIGN_BOTTOM_MID, 0, -2);
      lv_obj_add_flag(hint_, LV_OBJ_FLAG_HIDDEN);
    }
  }
  lv_obj_t* primaryLabel() override { return val_; }
  void update(const UiCtx& c) override {
    const Val v = getVal(c, w, idx);
    const ParamInfo* pi = idx >= 0 ? &paramInfo(idx) : nullptr;
    const uint32_t base = pick(w.color, kText);
    if (v.q == Quality::Valid && pi) {
      const int dec = w.decimals >= 0 ? w.decimals : pi->decimals;
      uint32_t col = zoneColor(w, v.v, base);
      if (idx == (int)Param::Rpm && c.shift.active) col = kErr;
      setText(val_, fmt(v.v, dec).c_str());
      setTextColor(val_, col);
      const std::string unit = w.unit_none ? "" : (!w.unit.empty() ? w.unit : std::string(pi->unit));
      setText(unit_, unit.c_str());
      setHidden(unit_, unit.empty());
    } else {
      setText(val_, w.size >= 4 ? "----" : "--");
      setTextColor(val_, kDim);
      setHidden(unit_, true);
    }
    if (lbl_ && w.show_src && v.r && v.r->via != 0xFF && v.r->via < kParamCount) {
      const char* tag = paramInfo(v.r->via).source == Source::Ecu ? "ECU" : "adapt.";
      setText(lbl_, (base_label + " (" + tag + ")").c_str());
    } else if (lbl_) {
      setText(lbl_, base_label.c_str());
    }
    if (hint_) {
      const bool show = v.q != Quality::Valid;
      setHidden(hint_, !show);
      if (show) setText(hint_, idx == (int)Param::Rpm && v.q == Quality::NoData ? "SEM DADOS DE RPM" : hintFor(v.q));
    }
  }
};

// --------------------------------------------------------------------------------- Bar
struct BarW : WidgetRt {
  Widget w;
  int idx;
  lv_obj_t *bar_ = nullptr, *mark_ = nullptr;
  int last_val_ = -1;
  uint32_t last_col_ = 0xFFFFFFFF;
  BarW(lv_obj_t* parent, const Widget& wi) : w(wi), idx(paramIndexByKey(wi.item.c_str())) {
    bar_ = lv_bar_create(parent);
    lv_obj_set_pos(bar_, w.x, w.y);
    lv_obj_set_size(bar_, w.w, w.h);
    lv_bar_set_range(bar_, 0, 1000);
    lv_obj_set_style_bg_color(bar_, C(kPanelHi), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar_, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(bar_, std::min(w.w, w.h) / 3 + 1, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar_, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(bar_, std::min(w.w, w.h) / 3 + 1, LV_PART_INDICATOR);
    lv_bar_set_value(bar_, 0, LV_ANIM_OFF);
    lv_obj_remove_flag(bar_, LV_OBJ_FLAG_CLICKABLE);
    if (w.marker_shift) {
      mark_ = w.vertical || w.h > w.w ? box(parent, w.x - 2, 0, w.w + 4, 3, kText, 1) : box(parent, 0, w.y - 2, 3, w.h + 4, kText, 1);
    }
  }
  void update(const UiCtx& c) override {
    const Val v = getVal(c, w, idx);
    int val = 0;
    uint32_t col = pick(w.accent, kAccent);
    if (v.q == Quality::Valid && w.max > w.min) {
      const float f = std::min(1.0f, std::max(0.0f, (v.v - w.min) / (w.max - w.min)));
      val = (int)(f * 1000.0f);
      col = zoneColor(w, v.v, col);
      if (w.shift_colors && c.settings->shift_enabled) {
        if (c.shift.active) col = kErr;
        else if (v.v >= (float)c.settings->shift_rpm - 500.0f) col = kWarn;
      }
    }
    if (val != last_val_) {
      lv_bar_set_value(bar_, val, LV_ANIM_OFF);
      last_val_ = val;
    }
    if (col != last_col_) {
      lv_obj_set_style_bg_color(bar_, C(col), LV_PART_INDICATOR);
      last_col_ = col;
    }
    if (mark_ && w.max > w.min) {
      const float f = std::min(1.0f, std::max(0.0f, ((float)c.settings->shift_rpm - w.min) / (w.max - w.min)));
      if (w.vertical || w.h > w.w) lv_obj_set_y(mark_, w.y + w.h - (int)(f * (float)w.h) - 1);
      else lv_obj_set_x(mark_, w.x + (int)(f * (float)w.w) - 1);
    }
  }
};

// ------------------------------------------------------------------------------- Gauge
struct GaugeW : WidgetRt {
  Widget w;
  int idx;
  lv_obj_t *arc_ = nullptr, *val_ = nullptr, *lbl_ = nullptr;
  int last_val_ = -1;
  uint32_t last_col_ = 0xFFFFFFFF;
  GaugeW(lv_obj_t* parent, const Widget& wi) : w(wi), idx(paramIndexByKey(wi.item.c_str())) {
    const int d = std::min(w.w, w.h);
    arc_ = lv_arc_create(parent);
    lv_obj_set_pos(arc_, w.x + (w.w - d) / 2, w.y + (w.h - d) / 2);
    lv_obj_set_size(arc_, d, d);
    lv_arc_set_rotation(arc_, 135);
    lv_arc_set_bg_angles(arc_, 0, 270);
    lv_arc_set_range(arc_, 0, 1000);
    lv_arc_set_value(arc_, 0);
    lv_obj_remove_style(arc_, nullptr, LV_PART_KNOB);
    lv_obj_remove_flag(arc_, LV_OBJ_FLAG_CLICKABLE);
    const int thick = std::max(6, d / 9);
    lv_obj_set_style_arc_width(arc_, thick, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc_, thick, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc_, C(kPanelHi), LV_PART_MAIN);
    val_ = label(parent, fontFor(w.size), pick(w.color, kText), "--", w.x, w.y + w.h / 2 - fontPx() / 2 - (w.label.empty() ? 0 : 6), w.w, LV_TEXT_ALIGN_CENTER);
    if (!w.label.empty()) lbl_ = label(parent, fontFor(0), kDim, w.label.c_str(), w.x, w.y + w.h / 2 + fontPx() / 2 - 4, w.w, LV_TEXT_ALIGN_CENTER);
  }
  int fontPx() const { return kFontPx[std::min<int>(w.size, kFontSizes - 1)]; }
  void update(const UiCtx& c) override {
    const Val v = getVal(c, w, idx);
    const ParamInfo* pi = idx >= 0 ? &paramInfo(idx) : nullptr;
    int val = 0;
    uint32_t col = pick(w.accent, kAccent);
    if (v.q == Quality::Valid && pi && w.max > w.min) {
      const float f = std::min(1.0f, std::max(0.0f, (v.v - w.min) / (w.max - w.min)));
      val = (int)(f * 1000.0f);
      col = zoneColor(w, v.v, col);
      setText(val_, fmt(v.v, w.decimals >= 0 ? w.decimals : pi->decimals).c_str());
      setTextColor(val_, pick(w.color, kText));
    } else {
      setText(val_, w.size >= 4 ? "----" : "--");
      setTextColor(val_, kDim);
    }
    if (val != last_val_) {
      lv_arc_set_value(arc_, val);
      last_val_ = val;
    }
    if (col != last_col_) {
      lv_obj_set_style_arc_color(arc_, C(col), LV_PART_INDICATOR);
      last_col_ = col;
    }
  }
};

// -------------------------------------------------------------------------------- Text
struct TextW : WidgetRt {
  TextW(lv_obj_t* parent, const Widget& w) {
    const lv_text_align_t al[3] = {LV_TEXT_ALIGN_LEFT, LV_TEXT_ALIGN_CENTER, LV_TEXT_ALIGN_RIGHT};
    lv_obj_t* l = label(parent, fontFor(std::min<int>(w.size, 3)), pick(w.color, kText), w.label.c_str(), w.x, w.y, w.w, al[std::min<int>(w.align, 2)]);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_height(l, w.h);
  }
  void update(const UiCtx&) override {}
};

// ------------------------------------------------------------------------------- Image

// Imagem de ARQUIVO (.bin do usuario) dentro de um instrumento. O LVGL le esses arquivos em modo "stream"
// (linha a linha, sem ocupar RAM), mas o desenho girado exige a imagem inteira na memoria: por isso, quando
// ha rotacao, o quadro e lido para um buffer (limitado a kMaxRotImgBytes; acima disso desenha sem girar).
// Imagens embutidas (flash) giram direto, sem buffer. A rotacao e em torno do centro do instrumento.
struct ImgSlot {
  lv_obj_t* box = nullptr;
  lv_obj_t* img = nullptr;
  int rot = 0;
  std::vector<uint8_t> buf;
  lv_image_dsc_t dsc;
  bool in_ram = false;

  void init(lv_obj_t* b, lv_obj_t* i, int r) {
    box = b;
    img = i;
    rot = r;
    memset(&dsc, 0, sizeof dsc);
    if (rot != 0) {
      // O conteudo girado sai da caixa: sem isso o LVGL recorta o desenho nos limites do pai.
      lv_obj_add_flag(box, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
      lv_obj_add_event_cb(box, extSizeCb, LV_EVENT_REFR_EXT_DRAW_SIZE, nullptr);
      lv_obj_refresh_ext_draw_size(box);
    }
  }
  static void extSizeCb(lv_event_t* e) {
    lv_obj_t* o = lv_event_get_target_obj(e);
    int32_t* sz = static_cast<int32_t*>(lv_event_get_param(e));
    const int32_t half_diag = (int32_t)(std::sqrt((double)lv_obj_get_width(o) * lv_obj_get_width(o) + (double)lv_obj_get_height(o) * lv_obj_get_height(o)) / 2.0) + 2;
    *sz = std::max(*sz, half_diag);
  }
  bool loadRam(const std::string& name) {
    if (!g_media || !isSafeFileName(name)) return false;
    auto r = g_media->open(name);
    if (!r) return false;
    const size_t sz = r->size();
    if (sz <= 12 || sz > kMaxRotImgBytes + 12) return false;
    buf.resize(sz);
    if (r->readAt(0, buf.data(), sz) != sz) return false;
    const uint8_t* h = buf.data();
    if (h[0] != 0x19 || (h[1] != 0x12 && h[1] != 0x14)) return false;
    if (in_ram) lv_image_cache_drop(&dsc);
    dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    dsc.header.cf = h[1];
    dsc.header.flags = 0;
    dsc.header.w = (uint16_t)(h[4] | (h[5] << 8));
    dsc.header.h = (uint16_t)(h[6] | (h[7] << 8));
    dsc.header.stride = (uint16_t)(h[8] | (h[9] << 8));
    dsc.data_size = (uint32_t)(sz - 12);
    dsc.data = buf.data() + 12;
    return true;
  }
  void setFile(const std::string& name) {
    if (rot != 0 && loadRam(name)) {
      lv_image_set_src(img, &dsc);
      lv_image_set_rotation(img, rot * 10);
      in_ram = true;
    } else {
      in_ram = false;
      lv_image_set_rotation(img, 0);
      lv_image_set_src(img, ("R:/" + name).c_str());
    }
    lv_obj_center(img);
    lv_obj_invalidate(img);
  }
  void setBuiltin(const void* src) {
    lv_image_set_src(img, src);
    if (rot != 0) lv_image_set_rotation(img, rot * 10);
    lv_obj_center(img);
  }
};

struct ImageW : WidgetRt {
  ImgSlot slot;
  ImageW(lv_obj_t* parent, const Widget& w) {
    lv_obj_t* b = transparentBox(parent, w, kBg, false, 0);
    lv_obj_t* img = lv_image_create(b);
    lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
    slot.init(b, img, w.rot);
    if (w.src == "builtin:honda") slot.setBuiltin(&img_boot_honda);
    else if (w.src == "builtin:gengar") slot.setBuiltin(&img_boot_gengar);
    else if (w.src.rfind("file:", 0) == 0) slot.setFile(w.src.substr(5));
  }
  void update(const UiCtx&) override {}
};

// ---------------------------------------------------------------------------------- Seq
// Animacao em sequencia (GIF/video convertidos): o quadro depende do tempo, nao dos dados.
struct SeqW : WidgetRt {
  Widget w;
  ImgSlot slot;
  int shown_ = -1;
  uint32_t t0_ = 0;
  bool started_ = false;
  SeqW(lv_obj_t* parent, const Widget& wi) : w(wi) {
    lv_obj_t* b = transparentBox(parent, w, kBg, false, 0);
    lv_obj_t* img = lv_image_create(b);
    lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
    slot.init(b, img, w.rot);
    setFrame(0);
  }
  void setFrame(int i) {
    slot.setFile(seqFileName(w.anim_name, i));
    shown_ = i;
  }
  uint8_t frameIndex() const override { return (uint8_t)std::max(0, shown_); }
  void update(const UiCtx& c) override {
    if (!started_) {
      t0_ = c.now;
      started_ = true;
    }
    const uint32_t n = std::max<uint32_t>(1, w.frames);
    const int idx = (int)((((uint64_t)(c.now - t0_)) * std::max<uint32_t>(1, w.fps) / 1000) % n);
    if (idx != shown_) setFrame(idx);
  }
};

// ------------------------------------------------------------------------------- Status
struct StatusW : WidgetRt {
  Widget w;
  int idx;
  lv_obj_t *dot_ = nullptr, *txt_ = nullptr;
  StatusW(lv_obj_t* parent, const Widget& wi) : w(wi), idx(paramIndexByKey(wi.item.c_str())) {
    dot_ = box(parent, w.x + 8, w.y + 7, 12, 12, kDim, 6);
    txt_ = label(parent, fontFor(std::min<int>(w.size, 3) == 0 ? 1 : std::min<int>(w.size, 3)), kText, "", w.x + 26, w.y + 3, std::max(10, w.w - 26));
  }
  void update(const UiCtx& c) override {
    if (idx == (int)Param::LinkStateItem || w.item.empty()) {
      setBgColor(dot_, linkColor(c.snap->link));
      setText(txt_, linkText(c.snap->link));
      setTextColor(txt_, linkColor(c.snap->link));
      return;
    }
    const Val v = getVal(c, w, idx);
    uint32_t col = kDim;
    if (v.q == Quality::Valid) col = zoneColor(w, v.v, kOk);
    else if (v.q == Quality::Stale) col = kWarn;
    setBgColor(dot_, col);
    setText(txt_, !w.label.empty() ? w.label.c_str() : (idx >= 0 ? paramInfo(idx).name : ""));
    setTextColor(txt_, col == kDim ? kDim : kText);
  }
};

// ------------------------------------------------------------------------------- Button
struct ButtonW : WidgetRt {
  Widget w;
  App* app;
  lv_obj_t* lbl_ = nullptr;
  ButtonW(lv_obj_t* parent, const Widget& wi, App* a) : w(wi), app(a) {
    lv_obj_t* b = button(parent, w.x, w.y, w.w, w.h, w.label.c_str(), onClick, this, fontFor(std::min<int>(w.size, 3)), w.bg != kInherit ? (uint32_t)w.bg : kPanelHi);
    lbl_ = lv_obj_get_child(b, 0);
    if (w.color != kInherit) lv_obj_set_style_text_color(lbl_, C((uint32_t)w.color), 0);
  }
  static void onClick(lv_event_t* e) {
    ButtonW* self = static_cast<ButtonW*>(lv_event_get_user_data(e));
    self->app->dispatchAction(self->w.action);
  }
  void update(const UiCtx& c) override {
    if (w.action == "brightness") {
      char b[48];
      snprintf(b, sizeof b, "%s\n%d%%", w.label.c_str(), (int)c.settings->brightness_pct);
      setText(lbl_, b);
    }
  }
};

// ----------------------------------------------------------------------------- RpmAnim
struct RpmAnimW : WidgetRt {
  Widget w;
  FrameSelector sel;
  std::vector<uint16_t> bounds;
  uint8_t n = 1;
  lv_obj_t *img_ = nullptr, *hint_ = nullptr, *cap_ = nullptr;
  ImgSlot slot;
  int shown_ = -1;
  bool shown_neutral_ = false;
  RpmAnimW(lv_obj_t* parent, const Widget& wi) : w(wi), bounds(wi.bounds) {
    const bool builtin = w.anim_src == "builtin";
    n = (uint8_t)(builtin ? std::min<int>((int)bounds.size() + 1, kRpmFrameCount) : std::max<int>(1, w.frames));
    sel.configure(bounds.data(), n, w.hyst);
    lv_obj_t* b = transparentBox(parent, w, kBg, false, 0);
    img_ = lv_image_create(b);
    lv_obj_remove_flag(img_, LV_OBJ_FLAG_CLICKABLE);
    slot.init(b, img_, w.rot);
    setFrame(0);
    if (w.show_state) {
      hint_ = label(b, fontFor(1), kWarn, "SEM DADOS", 0, 0, w.w, LV_TEXT_ALIGN_CENTER);
      lv_obj_align(hint_, LV_ALIGN_CENTER, 0, 0);
      lv_obj_add_flag(hint_, LV_OBJ_FLAG_HIDDEN);
      cap_ = label(b, fontFor(0), kDim, "", 0, 0, w.w, LV_TEXT_ALIGN_RIGHT);
      lv_obj_align(cap_, LV_ALIGN_TOP_RIGHT, 0, 0);
    }
  }
  void setFrame(int i) {
    if (w.anim_src == "builtin") {
      slot.setBuiltin(kRpmFrames[std::min<int>(i, kRpmFrameCount - 1)]);
    } else {
      slot.setFile(seqFileName(w.anim_name, i));
    }
    shown_ = i;
  }
  bool isRpmAnim() const override { return true; }
  uint8_t frameIndex() const override { return sel.index(); }
  bool frameNeutral() const override { return sel.neutral(); }
  void update(const UiCtx& c) override {
    sel.update(c.rpm_valid, c.rpm);  // atualiza sempre; so redesenha quando o quadro muda
    if (sel.index() != shown_) setFrame(sel.index());
    const bool neutral = sel.neutral();
    if (neutral != shown_neutral_) {
      lv_obj_set_style_image_opa(img_, neutral ? LV_OPA_30 : LV_OPA_COVER, 0);  // estado neutro: quadro esmaecido
      shown_neutral_ = neutral;
    }
    if (hint_) setHidden(hint_, !neutral);
    if (cap_) {
      char b[24];
      if (neutral) snprintf(b, sizeof b, "neutro");
      else snprintf(b, sizeof b, "quadro %d/%d", sel.index() + 1, (int)n);
      setText(cap_, b);
    }
  }
};

}  // namespace

namespace {
bool rotatesByContainer(const Widget& w) {
  return w.rot != 0 && w.type != WType::Image && w.type != WType::RpmAnim && w.type != WType::Seq;
}
}  // namespace

std::unique_ptr<App::PageRt> buildLayoutPage(App& app, const Layout& L, const Page& P) {
  std::unique_ptr<App::PageRt> rt(new App::PageRt());
  lv_obj_t* scr = app.newScreenPublic();
  lv_obj_set_style_bg_color(scr, C(pick(P.bg, L.style.bg)), 0);
  rt->scr = scr;
  for (const Widget& w0 : P.widgets) {
    // Instrumento girado (nao-imagem): vive dentro de um recipiente transparente que gira em torno do centro.
    // Os filhos usam coordenadas relativas ao recipiente.
    lv_obj_t* parent = scr;
    Widget w = w0;
    if (rotatesByContainer(w0)) {
      lv_obj_t* root = lv_obj_create(scr);
      lv_obj_remove_flag(root, LV_OBJ_FLAG_SCROLLABLE);
      lv_obj_remove_flag(root, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_add_flag(root, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
      lv_obj_set_pos(root, w0.x, w0.y);
      lv_obj_set_size(root, w0.w, w0.h);
      lv_obj_set_style_bg_opa(root, LV_OPA_TRANSP, 0);
      lv_obj_set_style_border_width(root, 0, 0);
      lv_obj_set_style_pad_all(root, 0, 0);
      lv_obj_set_style_radius(root, 0, 0);
      lv_obj_set_style_transform_pivot_x(root, w0.w / 2, 0);
      lv_obj_set_style_transform_pivot_y(root, w0.h / 2, 0);
      lv_obj_set_style_transform_rotation(root, w0.rot * 10, 0);
      parent = root;
      w.x = 0;
      w.y = 0;
    }
    std::unique_ptr<WidgetRt> o;
    switch (w.type) {
      case WType::Value: {
        auto* v = new ValueW(parent, w, L, P);
        if (!rt->rpm_label && w.item == "obd.rpm") rt->rpm_label = v->primaryLabel();
        o.reset(v);
        break;
      }
      case WType::Bar: o.reset(new BarW(parent, w)); break;
      case WType::Gauge: o.reset(new GaugeW(parent, w)); break;
      case WType::Text: o.reset(new TextW(parent, w)); break;
      case WType::Image: o.reset(new ImageW(parent, w)); break;
      case WType::Status: o.reset(new StatusW(parent, w)); break;
      case WType::Button: o.reset(new ButtonW(parent, w, &app)); break;
      case WType::Seq: o.reset(new SeqW(parent, w)); break;
      case WType::RpmAnim: {
        auto* a = new RpmAnimW(parent, w);
        if (!rt->anim) rt->anim = a;
        o.reset(a);
        break;
      }
    }
    if (o) rt->widgets.push_back(std::move(o));
  }
  return rt;
}

// --------------------------------------------------------------- driver de arquivos "R:" (LVGL)
namespace {
struct FsHandle {
  std::unique_ptr<IFileReader> r;
  uint32_t pos = 0;
};
lv_fs_drv_t g_drv;

void* fsOpen(lv_fs_drv_t*, const char* path, lv_fs_mode_t mode) {
  if (!g_media || mode != LV_FS_MODE_RD) return nullptr;
  while (*path == '/') ++path;
  const std::string name(path);
  if (!isSafeFileName(name)) return nullptr;  // so arquivos simples do usuario
  auto r = g_media->open(name);
  if (!r) return nullptr;
  FsHandle* h = new FsHandle();
  h->r = std::move(r);
  return h;
}
lv_fs_res_t fsClose(lv_fs_drv_t*, void* f) {
  delete static_cast<FsHandle*>(f);
  return LV_FS_RES_OK;
}
lv_fs_res_t fsRead(lv_fs_drv_t*, void* f, void* buf, uint32_t btr, uint32_t* br) {
  FsHandle* h = static_cast<FsHandle*>(f);
  const size_t n = h->r->readAt(h->pos, buf, btr);
  h->pos += (uint32_t)n;
  *br = (uint32_t)n;
  return LV_FS_RES_OK;
}
lv_fs_res_t fsSeek(lv_fs_drv_t*, void* f, uint32_t pos, lv_fs_whence_t whence) {
  FsHandle* h = static_cast<FsHandle*>(f);
  const int64_t size = (int64_t)h->r->size();
  int64_t np = pos;
  if (whence == LV_FS_SEEK_CUR) np = (int64_t)h->pos + pos;
  else if (whence == LV_FS_SEEK_END) np = size - (int64_t)pos;
  if (np < 0 || np > size) return LV_FS_RES_INV_PARAM;
  h->pos = (uint32_t)np;
  return LV_FS_RES_OK;
}
lv_fs_res_t fsTell(lv_fs_drv_t*, void* f, uint32_t* p) {
  *p = static_cast<FsHandle*>(f)->pos;
  return LV_FS_RES_OK;
}
}  // namespace

void registerMediaFs(IFileStore* fs) {
  g_media = fs;
  if (lv_fs_get_drv('R')) return;  // ja registrado nesta instancia do LVGL
  lv_fs_drv_init(&g_drv);
  g_drv.letter = 'R';
  g_drv.open_cb = fsOpen;
  g_drv.close_cb = fsClose;
  g_drv.read_cb = fsRead;
  g_drv.seek_cb = fsSeek;
  g_drv.tell_cb = fsTell;
  lv_fs_drv_register(&g_drv);
}

}  // namespace civic

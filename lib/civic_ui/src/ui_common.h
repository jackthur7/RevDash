#pragma once
// Cores, fontes e helpers de widgets (somente uso interno da biblioteca de UI).
#include <lvgl.h>

#include <cstdio>
#include <cstring>

#include "civic_assets/assets.h"

namespace civic {
namespace ui {

// Paleta ativa = estilo do layout em uso (trocada ao aplicar um tema). Os padroes ficam em civic/layout.h (Style).
struct Palette {
  uint32_t bg = 0x0B0E14, panel = 0x161C28, panelHi = 0x252F42, text = 0xFFFFFF, dim = 0x9AA5B8;
  uint32_t ok = 0x2ECC71, warn = 0xFFB300, err = 0xFF4538, info = 0x4DAAFF, accent = 0x19D3F5;
};
inline Palette& pal() {
  static Palette p;
  return p;
}
#define kBg (::civic::ui::pal().bg)
#define kPanel (::civic::ui::pal().panel)
#define kPanelHi (::civic::ui::pal().panelHi)
#define kText (::civic::ui::pal().text)
#define kDim (::civic::ui::pal().dim)
#define kOk (::civic::ui::pal().ok)
#define kWarn (::civic::ui::pal().warn)
#define kErr (::civic::ui::pal().err)
#define kInfo (::civic::ui::pal().info)
#define kAccent (::civic::ui::pal().accent)

// Fontes embutidas permitidas nos layouts (indice = Widget::size).
inline const lv_font_t* fontFor(int size) {
  switch (size) {
    case 0: return &civic_font_12;
    case 1: return &civic_font_16;
    case 2: return &civic_font_20;
    case 3: return &civic_font_28;
    case 4: return &civic_num_36;
    default: return &civic_num_72;
  }
}

inline lv_color_t C(uint32_t hex) { return lv_color_hex(hex); }

inline lv_obj_t* box(lv_obj_t* parent, int x, int y, int w, int h, uint32_t bg, int radius = 0) {
  lv_obj_t* o = lv_obj_create(parent);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, C(bg), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(o, 0, 0);
  lv_obj_set_style_pad_all(o, 0, 0);
  lv_obj_set_style_radius(o, radius, 0);
  return o;
}

inline lv_obj_t* label(lv_obj_t* parent, const lv_font_t* font, uint32_t color, const char* text, int x, int y,
                       int w = 0, lv_text_align_t align = LV_TEXT_ALIGN_LEFT) {
  lv_obj_t* l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, C(color), 0);
  lv_obj_set_style_text_align(l, align, 0);
  lv_label_set_long_mode(l, LV_LABEL_LONG_CLIP);
  if (w > 0) lv_obj_set_width(l, w);
  lv_label_set_text(l, text);
  lv_obj_set_pos(l, x, y);
  return l;
}

// Evita invalidar a area do widget (e redesenhar) quando nada mudou.
inline void setText(lv_obj_t* l, const char* text) {
  if (strcmp(lv_label_get_text(l), text) != 0) lv_label_set_text(l, text);
}
inline void setTextColor(lv_obj_t* l, uint32_t color) {
  const lv_color_t c = C(color);
  const lv_color_t cur = lv_obj_get_style_text_color(l, LV_PART_MAIN);
  if (!lv_color_eq(cur, c)) lv_obj_set_style_text_color(l, c, 0);
}
inline void setBgColor(lv_obj_t* o, uint32_t color) {
  const lv_color_t c = C(color);
  if (!lv_color_eq(lv_obj_get_style_bg_color(o, LV_PART_MAIN), c)) lv_obj_set_style_bg_color(o, c, 0);
}
inline void setHidden(lv_obj_t* o, bool hidden) {
  const bool is_hidden = lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN);
  if (hidden == is_hidden) return;
  if (hidden) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); else lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
}

inline lv_obj_t* button(lv_obj_t* parent, int x, int y, int w, int h, const char* text, lv_event_cb_t cb,
                        void* user, const lv_font_t* font = &civic_font_16, uint32_t bg = kPanelHi) {
  lv_obj_t* b = lv_button_create(parent);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, w, h);
  lv_obj_set_style_bg_color(b, C(bg), 0);
  lv_obj_set_style_bg_color(b, C(0x3C4B6B), LV_STATE_PRESSED);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(b, 8, 0);
  lv_obj_set_style_border_width(b, 0, 0);
  lv_obj_set_style_shadow_width(b, 0, 0);
  lv_obj_set_style_pad_all(b, 0, 0);
  lv_obj_t* l = lv_label_create(b);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, C(kText), 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(l, text);
  lv_obj_center(l);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
  return b;
}

}  // namespace ui
}  // namespace civic

#pragma once
#include <lvgl.h>

#include <string>

#include "headless.h"

namespace uitest {

// Botoes (centro, coordenadas logicas 320x240).
constexpr int kDashDiag[2] = {42, 216}, kDashAnim[2] = {122, 216}, kDashAdj[2] = {202, 216}, kDashBright[2] = {280, 216};
constexpr int kBackDiag[2] = {49, 217}, kPageBtn[2] = {158, 217}, kReconnDiag[2] = {270, 217};
constexpr int kBackAnim[2] = {54, 218};
constexpr int kShiftMinus[2] = {40, 74}, kShiftPlus[2] = {226, 74}, kReconnSettings[2] = {214, 218};

inline void tap(sim::HeadlessRig& r, const int (&xy)[2]) { r.tap(xy[0], xy[1]); }

// Procura (recursivamente) um label cujo texto contenha 'needle'; retorna o label ou nullptr.
inline lv_obj_t* findLabel(lv_obj_t* root, const char* needle) {
  if (lv_obj_check_type(root, &lv_label_class)) {
    const char* t = lv_label_get_text(root);
    if (t && std::string(t).find(needle) != std::string::npos) return root;
  }
  const uint32_t n = lv_obj_get_child_count(root);
  for (uint32_t i = 0; i < n; ++i) {
    if (lv_obj_t* f = findLabel(lv_obj_get_child(root, (int32_t)i), needle)) return f;
  }
  return nullptr;
}
inline int countLabels(lv_obj_t* root) {
  int c = lv_obj_check_type(root, &lv_label_class) ? 1 : 0;
  const uint32_t n = lv_obj_get_child_count(root);
  for (uint32_t i = 0; i < n; ++i) c += countLabels(lv_obj_get_child(root, (int32_t)i));
  return c;
}
// Visivel de verdade: nenhum ancestral escondido.
inline bool visible(lv_obj_t* o) {
  for (; o; o = lv_obj_get_parent(o)) {
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return false;
  }
  return true;
}
inline int rpmValue(sim::HeadlessRig& r) {
  const char* t = r.app().rpmText();
  return (t && t[0] >= '0' && t[0] <= '9') ? atoi(t) : -1;
}

}  // namespace uitest

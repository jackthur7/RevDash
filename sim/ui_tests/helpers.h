#pragma once
#include <lvgl.h>

#include <string>

#include "headless.h"
#include "civic/media.h"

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

#include <cstring>
#include <string>

#include "civic/api.h"
#include "civic/layout.h"

namespace uitest {

// Imagem .bin do LVGL (RGB565 sem compressao) de cor uniforme.
inline std::string solidBin(int w, int h, uint16_t rgb565) {
  std::string s(12, '\0');
  s[0] = 0x19;
  s[1] = 0x12;
  s[4] = (char)(w & 255); s[5] = (char)(w >> 8);
  s[6] = (char)(h & 255); s[7] = (char)(h >> 8);
  s[8] = (char)((w * 2) & 255); s[9] = (char)((w * 2) >> 8);
  for (int i = 0; i < w * h; ++i) {
    s.push_back((char)(rgb565 & 255));
    s.push_back((char)(rgb565 >> 8));
  }
  return s;
}

inline civic::HttpResponse post(sim::HeadlessRig& r, const std::string& path, const std::string& body = "", const std::string& q = "") {
  civic::HttpRequest rq;
  rq.method = "POST";
  rq.path = path;
  rq.body = body;
  rq.query = q;
  return r.api().handle(rq);
}
inline civic::HttpResponse get(sim::HeadlessRig& r, const std::string& path) {
  civic::HttpRequest rq;
  rq.method = "GET";
  rq.path = path;
  return r.api().handle(rq);
}

// Envia um arquivo pelo mesmo caminho do editor (pedacos em base64).
inline int upload(sim::HeadlessRig& r, const std::string& name, const std::string& data) {
  const size_t chunk = 4096;
  int status = 0;
  for (size_t off = 0; off < data.size(); off += chunk) {
    const size_t n = std::min(chunk, data.size() - off);
    status = post(r, "/api/file", civic::base64Encode(data.data() + off, n),
                  "name=" + name + "&offset=" + std::to_string(off) + "&total=" + std::to_string(data.size())).status;
    if (status != 200) return status;
  }
  return status;
}

}  // namespace uitest

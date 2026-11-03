#include "civic/layout.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "civic/params.h"

namespace civic {

// ------------------------------------------------------------------------------------ utilidades
namespace {
struct TypeName { WType t; const char* k; };
const TypeName kTypes[] = {{WType::Value, "value"}, {WType::Bar, "bar"},       {WType::Gauge, "gauge"},
                           {WType::Text, "text"},   {WType::Image, "image"},   {WType::Status, "status"},
                           {WType::Button, "button"}, {WType::RpmAnim, "rpmanim"}, {WType::Seq, "seq"}};
}  // namespace

const char* wtypeKey(WType t) {
  for (const auto& e : kTypes) if (e.t == t) return e.k;
  return "value";
}
bool wtypeFromKey(const char* k, WType& out) {
  if (!k) return false;
  for (const auto& e : kTypes) {
    if (strcmp(e.k, k) == 0) {
      out = e.t;
      return true;
    }
  }
  return false;
}

std::string colorToHex(uint32_t rgb) {
  char b[8];
  snprintf(b, sizeof b, "#%06X", (unsigned)(rgb & 0xFFFFFF));
  return b;
}
bool colorFromHex(const std::string& s, uint32_t& out) {
  if (s.size() != 7 || s[0] != '#') return false;
  uint32_t v = 0;
  for (size_t i = 1; i < 7; ++i) {
    const char c = s[i];
    int d;
    if (c >= '0' && c <= '9') d = c - '0';
    else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
    else return false;
    v = (v << 4) | (uint32_t)d;
  }
  out = v;
  return true;
}

bool isValidId(const std::string& id) {
  if (id.empty() || id.size() > 16) return false;
  for (char c : id) {
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
  }
  return true;
}

// Arquivos do usuario: somente na raiz, nome simples, extensao .bin (sem caminhos, "..", barras).
bool animNameOk(const std::string& n) {
  if (n.empty() || n.size() > 12) return false;
  for (char c : n)
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
  return true;
}
std::string seqFileName(const std::string& name, int i) {
  char b[8];
  snprintf(b, sizeof b, "_%02d.bin", i);
  return name + b;
}
void rotatedBounds(const Widget& w, int& x0, int& y0, int& x1, int& y1) {
  const double a = (double)(w.rot % 360) * 3.14159265358979 / 180.0;
  const double c = std::fabs(std::cos(a)), s = std::fabs(std::sin(a));
  const double bw = w.w * c + w.h * s, bh = w.w * s + w.h * c;
  const double cx = w.x + w.w / 2.0, cy = w.y + w.h / 2.0;
  x0 = (int)std::floor(cx - bw / 2.0 + 0.001);
  y0 = (int)std::floor(cy - bh / 2.0 + 0.001);
  x1 = (int)std::ceil(cx + bw / 2.0 - 0.001);
  y1 = (int)std::ceil(cy + bh / 2.0 - 0.001);
}

bool isSafeFileName(const std::string& name) {
  if (name.size() < 5 || name.size() > 24) return false;
  if (name.compare(name.size() - 4, 4, ".bin") != 0) return false;
  for (size_t i = 0; i + 4 < name.size(); ++i) {
    const char c = name[i];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
  }
  return true;
}

double contrastRatio(uint32_t a, uint32_t b) {
  auto lum = [](uint32_t c) {
    double ch[3] = {(double)((c >> 16) & 0xFF) / 255.0, (double)((c >> 8) & 0xFF) / 255.0, (double)(c & 0xFF) / 255.0};
    for (double& v : ch) v = v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    return 0.2126 * ch[0] + 0.7152 * ch[1] + 0.0722 * ch[2];
  };
  const double la = lum(a), lb = lum(b);
  const double hi = std::max(la, lb), lo = std::min(la, lb);
  return (hi + 0.05) / (lo + 0.05);
}

uint32_t effectiveBg(const Layout& l, const Page& p, const Widget& w) {
  if (w.bg != kInherit) return (uint32_t)w.bg;
  if (p.bg != kInherit) return (uint32_t)p.bg;
  return l.style.bg;
}
uint32_t effectiveText(const Layout& l, const Widget& w) { return w.color != kInherit ? (uint32_t)w.color : l.style.text; }

int widgetCost(const Widget& w) {
  int base = 3;
  switch (w.type) {
    case WType::Value: base = 3 + (w.bg != kInherit ? 1 : 0) + (w.show_state ? 1 : 0); break;
    case WType::Bar: base = 2 + (w.marker_shift ? 1 : 0); break;
    case WType::Gauge: base = 4; break;
    case WType::Text: base = 1; break;
    case WType::Image: base = 2; break;
    case WType::Status: base = 3; break;
    case WType::Button: base = 3; break;
    case WType::RpmAnim: base = 4 + (w.show_state ? 1 : 0); break;
    case WType::Seq: base = 3; break;
  }
  // girar imagens/animacoes e barato (transformacao da imagem); girar o resto usa uma camada temporaria
  if (w.rot != 0 && w.type != WType::Image && w.type != WType::RpmAnim && w.type != WType::Seq) base += 4;
  return base;
}

const Page* Layout::findPage(const std::string& id) const {
  for (const auto& p : pages) if (p.id == id) return &p;
  return nullptr;
}
int Layout::pageIndex(const std::string& id) const {
  for (size_t i = 0; i < pages.size(); ++i) if (pages[i].id == id) return (int)i;
  return -1;
}

// ------------------------------------------------------------------------------- tema padrao
namespace {
Widget mk(WType t, int x, int y, int w, int h) {
  Widget k;
  k.type = t;
  k.x = x; k.y = y; k.w = w; k.h = h;
  return k;
}
Widget button(int x, int y, int w, int h, const char* label, const char* action) {
  Widget b = mk(WType::Button, x, y, w, h);
  b.label = label;
  b.action = action;
  b.size = 1;
  return b;
}
Widget status() {
  Widget s = mk(WType::Status, 0, 0, 226, 26);
  s.item = "rev.link";
  return s;
}
Widget rpmBar(int x, int y, int w, int h) {
  Widget b = mk(WType::Bar, x, y, w, h);
  b.item = "obd.rpm";
  b.min = 0;
  b.max = 8000;
  b.marker_shift = true;
  b.shift_colors = true;
  return b;
}
}  // namespace

Layout defaultLayout() {
  Layout l;
  Page main;
  main.id = "painel";
  main.title = "Painel";
  main.widgets.push_back(status());
  main.widgets.push_back(rpmBar(8, 30, 304, 12));
  Widget rpm = mk(WType::Value, 0, 46, 320, 90);
  rpm.item = "obd.rpm";
  rpm.size = 5;
  rpm.align = 1;
  rpm.decimals = 0;
  rpm.show_state = true;
  main.widgets.push_back(rpm);
  Widget c1 = mk(WType::Value, 6, 138, 152, 52);
  c1.item = "obd.coolant";
  c1.label = "Líq. arrefecimento";
  c1.size = 3;
  c1.decimals = 0;
  c1.bg = (int32_t)l.style.panel;
  c1.zones = {{105.0f, kInherit}, {1000.0f, (int32_t)l.style.err}};  // acima de 105 °C o valor fica vermelho
  main.widgets.push_back(c1);
  Widget c2 = mk(WType::Value, 162, 138, 152, 52);
  c2.item = "calc.voltage";
  c2.label = "Tensão";
  c2.size = 3;
  c2.decimals = 1;
  c2.show_src = true;
  c2.bg = (int32_t)l.style.panel;
  main.widgets.push_back(c2);
  main.widgets.push_back(button(4, 194, 76, 44, "Diag.", "diag"));
  main.widgets.push_back(button(84, 194, 76, 44, "Anim.", "page:animacao"));
  main.widgets.push_back(button(164, 194, 76, 44, "Ajustes", "settings"));
  main.widgets.push_back(button(244, 194, 72, 44, "Brilho", "brightness"));
  l.pages.push_back(main);

  Page an;
  an.id = "animacao";
  an.title = "Animação";
  an.widgets.push_back(status());
  Widget anim = mk(WType::RpmAnim, 6, 26, 150, 170);
  anim.anim_src = "builtin";
  anim.bounds = {1200, 2200, 3200, 4200, 5200};
  anim.hyst = 100;
  anim.show_state = true;
  an.widgets.push_back(anim);
  Widget cap = mk(WType::Text, 172, 30, 140, 16);
  cap.label = "rotação";
  cap.size = 0;
  cap.color = (int32_t)l.style.dim;
  an.widgets.push_back(cap);
  Widget v = mk(WType::Value, 164, 46, 152, 70);
  v.item = "obd.rpm";
  v.size = 4;
  v.decimals = 0;
  v.show_state = true;
  an.widgets.push_back(v);
  an.widgets.push_back(rpmBar(172, 142, 140, 10));
  an.widgets.push_back(button(4, 198, 100, 40, "Voltar", "home"));
  l.pages.push_back(an);
  l.start = "painel";
  // apresentacao: Honda (placeholder) e Gengar (placeholder), somente imagens, centralizadas em +-80 px do meio
  Widget a = mk(WType::Image, 5, 45, 150, 150);
  a.src = "builtin:honda";
  Widget b = mk(WType::Image, 165, 45, 150, 150);
  b.src = "builtin:gengar";
  l.splash.widgets = {a, b};
  return l;
}

// --------------------------------------------------------------------------------------- JSON
namespace {

struct Reader {
  Report& rep;
  std::string path;
  Reader(Report& r, std::string p) : rep(r), path(std::move(p)) {}
  std::string at(const char* k) const { return path.empty() ? std::string(k) : path + "." + k; }

  bool str(JsonObjectConst o, const char* k, std::string& dst, size_t maxlen) {
    JsonVariantConst v = o[k];
    if (v.isNull()) return false;
    if (!v.is<const char*>()) {
      rep.error(at(k), "deve ser texto");
      return false;
    }
    std::string s = v.as<const char*>();
    if (s.size() > maxlen) {
      rep.error(at(k), "texto longo demais (máximo " + std::to_string(maxlen) + " caracteres)");
      return false;
    }
    dst = s;
    return true;
  }
  bool num(JsonObjectConst o, const char* k, double& dst, double lo, double hi) {
    JsonVariantConst v = o[k];
    if (v.isNull()) return false;
    if (!v.is<double>()) {
      rep.error(at(k), "deve ser número");
      return false;
    }
    const double d = v.as<double>();
    if (!std::isfinite(d) || d < lo || d > hi) {
      char b[96];
      snprintf(b, sizeof b, "fora da faixa permitida (%g a %g)", lo, hi);
      rep.error(at(k), b);
      return false;
    }
    dst = d;
    return true;
  }
  bool boolean(JsonObjectConst o, const char* k, bool& dst) {
    JsonVariantConst v = o[k];
    if (v.isNull()) return false;
    if (!v.is<bool>()) {
      rep.error(at(k), "deve ser verdadeiro/falso");
      return false;
    }
    dst = v.as<bool>();
    return true;
  }
  bool color(JsonObjectConst o, const char* k, int32_t& dst) {
    JsonVariantConst v = o[k];
    if (v.isNull()) return false;
    if (!v.is<const char*>()) {
      rep.error(at(k), "cor deve ser texto no formato #RRGGBB");
      return false;
    }
    std::string s = v.as<const char*>();
    if (s.empty()) {
      dst = kInherit;
      return true;
    }
    uint32_t c;
    if (!colorFromHex(s, c)) {
      rep.error(at(k), "cor inválida (use #RRGGBB)");
      return false;
    }
    dst = (int32_t)c;
    return true;
  }
  bool color32(JsonObjectConst o, const char* k, uint32_t& dst) {
    int32_t c = kInherit;
    if (!color(o, k, c)) return false;
    if (c == kInherit) return false;
    dst = (uint32_t)c;
    return true;
  }
};

void readWidget(JsonObjectConst o, const std::string& path, Widget& w, Report& rep) {
  Reader r(rep, path);
  std::string t;
  if (!r.str(o, "t", t, 12)) {
    rep.error(path + ".t", "tipo do instrumento ausente");
  } else if (!wtypeFromKey(t.c_str(), w.type)) {
    rep.error(path + ".t", "tipo de instrumento desconhecido: '" + t + "'");
  }
  double d;
  if (r.num(o, "x", d, -2000, 2000)) w.x = (int)d;
  if (r.num(o, "y", d, -2000, 2000)) w.y = (int)d;
  if (r.num(o, "w", d, 0, 2000)) w.w = (int)d;
  if (r.num(o, "h", d, 0, 2000)) w.h = (int)d;
  r.str(o, "item", w.item, 32);
  r.str(o, "label", w.label, 40);
  if (r.str(o, "unit", w.unit, 8)) {}
  r.boolean(o, "nounit", w.unit_none);
  if (r.num(o, "dec", d, -1, 4)) w.decimals = (int)d;
  if (r.num(o, "scale", d, -1e6, 1e6)) w.scale = (float)d;
  if (r.num(o, "off", d, -1e9, 1e9)) w.offset = (float)d;
  if (r.num(o, "size", d, 0, kFontSizes - 1)) w.size = (uint8_t)d;
  if (r.num(o, "align", d, 0, 2)) w.align = (uint8_t)d;
  r.color(o, "color", w.color);
  r.color(o, "bg", w.bg);
  r.color(o, "accent", w.accent);
  if (r.num(o, "min", d, -1e9, 1e9)) w.min = (float)d;
  if (r.num(o, "max", d, -1e9, 1e9)) w.max = (float)d;
  r.boolean(o, "vert", w.vertical);
  r.boolean(o, "marker", w.marker_shift);
  r.boolean(o, "shiftc", w.shift_colors);
  r.boolean(o, "state", w.show_state);
  r.boolean(o, "srcl", w.show_src);
  r.str(o, "src", w.src, 40);
  r.str(o, "action", w.action, 24);
  if (r.num(o, "rot", d, -3600, 3600)) w.rot = (((int)d % 360) + 360) % 360;
  JsonVariantConst z = o["zones"];
  if (!z.isNull()) {
    if (!z.is<JsonArrayConst>()) {
      rep.error(path + ".zones", "deve ser lista");
    } else {
      int zi = 0;
      for (JsonObjectConst zo : z.as<JsonArrayConst>()) {
        Zone zn;
        Reader zr(rep, path + ".zones[" + std::to_string(zi) + "]");
        double u;
        if (zr.num(zo, "to", u, -1e9, 1e9)) zn.upto = (float)u;
        zr.color(zo, "color", zn.color);
        w.zones.push_back(zn);
        if (++zi > 16) break;  // limite estrutural; a validacao semantica reclama de > kMaxZones
      }
    }
  }
  JsonVariantConst an = o["anim"];
  if (!an.isNull()) {
    if (!an.is<JsonObjectConst>()) {
      rep.error(path + ".anim", "deve ser objeto");
    } else {
      JsonObjectConst ao = an.as<JsonObjectConst>();
      Reader ar(rep, path + ".anim");
      ar.str(ao, "src", w.anim_src, 8);
      ar.str(ao, "name", w.anim_name, 16);
      if (ar.num(ao, "fps", d, 0, 60)) w.fps = (uint8_t)d;
      if (ar.num(ao, "hyst", d, 0, 2000)) w.hyst = (uint16_t)d;
      if (ar.num(ao, "n", d, 0, 64)) w.frames = (uint8_t)d;
      JsonVariantConst b = ao["bounds"];
      if (!b.isNull()) {
        if (!b.is<JsonArrayConst>()) {
          rep.error(path + ".anim.bounds", "deve ser lista de números");
        } else {
          for (JsonVariantConst bv : b.as<JsonArrayConst>()) {
            if (!bv.is<double>() || bv.as<double>() < 0 || bv.as<double>() > 20000) {
              rep.error(path + ".anim.bounds", "valores devem ser rpm entre 0 e 20000");
              break;
            }
            w.bounds.push_back((uint16_t)bv.as<double>());
            if (w.bounds.size() > 64) break;
          }
        }
      }
    }
  }
}

}  // namespace

bool parseLayout(const std::string& json, Layout& out, Report& rep) {
  if (json.size() > kMaxLayoutJsonBytes) {
    rep.error("", "arquivo de layout grande demais (" + std::to_string(json.size()) + " bytes; máximo " +
                      std::to_string(kMaxLayoutJsonBytes) + ")");
    return false;
  }
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, json);
  if (err) {
    rep.error("", std::string("JSON inválido: ") + err.c_str());
    return false;
  }
  if (!doc.is<JsonObject>()) {
    rep.error("", "o layout deve ser um objeto JSON");
    return false;
  }
  JsonObjectConst root = doc.as<JsonObjectConst>();
  Layout l;
  l.pages.clear();
  Reader r(rep, "");
  double d;
  if (!r.num(root, "v", d, 0, 1000)) {
    rep.error("v", "versão do formato ausente");
    return false;
  }
  l.version = (int)d;
  r.str(root, "name", l.name, 32);
  r.str(root, "start", l.start, 16);

  JsonVariantConst st = root["style"];
  if (!st.isNull()) {
    if (!st.is<JsonObjectConst>()) {
      rep.error("style", "deve ser objeto");
    } else {
      JsonObjectConst so = st.as<JsonObjectConst>();
      Reader sr(rep, "style");
      sr.color32(so, "bg", l.style.bg);
      sr.color32(so, "panel", l.style.panel);
      sr.color32(so, "panelHi", l.style.panel_hi);
      sr.color32(so, "text", l.style.text);
      sr.color32(so, "dim", l.style.dim);
      sr.color32(so, "ok", l.style.ok);
      sr.color32(so, "warn", l.style.warn);
      sr.color32(so, "err", l.style.err);
      sr.color32(so, "info", l.style.info);
      sr.color32(so, "accent", l.style.accent);
    }
  }
  JsonVariantConst sp = root["splash"];
  if (!sp.isNull()) {
    if (!sp.is<JsonObjectConst>()) {
      rep.error("splash", "deve ser objeto");
    } else {
      JsonObjectConst so = sp.as<JsonObjectConst>();
      Reader sr(rep, "splash");
      if (sr.num(so, "ms", d, 0, 60000)) l.splash.ms = (uint32_t)d;
      sr.color(so, "bg", l.splash.bg);
      JsonVariantConst sw = so["w"];
      if (!sw.isNull()) {
        if (!sw.is<JsonArrayConst>()) {
          rep.error("splash.w", "deve ser lista de instrumentos");
        } else {
          int wi = 0;
          for (JsonObjectConst wo : sw.as<JsonArrayConst>()) {
            if (wi >= 100) {
              rep.error("splash.w", "instrumentos demais");
              break;
            }
            Widget w;
            readWidget(wo, "splash.w[" + std::to_string(wi) + "]", w, rep);
            l.splash.widgets.push_back(std::move(w));
            ++wi;
          }
        }
      } else {
        // formato antigo (v0.2): duas imagens left/right -> convertidas em instrumentos de imagem
        std::string left = "builtin:honda", right = "builtin:gengar";
        sr.str(so, "left", left, 40);
        sr.str(so, "right", right, 40);
        const bool two = !right.empty();
        Widget a;
        a.type = WType::Image;
        a.src = left;
        a.w = 150; a.h = 150; a.y = 45; a.x = two ? 5 : 85;
        l.splash.widgets.push_back(a);
        if (two) {
          Widget b = a;
          b.src = right;
          b.x = 165;
          l.splash.widgets.push_back(b);
        }
      }
    }
  } else {
    l.splash.widgets = defaultLayout().splash.widgets;
  }
  JsonVariantConst pg = root["pages"];
  if (pg.isNull() || !pg.is<JsonArrayConst>()) {
    rep.error("pages", "lista de páginas ausente");
    return false;
  }
  int pi = 0;
  for (JsonObjectConst po : pg.as<JsonArrayConst>()) {
    if (pi >= 32) {
      rep.error("pages", "páginas demais");
      break;
    }
    Page p;
    const std::string pp = "pages[" + std::to_string(pi) + "]";
    Reader pr(rep, pp);
    pr.str(po, "id", p.id, 24);
    pr.str(po, "title", p.title, 32);
    pr.color(po, "bg", p.bg);
    JsonVariantConst ws = po["w"];
    if (!ws.isNull()) {
      if (!ws.is<JsonArrayConst>()) {
        rep.error(pp + ".w", "deve ser lista de instrumentos");
      } else {
        int wi = 0;
        for (JsonObjectConst wo : ws.as<JsonArrayConst>()) {
          if (wi >= 200) {
            rep.error(pp + ".w", "instrumentos demais");
            break;
          }
          Widget w;
          readWidget(wo, pp + ".w[" + std::to_string(wi) + "]", w, rep);
          p.widgets.push_back(std::move(w));
          ++wi;
        }
      }
    }
    l.pages.push_back(std::move(p));
    ++pi;
  }
  out = std::move(l);
  return rep.ok();
}

namespace {
void putColor(JsonObject o, const char* k, int32_t c) {
  if (c != kInherit) o[k] = colorToHex((uint32_t)c);
}
}  // namespace

std::string serializeLayout(const Layout& l) {
  JsonDocument doc;
  doc["v"] = l.version;
  doc["name"] = l.name;
  doc["start"] = l.start;
  JsonObject st = doc["style"].to<JsonObject>();
  st["bg"] = colorToHex(l.style.bg);
  st["panel"] = colorToHex(l.style.panel);
  st["panelHi"] = colorToHex(l.style.panel_hi);
  st["text"] = colorToHex(l.style.text);
  st["dim"] = colorToHex(l.style.dim);
  st["ok"] = colorToHex(l.style.ok);
  st["warn"] = colorToHex(l.style.warn);
  st["err"] = colorToHex(l.style.err);
  st["info"] = colorToHex(l.style.info);
  st["accent"] = colorToHex(l.style.accent);
  JsonObject sp = doc["splash"].to<JsonObject>();
  sp["ms"] = l.splash.ms;
  putColor(sp, "bg", l.splash.bg);
  const Widget def;
  auto putWidget = [&](JsonArray ws, const Widget& w) {
    JsonObject o = ws.add<JsonObject>();
    o["t"] = wtypeKey(w.type);
    o["x"] = w.x; o["y"] = w.y; o["w"] = w.w; o["h"] = w.h;
    if (!w.item.empty()) o["item"] = w.item;
    if (!w.label.empty()) o["label"] = w.label;
    if (!w.unit.empty()) o["unit"] = w.unit;
    if (w.unit_none) o["nounit"] = true;
    if (w.decimals != def.decimals) o["dec"] = w.decimals;
    if (w.scale != def.scale) o["scale"] = w.scale;
    if (w.offset != def.offset) o["off"] = w.offset;
    if (w.size != def.size) o["size"] = w.size;
    if (w.align != def.align) o["align"] = w.align;
    if (w.rot != 0) o["rot"] = w.rot;
    putColor(o, "color", w.color);
    putColor(o, "bg", w.bg);
    putColor(o, "accent", w.accent);
    if (w.type == WType::Bar || w.type == WType::Gauge) {
      o["min"] = w.min;
      o["max"] = w.max;
    }
    if (w.vertical) o["vert"] = true;
    if (w.marker_shift) o["marker"] = true;
    if (w.shift_colors) o["shiftc"] = true;
    if (w.show_state) o["state"] = true;
    if (w.show_src) o["srcl"] = true;
    if (!w.zones.empty()) {
      JsonArray za = o["zones"].to<JsonArray>();
      for (const Zone& z : w.zones) {
        JsonObject zo = za.add<JsonObject>();
        zo["to"] = z.upto;
        putColor(zo, "color", z.color);
      }
    }
    if (!w.src.empty()) o["src"] = w.src;
    if (!w.action.empty()) o["action"] = w.action;
    if (w.type == WType::RpmAnim || w.type == WType::Seq) {
      JsonObject ao = o["anim"].to<JsonObject>();
      if (w.type == WType::RpmAnim) {
        ao["src"] = w.anim_src;
        ao["hyst"] = w.hyst;
        JsonArray ba = ao["bounds"].to<JsonArray>();
        for (uint16_t b : w.bounds) ba.add(b);
      } else {
        ao["fps"] = w.fps;
      }
      if (w.frames) ao["n"] = w.frames;
      if (w.anim_name != "anim" || w.type == WType::Seq) ao["name"] = w.anim_name;
    }
  };
  JsonArray sw = sp["w"].to<JsonArray>();
  for (const Widget& w : l.splash.widgets) putWidget(sw, w);
  JsonArray pages = doc["pages"].to<JsonArray>();
  for (const Page& p : l.pages) {
    JsonObject po = pages.add<JsonObject>();
    po["id"] = p.id;
    po["title"] = p.title;
    putColor(po, "bg", p.bg);
    JsonArray ws = po["w"].to<JsonArray>();
    for (const Widget& w : p.widgets) putWidget(ws, w);
  }
  std::string out;
  serializeJson(doc, out);
  return out;
}

// ------------------------------------------------------------------------------- validacao
namespace {

bool validImageSrc(const std::string& s, const ValidateCtx& ctx, std::string& why) {
  if (s == "builtin:honda" || s == "builtin:gengar") return true;
  if (s.rfind("file:", 0) == 0) {
    const std::string name = s.substr(5);
    if (!isSafeFileName(name)) {
      why = "nome de arquivo inválido ou inseguro '" + name + "' (use letras minúsculas, números, _ e -, terminado em .bin)";
      return false;
    }
    if (ctx.files && !ctx.files->fileExists(name)) {
      why = "arquivo '" + name + "' não existe no RevDash (envie a imagem antes)";
      return false;
    }
    return true;
  }
  why = "origem de imagem desconhecida (use builtin:honda, builtin:gengar ou file:nome.bin)";
  return false;
}

bool validAction(const std::string& a, const Layout& l) {
  if (a == "home" || a == "diag" || a == "settings" || a == "brightness" || a == "reconnect") return true;
  if (a.rfind("page:", 0) == 0) return l.findPage(a.substr(5)) != nullptr;
  return false;
}

void checkContrast(const Layout& l, const Page& p, const Widget& w, uint32_t fg, uint32_t bg, const std::string& path,
                   const char* what, Report& rep) {
  (void)p;
  (void)l;
  const double c = contrastRatio(fg, bg);
  if (c < 3.0) {
    char b[128];
    snprintf(b, sizeof b, "contraste insuficiente de %s (%.1f:1; mínimo 3:1) - %s sobre %s", what, c, colorToHex(fg).c_str(),
             colorToHex(bg).c_str());
    rep.error(path, b);
  } else if (c < 4.5) {
    char b[128];
    snprintf(b, sizeof b, "contraste baixo de %s (%.1f:1; recomendado 4,5:1)", what, c);
    rep.warn(path, b);
  }
  (void)w;
}

}  // namespace

namespace {

struct Counts { int cost = 0, images = 0, anims = 0; };

// Validacao de um instrumento (paginas e apresentacao). 'splash' restringe os tipos permitidos.
void validateWidget(const Layout& l, const Page& p, const Widget& w, const std::string& wp, bool splash, const ValidateCtx& ctx, Report& rep,
                    Counts& c) {
  std::string why;
  c.cost += widgetCost(w);
  if (w.type == WType::Image || w.type == WType::Seq) ++c.images;
  if (w.type == WType::RpmAnim) ++c.anims;

  if (splash && w.type != WType::Image && w.type != WType::Text && w.type != WType::Seq)
    rep.error(wp + ".t", std::string("este tipo de instrumento não é permitido na apresentação (somente imagem, texto e animação): ") + wtypeKey(w.type));

  if (w.w < 16 || w.h < 8) rep.error(wp, "instrumento pequeno demais (mínimo 16×8 pixels)");
  if (w.rot < 0 || w.rot > 359) rep.error(wp + ".rot", "rotação deve ficar entre 0 e 359 graus");
  int x0 = w.x, y0 = w.y, x1 = w.x + w.w, y1 = w.y + w.h;
  if (w.rot != 0) rotatedBounds(w, x0, y0, x1, y1);
  if (x0 < 0 || y0 < 0 || x1 > kScreenW || y1 > kScreenH) {
    if (w.rot != 0)
      rep.error(wp, "instrumento girado " + std::to_string(w.rot) + "° sai da tela de 320×240 (área ocupada: x " + std::to_string(x0) + " a " +
                        std::to_string(x1) + ", y " + std::to_string(y0) + " a " + std::to_string(y1) + ")");
    else
      rep.error(wp, "instrumento fora da tela de 320×240 (x=" + std::to_string(w.x) + ", y=" + std::to_string(w.y) + ", largura=" +
                        std::to_string(w.w) + ", altura=" + std::to_string(w.h) + ")");
  }
  if (w.rot != 0 && w.type != WType::Image && w.type != WType::RpmAnim && w.type != WType::Seq && w.w * w.h > kMaxRotArea)
    rep.error(wp + ".rot", "instrumento girado grande demais para a memória da placa (área " + std::to_string(w.w * w.h) + " px; máximo " +
                               std::to_string(kMaxRotArea) + "): reduza o tamanho ou gire apenas imagens/animações");
  if (w.rot != 0 && w.w * w.h > kMaxRotImgArea &&
      ((w.type == WType::Image && w.src.rfind("file:", 0) == 0) || w.type == WType::Seq || (w.type == WType::RpmAnim && w.anim_src == "files")))
    rep.error(wp + ".rot", "imagem/animação girada grande demais para a memória da placa (caixa " + std::to_string(w.w * w.h) + " px; máximo " +
                               std::to_string(kMaxRotImgArea) + "): reduza a caixa ou use rotação 0");
  if (w.size >= kFontSizes) rep.error(wp + ".size", "tamanho de texto desconhecido");

  const bool needs_item = w.type == WType::Value || w.type == WType::Bar || w.type == WType::Gauge;
  if (needs_item || (w.type == WType::Status && !w.item.empty())) {
    const int idx = paramIndexByKey(w.item.c_str());
    if (w.item.empty()) rep.error(wp + ".item", "escolha a informação a exibir");
    else if (idx < 0) rep.error(wp + ".item", "informação desconhecida '" + w.item + "' (tema de uma versão mais nova do RevDash?)");
  }
  if (w.decimals > 4) rep.error(wp + ".dec", "casas decimais devem ser de 0 a 4");
  if (w.zones.size() > (size_t)kMaxZones) rep.error(wp + ".zones", "faixas demais (máximo " + std::to_string(kMaxZones) + ")");
  for (size_t zi = 1; zi < w.zones.size(); ++zi)
    if (w.zones[zi].upto <= w.zones[zi - 1].upto) rep.error(wp + ".zones", "as faixas devem ter limites crescentes");
  if ((w.type == WType::Bar || w.type == WType::Gauge) && !(w.max > w.min)) rep.error(wp + ".max", "o máximo da escala deve ser maior que o mínimo");
  if (fontIsDigitsOnly(w.size) && w.type != WType::Value && w.type != WType::RpmAnim)
    rep.error(wp + ".size", "as fontes de 36 e 72 px só têm dígitos: use-as apenas em valores numéricos");

  switch (w.type) {
    case WType::Text:
      if (w.label.empty()) rep.error(wp + ".label", "o texto estático não pode ficar vazio");
      break;
    case WType::Image:
      if (!validImageSrc(w.src, ctx, why)) rep.error(wp + ".src", why);
      break;
    case WType::Button:
      if (w.label.empty()) rep.error(wp + ".label", "o botão precisa de um rótulo");
      if (!validAction(w.action, l))
        rep.error(wp + ".action", "ação inválida '" + w.action + "' (use page:<id existente>, home, diag, settings, brightness ou reconnect)");
      break;
    case WType::Seq: {
      if (!animNameOk(w.anim_name)) rep.error(wp + ".anim.name", "nome da animação inválido (use a-z, 0-9 e -, até 12 caracteres)");
      if (w.frames < 2 || w.frames > kMaxAnimFrames)
        rep.error(wp + ".anim.n", "quantidade de quadros deve ficar entre 2 e " + std::to_string(kMaxAnimFrames));
      if (w.fps < 1 || w.fps > kMaxSeqFps) rep.error(wp + ".anim.fps", "quadros por segundo devem ficar entre 1 e " + std::to_string(kMaxSeqFps));
      if (ctx.files && animNameOk(w.anim_name) && w.frames >= 2 && w.frames <= kMaxAnimFrames) {
        for (int f = 0; f < w.frames; ++f) {
          const std::string nm = seqFileName(w.anim_name, f);
          if (!ctx.files->fileExists(nm)) {
            rep.error(wp + ".anim", "quadro ausente: " + nm + " (envie a animação completa)");
            break;
          }
        }
      }
      break;
    }
    case WType::RpmAnim: {
      if (w.anim_src != "builtin" && w.anim_src != "files") {
        rep.error(wp + ".anim.src", "origem da animação deve ser builtin ou files");
        break;
      }
      if (w.hyst > 500) rep.error(wp + ".anim.hyst", "histerese deve ficar entre 0 e 500 rpm");
      if (w.anim_src == "builtin") {
        if (ctx.builtin_frames && w.bounds.size() + 1 != (size_t)ctx.builtin_frames)
          rep.error(wp + ".anim.bounds", "a animação embutida tem " + std::to_string(ctx.builtin_frames) + " quadros: informe " +
                                             std::to_string(ctx.builtin_frames - 1) + " fronteiras");
      } else {
        if (!animNameOk(w.anim_name)) rep.error(wp + ".anim.name", "nome da animação inválido (use a-z, 0-9 e -, até 12 caracteres)");
        if (w.frames < 2 || w.frames > kMaxAnimFrames)
          rep.error(wp + ".anim.n", "quantidade de quadros deve ficar entre 2 e " + std::to_string(kMaxAnimFrames));
        else if (w.bounds.size() + 1 != w.frames)
          rep.error(wp + ".anim.bounds", "são necessárias " + std::to_string(w.frames - 1) + " fronteiras para " + std::to_string(w.frames) + " quadros");
        if (ctx.files && animNameOk(w.anim_name) && w.frames >= 2 && w.frames <= kMaxAnimFrames) {
          for (int f = 0; f < w.frames; ++f) {
            const std::string nm = seqFileName(w.anim_name, f);
            if (!ctx.files->fileExists(nm)) {
              rep.error(wp + ".anim", "quadro ausente: " + nm + " (envie a sequência completa)");
              break;
            }
          }
        }
      }
      for (size_t bi = 1; bi < w.bounds.size(); ++bi) {
        if (w.bounds[bi] <= w.bounds[bi - 1]) {
          rep.error(wp + ".anim.bounds", "as fronteiras devem ser crescentes");
          break;
        }
        if ((int)w.bounds[bi] - (int)w.bounds[bi - 1] <= 2 * (int)w.hyst) {
          rep.error(wp + ".anim.bounds", "fronteiras muito próximas para a histerese escolhida");
          break;
        }
      }
      break;
    }
    default: break;
  }

  // legibilidade: texto sobre o fundo efetivo
  const uint32_t bg = effectiveBg(l, p, w);
  if (w.type == WType::Value || w.type == WType::Text) checkContrast(l, p, w, effectiveText(l, w), bg, wp + ".color", "texto", rep);
  if (w.type == WType::Value && !w.label.empty()) checkContrast(l, p, w, l.style.dim, bg, wp + ".label", "rótulo", rep);
  if (w.type == WType::Button)
    checkContrast(l, p, w, effectiveText(l, w), w.bg != kInherit ? (uint32_t)w.bg : l.style.panel_hi, wp + ".color", "texto do botão", rep);
}

}  // namespace

void validateLayout(const Layout& l, const ValidateCtx& ctx, Report& rep) {
  if (l.version < 1) rep.error("v", "versão do formato inválida");
  if (l.version > kLayoutVersion)
    rep.error("v", "este tema usa o formato versão " + std::to_string(l.version) + ", mais novo que o suportado (" +
                       std::to_string(kLayoutVersion) + "); atualize o firmware do RevDash");
  if (l.name.empty()) rep.error("name", "o tema precisa de um nome");

  // estilo global: legibilidade
  checkContrast(l, Page(), Widget(), l.style.text, l.style.bg, "style.text", "texto do estilo", rep);
  checkContrast(l, Page(), Widget(), l.style.dim, l.style.bg, "style.dim", "texto secundário do estilo", rep);

  // apresentacao: uma pagina estatica (imagem, texto, animacao)
  if (l.splash.ms < 500 || l.splash.ms > 10000) rep.error("splash.ms", "duração da apresentação deve ficar entre 500 e 10000 ms");
  if (l.splash.widgets.empty()) rep.error("splash.w", "a apresentação precisa de ao menos um instrumento (imagem, texto ou animação)");
  if ((int)l.splash.widgets.size() > kMaxSplashWidgets)
    rep.error("splash.w", "instrumentos demais na apresentação (máximo " + std::to_string(kMaxSplashWidgets) + ")");
  {
    Page sp;
    sp.id = "splash";
    sp.bg = l.splash.bg;
    Counts c;
    for (size_t i = 0; i < l.splash.widgets.size(); ++i)
      validateWidget(l, sp, l.splash.widgets[i], "splash.w[" + std::to_string(i) + "]", true, ctx, rep, c);
    if (c.cost > kMaxSplashCost)
      rep.error("splash.w", "apresentação complexa demais (custo " + std::to_string(c.cost) + " de " + std::to_string(kMaxSplashCost) + ")");
    if (c.images > kMaxImagesPerPage) rep.error("splash.w", "imagens/animações demais na apresentação (máximo " + std::to_string(kMaxImagesPerPage) + ")");
  }

  // paginas
  if (l.pages.empty()) rep.error("pages", "o tema precisa de ao menos uma página");
  if ((int)l.pages.size() > kMaxPages)
    rep.error("pages", "páginas demais (" + std::to_string(l.pages.size()) + "); a placa comporta até " + std::to_string(kMaxPages));
  int total = 0;
  for (size_t pi = 0; pi < l.pages.size(); ++pi) {
    const Page& p = l.pages[pi];
    const std::string pp = "pages[" + std::to_string(pi) + "]";
    if (!isValidId(p.id)) rep.error(pp + ".id", "identificador de página inválido (use a-z, 0-9, _ ou -, até 16 caracteres)");
    for (size_t pj = 0; pj < pi; ++pj)
      if (l.pages[pj].id == p.id) rep.error(pp + ".id", "identificador de página repetido: '" + p.id + "'");
    if (p.title.empty() || p.title.size() > 24) rep.error(pp + ".title", "título da página deve ter de 1 a 24 caracteres");
    if ((int)p.widgets.size() > kMaxWidgetsPerPage)
      rep.error(pp, "instrumentos demais nesta página (" + std::to_string(p.widgets.size()) + "); a placa comporta até " +
                        std::to_string(kMaxWidgetsPerPage) + " por página");
    total += (int)p.widgets.size();
    Counts c;
    for (size_t wi = 0; wi < p.widgets.size(); ++wi)
      validateWidget(l, p, p.widgets[wi], pp + ".widgets[" + std::to_string(wi) + "]", false, ctx, rep, c);
    if (c.cost > kMaxCostPerPage)
      rep.error(pp, "página complexa demais para a memória da placa (custo " + std::to_string(c.cost) + " de " +
                        std::to_string(kMaxCostPerPage) + "): remova alguns instrumentos");
    if (c.images > kMaxImagesPerPage)
      rep.error(pp, "imagens/animações demais na página (máximo " + std::to_string(kMaxImagesPerPage) + ")");
    if (c.anims > 1) rep.error(pp, "use no máximo uma animação por RPM por página");
  }
  if (total > kMaxWidgetsTotal)
    rep.error("pages", "instrumentos demais no tema (" + std::to_string(total) + "); máximo " + std::to_string(kMaxWidgetsTotal));
  if (!l.pages.empty() && l.findPage(l.start) == nullptr) rep.error("start", "a página inicial '" + l.start + "' não existe");
}

}  // namespace civic

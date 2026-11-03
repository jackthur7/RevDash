#include "civic/api.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <cstdio>

#include "civic/catalog.h"
#include "civic/media.h"

namespace civic {

namespace {
HttpResponse json(int status, const JsonDocument& doc) {
  HttpResponse r;
  r.status = status;
  serializeJson(doc, r.body);
  return r;
}
HttpResponse err(int status, const std::string& msg) {
  JsonDocument doc;
  doc["ok"] = false;
  doc["error"] = msg;
  return json(status, doc);
}
const char* sourceName(Source s) {
  switch (s) {
    case Source::Ecu: return "ecu";
    case Source::Adapter: return "adapter";
    case Source::System: return "system";
    case Source::Calculated: return "calculated";
  }
  return "?";
}
const char* qualityName(Quality q) {
  switch (q) {
    case Quality::Valid: return "valid";
    case Quality::Stale: return "stale";
    case Quality::NoData: return "nodata";
    case Quality::Unsupported: return "unsupported";
  }
  return "?";
}
Snapshot snapshotWithDerived(ApiDeps& d) {
  const uint32_t now = d.now_ms ? d.now_ms() : 0;
  Snapshot s = d.store->snapshot(now);
  DerivedExtras ex;
  if (d.heap_kb) ex.heap_free_kb = d.heap_kb();
  fillDerived(s, now, ex);
  return s;
}
}  // namespace

std::string queryParam(const std::string& q, const std::string& key) {
  size_t i = 0;
  while (i < q.size()) {
    size_t e = q.find('&', i);
    if (e == std::string::npos) e = q.size();
    const std::string kv = q.substr(i, e - i);
    const size_t eq = kv.find('=');
    if (eq != std::string::npos && kv.compare(0, eq, key) == 0) return kv.substr(eq + 1);
    i = e + 1;
  }
  return "";
}

HttpResponse ApiService::reportJson(bool ok, const Report& rep, int fail_status) {
  JsonDocument doc;
  doc["ok"] = ok;
  JsonArray a = doc["issues"].to<JsonArray>();
  for (const auto& i : rep.issues) {
    JsonObject o = a.add<JsonObject>();
    o["error"] = i.error;
    o["path"] = i.path;
    o["msg"] = i.msg;
  }
  return json(ok ? 200 : fail_status, doc);
}

HttpResponse ApiService::handle(const HttpRequest& req) {
  const std::string& p = req.path;
  const bool get = req.method == "GET";
  const bool post = req.method == "POST";
  if (get && (p == "/" || p == "/index.html")) {
    if (!d_.editor.data) return err(404, "editor não incluído nesta compilação");
    HttpResponse r;
    r.type = "text/html; charset=utf-8";
    r.gzip = d_.editor.gzip;
    r.raw = d_.editor.data;
    r.raw_len = d_.editor.len;
    return r;
  }
  if (get && p == "/favicon.ico") {
    HttpResponse r;
    r.status = 204;
    return r;
  }
  if (p.rfind("/api/", 0) != 0) return err(404, "não encontrado");
  if (get && p == "/api/info") return info();
  if (get && p == "/api/catalog") return catalog();
  if (get && p == "/api/values") return values();
  if (get && p == "/api/layout") return layoutGet();
  if (post && p.rfind("/api/layout/", 0) == 0) return layoutPost(p.substr(12), req);
  if (get && p == "/api/files") return filesList();
  if (get && p == "/api/file") return fileRead(req);
  if (post && p == "/api/file") return fileChunk(req);
  if (post && p == "/api/file/delete") return fileDelete(req);
  if (get && p == "/api/profiles") return profiles(req, "list");
  if (p == "/api/profile") return profiles(req, get ? "get" : "save");
  if (post && p == "/api/profile/delete") return profiles(req, "delete");
  if (post && p == "/api/exit") {
    if (d_.host) d_.host->revertPreview();
    if (d_.on_exit) d_.on_exit();
    JsonDocument doc;
    doc["ok"] = true;
    return json(200, doc);
  }
  return err(404, "rota desconhecida");
}

HttpResponse ApiService::info() {
  const Snapshot s = d_.store->snapshot(d_.now_ms ? d_.now_ms() : 0);
  JsonDocument doc;
  doc["app"] = "RevDash";
  doc["firmware"] = d_.info.firmware;
  doc["mode"] = d_.info.mode;
  doc["simulated"] = d_.info.simulated;
  doc["schema"] = kLayoutVersion;
  doc["builtinFrames"] = d_.info.builtin_frames;
  doc["paused"] = s.paused;
  doc["link"] = static_cast<int>(s.link);
  JsonObject lim = doc["limits"].to<JsonObject>();
  lim["pages"] = kMaxPages;
  lim["widgetsPerPage"] = kMaxWidgetsPerPage;
  lim["widgetsTotal"] = kMaxWidgetsTotal;
  lim["costPerPage"] = kMaxCostPerPage;
  lim["imagesPerPage"] = kMaxImagesPerPage;
  lim["jsonBytes"] = (uint32_t)kMaxLayoutJsonBytes;
  lim["animFrames"] = kMaxAnimFrames;
  lim["zones"] = kMaxZones;
  lim["mediaBytes"] = (uint32_t)kMaxMediaFileBytes;
  lim["profiles"] = kMaxProfiles;
  lim["splashWidgets"] = kMaxSplashWidgets;
  lim["splashCost"] = kMaxSplashCost;
  lim["rotArea"] = kMaxRotArea;
  lim["rotImgArea"] = kMaxRotImgArea;
  lim["seqFps"] = kMaxSeqFps;
  JsonObject scr = doc["screen"].to<JsonObject>();
  scr["w"] = kScreenW;
  scr["h"] = kScreenH;
  JsonArray fonts = doc["fonts"].to<JsonArray>();
  for (int i = 0; i < kFontSizes; ++i) {
    JsonObject f = fonts.add<JsonObject>();
    f["id"] = i;
    f["px"] = kFontPx[i];
    f["digitsOnly"] = fontIsDigitsOnly(i);
  }
  JsonObject fs = doc["fs"].to<JsonObject>();
  fs["total"] = (uint32_t)d_.fs->totalBytes();
  fs["used"] = (uint32_t)d_.fs->usedBytes();
  if (d_.heap_kb) doc["heapKb"] = d_.heap_kb();
  return json(200, doc);
}

HttpResponse ApiService::catalog() {
  const Snapshot s = snapshotWithDerived(d_);
  JsonDocument doc;
  doc["simulated"] = s.simulated;   // true: a disponibilidade vem do simulador, NAO do carro
  doc["discovered"] = s.discovered;
  doc["link"] = static_cast<int>(s.link);
  JsonArray items = doc["items"].to<JsonArray>();
  for (int i = 0; i < kParamCount; ++i) {
    const ParamInfo& pi = paramInfo(i);
    JsonObject o = items.add<JsonObject>();
    o["key"] = pi.key;
    o["name"] = pi.name;
    o["unit"] = pi.unit;
    o["origin"] = pi.origin;
    o["source"] = sourceName(pi.source);
    o["avail"] = availabilityName(availability(s, static_cast<Param>(i)));
    o["dec"] = pi.decimals;
    o["min"] = pi.typ_min;
    o["max"] = pi.typ_max;
    o["calc"] = pi.source == Source::Calculated;
    o["doc"] = pi.doc;
  }
  return json(200, doc);
}

HttpResponse ApiService::values() {
  const Snapshot s = snapshotWithDerived(d_);
  const uint32_t now = s.now_ms;
  JsonDocument doc;
  doc["simulated"] = s.simulated;
  doc["link"] = static_cast<int>(s.link);
  doc["paused"] = s.paused;
  JsonObject items = doc["items"].to<JsonObject>();
  for (int i = 0; i < kParamCount; ++i) {
    const ParamInfo& pi = paramInfo(i);
    const Reading& r = s.readings[i];
    const Quality q = r.quality(now, staleMs(static_cast<Param>(i)));
    JsonObject o = items[pi.key].to<JsonObject>();
    o["q"] = qualityName(q);
    if (r.has_value) {
      o["v"] = r.value;
      o["age"] = r.ageMs(now);
    }
    if (r.via != 0xFF && r.via < kParamCount) o["via"] = paramInfo(r.via).key;
  }
  return json(200, doc);
}

HttpResponse ApiService::layoutGet() {
  LayoutStore::Source src;
  const Layout l = d_.layouts->load(&src);
  HttpResponse r;
  r.body = std::string("{\"source\":\"") + (src == LayoutStore::Source::Saved ? "saved" : src == LayoutStore::Source::Backup ? "backup" : "default") +
           "\",\"layout\":" + serializeLayout(l) + "}";
  return r;
}

HttpResponse ApiService::layoutPost(const std::string& action, const HttpRequest& req) {
  if (action == "revert") {
    if (d_.host) d_.host->revertPreview();
    JsonDocument doc;
    doc["ok"] = true;
    return json(200, doc);
  }
  if (action == "default") {
    if (!d_.layouts->restoreDefault()) return err(500, "não foi possível restaurar o padrão");
    std::string e;
    if (d_.host && !d_.host->applyLayout(defaultLayout(), true, e)) return err(500, e);
    JsonDocument doc;
    doc["ok"] = true;
    return json(200, doc);
  }
  if (action != "validate" && action != "preview" && action != "save") return err(404, "ação desconhecida");
  if (req.body.size() > kMaxLayoutJsonBytes) return err(413, "layout grande demais");
  Report rep;
  Layout l;
  if (action == "validate") return reportJson(d_.layouts->validate(req.body, &l, rep), rep);
  if (action == "preview") {
    if (!d_.layouts->validate(req.body, &l, rep)) return reportJson(false, rep);
    std::string e;
    if (d_.host && !d_.host->applyLayout(l, false, e)) {
      rep.error("", e);
      return reportJson(false, rep, 500);
    }
    return reportJson(true, rep);
  }
  // salvar e aplicar
  if (!d_.layouts->save(req.body, &l, rep)) return reportJson(false, rep, rep.errors() ? 422 : 500);
  std::string e;
  if (d_.host && !d_.host->applyLayout(l, true, e)) {
    rep.warn("", "o tema foi gravado, mas não pôde ser aplicado agora: " + e);
  }
  return reportJson(true, rep);
}

HttpResponse ApiService::filesList() {
  JsonDocument doc;
  JsonArray a = doc["files"].to<JsonArray>();
  for (const auto& f : d_.fs->list()) {
    if (!isSafeFileName(f.name)) continue;  // so imagens do usuario (nao expoe layout/perfis/.part)
    JsonObject o = a.add<JsonObject>();
    o["name"] = f.name;
    o["size"] = (uint32_t)f.size;
  }
  doc["total"] = (uint32_t)d_.fs->totalBytes();
  doc["used"] = (uint32_t)d_.fs->usedBytes();
  return json(200, doc);
}

// Envio em pedacos (retomavel): POST /api/file?name=img_a.bin&offset=0&total=1234  corpo = base64 do pedaco.
HttpResponse ApiService::fileChunk(const HttpRequest& req) {
  const std::string name = queryParam(req.query, "name");
  const long off = atol(queryParam(req.query, "offset").c_str());
  const long total = atol(queryParam(req.query, "total").c_str());
  if (!isSafeFileName(name)) return err(400, "nome de arquivo inválido ou inseguro");
  if (total <= 0 || total > (long)kMaxMediaFileBytes) return err(413, "arquivo grande demais (máximo " + std::to_string(kMaxMediaFileBytes) + " bytes)");
  if (off < 0 || off >= total) return err(400, "deslocamento inválido");
  if (req.body.size() > 12 * 1024) return err(413, "pedaço grande demais");
  std::string chunk;
  if (!base64Decode(req.body, chunk) || chunk.empty()) return err(400, "pedaço inválido (base64)");
  if (off + (long)chunk.size() > total) return err(400, "pedaço excede o tamanho total informado");
  const std::string part = name + ".part";
  if (off == 0) {
    d_.fs->remove(part);  // recomeco: descarta envio interrompido anterior
    if (d_.fs->freeBytes() < (size_t)total + 8192) return err(507, "sem espaço livre no RevDash para este arquivo");
  } else {
    auto r = d_.fs->open(part);
    if (!r || (long)r->size() != off) return err(409, "envio fora de ordem; recomece do início");
  }
  if (!d_.fs->append(part, chunk.data(), chunk.size())) {
    d_.fs->remove(part);
    return err(507, "falha ao gravar (sem espaço?); o envio foi descartado e os arquivos existentes foram mantidos");
  }
  JsonDocument doc;
  doc["ok"] = true;
  if (off + (long)chunk.size() == total) {
    BinInfo bi;
    std::string why;
    if (!checkBinFile(*d_.fs, part, bi, why)) {
      d_.fs->remove(part);
      return err(422, "imagem rejeitada: " + why);
    }
    if (!d_.fs->rename(part, name)) {
      d_.fs->remove(part);
      return err(500, "não foi possível concluir o arquivo");
    }
    doc["done"] = true;
    doc["w"] = bi.w;
    doc["h"] = bi.h;
  } else {
    doc["done"] = false;
  }
  return json(200, doc);
}

// Leitura em pedacos (para previa e exportacao): GET /api/file?name=img_a.bin&offset=0 -> {"size":N,"data":"<base64 de ate 3 kB>"}
HttpResponse ApiService::fileRead(const HttpRequest& req) {
  const std::string name = queryParam(req.query, "name");
  const long off = atol(queryParam(req.query, "offset").c_str());
  if (!isSafeFileName(name)) return err(400, "nome de arquivo inválido");
  auto r = d_.fs->open(name);
  if (!r) return err(404, "arquivo não existe");
  if (off < 0 || (size_t)off > r->size()) return err(400, "deslocamento inválido");
  uint8_t buf[3072];
  const size_t n = r->readAt((size_t)off, buf, sizeof buf);
  JsonDocument doc;
  doc["size"] = (uint32_t)r->size();
  doc["data"] = base64Encode(buf, n);
  return json(200, doc);
}

HttpResponse ApiService::fileDelete(const HttpRequest& req) {
  const std::string name = queryParam(req.query, "name");
  if (!isSafeFileName(name)) return err(400, "nome de arquivo inválido");
  if (!d_.fs->fileExists(name)) return err(404, "arquivo não existe");
  const Layout l = d_.layouts->load();
  for (const auto& f : LayoutStore::referencedFiles(l))
    if (f == name) return err(409, "o arquivo está em uso pelo tema ativo; troque o tema antes de apagá-lo");
  d_.fs->remove(name);
  JsonDocument doc;
  doc["ok"] = true;
  return json(200, doc);
}

HttpResponse ApiService::profiles(const HttpRequest& req, const std::string& action) {
  if (action == "list") {
    JsonDocument doc;
    JsonArray a = doc["profiles"].to<JsonArray>();
    for (const auto& n : d_.layouts->profiles()) a.add(n);
    doc["max"] = kMaxProfiles;
    return json(200, doc);
  }
  const std::string name = queryParam(req.query, "name");
  if (action == "get") {
    std::string body;
    if (!d_.layouts->readProfile(name, body)) return err(404, "perfil não encontrado");
    HttpResponse r;
    r.body = body;
    return r;
  }
  if (action == "delete") {
    if (!d_.layouts->deleteProfile(name)) return err(404, "perfil não encontrado");
    JsonDocument doc;
    doc["ok"] = true;
    return json(200, doc);
  }
  if (req.method != "POST") return err(405, "use POST");
  Report rep;
  const bool ok = d_.layouts->saveProfile(name, req.body, rep);
  return reportJson(ok, rep);
}

}  // namespace civic

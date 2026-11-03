#pragma once
// API HTTP local do editor (independente do transporte: WebServer no ESP32, sockets no simulador, chamada direta nos testes).
// Somente configuracao visual: NAO existe rota para enviar comandos ao carro nem para atualizar o firmware.
#include <cstdint>
#include <functional>
#include <string>

#include "civic/file_store.h"
#include "civic/layout.h"
#include "civic/layout_store.h"
#include "civic/vehicle_store.h"

namespace civic {

struct HttpRequest {
  std::string method;  // "GET", "POST"
  std::string path;    // "/api/catalog"
  std::string query;   // "name=img_a.bin&offset=0"
  std::string body;
};
struct HttpResponse {
  int status = 200;
  std::string type = "application/json; charset=utf-8";
  std::string body;
  bool gzip = false;  // corpo ja comprimido (Content-Encoding: gzip)
  const uint8_t* raw = nullptr;  // alternativa a 'body' para ativos embutidos (nao copiados)
  size_t raw_len = 0;
};

// Quem aplica o layout na interface (executado no contexto do LVGL; a implementacao faz o encaminhamento).
class ILayoutHost {
 public:
  virtual ~ILayoutHost() = default;
  // Aplica o layout na tela. persistent=false: pre-visualizacao temporaria (nao e gravada).
  virtual bool applyLayout(const Layout& l, bool persistent, std::string& err) = 0;
  virtual void revertPreview() = 0;
};

struct WebAsset {
  const uint8_t* data = nullptr;
  size_t len = 0;
  bool gzip = true;
};

struct ApiInfo {
  std::string firmware = "0.2.0";
  std::string mode;               // "real", "demo", "simulador"
  int builtin_frames = 6;
  bool simulated = false;
};

struct ApiDeps {
  VehicleStore* store = nullptr;
  IFileStore* fs = nullptr;
  LayoutStore* layouts = nullptr;
  ILayoutHost* host = nullptr;
  WebAsset editor;
  ApiInfo info;
  std::function<uint32_t()> now_ms;
  std::function<int()> heap_kb;            // < 0 se indisponivel
  std::function<void()> on_exit;           // "Sair da personalizacao"
};

class ApiService {
 public:
  explicit ApiService(ApiDeps d) : d_(std::move(d)) {}
  HttpResponse handle(const HttpRequest& req);

 private:
  HttpResponse catalog();
  HttpResponse values();
  HttpResponse info();
  HttpResponse layoutGet();
  HttpResponse layoutPost(const std::string& action, const HttpRequest& req);
  HttpResponse filesList();
  HttpResponse fileChunk(const HttpRequest& req);
  HttpResponse fileRead(const HttpRequest& req);
  HttpResponse fileDelete(const HttpRequest& req);
  HttpResponse profiles(const HttpRequest& req, const std::string& action);
  HttpResponse reportJson(bool ok, const Report& rep, int fail_status = 422);
  ApiDeps d_;
};

std::string queryParam(const std::string& query, const std::string& key);

}  // namespace civic

#include "customize_service.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_mac.h>
#include <esp_system.h>

namespace {
// Memoria minima (medida em tempo de execucao) para subir Wi-Fi + servidor. Valores conservadores, A CONFIRMAR NA PLACA.
constexpr size_t kMinFreeHeap = 70 * 1024;
constexpr size_t kMinLargestBlock = 40 * 1024;
}  // namespace

bool CustomizeService::start(civic::CustomizeInfo* info) {
  if (running_) return true;
  const size_t freeb = ESP.getFreeHeap(), largest = ESP.getMaxAllocHeap();
  if (freeb < kMinFreeHeap || largest < kMinLargestBlock) {
    snprintf(info->note, sizeof info->note, "Memória insuficiente (%u kB livres, bloco %u kB).", (unsigned)(freeb / 1024), (unsigned)(largest / 1024));
    return false;
  }
  uint8_t mac[6];
  esp_efuse_mac_get_default(mac);
  snprintf(info->ssid, sizeof info->ssid, "RevDash-%02X%02X", mac[4], mac[5]);
  static const char alphabet[] = "abcdefghjkmnpqrstuvwxyz23456789";  // sem caracteres ambiguos
  for (int i = 0; i < 8; ++i) info->password[i] = alphabet[esp_random() % (sizeof alphabet - 1)];
  info->password[8] = '\0';  // WPA2: minimo de 8 caracteres; nova a cada abertura, nunca gravada

  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(info->ssid, info->password, /*channel=*/6, /*hidden=*/0, /*max_connection=*/2)) {
    WiFi.mode(WIFI_OFF);
    snprintf(info->note, sizeof info->note, "Não foi possível iniciar o Wi-Fi.");
    return false;
  }
  snprintf(info->url, sizeof info->url, "http://%s", WiFi.softAPIP().toString().c_str());
  server_.onNotFound([this] { handle(); });
  server_.begin();
  running_ = true;
  stop_req_ = false;
  task_done_ = false;
  xTaskCreatePinnedToCore(taskEntry, "web", 6144, this, 1, &task_, 0);
  Serial.printf("[web] editor em %s (rede %s)\n", info->url, info->ssid);
  return true;
}

void CustomizeService::taskEntry(void* p) {
  CustomizeService* self = static_cast<CustomizeService*>(p);
  while (!self->stop_req_) {
    self->server_.handleClient();
    vTaskDelay(pdMS_TO_TICKS(2));
  }
  self->task_done_ = true;
  vTaskDelete(nullptr);
}

void CustomizeService::stop() {
  if (!running_) return;
  stop_req_ = true;
  for (int i = 0; i < 100 && !task_done_; ++i) delay(10);
  server_.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);  // radio desligado: nada do editor continua ativo
  running_ = false;
  task_ = nullptr;
  Serial.println(F("[web] editor encerrado"));
}

// Converte a requisicao do WebServer para a ApiService (transporte independente). Nada aqui toca o LVGL:
// a ApiService encaminha mudancas de tela pela LayoutBridge, que as executa no contexto da interface.
void CustomizeService::handle() {
  civic::HttpRequest req;
  const HTTPMethod m = server_.method();
  req.method = m == HTTP_GET ? "GET" : m == HTTP_POST ? "POST" : "OTHER";
  req.path = server_.uri().c_str();
  for (int i = 0; i < server_.args(); ++i) {
    const String n = server_.argName(i);
    if (n == "plain") continue;
    if (!req.query.empty()) req.query += '&';
    req.query += n.c_str();
    req.query += '=';
    req.query += server_.arg(i).c_str();
  }
  if (server_.hasArg("plain")) req.body = server_.arg("plain").c_str();
  if (m != HTTP_GET && m != HTTP_POST) {
    server_.send(405, "text/plain", "metodo nao permitido");
    return;
  }
  const civic::HttpResponse r = api_.handle(req);
  server_.sendHeader("Cache-Control", "no-store");
  if (r.gzip) server_.sendHeader("Content-Encoding", "gzip");
  if (r.raw) server_.send_P(r.status, r.type.c_str(), (PGM_P)r.raw, r.raw_len);
  else server_.send(r.status, r.type.c_str(), r.body.c_str());
}

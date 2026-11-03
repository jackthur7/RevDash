#pragma once
// Modo "Personalizar": Wi-Fi proprio (WPA2, senha aleatoria a cada abertura) + servidor HTTP local servindo o editor
// e a ApiService. Funciona sem internet. Ao sair, o servidor e o Wi-Fi sao desligados.
#include <WebServer.h>

#include "civic/api.h"
#include "civic_ui/app.h"

class CustomizeService {
 public:
  explicit CustomizeService(civic::ApiService& api) : api_(api), server_(80) {}
  bool start(civic::CustomizeInfo* info);  // false: info->note explica (ex.: memoria insuficiente)
  void stop();
  bool running() const { return running_; }

 private:
  static void taskEntry(void* self);
  void handle();
  civic::ApiService& api_;
  WebServer server_;
  TaskHandle_t task_ = nullptr;
  volatile bool running_ = false;
  volatile bool stop_req_ = false;
  volatile bool task_done_ = true;
};

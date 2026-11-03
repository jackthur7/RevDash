#pragma once
// Servidor HTTP minimo (somente 127.0.0.1) que expoe a MESMA ApiService do firmware. Uma conexao por vez.
#include <atomic>
#include <string>
#include <thread>

#include "civic/api.h"

namespace sim {

class HttpServer {
 public:
  HttpServer(civic::ApiService& api, int port) : api_(api), port_(port) {}
  ~HttpServer() { stop(); }
  bool start();
  void stop();
  int port() const { return port_; }
  bool running() const { return running_; }

 private:
  void loop();
  void serve(int fd);
  civic::ApiService& api_;
  int port_;
  int listen_fd_ = -1;
  std::atomic<bool> running_{false};
  std::thread th_;
};

}  // namespace sim

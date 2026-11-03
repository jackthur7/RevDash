#include "http_server.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>

namespace sim {

namespace {
const char* reason(int s) {
  switch (s) {
    case 200: return "OK";
    case 204: return "No Content";
    case 400: return "Bad Request";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 409: return "Conflict";
    case 413: return "Payload Too Large";
    case 422: return "Unprocessable Entity";
    case 507: return "Insufficient Storage";
    default: return "Error";
  }
}
bool sendAll(int fd, const char* p, size_t n) {
  while (n) {
    const ssize_t k = ::send(fd, p, n, MSG_NOSIGNAL);
    if (k <= 0) return false;
    p += k;
    n -= (size_t)k;
  }
  return true;
}
}  // namespace

bool HttpServer::start() {
  if (running_) return true;
  listen_fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
  if (listen_fd_ < 0) return false;
  int one = 1;
  setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_port = htons((uint16_t)port_);
  inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);  // somente local
  if (::bind(listen_fd_, (sockaddr*)&a, sizeof a) != 0 || ::listen(listen_fd_, 4) != 0) {
    ::close(listen_fd_);
    listen_fd_ = -1;
    return false;
  }
  running_ = true;
  th_ = std::thread([this] { loop(); });
  return true;
}

void HttpServer::stop() {
  if (!running_) return;
  running_ = false;
  if (th_.joinable()) th_.join();
  if (listen_fd_ >= 0) ::close(listen_fd_);
  listen_fd_ = -1;
}

void HttpServer::loop() {
  while (running_) {
    pollfd p{listen_fd_, POLLIN, 0};
    if (::poll(&p, 1, 200) <= 0) continue;
    const int c = ::accept(listen_fd_, nullptr, nullptr);
    if (c < 0) continue;
    timeval tv{5, 0};
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    serve(c);
    ::close(c);
  }
}

void HttpServer::serve(int fd) {
  std::string buf;
  char tmp[4096];
  size_t hdr_end = std::string::npos;
  while (hdr_end == std::string::npos && buf.size() < 16384) {
    const ssize_t n = ::recv(fd, tmp, sizeof tmp, 0);
    if (n <= 0) return;
    buf.append(tmp, (size_t)n);
    hdr_end = buf.find("\r\n\r\n");
  }
  if (hdr_end == std::string::npos) return;
  const std::string head = buf.substr(0, hdr_end);
  civic::HttpRequest req;
  const size_t sp1 = head.find(' '), sp2 = head.find(' ', sp1 + 1);
  if (sp1 == std::string::npos || sp2 == std::string::npos) return;
  req.method = head.substr(0, sp1);
  std::string target = head.substr(sp1 + 1, sp2 - sp1 - 1);
  const size_t q = target.find('?');
  req.path = target.substr(0, q);
  if (q != std::string::npos) req.query = target.substr(q + 1);
  size_t clen = 0;
  const size_t cl = head.find("Content-Length:");
  const size_t cl2 = head.find("content-length:");
  const size_t at = cl != std::string::npos ? cl : cl2;
  if (at != std::string::npos) clen = (size_t)atol(head.c_str() + at + 15);
  if (clen > 64 * 1024) {
    const char* r = "HTTP/1.1 413 Payload Too Large\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    sendAll(fd, r, strlen(r));
    return;
  }
  req.body = buf.substr(hdr_end + 4);
  while (req.body.size() < clen) {
    const ssize_t n = ::recv(fd, tmp, sizeof tmp, 0);
    if (n <= 0) return;
    req.body.append(tmp, (size_t)n);
  }
  req.body.resize(clen);

  civic::HttpResponse r = api_.handle(req);
  const char* data = r.raw ? (const char*)r.raw : r.body.data();
  const size_t len = r.raw ? r.raw_len : r.body.size();
  char h[384];
  int n = snprintf(h, sizeof h, "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nCache-Control: no-store\r\nConnection: close\r\n%s\r\n", r.status,
                   reason(r.status), r.type.c_str(), len, r.gzip ? "Content-Encoding: gzip\r\n" : "");
  if (sendAll(fd, h, (size_t)n)) sendAll(fd, data, len);
}

}  // namespace sim

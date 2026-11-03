#pragma once
// Arquivos do usuario do simulador em um diretorio (equivalente ao LittleFS da placa), com capacidade limitada
// para reproduzir os limites de espaco do firmware.
#include <filesystem>
#include <fstream>

#include "civic/file_store.h"

namespace sim {

class DirFileStore : public civic::IFileStore {
 public:
  explicit DirFileStore(std::string dir, size_t capacity = 1048576) : dir_(std::move(dir)), cap_(capacity) {
    std::filesystem::create_directories(dir_);
  }
  bool fileExists(const std::string& n) const override { return ok(n) && std::filesystem::is_regular_file(path(n)); }
  bool read(const std::string& n, std::string& out, size_t max) override {
    if (!ok(n)) return false;
    std::ifstream f(path(n), std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), {});
    return out.size() <= max;
  }
  bool write(const std::string& n, const void* d, size_t len) override {
    if (!ok(n)) return false;
    const size_t old = fileExists(n) ? std::filesystem::file_size(path(n)) : 0;
    if (usedBytes() - old + len > cap_) return false;
    std::ofstream f(path(n), std::ios::binary | std::ios::trunc);
    f.write((const char*)d, (std::streamsize)len);
    f.flush();
    if (!f) {
      f.close();
      std::filesystem::remove(path(n));
      return false;
    }
    return true;
  }
  bool append(const std::string& n, const void* d, size_t len) override {
    if (!ok(n) || usedBytes() + len > cap_) return false;
    std::ofstream f(path(n), std::ios::binary | std::ios::app);
    f.write((const char*)d, (std::streamsize)len);
    f.flush();
    return (bool)f;
  }
  bool rename(const std::string& from, const std::string& to) override {
    if (!ok(from) || !ok(to) || !fileExists(from)) return false;
    std::error_code ec;
    std::filesystem::rename(path(from), path(to), ec);  // substitui o destino (POSIX)
    return !ec;
  }
  bool remove(const std::string& n) override {
    std::error_code ec;
    return ok(n) && std::filesystem::remove(path(n), ec);
  }
  std::vector<civic::FileInfo> list() override {
    std::vector<civic::FileInfo> v;
    for (const auto& e : std::filesystem::directory_iterator(dir_))
      if (e.is_regular_file()) v.push_back({e.path().filename().string(), (size_t)e.file_size()});
    return v;
  }
  size_t totalBytes() override { return cap_; }
  size_t usedBytes() override {
    size_t u = 0;
    for (const auto& f : list()) u += f.size;
    return u;
  }
  std::unique_ptr<civic::IFileReader> open(const std::string& n) override {
    if (!fileExists(n)) return nullptr;
    struct R : civic::IFileReader {
      std::ifstream f;
      size_t sz;
      size_t size() const override { return sz; }
      size_t readAt(size_t off, void* buf, size_t len) override {
        f.clear();
        f.seekg((std::streamoff)off);
        f.read((char*)buf, (std::streamsize)len);
        return (size_t)f.gcount();
      }
    };
    auto r = std::unique_ptr<R>(new R());
    r->f.open(path(n), std::ios::binary);
    r->sz = std::filesystem::file_size(path(n));
    return r;
  }

 private:
  static bool ok(const std::string& n) { return !n.empty() && n.find('/') == std::string::npos && n.find('\\') == std::string::npos && n != "." && n != ".."; }
  std::string path(const std::string& n) const { return dir_ + "/" + n; }
  std::string dir_;
  size_t cap_;
};

}  // namespace sim

#pragma once
// Arquivos do usuario (tema, perfis, imagens) na particao LittleFS da flash.
#include <LittleFS.h>

#include <mutex>

#include "civic/file_store.h"

class LittleFsStore : public civic::IFileStore {
 public:
  bool begin();  // monta (formata na primeira vez)
  bool fileExists(const std::string& n) const override;
  bool read(const std::string& name, std::string& out, size_t max_bytes) override;
  bool write(const std::string& name, const void* data, size_t n) override;
  bool append(const std::string& name, const void* data, size_t n) override;
  bool rename(const std::string& from, const std::string& to) override;
  bool remove(const std::string& name) override;
  std::vector<civic::FileInfo> list() override;
  size_t totalBytes() override;
  size_t usedBytes() override;
  std::unique_ptr<civic::IFileReader> open(const std::string& name) override;

 private:
  static bool okName(const std::string& n) { return !n.empty() && n.size() < 32 && n.find('/') == std::string::npos && n != "." && n != ".."; }
  mutable std::recursive_mutex m_;
  bool mounted_ = false;
};

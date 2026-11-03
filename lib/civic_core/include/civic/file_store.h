#pragma once
// Armazenamento de arquivos do usuario (layout, perfis, imagens). Espaco de nomes plano (sem diretorios):
// nomes validados por quem chama (isSafeFileName/isValidId). Implementacoes: LittleFS (firmware),
// diretorio (simulador), memoria (testes, com injecao de falhas).
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "civic/layout.h"

namespace civic {

struct FileInfo {
  std::string name;
  size_t size = 0;
};

class IFileReader {
 public:
  virtual ~IFileReader() = default;
  virtual size_t size() const = 0;
  virtual size_t readAt(size_t offset, void* buf, size_t n) = 0;  // retorna bytes lidos
};

class IFileStore : public IFileExists {
 public:
  virtual ~IFileStore() = default;
  virtual bool read(const std::string& name, std::string& out, size_t max_bytes) = 0;
  virtual bool write(const std::string& name, const void* data, size_t n) = 0;   // cria/substitui; em falha nao deixa o arquivo parcial
  virtual bool append(const std::string& name, const void* data, size_t n) = 0;  // anexa (cria se preciso)
  virtual bool rename(const std::string& from, const std::string& to) = 0;       // substitui o destino
  virtual bool remove(const std::string& name) = 0;
  virtual std::vector<FileInfo> list() = 0;
  virtual size_t totalBytes() = 0;
  virtual size_t usedBytes() = 0;
  virtual std::unique_ptr<IFileReader> open(const std::string& name) = 0;
  size_t freeBytes() { return totalBytes() > usedBytes() ? totalBytes() - usedBytes() : 0; }
};

// Memoria, com capacidade limitada e falhas programaveis (para testar gravacao interrompida e falta de espaco).
class MemoryFileStore : public IFileStore {
 public:
  explicit MemoryFileStore(size_t capacity = 1u << 20) : capacity_(capacity) {}
  bool fileExists(const std::string& n) const override { return files_.count(n) > 0; }
  bool read(const std::string& name, std::string& out, size_t max_bytes) override;
  bool write(const std::string& name, const void* data, size_t n) override;
  bool append(const std::string& name, const void* data, size_t n) override;
  bool rename(const std::string& from, const std::string& to) override;
  bool remove(const std::string& name) override;
  std::vector<FileInfo> list() override;
  size_t totalBytes() override { return capacity_; }
  size_t usedBytes() override;
  std::unique_ptr<IFileReader> open(const std::string& name) override;

  // injecao de falhas
  int fail_writes_after = -1;     // >= 0: apos este numero de escritas/anexos bem-sucedidos, as seguintes falham
  bool fail_renames = false;
  void setCapacity(size_t c) { capacity_ = c; }
  int write_count = 0;

 private:
  bool tick();
  std::map<std::string, std::string> files_;
  size_t capacity_;
};

}  // namespace civic

#include "civic/file_store.h"

#include <algorithm>
#include <cstring>

namespace civic {

namespace {
class MemReader : public IFileReader {
 public:
  explicit MemReader(std::string d) : d_(std::move(d)) {}
  size_t size() const override { return d_.size(); }
  size_t readAt(size_t off, void* buf, size_t n) override {
    if (off >= d_.size()) return 0;
    const size_t k = std::min(n, d_.size() - off);
    memcpy(buf, d_.data() + off, k);
    return k;
  }

 private:
  std::string d_;
};
}  // namespace

bool MemoryFileStore::tick() {
  if (fail_writes_after >= 0 && write_count >= fail_writes_after) return false;
  ++write_count;
  return true;
}

size_t MemoryFileStore::usedBytes() {
  size_t u = 0;
  for (const auto& kv : files_) u += kv.second.size();
  return u;
}

bool MemoryFileStore::read(const std::string& name, std::string& out, size_t max_bytes) {
  auto it = files_.find(name);
  if (it == files_.end() || it->second.size() > max_bytes) return false;
  out = it->second;
  return true;
}

bool MemoryFileStore::write(const std::string& name, const void* data, size_t n) {
  if (!tick()) return false;
  size_t old = files_.count(name) ? files_[name].size() : 0;
  if (usedBytes() - old + n > capacity_) return false;  // sem espaco: arquivo anterior preservado
  files_[name].assign((const char*)data, n);
  return true;
}

bool MemoryFileStore::append(const std::string& name, const void* data, size_t n) {
  if (!tick()) {
    return false;
  }
  if (usedBytes() + n > capacity_) return false;
  files_[name].append((const char*)data, n);
  return true;
}

bool MemoryFileStore::rename(const std::string& from, const std::string& to) {
  if (fail_renames) return false;
  auto it = files_.find(from);
  if (it == files_.end()) return false;
  files_[to] = std::move(it->second);
  files_.erase(from);
  return true;
}

bool MemoryFileStore::remove(const std::string& name) { return files_.erase(name) > 0; }

std::vector<FileInfo> MemoryFileStore::list() {
  std::vector<FileInfo> v;
  for (const auto& kv : files_) v.push_back({kv.first, kv.second.size()});
  return v;
}

std::unique_ptr<IFileReader> MemoryFileStore::open(const std::string& name) {
  auto it = files_.find(name);
  if (it == files_.end()) return nullptr;
  return std::unique_ptr<IFileReader>(new MemReader(it->second));
}

}  // namespace civic

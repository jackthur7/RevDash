#include "littlefs_store.h"

bool LittleFsStore::begin() {
  // rotulo "spiffs" = nome da particao de dados em partitions.csv
  mounted_ = LittleFS.begin(/*formatOnFail=*/true, "/littlefs", 10, "spiffs");
  return mounted_;
}

bool LittleFsStore::fileExists(const std::string& n) const {
  std::lock_guard<std::recursive_mutex> g(m_);
  return mounted_ && okName(n) && LittleFS.exists(("/" + n).c_str());
}

bool LittleFsStore::read(const std::string& name, std::string& out, size_t max_bytes) {
  std::lock_guard<std::recursive_mutex> g(m_);
  if (!mounted_ || !okName(name)) return false;
  File f = LittleFS.open(("/" + name).c_str(), "r");
  if (!f || f.size() > max_bytes) return false;
  out.resize(f.size());
  const size_t n = f.read((uint8_t*)&out[0], out.size());
  return n == out.size();
}

bool LittleFsStore::write(const std::string& name, const void* data, size_t n) {
  std::lock_guard<std::recursive_mutex> g(m_);
  if (!mounted_ || !okName(name)) return false;
  const std::string p = "/" + name;
  File f = LittleFS.open(p.c_str(), "w");
  if (!f) return false;
  const size_t w = f.write((const uint8_t*)data, n);
  f.close();
  if (w != n) {
    LittleFS.remove(p.c_str());  // nao deixa arquivo parcial
    return false;
  }
  return true;
}

bool LittleFsStore::append(const std::string& name, const void* data, size_t n) {
  std::lock_guard<std::recursive_mutex> g(m_);
  if (!mounted_ || !okName(name)) return false;
  File f = LittleFS.open(("/" + name).c_str(), "a");
  if (!f) return false;
  const size_t w = f.write((const uint8_t*)data, n);
  f.close();
  return w == n;
}

bool LittleFsStore::rename(const std::string& from, const std::string& to) {
  std::lock_guard<std::recursive_mutex> g(m_);
  if (!mounted_ || !okName(from) || !okName(to)) return false;
  const std::string a = "/" + from, b = "/" + to;
  if (!LittleFS.exists(a.c_str())) return false;
  if (LittleFS.exists(b.c_str())) LittleFS.remove(b.c_str());  // LittleFS nao substitui o destino
  return LittleFS.rename(a.c_str(), b.c_str());
}

bool LittleFsStore::remove(const std::string& name) {
  std::lock_guard<std::recursive_mutex> g(m_);
  return mounted_ && okName(name) && LittleFS.remove(("/" + name).c_str());
}

std::vector<civic::FileInfo> LittleFsStore::list() {
  std::lock_guard<std::recursive_mutex> g(m_);
  std::vector<civic::FileInfo> v;
  if (!mounted_) return v;
  File root = LittleFS.open("/");
  for (File f = root.openNextFile(); f; f = root.openNextFile()) {
    if (f.isDirectory()) continue;
    std::string n = f.name();
    if (!n.empty() && n[0] == '/') n.erase(0, 1);
    v.push_back({n, (size_t)f.size()});
  }
  return v;
}

size_t LittleFsStore::totalBytes() { return mounted_ ? LittleFS.totalBytes() : 0; }
size_t LittleFsStore::usedBytes() { return mounted_ ? LittleFS.usedBytes() : 0; }

namespace {
class Reader : public civic::IFileReader {
 public:
  Reader(std::recursive_mutex& m, File f) : m_(m), f_(std::move(f)), size_(f_.size()) {}
  size_t size() const override { return size_; }
  size_t readAt(size_t off, void* buf, size_t n) override {
    std::lock_guard<std::recursive_mutex> g(m_);
    if (!f_.seek(off)) return 0;
    return f_.read((uint8_t*)buf, n);
  }

 private:
  std::recursive_mutex& m_;
  File f_;
  size_t size_;
};
}  // namespace

std::unique_ptr<civic::IFileReader> LittleFsStore::open(const std::string& name) {
  std::lock_guard<std::recursive_mutex> g(m_);
  if (!mounted_ || !okName(name)) return nullptr;
  File f = LittleFS.open(("/" + name).c_str(), "r");
  if (!f) return nullptr;
  return std::unique_ptr<civic::IFileReader>(new Reader(m_, std::move(f)));
}

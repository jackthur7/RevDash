#include "civic/layout_store.h"

#include <algorithm>
#include <cstdio>

namespace civic {

namespace {
constexpr const char* kActive = "layout.json";
constexpr const char* kBackup = "layout.bak";
constexpr const char* kTmp = "layout.tmp";
}  // namespace

ValidateCtx LayoutStore::ctx() const {
  ValidateCtx c;
  c.files = &fs_;
  c.builtin_frames = builtin_frames_;
  return c;
}

bool LayoutStore::validate(const std::string& json, Layout* parsed, Report& rep) const {
  Layout l;
  if (!parseLayout(json, l, rep)) return false;
  validateLayout(l, ctx(), rep);
  if (!rep.ok()) return false;
  if (parsed) *parsed = std::move(l);
  return true;
}

Layout LayoutStore::load(Source* src, Report* rep_out) {
  struct Cand { const char* name; Source s; };
  for (const Cand& c : {Cand{kActive, Source::Saved}, Cand{kBackup, Source::Backup}}) {
    std::string json;
    if (!fs_.read(c.name, json, kMaxLayoutJsonBytes)) continue;
    Report rep;
    Layout l;
    if (validate(json, &l, rep)) {
      if (src) *src = c.s;
      return l;
    }
    if (rep_out) *rep_out = rep;  // guarda o motivo da rejeicao para diagnostico
  }
  if (src) *src = Source::Default;
  return defaultLayout();
}

bool LayoutStore::save(const std::string& json, Layout* parsed, Report& rep) {
  Layout l;
  if (!validate(json, &l, rep)) return false;
  // grava o tema NORMALIZADO (o que sera de fato aplicado), nao o texto bruto recebido
  const std::string canon = serializeLayout(l);
  if (fs_.freeBytes() < canon.size() * 2 + 512) {
    rep.error("", "sem espaço livre suficiente na memória do RevDash para gravar o tema");
    return false;
  }
  if (!fs_.write(kTmp, canon.data(), canon.size())) {
    fs_.remove(kTmp);
    rep.error("", "falha ao gravar o tema (nenhuma alteração foi feita; o tema anterior foi mantido)");
    return false;
  }
  std::string back;  // confere o que foi gravado antes de trocar
  Layout again;
  Report rep2;
  if (!fs_.read(kTmp, back, kMaxLayoutJsonBytes) || back != canon || !validate(back, &again, rep2)) {
    fs_.remove(kTmp);
    rep.error("", "a gravação do tema não pôde ser conferida; o tema anterior foi mantido");
    return false;
  }
  const bool had = fs_.fileExists(kActive);
  if (had && !fs_.rename(kActive, kBackup)) {
    fs_.remove(kTmp);
    rep.error("", "não foi possível preservar o tema anterior; nada foi alterado");
    return false;
  }
  if (!fs_.rename(kTmp, kActive)) {
    if (had) fs_.rename(kBackup, kActive);  // desfaz
    fs_.remove(kTmp);
    rep.error("", "falha ao ativar o tema; o tema anterior foi restaurado");
    return false;
  }
  if (parsed) *parsed = std::move(l);
  return true;
}

bool LayoutStore::restoreDefault() {
  fs_.remove(kActive);
  fs_.remove(kBackup);
  fs_.remove(kTmp);
  return !fs_.fileExists(kActive);
}

namespace {
bool profileFile(const std::string& name, std::string& file) {
  if (!isValidId(name)) return false;
  file = "prof_" + name + ".json";
  return true;
}
}  // namespace

std::vector<std::string> LayoutStore::profiles() {
  std::vector<std::string> v;
  for (const auto& f : fs_.list()) {
    if (f.name.rfind("prof_", 0) == 0 && f.name.size() > 10 && f.name.compare(f.name.size() - 5, 5, ".json") == 0)
      v.push_back(f.name.substr(5, f.name.size() - 10));
  }
  std::sort(v.begin(), v.end());
  return v;
}

bool LayoutStore::saveProfile(const std::string& name, const std::string& json, Report& rep) {
  std::string file;
  if (!profileFile(name, file)) {
    rep.error("name", "nome de perfil inválido (use a-z, 0-9, _ ou -, até 16 caracteres)");
    return false;
  }
  Layout l;
  if (!validate(json, &l, rep)) return false;
  const auto existing = profiles();
  if (std::find(existing.begin(), existing.end(), name) == existing.end() && (int)existing.size() >= kMaxProfiles) {
    rep.error("name", "limite de " + std::to_string(kMaxProfiles) + " perfis salvos; apague um antes");
    return false;
  }
  const std::string canon = serializeLayout(l);
  if (!fs_.write("prof.tmp", canon.data(), canon.size()) || !fs_.rename("prof.tmp", file)) {
    fs_.remove("prof.tmp");
    rep.error("", "falha ao gravar o perfil");
    return false;
  }
  return true;
}

bool LayoutStore::readProfile(const std::string& name, std::string& json) {
  std::string file;
  return profileFile(name, file) && fs_.read(file, json, kMaxLayoutJsonBytes);
}

bool LayoutStore::deleteProfile(const std::string& name) {
  std::string file;
  return profileFile(name, file) && fs_.remove(file);
}

std::vector<std::string> LayoutStore::referencedFiles(const Layout& l) {
  std::vector<std::string> v;
  auto add = [&](const std::string& s) {
    if (s.rfind("file:", 0) == 0) v.push_back(s.substr(5));
  };
  add(l.splash.left);
  add(l.splash.right);
  for (const auto& p : l.pages) {
    for (const auto& w : p.widgets) {
      if (w.type == WType::Image) add(w.src);
      if (w.type == WType::RpmAnim && w.anim_src == "files") {
        for (int i = 0; i < w.frames; ++i) {
          char n[24];
          snprintf(n, sizeof n, "anim_%02d.bin", i);
          v.push_back(n);
        }
      }
    }
  }
  return v;
}

}  // namespace civic

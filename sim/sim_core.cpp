#include "sim_core.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "civic_ui/anim_config.h"
#include "civic_assets/assets.h"
#include "civic/webasset.h"

namespace sim {

bool FileSettingsStore::load(civic::Settings& s) {
  FILE* f = fopen(path_.c_str(), "r");
  if (!f) return false;
  char line[96];
  bool any = false;
  while (fgets(line, sizeof line, f)) {
    unsigned v;
    if (sscanf(line, "shift_rpm=%u", &v) == 1) { s.shift_rpm = (uint16_t)v; any = true; }
    else if (sscanf(line, "shift_enabled=%u", &v) == 1) s.shift_enabled = v != 0;
    else if (sscanf(line, "shift_user_set=%u", &v) == 1) s.shift_user_set = v != 0;
    else if (sscanf(line, "brightness=%u", &v) == 1) s.brightness_pct = (uint8_t)v;
  }
  fclose(f);
  return any;
}

bool FileSettingsStore::save(const civic::Settings& s) {
  FILE* f = fopen(path_.c_str(), "w");
  if (!f) return false;
  fprintf(f, "shift_rpm=%u\nshift_enabled=%u\nshift_user_set=%u\nbrightness=%u\n", (unsigned)s.shift_rpm,
          s.shift_enabled ? 1u : 0u, s.shift_user_set ? 1u : 0u, (unsigned)s.brightness_pct);
  fclose(f);
  return true;
}

namespace {
civic::ISettingsStore& pick(SimCore& c, const std::string& file) {
  if (file.empty()) return c.mem_store;
  c.file_store.reset(new FileSettingsStore(file));
  return *c.file_store;
}
}  // namespace

SimCore::SimCore(civic::Scenario scenario, const std::string& settings_file, civic::IFileStore* ext_fs, uint32_t boot_ms)
    : session(adapter, store),
      settings(pick(*this, settings_file)),
      own_fs(ext_fs ? nullptr : new civic::MemoryFileStore(512 * 1024)),
      fs(ext_fs ? ext_fs : own_fs.get()),
      layouts(*fs, (int)kRpmFrameCount),
      boot_ms_(boot_ms),
      scenario_(scenario) {}
// observacao: 'pick' usa membros ja construidos (mem_store/file_store sao declarados antes de 'settings').

uint32_t SimCore::svcNow(void* u) { return static_cast<SimCore*>(u)->now_; }
void SimCore::svcBacklight(void* u, uint8_t pct) { static_cast<SimCore*>(u)->backlight_ = pct; }
void SimCore::svcReconnect(void* u) {
  SimCore* c = static_cast<SimCore*>(u);
  c->reconnects_++;
  c->session.requestReconnect(c->now_);
}

bool SimCore::svcCustStart(void* u, civic::CustomizeInfo* i) {
  SimCore* c = static_cast<SimCore*>(u);
  snprintf(i->ssid, sizeof i->ssid, "(simulador)");
  snprintf(i->password, sizeof i->password, "-");
  snprintf(i->url, sizeof i->url, "http://127.0.0.1:8765");
  if (c->on_customize_start) return c->on_customize_start(i);
  return true;
}
void SimCore::svcCustStop(void* u) {
  SimCore* c = static_cast<SimCore*>(u);
  if (c->on_customize_stop) c->on_customize_stop();
}
void SimCore::svcWanted(void* u, uint64_t m) { static_cast<SimCore*>(u)->session.setWantedMask(m); }
void SimCore::svcPaused(void* u, bool p) { static_cast<SimCore*>(u)->session.setPaused(p); }

void SimCore::begin(uint32_t now_ms) {
  now_ = now_ms;
  settings.load();
  adapter.setOscillationTargets(civic::kAnimBounds, civic::kAnimBoundCount, settings.get().shift_rpm);
  adapter.setScenario(scenario_, now_ms);
  store.update([](civic::Snapshot& s) { s.simulated = true; });

  civic::UiServices svc;
  svc.now_ms = svcNow;
  svc.set_backlight = svcBacklight;
  svc.request_reconnect = svcReconnect;
  svc.customize_start = svcCustStart;
  svc.customize_stop = svcCustStop;
  svc.set_wanted = svcWanted;
  svc.set_obd_paused = svcPaused;
  svc.user = this;
  app.reset(new civic::App(store, settings, svc, /*simulated=*/true));
  app->setMediaStore(fs);
  app->setLayout(layouts.load());  // tema salvo (ou o padrao se nao houver/for invalido)
  if (boot_ms_) app->setBootMsOverride(boot_ms_);
  app->attachBridge(&bridge);
  civic::ApiDeps d;
  d.store = &store;
  d.fs = fs;
  d.layouts = &layouts;
  d.host = &bridge;
  d.info.mode = "simulador";
  d.info.simulated = true;
  d.info.builtin_frames = (int)kRpmFrameCount;
  d.now_ms = [this] { return now_; };
  d.on_exit = [this] { bridge.requestExit(); };
  d.editor = civic::webEditorAsset();
  api.reset(new civic::ApiService(d));
  app->begin();
  session.begin(now_ms);  // a conexao inicia em segundo plano, sem bloquear a apresentacao
}

void SimCore::step(uint32_t now_ms) {
  now_ = now_ms;
  // o centro da oscilacao acompanha o limite configurado
  adapter.setOscillationTargets(civic::kAnimBounds, civic::kAnimBoundCount, settings.get().shift_rpm);
  adapter.tick(now_ms);
  session.service(now_ms);
}

void SimCore::setScenario(civic::Scenario s, uint32_t now_ms) {
  scenario_ = s;
  adapter.setScenario(s, now_ms);
  session.requestReconnect(now_ms);  // novo cenario = conjunto religado
}

}  // namespace sim

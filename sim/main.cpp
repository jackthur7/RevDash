// Simulador desktop do painel: executa a interface REAL (lib/civic_ui) em uma janela SDL 320x240 (ampliavel),
// com o mouse como toque e dados simulados por cenarios. NAO simula Bluetooth, touch resistivo fisico nem ELM327/ECU reais.
#include <SDL2/SDL.h>
#include <lvgl.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "civic/layout.h"
#include "dir_file_store.h"
#include "headless.h"
#include "http_server.h"
#include "sim_core.h"

namespace sim {
int generateScreenshots(const std::string& dir);  // shots.cpp
int recordTour(const std::string& dir);
}

namespace {

sim::SimCore* g_core = nullptr;
std::string g_shot_dir = ".";
int g_shot_count = 0;

struct KeyScenario {
  SDL_Keycode key;
  civic::Scenario scenario;
};
const KeyScenario kKeys[] = {
    {SDLK_1, civic::Scenario::Drive},       {SDLK_2, civic::Scenario::Idle},
    {SDLK_3, civic::Scenario::Sweep},       {SDLK_4, civic::Scenario::OscShift},
    {SDLK_5, civic::Scenario::OscFrames},   {SDLK_6, civic::Scenario::RpmZero},
    {SDLK_7, civic::Scenario::EcuDropout},  {SDLK_8, civic::Scenario::AdapterStall},
    {SDLK_9, civic::Scenario::AdapterNoEcu},{SDLK_0, civic::Scenario::Reconnect},
    {SDLK_MINUS, civic::Scenario::Unsupported}, {SDLK_EQUALS, civic::Scenario::AllParams},
};
const char* kKeyLabels[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "="};

uint32_t tickCb() { return SDL_GetTicks(); }

void saveSnapshot() {
  lv_draw_buf_t* snap = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB565);
  if (!snap) return;
  const int w = (int)snap->header.w, h = (int)snap->header.h;
  std::vector<uint8_t> rgb((size_t)w * h * 3);
  for (int y = 0; y < h; ++y) {
    const uint16_t* row = (const uint16_t*)((const uint8_t*)snap->data + (size_t)y * snap->header.stride);
    for (int x = 0; x < w; ++x) {
      const uint16_t p = row[x];
      uint8_t* o = &rgb[((size_t)y * w + x) * 3];
      o[0] = (uint8_t)(((p >> 11) & 0x1F) * 255 / 31);
      o[1] = (uint8_t)(((p >> 5) & 0x3F) * 255 / 63);
      o[2] = (uint8_t)((p & 0x1F) * 255 / 31);
    }
  }
  char path[256];
  snprintf(path, sizeof path, "%s/captura_%03d.png", g_shot_dir.c_str(), ++g_shot_count);
  if (sim::writePng(path, rgb.data(), w, h)) printf("captura salva: %s\n", path);
  lv_draw_buf_destroy(snap);
}

// Observa as teclas sem consumir os eventos do mouse que o LVGL usa como toque.
int keyWatch(void*, SDL_Event* ev) {
  if (ev->type != SDL_KEYDOWN || ev->key.repeat || !g_core) return 0;
  const SDL_Keycode k = ev->key.keysym.sym;
  for (const auto& ks : kKeys) {
    if (ks.key == k) {
      g_core->setScenario(ks.scenario, SDL_GetTicks());
      printf("cenario: %s\n", civic::scenarioName(ks.scenario));
      return 0;
    }
  }
  if (k == SDLK_p) saveSnapshot();
  if (k == SDLK_ESCAPE || k == SDLK_q) std::exit(0);
  return 0;
}

void usage() {
  printf(
      "uso: revdash_sim [--scenario NOME] [--zoom N] [--settings ARQUIVO] [--boot-ms MS]\n"
      "               [--shots DIR]  (gera capturas headless e sai)\n               [--dump-layout] (imprime o JSON do tema padrao)\n               [--record DIR] (quadros PNG de um roteiro, para GIF)   [--list]\n\n"
      "Teclas na janela (mouse = toque):\n");
  for (size_t i = 0; i < sizeof kKeys / sizeof kKeys[0]; ++i)
    printf("  %s  %-16s %s\n", kKeyLabels[i], civic::scenarioKey(kKeys[i].scenario), civic::scenarioName(kKeys[i].scenario));
  printf("  p  salva captura PNG       q/Esc  sai\n");
}

}  // namespace

int main(int argc, char** argv) {
  civic::Scenario scenario = civic::Scenario::Drive;
  int zoom = 3;
  uint32_t boot_ms = 0;
  std::string settings_file, shots_dir, record_dir, data_dir = "revdash_data";
  int editor_port = 8765;
  bool editor_now = false;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : ""; };
    if (a == "--scenario") {
      if (!civic::scenarioFromKey(next(), scenario)) {
        fprintf(stderr, "cenario desconhecido\n");
        usage();
        return 2;
      }
    } else if (a == "--zoom") zoom = std::atoi(next());
    else if (a == "--settings") settings_file = next();
    else if (a == "--boot-ms") boot_ms = (uint32_t)std::atoi(next());
    else if (a == "--shots") shots_dir = next();
    else if (a == "--data") data_dir = next();
    else if (a == "--editor") editor_now = true;
    else if (a == "--editor-port") editor_port = std::atoi(next());
    else if (a == "--record") record_dir = next();
    else if (a == "--dump-layout") {  // JSON do tema padrao (base de tools/video2frames.py)
      printf("%s\n", civic::serializeLayout(civic::defaultLayout()).c_str());
      return 0;
    }
    else if (a == "--shot-dir") g_shot_dir = next();
    else if (a == "--list" || a == "--help" || a == "-h") {
      usage();
      return 0;
    } else {
      fprintf(stderr, "argumento desconhecido: %s\n", a.c_str());
      usage();
      return 2;
    }
  }
  if (!shots_dir.empty()) return sim::generateScreenshots(shots_dir);
  if (!record_dir.empty()) return sim::recordTour(record_dir);
  if (zoom < 1) zoom = 1;

  lv_init();
  lv_tick_set_cb(tickCb);
  lv_display_t* disp = lv_sdl_window_create(320, 240);
  lv_sdl_window_set_zoom(disp, (uint8_t)zoom);
  lv_sdl_window_set_title(disp, "RevDash - SIMULADOR (320x240)");
  lv_sdl_mouse_create();

  sim::DirFileStore store(data_dir);  // imagens e temas do usuario (equivalente ao LittleFS da placa)
  sim::SimCore core(scenario, settings_file, &store, boot_ms);
  g_core = &core;
  std::unique_ptr<sim::HttpServer> server;
  auto startServer = [&]() {
    if (server && server->running()) return true;
    server.reset(new sim::HttpServer(*core.api, editor_port));
    return server->start();
  };
  core.on_customize_start = [&](civic::CustomizeInfo* i) {
    if (!startServer()) {
      snprintf(i->note, sizeof i->note, "Porta %d ocupada: use --editor-port.", editor_port);
      return false;
    }
    snprintf(i->url, sizeof i->url, "http://127.0.0.1:%d", editor_port);
    printf("editor: http://127.0.0.1:%d\n", editor_port);
    fflush(stdout);
    return true;
  };
  core.on_customize_stop = [&]() {
    if (server) server->stop();
    printf("editor encerrado\n");
    fflush(stdout);
  };
  core.begin(SDL_GetTicks());
  if (editor_now) {
    if (startServer()) printf("editor: http://127.0.0.1:%d\n", editor_port);
    else fprintf(stderr, "nao foi possivel abrir a porta %d\n", editor_port);
    fflush(stdout);
  }
  SDL_AddEventWatch(keyWatch, nullptr);
  usage();
  printf("\ncenario inicial: %s\n", civic::scenarioName(scenario));

  for (;;) {
    core.step(SDL_GetTicks());
    const uint32_t wait = lv_timer_handler();
    SDL_Delay(wait > 4 ? 4 : (wait ? wait : 1));
  }
}

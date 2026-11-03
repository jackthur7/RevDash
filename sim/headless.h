#pragma once
// Plataforma de execucao SEM janela, com tempo virtual (deterministico): usada pelos testes de UI e para
// gerar capturas de tela reproduziveis. O LVGL desenha o painel real num framebuffer 320x240 RGB565.
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <lvgl.h>

#include "sim_core.h"

namespace sim {

class HeadlessRig {
 public:
  static constexpr int kW = 320, kH = 240;

  explicit HeadlessRig(civic::Scenario s = civic::Scenario::Drive, const std::string& settings_file = "",
                       uint32_t boot_ms = 0, civic::IFileStore* fs = nullptr);
  ~HeadlessRig();
  HeadlessRig(const HeadlessRig&) = delete;
  HeadlessRig& operator=(const HeadlessRig&) = delete;

  // Avanca o tempo virtual em passos de 5 ms: aquisicao OBD simulada + temporizadores do LVGL.
  void advance(uint32_t ms);

  // Entrada de toque (resistivo simulado por mouse). Coordenadas logicas 320x240.
  void press(int x, int y);
  void release();
  void tap(int x, int y, uint32_t hold_ms = 80);

  uint32_t now() const { return now_; }
  SimCore& core() { return *core_; }
  civic::App& app() { return *core_->app; }
  civic::ApiService& api() { return *core_->api; }

  // Captura do framebuffer em PNG (scale = ampliacao inteira por vizinho mais proximo).
  bool savePng(const std::string& path, int scale = 1) const;
  uint16_t pixel(int x, int y) const { return fb_[(size_t)y * kW + x]; }

 private:
  static uint32_t tickCb();
  static void flushCb(lv_display_t* d, const lv_area_t* a, uint8_t* px);
  static void readCb(lv_indev_t* i, lv_indev_data_t* d);

  std::vector<uint16_t> fb_;
  std::unique_ptr<SimCore> core_;
  uint32_t now_ = 100;
  int px_ = 0, py_ = 0;
  bool pressed_ = false;
};

// Grava um PNG RGB24 (usado pelo simulador e pelas capturas).
bool writePng(const std::string& path, const uint8_t* rgb24, int w, int h);

}  // namespace sim

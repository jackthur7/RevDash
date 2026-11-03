#include "headless.h"

#include <lvgl.h>

#include <cstdio>

#define LODEPNG_NO_COMPILE_CPP
extern "C" {
#include "src/libs/lodepng/lodepng.h"
}

namespace sim {

namespace {
HeadlessRig* g_rig = nullptr;
}

uint32_t HeadlessRig::tickCb() { return g_rig ? g_rig->now_ : 0; }

void HeadlessRig::flushCb(lv_display_t* d, const lv_area_t*, uint8_t*) { lv_display_flush_ready(d); }

void HeadlessRig::readCb(lv_indev_t*, lv_indev_data_t* d) {
  if (!g_rig) return;
  d->point.x = g_rig->px_;
  d->point.y = g_rig->py_;
  d->state = g_rig->pressed_ ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

HeadlessRig::HeadlessRig(civic::Scenario s, const std::string& settings_file, uint32_t boot_ms, civic::IFileStore* fs)
    : fb_((size_t)kW * kH, 0) {
  g_rig = this;
  lv_init();
  lv_tick_set_cb(tickCb);
  lv_display_t* disp = lv_display_create(kW, kH);
  lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
  lv_display_set_buffers(disp, fb_.data(), nullptr, (uint32_t)(fb_.size() * sizeof(uint16_t)),
                         LV_DISPLAY_RENDER_MODE_DIRECT);
  lv_display_set_flush_cb(disp, flushCb);
  lv_indev_t* in = lv_indev_create();
  lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(in, readCb);
  core_.reset(new SimCore(s, settings_file, fs, boot_ms));
  core_->bridge.setDirect(true);  // API e UI na mesma thread nos testes
  core_->begin(now_);
  lv_timer_handler();
}

HeadlessRig::~HeadlessRig() {
  lv_deinit();
  g_rig = nullptr;
}

void HeadlessRig::advance(uint32_t ms) {
  const uint32_t end = now_ + ms;
  while (now_ < end) {
    now_ += 5;
    core_->step(now_);
    lv_timer_handler();
  }
}

void HeadlessRig::press(int x, int y) {
  px_ = x;
  py_ = y;
  pressed_ = true;
}
void HeadlessRig::release() { pressed_ = false; }
void HeadlessRig::tap(int x, int y, uint32_t hold_ms) {
  press(x, y);
  advance(hold_ms);
  release();
  advance(60);
}

bool HeadlessRig::savePng(const std::string& path, int scale) const {
  const int w = kW * scale, h = kH * scale;
  std::vector<uint8_t> rgb((size_t)w * h * 3);
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      const uint16_t p = fb_[(size_t)(y / scale) * kW + (x / scale)];
      uint8_t* o = &rgb[((size_t)y * w + x) * 3];
      o[0] = (uint8_t)(((p >> 11) & 0x1F) * 255 / 31);
      o[1] = (uint8_t)(((p >> 5) & 0x3F) * 255 / 63);
      o[2] = (uint8_t)((p & 0x1F) * 255 / 31);
    }
  }
  return writePng(path, rgb.data(), w, h);
}

bool writePng(const std::string& path, const uint8_t* rgb24, int w, int h) {
  unsigned char* out = nullptr;
  size_t size = 0;
  // lodepng do LVGL grava arquivos via lv_fs (nao configurado no simulador): codifica em memoria e usa stdio.
  if (lodepng_encode24(&out, &size, rgb24, (unsigned)w, (unsigned)h) != 0) return false;
  FILE* f = fopen(path.c_str(), "wb");
  const bool ok = f && fwrite(out, 1, size, f) == size;
  if (f) fclose(f);
  lv_free(out);
  return ok;
}

}  // namespace sim

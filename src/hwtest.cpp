// Firmware de TESTE DE HARDWARE (env hwtest): cores do display, toque e calibracao de 3 pontos.
// Roda em retrato (240x320, orientacao nativa do painel) para que os pontos de calibracao fiquem no
// mesmo referencial do driver; a calibracao e gravada na NVS e aplicada pelos firmwares REAL/DEMO.
#if defined(CIVIC_MODE_HWTEST)
#include <Arduino.h>
#include <esp32_smartdisplay.h>

#include "nvs_store.h"

namespace {

lv_obj_t *page_colors, *page_touch, *page_cal;
lv_obj_t *lbl_touch, *cross_h, *cross_v, *lbl_cal, *target;
int cal_step = 0;
lv_point_t cal_screen[3] = {{30, 40}, {200, 90}, {110, 285}};
lv_point_t cal_touch[3];
bool was_pressed = false;
lv_point_t last_pt = {0, 0};

lv_obj_t* box(lv_obj_t* p, int x, int y, int w, int h, uint32_t c) {
  lv_obj_t* o = lv_obj_create(p);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_radius(o, 0, 0);
  lv_obj_set_style_border_width(o, 0, 0);
  lv_obj_set_style_pad_all(o, 0, 0);
  lv_obj_set_style_bg_color(o, lv_color_hex(c), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  return o;
}
lv_obj_t* text(lv_obj_t* p, const char* t, int x, int y, uint32_t c = 0xFFFFFF) {
  lv_obj_t* l = lv_label_create(p);
  lv_obj_set_style_text_color(l, lv_color_hex(c), 0);
  lv_label_set_text(l, t);
  lv_obj_set_pos(l, x, y);
  return l;
}

void showPage(lv_obj_t* pg) {
  lv_obj_t* all[3] = {page_colors, page_touch, page_cal};
  for (auto* o : all) { if (o == pg) lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); }
}

void startCal() {
  cal_step = 0;
  touch_calibration_data.valid = false;  // captura pontos brutos do driver
  lv_obj_set_pos(target, cal_screen[0].x - 10, cal_screen[0].y - 10);
  lv_label_set_text(lbl_cal, "Toque no alvo 1/3");
  showPage(page_cal);
}

void onBtn(lv_event_t* e) {
  intptr_t id = (intptr_t)lv_event_get_user_data(e);
  if (id == 0) showPage(page_colors);
  else if (id == 1) showPage(page_touch);
  else startCal();
}

lv_obj_t* btn(lv_obj_t* p, const char* t, int x, intptr_t id) {
  lv_obj_t* b = lv_button_create(p);
  lv_obj_set_pos(b, x, 276);
  lv_obj_set_size(b, 76, 40);
  lv_obj_t* l = lv_label_create(b);
  lv_label_set_text(l, t);
  lv_obj_center(l);
  lv_obj_add_event_cb(b, onBtn, LV_EVENT_CLICKED, (void*)id);
  return b;
}

void finishCal() {
  touch_calibration_data_t cal = smartdisplay_compute_touch_calibration(cal_screen, cal_touch);
  touch_calibration_data = cal;
  const bool saved = nvsSaveTouchCalibration(cal);
  char buf[160];
  snprintf(buf, sizeof buf, "Calibrado (%s).\nAx=%.3f Bx=%.3f Dx=%.1f\nAy=%.3f By=%.3f Dy=%.1f\nUse a aba Toque para conferir.",
           saved ? "salvo na NVS" : "FALHA ao salvar", cal.alphaX, cal.betaX, cal.deltaX, cal.alphaY, cal.betaY, cal.deltaY);
  lv_label_set_text(lbl_cal, buf);
  lv_obj_set_pos(target, -100, -100);
  Serial.println(buf);
}

}  // namespace

void hwtestSetup() {
  Serial.println(F("civic-dashboard HWTEST: cores / toque / calibracao"));
  smartdisplay_init();
  lv_display_set_rotation(lv_display_get_default(), LV_DISPLAY_ROTATION_0);
  lv_tick_set_cb([]() -> uint32_t { return millis(); });
  smartdisplay_lcd_set_backlight(0.8f);

  lv_obj_t* scr = lv_screen_active();
  lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);

  // Cores: vermelho, verde, azul, branco, preto + degrade; marca no canto superior esquerdo.
  page_colors = box(scr, 0, 0, 240, 270, 0x000000);
  const uint32_t cols[5] = {0xFF0000, 0x00FF00, 0x0000FF, 0xFFFFFF, 0x000000};
  for (int i = 0; i < 5; ++i) box(page_colors, i * 48, 0, 48, 150, cols[i]);
  for (int i = 0; i < 16; ++i) box(page_colors, i * 15, 150, 15, 40, lv_color_to_u32(lv_color_make(i * 17, i * 17, i * 17)) & 0xFFFFFF);
  box(page_colors, 0, 0, 24, 24, 0xFFFF00);
  text(page_colors, "amarelo = canto superior esquerdo\ncores devem ser R G B branco preto;\nse trocadas/invertidas: outra variante\nda placa (veja o README)", 4, 196);

  page_touch = box(scr, 0, 0, 240, 270, 0x101010);
  lbl_touch = text(page_touch, "toque na tela", 6, 6);
  text(page_touch, "x,y no referencial retrato", 6, 28, 0x808080);
  cross_h = box(page_touch, 0, -10, 240, 1, 0x00FFFF);
  cross_v = box(page_touch, -10, 0, 1, 270, 0x00FFFF);

  page_cal = box(scr, 0, 0, 240, 270, 0x000020);
  lbl_cal = text(page_cal, "", 6, 120);
  target = box(scr, -100, -100, 20, 20, 0xFF0000);
  lv_obj_set_style_radius(target, 10, 0);

  btn(scr, "Cores", 4, 0);
  btn(scr, "Toque", 82, 1);
  btn(scr, "Calibrar", 160, 2);
  showPage(page_colors);

  lv_obj_move_foreground(target);
}

void hwtestLoop() {
  lv_timer_handler();

  lv_indev_t* in = lv_indev_get_next(nullptr);
  if (in) {
    const bool pressed = lv_indev_get_state(in) == LV_INDEV_STATE_PRESSED;
    lv_point_t p;
    lv_indev_get_point(in, &p);
    if (pressed) last_pt = p;
    if (!lv_obj_has_flag(page_touch, LV_OBJ_FLAG_HIDDEN) && pressed) {
      char b[48];
      snprintf(b, sizeof b, "x=%d y=%d", p.x, p.y);
      lv_label_set_text(lbl_touch, b);
      lv_obj_set_y(cross_h, p.y);
      lv_obj_set_x(cross_v, p.x);
    }
    // calibracao: usa o ponto no instante em que o dedo e solto (valor estavel)
    if (!lv_obj_has_flag(page_cal, LV_OBJ_FLAG_HIDDEN) && cal_step < 3 && was_pressed && !pressed && last_pt.y < 270) {
      cal_touch[cal_step] = last_pt;
      Serial.printf("[cal] alvo %d: tela=(%d,%d) toque=(%d,%d)\n", cal_step + 1, cal_screen[cal_step].x, cal_screen[cal_step].y, last_pt.x, last_pt.y);
      cal_step++;
      if (cal_step < 3) {
        lv_obj_set_pos(target, cal_screen[cal_step].x - 10, cal_screen[cal_step].y - 10);
        char b[32];
        snprintf(b, sizeof b, "Toque no alvo %d/3", cal_step + 1);
        lv_label_set_text(lbl_cal, b);
      } else {
        finishCal();
      }
    }
    was_pressed = pressed;
  }
  delay(5);
}
#endif

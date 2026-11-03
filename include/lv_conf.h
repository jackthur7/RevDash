/**
 * lv_conf.h compartilhado entre o firmware (ESP32) e o simulador desktop (SDL).
 * Só estão listadas opções que diferem dos padrões do LVGL 9.2.2
 * (lv_conf_internal.h preenche o restante). Mantenha um único arquivo para que
 * a interface se comporte igual nos dois alvos.
 */
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_DEPTH 16

/* Memória: heap do sistema (ESP32: heap interno; simulador: malloc). */
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CLIB
#define LV_USE_STDLIB_STRING LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB

#define LV_DEF_REFR_PERIOD 33          /* ms entre redesenhos (~30 fps máx.) */
#define LV_INDEV_DEF_READ_PERIOD 20

#define LV_USE_OS LV_OS_NONE

/* Logs do LVGL: apenas avisos/erros. */
#define LV_USE_LOG 1
#define LV_LOG_LEVEL LV_LOG_LEVEL_WARN
#ifdef CIVIC_SIM
#define LV_LOG_PRINTF 1
#endif

/* Fontes: somente a fonte padrão embutida; as fontes do painel (com acentos
 * do português) são geradas por tools/build_fonts.sh e ficam em lib/civic_assets. */
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14

/* Widgets usados pela interface. */
#define LV_USE_ANIMIMG 0
#define LV_USE_CALENDAR 0
#define LV_USE_CHART 0
#define LV_USE_COLORWHEEL 0
#define LV_USE_IMGBTN 0
#define LV_USE_KEYBOARD 0
#define LV_USE_LED 0
#define LV_USE_LIST 0
#define LV_USE_MENU 0
#define LV_USE_METER 0
#define LV_USE_MSGBOX 0
#define LV_USE_SPAN 0
#define LV_USE_SPINBOX 0
#define LV_USE_SPINNER 0
#define LV_USE_TABVIEW 0
#define LV_USE_TILEVIEW 0
#define LV_USE_WIN 0
#define LV_USE_TEXTAREA 0
#define LV_USE_TABLE 0
#define LV_USE_DROPDOWN 0
#define LV_USE_ROLLER 0
#define LV_USE_CHECKBOX 0
#define LV_USE_SWITCH 1
#define LV_USE_BUTTONMATRIX 0
#define LV_USE_CANVAS 1                /* usado pelos placeholders/telas de teste */
#define LV_USE_LABEL 1
#define LV_USE_BAR 1
#define LV_USE_ARC 1
#define LV_USE_SLIDER 1
#define LV_USE_LINE 1

#define LV_BUILD_EXAMPLES 0
#define LV_BUILD_DEMOS 0

#ifdef CIVIC_SIM
/* Simulador: janela SDL + captura de tela (snapshot) */
#define LV_USE_SDL 1
#define LV_SDL_BUF_COUNT 1
#define LV_SDL_FULLSCREEN 0
#define LV_SDL_DIRECT_EXIT 1
#define LV_USE_SNAPSHOT 1
#define LV_USE_LODEPNG 1               /* codificador PNG usado nas capturas */
#define LV_USE_PERF_MONITOR 0
#endif

#endif /* LV_CONF_H */

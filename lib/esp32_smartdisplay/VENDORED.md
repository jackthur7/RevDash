# esp32_smartdisplay (copia vendorizada)

- Origem: https://github.com/rzeldent/esp32-smartdisplay — tag `2.1.1`, commit `327322c80430b9fedddc870f0de60dac03194ebd`
- Licenca: MIT (arquivo `LICENSE`)
- Conteudo: `src/` e `include/` sem alteracoes. Unica mudanca: `library.json` sem a secao
  `dependencies` (que pedia `lvgl/lvgl@^9.2.2` ao registro do PlatformIO). O LVGL 9.2.2 e fixado
  em `platformio.ini` por tag do GitHub, o que permite compilar sem acesso ao registro e com
  a mesma versao em todas as maquinas.
- Para atualizar: substitua `src/` e `include/` pela nova versao e confira a compatibilidade com o LVGL fixado.

## Alteracoes locais (para compilar com Arduino-ESP32 3.3.x / newlib atual)
- `include/esp32_smartdisplay.h` e `src/esp32_smartdisplay.c`: `uint interval` -> `unsigned int interval`
  (o tipo nao-padrao `uint` nao existe mais em C com o newlib do ESP-IDF 5.5).

## Definicoes de placa (`/boards`)
Os JSONs `esp32-2432S028R*.json` em `/boards` vem de
https://github.com/rzeldent/platformio-espressif32-sunton no commit `d8a92707f0af254daa71162cdd9eb40e38962286`
(o submodulo fixado por esta versao da biblioteca; versoes mais novas dos JSONs renomeiam macros
e NAO sao compativeis com a 2.1.1).
- `src/esp_panel_*.c`: `base.disp_off` -> `base.disp_on_off` (ESP-IDF 5.5 renomeou o callback e inverteu a semantica);
  adicionados wrappers `*_disp_on_off`.
- `src/lvgl_panel_*.c`, `src/lvgl_touch_xpt2046_spi.c`: removido o inicializador `.dc_as_cmd_phase`
  (campo removido de `esp_lcd_panel_io_spi_config_t` no IDF 5.5; o comportamento padrao do sinal D/C e o mesmo).
- `src/lvgl_touch_xpt2046_spi.c`: `driver/spi_common_internal.h` -> `esp_private/spi_common_internal.h`.

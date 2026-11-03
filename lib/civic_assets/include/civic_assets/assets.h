#pragma once
// Fontes e imagens do painel. Todos os dados ficam na flash (const).
#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

// Fontes com Latin-1 completo (acentos do portugues); *_num_* tem apenas digitos e sinais.
LV_FONT_DECLARE(civic_font_12)
LV_FONT_DECLARE(civic_font_16)
LV_FONT_DECLARE(civic_font_20)
LV_FONT_DECLARE(civic_font_28)
LV_FONT_DECLARE(civic_num_36)
LV_FONT_DECLARE(civic_num_72)

// Apresentacao inicial (PLACEHOLDERS ate as artes finais): assets/boot/honda.png e gengar.png
LV_IMAGE_DECLARE(img_boot_honda);
LV_IMAGE_DECLARE(img_boot_gengar);

// Quadros da animacao por RPM, em ordem crescente de rotacao (assets/rpm_frames/frame_NN.png).
extern const lv_image_dsc_t* const kRpmFrames[];
extern const uint8_t kRpmFrameCount;

#ifdef __cplusplus
}
#endif

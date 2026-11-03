#!/usr/bin/env bash
# Gera as fontes do painel (com acentos do português) a partir de Montserrat Medium (SIL OFL).
# Requer Node.js (usa npx lv_font_conv, versão fixada). Os arquivos gerados são versionados em
# lib/civic_assets/src/fonts/, então este script só precisa ser executado ao mudar tamanhos/faixas.
set -euo pipefail
cd "$(dirname "$0")/.."
TTF=tools/fonts/Montserrat-Medium.ttf
OUT=lib/civic_assets/src/fonts
mkdir -p "$OUT"
CONV="npx --yes lv_font_conv@1.5.3"

# Texto: Latin-1 completo (ç ã é ê ó í ° etc.) + marcador "•".
text_font() { # nome tamanho
  $CONV --font "$TTF" --size "$2" --bpp 4 --no-compress --format lvgl \
        --range 0x20-0xFF,0x2022 --lv-font-name "$1" --lv-include lvgl.h \
        -o "$OUT/$1.c"
}
# Números: somente dígitos e sinais usados nos valores.
num_font() { # nome tamanho
  $CONV --font "$TTF" --size "$2" --bpp 4 --no-compress --format lvgl \
        --symbols "0123456789.,-:% " --lv-font-name "$1" --lv-include lvgl.h \
        -o "$OUT/$1.c"
}
text_font civic_font_12 12
text_font civic_font_16 16
text_font civic_font_20 20
text_font civic_font_28 28
num_font  civic_num_36 36
num_font  civic_num_72 72
echo "Fontes geradas em $OUT"

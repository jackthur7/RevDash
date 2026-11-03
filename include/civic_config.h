#pragma once
// Configuracao de compilacao do firmware. Dados pessoais do adaptador (MAC, nome, PIN) ficam em
// include/secrets.h, que NAO e versionado (copie secrets.example.h e preencha).
#if __has_include("secrets.h")
#include "secrets.h"
#endif

// --- adaptador ELM327 Bluetooth Classic (SPP) -----------------------------------------------------
#ifndef CIVIC_ELM_MAC
#define CIVIC_ELM_MAC ""        // ex.: "AA:BB:CC:DD:EE:FF" (preferivel ao nome)
#endif
#ifndef CIVIC_ELM_NAME
#define CIVIC_ELM_NAME ""       // ex.: "OBDII" (usado se o MAC estiver vazio)
#endif
#ifndef CIVIC_ELM_PIN
#define CIVIC_ELM_PIN "1234"    // PIN legado; clones costumam usar 1234 ou 0000
#endif
#ifndef CIVIC_ELM_RESPONSE_COUNT
#define CIVIC_ELM_RESPONSE_COUNT 1  // 0 se o clone responder "?" a consultas como "010C1"
#endif

// --- display ---------------------------------------------------------------------------------------
// Rotacao do LVGL para ficar na horizontal (320x240). Se a imagem sair de cabeca para baixo,
// troque por LV_DISPLAY_ROTATION_270.
#ifndef CIVIC_ROTATION
#define CIVIC_ROTATION LV_DISPLAY_ROTATION_90
#endif

// --- aquisicao OBD (tarefa FreeRTOS) -----------------------------------------------------------------
#define CIVIC_OBD_TASK_STACK 8192
#define CIVIC_OBD_TASK_PRIORITY 2
#define CIVIC_OBD_TASK_CORE 0   // junto da pilha Bluetooth; a UI (LVGL) roda no nucleo 1

#pragma once

// Configuração local do FAAD3 para o rádio ESP32-S3, sem Meson no build.
#include <esp_heap_caps.h>
#define COMMON_PREFIX faad_
#define MAX_CHANNELS 2
#define FAAD_DISABLE_USAC
#define FAAD_DISABLE_UNIDRC
#define FAAD_DISABLE_DOWNMIX
#define FAAC_CONST_TABLES
// Não disputar a RAM do DMA e do Wi-Fi quando faltar PSRAM.
#define AllocMemory(bytes) heap_caps_malloc((bytes), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
#define FreeMemory(ptr) heap_caps_free(ptr)

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("O2")
#endif

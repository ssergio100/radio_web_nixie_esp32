#pragma once

#include <Arduino.h>

constexpr uint16_t BITMAP_LINHA_LARGURA = 344;
constexpr uint16_t BITMAP_LINHA_ALTURA = 46;
constexpr uint16_t BITMAP_ROTULOS_LARGURA = 120;
constexpr uint16_t BITMAP_ROTULOS_ALTURA = 86;

extern const uint16_t BITMAP_LINHA_CORES[
    BITMAP_LINHA_LARGURA * BITMAP_LINHA_ALTURA
];
extern const uint16_t BITMAP_ROTULOS[
    BITMAP_ROTULOS_LARGURA * BITMAP_ROTULOS_ALTURA
];

#!/usr/bin/env python3
"""Gera os bitmaps RGB565 estaticos usados pelo exemplo color_test.

Os valores RGB565 sao calculados aqui, fora do firmware. O exemplo apenas
transfere os arrays prontos para o display com draw16bitRGBBitmap().
"""

from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


LARGURA_RETANGULO = 64
ALTURA_RETANGULO = 46
ESPACO_RETANGULOS = 6
QUANTIDADE_CORES = 5

LARGURA_LINHA = (
    QUANTIDADE_CORES * LARGURA_RETANGULO
    + (QUANTIDADE_CORES - 1) * ESPACO_RETANGULOS
)
ALTURA_LINHA = ALTURA_RETANGULO

LARGURA_ROTULOS = 120
ALTURA_ROTULOS = 86

CORES = (
    ("#F37736", 0xF3, 0x77, 0x36),
    ("#D9CFB7", 0xD9, 0xCF, 0xB7),
    ("#A9A18E", 0xA9, 0xA1, 0x8E),
    ("#605C51", 0x60, 0x5C, 0x51),
    ("#E8B104", 0xE8, 0xB1, 0x04),
)

FONTE_ROTULOS = Path(
    "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf"
)
TAMANHO_FONTE_ROTULOS = 14

DIRETORIO_EXEMPLO = Path(__file__).resolve().parents[1]
ARQUIVO_HEADER = DIRETORIO_EXEMPLO / "src" / "bitmaps_color_test.h"
ARQUIVO_CPP = DIRETORIO_EXEMPLO / "src" / "bitmaps_color_test.cpp"


def rgb565(r: int, g: int, b: int) -> int:
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def gerar_linha() -> list[int]:
    pixels = [0] * (LARGURA_LINHA * ALTURA_LINHA)
    for indice, (_, r, g, b) in enumerate(CORES):
        cor = rgb565(r, g, b)
        inicio_x = indice * (LARGURA_RETANGULO + ESPACO_RETANGULOS)
        for y in range(ALTURA_LINHA):
            base = y * LARGURA_LINHA
            for x in range(inicio_x, inicio_x + LARGURA_RETANGULO):
                pixels[base + x] = cor
    return pixels


def gerar_rotulos() -> list[int]:
    fonte = ImageFont.truetype(str(FONTE_ROTULOS), TAMANHO_FONTE_ROTULOS)
    imagem = Image.new("RGB", (LARGURA_ROTULOS, ALTURA_ROTULOS), (0, 0, 0))
    desenho = ImageDraw.Draw(imagem)
    desenho.text((0, 0), "Bitmap", font=fonte, fill=(255, 255, 255))
    desenho.text((0, 70), "Dinâmico", font=fonte, fill=(255, 255, 255))

    pixels = []
    for y in range(ALTURA_ROTULOS):
        for x in range(LARGURA_ROTULOS):
            r, g, b = imagem.getpixel((x, y))
            pixels.append(rgb565(r, g, b))
    return pixels


def formatar_array(nome: str, valores: list[int]) -> str:
    linhas = []
    for inicio in range(0, len(valores), 12):
        bloco = valores[inicio : inicio + 12]
        linhas.append(
            "    " + ", ".join(f"0x{valor:04X}" for valor in bloco) + ","
        )
    return (
        f"const uint16_t {nome}[{len(valores)}] PROGMEM = {{\n"
        + "\n".join(linhas)
        + "\n};\n"
    )


def main() -> None:
    linha = gerar_linha()
    rotulos = gerar_rotulos()

    header = f"""#pragma once

#include <Arduino.h>

constexpr uint16_t BITMAP_LINHA_LARGURA = {LARGURA_LINHA};
constexpr uint16_t BITMAP_LINHA_ALTURA = {ALTURA_LINHA};
constexpr uint16_t BITMAP_ROTULOS_LARGURA = {LARGURA_ROTULOS};
constexpr uint16_t BITMAP_ROTULOS_ALTURA = {ALTURA_ROTULOS};

extern const uint16_t BITMAP_LINHA_CORES[
    BITMAP_LINHA_LARGURA * BITMAP_LINHA_ALTURA
];
extern const uint16_t BITMAP_ROTULOS[
    BITMAP_ROTULOS_LARGURA * BITMAP_ROTULOS_ALTURA
];
"""

    cpp = (
        "// Gerado por tools/gerar_bitmaps.py; nao editar.\n"
        '#include "bitmaps_color_test.h"\n\n'
        + formatar_array("BITMAP_LINHA_CORES", linha)
        + "\n"
        + formatar_array("BITMAP_ROTULOS", rotulos)
    )

    ARQUIVO_HEADER.write_text(header, encoding="utf-8")
    ARQUIVO_CPP.write_text(cpp, encoding="utf-8")
    print(f"Gerado: {ARQUIVO_HEADER}")
    print(f"Gerado: {ARQUIVO_CPP}")


if __name__ == "__main__":
    main()

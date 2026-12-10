#!/usr/bin/env python3
"""Gera fontes 4-bpp embutidas para a interface NV3007.

O arquivo TTF e usado apenas nesta etapa offline. O firmware recebe bitmaps de
cobertura e nao depende de fonte ou sistema de arquivos em tempo de execucao.
"""

from pathlib import Path
import sys

from PIL import Image, ImageDraw, ImageFont


CARACTERES_RELOGIO = list(range(32, 127)) + [
    176,  # grau
    192,
    193,
    194,
    195,
    196,
    199,
    200,
    201,
    202,
    203,
    204,
    205,
    206,
    207,
    210,
    211,
    212,
    213,
    214,
    217,
    218,
    219,
    220,
    224,
    225,
    226,
    227,
    228,
    231,
    232,
    233,
    234,
    235,
    236,
    237,
    238,
    239,
    242,
    243,
    244,
    245,
    246,
    249,
    250,
    251,
    252,
]

SIZES = {
    "pequena": (12, range(32, 256)),
    "normal": (16, range(32, 256)),
    "destaque": (24, range(32, 256)),
    "frequencia": (56, [32, 45, 46, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58]),
    "relogio_13": (13, CARACTERES_RELOGIO),
    "relogio_14": (14, CARACTERES_RELOGIO),
    "relogio_15": (15, CARACTERES_RELOGIO),
    "segundos_relogio": (21, [45, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57]),
    "relogio": (96, [32, 45, 46, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58]),
    "valor": (40, range(32, 256)),
}

SIZES_MEDIUM = {
    "pequena_medium": (12, range(32, 256)),
    "relogio_13_medium": (13, CARACTERES_RELOGIO),
    "relogio_14_medium": (14, CARACTERES_RELOGIO),
    "relogio_15_medium": (15, CARACTERES_RELOGIO),
}

# O ':' da fonte Noto Sans fica alinhado à região baixa do texto. Na fonte
# grande do relógio, centraliza os dois pontos no corpo dos algarismos.
VERTICAL_ADJUSTMENTS = {
    ("relogio", 58): -9,
}


def pack_nibbles(pixels):
    packed = []
    for index in range(0, len(pixels), 2):
        high = (pixels[index] + 8) // 17
        low = (pixels[index + 1] + 8) // 17 if index + 1 < len(pixels) else 0
        packed.append((high << 4) | low)
    return packed


def glyph(font, codepoint):
    char = chr(codepoint)
    left, top, right, bottom = font.getbbox(char, anchor="ls")
    width = max(0, right - left)
    height = max(0, bottom - top)
    advance = int(round(font.getlength(char)))
    pixels = []
    if width and height:
        image = Image.new("L", (width, height), 0)
        draw = ImageDraw.Draw(image)
        draw.text((-left, -top), char, font=font, fill=255, anchor="ls")
        pixels = list(image.getdata())
    return left, top, width, height, advance, pack_nibbles(pixels)


def emit_array(output, ctype, name, values, per_line=16):
    output.append(f"const {ctype} {name}[] PROGMEM = {{")
    for index in range(0, len(values), per_line):
        chunk = values[index:index + per_line]
        output.append("    " + ", ".join(str(value) for value in chunk) + ",")
    output.append("};")
    output.append("")


def main():
    if len(sys.argv) not in (2, 3, 4):
        raise SystemExit(
            "uso: generate_aa_fonts.py fonte.ttf [arquivo_saida.cpp] [--medium]"
        )

    font_path = Path(sys.argv[1])
    output_path = Path(sys.argv[2]) if len(sys.argv) >= 3 else Path("src/render/ui_tft_fontes_aa.cpp")
    sizes = SIZES
    if len(sys.argv) == 4:
        if sys.argv[3] != "--medium":
            raise SystemExit("opcao invalida; use --medium")
        sizes = SIZES_MEDIUM
    output = [
        '// Gerado por tools/ui_assets/generate_aa_fonts.py; nao editar.',
        '#include "src/render/ui_tft_fontes_aa.h"',
        '',
    ]

    for name, (size, codepoints) in sizes.items():
        font = ImageFont.truetype(str(font_path), size)
        ascent, descent = font.getmetrics()
        bitmap = []
        glyphs = []
        for codepoint in codepoints:
            left, top, width, height, advance, packed = glyph(font, codepoint)
            top += VERTICAL_ADJUSTMENTS.get((name, codepoint), 0)
            offset = len(bitmap)
            bitmap.extend(packed)
            glyphs.append((codepoint, offset, width, height, advance, left, top))

        emit_array(output, "uint8_t", f"bitmap_{name}", bitmap)
        output.append(f"const GlifoFonteAa glifos_{name}[] PROGMEM = {{")
        for values in glyphs:
            output.append("    {" + ", ".join(str(value) for value in values) + "},")
        output.extend([
            "};",
            "",
            f"const FonteAa FONTE_AA_{name.upper()} = {{",
            f"    bitmap_{name}, glifos_{name}, {len(glyphs)}, {ascent}, {descent}",
            "};",
            "",
        ])

    output_path.write_text("\n".join(output), encoding="utf-8")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Gera fontes 4-bpp embutidas para a interface NV3007.

O arquivo TTF e usado apenas nesta etapa offline. O firmware recebe bitmaps de
cobertura e nao depende de fonte ou sistema de arquivos em tempo de execucao.
"""

from base64 import b64encode
import json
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

# As fontes Regular e os textos pequenos Medium já existem no firmware.
FONTES_POR_PESO = {
    500: ("frequencia", "segundos_relogio"),
    600: ("frequencia", "segundos_relogio", "pequena", "relogio_13", "relogio_14", "relogio_15"),
    700: ("frequencia", "segundos_relogio", "pequena", "relogio_13", "relogio_14", "relogio_15"),
}

DIGITOS_RELOGIO = tuple(map(ord, "0123456789"))
TAMANHOS_DIGITOS_RELOGIO = {
    "--orbitron-relogio": ("orbitron", (21, 32, 36, 38, 40, 53)),
    "--noto-relogio": ("noto", (21, 44, 50, 56)),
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


def glifos_tabulares(font, codepoints, largura_maxima=None):
    medidas = {codigo: glyph(font, codigo) for codigo in codepoints}
    largura_digito = max(
        max(largura, avanco)
        for _, _, largura, _, avanco, _ in medidas.values()
    )
    topo_comum = min(medida[1] for medida in medidas.values())
    base_comum = max(medida[1] + medida[3] for medida in medidas.values())
    altura_celula = base_comum - topo_comum
    for codigo, (_, topo, largura, altura, _, dados) in medidas.items():
        largura_celula = largura_digito
        pixels = [0] * (largura_celula * altura_celula)
        margem_x = (largura_celula - largura) // 2
        for y in range(altura):
            for x in range(largura):
                indice = y * largura + x
                byte = dados[indice // 2]
                alfa = byte & 15 if indice % 2 else byte >> 4
                destino = (y + topo - topo_comum) * largura_celula + x + margem_x
                pixels[destino] = alfa * 17
        if largura_maxima is not None and largura_celula > largura_maxima:
            mascara = Image.frombytes("L", (largura_celula, altura_celula), bytes(pixels))
            mascara = mascara.resize((largura_maxima, altura_celula), Image.Resampling.LANCZOS)
            pixels = list(mascara.getdata())
            largura_celula = largura_maxima
        yield codigo, (0, topo_comum, largura_celula, altura_celula,
                       largura_celula, pack_nibbles(pixels))


def main():
    modo = sys.argv[3] if len(sys.argv) >= 4 else ""
    digitos_relogio = modo in TAMANHOS_DIGITOS_RELOGIO
    if len(sys.argv) not in (2, 3, 4, 5) or (len(sys.argv) == 5 and not digitos_relogio):
        raise SystemExit(
            "uso: generate_aa_fonts.py fonte.ttf [arquivo_saida.cpp] "
            "[--medium|--pesos-relogio|--orbitron-relogio|--noto-relogio [previa.json]]"
        )

    font_path = Path(sys.argv[1])
    output_path = Path(sys.argv[2]) if len(sys.argv) >= 3 else Path("src/render/ui_tft_fontes_aa.cpp")
    fontes = [(nome, size, codepoints, None) for nome, (size, codepoints) in SIZES.items()]
    if len(sys.argv) >= 4:
        if sys.argv[3] == "--medium":
            fontes = [
                (nome, size, codepoints, None)
                for nome, (size, codepoints) in SIZES_MEDIUM.items()
            ]
        elif sys.argv[3] == "--pesos-relogio":
            fontes = [
                (f"{nome}_peso{peso}", *SIZES[nome], peso)
                for peso, nomes in FONTES_POR_PESO.items()
                for nome in nomes
            ]
        elif digitos_relogio:
            familia, tamanhos = TAMANHOS_DIGITOS_RELOGIO[modo]
            fontes = [
                (f"{familia}_{tamanho}_peso{peso}", tamanho, DIGITOS_RELOGIO, peso)
                for tamanho in tamanhos
                for peso in (400, 500, 600, 700)
            ]
        else:
            raise SystemExit("opção inválida para gerar a fonte")
    output = [
        '// Gerado por tools/ui_assets/generate_aa_fonts.py; nao editar.',
        '#include "src/render/ui_tft_fontes_aa.h"',
        '',
    ]

    previa = {}
    for name, size, codepoints, peso in fontes:
        font = ImageFont.truetype(str(font_path), size)
        if peso is not None:
            eixos = font.get_variation_axes()
            if not any(eixo["name"] == b"Weight" for eixo in eixos):
                raise SystemExit("a fonte do relogio precisa de um eixo Weight")
            font.set_variation_by_axes([
                peso if eixo["name"] == b"Weight" else eixo["default"]
                for eixo in eixos
            ])
        ascent, descent = font.getmetrics()
        bitmap = []
        glyphs = []
        # A variante alta mantém os mesmos 33 px por dígito da Orbitron de 40 px.
        largura_maxima = 33 if modo == "--orbitron-relogio" and size == 53 else None
        dados_glifos = glifos_tabulares(font, codepoints, largura_maxima) if digitos_relogio else (
            (codepoint, glyph(font, codepoint)) for codepoint in codepoints
        )
        for codepoint, (left, top, width, height, advance, packed) in dados_glifos:
            top += VERTICAL_ADJUSTMENTS.get((name, codepoint), 0)
            offset = len(bitmap)
            bitmap.extend(packed)
            glyphs.append((codepoint, offset, width, height, advance, left, top))
        if len(sys.argv) == 5:
            previa[name] = {
                "glyphs": {chr(codigo): [offset, largura, altura]
                           for codigo, offset, largura, altura, *_ in glyphs},
                "bitmap": b64encode(bytes(bitmap)).decode("ascii"),
            }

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
    if len(sys.argv) == 5:
        Path(sys.argv[4]).write_text(json.dumps(previa, separators=(",", ":")), encoding="utf-8")


if __name__ == "__main__":
    main()

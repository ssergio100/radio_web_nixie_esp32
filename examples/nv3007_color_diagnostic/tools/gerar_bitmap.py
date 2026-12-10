#!/usr/bin/env python3
"""Gera o bitmap RGB565 usado na segunda tela do diagnostico NV3007.

O bitmap e produzido offline a partir das mesmas fontes 4-bpp do firmware
principal. A composicao usa exatamente a formula de `misturarCor()` de
`src/render/ui_tft.cpp` e o layout de `desenharTextoVisivelNaBaseline()`,
incluindo o limite de avanco de `desenharTexto()`.

Execute a partir da raiz do repositorio:

    python3 examples/nv3007_color_diagnostic/tools/gerar_bitmap.py

O arquivo TTF nao e usado aqui: as mascaras de cobertura ja estao embutidas em
`src/render/ui_tft_fontes_aa.cpp`.
"""

from pathlib import Path
import re

RAIZ = Path(__file__).resolve().parents[3]
FONTE_CPP = RAIZ / "src" / "render" / "ui_tft_fontes_aa.cpp"
SAIDA_H = RAIZ / "examples" / "nv3007_color_diagnostic" / "src" / "bitmap_texto_rgb565.h"
SAIDA_CPP = RAIZ / "examples" / "nv3007_color_diagnostic" / "src" / "bitmap_texto_rgb565.cpp"

LARGURA = 120
ALTURA = 86
CENTRO_X = LARGURA // 2
BASELINE_AA = 50
BASELINE_TEXTO = 76

# Mesma ordem de CORES em src/main.cpp.
CORES = [
    ("LARANJA", 0xF3, 0x77, 0x36),
    ("BEGE", 0xD9, 0xCF, 0xB7),
    ("BEGE_ATENUADO", 0xA9, 0xA1, 0x8E),
    ("MARROM_ACINZENTADO", 0x60, 0x5C, 0x51),
    ("AMARELO", 0xE8, 0xB1, 0x04),
    ("VERMELHO", 0xFF, 0x00, 0x00),
    ("VERDE", 0x00, 0xFF, 0x00),
    ("AZUL", 0x00, 0x00, 0xFF),
    ("BRANCO", 0xFF, 0xFF, 0xFF),
]


def carregar_fonte(texto, nome):
    bloco_bitmap = re.search(
        rf"const uint8_t bitmap_{nome}\[\] PROGMEM = \{{(.*?)\}};",
        texto,
        re.S,
    )
    if not bloco_bitmap:
        raise SystemExit(f"bitmap_{nome} nao encontrado")
    bitmap = [int(valor) for valor in re.findall(r"\d+", bloco_bitmap.group(1))]

    bloco_glifos = re.search(
        rf"const GlifoFonteAa glifos_{nome}\[\] PROGMEM = \{{(.*?)\}};",
        texto,
        re.S,
    )
    if not bloco_glifos:
        raise SystemExit(f"glifos_{nome} nao encontrado")

    glifos = {}
    for entrada in re.findall(r"\{([^{}]+)\}", bloco_glifos.group(1)):
        valores = [int(valor.strip()) for valor in entrada.split(",")]
        codigo, offset, largura, altura, avanco, desloc_x, desloc_y = valores
        glifos[codigo] = {
            "offset": offset,
            "largura": largura,
            "altura": altura,
            "avanco": avanco,
            "dx": desloc_x,
            "dy": desloc_y,
        }
    return bitmap, glifos


def cobertura(bitmap, glifo, linha, coluna):
    pixel = linha * glifo["largura"] + coluna
    empacotado = bitmap[glifo["offset"] + pixel // 2]
    if pixel & 1:
        return empacotado & 0x0F
    return empacotado >> 4


def medir_texto(texto, glifos):
    cursor_x = 0
    esquerda = 0
    topo = 0
    direita = 0
    base = 0
    valida = False
    for caractere in texto:
        glifo = glifos[ord(caractere)]
        if glifo["largura"] > 0 and glifo["altura"] > 0:
            x = cursor_x + glifo["dx"]
            y = glifo["dy"]
            if not valida:
                esquerda, topo = x, y
                direita, base = x + glifo["largura"], y + glifo["altura"]
                valida = True
            else:
                esquerda = min(esquerda, x)
                topo = min(topo, y)
                direita = max(direita, x + glifo["largura"])
                base = max(base, y + glifo["altura"])
        cursor_x += max(1, glifo["avanco"])
    return esquerda, topo, direita, base


def cor565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def misturar_cor(fundo, frente, alfa4):
    fundo_r = (fundo >> 11) & 0x1F
    fundo_g = (fundo >> 5) & 0x3F
    fundo_b = fundo & 0x1F
    frente_r = (frente >> 11) & 0x1F
    frente_g = (frente >> 5) & 0x3F
    frente_b = frente & 0x1F
    r = (fundo_r * (15 - alfa4) + frente_r * alfa4 + 7) // 15
    g = (fundo_g * (15 - alfa4) + frente_g * alfa4 + 7) // 15
    b = (fundo_b * (15 - alfa4) + frente_b * alfa4 + 7) // 15
    return (r << 11) | (g << 5) | b


def desenhar_texto(bitmap_saida, texto, centro_x, baseline, fonte, paleta):
    bitmap_fonte, glifos = fonte
    esquerda, topo, direita, base = medir_texto(texto, glifos)
    largura = direita - esquerda
    origem_x = centro_x - largura // 2 - esquerda
    limite_direita = centro_x - largura // 2 + largura
    cursor_x = 0

    for caractere in texto:
        glifo = glifos[ord(caractere)]
        avanco = max(1, glifo["avanco"])
        if cursor_x + avanco > limite_direita:
            break
        for linha in range(glifo["altura"]):
            y = baseline + glifo["dy"] + linha
            if y < 0 or y >= ALTURA:
                continue
            for coluna in range(glifo["largura"]):
                x = origem_x + cursor_x + glifo["dx"] + coluna
                if x < 0 or x >= LARGURA:
                    continue
                alfa4 = cobertura(bitmap_fonte, glifo, linha, coluna)
                bitmap_saida[y * LARGURA + x] = paleta[alfa4]
        cursor_x += avanco


def gerar_bitmap(r, g, b, fonte_aa, fonte_texto):
    cor = cor565(r, g, b)
    fundo = 0
    paleta = [misturar_cor(fundo, cor, alfa) for alfa in range(16)]
    bitmap_saida = [fundo] * (LARGURA * ALTURA)
    desenhar_texto(bitmap_saida, "Aa", CENTRO_X, BASELINE_AA, fonte_aa, paleta)
    desenhar_texto(bitmap_saida, "Texto fino", CENTRO_X, BASELINE_TEXTO, fonte_texto, paleta)
    return bitmap_saida


def emitir_array(arquivo, nome, valores):
    arquivo.write(
        f"const uint16_t BITMAP_TEXTO_{nome}[BITMAP_TEXTO_LARGURA * BITMAP_TEXTO_ALTURA] PROGMEM = {{\n"
    )
    for inicio in range(0, len(valores), 12):
        bloco = ", ".join(f"0x{valor:04X}" for valor in valores[inicio:inicio + 12])
        arquivo.write(f"    {bloco},\n")
    arquivo.write("};\n\n")


def main():
    texto_fonte = FONTE_CPP.read_text(encoding="utf-8")
    fonte_aa = carregar_fonte(texto_fonte, "valor")
    fonte_texto = carregar_fonte(texto_fonte, "relogio_13")

    SAIDA_H.write_text(
        "\n".join([
            "#pragma once",
            "",
            "#include <Arduino.h>",
            "",
            "constexpr uint16_t BITMAP_TEXTO_LARGURA = 120;",
            "constexpr uint16_t BITMAP_TEXTO_ALTURA = 86;",
            "",
            "// Bitmaps gerados offline por tools/gerar_bitmap.py.",
            "extern const uint16_t BITMAP_TEXTO_LARANJA[];",
            "extern const uint16_t BITMAP_TEXTO_BEGE[];",
            "extern const uint16_t BITMAP_TEXTO_BEGE_ATENUADO[];",
            "extern const uint16_t BITMAP_TEXTO_MARROM_ACINZENTADO[];",
            "extern const uint16_t BITMAP_TEXTO_AMARELO[];",
            "extern const uint16_t BITMAP_TEXTO_VERMELHO[];",
            "extern const uint16_t BITMAP_TEXTO_VERDE[];",
            "extern const uint16_t BITMAP_TEXTO_AZUL[];",
            "extern const uint16_t BITMAP_TEXTO_BRANCO[];",
            "",
        ]),
        encoding="utf-8",
    )

    with SAIDA_CPP.open("w", encoding="utf-8") as arquivo:
        arquivo.write("// Gerado por tools/gerar_bitmap.py; nao editar.\n")
        arquivo.write('#include "bitmap_texto_rgb565.h"\n\n')
        for nome, r, g, b in CORES:
            emitir_array(arquivo, nome, gerar_bitmap(r, g, b, fonte_aa, fonte_texto))

    print(f"Gerado: {SAIDA_H}")
    print(f"Gerado: {SAIDA_CPP}")


if __name__ == "__main__":
    main()

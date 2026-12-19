#!/usr/bin/env python3
"""Gera os símbolos do painel e o pacote V4 de 64 px para a FFat."""

from pathlib import Path
from zlib import crc32

from generate_google_weather_v4 import ROLES, Rasterizer, compactar, encode


def main():
    root = Path(__file__).resolve().parents[2]
    rasterize = Rasterizer(64, 64, 64)
    dados = bytearray()
    entradas = []
    for nome, partes in ROLES.items():
        svg = (root / "docs/google-weather-v4" / f"{nome}_light.svg").read_bytes()
        icone = compactar(encode(svg, partes.split(), rasterize), rasterize.height)
        entradas.append(f"    {{{len(dados)}, {len(icone)}, 0x{crc32(icone):08x}U}},\n")
        dados.extend(icone)
    (root / "web/weather_v4_64.bin").write_bytes(dados)

    rasterizar_simbolo = Rasterizer(14, 14, 14)
    saida = ["// Gerado por tools/ui_assets/generate_clima_agora.py.\n"]
    for nome in ("chuva", "umidade", "vento"):
        svg = (root / "docs/icones_clima_agora" / f"{nome}.svg").read_bytes()
        alfa = [alfa for alfa, *_ in rasterizar_simbolo(svg)]
        saida.append(f"constexpr uint8_t ICONE_AGORA_{nome.upper()}[] PROGMEM = {{\n")
        saida.extend("    " + ", ".join(map(str, alfa[i:i+14])) + ",\n" for i in range(0, len(alfa), 14))
        saida.append("};\n")
    (root / "src/render/clima_agora_indicadores.inc").write_text("".join(saida), encoding="utf-8")
    indice = ["// Gerado por tools/ui_assets/generate_clima_agora.py.\n",
              "constexpr EntradaIconeGrande ICONES_V4_GRANDES[] = {\n", *entradas, "};\n"]
    (root / "src/render/google_weather_v4_large.inc").write_text("".join(indice), encoding="utf-8")
    print(f"V4 64 px: {len(dados)} bytes na FFat. Símbolos: {3*14*14} bytes em A8.")


if __name__ == "__main__":
    main()

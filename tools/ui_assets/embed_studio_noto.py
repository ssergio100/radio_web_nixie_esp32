"""Inclui no Estúdio as mesmas máscaras A4 que o firmware usa no relógio."""
import base64
import gzip
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
EDITOR = ROOT / "web/editor_tft_autonomo.html"


def main() -> None:
    arrays = {}
    for suffix in ("", "_medium", "_pesos_relogio", "_noto_relogio"):
        source = ROOT / f"src/render/ui_tft_fontes_aa{suffix}.cpp"
        arrays.update(re.findall(
            r"const (?:uint8_t|GlifoFonteAa) (\w+)\[\] PROGMEM = \{(.*?)\};",
            source.read_text(), re.S))
    faces = {}
    for weight, suffix in zip((400, 500, 600, 700), ("", "_medium", "_peso600", "_peso700")):
        for size in (12, 13, 14, 15, 21, 44, 50, 56):
            name = ("pequena" if size == 12 else f"relogio_{size}") + suffix
            if size >= 21:
                name = f"noto_{size}_peso{weight}"
            pixels = bytes(map(int, re.findall(r"\d+", arrays["bitmap_" + name])))
            glyphs = {}
            for row in re.findall(r"\{([^{}]+)\}", arrays["glifos_" + name]):
                code, offset, width, height, advance, dx, dy = map(int, row.split(","))
                if offset + (width * height + 1) // 2 > len(pixels):
                    raise ValueError(name)
                glyphs[chr(code)] = [offset, width, height, advance, dx, dy]
            faces[f"{size}_{weight}"] = [base64.b64encode(pixels).decode(), glyphs]
    payload = json.dumps(faces, separators=(",", ":")).encode()
    packed = base64.b64encode(gzip.compress(payload, mtime=0)).decode()
    html, count = re.subn(r"const notoPacked='[^']*';", f"const notoPacked='{packed}';",
                          EDITOR.read_text())
    if count != 1:
        raise ValueError("Marcador das fontes Noto Sans ausente ou duplicado")
    EDITOR.write_text(html)


if __name__ == "__main__":
    main()

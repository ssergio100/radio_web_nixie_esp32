#!/usr/bin/env python3
"""Sincroniza a tabela WMO da prévia independente com o firmware."""

import csv
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MAPPING = ROOT / "src/rede/mapeamento_clima.inc"
EDITOR = ROOT / "web/editor_tema_nv3007.html"
START = "// Início da tabela WMO gerada."
END = "// Fim da tabela WMO gerada."


def read_rows(provider: str) -> list[list[str]]:
    pattern = rf"^{provider}\((.*)\)$"
    return [
        next(csv.reader([row], skipinitialspace=True))
        for row in re.findall(pattern, MAPPING.read_text(encoding="utf-8"), re.M)
    ]


def main() -> None:
    rows = [
        [int(code), int(priority), instant == "true",
         v4_day.lower(), v4_night.lower(), description]
        for code, priority, instant, v4_day, v4_night, description
        in read_rows("WMO")
    ]
    data = ",\n".join("  " + json.dumps(row, ensure_ascii=False) for row in rows)
    block = f"{START}\nconst wmoRows=[\n{data}\n];\n{END}"
    original = EDITOR.read_text(encoding="utf-8")
    pattern = re.escape(START) + ".*?" + re.escape(END)
    updated, count = re.subn(pattern, lambda _: block, original, flags=re.S)
    if count != 1:
        raise ValueError("A prévia deve conter exatamente uma tabela WMO gerada.")
    if updated != original:
        EDITOR.write_text(updated, encoding="utf-8")


if __name__ == "__main__":
    main()

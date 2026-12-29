"""Incorpora apenas os trechos comuns compatíveis com o Estúdio offline."""
from pathlib import Path

web = Path(__file__).resolve().parents[1] / "web"
editor = web / "editor_tft_autonomo.html"
original = html = editor.read_text(encoding="utf-8")
for arquivo in ("comum.css", "comum.js"):
    inicio = f"/* início {arquivo} */"
    fim = f"/* fim {arquivo} */"
    fonte = (web / arquivo).read_text(encoding="utf-8")
    for texto in (fonte, html):
        if texto.count(inicio) != 1 or texto.count(fim) != 1:
            raise ValueError(f"Confira os marcadores de {arquivo}")
    bloco = fonte[fonte.index(inicio):fonte.index(fim)]
    html = html[:html.index(inicio)] + bloco + html[html.index(fim):]
if html != original:
    editor.write_text(html, encoding="utf-8")

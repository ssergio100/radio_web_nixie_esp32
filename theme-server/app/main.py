"""Galeria local de temas do Estúdio TFT."""
import base64
import json
import os
import shutil
import tempfile
from pathlib import Path
from uuid import UUID, uuid4

from fastapi import FastAPI, HTTPException, Request
from fastapi.middleware.cors import CORSMiddleware
from fastapi.responses import FileResponse
from starlette.concurrency import run_in_threadpool

ROOT = Path(os.getenv("THEME_DIR", "/data"))
ROOT.mkdir(parents=True, exist_ok=True)
LIMIT = 4 * 1024 * 1024
app = FastAPI(docs_url=None, redoc_url=None, openapi_url=None)
app.add_middleware(
    CORSMiddleware,
    allow_origins=[s.strip() for s in os.getenv("ORIGENS", "*").split(",")],
    allow_methods=["GET", "POST", "DELETE"],
    allow_headers=["Content-Type"],
)


def preview(encoded: str) -> bytes:
    if not isinstance(encoded, str) or len(encoded) > 400_000:
        raise ValueError
    image = base64.b64decode(encoded, validate=True)
    if (image[:4] != b"RIFF" or image[8:12] != b"WEBP"
            or int.from_bytes(image[4:8], "little") != len(image) - 8):
        raise ValueError
    return image


def store(payload: bytearray) -> dict:
    try:
        body = json.loads(payload)
        name = body["name"].strip()
        if not 1 <= len(name) <= 80 or not name.isprintable():
            raise ValueError
        theme = body["theme"]
        if theme["version"] != "studio-2":
            raise ValueError
        screens = theme["screens"]
        if (not isinstance(screens, list) or len(screens) != 2
                or not all(isinstance(s, list) and len(s) <= 500
                           and all(isinstance(o, dict) for o in s) for s in screens)
                or not isinstance(theme["backgrounds"], list) or len(theme["backgrounds"]) != 2
                or not all(isinstance(theme[k], dict) for k in ("colors", "fonts", "icons"))
                or not all(isinstance(k, str) and k in theme["colors"] for k in theme["backgrounds"])):
            raise ValueError
        fields = ("version", "screens", "colors", "backgrounds", "icons", "fonts")
        project = json.dumps({k: theme[k] for k in fields}, allow_nan=False,
                             ensure_ascii=False, separators=(",", ":")).encode()
        images = {key: preview(body[key]) for key in ("clock", "radio")}
    except (ValueError, AttributeError, KeyError, TypeError, RecursionError):
        raise HTTPException(422, "Confira o nome, o tema e as duas miniaturas.") from None

    identifier = str(uuid4())
    info = {"id": identifier, "name": name}
    # A galeria só enxerga o diretório após a gravação dos quatro arquivos.
    staging = Path(tempfile.mkdtemp(dir=ROOT, prefix=".upload-"))
    try:
        (staging / "theme.json").write_bytes(project)
        (staging / "metadata.json").write_text(json.dumps(info))
        for key, image in images.items():
            (staging / f"{key}.webp").write_bytes(image)
        staging.rename(ROOT / identifier)
    except OSError:
        shutil.rmtree(staging)
        raise
    return info


@app.post("/api/themes", status_code=201)
async def upload(request: Request):
    if request.headers.get("content-type", "").split(";")[0].strip() != "application/json":
        raise HTTPException(415, "Envie JSON.")
    payload = bytearray()
    async for chunk in request.stream():
        if len(payload) + len(chunk) > LIMIT:
            raise HTTPException(413, "O envio excede 4 MiB.")
        payload.extend(chunk)
    return await run_in_threadpool(store, payload)


@app.get("/api/themes")
def gallery():
    entries = []
    for path in ROOT.glob("????????-????-????-????-????????????/metadata.json"):
        try:
            entries.append((path.stat().st_mtime_ns, json.loads(path.read_text())))
        except FileNotFoundError:
            # Uma exclusão concorrente pode mover o diretório durante a listagem.
            continue
    entries.sort(key=lambda entry: entry[0], reverse=True)
    return [info for _, info in entries]


@app.get("/api/themes/{identifier}")
def theme(identifier: UUID):
    path = ROOT / str(identifier) / "theme.json"
    if not path.is_file():
        raise HTTPException(404, "Tema não encontrado.")
    return FileResponse(path, media_type="application/json")


@app.delete("/api/themes/{identifier}")
def delete_theme(identifier: UUID):
    # Retira o tema da galeria antes de remover os arquivos.
    directory = ROOT / str(identifier)
    removed = ROOT / f".removed-{identifier}"
    try:
        directory.rename(removed)
    except FileNotFoundError:
        raise HTTPException(404, "Tema não encontrado.") from None
    shutil.rmtree(removed)
    return {"id": str(identifier)}


@app.get("/previews/{identifier}/{filename}")
def thumbnail(identifier: UUID, filename: str):
    path = ROOT / str(identifier) / filename
    if filename not in ("clock.webp", "radio.webp") or not path.is_file():
        raise HTTPException(404, "Miniatura não encontrada.")
    return FileResponse(path, media_type="image/webp", headers={
        "Cache-Control": "public, max-age=31536000, immutable",
        "X-Content-Type-Options": "nosniff",
    })

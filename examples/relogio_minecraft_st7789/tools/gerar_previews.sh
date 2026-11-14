#!/bin/sh

set -eu

EXEMPLO_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
SAIDA_DIR="$EXEMPLO_DIR/previews"
BUILD_DIR="${TMPDIR:-/tmp}/relogio_minecraft_preview_build"

mkdir -p "$SAIDA_DIR" "$BUILD_DIR"

g++ -std=c++17 -O2 -Wall -Wextra -pedantic \
    "$EXEMPLO_DIR/minecraft_clock_renderer.cpp" \
    "$EXEMPLO_DIR/tools/render_previews.cpp" \
    -o "$BUILD_DIR/render_previews"

for HORA in 0 6 12 18; do
    "$BUILD_DIR/render_previews" "$BUILD_DIR" "$HORA"
    BASE="relogio_$(printf '%02d' "$HORA")h"
    if command -v magick >/dev/null 2>&1; then
        magick "$BUILD_DIR/$BASE.ppm" "$SAIDA_DIR/$BASE.png"
    elif command -v convert >/dev/null 2>&1; then
        convert "$BUILD_DIR/$BASE.ppm" "$SAIDA_DIR/$BASE.png"
    else
        cp "$BUILD_DIR/$BASE.ppm" "$SAIDA_DIR/$BASE.ppm"
    fi
done

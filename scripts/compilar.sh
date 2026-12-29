#!/bin/sh

set -eu

if [ -n "${PLATFORMIO_BIN:-}" ]; then
    :
elif command -v pio >/dev/null 2>&1; then
    PLATFORMIO_BIN=pio
elif [ -x "${HOME}/.platformio/penv/bin/pio" ]; then
    PLATFORMIO_BIN="${HOME}/.platformio/penv/bin/pio"
else
    echo "PlatformIO não encontrado." >&2
    exit 1
fi

python3 "$(dirname "$0")/sincronizar_estudio.py"
"$PLATFORMIO_BIN" run

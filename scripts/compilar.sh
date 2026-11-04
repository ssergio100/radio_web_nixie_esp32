#!/bin/sh

set -eu

ARDUINO_CLI_BIN="${ARDUINO_CLI_BIN:-arduino-cli}"

"$ARDUINO_CLI_BIN" compile \
    --profile esp32s3 \
    --clean \
    --build-path build/cache \
    --output-dir build/firmware \
    .

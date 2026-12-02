#!/usr/bin/env bash
# Compila el shim LD_PRELOAD para el E2E (inyecta teclas y screenshots en el
# frontend SDL de mGBA).
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
mkdir -p "$HERE/bin"

if ! command -v sdl2-config >/dev/null 2>&1; then
    echo "ERROR: falta sdl2-config (instala libsdl2-dev)" >&2
    exit 1
fi

gcc -O2 -Wall -Wextra -fPIC -shared -o "$HERE/bin/sdl_shim.so" "$HERE/sdl_shim.c" \
    $(sdl2-config --cflags) -lpthread

echo "OK: $HERE/bin/sdl_shim.so"

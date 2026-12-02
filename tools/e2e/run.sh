#!/usr/bin/env bash
# Runner de los tests E2E de pokeemerald.
#
#   tools/e2e/run.sh [nombre_del_test]
#
# - Compila la ROM (modern) si hace falta.
# - Ejecuta el E2E con el frontend SDL de mGBA en modo HEADLESS:
#   sin ventana (SDL_VIDEODRIVER=offscreen) y sin sonido (SDL_AUDIODRIVER=dummy).
# - Las teclas y las capturas se inyectan con un shim LD_PRELOAD.
# - Comprueba las capturas y los errores de emulacion.
#
# Variables de entorno:
#   MGBA_SDL   ruta al binario mgba-sdl   (por defecto /tmp/opencode/mgba-build/sdl/mgba)
#   MGBA_LIB   ruta al directorio de libmgba
#   ROM        ROM a testear               (por defecto pokeemerald_modern.gba)
set -uo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
TEST="${1:-lang_switch}"
ROM="${ROM:-$ROOT/pokeemerald_modern.gba}"
OUT="${OUT:-$ROOT/build/e2e}"
SHOTS="$OUT/shots"

MGBA_SDL="${MGBA_SDL:-/tmp/opencode/mgba-build/sdl/mgba}"
MGBA_LIB="${MGBA_LIB:-/tmp/opencode/mgba-build}"

RED=$'\033[31m'; GREEN=$'\033[32m'; RESET=$'\033[0m'
FAILED=0

fail() { echo "${RED}FALLO${RESET}: $*"; FAILED=1; }
ok()   { echo "${GREEN}OK${RESET}: $*"; }

# --- 0. comprobaciones ------------------------------------------------
if [ ! -x "$MGBA_SDL" ]; then
    echo "ERROR: no se encuentra el frontend SDL de mGBA en $MGBA_SDL" >&2
    echo "       (define MGBA_SDL; se construye con cmake --build mgba-build --target mgba-sdl)" >&2
    exit 1
fi

if [ ! -x "$HERE/bin/sdl_shim.so" ]; then
    echo ">> compilando el shim..."
    "$HERE/build_shim.sh" || exit 1
fi

# --- 1. ROM -----------------------------------------------------------
if [ ! -f "$ROM" ]; then
    echo ">> no existe $ROM, compilando..."
    (cd "$ROOT" && make -j"$(nproc)" modern) || { echo "no se pudo compilar la ROM"; exit 1; }
fi

ROM_DIR="$(dirname "$ROM")"
ROM_BASE="$(basename "$ROM" .gba)"

# --- 2. ejecutar ------------------------------------------------------
rm -rf "$SHOTS"
mkdir -p "$SHOTS"
rm -f "$OUT"/*.png
rm -f "$ROM_DIR/$ROM_BASE"-*.png

# El timeout se calcula a partir del guion: la suma de sus esperas + margen.
SCRIPT_MS=$(awk '/^wait/ {ms += $2} /^key/ {ms += $3 + 1000} END {print ms + 20000}' "$HERE/tests/$TEST.e2e")

echo ">> test E2E '$TEST' (headless: sin ventana, sin sonido)..."
timeout "$((SCRIPT_MS / 1000 + 10))" env \
    LD_LIBRARY_PATH="$MGBA_LIB:${LD_LIBRARY_PATH:-}" \
    SDL_VIDEODRIVER=offscreen \
    SDL_AUDIODRIVER=dummy \
    LD_PRELOAD="$HERE/bin/sdl_shim.so" \
    E2E_SCRIPT="$HERE/tests/$TEST.e2e" \
    E2E_SHOT_DIR="$OUT" \
    E2E_ROM="$ROM" \
    "$MGBA_SDL" -1 "$ROM" > "$OUT/$TEST.log" 2>&1
STATUS=$?

if [ "$STATUS" -eq 124 ]; then
    echo ">> (el emulador se cerro por timeout tras completar el guion)"
fi

# --- 3. capturas ------------------------------------------------------
# El shim renombra cada captura segun el guion (mGBA las numeraria solo).
echo ">> capturas: $(ls -1 "$OUT"/*.png 2>/dev/null | wc -l)"

# --- 4. aserciones ----------------------------------------------------
if grep -qiE "illegal opcode|unhandled exception|segmentation" "$OUT/$TEST.log"; then
    fail "la emulacion reporto errores"
else
    ok "sin errores de emulacion"
fi

if [ -f "$OUT/02_menu_eng.png" ] && [ -f "$OUT/03_menu_spa.png" ]; then
    if python3 "$HERE/tools/pngdiff.py" "$OUT/02_menu_eng.png" "$OUT/03_menu_spa.png" 0.1 --max 15 >/dev/null 2>&1; then
        ok "ENG -> ESP: el texto cambia y la pantalla sigue intacta"
    else
        fail "ENG -> ESP: el idioma no cambia o la pantalla se rompe"
    fi
else
    fail "faltan capturas del menu (no se llego al menu principal)"
fi

if [ -f "$OUT/03_menu_spa.png" ] && [ -f "$OUT/04_menu_cat.png" ]; then
    if python3 "$HERE/tools/pngdiff.py" "$OUT/03_menu_spa.png" "$OUT/04_menu_cat.png" 0.1 --max 15 >/dev/null 2>&1; then
        ok "ESP -> CAT: el texto cambia y la pantalla sigue intacta"
    else
        fail "ESP -> CAT: el idioma no cambia o la pantalla se rompe"
    fi
fi

if [ -f "$OUT/02_menu_eng.png" ] && [ -f "$OUT/05_menu_eng_vuelta.png" ]; then
    if python3 "$HERE/tools/pngdiff.py" "$OUT/02_menu_eng.png" "$OUT/05_menu_eng_vuelta.png" --same 0.5 >/dev/null 2>&1; then
        ok "al ciclar los 3 idiomas se vuelve al estado inicial"
    else
        fail "el menu no vuelve al estado inicial tras 3 cambios de idioma"
    fi
fi

# --- 5. resumen -------------------------------------------------------
echo
if [ "$FAILED" -eq 0 ]; then
    echo "${GREEN}=== TEST E2E '$TEST' SUPERADO ===${RESET}"
else
    echo "${RED}=== TEST E2E '$TEST' FALLIDO ===${RESET}"
fi
echo "capturas en: $OUT"
exit $FAILED

# E2E tests de pokeemerald

Tests end-to-end del juego: arrancan la ROM, la manejan con pulsaciones de
tecla reales y comprueban el resultado comparando capturas del framebuffer.

**Se ejecutan en segundo plano, sin ventana y sin sonido.**

```
tools/e2e/run.sh [test]
```

## Cómo funciona

| pieza | qué hace |
|---|---|
| `tools/e2e/sdl_shim.c` | shim `LD_PRELOAD` que inyecta eventos de teclado SDL en el frontend de mGBA (y la tecla F12, con la que mGBA guarda un screenshot del framebuffer) |
| `tools/e2e/tests/*.e2e` | guion del test: `wait <ms>`, `key <BOTON> <ms>`, `shot <nombre>` |
| `tools/e2e/tools/pngdiff.py` | compara dos capturas y devuelve el % de píxeles distintos |
| `tools/e2e/run.sh` | compila lo que falte, ejecuta el test headless y hace las aserciones |

El emulador es el **frontend SDL de mGBA**, ejecutado sin ventana y sin audio:

```bash
SDL_VIDEODRIVER=offscreen   # sin ventana
SDL_AUDIODRIVER=dummy       # sin sonido
LD_PRELOAD=tools/e2e/bin/sdl_shim.so E2E_SCRIPT=... mgba -1 pokeemerald.gba
```

> Con `SDL_VIDEODRIVER=dummy` el renderer no puede crear texturas y las capturas
> salen **vacías**: hay que usar `offscreen`.

## Requisitos

- `mgba-sdl` compilado desde el código de mGBA
  (`cmake --build mgba-build --target mgba-sdl`) o el paquete de Debian (`mgba-sdl`).
- `libsdl2-dev` (para compilar el shim).
- La ROM `pokeemerald_modern.gba` (o `make modern`).

Variables de entorno:

| variable | por defecto | descripción |
|---|---|---|
| `MGBA_SDL` | `/tmp/opencode/mgba-build/sdl/mgba` | binario del frontend SDL |
| `MGBA_LIB` | `/tmp/opencode/mgba-build` | directorio con `libmgba.so` |
| `ROM` | `pokeemerald_modern.gba` | ROM a testear |
| `OUT` | `build/e2e` | donde se guardan las capturas |

## Tests

### `lang_switch`

Verifica que el juego arranca y que **el idioma cambia en caliente** desde el
menú principal (SELECT cicla ENG → ESP → CAT → ENG).

1. Espera a que termine la intro (~85 s; no se puede saltar).
2. Entra al menú principal con START.
3. Captura el menú en los 3 idiomas.
4. Comprueba que el texto cambia y que **la pantalla no se rompe**
   (la diferencia entre dos idiomas debe ser < 15 % de los píxeles).
5. Comprueba que tras ciclar los 3 idiomas se vuelve al estado inicial.

## Notas

- La intro de Pokémon Emerald dura ~85 s reales, así que el test tarda ~90 s.
- El shim renombra cada captura según el guion (mGBA las numeraría solo).
- La tecla F12 solo genera captura en el `keydown`; el shim envía el `keyup`
  varias veces porque, si se pierde uno, la tecla se queda "pulsada" y el
  siguiente `JOY_NEW` no se detectaría.

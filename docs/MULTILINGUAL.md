# Multiidioma (ENG / ESP / CAT) — Propuesta de diseño

> Estado: **propuesta**, pendiente de decisión. Rama de trabajo: `dev`.
> Base: `TetradogBeta/pokeemerald` @ `18a8c3591` (fork de `pret/pokeemerald`).

---

## 1. Diagnóstico: qué está ya resuelto (y es la parte difícil)

El trabajo real de un multiidioma en GBA no es traducir: es el *charset* y las *fuentes*.
En este repositorio **esa parte ya está hecha**:

### 1.1 Charset — `charmap.txt` (raíz del repo)

`charmap.txt` es la **única fuente de verdad** de la codificación de caracteres, y la consumen
los dos caminos de texto:

- **C**: `Makefile:306` → `$(CPP) $< | $(PREPROC) -i -g … charmap.txt | $(CC1)`
- **asm**: `Makefile:332` → `$(PREPROC) $< charmap.txt | $(CPP) … | $(PREPROC) -ie … | $(AS)`

`tools/preproc` (`charmap.cpp`, `c_file.cpp`, `asm_file.cpp`, `utf8.cpp`) traduce los literales
UTF-8 de ambos lenguajes a los bytes del charset del juego. La macro `_()` de `include/global.h:34`
es una identidad en el build real (solo la variante IDE envuelve en llaves).

Verificado por script: **el 100 % de los caracteres que necesitan ESP y CAT ya están en
`charmap.txt`** (los únicos ausentes son `—` y `–`, guiones tipográficos opcionales).

| | caracteres | faltan |
|---|---|---|
| ESP | á é í ó ú ü ñ Á É Í Ó Ú Ü Ñ ¿ ¡ · … “ ” ‘ ’ | solo `—` `–` |
| CAT | + à è ò ï ç À È Ò Ï Ç œ Œ | solo `—` `–` |

Además **quedan 256 slots de glifo libres** (el PNG de fuente tiene 512 celdas y el charset usa
los 256 primeros) por si hay que añadir de más.

### 1.2 Fuentes — `graphics/fonts/*.png`

Los 5 juegos de fuentes latinas (`latin_normal`, `latin_narrow`, `latin_short`, `latin_small`,
`latin_small_narrow`) **ya contienen los 45 glifos acentuados** (`É á Ñ ¿ ¡ À ß œ …`) en todas sus
variantes. Verificado celda a celda (decodificando el PNG 4bpp y comparando celdas 16×16).

Comparación contra las fuentes oficiales del retail (rama `multi-language` de pret):

| fuente | celdas idénticas a la inglesa | celdas distintas |
|---|---|---|
| `spanish/latin_normal.png` | **506 / 512** | 0x34, 0x57-0x59, 0x105, 0x108 (símbolos Poké Ball/Mell/Choco y puntos de batalla) |
| `french/latin_normal.png` | 503 / 512 | + 0x64, 0xB1, 0xB2 |

Conclusión: **la fuente inglesa ES la fuente española**. No hay que dibujar ni un glifo nuevo.

### 1.3 Lo que falta de verdad: los datos

| Ubicación | Nº | Formato |
|---|---|---|
| `data/maps/*/scripts.inc` (523 mapas, 304 con texto) | **15 841** `.string` | asm, embebido en el script |
| `src/strings.c` (1 762 arrays `gText_*`) + 2 ficheros más | **8 391** `_("…")` | C, `const u8 gText_X[] = _("…")` |
| `src/data/text/*.h` (10 tablas indexadas) |included en lo anterior | C, tablas (`gSpeciesNames[][N]`, `gMoveNames[][N]`, …) |

**≈ 24 200 cadenas.** Este es el 95 % del trabajo, y es trabajo de datos, no de código.

---

## 2. Opciones de arquitectura

### Opción A — Un idioma por compilación (`make LANGUAGE=SPANISH`)

**Cómo funciona**
- `LANGUAGE ?= ENGLISH` en el `Makefile`; cada idioma define su `GAME_CODE` (`BPEE` / `BPES` /
  `BPEC`) y su sufijo de salida (`_es`, `_cat`).
- Mapas: se separa el texto del script. `data/maps/X/scripts.inc` queda con la lógica y el texto
  pasa a `data/maps/X/text.inc`; la selección la hace el propio ensamblador:

  ```asm
      .ifdef SPANISH
          .include "data/maps/X/text_es.inc"
      .else
          .include "data/maps/X/text.inc"
      .endif
  ```
- C: un fichero por idioma con la misma API (`gText_X` presente en los 3). El `Makefile` compila
  el que corresponda. Si a un idioma le falta un texto → **error de link**, no un texto roto.
- Sin cambios en el motor de texto, en el VM de scripts ni en el sistema de fuentes.

**Ventajas**
- 0 coste en runtime, 0 cambios en el motor, ROMs pequeños.
- El build `ENGLISH` puede seguir siendo **byte a byte idéntico** al original
  (`make compare` → `f3ae0881…`), que en un fork de decomp es sagrado: permite seguir
  mergeando `pret` sin romper nada.
- El diff contra upstream es **solo de datos**, no de código → merges mucho más painless.
- CI puede construir los 3 idiomas en cada commit.

**Inconvenientes**
- 3 ROMs que distribuir; el jugador no elige el idioma.

### Opción B — Idioma en runtime (1 ROM con selector)

**Cómo funciona**
- Una sola ROM con los 3 idiomas. `gLanguage` global, persistido en `SaveBlock1`.
- Cada referencia de texto (que hoy es un puntero directo) pasa a ser un **índice**; el motor
  resuelve `tabla[idioma]`. Hay que tocar:
  - `src/text.c` (los *text printers* y `GetStringWidth`),
  - el VM de scripts (`msgbox`, `callnative`, …) para resolver índices,
  - las 2 661 referencias `gText_*` y las 10 tablas indexadas de `src/data/text/`.
- Selector de idioma en el menú de opciones (o en el arranque).

**Ventajas**
- 1 ROM; el jugador elige el idioma (y se puede cambiar en caliente).
- Lo ideal para distribuir un hack.

**Inconvenientes**
- Diff **muy invasivo** en el motor de texto y en el VM: es el punto donde más fácil se rompe algo
  sin que se note.
- `make compare` deja de funcionar (el build inglés ya no es idéntico al original).
- Coste de RAM/ROM (las 3 tablas de texto conviven) y QA más difícil.

### Opción C — Híbrido (recomendado)

1. **Fase 1 = Opción A**: se separa el texto por idioma. El mecanismo de selección es barato;
   el 95 % del trabajo (los datos) es el mismo en A y en B.
2. **Fase 2 (opcional) = Opción B**: sobre los datos ya separados, se puede montar la tabla de
   punteros por idioma y el switching en runtime. **No se tira nada de la Fase 1.**

Con la Opción A se puede además compilar un cuarto "modo" (`LANGUAGE=ALL`) que enlace las 3
variantes, que es exactamente el andamiaje que necesita la Opción B.

---

## 2bis. Opción B en detalle — "text handles" (decisión tomada)

**Decisión: B — una sola ROM con selector de idioma en runtime.**

### El problema

El texto se referencia hoy por **puntero directo** en 24 200 sitios:

| forma | nº | ejemplo |
|---|---|---|
| `msgbox <label>, TIPO` (asm) | 15 841 | `msgbox gText_PokemartSign, MSGBOX_SIGN` |
| `const u8 gText_X[] = _("…")` (C) | 8 391 | `gText_Pokemon` |
| tablas indexadas | 1 392 | `gSpeciesNames[SPECIES_X]` |

Un puntero a una ROM no se puede cambiar en runtime → para cambiar de idioma hay que pasar de
"puntero" a "identificador".

### La solución: *text handles* (punteros etiquetados)

En vez de un puntero, cada texto se representa por un **handle**: un `u32` con el bit alto puesto
que contiene el **id** del texto. Como la GBA tiene 32 MB de espacio de direcciones, ninguna
direccion real puede tener el bit 31 activo → **un handle nunca se confunde con un puntero**.

```c
#define TEXT_HANDLE_FLAG  0x80000000
#define TEXT_HANDLE(id)    ((const u8 *)(TEXT_HANDLE_FLAG | (id)))

extern u8 gLanguage;   // LANGUAGE_ENGLISH / LANGUAGE_SPANISH / LANGUAGE_CATALAN

const u8 *ResolveText(const u8 *handle);   // handle -> puntero real del idioma actual
#define GET_TEXT(x) ResolveText(x)
```

El cambio de idioma es solo `gLanguage = LANGUAGE_SPANISH;` — nada más que recompilar.

### Puntos de resolución (pocos y localised)

Medido sobre el código real:

| consumidor | nº de sitios | acción |
|---|---|---|
| `sizeof(gText_*)` | **0** | — |
| comparaciones de punteros de texto | **0** | — |
| `&gText_*` | **2** | revisar a mano |
| `StringCopy` / `StringLength` con texto | **335** | se resuelven **dentro** de `StringCopy`/`StringLength` |

Los puntos donde hay que resolver el handle:

1. `src/string_util.c`: `StringCopy`, `StringCopyN`, `StringLength`, `StringCompare`,
   `StringAppend`, `IsStringLengthAtLeast`.
2. `src/text.c`: `AddTextPrinterParameterized` (entrada al motor de texto) y `GetStringWidth`.
3. `src/scrcmd.c`: los comandos que consumen texto del contexto de script
   (`ScrCmd_message`, `ScrCmd_messageautoscroll`, `ScrCmd_messageinstant`, `ScrCmd_drawboxtext`,
   `ScrCmd_multichoice*`, `ScrCmd_bufferstdstring`, `ScrCmd_bufferstring`, `ScrCmd_vbufferstring`,
   `ScrCmd_addelevmenuitem`, `ScrCmd_braillemessage`).

`ResolveText` es un branch barato (`if (ptr & 0x80000000)`), asi que el impacto en rendimiento es
minimo.

### Datos: donde vive cada idioma

```
src/data/text/
  text_ids.h          # GENERADO:  #define TXT_Foo 123
  text_ptrs.c         # GENERADO:  const u8 * const gTextPtrs[NUM_LANGUAGES][NUM_TEXTS]
  lang/en/…           # texto por idioma, editable a mano (espejo de los ficheros originales)
  lang/es/…
  lang/cat/…
data/maps/<Mapa>/
  text_en.inc  text_es.inc  text_cat.inc   # texto de mapas, separado de scripts.inc
```

El puntero a texto pasa a ser un id numerico → la tabla de punteros por idioma son ~24 200 × 3 ×
4 bytes ≈ **290 KB de ROM** (hay ~13 MB libres) y **0 bytes de RAM** (es `const`).

### Generador (`tools/textlang/`)

Python, con dos modos:

- `extract` — **una sola vez**: recorre el repo, extrae los textos de C y de asm, los escribe en
  `lang/<id>/…`, y reescribe los originales para que usen ids.
- `build` — **cada vez**: regenera `text_ids.h` y `text_ptrs.c` a partir de `lang/…`.

Invariante de CI: **los 3 idiomas deben tener exactamente el mismo conjunto de simbolos**
(si no, error de compilacion → nunca hay un texto roto en pantalla).

### Persistencia y selector

- `gLanguage` global, persistido en `SaveBlock1` (junto a las preferencias existentes).
- Selector en el **menú de opciones** (`src/option_menu.c`), que ya existe.
- Cambio en caliente: se puede permitir cambiar solo en el menú (seguro) o en cualquier momento
  (requiere invalidar los text printers activos).

---

## 3. Recomendación

**Arrancar por la Opción A** y decidir la B al final, con los datos ya resueltos.

Motivos concretos para *este* repositorio:

1. `TetradogBeta/pokeemerald` es un fork de `pret`: poder seguir sincronizando con upstream es
   más valioso que el selector en runtime, y A lo permite y B no.
2. El diff de A es puramente de datos → los merges de pret entran casi sin fricción.
3. A permite que el build `ENGLISH` siga dando el SHA-1 original (`make compare` verde), que es
   la prueba de que no hemos roto la descompilación.
4. El coste de la B (motor de texto + VM) solo se paga si de verdad se quiere 1 ROM.

> Si el objetivo de publicación es **una ROM con selector de idioma**, se hace la B, pero
> construyéndola **encima** de la A: primero se separan los datos, luego se toca el motor.

---

## 4. Plan por fases

### F0 · Infraestructura — 0,5 día

- `Makefile`: `LANGUAGE ?= ENGLISH`; tabla de idiomas → `GAME_CODE`, sufijo de ROM, `--defsym`.
- `include/constants/global.h`: `GAME_LANGUAGE` por idioma (byte de idioma de la cabecera GBA).
- `Makefile`: regla que compila el fichero de texto C que toque según el idioma.
- **Criterio de aceptación**: `make LANGUAGE=ENGLISH` sigue produciendo `f3ae0881…`
  (o el equivalente byte-idéntico) y `make LANGUAGE=SPANISH` compila.

### F1 · Extracción del texto — 2-4 días (scriptable)

- **Mapas** (304 con texto): script que parte cada `scripts.inc` en
  `scripts.inc` (lógica) + `text.inc` (texto), con la cabecera `.ifdef` de la Opción A.
- **C**: `src/strings.c` → `src/data/text/strings/{en,es,cat}.c` (misma API, mismo orden).
- **Tablas indexadas**: `src/data/text/{species_names,move_names,…}.h` →
  `{en,es,cat}.h` con la misma forma de tabla (mismos índices, mismos `SPECIES_*`…).
- Regla dura: **las 3 variantes deben tener exactamente los mismos símbolos**, verificado por CI
  (comparar el conjunto de `gText_*` de cada idioma).

### F2 · Charset y fuentes — 0 días (ya hecho)

- Verificar que `_("…áéíóúüñ¿¡…")` compila en C y en `.string` de asm.
- Añadir `—` `–` al `charmap.txt` + 2 glifos al PNG si se quieren (hay 256 slots libres).
- Decidir qué hacer con los símbolos language-specific del retail (Poké Ball/Mell/Choco en
  0x57-0x59): son los 6 glifos que difieren entre idiomas.

### F3 · Traducción — el grueso, depende de la fuente

- **ESP**: dos caminos
  - (a) **importar** el texto oficial del retail español que ya existe en la rama
    `multi-language` de `pret/pokeemerald` (1 490 ficheros `text_es.inc`, más las tablas C):
    es el texto oficial de Nintendo, encaja con el ancho de las cajas y ahorra el 80 % del trabajo.
  - (b) traducir desde cero.
  - Recomendación: **(a) como base + revisión**, y documentar la procedencia.
- **CAT**: no existe versión oficial → adaptación lingüística desde el ESP (no solo traducción:
  tratamiento de *usted/vostè*, léxico, *es*: *es*→*hi ha*, unidades, nombres propios).

### F4 · QA — 1-2 días

- **Script de desbordes**: recorre todos los strings compilados, calcula el ancho con la métrica
  real de la fuente (`GetStringWidth`) y lista los que no caben en su caja.
  El español ocupa ~15-25 % más que el inglés → **este es el riesgo nº1**.
- **Longitudes fijas**: `POKEMON_NAME_LENGTH` (11), `MOVE_NAME_LENGTH` (12/16),
  `ITEM_NAME_LENGTH` (12), clases de entrenador, etc. → validar y, si hace falta, ampliar
  (ojo: cambiar la longitud de un nombre cambia el layout de la tabla).
- **Texto incrustado en gráficos**: el logo del título, carteles del Battle Frontier, la Union
  Room, el Pokédex, la pantalla de presentación… no son texto, son imágenes → hay que rehacerlas
  (o extraerlas del retail ES).
- **Unidades**: el retail ES usa metros/kilos; el inglés usa pies/libras → decidir si se replica.

### F5 · (Opcional) Selector en runtime — 1-2 semanas

- Tablas de punteros por idioma + `gLanguage` + `SaveBlock1` + menú de opciones + motor de texto.

---

## 5. Riesgos y trampas concretas

1. **Desborde de cajas de texto** — riesgo nº1. Mitigación: script de F4 + revisión por idioma.
2. **Nombres de longitud fija** — tablas indexadas con tamaño fijo; el español/catalán encoge
   ("POKéMON" → "POKéMON" ok, pero "MR. MIME" → "SR. MIM" cambia longitudes).
3. **Conflicto de merge con pret** — si se mueve el texto a rutas nuevas, cada cambio de texto
   upstream genera conflicto. Mitigación: **el texto EN se queda en su ruta actual**; solo se
   añaden las variantes.
4. **El texto en `data/maps/*.inc` está entrelazado con la lógica del script** — separar bien es
   la parte delicada de F1 (los `msgbox` referencian etiquetas que deben seguir existiendo).
5. **Ficheros `.s` generados** (`maps.s`, `events.inc`, `connections.inc`) — el texto de mapa
   vive en `.inc` incluidos por el ensamblador; el cambio de idioma se resuelve en tiempo de
   ensamblado (`.ifdef`), no en el JSON.
6. **El byte de idioma de la cabecera GBA** — para que BIOS/flashcard lo interpreten.
7. **`Easy Chat`, `Trainer Card`, `PokéNav`** — tienen formatos y anchos propios.
8. **El preproc falla si un carácter no está en `charmap.txt`** — buena noticia: control
   automático de que no se cuelan caracteres no soportados.

---

## 6. Decisiones que hay que tomar

| # | Decisión | Opciones |
|---|---|---|
| D1 | Modelo de publicación | **A** 3 ROMs (1 idioma cada una) · **B** 1 ROM con selector · **C** A ahora, B después |
| D2 | Texto base de ESP | **importar** el oficial de `pret` · traducir desde cero ·mixto |
| D3 | ¿El build ENGLISH debe seguir byte-idéntico al original? | sí (recomendado) · no |
| D4 | Ámbito del cambio | ¿textos de mapas + C, o también **texto en gráficos** (logos/carteles)? |
| D5 | Convenios de estilo ES/CAT | ¿traducción literal o adaptación (registro, tratamiento de *usted*)? |

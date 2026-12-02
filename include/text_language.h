#ifndef GUARD_TEXT_LANGUAGE_H
#define GUARD_TEXT_LANGUAGE_H

#include "gba/types.h"
#include "text_ids.h"

// Idiomas soportados. El orden debe coincidir con el de la tabla gTextPtrs.
#define TEXT_LANGUAGE_ENGLISH  0
#define TEXT_LANGUAGE_SPANISH  1
#define TEXT_LANGUAGE_CATALAN  2
#define NUM_TEXT_LANGUAGES     3

// Un "text handle" es un puntero con el bit 31 activo que contiene el id del texto.
//
// La GBA solo tiene 32 MB de espacio de direcciones, asi que ninguna direccion real
// puede tener ese bit activo: un handle NUNCA se confunde con un puntero a datos.
// Eso permite que las referencias a texto no cambien (siguen siendo `const u8 *`),
// y que solo haya que resolver el handle en los puntos donde se consume el texto.
#define TEXT_HANDLE_FLAG  0x80000000
#define TEXT_HANDLE_MASK  0xFFFF
#define TEXT_HANDLE(id)   ((const u8 *)(u32)(TEXT_HANDLE_FLAG | (id)))

// Tabla de punteros: [idioma][id de texto] -> puntero al texto en ese idioma.
extern const u8 *const gTextPtrs[NUM_TEXT_LANGUAGES][TXT_COUNT];

// Idioma actual. Cambiarlo cambia el idioma de TODOS los textos de golpe.
extern u8 gLanguage;

// Devuelve el puntero real al texto en el idioma actual.
// Si `text` no es un handle, lo devuelve tal cual (punteros a texto dinamico).
const u8 *ResolveText(const u8 *text);

// Azucar semantico: explicita que el texto se resuelve en runtime.
#define GET_TEXT(text) ResolveText(text)

#endif // GUARD_TEXT_LANGUAGE_H

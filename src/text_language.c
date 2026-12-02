#include "global.h"
#include "text_language.h"

// Idioma actual del juego.
u8 gLanguage = TEXT_LANGUAGE_ENGLISH;

const u8 *ResolveText(const u8 *text)
{
    u32 addr = (u32)text;

    // Si el bit 31 esta activo es un handle: lo resolvemos con el idioma actual.
    if (addr & TEXT_HANDLE_FLAG)
        return gTextPtrs[gLanguage][addr & TEXT_HANDLE_MASK];

    // Si no, es un puntero normal (texto dinamico, buffers, etc.).
    return text;
}

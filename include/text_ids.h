#ifndef GUARD_TEXT_IDS_H
#define GUARD_TEXT_IDS_H

// ARCHIVO GENERADO por tools/textlang/generate.py -- NO EDITAR A MANO.
//
// Cada texto del juego tiene un id numerico estable. Los ids se asignan por orden
// alfabetico del simbolo, de forma que el mismo conjunto de textos produce siempre
// los mismos ids (builds reproducibles y diffs estables).
//
// El texto de cada idioma vive en src/data/text/text_data.c y el mapa
// id -> puntero en src/data/text/text_ptrs.c.

enum {
    TXT_MainMenuContinue = 0,
    TXT_MainMenuMysteryGift,
    TXT_MainMenuNewGame,
    TXT_MainMenuOption,
    TXT_COUNT
};

#endif // GUARD_TEXT_IDS_H

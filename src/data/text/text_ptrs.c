#include "global.h"
#include "text_language.h"

// ARCHIVO GENERADO por tools/textlang/generate.py -- NO EDITAR A MANO.
//
// Mapa id de texto -> puntero al texto en cada idioma.

extern const u8 sText_en_MainMenuContinue[];
extern const u8 sText_en_MainMenuMysteryGift[];
extern const u8 sText_en_MainMenuNewGame[];
extern const u8 sText_en_MainMenuOption[];

extern const u8 sText_es_MainMenuContinue[];
extern const u8 sText_es_MainMenuMysteryGift[];
extern const u8 sText_es_MainMenuNewGame[];
extern const u8 sText_es_MainMenuOption[];

extern const u8 sText_cat_MainMenuContinue[];
extern const u8 sText_cat_MainMenuMysteryGift[];
extern const u8 sText_cat_MainMenuNewGame[];
extern const u8 sText_cat_MainMenuOption[];

const u8 *const gTextPtrs[NUM_TEXT_LANGUAGES][TXT_COUNT] =
{
    [TEXT_LANGUAGE_ENGLISH] = {
        [TXT_MainMenuContinue]    = sText_en_MainMenuContinue,
        [TXT_MainMenuMysteryGift] = sText_en_MainMenuMysteryGift,
        [TXT_MainMenuNewGame]     = sText_en_MainMenuNewGame,
        [TXT_MainMenuOption]      = sText_en_MainMenuOption,
    },
    [TEXT_LANGUAGE_SPANISH] = {
        [TXT_MainMenuContinue]    = sText_es_MainMenuContinue,
        [TXT_MainMenuMysteryGift] = sText_es_MainMenuMysteryGift,
        [TXT_MainMenuNewGame]     = sText_es_MainMenuNewGame,
        [TXT_MainMenuOption]      = sText_es_MainMenuOption,
    },
    [TEXT_LANGUAGE_CATALAN] = {
        [TXT_MainMenuContinue]    = sText_cat_MainMenuContinue,
        [TXT_MainMenuMysteryGift] = sText_cat_MainMenuMysteryGift,
        [TXT_MainMenuNewGame]     = sText_cat_MainMenuNewGame,
        [TXT_MainMenuOption]      = sText_cat_MainMenuOption,
    },
};

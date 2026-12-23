/*
 * The form changes the Pokedex species page lists under "Forms": speciesDataRegistry.getFormChanges of every species, in upstream's order, each with the parts of
 * its trigger's description (pokemonEvolutions:forms.*). Generated into gen/gm_pokedex_forms.c by tools/dump-pokedex-forms.test.ts.
 */
#ifndef GM_POKEDEX_FORMS_H
#define GM_POKEDEX_FORMS_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum {
  GM_PDF_ABILITY,        /* forms.ability */
  GM_PDF_ITEM,           /* forms.item, param: an index into gm_pdf_items */
  GM_PDF_DEACTIVATE_ITEM,/* forms.deactivateItem, the same */
  GM_PDF_TIME_OF_DAY,    /* forms.timeOfDay */
  GM_PDF_ENTER,          /* forms.enter */
  GM_PDF_LEAVE,          /* forms.leave */
  GM_PDF_MOVE_LEARNED,   /* forms.moveLearned, param: the MoveId */
  GM_PDF_MOVE_FORGOTTEN, /* forms.moveForgotten, the same */
  GM_PDF_PRE_MOVE,       /* forms.preMove */
  GM_PDF_POST_MOVE,      /* forms.postMove */
  GM_PDF_WEATHER,        /* forms.weather */
  GM_PDF_WEATHER_REVERT, /* forms.weatherRevert */
} gm_pdf_kind;
typedef struct { uint8_t kind; uint16_t param; } gm_pdf_part;
typedef struct {
  uint16_t species;
  int8_t pre_form; /* the index of the first form with the change's preFormKey, -1 when no form has it (it then never shows) */
  uint8_t form;    /* the index of the first form with its formKey, else 0 */
  uint8_t n_parts; /* 0: upstream's description is empty, and the change is skipped (it still counts for the "Forms" header) */
  uint16_t part_start;
} gm_pdf_change;
extern const char* const gm_pdf_items[]; /* FormChangeItem names, as modifierType:FormChangeItem.<name> wants them */
/* EvolutionItem names by value (gc_evo.item), as modifierType:EvolutionItem.<name> wants them */
extern const char* const gm_pdf_evo_items[];
extern const int gm_pdf_evo_item_count;
extern const gm_pdf_part gm_pdf_parts[];
extern const gm_pdf_change gm_pdf_changes[]; /* ascending species */
extern const int gm_pdf_change_count;
#ifdef __cplusplus
}
#endif
#endif

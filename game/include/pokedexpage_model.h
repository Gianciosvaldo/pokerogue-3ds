/*
 * pokedexpage_model: upstream's Pokedex species page (src/ui/handlers/pokedex-page-ui-handler.ts), the main view, as data: what show() and the buttons UP / DOWN
 * / cycle shiny / cycle form / cycle gender leave on the page. No drawing and no i18n: the screen looks the names up.
 *
 * What is not here (later lanes): the nine menu entries' contents (base stats, abilities, level / egg / TM moves, biomes, natures, ribbons, evolutions), the
 * stat toggle, candy purchases, LEFT / RIGHT to the previous or next species, B. Ribbons: the port's page treats a species as having none.
 *
 * Upstream's starter preferences are what the Pokedex list passes (the starter select's stored ones); they can be partly set, so every field is a tri-state.
 */
#ifndef GM_POKEDEXPAGE_MODEL_H
#define GM_POKEDEXPAGE_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "gc/system.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PDP_UNSET (-1)
#define PDP_MENU 9 /* base stats, abilities, level moves, egg moves, TM moves, biomes, natures, ribbons, evolutions */

typedef struct {
  int shiny, form, female, variant; /* PDP_UNSET (-1) when not set; shiny / female: 0 or 1 */
} pdp_prefs;

typedef enum { PDP_UP, PDP_DOWN, PDP_CYCLE_SHINY, PDP_CYCLE_FORM, PDP_CYCLE_GENDER } pdp_button;

/* The shiny stars: one per variant the species can have (1, or 3 when it has variants). */
typedef enum { PDP_ICON_HIDDEN, PDP_ICON_BLACK, PDP_ICON_GREY, PDP_ICON_TINT } pdp_icon; /* TINT: the variant's colour */

typedef enum { PDP_SPRITE_CLEAR, PDP_SPRITE_GREY, PDP_SPRITE_BLACK } pdp_tint;

typedef struct {
  int dex_number;      /* species id % 2000 */
  bool number_gold;    /* shiny colour of the number */
  bool name_shown;     /* false: "???" */
  bool category_shown; /* the species' category, or: */
  int category_special; /* 0 the species', 1 "mega<Species>Category" (Feraligatr, Darkrai, Meowstic, Drampa in their mega form), 2 hoopaUnbound, 3 calyrexRider, 4 palafinHero, 5 gimmighoulRoaming */
  int growth;          /* GrowthRate, -1 hidden */
  bool shiny_overlay;
  int gender;          /* -1 none, 0 male, 1 female */
  int luck;            /* 0 hidden, 1..3 */
  int type1, type2;    /* PokemonType, -1 hidden */
  bool form_shown;     /* the form line: */
  bool form_blank;     /* ... empty (a species whose form 0 has no name) */
  int form_text_of;    /* ... getFormNameToDisplay(form_text_of) */
  int form_y;          /* upstream's y: 18, 36 or 42 */
  bool uncaught;       /* the "uncaught" text */
  int caught_count;    /* -1 hidden */
  int hatched_icon;    /* -1 hidden; the egg tier 0..3, 4 Manaphy */
  int hatched_count;
  int candy;           /* -1 hidden */
  float candy_crop;    /* the darkened part of the candy icon: 16 - 16 * friendship / cap (only when candy >= 0 and the species has no prevolution, else -1) */
  pdp_icon icons[3];
  pdp_tint sprite_tint;
  /* the sprite asked for (upstream loadAssets): female / form / shiny / variant; each PDP_UNSET where upstream passes undefined */
  int sprite_female, sprite_form, sprite_shiny, sprite_variant;
  bool menu_dark[PDP_MENU];
  int menu_cursor;
  bool can_shiny, can_form, can_gender;
  int form_index;      /* upstream's this.formIndex */
} pdp_view;

typedef struct {
  const gc_system* sys;
  uint16_t species;
  uint16_t starter;       /* speciesDataRegistry.getStarter */
  uint16_t own_starter;   /* speciesData.starter; candies, passive: upstream's starterId (Pikachu's plain forms: Pichu) */
  pdp_prefs saved;        /* savedStarterPreferences */
  pdp_prefs prefs;        /* starterPreferences (the sanitised copy) */
  int form_index;
  int starter_id;         /* upstream's this.starterId */
  bool unlocked_variants[3];
  bool dark[PDP_MENU];    /* the menu as show() painted it */
  int cursor;
  pdp_view v;
} pdp_state;

/* show() with the species and the list's preferences (NULL: upstream's default {shiny false, female true, variant 0}). */
void pdp_open(pdp_state* s, const gc_system* sys, uint16_t species, const pdp_prefs* given);
/* processInput for the buttons above; returns upstream's success (the select sound). */
bool pdp_input(pdp_state* s, pdp_button b);
/* Does the species have any TM move? (the TM Moves entry is dim without one) */
bool pdp_has_tms(uint16_t species, int form);

#ifdef __cplusplus
}
#endif
#endif

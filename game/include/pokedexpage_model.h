/*
 * pokedexpage_model: upstream's Pokedex species page (src/ui/handlers/pokedex-page-ui-handler.ts), the main view, as data: what show() and the buttons UP / DOWN
 * / cycle shiny / cycle form / cycle gender leave on the page. No drawing and no i18n: the screen looks the names up.
 *
 * What is not here: the panels' own handling (the screen's), B out of the page.
 *
 * Upstream's starter preferences are what the Pokedex list passes (the starter select's stored ones); they can be partly set, so every field is a tri-state.
 */
#ifndef GM_POKEDEXPAGE_MODEL_H
#define GM_POKEDEXPAGE_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "gc/data.h"
#include "gc/system.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PDP_UNSET (-1)
#define PDP_MENU 9 /* base stats, abilities, level moves, egg moves, TM moves, biomes, natures, ribbons, evolutions */

typedef struct {
  int shiny, form, female, variant; /* PDP_UNSET (-1) when not set; shiny / female: 0 or 1 */
} pdp_prefs;

typedef enum {
  PDP_UP, PDP_DOWN, PDP_CYCLE_SHINY, PDP_CYCLE_FORM, PDP_CYCLE_GENDER,
  PDP_TOGGLE_STATS, /* upstream's Button.CYCLE_TERA: the IV chart in place of the sprite (refused unless the starter is caught) */
  PDP_TOGGLE_BACK   /* Button.CYCLE_ABILITY: the back sprite in place of the front one */
} pdp_button;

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
  /* the stats view: the sprite is hidden and the container with the IV chart shown (statsContainer); chart_set: updateIvs was last given the IVs, not null */
  bool sprite_shown, chart_shown, chart_set;
  uint8_t chart_ivs[6]; /* HP, Atk, Def, SpAtk, SpDef, Spd of the dex entry of getStarterSpeciesId */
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
  /* what the handler keeps from page to page (see pdp_carry); a fresh page starts with none of it */
  bool stats_mode;        /* statsMode: the IV chart */
  bool back_sprite;       /* showBackSprite */
  bool prev_seen;         /* the page shown before had a seen attribute of its own: show() reads that entry's seenAttr (isSeen) before it takes its own */
  /* the last press: upstream's `error` (the error sound; the return is `success`), and the cries setSpeciesDetails played during it or during show() */
  bool error;
  int n_cries;
  struct {
    uint16_t species;
    int form; /* the crier's formIndex (the form's, or 0 for a species with no forms) */
  } cries[4];
  pdp_view v;
} pdp_state;

/* ---- the panels the menu opens (ACTION): base stats, abilities, natures, level moves, egg moves ---- */
typedef enum {
  PDE_ABILITY, PDE_HIDDEN_HEADER, PDE_PASSIVE_HEADER, PDE_NATURE, PDE_CANCEL, PDE_MOVE, PDE_COMMON_HEADER, PDE_RARE_HEADER,
  PDE_BIOME,                                             /* a line of the biome list; cannot be chosen */
  PDE_PREVO_HEADER, PDE_EVO_HEADER, PDE_FORMS_HEADER,    /* "Prevolutions", "Evolutions", "Forms" */
  PDE_PREVO, PDE_EVO, PDE_FORM,                          /* a species (or form) whose page can be opened */
} pdp_entry_kind;
typedef struct {
  pdp_entry_kind kind; /* the headers cannot be chosen */
  int id;              /* AbilityId, Nature or MoveId */
  bool lit;            /* an ability, passive or egg move the starter has unlocked; everything else is always lit */
  int16_t level;       /* a level move: its level, -1 the move relearner only, 0 on evolving */
  uint8_t source;      /* a level move: upstream's LearnableMoveSource (2 and up: from before evolving, or not by level) */
  uint16_t ref;        /* PDE_PREVO / PDE_EVO: its index in gc_evo_data; PDE_FORM: in gm_pdf_changes */
} pdp_entry;
/* PDE_BIOME: id = BiomeId, level = BiomePoolTier, source = the times of day, a bit each: PDP_TOD_* (upstream's order).
 * PDE_PREVO / PDE_EVO / PDE_FORM: id = the species whose page it opens, source = the form it opens in. */
enum { PDP_TOD_DAWN = 1, PDP_TOD_DAY = 2, PDP_TOD_DUSK = 4, PDP_TOD_NIGHT = 8, PDP_TOD_ALL = 16 };
#define PDP_ENTRIES 384 /* the longest TM list (Mew's, 320) and Cancel, with room; the natures and level moves are far shorter */

/* The form's base stats (HP, Atk, Def, SpAtk, SpDef, Spd) and their total; false where upstream refuses (never seen). */
bool pdp_base_stats(const pdp_state* s, int out[6], int* total);
/* The abilities list: the form's abilities (a repeated one once), "Hidden" and its ability, "Passive" and the passive, Cancel. -1: refused (never seen). */
int pdp_abilities(const pdp_state* s, pdp_entry out[PDP_ENTRIES]);
/* The natures the starter has been caught with, then Cancel. -1: refused (the starter not caught). */
int pdp_natures(const pdp_state* s, pdp_entry out[PDP_ENTRIES]);
/* The level moves of the page's species and form, in upstream's order, then Cancel. -1: refused (never seen). */
int pdp_level_moves(const pdp_state* s, pdp_entry out[PDP_ENTRIES]);
/* "Common", three egg moves, "Rare", the fourth, Cancel. -1: refused (never seen); 0: the starter has no egg moves. */
int pdp_egg_moves(const pdp_state* s, pdp_entry out[PDP_ENTRIES]);
/* The TM moves of the page's species and form, in the order of their names, then Cancel. -1: refused (never seen); 0: it has none. name() gives a move's name. */
typedef const char* (*pdp_name_fn)(int move);
int pdp_tm_moves(const pdp_state* s, pdp_name_fn name, pdp_entry out[PDP_ENTRIES]);
/* Where the species and the species of its line are found (run-core's biome pools), then Cancel. -1: refused (never seen); 0: nowhere. */
int pdp_biomes(const pdp_state* s, pdp_entry out[PDP_ENTRIES]);
/* "Prevolutions" and what it evolved from, "Evolutions" and what it evolves to, "Forms" and its form changes (a part without entries is left out, except that
 * "Forms" stays when every change has no description), then Cancel. -1: refused (never seen); 0: it has none of the three. */
int pdp_evolutions(const pdp_state* s, pdp_entry out[PDP_ENTRIES]);
/* The ribbons the Ribbons tray shows (upstream's RibbonTray.open): those the species has among the ones its evolution line can get, in upstream's order. Each is
 * the number of its bit in RibbonData (GC_RIBBON_* is 1 << it). -1: refused (the starter not caught); PDP_NO_RIBBONS: refused with upstream's "no ribbons"
 * line; 0 is a tray with nothing in it (the species has ribbons, none of its line's). */
#define PDP_NO_RIBBONS -2
#define PDP_RIBBONS 39
#define PDP_RIBBON_COLUMNS 6
int pdp_ribbons(const pdp_state* s, uint8_t out[PDP_RIBBONS]);
/* The tray's cursor over its n icons after one direction (upstream's RibbonTray.processInput). */
typedef enum { PDP_TRAY_UP, PDP_TRAY_DOWN, PDP_TRAY_LEFT, PDP_TRAY_RIGHT } pdp_tray_dir;
int pdp_ribbon_move(int cursor, int n, pdp_tray_dir dir);
/* The candy menu (upstream's STATS button on the page): what can be bought for the species' starter, then Cancel. A part that is used up is left out. */
typedef enum { PDP_CANDY_PASSIVE, PDP_CANDY_REDUCTION, PDP_CANDY_EGG, PDP_CANDY_CANCEL } pdp_candy_kind;
typedef struct {
  uint8_t kind;
  bool lit;     /* enough candies (upstream draws the row lit, else greyed) */
  int cost;     /* candies */
  double value; /* PDP_CANDY_REDUCTION: the starter's point cost after it */
} pdp_candy;
#define PDP_CANDIES 4
/* The starter whose candies the menu spends (upstream's this.starterId: Pikachu's own forms are Pikachu's, the others Pichu's). */
uint16_t pdp_candy_starter(const pdp_state* s);
/* -1: refused (this species, in this form, not caught). */
int pdp_candies(const pdp_state* s, pdp_candy out[PDP_CANDIES]);
/* How a PDE_PREVO / PDE_EVO / PDE_FORM entry is named: the form to give getFormNameToDisplay, *append its second argument. -1: the species' own (expanded) name. */
int pdp_entry_form_name(const pdp_entry* e, bool* append);
/* A TM's number (upstream's getTmNumber) and tier (ModifierTier); false: the move is not a TM. */
bool pdp_tm_info(int move, int* number, int* tier);
/* The line under a level move: */
typedef enum { PDP_NOTE_EVOLUTION, PDP_NOTE_RECALL, PDP_NOTE_STARTER, PDP_NOTE_PREVO, PDP_NOTE_LEVEL_UP } pdp_note;
pdp_note pdp_move_note(const pdp_entry* e);
/* The stat a nature raises and lowers: 0 Atk, 1 Def, 2 SpAtk, 3 SpDef, 4 Spd; both -1 for a neutral one. */
void pdp_nature_effect(int nature, int* up, int* down);

/* The cursor of such a list (upstream's option list): PDP_VISIBLE rows at a time, Up and Down wrap round the ends and pass over the headers. */
#define PDP_VISIBLE 8
typedef struct {
  int n, rows;   /* entries, and how many are shown */
  int cursor;    /* the row among those shown */
  int scroll;    /* the first entry shown; the entry under the cursor is scroll + cursor */
  bool header[PDP_ENTRIES];
  bool scrolls;  /* nothing but Cancel can be chosen and it does not fit: Up and Down scroll, A is Cancel (upstream cannot reach the rows above) */
} pdp_list;
void pdp_list_open(pdp_list* l, const pdp_entry* e, int n);
void pdp_list_move(pdp_list* l, bool down);

/* show() with the species and the list's preferences (NULL: upstream's default {shiny false, female true, variant 0}), on a handler that has shown no page. */
void pdp_open(pdp_state* s, const gc_system* sys, uint16_t species, const pdp_prefs* given);
/* What upstream's one handler keeps when show() runs again for another species (its fields are not reset: only clear(), on leaving the page, does that). */
typedef struct {
  bool stats_mode, back_sprite, prev_seen;
  bool unlocked_variants[3]; /* initStarterPrefs leaves them as they were when it finds the species not seen */
} pdp_carry;
void pdp_carry_of(const pdp_state* s, pdp_carry* c);
/* show() again on a page that is up: the same, with `carry` (NULL: none). */
void pdp_open_carry(pdp_state* s, const gc_system* sys, uint16_t species, const pdp_prefs* given, const pdp_carry* carry);
/* processInput for the buttons above; returns upstream's success (the select sound); s->error says it made the error sound instead. */
bool pdp_input(pdp_state* s, pdp_button b);
/* Can the stats view be turned on? (upstream: the starter is caught; else the button makes the error sound) */
bool pdp_can_stats(const pdp_state* s);

/* ---- from page to page: LEFT / RIGHT, B and the evolution list's entries ----
 * upstream's previousSpecies / previousStarterPreferences and filteredIndices. The list the page was opened from (the list screen's species, in its order) is
 * only looked at, not copied: the caller keeps it while the page is up. */
#define PDP_BACK 16 /* upstream has no limit; past this the oldest page is forgotten */
typedef struct {
  uint16_t species;
  pdp_prefs prefs;
} pdp_visit;
typedef struct {
  const uint16_t* order; /* filteredIndices; NULL: none, LEFT and RIGHT walk all species by number */
  int n_order;
  pdp_visit back[PDP_BACK];
  int n_back;
} pdp_nav;
typedef enum {
  PDP_NAV_NOTHING, /* upstream makes no sound */
  PDP_NAV_SELECT,  /* the select sound */
  PDP_NAV_ERROR,   /* the error sound */
  PDP_NAV_EXIT     /* the select sound, and the page is left (upstream's revertMode): the caller closes it */
} pdp_nav_result;
void pdp_nav_open(pdp_nav* nav, const uint16_t* order, int n_order);
/* LEFT (right false) and RIGHT: the page of the species before or after this one in the list (or in all species), on the same form key (else form 0); the page
 * left is remembered only when no page is, so B comes back to the first one. */
pdp_nav_result pdp_nav_step(pdp_nav* nav, pdp_state* s, bool right);
/* B: leaves the stats view when it is on; else returns to the last page remembered (with no list: upstream's pop passes none); else leaves. */
pdp_nav_result pdp_nav_cancel(pdp_nav* nav, pdp_state* s);
/* A on an entry of the evolution list: remember this page and show the other species in the form given. keep_order: a form change of the same species keeps the
 * list, a prevolution or evolution loses it (upstream passes it for the first only). */
void pdp_nav_enter(pdp_nav* nav, pdp_state* s, uint16_t species, int form, bool keep_order);
/* Does the species have any TM move? (the TM Moves entry is dim without one) */
bool pdp_has_tms(uint16_t species, int form);

#ifdef __cplusplus
}
#endif
#endif

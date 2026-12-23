/*
 * egsummary_model: what upstream's Egg Summary shows (src/ui/handlers/egg-summary-ui-handler.ts, src/ui/containers/hatched-pokemon-container.ts,
 * pokemon-hatch-info-container.ts and the egg branch of pokemon-info-container.ts) as plain data. No drawing and no i18n lookups: the screen gives
 * the names through `esm_names` and draws the result.
 *
 * What goes in is one `esm_hatch` per hatched egg: the Pokemon, and what the profile held just BEFORE that egg hatched (upstream's EggHatchData.setDex
 * snapshot, which the port's GC_EV_EGG_HATCH events carry: egg_caught_before, egg_nature_before, egg_ability_attr_before, egg_moves_before), plus what
 * the profile holds now (candy, egg moves) because the info panel reads those at display time.
 *
 * Not in the model (the screen draws them, upstream's tween/colour tables): the cursor sprite, the scroll bar, the IV chart's fill colour (gold when
 * all six are 31, else 0x98d8a0), the shiny star's tint (by variant: 0xf8c020, 0x20f8f0, 0xe81048), the candy icon's colours.
 */
#ifndef GM_EGSUMMARY_MODEL_H
#define GM_EGSUMMARY_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "scroll_grid.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  int species, form;
  int gender; /* -1 genderless, 0 male, 1 female */
  bool shiny;
  int variant; /* 0..2 */
  int ability_index; /* 0, 1, 2 (hidden) */
  int ability_id;    /* the ability the Pokemon has (its name is shown) */
  int nature;
  int ivs[6];
  /* the profile just before this egg hatched */
  uint64_t caught_before;     /* dexData[species].caughtAttr */
  uint32_t nature_before;     /* dexData[species].natureAttr */
  int ivs_before[6];          /* dexData[species].ivs (read only when caught_before != 0) */
  uint32_t ability_attr_before; /* starterData[root].abilityAttr */
  uint32_t egg_moves_before;    /* starterData[root].eggMoves */
  bool egg_move_unlocked;       /* the hatch unlocked an egg move */
  /* the species */
  int tier;            /* speciesDataRegistry.getEggTier: 0..3 */
  int root_ability[3]; /* the root species' abilities 0, 1, 2 (ids) */
  int egg_move[4];     /* the species' four egg moves (move ids), -1 for each when it has none */
  /* the profile now (after the whole batch) */
  int candy;              /* starterData[species].candyCount */
  uint32_t egg_moves_now; /* starterData[species].eggMoves */
} esm_hatch;

typedef struct {
  const char* (*species)(void* ud, int species);
  const char* (*form)(void* ud, int species, int form); /* getFormNameToDisplay: "" when it has none */
  const char* (*ability)(void* ud, int ability_id);
  const char* (*nature)(void* ud, int nature); /* the plain name: "Rash" */
  const char* (*move)(void* ud, int move_id);
  int (*move_type)(void* ud, int move_id); /* PokemonType: 0 normal .. 17 fairy */
  const char* (*stat)(void* ud, int stat);  /* the short stat key: 0 HP, 1 Atk, 2 Def, 3 SpAtk, 4 SpDef, 5 Spd */
  void* ud;
} esm_names;

/* The info panel (PokemonHatchInfoContainer.showHatchInfo over PokemonInfoContainer.show with eggInfo). */
#define ESM_NO_DIFF (-2) /* the IV has no "(...)": the player had not caught the species */
typedef struct {
  int dex_number; /* padInt(speciesId % 2000, 4) */
  char name[64];
  int candy;       /* "×N" */
  bool rainbow;    /* candy >= 9999 */
  bool gender_visible;
  int gender;
  bool gender_new; /* "(+)" */
  bool form_visible;
  char form[64];   /* cut to 13 characters and "..." when longer than 16 */
  bool form_label_blue;
  char ability[64];
  bool ability_money; /* the hidden ability's colour */
  bool ability_label_blue;
  char nature[96]; /* "Rash\n(+SpAtk/-SpDef)", "Hardy\n(-)" */
  bool nature_label_blue;
  bool shiny;
  bool shiny_new;
  struct {
    int value;
    bool perfect; /* 31: gold */
    int diff;     /* > 0: "(+N)", -1: "(-)", ESM_NO_DIFF: nothing */
  } iv[6];
  struct {
    char label[96]; /* the name, "???" while locked, "(+) name" when this hatch unlocked it */
    int type;       /* PokemonType, -1 (unknown) when the species has no egg moves */
  } egg_move[4];
  bool manaphy; /* the tier frame is "manaphy" */
  int tier;     /* the tier frame otherwise */
} esm_info;

void esm_info_of(const esm_hatch* h, const esm_names* names, esm_info* out);

/* The grid icon's decorations (HatchedPokemonContainer.updateAndAnimate). */
typedef struct {
  bool shiny;          /* the small star */
  bool hidden_ability; /* ha_capsule */
  bool owned;          /* icon_owned: a new catch or a new form */
  bool egg_move;       /* icon_egg_move */
  bool animate;        /* the icon bounces (PASSIVE) because it is new: a catch, a shiny or variant, a form */
} esm_icon;

void esm_icon_of(const esm_hatch* h, esm_icon* out);

/* show(): the order the hatches are listed in: by egg tier, then species number, ties in hatch order (a stable sort). order[k] = index into h. */
void esm_order(const esm_hatch* h, int n, int* order);

/* The screen's own state: the 9 x 11 grid of icons over a scroll_grid, the handler's cursor, which hatch the panel shows, and each icon's animation mode. */
#define ESS_ROWS 9
#define ESS_COLS 11
#define ESS_ICONS (ESS_ROWS * ESS_COLS)

typedef enum { ESS_ANIM_NONE = 0, ESS_ANIM_PASSIVE = 1, ESS_ANIM_ACTIVE = 2 } ess_anim; /* PokemonIconAnimMode (JUMP is not used here) */

typedef struct {
  scroll_grid grid;
  int n;
  int cursor; /* the handler's cursor, -1 until shown */
  int detail; /* index (sorted order) of the hatch the panel shows */
  const uint8_t* animate; /* per hatch in sorted order: 1 when its icon bounces (esm_icon.animate); owned by the caller, kept while the state is used */
  uint8_t mode[ESS_ICONS];
} ess_state;

/* show(): n >= 1; `animate` is read for every visible hatch each time the grid scrolls */
void ess_open(ess_state* s, int n, const uint8_t* animate);
/* UP / DOWN / LEFT / RIGHT: true when the cursor or the scroll position changed */
bool ess_input(ess_state* s, sg_dir d);
/* the number of icons the grid made (min(99, n)) and how many are visible now */
int ess_cell_count(const ess_state* s);
int ess_cell_shown(const ess_state* s);
/* The hatch (sorted order) shown in cell i, or -1 for a hidden cell */
int ess_cell_hatch(const ess_state* s, int cell);
/* A tap on cell `cell` (the app's own; upstream has no touch): false when the cell is hidden or already selected */
bool ess_select_cell(ess_state* s, int cell);

#ifdef __cplusplus
}
#endif
#endif

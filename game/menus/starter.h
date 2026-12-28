/*
 * The starter select screen (game/menus/starter.c): a port of upstream's StarterSelectUiHandler and StarterSummary
 * (src/ui/handlers/starter-select-ui-handler.ts, src/ui/containers/starter-summary.ts) for a Classic run: the caught species
 * in a 9 x 9 grid, a team of up to six, the cost budget, and Begin / Exit. Like the other menus it reads no game state: the
 * caller lists the species (starter_args) and describes a species when the cursor reaches it (starter_events.describe), and gets
 * the team back through on_start.
 *
 * What is on the screen, and what is not yet (each is a separate task, none is faked):
 *   - there: the grid with its scrolling and cost labels, the team column with the cost budget, Randomize and Start, the info
 *     panel (sprite, dex number, name, types, growth rate, ability, passive, nature), the options menu with Add to Party and
 *     Remove from Party, Customize, and the Begin / Exit questions. The host provides unlocked move/nature/shiny/ability selections and candy purchases. The top screen shows the species' sprite, moves and team luck.
 *   - the filter and sort are a menu the caller shows (SELECT, or the Filter button), not upstream's bar. The form and gender cycle buttons (L, ZL)
 *     are there; shiny, ability, nature and tera are chosen in Customize. Rename is a row of the options menu (below Customize; upstream's is after
 *     Favourites and before the candy purchases). Not there: IVs, favourites, the Pokedex page and the tutorial. The options menu lists only
 *     what works. See starter_model.h for how the cursor moves without the filter bar.
 */
#ifndef GAME_MENUS_STARTER_H
#define GAME_MENUS_STARTER_H

#include <stdbool.h>
#include <stdint.h>

#include "menus.h"
#include "starter_model.h"

#ifdef __cplusplus
extern "C" {
#endif

/* What the info panel shows for one species: how it would be picked (the defaults upstream uses for a species with no stored
 * preference: getStarterDetailsFromPreferences). */
typedef struct {
  menu_mon mon;           /* species, form, gender, shiny, variant, name, types, ability, passive, nature: all the screen reads */
  bool ability_hidden;    /* the ability is the hidden one (gold) */
  bool passive_unlocked, passive_enabled;
  uint16_t moves[4];      /* the moveset it starts with (0 = empty) */
} starter_info;

typedef struct {
  /* The panel's data for `species`, asked when the cursor reaches it. */
  void (*describe)(void* ctx, uint16_t species, starter_info* out);
  /* "Begin with these Pokemon?" answered Yes: the team, in order. True: the caller took it, and the screen takes no more buttons
   * until the caller replaces it. False: the caller refused it (it may say why with starter_message), and the screen goes on. */
  bool (*on_start)(void* ctx, const uint16_t* species, int n);
  /* "Do you want to exit?" answered Yes. */
  void (*on_exit)(void* ctx);
  /* Math.floor(Math.random() * n), for Randomize */
  int (*rnd)(void* ctx, int n);
  void* ctx;
  void (*configure)(void* ctx, uint16_t species);
  /* SELECT or a tap on the Filter button: the caller shows its filter and sort menu (it may be NULL: nothing happens). It answers with
   * starter_set_entries. */
  void (*filter)(void* ctx);
  /* The label on the Filter button ("Filter", "Filter (3)"), NULL for the plain one. */
  const char* (*filter_label)(void* ctx);
  /* L (b = MB_CYCLE_FORM) or ZL (MB_CYCLE_GENDER) with the cursor on a species in the grid, as in upstream's processCycleButtonsInput: the caller
   * cycles that starter's form or gender and answers true when it did (it may be NULL: the buttons do nothing). The screen then plays the
   * select sound and asks `describe` again. */
  bool (*cycle)(void* ctx, uint16_t species, mui_button b);
  /* "Rename" in the options menu of `species` (the row is there only when this is given): the caller asks for the nickname and keeps it. The screen has
   * closed its menu; the caller calls starter_refresh when the name changed, to have the panel show it. */
  void (*rename)(void* ctx, uint16_t species);
  /* Challenge Mode (both may be NULL): checkStarterValidForChallenge for adding `species` to the team `party`, and isPartyValid for Start. A species
   * the first refuses is greyed in the grid and left out of Add to Party and Randomize; the second refuses Start. */
  bool (*pick_ok)(void* ctx, uint16_t species, const uint16_t* party, int n_party);
  bool (*party_ok)(void* ctx, const uint16_t* party, int n_party);
  /* Starter Lottery (may be NULL): the wheel landed on `species`, which is now in the team */
  void (*landed)(void* ctx, uint16_t species);
} starter_events;

typedef struct {
  const sm_entry* entries; /* the species, ascending; kept by the caller while the screen is open */
  int n;
  int budget;              /* getRunValueLimit: 10 in Classic */
  const sm_entry* pool;    /* every species, ascending, when `entries` is filtered or sorted (team costs and icons); NULL = entries */
  int n_pool;
  /* Starter Lottery (starter_model.h): the team is drawn by the wheel. `drawn` (NULL or n_drawn species) is what it already landed on, when the
   * screen is opened again before the run began: those are in the team again, so leaving is not a way to draw again */
  bool lottery;
  const uint16_t* drawn;
  int n_drawn;
} starter_args;

void starter_open(const starter_args* args, const starter_events* ev);
void starter_close(void);
bool starter_active(void);
bool starter_input(mui_button b);
/* A tap at canvas (x, y) (the bottom screen's canvas: its physical y less 30): a species is pointed at, and a second tap on it is A (its
 * options menu); a team member is pointed at; Randomize and Start act at once; the strip beside the grid scrolls it a page up or down; a row
 * of the options menu picks it and a tap outside the menu is B; the Yes / No box takes its rows; a message waiting for a button takes the
 * tap as A. Leaving the screen (B with an empty team) has no tap. True when it did something. */
bool starter_touch(float x, float y);
void starter_update(float dt_ms);
/* The bottom screen: upstream's 320 x 180 canvas (set the origin first, as shop_ui_draw is called) */
void starter_draw(void);
/* The top screen: the same size canvas */
void starter_draw_top(void);
/* A message in the box at the bottom that waits for A (the caller's reasons: "that team is not allowed"). */
void starter_message(const char* text);
void starter_refresh(void);
/* The wheel is turning (or flashing on where it stopped): the screen takes no buttons */
bool starter_spinning(void);
/* The screen's model, for tests. */
const sm_model* starter_model(void);
/* The list after a filter or sort (see sm_set_entries): the cursor starts again at the first species, the team stays. */
void starter_set_entries(const sm_entry* entries, int n);

#ifdef __cplusplus
}
#endif
#endif

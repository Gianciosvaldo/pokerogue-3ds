/* The Field view of the battle's bottom screen: upstream's arena flyout (src/ui/containers/arena-flyout.ts) as a panel. "Active Battle Effects" in three
 * columns, Player / Field / Enemy: the Field column starts with the weather, then the terrain (each "Name  (turns left/duration)", the duration left out for a
 * weather that lasts for ever), then the tags that apply to both sides; the Player and Enemy columns hold the tags of their side. Tags are sorted by their
 * turns left, shortest first (a hazard layer has none, so it comes first), and an entry hazard with two layers or more says so ("Spikes (2)", as
 * ArenaTagAddedEvent's trapLayers do). The names are `arenaFlyout:<camelCase of the enum's name>` of the pinned locale.
 *
 * Differences from upstream, all on purpose: the flyout counts turns itself from the events it saw, this reads the engine's own counts (the same numbers,
 * and right after a saved run is loaded too, when upstream's flyout starts empty); a tag with no name in the locale (PENDING_HEAL) is left out instead of
 * showing its key; the time-of-day widget on its header is not drawn; the positional tags (Future Sight, Doom Desire, Wish) are not listed, as upstream's
 * own TODO says. A column holds FP_MAX_LINES lines.
 *
 * The state is a copy taken when the screen settles (run_screen.c's refresh_item_bars), not read live: the events of a turn play after the engine has
 * finished it, and a panel that changed before the weather's message would give the turn away. */
#ifndef GM_FIELD_PANEL_H
#define GM_FIELD_PANEL_H

#include <stdbool.h>
#include <stdint.h>

#include "pr/battle.h"

#define FP_MAX_LINES 10
#define FP_LINE_CHARS 64
enum { FP_COL_PLAYER, FP_COL_FIELD, FP_COL_ENEMY, FP_COLS };

typedef struct {
  uint8_t type;   /* ArenaTagType */
  uint8_t side;   /* ArenaTagSide: 0 both, 1 player, 2 enemy */
  int16_t turns_left, max_duration;
  int8_t layers;
} fp_tag;

typedef struct {
  uint8_t weather;   /* WeatherType, 0 = none */
  int16_t weather_left, weather_max;
  uint8_t terrain;   /* TerrainType, 0 = none */
  int16_t terrain_left, terrain_max;
  int n_tags;
  fp_tag tags[PR_MAX_ARENA_TAGS];
} fp_state;

typedef struct {
  int n[FP_COLS];
  char line[FP_COLS][FP_MAX_LINES][FP_LINE_CHARS];
} fp_view;

/* the arena of a battle as the panel keeps it (NULL = an empty arena) */
void fp_state_of(const pr_battle* bt, fp_state* out);
/* the lines of each column for a state, in the language's words */
void fp_build(const fp_state* st, fp_view* out);

/* the state the panel shows (a copy; NULL clears it) and the drawing of it, over the bottom screen below the X / Y and HUD rows */
void fp_set_state(const fp_state* st);
void fp_snapshot(const pr_battle* bt);
const fp_state* fp_current(void);   /* the state it keeps now (never NULL) */
void fp_draw(void);

#endif

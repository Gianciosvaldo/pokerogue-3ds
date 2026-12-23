/* The Field view of the battle's bottom screen: upstream's arena flyout (src/ui/containers/arena-flyout.ts) as a panel. "Active Battle Effects" in three
 * columns, Player / Field / Enemy: the Field column starts with the weather, then the terrain (each "Name  (turns left/duration)", the duration left out for a
 * weather that lasts for ever), then the tags that apply to both sides; the Player and Enemy columns hold the tags of their side. Tags are sorted by their
 * turns left, shortest first (a hazard layer has none, so it comes first), and an entry hazard with two layers or more says so ("Spikes (2)", as
 * ArenaTagAddedEvent's trapLayers do). The names are `arenaFlyout:<camelCase of the enum's name>` of the pinned locale.
 *
 * Differences from upstream, all on purpose: the flyout counts turns itself from the events it saw, this reads the engine's own counts (the same numbers,
 * and right after a saved run is loaded too, when upstream's flyout starts empty); a tag with no name in the locale (PENDING_HEAL) is left out instead of
 * showing its key; the time-of-day widget on its header (tod_widget.h) is the app's, set at each wave's start by run_screen.c's wave_black; the positional tags (Future Sight, Doom Desire, Wish) are not listed, as upstream's
 * own TODO says. A column holds FP_MAX_LINES lines.
 *
 * Under the arena window, the foes' flyouts (src/ui/containers/battle-flyout.ts): for each Pokemon on the enemy side of the field, a window with its name (mine:
 * upstream's flyout hangs on the foe's info box, which this screen does not have) and upstream's 2 x 2 cells, left to right and top to bottom, the moves it has
 * been seen to use, first use first, as "Move  PP left/PP of the move" (the move's own PP, as upstream's `maxPp = move.pp`), and "???" for the cells not yet
 * seen. One foe has the screen's width, two have half each; a text wider than its cell is drawn smaller (upstream's overflows into the next cell). A move is seen once the Pokemon's PP used for it is above 0 at a settle: upstream gets the same
 * from MoveUsedEvent, which MovePhase sends when it takes PP (a move another move calls takes none: not listed there either), and it also keeps a move listed
 * when a Leppa Berry brings its PP back, so a seen move stays. Reading the PP at a settle also lists the moves a loaded run's foe had used before the save.
 *
 * A foe that is a fusion says "(tap)" after its name: a tap on its window shows the two Pokemon it is made of in place of the moves, another one the moves
 * again (lorenzo, 2026-12-23: "clicking on the relative opposing pokemon rectangle ... would let you see which pokemon make that one up"; upstream has none).
 *
 * The state is a copy taken when the screen settles (run_screen.c's refresh_item_bars), not read live: the events of a turn play after the engine has
 * finished it, and a panel that changed before the weather's message would give the turn away. */
#ifndef GM_FIELD_PANEL_H
#define GM_FIELD_PANEL_H

#include <stdbool.h>
#include <stdint.h>

#include "pr/battle.h"

#define FP_MAX_LINES 6
#define FP_LINE_CHARS 64
#define FP_NAME_CHARS 84   /* battle_view.h's BV_NAME_BYTES */
#define FP_FOES 2          /* the enemy side's two battlers (BattlerIndex 2 and 3) */
#define FP_FOE_MOVES 4
enum { FP_COL_PLAYER, FP_COL_FIELD, FP_COL_ENEMY, FP_COLS };

typedef struct {
  uint8_t type;   /* ArenaTagType */
  uint8_t side;   /* ArenaTagSide: 0 both, 1 player, 2 enemy */
  int16_t turns_left, max_duration;
  int8_t layers;
} fp_tag;

typedef struct {
  uint16_t move;   /* MoveId */
  uint8_t used;    /* PP used */
  uint8_t pp;      /* the move's own PP (pr_moves[move].pp) */
} fp_foe_move;

typedef struct {
  bool present;
  uint32_t id;     /* Pokemon.id */
  char name[FP_NAME_CHARS];
  int n_moves;     /* seen so far, first use first */
  fp_foe_move moves[FP_FOE_MOVES];
  int species, fusion_species;   /* a fusion's two halves as the player sees them; fusion_species 0 = not a fusion */
} fp_foe;

typedef struct {
  uint8_t weather;   /* WeatherType, 0 = none */
  int16_t weather_left, weather_max;
  uint8_t terrain;   /* TerrainType, 0 = none */
  int16_t terrain_left, terrain_max;
  int n_tags;
  fp_tag tags[PR_MAX_ARENA_TAGS];
  fp_foe foes[FP_FOES];
} fp_state;

typedef struct {
  int n[FP_COLS];
  char line[FP_COLS][FP_MAX_LINES][FP_LINE_CHARS];
} fp_view;

/* the arena of a battle as the panel keeps it (NULL = an empty arena); the foes are left empty: what a foe has been seen to use is kept over the
 * battle's settles (fp_snapshot), not read from one state */
void fp_state_of(const pr_battle* bt, fp_state* out);
/* the lines of each column for a state, in the language's words */
void fp_build(const fp_state* st, fp_view* out);
/* a foe's four cells: "Move  left/pp" for the moves seen, "???" for the others (battle-flyout.ts setText and its initial text) */
void fp_foe_cells(const fp_foe* foe, char cells[FP_FOE_MOVES][FP_LINE_CHARS]);

/* the state the panel shows (a copy; NULL clears it) and the drawing of it, over the bottom screen below the X / Y and HUD rows */
void fp_set_state(const fp_state* st);
/* the arena and the foes on the field as they stand (foe_name = what to call the foe at BattlerIndex 2 and 3), and the moves each has been seen to
 * use so far; fp_new_battle forgets who was seen (a new wave) */
void fp_snapshot(const pr_battle* bt, const char* name2, const char* name3);
/* the halves of the foe at BattlerIndex 2 + foe, after fp_snapshot (fusion_species 0 = not a fusion) */
void fp_set_halves(int foe, int species, int fusion_species);
void fp_new_battle(void);
const fp_state* fp_current(void);   /* the state it keeps now (never NULL) */
void fp_draw(void);
/* a tap on the panel (physical px): on a fused foe's window it swaps the moves and the two halves; false = nothing there takes it */
bool fp_touch(float x, float y);

#endif

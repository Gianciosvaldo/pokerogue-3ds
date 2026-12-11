/*
 * candy_bar: upstream's CandyBar (src/ui/containers/candy-bar.ts) as one service for the whole app, like the achievement bar (achv_toast.h): the small bar
 * on the top screen's right edge that slides in when a starter earns candy, with the candy in the starter's own two tints and the count it has now
 * with what this bar has added ("123 (+5)"), stays 2.5 s and slides out.
 *
 * Where upstream calls it: GameData.addStarterCandy shows it for each gain (a catch's candy, a starter's friendship bar filling, Weird Dream's), and
 * game-core tells the same through gc_system_set_candy_hook. The notes are HELD (candybar_note) until the run's screen settles (candybar_release, from
 * run_screen.c's screen_step), because game-core has added the candy before the events of the turn have played and a bar that slid in during the throw
 * would give the catch away; a new run forgets what was held (candybar_reset: the football mode's candies, which are told on its own screen, are
 * never shown here). ui_tick updates the bar (candybar_update) and draws it over every screen (candybar_draw).
 *
 * The rules are showStarterSpeciesCandy's: the same species while its bar is up adds to it (and the bar stays another 2.5 s); another species waits, the
 * same one waiting adds to its own entry; at most 5 entries wait and the rest are dropped; a bar with others waiting stays 0.5 s instead of 2.5 s.
 * Timing: 500 ms in (Sine.easeOut), the wait, 500 ms out (Sine.easeIn, from wherever it is), the sound "se/shing" as each begins.
 *
 * Differences from upstream, all on purpose: it sits at the right edge of the TOP SCREEN (the field canvas ends 40 px short of it) at the height upstream's
 * has under the wave / money / luck texts, which this port keeps on the bottom screen; a count that grows a digit while the bar is up keeps the bar's right
 * 5 px off the edge (upstream's stays where it was and clips the text); it is shown when the run's screen settles, not at the moment of the gain; the
 * eggs' hatch does not hide it first (eggs hatch inside the events here and the bar comes after them).
 */
#ifndef GM_CANDY_BAR_H
#define GM_CANDY_BAR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CANDYBAR_PENDING_MAX 5             /* showStarterSpeciesCandy drops a new entry when this many wait */
#define CANDYBAR_HELD_MAX 16               /* notes not yet released (one entry for each species) */
#define CANDYBAR_TEXT_BYTES 32

/* gc_candy_hook: a starter gained candy: `added` is what was asked for (the bar's "+n"), `now` the count it has. Held until candybar_release. */
void candybar_note(uint16_t species, int32_t added, int32_t now);

/* The run's screen settled: what was held is shown (candybar_show, in the order the notes came, a species once). */
void candybar_release(void);

/* showStarterSpeciesCandy */
void candybar_show(uint16_t species, int32_t added, int32_t now);

/* CandyBar.hide: the bar slides out now (nothing happens when none is up or it is already leaving); the waiting ones follow. */
void candybar_hide(void);

/* A new run, or a load: forgets the bar, the waiting ones and the held notes. */
void candybar_reset(void);

/* ui_tick: time passes, dt in ms of game time. */
void candybar_update(float dt);
/* ui_tick, once per physical screen: draws the bar on the top screen (nothing on the bottom one). */
void candybar_draw(void);
/* The bar is up (it needs drawing). */
bool candybar_active(void);

/* For the tests and the drawing: how far in the bar is (0 = out of sight, 1 = in place), its text and width, the starter on it, how many wait / are held. */
float candybar_slide(void);
const char* candybar_text(void);
float candybar_width(void);
int candybar_species(void);
int candybar_waiting(void);
int candybar_held(void);

#ifdef __cplusplus
}
#endif
#endif

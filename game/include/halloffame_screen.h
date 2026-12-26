/*
 * halloffame_screen: the Hall of Fame, from the title's "Hall of Fame" entry (halloffame.h keeps the teams).
 *
 * TOP SCREEN (lorenzo 2026-12-26, who sent a picture of Infinite Fusion's own and asked for "at least the top screen" to look like it; the numbers are
 * from its Essentials script and the two stripe pictures in its folder, none of which is copied: the colours are flat and drawn by rr_rect): the lavender
 * backdrop of fine light stripes, a thin dark bar across the top ("Hall of Fame No. 7") and a dark band across the bottom holding "Welcome to the Hall of
 * Fame!" with the date on the left and the mode on the right, the team standing in the open between them at its own size, the bottom row drawn over
 * the top one. Each Pokemon is drawn with what it was drawn with when the run was won (a fusion with the Infinite Fusion picture chosen then, or PokeRogue's
 * own sprite: menu_mon.design_fixed), whatever the choice is today.
 *
 * BOTTOM SCREEN (his: "the bottom screen can be used to display team details etc."): the team as striped rows on upstream's dotted egg_summary_bg pattern
 * (as the Egg Summary), icon, name and level, with a panel under them that says when the team won, in which mode and at which wave, or, on a Pokemon, its four
 * moves. UP / DOWN pick a Pokemon (past the ends is the whole team again: the welcome band; the others fade on the top screen as Infinite Fusion's do), A opens
 * its Summary page (the same screen as in the Run History, over the team), LEFT / RIGHT (or L / R) go to the previous / next team (wrapping), B leaves. A tap
 * on a row picks it (a second one is A), on the bar's left or right half is the previous or next team, on a hint is its button.
 *
 * Not built, on purpose: Infinite Fusion's entry ceremony (the Pokemon sliding in one by one with their cries and the music), which is for the moment a team
 * wins; this is the place to look at the teams afterwards.
 */
#ifndef GM_HALLOFFAME_SCREEN_H
#define GM_HALLOFFAME_SCREEN_H

#include "halloffame.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  hof_status status;            /* of the caller's hof_load: HOF_UNREADABLE shows why the hall looks empty */
  void (*on_exit)(void* arg);   /* B: back to the title */
  void* arg;
} hof_args;

/* Makes the Hall of Fame the screen (ui_set, with a fade), at the newest team. Reads the teams from halloffame.h's copy, which the caller has just loaded. */
void halloffame_screen_open(const hof_args* a);

#ifdef __cplusplus
}
#endif
#endif

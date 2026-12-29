/*
 * gamestats_screen: upstream's Game Stats screen (src/ui/handlers/game-stats-ui-handler.ts), from the title's "Stats" entry.
 *
 * Both screens are used and nothing scrolls (lorenzo 2026-12-29: "the statistics should occupy the whole screen, not stop at half"). Upstream shows 18 of the
 * 40 stats on one 320 x 180 canvas and scrolls a row at a time; here all 40 are on the screen at once, in upstream's order: the TOP screen has the header
 * ("Stats for Guest": the game is offline, upstream's own name for no account) over the first 20, the BOTTOM screen the other 20 over a "B: back" bar, each
 * screen in two columns of ten striped rows, a label at the left of its row and the value at the right. A stat marked hidden reads "???" until it is not 0.
 * B (or its hint) leaves. What is shown and how it is worded is gamestats_model.h; it reads the profile and changes nothing.
 */
#ifndef GM_GAMESTATS_SCREEN_H
#define GM_GAMESTATS_SCREEN_H

#include <stdint.h>

#include "gc/system.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  const gc_system* sys;                 /* read when the screen opens and at each scroll, not copied */
  uint32_t (*play_seconds)(void);       /* the play time now (system_data.h's sysd_play_seconds); NULL: the profile's own */
  void (*on_exit)(void* arg);           /* B: back to where it came from */
  void* arg;
} gamestats_args;

/* Makes the stats the screen (ui_set, with a fade). */
void gamestats_screen_open(const gamestats_args* a);

#ifdef __cplusplus
}
#endif
#endif

/*
 * egsummary_screen: upstream's Egg Summary (src/ui/handlers/egg-summary-ui-handler.ts), shown after two or more eggs hatched at once.
 *
 * The bottom screen is upstream's layout (320 x 180, centred on the 320 x 240 screen, the buttons below it): the grid of 9 x 11 icons on the right (the hatches
 * by egg tier, then species; each icon with its marks: a small star for a shiny, a capsule for a hidden ability, a ball for a new catch or form, a marker for
 * a new egg move), the panel of the hatch under the cursor on the left (its sprite, name and number, egg tier, candy, gender, form, ability, nature, shiny,
 * the six IVs in a hexagon with how much each grew, the four egg moves). What is shown comes from egsummary_model.h (compared with upstream's own handler); this file only draws it.
 * D-pad moves the cursor (scrolling a row at a time past nine rows), B leaves once `block_ms` has passed (upstream: 1 s, 2 s when Egg Skip is Always; B
 * before that makes the error sound). A tap on an icon moves the cursor there (the app's own). The top screen has only the background.
 * Not drawn as upstream does: the IV hexagon's fill is not eased between hatches (it changes at once), upstream's fanfare is not played, the panel's sprite
 * is the battle sprite at its own size or shrunk to 77 px (upstream scales it to 0.8). Nothing here has been seen on a console.
 */
#ifndef GM_EGSUMMARY_SCREEN_H
#define GM_EGSUMMARY_SCREEN_H

#include "egsummary_model.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  const esm_hatch* hatches; /* copied when the screen opens; 1..100 of them */
  int n;
  int block_ms;             /* B is refused (the error sound) until this much time has passed */
  void (*on_exit)(void* arg);
  void* arg;
  bool overlay;             /* put over the screen below (ui_push: the caller's on_exit pops it), not in its place (ui_set) */
} egsummary_args;

/* Makes the Egg Summary the screen (ui_set, with a fade), or puts it over the current one (ui_push) when `overlay`. */
void egsummary_screen_open(const egsummary_args* a);

#ifdef __cplusplus
}
#endif
#endif

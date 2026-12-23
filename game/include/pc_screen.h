/*
 * pc_screen: Classic (Fusion)'s PC (GC_SCREEN_PC, game-core gc_fusion_mode.c), after a move to a new biome. lorenzo 2026-12-23: "a PC only for this mode
 * you can keep pokemon/fusions, that's accessible after moving to a new biome, that works like every main line pokemon game".
 *
 * The bottom screen: the party's row over the box of 30; the top one: what the Pokemon under the cursor is. A opens its menu (Withdraw / Deposit, Move,
 * Summary, Fuse or Unfuse and Reverse for a party member, Design for a fusion, Release); Move picks it up, and A on another place puts it there, trading places with who was in it.
 * B puts it back, or leaves the PC after a Yes. START leaves too.
 *
 * The screen changes nothing itself: a choice pops it and goes to `on_choice`; when game-core shows the PC again it is opened again, where it was.
 */
#ifndef GM_PC_SCREEN_H
#define GM_PC_SCREEN_H

#include <stdbool.h>

#include "gc/run.h"

#ifdef __cplusplus
extern "C" {
#endif

/* `fresh`: a visit begins (the cursor starts on the first party member). on_choice gets one GC_CH_* choice after the screen has popped itself; two members of
 * the party that trade places are no choice of game-core's: the screen does it itself (gc_run_swap_party) and calls on_choice(NULL) */
void pc_open(gc_run* run, bool fresh, void (*on_choice)(const gc_choice* c, void* arg), void* arg);

#ifdef __cplusplus
}
#endif
#endif

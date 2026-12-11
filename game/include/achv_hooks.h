/*
 * achv_hooks: what the run driver tells the custom achievements (game-core's gc/achv.h) while a Classic or Bizarre run is played.
 *
 * run_screen.c calls ach_on_screen with every screen the run reaches. On the first COMMAND screen of a wave the hook notes the battle (which
 * JoJo challenger is on the field, if any, and how many of the party have fainted); the first screen after it that is not a COMMAND is the
 * battle's end. When the battle was a challenger's and the party is still alive, the hook reports the win to the profile, lets game-core
 * unlock what is met (gc_achv_evaluate gives the rewards) and queues the id of each. The driver takes them (ach_take_unlock) before it handles the
 * screen and gives each to the achievement bar (achv_toast.h: upstream's AchvBar, which takes no input and no time from the run), and writes the
 * profile when ach_on_screen returned true.
 *
 * Group B (the runs) uses the same calls in every run: the waves reached, and the end of the run (a won run's feats: six Pokemon that can
 * still evolve, only one Pokemon ever on the field at a command screen, no Poke Ball thrown). Only a Bizarre run has JoJo challengers. Approximations, said here: a Pokemon revived mid-battle and one that
 * fainted in its place hide each other (the count compares fainted Pokemon at the start and at the end), and a run loaded in the middle of
 * a challenger's battle counts it from its first COMMAND screen again, which is the save point's moment, so a win is never counted twice.
 */
#ifndef GM_ACHV_HOOKS_H
#define GM_ACHV_HOOKS_H

#include <stdbool.h>

#include "gc/run.h"
#include "gc/system.h"

#ifdef __cplusplus
extern "C" {
#endif

/* `jojo` is the challenger on the field (an index of custom-core's table, GC_JOJO_*), or -1. Returns true when the profile changed and must be
 * written. Does nothing when the run has no system data. */
bool ach_on_screen(const gc_run* run, int kind, int jojo, bool bizarre);

/* A Poke Ball was thrown (a GC_CH_BALL accepted by game-core). */
void ach_on_ball(void);

/* Like ach_reset, for a run resumed from a save: what it did before the save is unknown, so it cannot earn the achievements that need the
 * whole run (Lone Hero, Ball-Free). */
void ach_reset_loaded(void);

/* Notes which of upstream's own achievements (gc/up_achv.h) the profile has: ach_on_screen tells, as an unlock, each one it has after this (they have no
 * reward; game-core sets their flag where upstream's validateAchv is called). Call it when a run starts or is resumed, after ach_reset. The seven the Classic
 * win tells itself (win_gains.c) are never told here. Without a call the first screen notes them. */
void ach_watch(const gc_system* sys);

/* The id of the next achievement unlocked and not yet taken, or -1 when there is none: an index of gc_achv_defs (the custom ones, < GC_ACHV_COUNT), or
 * GC_ACHV_COUNT + the index of an upstream one (gc_up_achv_defs). */
int ach_take_unlock(void);

/* Forgets the battle being tracked and the queued unlocks (a new run starts or loads). */
void ach_reset(void);

#ifdef __cplusplus
}
#endif
#endif

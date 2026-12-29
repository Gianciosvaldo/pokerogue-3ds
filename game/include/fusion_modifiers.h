/*
 * fusion_modifiers: Classic (Fusion)'s "Fusion Modifiers" screen (lorenzo 2026-12-28: "identical to the one challenge mode gets", with Infinite
 * Fusion's options) and Classic (Bizarre)'s "Bizarre Modifiers" (the same day: "a similar customization window", without the fusion rows and
 * without anything that changes a trainer's team), shown after the slot list and before the starter select. It is drawn with the challenge
 * screen's own parts (challenge_select.h):
 * Up and Down move over the rows (wrapping), Left and Right change the row's value (no wrap), A starts (with every row off too), B goes back, a tap
 * on a row steps its value and a tap on Start starts.
 *
 * A row of the CUSTOM modifiers needs Infinite Fusion's picture pack: without it the row stays Off and its description says so.
 * While Difficulty is Hard, No Cost Limit stays Off the same way (lorenzo 2026-12-29).
 *
 * The model (fmm_*) is plain C for the host test; the screen (fmsel_open) draws it on the bottom screen.
 */
#ifndef GM_FUSION_MODIFIERS_H
#define GM_FUSION_MODIFIERS_H

#include <stdbool.h>
#include <stdint.h>

#include "gc/run.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The rows' values: the run's modifiers (GC_FM_*), then the one the app itself acts on, the Starter Lottery (the starter select draws the team;
 * the run is not told) */
enum { FMM_LOTTERY = GC_FM_MOD_COUNT, FMM_COUNT };
#define FMM_ROWS (FMM_COUNT - 2)   /* the two retired modifiers have no row */

typedef struct {
  uint8_t v[FMM_COUNT];   /* the values, by GC_FM_* (not the rows' order: fmm_mod) */
  uint8_t rows[FMM_COUNT];      /* which modifiers this screen has, in order: rows[0 .. n - 1] */
  int n;
  bool bizarre;                 /* it is Classic (Bizarre)'s screen */
  bool pictures;                /* the picture pack is there */
  int cursor, scroll;           /* the row under the cursor (0 .. n - 1), the first row shown */
} fmm_model;

/* the modifier (GC_FM_*) of a row */
int fmm_mod(const fmm_model* m, int row);
/* from `initial` (NULL: all off); a randomness degree starts at Infinite Fusion's own. `bizarre`: only the rows a Bizarre run has; the others
 * stay 0 whatever `initial` says */
void fmm_init(fmm_model* m, const uint8_t* initial, bool pictures, bool bizarre);
int fmm_visible(const fmm_model* m);
void fmm_move(fmm_model* m, int dir);
/* Left / Right: the value one step (no wrap). False at an end, and for a row that cannot change. */
bool fmm_change(fmm_model* m, int dir);
/* a tap on a row: the value one step up, back to 0 after the last. False for a row that cannot change. */
bool fmm_step(fmm_model* m);
/* the row's name, its value's word (written into `out` when it is a number), and its description */
const char* fmm_title(const fmm_model* m);
const char* fmm_name(const fmm_model* m, int row);
const char* fmm_value(const fmm_model* m, int row, int value, char out[8]);
const char* fmm_desc(const fmm_model* m, int row);

typedef struct {
  uint8_t values[FMM_COUNT];  /* what the screen starts with (the last choice when it comes back from the starter select) */
  bool pictures;
  bool bizarre;
  void (*on_start)(const uint8_t values[FMM_COUNT], void* arg);
  void (*on_back)(void* arg);
  void* arg;
} fmsel_args;

void fmsel_open(const fmsel_args* a);

#ifdef __cplusplus
}
#endif
#endif

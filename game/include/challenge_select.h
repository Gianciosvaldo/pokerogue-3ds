/*
 * challenge_select: Challenge Mode's challenge screen (upstream's ChallengesSelectUiHandler, SelectChallengePhase), shown after the slot list and
 * before the starter select. The rows are the challenges game-core plays so far (gc_challenge_played_mask; each later challenge's PR adds
 * its row), each with its values; Left and Right change the value of the row under the cursor (no wrap, as upstream's increaseValue /
 * decreaseValue stop at the ends), Up and Down move over the rows (wrapping). At most CHM_VISIBLE rows are shown (upstream's
 * MAX_ROWS_TO_DISPLAY): the list scrolls one row at a time to keep the cursor's row in view, and a wrap shows the other end. A starts, as upstream's does, once one challenge
 * has a value above 0 (until then the Start label reads "None Selected" and A is an error); B goes back. A tap on a row steps its value
 * (back to 0 after the last), a tap on Start starts.
 *
 * The model (chm_*) is plain C for the host test; the screen (chsel_open) draws it on the bottom screen.
 */
#ifndef GM_CHALLENGE_SELECT_H
#define GM_CHALLENGE_SELECT_H

#include <stdbool.h>

#include "gc/run.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  gc_challenge_set v;            /* the values */
  int rows[GC_CHALLENGE_COUNT];  /* the challenge ids shown, in upstream's order */
  int n;                         /* how many */
  int cursor;                    /* 0..n-1: the challenge under the cursor */
  int scroll;                    /* the first row shown (upstream's scrollCursor) */
} chm_model;

#define CHM_VISIBLE 9   /* MAX_ROWS_TO_DISPLAY */

/* The rows for the challenges game-core plays, starting from `initial` (NULL: all off). Values game-core would refuse are reset to 0. */
void chm_init(chm_model* m, const gc_challenge_set* initial);
/* Up / Down: one row, wrapping; the list scrolls to keep it in view (upstream's setCursor / setScrollCursor pairs) */
void chm_move(chm_model* m, int dir);
/* how many rows are shown: min(n, CHM_VISIBLE) */
int chm_visible(const chm_model* m);
/* Left / Right on a challenge's row: its value one step (no wrap). True when it changed. */
bool chm_change(chm_model* m, int dir);
/* A tap on a row: its value one step up, back to 0 after the last */
void chm_step(chm_model* m);
/* at least one challenge has a value */
bool chm_any(const chm_model* m);
/* A does something: the run can start with these values */
bool chm_can_start(const chm_model* m);
/* the challenge under the cursor, -1 when there are no rows */
int chm_current(const chm_model* m);
/* the locale key base of a challenge ("freshStart": challenges:<base>.name / .value.N / .desc.N) */
const char* chm_key(int challenge);
/* updateDescriptionScroll: how far up (logical px, 0..overflow) a description `overflow` px taller than its window has scrolled after t_ms
 * of the tween (delay 3200, duration max(3200, overflow * 44), hold 5000, yoyo, repeatDelay 3200, repeat forever, linear) */
float chm_desc_scroll(float overflow, float t_ms);

typedef struct {
  gc_challenge_set values;  /* what the screen starts with (the last choice when it comes back from the starter select) */
  void (*on_start)(const gc_challenge_set* set, void* arg);
  void (*on_back)(void* arg);
  void* arg;
} chsel_args;

void chsel_open(const chsel_args* a);

/* The screen's look, for another screen of "name ... value" rows that must be the same (Fusion Modifiers, fusion_modifiers.h): the window with
 * its title, `vis` rows and the last line, the cursor, and the strip below with the highlighted row's description. */
typedef struct {
  char key[64];   /* the description on show, and how long (ms) it has been (its scroll restarts with a new one) */
  float ms;
} chs_desc;
/* the backdrop of the top screen, the bottom's ground: false when there is nothing more to draw on `which` */
bool chs_draw_ground(int which);
void chs_draw_window(const char* title, int vis);
/* row i (0..vis-1): its name at the left, `value` at the right; with value NULL the caller draws it at (chs_value_x, *ry) */
void chs_draw_row(int vis, int i, const char* name, const char* value, float* ry);
float chs_value_x(void);
/* the last line: `label` (Start) and "B: back", then the cursor beside row `shown_row` (0..vis-1) */
void chs_draw_footer(int vis, const char* label, int shown_row);
void chs_draw_desc(chs_desc* d, const char* key, const char* text);
/* a tap at (x, y) of the bottom screen: the row 0..vis-1, or one of the two below, or CHS_TAP_NONE */
enum { CHS_TAP_NONE = -1, CHS_TAP_START = -2, CHS_TAP_BACK = -3 };
int chs_tap(int vis, float x, float y);

#ifdef __cplusplus
}
#endif
#endif

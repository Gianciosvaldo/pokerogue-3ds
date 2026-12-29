/* fusion_modifiers_test: Classic (Fusion)'s Fusion Modifiers screen (source/fusion_modifiers.c, drawn with source/challenge_screen.c's parts) on the
 * host, over a fake UI stack and drawing layer that record what is drawn and where. Exit 1 on a failed check. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "challenge_select.h"
#include "fusion_modifiers.h"
#include "i18n.h"
#include "pr_enums.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

static int checks, failed;
#define CHECK(cond, ...) do { checks++; if (!(cond)) { failed++; printf("FAIL line %d: %s: ", __LINE__, #cond); printf(__VA_ARGS__); printf("\n"); } } while (0)

static ui_screen* g_screen;
static int n_push, n_pop, n_select, n_error;
void ui_push(ui_screen* s) { g_screen = s; n_push++; }
void ui_pop(void) { n_pop++; }
void ui_play_select(void) { n_select++; }
void ui_play_error(void) { n_error++; }
bool ui_space(ui_space_id sp) { (void)sp; return true; }
/* what is drawn: "text@x,y|" and, for a window, "[x y w h]|" */
static char drawn[8192];
static void note(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  const size_t n = strlen(drawn);
  vsnprintf(drawn + n, sizeof drawn - n, fmt, ap);
  va_end(ap);
}
void ui_window(float x, float y, float w, float h, win_variant v) { (void)v; note("[%g %g %g %g]|", x, y, w, h); }
void rr_rect(float x, float y, float w, float h, rr_color c) { (void)x, (void)y, (void)w, (void)h, (void)c; }
void ui_cursor(float x, float y) { note("cursor@%g,%g|", x, y); }
text_opts text_defaults(void) { text_opts o; memset(&o, 0, sizeof o); return o; }
void clip_rect(float x, float y, float w, float h) { (void)x, (void)y, (void)w, (void)h; }
void clip_off(void) {}
float text_height(text_style st, const char* s, const text_opts* o) { (void)st, (void)s, (void)o; return 14; }
float text_draw(text_style st, float x, float y, const char* s, const text_opts* o) {
  (void)st, (void)o;
  note("%s@%g,%g|", s, x, y);
  return 0;
}
bool i18n_exists(const char* key) { (void)key; return true; }
const char* i18n_t(char* out, int n, const char* key, ...) { snprintf(out, (size_t)n, "[%s]", key); return out; }
const char* i18n_type_name(int type) { (void)type; return "type"; }
const char* const menu_type_frames[19] = {0};
void img_draw(const char* key, const char* frame, float x, float y, float ox, float oy) { (void)key, (void)frame, (void)x, (void)y, (void)ox, (void)oy; }
static int n_backdrop;
void title_backdrop_draw(void) { n_backdrop++; }

static int n_start, n_back;
static uint8_t started[FMM_COUNT];
static void on_start(const uint8_t v[FMM_COUNT], void* arg) { memcpy(started, v, sizeof started); n_start++; (void)arg; }
static void on_back(void* arg) { (void)arg; n_back++; }
static void draw(void) {
  drawn[0] = 0;
  const int backdrops = n_backdrop;
  g_screen->draw(g_screen, RR_TOP);
  CHECK(!drawn[0] && n_backdrop == backdrops + 1, "the title's backdrop on the top screen and nothing else");
  g_screen->draw(g_screen, RR_BOTTOM);
}
static bool seen(const char* t) { return strstr(drawn, t) != NULL; }
static bool press(ui_button b) { return g_screen->input(g_screen, b); }
static void open_with(const uint8_t* v, bool pictures) {
  fmsel_args a = {.pictures = pictures, .on_start = on_start, .on_back = on_back};
  if (v) memcpy(a.values, v, sizeof a.values);
  fmsel_open(&a);
}

/* the rows, as they stand on the screen */
enum { R_WILD_CUSTOM, R_TRAINER_CUSTOM, R_FUSE, R_RANDOM_WILD, R_WILD_DEGREE, R_LEGENDS, R_REVIVING, R_NO_PC, R_HARD, R_NO_COST_LIMIT, R_LOTTERY, R_COUNT };
#define VIS 9

int main(void) {
  /* where the nine shown rows and Start are, in the touch screen's own pixels */
  float row_y[VIS + 2] = {0};
  int n_rows = 0, last = CHS_TAP_NONE;
  for (float y = 0; y < 240; y += 1) {
    const int row = chs_tap(VIS, 60, y);
    if (row != last && row != CHS_TAP_NONE && n_rows < VIS + 1) row_y[n_rows++] = y + 3;
    last = row;
  }
  CHECK((int)R_COUNT == (int)FMM_ROWS && (int)R_COUNT == VIS + 2 && n_rows == VIS + 1, "nine shown rows and Start: %d", n_rows);
  static const int order[R_COUNT] = {GC_FM_WILD_CUSTOM, GC_FM_TRAINER_CUSTOM, GC_FM_FUSE_ALL, GC_FM_RANDOM_WILD, GC_FM_WILD_DEGREE, GC_FM_WILD_LEGENDS,
                                     GC_FM_NO_REVIVING, GC_FM_NO_PC, GC_FM_HARD, GC_FM_NO_COST_LIMIT, FMM_LOTTERY};
  static fmm_model model;
  fmm_init(&model, NULL, true, false);
  CHECK(model.n == R_COUNT && fmm_visible(&model) == VIS, "eleven rows, nine shown: %d", model.n);
  for (int i = 0; i < R_COUNT; i++) CHECK(fmm_mod(&model, i) == order[i], "row %d is %d", i, fmm_mod(&model, i));
  open_with(NULL, true);
  draw();
  CHECK(n_push == 1 && seen("Fusion Modifiers@"), "the screen with its title");
  CHECK(seen("Wild Custom Sprites@") && seen("Trainer Custom Sprites@") && seen("Fuse Everything@") && seen("Randomize Wild@") && seen("Wild Randomness@")
        && seen("Wild Legendaries@") && !seen("Randomize Trainers@") && !seen("Trainer Randomness@") && seen("No Reviving@") && seen("No PC@")
        && seen("Difficulty@") && !seen("No Cost Limit@") && !seen("Starter Lottery@") && seen("Off@") && seen("50@") && seen("Start@") && seen("B: back@"),
        "the first nine rows: %s", drawn);
  CHECK(seen("Fused wild Pok\xC3\xA9mon only come in pairs that have an Infinite Fusion picture.@12,-39|"), "the first row's description: %s", drawn);
  /* the challenge screen's own places for a full window */
  CHECK(seen("[40 -237 240 181]|") && seen("[0 -48 320 48]|") && seen("Fusion Modifiers@58,-229|") && seen("Wild Custom Sprites@58,-214|")
        && seen("Start@58,-79|") && seen("B: back@270,-79|") && seen("cursor@52,-206|"), "%s", drawn);

  /* Up and Down wrap and the list scrolls with the cursor; Left and Right stop at the ends */
  press(BTN_UP);
  draw();
  CHECK(seen("A spinning wheel draws your three starters, 10 points at most.@") && seen("Starter Lottery@") && seen("No Cost Limit@")
        && !seen("Wild Custom Sprites@") && !seen("Trainer Custom Sprites@") && seen("Fuse Everything@") && seen("cursor@52,-86|"),
        "up from the first row is the last: %s", drawn);
  press(BTN_RIGHT);
  press(BTN_UP);
  draw();
  CHECK(seen("Your starters may cost any number of points.@"), "%s", drawn);
  press(BTN_UP);
  draw();
  CHECK(seen("Hard: trainers'") && seen("Difficulty@") && seen("Normal@"), "%s", drawn);
  const int sel = n_select;
  press(BTN_LEFT);
  CHECK(n_select == sel, "Normal has nothing before it");
  press(BTN_RIGHT);
  draw();
  CHECK(n_select == sel + 1 && seen("Hard@270,"), "%s", drawn);
  press(BTN_RIGHT);
  CHECK(n_select == sel + 1, "Hard has nothing after it");
  /* under Hard, No Cost Limit stays Off, says why, and buzzes */
  press(BTN_DOWN);
  draw();
  CHECK(seen("Hard keeps the 10-point limit.@") && !seen("On@270,-101|"), "%s", drawn);
  const int hard_err = n_error;
  press(BTN_RIGHT);
  CHECK(n_error == hard_err + 1, "the locked row buzzes");
  press(BTN_DOWN);
  press(BTN_DOWN);
  press(BTN_RIGHT);
  draw();
  CHECK(seen("cursor@52,-206|") && seen("Wild Custom Sprites@") && seen("On@270,-214|"), "down from the last row is the first: %s", drawn);

  /* A starts with the values, from any row; all off starts too */
  press(BTN_ACTION);
  CHECK(n_pop == 1 && n_start == 1 && started[GC_FM_WILD_CUSTOM] == 1 && started[GC_FM_HARD] == 1 && started[FMM_LOTTERY] == 1 && !started[GC_FM_FUSE_ALL]
        && !started[GC_FM_NO_PC] && !started[GC_FM_NO_COST_LIMIT], "A");
  open_with(NULL, true);
  press(BTN_MENU);
  CHECK(n_start == 2 && !started[GC_FM_WILD_CUSTOM] && !started[GC_FM_HARD] && !started[GC_FM_RANDOM_WILD], "START with nothing on");
  open_with(started, true);
  press(BTN_CANCEL);
  CHECK(n_back == 1 && n_start == 2, "B");

  /* a degree: Infinite Fusion's 25 to 500 in steps of 25, from 50; A does not leave it below or above */
  open_with(NULL, true);
  for (int i = 0; i < R_WILD_DEGREE; i++) press(BTN_DOWN);
  draw();
  CHECK(seen("How far a replacement's base stat total may differ. Higher is more random.@"), "%s", drawn);
  press(BTN_LEFT);
  draw();
  CHECK(seen("25@"), "%s", drawn);
  const int low = n_select;
  press(BTN_LEFT);
  CHECK(n_select == low, "nothing below 25");
  for (int i = 0; i < 19; i++) press(BTN_RIGHT);
  draw();
  CHECK(n_select == low + 19 && seen("500@"), "%s", drawn);
  press(BTN_RIGHT);
  CHECK(n_select == low + 19, "nothing above 500");
  press(BTN_ACTION);
  CHECK(started[GC_FM_WILD_DEGREE] == GC_FM_DEGREE_MAX, "%d", started[GC_FM_WILD_DEGREE]);

  /* the values come back, and a value that is none does not */
  uint8_t v[FMM_COUNT] = {0};
  v[GC_FM_FUSE_ALL] = 1;
  v[GC_FM_NO_REVIVING] = 7;
  v[GC_FM_WILD_DEGREE] = 4;
  v[GC_FM_RETIRED_1] = v[GC_FM_RETIRED_2] = 1;
  open_with(v, true);
  press(BTN_ACTION);
  CHECK(started[GC_FM_FUSE_ALL] == 1 && !started[GC_FM_NO_REVIVING] && started[GC_FM_WILD_DEGREE] == 4
        && !started[GC_FM_RETIRED_1] && !started[GC_FM_RETIRED_2], "kept and refused");

  /* the two new ones come back too, No Cost Limit only without Hard; turning Hard on takes it off for good */
  memset(v, 0, sizeof v);
  v[GC_FM_NO_PC] = v[GC_FM_NO_COST_LIMIT] = 1;
  open_with(v, true);
  press(BTN_ACTION);
  CHECK(started[GC_FM_NO_PC] == 1 && started[GC_FM_NO_COST_LIMIT] == 1 && !started[GC_FM_HARD], "No PC and No Cost Limit");
  v[GC_FM_HARD] = 1;
  open_with(v, true);
  press(BTN_ACTION);
  CHECK(started[GC_FM_NO_PC] == 1 && !started[GC_FM_NO_COST_LIMIT] && started[GC_FM_HARD] == 1, "Hard wins over a kept No Cost Limit");
  v[GC_FM_HARD] = 0;
  open_with(v, true);
  for (int i = 0; i < R_HARD; i++) press(BTN_DOWN);
  press(BTN_RIGHT);
  press(BTN_LEFT);
  press(BTN_ACTION);
  CHECK(!started[GC_FM_NO_COST_LIMIT] && !started[GC_FM_HARD], "Hard on and off again leaves No Cost Limit off");
  open_with(v, true);
  press(BTN_UP);
  draw();
  CHECK(seen("A spinning wheel draws your three starters, at any cost.@"), "%s", drawn);
  press(BTN_CANCEL);

  /* without the picture pack the two CUSTOM rows stay Off and say why */
  v[GC_FM_WILD_CUSTOM] = v[GC_FM_TRAINER_CUSTOM] = v[GC_FM_FUSE_ALL] = 1;
  v[GC_FM_NO_REVIVING] = 0;
  open_with(v, false);
  draw();
  CHECK(seen("Needs the Infinite Fusion pictures (ifusion.pak) on the SD card.@") && !seen("On@270,-214|") && !seen("On@270,-199|"), "%s", drawn);
  const int err = n_error;
  press(BTN_RIGHT);
  g_screen->touch(g_screen, 160, row_y[R_WILD_CUSTOM]);
  press(BTN_ACTION);
  CHECK(n_error == err + 2 && !started[GC_FM_WILD_CUSTOM] && !started[GC_FM_TRAINER_CUSTOM] && started[GC_FM_FUSE_ALL] == 1, "%d", n_error - err);

  /* a tap on a row steps it and back again (a degree goes round); taps on Start and on "B: back"; a tap outside is not the screen's */
  open_with(NULL, true);
  int hits = 0;
  for (float y = 0; y < 240; y += 1) hits += g_screen->touch(g_screen, 10, y);
  CHECK(!hits, "left of the window");
  g_screen->touch(g_screen, 160, row_y[R_FUSE]);
  g_screen->touch(g_screen, 160, row_y[R_REVIVING]);
  g_screen->touch(g_screen, 160, row_y[R_REVIVING]);
  for (int i = 0; i < 19; i++) g_screen->touch(g_screen, 160, row_y[R_WILD_DEGREE]);
  g_screen->touch(g_screen, 80, row_y[VIS]);
  CHECK(started[GC_FM_FUSE_ALL] == 1 && !started[GC_FM_NO_REVIVING] && !started[GC_FM_WILD_CUSTOM] && started[GC_FM_WILD_DEGREE] == 1, "taps: %d", started[GC_FM_WILD_DEGREE]);
  /* a tap on the last rows changes the row under it (scrolled two down: No PC is the sixth shown) */
  open_with(NULL, true);
  press(BTN_UP);
  g_screen->touch(g_screen, 160, row_y[VIS - 1]);
  g_screen->touch(g_screen, 160, row_y[VIS - 2]);
  g_screen->touch(g_screen, 160, row_y[VIS - 4]);
  press(BTN_ACTION);
  CHECK(started[FMM_LOTTERY] == 1 && started[GC_FM_NO_COST_LIMIT] == 1 && started[GC_FM_NO_PC] == 1 && !started[GC_FM_HARD] && !started[GC_FM_NO_REVIVING],
        "the last rows are No Cost Limit and the lottery");
  open_with(NULL, true);
  press(BTN_UP);
  g_screen->touch(g_screen, 160, row_y[VIS - 2]);
  g_screen->touch(g_screen, 160, row_y[VIS - 3]);
  const int tap_err = n_error;
  g_screen->touch(g_screen, 160, row_y[VIS - 2]);
  press(BTN_ACTION);
  CHECK(n_error == tap_err + 1 && started[GC_FM_HARD] == 1 && !started[GC_FM_NO_COST_LIMIT], "a tap on Difficulty turns the limit back on");
  open_with(NULL, true);
  const int backs = n_back;
  g_screen->touch(g_screen, 265, row_y[VIS]);
  CHECK(n_back == backs + 1, "a tap on B: back");

  /* Classic (Bizarre): the same screen with its own title and six rows, none about fusion or a trainer's team */
  static const int shared[6] = {GC_FM_RANDOM_WILD, GC_FM_WILD_DEGREE, GC_FM_WILD_LEGENDS, GC_FM_NO_REVIVING, GC_FM_HARD, FMM_LOTTERY};
  fmm_init(&model, NULL, false, true);
  CHECK(model.n == 6 && fmm_visible(&model) == 6, "six rows: %d", model.n);
  for (int i = 0; i < 6; i++) CHECK(fmm_mod(&model, i) == shared[i], "row %d is %d", i, fmm_mod(&model, i));
  memset(v, 0, sizeof v);
  v[GC_FM_FUSE_ALL] = v[GC_FM_WILD_CUSTOM] = v[GC_FM_TRAINER_CUSTOM] = v[GC_FM_RETIRED_1] = v[GC_FM_HARD] = v[GC_FM_NO_PC] = v[GC_FM_NO_COST_LIMIT] = 1;
  v[GC_FM_RETIRED_2] = 4;
  fmsel_args b = {.pictures = false, .bizarre = true, .on_start = on_start, .on_back = on_back};
  memcpy(b.values, v, sizeof b.values);
  fmsel_open(&b);
  draw();
  CHECK(seen("Bizarre Modifiers@") && !seen("Fusion") && !seen("Trainer") && !seen("Sprites") && seen("Randomize Wild@") && seen("Wild Randomness@")
        && seen("Wild Legendaries@") && seen("No Reviving@") && seen("Difficulty@") && seen("Hard@") && seen("Starter Lottery@")
        && seen("Wild Pok\xC3\xA9mon are replaced by random species.@"), "%s", drawn);
  press(BTN_ACTION);
  CHECK(started[GC_FM_HARD] == 1 && !started[GC_FM_FUSE_ALL] && !started[GC_FM_WILD_CUSTOM] && !started[GC_FM_TRAINER_CUSTOM]
        && !started[GC_FM_RETIRED_1] && !started[GC_FM_RETIRED_2] && !started[GC_FM_NO_PC] && !started[GC_FM_NO_COST_LIMIT], "nothing outside its rows is kept");
  fmsel_open(&b);
  press(BTN_UP);
  press(BTN_RIGHT);
  press(BTN_DOWN);
  press(BTN_RIGHT);
  press(BTN_ACTION);
  CHECK(started[FMM_LOTTERY] == 1 && started[GC_FM_RANDOM_WILD] == 1 && started[GC_FM_WILD_DEGREE] == GC_FM_DEGREE_DEFAULT, "six rows wrap");

  printf("%d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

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
static uint8_t started[GC_FM_MOD_COUNT];
static void on_start(const uint8_t v[GC_FM_MOD_COUNT], void* arg) { memcpy(started, v, sizeof started); n_start++; (void)arg; }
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

int main(void) {
  /* where the rows are, in the touch screen's own pixels */
  float row_y[GC_FM_MOD_COUNT + 2] = {0};
  int n_rows = 0, last = CHS_TAP_NONE;
  for (float y = 0; y < 240; y += 1) {
    const int row = chs_tap(GC_FM_MOD_COUNT, 60, y);
    if (row != last && row != CHS_TAP_NONE && n_rows < GC_FM_MOD_COUNT + 1) row_y[n_rows++] = y + 3;
    last = row;
  }
  CHECK(n_rows == GC_FM_MOD_COUNT + 1, "five rows and Start: %d", n_rows);
  open_with(NULL, true);
  draw();
  CHECK(n_push == 1 && seen("Fusion Modifiers@"), "the screen with its title");
  CHECK(seen("Wild Custom Sprites@") && seen("Trainer Custom Sprites@") && seen("Fuse Everything@") && seen("No Reviving@") && seen("Difficulty@")
        && seen("Off@") && seen("Normal@") && seen("Start@") && seen("B: back@"), "%s", drawn);
  CHECK(seen("Fused wild Pok\xC3\xA9mon only come in pairs that have an Infinite Fusion picture.@12,-39|"), "the first row's description: %s", drawn);
  /* the challenge screen's own places: a 240 wide window of 16 px lines, its bottom 8 px above the strip */
  CHECK(seen("[40 -184 240 128]|") && seen("[0 -48 320 48]|") && seen("Fusion Modifiers@58,-176|") && seen("Wild Custom Sprites@58,-160|")
        && seen("Start@58,-80|") && seen("B: back@270,-80|") && seen("cursor@52,-152|"), "%s", drawn);

  /* Up and Down wrap; Left and Right stop at the ends */
  press(BTN_UP);
  draw();
  CHECK(seen("Hard: trainers'") && seen("cursor@52,-88|"), "up from the first row is the last: %s", drawn);
  const int sel = n_select;
  press(BTN_LEFT);
  CHECK(n_select == sel, "Normal has nothing before it");
  press(BTN_RIGHT);
  draw();
  CHECK(n_select == sel + 1 && seen("Hard@270,-96|"), "%s", drawn);
  press(BTN_RIGHT);
  CHECK(n_select == sel + 1, "Hard has nothing after it");
  press(BTN_DOWN);
  press(BTN_RIGHT);
  draw();
  CHECK(seen("On@270,-160|"), "%s", drawn);

  /* A starts with the values, from any row; all off starts too */
  press(BTN_ACTION);
  CHECK(n_pop == 1 && n_start == 1 && started[GC_FM_WILD_CUSTOM] == 1 && started[GC_FM_HARD] == 1 && !started[GC_FM_FUSE_ALL], "A");
  open_with(NULL, true);
  press(BTN_MENU);
  CHECK(n_start == 2 && !started[GC_FM_WILD_CUSTOM] && !started[GC_FM_HARD], "START with nothing on");
  open_with(started, true);
  press(BTN_CANCEL);
  CHECK(n_back == 1 && n_start == 2, "B");

  /* the values come back, and a value that is none does not */
  uint8_t v[GC_FM_MOD_COUNT] = {0};
  v[GC_FM_FUSE_ALL] = 1;
  v[GC_FM_NO_REVIVING] = 7;
  open_with(v, true);
  press(BTN_ACTION);
  CHECK(started[GC_FM_FUSE_ALL] == 1 && !started[GC_FM_NO_REVIVING], "kept and refused");

  /* without the picture pack the two CUSTOM rows stay Off and say why */
  v[GC_FM_WILD_CUSTOM] = v[GC_FM_TRAINER_CUSTOM] = 1;
  v[GC_FM_NO_REVIVING] = 0;
  open_with(v, false);
  draw();
  CHECK(seen("Needs the Infinite Fusion pictures (ifusion.pak) on the SD card.@") && !seen("On@270,-160|") && !seen("On@270,-144|"), "%s", drawn);
  const int err = n_error;
  press(BTN_RIGHT);
  g_screen->touch(g_screen, 160, row_y[GC_FM_WILD_CUSTOM]);
  press(BTN_ACTION);
  CHECK(n_error == err + 2 && !started[GC_FM_WILD_CUSTOM] && !started[GC_FM_TRAINER_CUSTOM] && started[GC_FM_FUSE_ALL] == 1, "%d", n_error - err);

  /* a tap on a row steps it, and back again; taps on Start and on "B: back"; a tap outside is not the screen's */
  open_with(NULL, true);
  int hits = 0;
  for (float y = 0; y < 240; y += 1) hits += g_screen->touch(g_screen, 10, y);
  CHECK(!hits, "left of the window");
  g_screen->touch(g_screen, 160, row_y[GC_FM_FUSE_ALL]);
  g_screen->touch(g_screen, 160, row_y[GC_FM_HARD]);
  g_screen->touch(g_screen, 160, row_y[GC_FM_HARD]);
  g_screen->touch(g_screen, 80, row_y[GC_FM_MOD_COUNT]);
  CHECK(started[GC_FM_FUSE_ALL] == 1 && !started[GC_FM_HARD] && !started[GC_FM_WILD_CUSTOM], "taps");
  open_with(NULL, true);
  g_screen->touch(g_screen, 265, row_y[GC_FM_MOD_COUNT]);
  CHECK(n_back == 2, "a tap on B: back");

  printf("%d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

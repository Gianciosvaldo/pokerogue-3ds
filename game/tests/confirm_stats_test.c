/* confirm_stats_test: the Yes / No box (source/ui_widgets.c, upstream's ConfirmUiHandler) passes SELECT, the stat-changes button, on to the
 * screen under it, as upstream's info button works in Mode.CONFIRM ("Will you switch?" at a wild battle's start, the evolve and release
 * questions...); a plain option list does not, and every other button is the box's own.
 *
 *   make confirm_stats_test && build/confirm_stats_test */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui_widgets.h"

static int checks, failed;
#define CHECK(cond, ...)                               \
  do {                                                 \
    checks++;                                          \
    if (!(cond)) {                                     \
      failed++;                                        \
      if (failed < 40) {                               \
        printf("FAIL line %d: %s: ", __LINE__, #cond); \
        printf(__VA_ARGS__);                           \
        printf("\n");                                  \
      }                                                \
    }                                                  \
  } while (0)

/* ------------------------------------------------------------------ fakes */

const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, RR_RGBA(255, 255, 255, 255)};
rr_atlas* rr_atlas_load_key(const char* key) { (void)key; return NULL; }
void rr_atlas_free(rr_atlas* a) { (void)a; }
const rr_frame* rr_atlas_find(const rr_atlas* a, const char* name) { (void)a, (void)name; return NULL; }
const rr_frame* rr_atlas_frame(const rr_atlas* a, int i) { (void)a, (void)i; return NULL; }
int rr_atlas_count(const rr_atlas* a) { (void)a; return 0; }
int rr_atlas_pages(const rr_atlas* a) { (void)a; return 0; }
rr_tex* rr_atlas_page(const rr_atlas* a, int i) { (void)a, (void)i; return NULL; }
size_t rr_tex_bytes(const rr_tex* t) { (void)t; return 0; }
void rr_draw(const rr_frame* f, float x, float y, const rr_draw_opts* o) { (void)f, (void)x, (void)y, (void)o; }
void rr_rect(float x, float y, float w, float h, rr_color c) { (void)x, (void)y, (void)w, (void)h, (void)c; }
void rr_nineslice(const rr_frame* f, float x, float y, float w, float h, int border) { (void)f, (void)x, (void)y, (void)w, (void)h, (void)border; }

text_opts text_defaults(void) {
  text_opts o;
  memset(&o, 0, sizeof o);
  o.chars = -1;
  return o;
}
int text_utf8_len(const char* s) {
  int n = 0;
  for (; *s; s++) n += ((unsigned char)*s & 0xC0) != 0x80;
  return n;
}
float text_width(text_style st, const char* s, const text_opts* o) { (void)st, (void)o; return 6.0f * (float)text_utf8_len(s); }
float text_line_width(text_style st, int font_px, const char* s, int nbytes) { (void)st, (void)font_px; return 6.0f * (float)(nbytes < 0 ? text_utf8_len(s) : nbytes); }
static char g_drawn[512];
static char g_first[64]; /* the first row label "rN" drawn: the list's scroll */
static float g_ys[8];    /* every text drawn since n_txt was last set to 0: where, and what */
static char g_txt[8][48];
static int n_txt;
float text_draw(text_style st, float x, float y, const char* s, const text_opts* o) {
  (void)st, (void)x;
  if (n_txt < 8) {
    g_ys[n_txt] = y;
    snprintf(g_txt[n_txt++], sizeof g_txt[0], "%.40s", s);
  }
  /* the first o->chars characters of s */
  int n = o->chars < 0 ? text_utf8_len(s) : o->chars, bytes = 0;
  for (; s[bytes] && n > 0; bytes++)
    if (((unsigned char)s[bytes + 1] & 0xC0) != 0x80) n--;
  snprintf(g_drawn, sizeof g_drawn, "%.*s", bytes, s);
  if (!g_first[0] && s[0] == 'r') snprintf(g_first, sizeof g_first, "%.60s", g_drawn);
  return 0;
}
void text_wrap(text_style st, const char* s, const text_opts* o, char* out, int n) { (void)st, (void)o; snprintf(out, (size_t)n, "%s", s); }
const char* i18n_t(char* out, int n, const char* key, ...) { snprintf(out, (size_t)n, "[%s]", key); return out; }

static char g_sounds[8][24];
static int n_sounds, n_selects;
void ui_play_sound(const char* key) { if (n_sounds < 8) snprintf(g_sounds[n_sounds++], 24, "%s", key); }
void ui_play_select(void) { n_selects++; }
void ui_play_error(void) {}
bool ui_space(ui_space_id sp) { (void)sp; return true; }

static ui_screen* g_pushed;
static int n_pops;
void ui_push(ui_screen* s) { g_pushed = s; }
void ui_pop(void) { n_pops++; g_pushed = NULL; }
/* the screen under the box: it takes SELECT (the battle view's stat panels) and says so */
static int below_calls;
static ui_button below_last;
static bool below_takes = true;
bool ui_input_below(ui_button b) { below_calls++; below_last = b; return below_takes && b == BTN_STATS; }

/* a held button's auto-repeat (ui_input_repeating), set by the test */
static bool g_repeating;
bool ui_input_repeating(void) { return g_repeating; }

static int answer = -1, answers;
static void answered(int yes, void* arg) { (void)arg; answer = yes; answers++; }
static int picked = -1;
static void chose(int idx, void* arg) { (void)arg; picked = idx; }

static const ui_button ALL[] = {BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_ACTION, BTN_CANCEL, BTN_MENU, BTN_SUBMIT, BTN_STATS,
                                BTN_CYCLE_SHINY, BTN_CYCLE_FORM, BTN_CYCLE_GENDER, BTN_CYCLE_ABILITY, BTN_CYCLE_NATURE, BTN_CYCLE_TERA};

/* the first row the list on the stack shows */
static int first_row(void) {
  g_first[0] = 0;
  g_pushed->draw(g_pushed, RR_BOTTOM);
  return g_first[0] ? atoi(g_first + 1) : -1;
}

/* a menu rebuilt after each choice (the filter menus): the cursor goes back to the entry, and the scroll of the list before is kept where the entry is in view */
static void test_options_select(void) {
  static char many[17][16];
  static const char* rows[17];
  for (int i = 0; i < 17; i++) {
    snprintf(many[i], sizeof many[i], "r%d", i);
    rows[i] = many[i];
  }
  static const struct { int at, first; } STEPS[] = {{12, 3}, {8, 3}, {1, 1}, {16, 7}, {7, 7}, {0, 0}};
  ui_push_options(rows, 17, true, chose, NULL); /* a fresh list: scrolled to the top */
  for (size_t i = 0; i < sizeof STEPS / sizeof *STEPS; i++) {
    ui_push_options(rows, 17, true, chose, NULL);
    ui_options_select(STEPS[i].at);
    CHECK(first_row() == STEPS[i].first, "row %d: the list shows from %d, not %d", STEPS[i].at, first_row(), STEPS[i].first);
    picked = -1;
    g_pushed->input(g_pushed, BTN_ACTION);
    CHECK(picked == STEPS[i].at, "A picks row %d: %d", STEPS[i].at, picked);
  }
  /* after a long list scrolled down, a short one is not scrolled; an index outside changes nothing */
  ui_push_options(rows, 17, true, chose, NULL);
  ui_options_select(16);
  static const char* const two[] = {"r0", "r1"};
  ui_push_options(two, 2, true, chose, NULL);
  ui_options_select(1);
  picked = -1;
  CHECK(first_row() == 0, "two rows show from the first");
  g_pushed->input(g_pushed, BTN_ACTION);
  CHECK(picked == 1, "and the second is picked: %d", picked);
  static const int outside[] = {-1, 2, 99};
  for (size_t i = 0; i < sizeof outside / sizeof *outside; i++) {
    ui_push_options(two, 2, true, chose, NULL);
    ui_options_select(outside[i]);
    picked = -1;
    g_pushed->input(g_pushed, BTN_ACTION);
    CHECK(picked == 0, "index %d is not in the list: %d", outside[i], picked);
  }
}

/* the full-party question after a catch (ui_push_catch_room, upstream's addToPartyMenuConfig): Summary, Yes, No, over the same bottom edge as the Yes / No box,
 * the cursor on Summary, B the last row's (No), SELECT on to the screen under it as the Yes / No box's, a held A not an answer */
static void test_catch_room(void) {
  ui_push_confirm(answered, NULL);
  n_txt = 0;
  g_pushed->draw(g_pushed, RR_BOTTOM);
  CHECK(n_txt == 2, "the Yes / No box draws two rows (%d)", n_txt);
  const float yes_y = g_ys[0], no_y = g_ys[1];

  ui_push_catch_room(answered, NULL);
  n_txt = 0;
  g_pushed->draw(g_pushed, RR_BOTTOM);
  CHECK(n_txt == 3 && !strcmp(g_txt[0], "[partyUiHandler:summary]") && !strcmp(g_txt[1], "[menu:yes]") && !strcmp(g_txt[2], "[menu:no]"),
        "the rows are Summary, Yes, No (%d: %s, %s, %s)", n_txt, g_txt[0], g_txt[1], g_txt[2]);
  CHECK(g_ys[1] == yes_y && g_ys[2] == no_y && g_ys[0] == yes_y - 16, "Yes and No stand where the Yes / No box's do, Summary above them (%g %g %g, box %g %g)",
        g_ys[0], g_ys[1], g_ys[2], yes_y, no_y);

  /* A at once: the cursor opens on Summary */
  answer = -1; answers = 0; n_pops = 0;
  g_pushed->input(g_pushed, BTN_ACTION);
  CHECK(answers == 1 && answer == CATCH_ROOM_SUMMARY && n_pops == 1, "A on the first row is Summary (answer %d, %d pops)", answer, n_pops);
  answer = -1; answers = 0;
  ui_push_catch_room(answered, NULL);
  g_pushed->input(g_pushed, BTN_DOWN);
  g_pushed->input(g_pushed, BTN_ACTION);
  CHECK(answers == 1 && answer == CATCH_ROOM_YES, "the second row is Yes (answer %d)", answer);
  answer = -1; answers = 0;
  ui_push_catch_room(answered, NULL);
  g_pushed->input(g_pushed, BTN_DOWN);
  g_pushed->input(g_pushed, BTN_DOWN);
  g_pushed->input(g_pushed, BTN_ACTION);
  CHECK(answers == 1 && answer == CATCH_ROOM_NO, "the third row is No (answer %d)", answer);
  answer = -1; answers = 0;
  ui_push_catch_room(answered, NULL);
  g_pushed->input(g_pushed, BTN_CANCEL);
  CHECK(answers == 1 && answer == CATCH_ROOM_NO, "B is No, upstream's last option (answer %d)", answer);

  /* a tap on each row */
  for (int row = 0; row < 3; row++) {
    answer = -1; answers = 0;
    ui_push_catch_room(answered, NULL);
    CHECK(g_pushed->touch(g_pushed, 300, g_ys[row] + 4.0f + 240.0f), "a tap on row %d is taken", row);
    CHECK(answers == 1 && answer == (row == 0 ? CATCH_ROOM_SUMMARY : row == 1 ? CATCH_ROOM_YES : CATCH_ROOM_NO), "a tap on row %d answers %d", row, answer);
  }

  /* SELECT goes down, nothing else does */
  answer = -1; answers = 0; below_calls = 0; below_takes = true;
  ui_push_catch_room(answered, NULL);
  CHECK(g_pushed->input(g_pushed, BTN_STATS) && below_calls == 1 && below_last == BTN_STATS && answers == 0, "SELECT goes to the screen under it");

  /* the press that opened it, still held, is not an answer */
  g_repeating = true;
  g_pushed->input(g_pushed, BTN_ACTION);
  CHECK(answers == 0, "a repeat of A answers nothing");
  g_repeating = false;
  g_pushed->input(g_pushed, BTN_ACTION);
  CHECK(answers == 1 && answer == CATCH_ROOM_SUMMARY, "the fresh press does (answer %d)", answer);

  /* an option list after it keeps its own rows and does not pass SELECT */
  static const char* const labels[] = {"One", "Two"};
  ui_push_options(labels, 2, true, chose, NULL);
  below_calls = 0;
  g_pushed->input(g_pushed, BTN_STATS);
  CHECK(below_calls == 0, "an option list after the question keeps SELECT to itself");
}

int main(void) {
  /* a Yes / No box over a screen that takes SELECT */
  ui_push_confirm(answered, NULL);
  CHECK(g_pushed && g_pushed->input, "the box is on the stack");
  CHECK(g_pushed->input(g_pushed, BTN_STATS), "SELECT is taken: the screen under it did something");
  CHECK(below_calls == 1 && below_last == BTN_STATS, "it went down once, as SELECT (%d calls)", below_calls);
  CHECK(answers == 0 && n_pops == 0, "and the box stays: no answer, no pop");

  /* only SELECT goes down */
  for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
    if (ALL[i] == BTN_STATS) continue;
    int before = below_calls;
    g_pushed->input(g_pushed, ALL[i]);
    CHECK(below_calls == before, "button %d stays with the box", (int)ALL[i]);
    CHECK(answers == 0 || ALL[i] == BTN_ACTION || ALL[i] == BTN_CANCEL, "button %d answered", (int)ALL[i]);
    if (answers) { answers = 0; ui_push_confirm(answered, NULL); }
  }

  /* a screen under it that does not take SELECT: the box says it did not either, and nothing else happens */
  ui_push_confirm(answered, NULL);
  below_takes = false; below_calls = 0; answers = 0;
  CHECK(!g_pushed->input(g_pushed, BTN_STATS) && below_calls == 1 && answers == 0, "nothing under it takes SELECT");
  below_takes = true;

  /* the box still answers: A on Yes, B on No */
  answer = -1; answers = 0; ui_push_confirm(answered, NULL);
  g_pushed->input(g_pushed, BTN_ACTION);
  CHECK(answers == 1 && answer == 1, "A answers Yes (answer %d)", answer);
  answer = -1; answers = 0; ui_push_confirm(answered, NULL);
  g_pushed->input(g_pushed, BTN_CANCEL);
  CHECK(answers == 1 && answer == 0, "B answers No (answer %d)", answer);

  /* an option list that came after a box does not keep passing SELECT on */
  static const char* const labels[] = {"One", "Two"};
  ui_push_options(labels, 2, true, chose, NULL);
  below_calls = 0;
  g_pushed->input(g_pushed, BTN_STATS);
  CHECK(below_calls == 0, "an option list keeps SELECT to itself");
  g_pushed->input(g_pushed, BTN_ACTION);
  CHECK(picked == 0, "and still picks (%d)", picked);

  /* a held A: its auto-repeat arrives in the box that the first press opened, and is not an answer (the box opens on Yes) */
  answer = -1; answers = 0; n_pops = 0; ui_push_confirm(answered, NULL);
  g_repeating = true;
  CHECK(g_pushed->input(g_pushed, BTN_ACTION), "a repeat of A is taken (nothing under the box sees it)");
  CHECK(answers == 0 && n_pops == 0, "but it answers nothing (%d answers, %d pops)", answers, n_pops);
  g_pushed->input(g_pushed, BTN_DOWN);
  g_repeating = false;
  g_pushed->input(g_pushed, BTN_ACTION);
  CHECK(answers == 1 && answer == 0, "a repeated DOWN moved the cursor to No, and the next fresh A answers No (answer %d)", answer);
  ui_push_options(labels, 2, true, chose, NULL);
  picked = -1; g_repeating = true;
  g_pushed->input(g_pushed, BTN_ACTION);
  CHECK(picked == -1, "an option list ignores a repeat of A too");
  g_repeating = false;
  g_pushed->input(g_pushed, BTN_ACTION);
  CHECK(picked == 0, "and takes the fresh press (%d)", picked);

  test_options_select();
  test_catch_room();

  printf("confirm_stats_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

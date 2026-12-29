/* gamestats_screen_test: the Game Stats screen (source/gamestats_screen.c) on the host, over the real model and a fake drawing layer.
 *
 *   make gamestats_screen_test && build/gamestats_screen_test
 *
 * Checks: the header on the top screen; all 40 stats drawn at once, the first 20 on the top screen and the other 20 on the bottom one, each in two
 * columns of ten rows (slot 0 and 1 side by side), a label at the left of its row and its value at the right, in the row's own place; the windows (a
 * header and two columns on the top, two columns and the hint bar on the bottom) lie inside their screen, do not overlap, hold their rows, and reach the
 * foot of the screen (the old layout stopped at three quarters on the bottom and left the top empty); every other row has a lighter stripe; "???" for a
 * hidden stat that is 0 and its label from 1; values and play time as given; nothing scrolls (UP / DOWN / LEFT / RIGHT do nothing, silently); a tap on the
 * hint leaves and a tap on a row does not; B leaves once; the profile is untouched. Exit 1 on a failed check. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gamestats_model.h"
#include "gamestats_screen.h"
#include "ui.h"
#include "ui_text.h"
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

typedef struct {
  float x, y;
  int screen, style;
  float origin_x;
  char text[200];
} drawn_t;
#define DRAWN_MAX 512
static drawn_t g_drawn[DRAWN_MAX];
static int n_drawn, g_which;
static ui_screen* g_top;
static int n_select, n_exit;
static float g_now;

void ui_set(ui_screen* s) { g_top = s; }
void ui_play_select(void) { n_select++; }
void ui_play_error(void) {}
float ui_now(void) { return g_now; }
bool ui_space(ui_space_id sp) {
  const bool top = sp == UI_FIELD || sp == UI_FIELD_UI || sp == UI_TOP_CANVAS || sp == UI_TOP_CANVAS_UI || sp == UI_PHYS_TOP;
  return top == (g_which == 0);
}
const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, 0};
typedef struct {
  float x, y, w, h;
  int screen;
  unsigned alpha; /* rects only */
} box_t;
#define BOX_MAX 64
static box_t g_win[BOX_MAX], g_stripe[BOX_MAX];
static int n_win, n_stripe;
/* the stripes are the translucent rects; the opaque background (a whole screen) is not one */
void rr_rect(float x, float y, float w, float h, rr_color c) {
  const unsigned alpha = (unsigned)((uint32_t)c & 255u);
  if (alpha == 255 || n_stripe >= BOX_MAX) return;
  g_stripe[n_stripe++] = (box_t){x, y, w, h, g_which, alpha};
}
const rr_frame* img_frame(const char* key, const char* frame) {
  (void)key, (void)frame;
  return NULL;
}
void rr_draw(const rr_frame* f, float x, float y, const rr_draw_opts* o) { (void)f, (void)x, (void)y, (void)o; }
void ui_window(float x, float y, float w, float h, win_variant v) {
  (void)v;
  if (n_win < BOX_MAX) g_win[n_win++] = (box_t){x, y, w, h, g_which, 0};
}
text_opts text_defaults(void) {
  text_opts o;
  memset(&o, 0, sizeof o);
  o.chars = TEXT_ALL;
  return o;
}
float text_width(text_style st, const char* s, const text_opts* o) {
  (void)st, (void)o;
  return 6.0f * (float)strlen(s);
}
float hint_x(text_style st, float x0, const char* const* texts, int i) {
  float x = x0;
  for (int k = 0; k < i; k++) x += text_width(st, texts[k], NULL) + HINT_GAP;
  return x;
}
int hint_at(text_style st, float x0, const char* const* texts, int n, float x) {
  for (int i = 0; i < n; i++)
    if (x < hint_x(st, x0, texts, i + 1) - HINT_GAP / 2.0f) return i;
  return -1;
}
float text_draw(text_style st, float x, float y, const char* s, const text_opts* o) {
  if (n_drawn < DRAWN_MAX) {
    drawn_t* d = &g_drawn[n_drawn++];
    d->x = x;
    d->y = y;
    d->screen = g_which;
    d->style = (int)st;
    d->origin_x = o ? o->origin_x : 0.0f;
    snprintf(d->text, sizeof d->text, "%s", s);
  }
  return 6.0f * (float)strlen(s);
}
/* the locale: a key shows as itself, except the three the screen interpolates */
const char* i18n_t(char* out, int n, const char* key, ...) {
  if (!strcmp(key, "common:guest")) {
    snprintf(out, (size_t)n, "Guest");
  } else if (!strcmp(key, "gameStatsUiHandler:stats")) {
    va_list ap;
    va_start(ap, key);
    (void)va_arg(ap, const char*); /* "username" */
    const char* name = va_arg(ap, const char*);
    va_end(ap);
    snprintf(out, (size_t)n, "Stats for %s", name);
  } else {
    snprintf(out, (size_t)n, "%s", key);
  }
  return out;
}
const char* i18n_raw(const char* key) {
  if (!strcmp(key, "common:abrThousand")) return "k";
  if (!strcmp(key, "common:abrMillion")) return "M";
  if (!strcmp(key, "common:abrBillion")) return "B";
  return NULL;
}

/* ------------------------------------------------------------------ helpers */

static gc_system S, before;
static gsm_row model[GSM_COUNT];
static uint32_t play_now = 3661;
static uint32_t play_fn(void) { return play_now; }
static void exited(void* arg) { n_exit += *(int*)arg; }

/* the screen's geometry (physical px) as the design fixes it: two screens of 2 columns x 10 rows, 2 px round and between the windows */
#define TOP_W 400
#define BOT_W 320
#define SCREEN_H 240
#define MARGIN 2
#define ROWS 10
#define ROW_H 20
#define PAD 4
#define COL_WIN_H 208
#define PER_SCREEN 20

static void draw(int which) {
  g_which = which;
  g_top->draw(g_top, which ? RR_BOTTOM : RR_TOP);
}
/* both screens, nothing kept from an earlier draw */
static void draw_both(void) {
  n_drawn = n_win = n_stripe = 0;
  draw(0);
  draw(1);
}
static const drawn_t* find(int screen, const char* text) {
  for (int i = 0; i < n_drawn; i++)
    if (g_drawn[i].screen == screen && !strcmp(g_drawn[i].text, text)) return &g_drawn[i];
  return NULL;
}
static void press(ui_button b) { g_top->input(g_top, b); }

/* the label upstream shows for a model row (its key here, "???" when hidden) */
static const char* shown_label(int i) { return gsm_label_hidden(&model[i]) ? "???" : model[i].label_key; }

static float col_w(int screen) { return screen ? 157.0f : 197.0f; }
static float col_y(int screen) { return screen ? 2.0f : 28.0f; }
static float col_x(int screen, int col) { return (float)MARGIN + (float)col * (col_w(screen) + (float)MARGIN); }

static bool overlap(const box_t* a, const box_t* b) { return a->x < b->x + b->w && b->x < a->x + a->w && a->y < b->y + b->h && b->y < a->y + a->h; }

/* every stat is drawn at its place on the screen that holds it, a label at the row's left and a value at its right, and nothing else is written in the rows */
static void check_stats(void) {
  draw_both();
  for (int idx = 0; idx < GSM_COUNT; idx++) {
    const int screen = idx < PER_SCREEN ? 0 : 1, slot = idx % PER_SCREEN;
    const int col = slot & 1, row = slot >> 1;
    const float lx = col_x(screen, col) + 8.0f, vx = col_x(screen, col) + col_w(screen) - 8.0f;
    const float ly = col_y(screen) + (float)(PAD + row * ROW_H + 1);
    bool label_ok = false, value_ok = false;
    for (int i = 0; i < n_drawn; i++) {
      const drawn_t* d = &g_drawn[i];
      if (d->screen != screen || d->y != ly) continue;
      /* labels may repeat ("???"): the one at this slot's place */
      if (d->x == lx && d->origin_x == 0.0f && !strcmp(d->text, shown_label(idx))) label_ok = true;
      if (d->x == vx && d->origin_x == 1.0f && !strcmp(d->text, model[idx].value)) value_ok = true;
    }
    CHECK(label_ok, "stat %d: label %s at %.0f,%.0f on screen %d", idx, shown_label(idx), lx, ly, screen);
    CHECK(value_ok, "stat %d: value %s at %.0f,%.0f on screen %d", idx, model[idx].value, vx, ly, screen);
  }
  for (int screen = 0; screen < 2; screen++) {
    int in_rows = 0;
    for (int i = 0; i < n_drawn; i++)
      if (g_drawn[i].screen == screen && g_drawn[i].y >= col_y(screen) + PAD && g_drawn[i].y < col_y(screen) + PAD + ROWS * ROW_H) in_rows++;
    CHECK(in_rows == 2 * PER_SCREEN, "screen %d: %d texts in the stat rows, expected %d", screen, in_rows, 2 * PER_SCREEN);
  }
}

/* the windows: where they are, that they hold the rows, that they reach the foot of the screen, and that every other row has a stripe */
static void check_windows(void) {
  draw_both();
  int on[2] = {0, 0};
  float foot[2] = {0, 0}, right[2] = {0, 0};
  for (int i = 0; i < n_win; i++) {
    const box_t* w = &g_win[i];
    on[w->screen]++;
    const float sw = w->screen ? (float)BOT_W : (float)TOP_W;
    CHECK(w->x >= (float)MARGIN && w->y >= (float)MARGIN && w->x + w->w <= sw - (float)MARGIN && w->y + w->h <= (float)SCREEN_H - (float)MARGIN,
          "window %d (%.0f,%.0f %.0fx%.0f) inside screen %d", i, w->x, w->y, w->w, w->h, w->screen);
    if (w->y + w->h > foot[w->screen]) foot[w->screen] = w->y + w->h;
    if (w->x + w->w > right[w->screen]) right[w->screen] = w->x + w->w;
    for (int j = i + 1; j < n_win; j++)
      if (g_win[j].screen == w->screen) CHECK(!overlap(w, &g_win[j]), "windows %d and %d overlap", i, j);
  }
  CHECK(on[0] == 3, "the top screen has a header and two columns (%d windows)", on[0]);
  CHECK(on[1] == 3, "the bottom screen has two columns and the hint bar (%d windows)", on[1]);
  /* "the statistics occupy the whole screen": the windows reach the foot and the right edge on both screens */
  CHECK(foot[0] >= (float)SCREEN_H - 4.0f && foot[1] >= (float)SCREEN_H - 4.0f, "the windows reach the foot of the screens (%.0f, %.0f)", foot[0], foot[1]);
  CHECK(right[0] >= (float)TOP_W - 4.0f && right[1] >= (float)BOT_W - 4.0f, "and the right edge (%.0f, %.0f)", right[0], right[1]);
  /* the two columns of a screen: same size, side by side, each exactly the rows' height plus the frame */
  for (int screen = 0; screen < 2; screen++) {
    int cols = 0;
    for (int i = 0; i < n_win; i++) {
      const box_t* w = &g_win[i];
      if (w->screen != screen || w->h != (float)COL_WIN_H) continue;
      CHECK(w->y == col_y(screen) && w->w == col_w(screen), "screen %d column window at %.0f,%.0f %.0fx%.0f", screen, w->x, w->y, w->w, w->h);
      CHECK(w->x == col_x(screen, cols), "screen %d column %d starts at %.0f", screen, cols, w->x);
      cols++;
    }
    CHECK(cols == 2, "screen %d has two column windows (%d)", screen, cols);
    /* every text of a row lies inside a column window, and the rows run to the frame's inside edge */
    for (int i = 0; i < n_drawn; i++) {
      const drawn_t* d = &g_drawn[i];
      if (d->screen != screen || d->y < col_y(screen) + PAD || d->y >= col_y(screen) + PAD + ROWS * ROW_H) continue;
      bool in = false;
      for (int k = 0; k < n_win; k++)
        if (g_win[k].screen == screen && g_win[k].h == (float)COL_WIN_H && d->x >= g_win[k].x && d->x <= g_win[k].x + g_win[k].w && d->y >= g_win[k].y &&
            d->y + 16 <= g_win[k].y + g_win[k].h)
          in = true;
      CHECK(in, "text \"%s\" at %.0f,%.0f is inside a column window", d->text, d->x, d->y);
    }
  }
  /* the stripes: the odd rows of each column, inside the window's frame, one per odd row */
  CHECK(n_stripe == 2 * 2 * (ROWS / 2), "%d stripes, expected %d", n_stripe, 2 * 2 * (ROWS / 2));
  for (int i = 0; i < n_stripe; i++) {
    const box_t* t = &g_stripe[i];
    const float rel = t->y - col_y(t->screen) - (float)PAD;
    CHECK(rel >= 0 && (int)rel % ROW_H == 0 && ((int)rel / ROW_H) % 2 == 1, "stripe %d at y %.0f is an odd row", i, t->y);
    CHECK(t->h == (float)ROW_H && t->w == col_w(t->screen) - 8.0f, "stripe %d is a row wide inside the frame (%.0fx%.0f)", i, t->w, t->h);
  }
}

int main(void) {
  gc_system_init_defaults(&S);
  S.stats.total_battles = 123;
  S.stats.highest_damage = 456;
  S.gstats.highest_endless_wave = 0;   /* hidden at 0 */
  S.gstats.endless_sessions_played = 2; /* hidden, shown from 1 */
  S.gstats.highest_money = 1234567;
  before = S;
  int one = 1;
  const gamestats_args a = {&S, play_fn, exited, &one};
  gamestats_screen_open(&a);
  CHECK(g_top != NULL, "the screen is up");
  gsm_build(&S, play_now, NULL, model);

  draw_both();
  const drawn_t* head = find(0, "Stats for Guest");
  CHECK(head != NULL, "the header is on the top screen");
  CHECK(head && head->x == 8.0f && head->y == 6.0f, "at its place in the header window");
  CHECK(find(1, "Stats for Guest") == NULL, "and only there");
  CHECK(find(0, "00:01:01:01") != NULL, "the play time given (the first stat, on the top screen)");
  CHECK(find(0, "123") != NULL, "a value of the profile");
  CHECK(find(1, "1.235M") == NULL && find(0, "1.235M") != NULL, "abbreviated money, on the top screen with the first 20");
  /* row 12 is Endless Runs (2): its label; row 13 is the highest Endless wave (0): "???" */
  CHECK(strcmp(shown_label(12), "gameStatsUiHandler:endlessRuns") == 0, "a hidden stat shows its label once it is not 0");
  CHECK(strcmp(shown_label(13), "???") == 0, "and \"???\" while it is 0");
  CHECK(find(0, "gameStatsUiHandler:endlessRuns") != NULL && find(0, "???") != NULL, "both are drawn");
  CHECK(find(0, "B: back") == NULL && find(1, "B: back") != NULL, "the hint is on the bottom screen");

  check_stats();
  check_windows();

  /* nothing scrolls: the whole list is already there */
  const int sel = n_select;
  press(BTN_DOWN);
  press(BTN_UP);
  press(BTN_LEFT);
  press(BTN_RIGHT);
  CHECK(n_select == sel && n_exit == 0, "no key but B does anything, silently");
  check_stats();

  /* taps: the hint leaves; a row, the header and the gap round the windows do not */
  CHECK(!g_top->touch(g_top, 100, 24 + 140), "a tap on the columns does nothing");
  CHECK(!g_top->touch(g_top, 12, 100), "not even at the hint's x");
  CHECK(!g_top->touch(g_top, 100, 10), "a tap on the top of the bottom screen does nothing");
  CHECK(!g_top->touch(g_top, 200, 224), "nor one on the bar away from the hint");
  CHECK(n_exit == 0, "none of them left");

  CHECK(memcmp(&S, &before, sizeof S) == 0, "the screen changes nothing of the profile");
  press(BTN_CANCEL);
  CHECK(n_exit == 1, "B leaves");
  press(BTN_CANCEL);
  g_top->touch(g_top, 12, 224);
  CHECK(n_exit == 1, "and only once");

  /* the hint leaves too, and a profile's play time is used when no clock is given */
  S.gstats.play_time = 90061; /* 1 day 1 hour 1 minute 1 second */
  const gamestats_args b = {&S, NULL, exited, &one};
  gamestats_screen_open(&b);
  draw_both();
  CHECK(find(0, "01:01:01:01") != NULL, "the profile's own play time");
  CHECK(g_top->touch(g_top, 12, 224), "a tap on the hint");
  CHECK(n_exit == 2, "leaves");

  printf("gamestats_screen_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

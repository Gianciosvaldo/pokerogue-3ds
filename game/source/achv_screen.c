/* The custom Achievements list (see achv_screen.h). */
#include "achv_screen.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "cc/jojo.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

#define ROW_H 26
#define VISIBLE 7
#define LIST_Y 30
#define HINT_X 10
#define HINT_Y 224
#define BG RR_RGBA(0x10, 0x10, 0x18, 255)
#define TITLE_BAND RR_RGBA(0x28, 0x50, 0x70, 255)
#define GOLD RR_RGBA(0xe8, 0xe8, 0xa8, 255)

/* the top screen, in its own 400 x 240 pixels: a window for the picture (only an achievement that has one) and one for the words, or the words alone */
#define TOP_PAD 8
#define TOP_H 224
#define PIC_W 176
#define SPRITE_DELAY_MS 140.0f /* the selection has to rest this long before a picture is read from the SD card */

static const char* const HINTS[3] = {"B: back", "^/v: choose", "</>: page"};

#define MAX_ROWS (GC_ACHV_COUNT + GC_SECTION_COUNT)

/* The list is in gc_achv_order, a title row above the first achievement of each section: `sel` is a position in the order, `scroll` the first row shown,
 * a row is a position (>= 0) or a section's title (-1 - section). */
static struct {
  achv_args args;
  int sel, scroll;
  bool left;
  int n_rows;
  int16_t row_pos[MAX_ROWS];
  int16_t pos_row[GC_ACHV_COUNT];
  /* the picture of the selected achievement, when it has one: what is wanted, how long it has been wanted, what is loaded */
  char want[24];   /* the character's file name ("kira"), "" for none */
  bool want_battle; /* try "<name>_battle" first (D'Arby, Jobin) */
  float wait;
  char shown[24];   /* the name whose picture was last read (or tried), "" for none */
  char shown_key[64];
  bool shown_ok;
} A;

/* the file name of the character an achievement is about, in images/trainer/custom/, or NULL: the "Defeat X" and "Flawless X" of a challenger, and D'Arby's
 * and Jobin's own */
static const char* character_file(int id, bool* battle_first)
{
  *battle_first = false;
  if (id == GC_ACHV_DARBY || id == GC_ACHV_DARBY_REMATCH) {
    *battle_first = true;
    return "darby";
  }
  if (id == GC_ACHV_JOBIN || id == GC_ACHV_JOBIN_PUNISH) {
    *battle_first = true;
    return "jobin";
  }
  const int j = gc_achv_character(id);
  return j >= 0 && (unsigned)j < cc_jojo_count ? cc_jojo_chars[j].id : NULL;
}

static void want_picture(void)
{
  const char* f = character_file(gc_achv_order(A.sel), &A.want_battle);
  snprintf(A.want, sizeof A.want, "%s", f ? f : "");
  A.wait = 0;
}

static void select_to(int i)
{
  if (i < 0) i = 0;
  if (i >= GC_ACHV_COUNT) i = GC_ACHV_COUNT - 1;
  if (i == A.sel) return;
  A.sel = i;
  /* the title above the first achievement of a section comes into view with it */
  const int row = A.pos_row[i];
  const int top = row > 0 && A.row_pos[row - 1] < 0 ? row - 1 : row;
  if (top < A.scroll) A.scroll = top;
  if (row >= A.scroll + VISIBLE) A.scroll = row - VISIBLE + 1;
  want_picture();
  ui_play_select();
}

/* a page: seven rows on from the selected one, landing on the achievement at or after (or, going back, at or before) that row */
static void page(int dir)
{
  int row = A.pos_row[A.sel] + dir * VISIBLE;
  if (row < 0) row = 0;
  if (row >= A.n_rows) row = A.n_rows - 1;
  while (row > 0 && row < A.n_rows - 1 && A.row_pos[row] < 0) row += dir;
  if (A.row_pos[row] < 0) row += row == 0 ? 1 : -1; /* a title at either end: the achievement next to it */
  select_to(A.row_pos[row]);
}

static bool as_input(ui_screen* s, ui_button b)
{
  (void)s;
  if (A.left) return true;
  switch (b) {
    /* UP from the first goes round to the last, and DOWN from the last to the first (lorenzo, 2026-11-23) */
    case BTN_UP: select_to(A.sel == 0 ? GC_ACHV_COUNT - 1 : A.sel - 1); return true;
    case BTN_DOWN: select_to(A.sel == GC_ACHV_COUNT - 1 ? 0 : A.sel + 1); return true;
    case BTN_LEFT: page(-1); return true;
    case BTN_RIGHT: page(1); return true;
    case BTN_CANCEL:
      ui_play_select();
      A.left = true;
      if (A.args.on_exit) A.args.on_exit(A.args.arg);
      return true;
    default: return false;
  }
}

/* a tap on the bottom screen (physical px): the hint "B: back" leaves, a row points at it, a title does nothing */
static bool as_touch(ui_screen* s, float x, float y)
{
  if (A.left) return true;
  if (y >= HINT_Y - 8) return hint_at(TS_INSTRUCTIONS_TEXT, HINT_X, HINTS, 3, x) == 0 ? as_input(s, BTN_CANCEL) : false;
  for (int i = 0; i < VISIBLE && A.scroll + i < A.n_rows; i++) {
    const float top = LIST_Y + 4 + i * ROW_H;
    if (x < 4 || x >= 316 || y < top || y >= top + ROW_H) continue;
    if (A.row_pos[A.scroll + i] < 0) return false;
    select_to(A.row_pos[A.scroll + i]);
    return true;
  }
  return false;
}

static void drop_picture(void)
{
  if (A.shown_key[0]) img_drop(A.shown_key);
  A.shown_key[0] = 0;
  A.shown[0] = 0;
  A.shown_ok = false;
}

/* The picture is read once the selection has rested (a held button does not read one per achievement), and only the one of the selected character stays loaded. */
static void as_update(ui_screen* s, float dt)
{
  (void)s;
  if (A.left || !A.want[0] || !strcmp(A.want, A.shown)) return;
  A.wait += dt;
  if (A.wait < SPRITE_DELAY_MS) return;
  drop_picture();
  snprintf(A.shown, sizeof A.shown, "%s", A.want);
  char key[64];
  if (A.want_battle) {
    snprintf(key, sizeof key, "images/trainer/custom/%s_battle", A.want);
    if (img_has(key)) A.shown_ok = true;
  }
  if (!A.shown_ok) {
    snprintf(key, sizeof key, "images/trainer/custom/%s", A.want);
    A.shown_ok = img_has(key);
  }
  snprintf(A.shown_key, sizeof A.shown_key, "%s", key);
}

static void as_leave(ui_screen* s)
{
  (void)s;
  drop_picture();
}

/* "Done", "3/5" or "" for an achievement */
static void state_text(int id, char* out, int n)
{
  uint32_t have, need;
  if (gc_achv_unlocked(A.args.sys, id))
    snprintf(out, (size_t)n, "Done");
  else if (gc_achv_progress_of(A.args.sys, id, &have, &need))
    snprintf(out, (size_t)n, "%u/%u", (unsigned)have, (unsigned)need);
  else
    out[0] = 0;
}

static int unlocked_count(void)
{
  int c = 0;
  for (int i = 0; i < GC_ACHV_COUNT; i++) c += gc_achv_unlocked(A.args.sys, i);
  return c;
}

/* words in a column: wraps `s` to `w`, draws it at (x, y) and returns the y below it */
static float paragraph(text_style st, const char* s, float x, float y, float w, rr_color color)
{
  text_opts o = text_defaults();
  o.wrap_w = w;
  if (color) o.color = color;
  char wrapped[400];
  text_wrap(st, s, &o, wrapped, sizeof wrapped);
  text_draw(st, x, y, wrapped, &o);
  return y + text_height(st, wrapped, &o);
}

static void draw_picture(float cx)
{
  if (!A.shown_ok || strcmp(A.want, A.shown)) return;
  const int w = img_w(A.shown_key, NULL), h = img_h(A.shown_key, NULL);
  if (w <= 0 || h <= 0) return;
  /* a whole number of times its size when it fits (the sprites are pixel art), else as large as fits */
  float sc = fminf(2.0f, fminf((float)(PIC_W - 16) / (float)w, (float)(TOP_H - 16) / (float)h));
  if (sc >= 1.0f) sc = floorf(sc);
  rr_draw_opts o = RR_DEFAULT_OPTS;
  o.origin_x = 0.5f;
  o.origin_y = 1.0f;
  o.scale_x = o.scale_y = sc;
  img_draw_opts(A.shown_key, NULL, cx, (float)(TOP_PAD + TOP_H - 10), &o);
}

/* The top screen is the whole 400 x 240: the selected achievement in full, with the picture of its character beside the words when it has one. */
static void draw_top(void)
{
  if (!ui_space(UI_PHYS_TOP)) return;
  rr_rect(0, 0, 400, 240, BG);
  const int pos = A.sel, id = gc_achv_order(pos);
  const gc_achv_def* d = &gc_achv_defs[id];
  float tx = TOP_PAD, tw = 400 - 2 * TOP_PAD;
  bool battle;
  if (character_file(id, &battle)) {
    ui_window(TOP_PAD, TOP_PAD, PIC_W, TOP_H, WIN_NORMAL);
    draw_picture(TOP_PAD + PIC_W / 2.0f);
    tx = TOP_PAD + PIC_W + 8;
    tw = 400 - tx - TOP_PAD;
  }
  ui_window(tx, TOP_PAD, tw, TOP_H, WIN_NORMAL);
  const float x = tx + 12, w = tw - 24;
  const char* part = gc_achv_section_name(gc_achv_section(pos));
  if (part) {
    text_opts g = text_defaults();
    g.color = RR_RGBA(0xa8, 0xa8, 0xa8, 255);
    text_draw(TS_INSTRUCTIONS_TEXT, x, 18, part, &g);
  }
  float y = paragraph(TS_WINDOW, d->name, x, 36, w, 0) + 10;
  y = paragraph(TS_INSTRUCTIONS_TEXT, d->desc, x, y, w, 0) + 14;
  char t[160];
  snprintf(t, sizeof t, "Reward: %s", gc_achv_reward_name(d));
  y = paragraph(TS_INSTRUCTIONS_TEXT, t, x, y, w, 0) + 8;
  char st[48];
  state_text(id, st, sizeof st);
  const bool done = gc_achv_unlocked(A.args.sys, id);
  if (done)
    snprintf(t, sizeof t, "Done");
  else if (st[0])
    snprintf(t, sizeof t, "Progress: %s", st);
  else
    snprintf(t, sizeof t, "Not done yet");
  paragraph(TS_INSTRUCTIONS_TEXT, t, x, y, w, done ? GOLD : 0);
}

static void draw_row(int row, float y)
{
  if (A.row_pos[row] < 0) { /* a section's title */
    rr_rect(4, y - 2, 312, ROW_H - 2, TITLE_BAND);
    text_opts g = text_defaults();
    g.color = GOLD;
    text_draw(TS_WINDOW, 12, y + 5, gc_achv_section_name(-1 - A.row_pos[row]), &g);
    return;
  }
  const int pos = A.row_pos[row];
  const int id = gc_achv_order(pos);
  const bool sel = pos == A.sel, done = gc_achv_unlocked(A.args.sys, id);
  if (sel) {
    rr_rect(4, y - 2, 312, ROW_H - 2, RR_RGBA(255, 255, 255, 30));
    ui_cursor(11, y + 10);
  }
  const gc_achv_def* d = &gc_achv_defs[id];
  text_opts o = text_defaults();
  if (done) o.color = RR_RGBA(0x90, 0x90, 0x90, 255);
  text_draw(TS_WINDOW, 22, y - 1, d->name, &o);
  char t[96];
  snprintf(t, sizeof t, "%s", gc_achv_reward_name(d));
  text_opts r = text_defaults();
  r.color = RR_RGBA(0xa8, 0xa8, 0xa8, 255);
  text_draw(TS_INSTRUCTIONS_TEXT, 22, y + 11, t, &r);
  state_text(id, t, sizeof t);
  text_opts e = text_defaults();
  e.origin_x = 1.0f;
  if (done) e.color = GOLD;
  text_draw(TS_WINDOW, 308, y + 4, t, &e);
}

static void draw_bottom(void)
{
  char t[64];
  ui_window(1, 1, 318, 24, WIN_NORMAL);
  text_draw(TS_WINDOW, 10, 5, "Achievements", NULL);
  snprintf(t, sizeof t, "%d/%d", unlocked_count(), GC_ACHV_COUNT);
  text_opts o = text_defaults();
  o.origin_x = 1.0f;
  text_draw(TS_WINDOW, 310, 5, t, &o);
  ui_window(1, LIST_Y, 318, VISIBLE * ROW_H + 10, WIN_NORMAL);
  for (int i = 0; i < VISIBLE && A.scroll + i < A.n_rows; i++) draw_row(A.scroll + i, (float)(LIST_Y + 6 + i * ROW_H));
  for (int i = 0; i < 3; i++) text_draw(TS_INSTRUCTIONS_TEXT, hint_x(TS_INSTRUCTIONS_TEXT, HINT_X, HINTS, i), HINT_Y, HINTS[i], NULL);
}

static void as_draw(ui_screen* s, rr_screen which)
{
  (void)s;
  if (which == RR_TOP) {
    draw_top();
    return;
  }
  if (!ui_space(UI_PHYS_BOTTOM)) return;
  rr_rect(0, 0, 320, 240, BG);
  draw_bottom();
}

static ui_screen g_screen = {"achievements", UI_FADE, NULL, as_leave, NULL, as_input, as_update, as_draw, NULL, as_touch};

void achv_screen_open(const achv_args* a)
{
  memset(&A, 0, sizeof A);
  A.args = *a;
  /* the rows: a title before the first achievement of each section */
  int last = -1;
  for (int pos = 0; pos < GC_ACHV_COUNT; pos++) {
    const int sec = gc_achv_section(pos);
    if (sec != last && A.n_rows < MAX_ROWS) {
      A.row_pos[A.n_rows++] = (int16_t)(-1 - sec);
      last = sec;
    }
    if (A.n_rows < MAX_ROWS) {
      A.pos_row[pos] = (int16_t)A.n_rows;
      A.row_pos[A.n_rows++] = (int16_t)pos;
    }
  }
  want_picture();
  ui_set(&g_screen);
}

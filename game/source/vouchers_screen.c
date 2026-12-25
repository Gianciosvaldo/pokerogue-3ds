/* The Vouchers page (see vouchers_screen.h). */
#include "vouchers_screen.h"

#include <stdio.h>
#include <string.h>

#include "gc/vouchers.h"
#include "i18n.h"
#include "mui.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"
#include "voucher_text.h"

#define ROW_H 26
#define VISIBLE 7
#define LIST_Y 30
#define HINT_X 10
#define HINT_Y 224
#define BG RR_RGBA(0x00, 0x68, 0x60, 255) /* a list to browse: teal, as the Pokedex */
#define GOLD RR_RGBA(0xe8, 0xe8, 0xa8, 255)
#define TOP_PAD 8
#define TOP_H 224
#define TEXT_X 44.0f
#define TEXT_RIGHT 252.0f   /* the text is cut here, short of the state on the right */

static const char* const HINTS[3] = {"B: back", "^/v: choose", "</>: page"};

static struct {
  vouchers_args args;
  int sel, scroll;
  bool left;
} V;

static int count(void) { return gc_voucher_def_count; }

static int unlocked_count(void) {
  int n = 0;
  for (int i = 0; i < count(); i++) n += gc_voucher_unlocked(V.args.sys, &gc_voucher_defs[i]);
  return n;
}

static void select_to(int i) {
  if (i < 0) i = 0;
  if (i >= count()) i = count() - 1;
  if (i == V.sel) return;
  V.sel = i;
  if (i < V.scroll) V.scroll = i;
  if (i >= V.scroll + VISIBLE) V.scroll = i - VISIBLE + 1;
  ui_play_select();
}

static void page(int dir) {
  const int i = V.sel + dir * VISIBLE;
  select_to(i < 0 ? 0 : i >= count() ? count() - 1 : i);
}

static bool vs_input(ui_screen* s, ui_button b) {
  (void)s;
  if (V.left) return true;
  switch (b) {
    case BTN_UP: select_to(V.sel == 0 ? count() - 1 : V.sel - 1); return true;
    case BTN_DOWN: select_to(V.sel == count() - 1 ? 0 : V.sel + 1); return true;
    case BTN_LEFT: page(-1); return true;
    case BTN_RIGHT: page(1); return true;
    case BTN_CANCEL: {
      ui_play_select();
      V.left = true;
      const vouchers_args a = V.args;
      ui_pop();
      if (a.on_exit) a.on_exit(a.arg);
      return true;
    }
    default: return false;
  }
}

/* a tap on the bottom screen (physical px): the hint "B: back" leaves, a row points at it */
static bool vs_touch(ui_screen* s, float x, float y) {
  if (V.left) return true;
  if (y >= HINT_Y - 8) return hint_at(TS_INSTRUCTIONS_TEXT, HINT_X, HINTS, 3, x) == 0 ? vs_input(s, BTN_CANCEL) : false;
  for (int i = 0; i < VISIBLE && V.scroll + i < count(); i++) {
    const float top = LIST_Y + 4 + i * ROW_H;
    if (x < 4 || x >= 316 || y < top || y >= top + ROW_H) continue;
    select_to(V.scroll + i);
    return true;
  }
  return false;
}

static void vs_update(ui_screen* s, float dt) {
  (void)s;
  mui_tick(dt);   /* the icons are the menus layer's: its image clock runs while the page is up (menus/img_cache.c) */
}

/* the voucher's icon (a frame of the "items" atlas, 32 px) at `scale`; a locked one is a black shape */
static void draw_icon(int idx, float x, float y, float scale) {
  voucher_text t;
  if (!voucher_text_of(idx, &t)) return;
  rr_draw_opts io = RR_DEFAULT_OPTS;
  io.scale_x = io.scale_y = scale;
  if (!gc_voucher_unlocked(V.args.sys, &gc_voucher_defs[idx])) io.tint = RR_RGBA(0, 0, 0, 255);
  mui_image_ex("items", t.icon, x, y, &io);
}

/* `s` cut with ".." so that it is no wider than `w` in `style` (a UTF-8 character is not cut in the middle) */
static void fit(char* s, size_t cap, text_style style, float w) {
  if (text_width(style, s, NULL) <= w) return;
  size_t len = strlen(s);
  if (len > cap - 3) len = cap - 3;
  while (len > 1) {
    len--;
    while (len > 0 && ((unsigned char)s[len] & 0xC0) == 0x80) len--;
    char t[200];
    snprintf(t, sizeof t, "%.*s..", (int)len, s);
    if (text_width(style, t, NULL) <= w) {
      snprintf(s, cap, "%s", t);
      return;
    }
  }
}

static void draw_row(int idx, float y) {
  voucher_text t;
  if (!voucher_text_of(idx, &t)) return;
  const bool sel = idx == V.sel, done = gc_voucher_unlocked(V.args.sys, &gc_voucher_defs[idx]);
  if (sel) {
    rr_rect(4, y - 2, 312, ROW_H - 2, RR_RGBA(255, 255, 255, 30));
    ui_cursor(11, y + 10);
  }
  draw_icon(idx, 22, y + 2, 0.5f);
  fit(t.desc, sizeof t.desc, TS_WINDOW, TEXT_RIGHT - TEXT_X);
  text_opts o = text_defaults();
  if (done) o.color = RR_RGBA(0x90, 0x90, 0x90, 255);
  text_draw(TS_WINDOW, TEXT_X, y - 1, t.desc, &o);
  text_opts r = text_defaults();
  r.color = RR_RGBA(0xa8, 0xa8, 0xa8, 255);
  text_draw(TS_INSTRUCTIONS_TEXT, TEXT_X, y + 11, t.name, &r);
  if (done) {
    text_opts e = text_defaults();
    e.origin_x = 1.0f;
    e.color = GOLD;
    text_draw(TS_WINDOW, 308, y + 4, "Done", &e);
  }
}

static void draw_bottom(void) {
  char t[64];
  ui_window(1, 1, 318, 24, WIN_NORMAL);
  i18n_t(t, sizeof t, "voucher:vouchers", NULL);
  text_draw(TS_WINDOW, 10, 5, t, NULL);
  snprintf(t, sizeof t, "%d/%d", unlocked_count(), count());
  text_opts o = text_defaults();
  o.origin_x = 1.0f;
  text_draw(TS_WINDOW, 310, 5, t, &o);
  ui_window(1, LIST_Y, 318, VISIBLE * ROW_H + 10, WIN_NORMAL);
  for (int i = 0; i < VISIBLE && V.scroll + i < count(); i++) draw_row(V.scroll + i, (float)(LIST_Y + 6 + i * ROW_H));
  for (int i = 0; i < 3; i++) text_draw(TS_INSTRUCTIONS_TEXT, hint_x(TS_INSTRUCTIONS_TEXT, HINT_X, HINTS, i), HINT_Y, HINTS[i], NULL);
}

/* words in a column: wraps `s` to `w`, draws it at (x, y) and returns the y below it */
static float paragraph(text_style st, const char* s, float x, float y, float w, rr_color color) {
  text_opts o = text_defaults();
  o.wrap_w = w;
  if (color) o.color = color;
  char wrapped[400];
  text_wrap(st, s, &o, wrapped, sizeof wrapped);
  text_draw(st, x, y, wrapped, &o);
  return y + text_height(st, wrapped, &o);
}

/* the top screen (all of its 400 x 240): the highlighted voucher in a window, its icon at double size on the right, as upstream's list shows one:
 * the voucher's name, what it asks, and the state ("Locked" is upstream's own word, `voucher:locked`) */
static void draw_top(void) {
  if (!ui_space(UI_PHYS_TOP)) return;
  rr_rect(0, 0, 400, 240, BG);
  voucher_text t;
  if (!voucher_text_of(V.sel, &t)) return;
  const bool done = gc_voucher_unlocked(V.args.sys, &gc_voucher_defs[V.sel]);
  ui_window(TOP_PAD, TOP_PAD, 400 - 2 * TOP_PAD, TOP_H, WIN_NORMAL);
  const float x = TOP_PAD + 12, icon = 64.0f, w = 400 - 2 * TOP_PAD - 24 - icon - 8;
  draw_icon(V.sel, 400 - TOP_PAD - 12 - icon, 30, 2.0f);
  float y = paragraph(TS_WINDOW, t.name, x, 36, w, 0) + 10;
  y = paragraph(TS_INSTRUCTIONS_TEXT, t.desc, x, y, w, 0) + 14;
  char st[48];
  if (done) snprintf(st, sizeof st, "Done");
  else i18n_t(st, sizeof st, "voucher:locked", NULL);
  paragraph(TS_INSTRUCTIONS_TEXT, st, x, y, w, done ? GOLD : 0);
}

static void vs_draw(ui_screen* s, rr_screen which) {
  (void)s;
  if (which == RR_TOP) {
    draw_top();
    return;
  }
  if (!ui_space(UI_PHYS_BOTTOM)) return;
  rr_rect(0, 0, 320, 240, BG);
  draw_bottom();
}

static ui_screen g_screen = {"vouchers", 0, NULL, NULL, NULL, vs_input, vs_update, vs_draw, NULL, vs_touch};

void vouchers_screen_open(const vouchers_args* a) {
  memset(&V, 0, sizeof V);
  V.args = *a;
  ui_push(&g_screen);
}

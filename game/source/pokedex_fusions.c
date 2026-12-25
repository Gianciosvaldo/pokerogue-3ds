/* The Fusions screen of a species (see pokedex_fusions.h). */
#include "pokedex_fusions.h"

#include <stdio.h>
#include <string.h>

#include "fused_name.h"
#include "i18n.h"
#include "ifpak.h"
#include "menus.h"
#include "pokedex_assets.h"
#include "pokedex_model.h"
#include "scroll_bar.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

/* the grid (bottom screen), laid out as the Pokedex list's */
#define COLS 9
#define VIEW_ROWS 5
#define CELL 34
#define GRID_X 5
#define GRID_Y 32
#define LIST_X 1
#define LIST_Y 28
#define LIST_W 318
#define LIST_H (VIEW_ROWS * CELL + 8)
#define SCROLL_X 312
#define TAB_Y 6
#define TAB_W 76
#define TAB_H 20
#define TAB_X(i) (6 + (i) * (TAB_W + 4))
#define COUNT_RIGHT 314
#define COUNT_Y 11
#define HINT_X 10
#define HINT_Y 224
#define TOP_W 400
#define TOP_H 240
#define SPR_X 200
#define FEET_Y 158
#define SPR_MAX_H 140
#define SPR_DELAY_MS 200.0f
#define BG_COLOR RR_RGBA(0x00, 0x68, 0x60, 255)

static const char* const HINTS[3] = {"B: back", "L/R: head/body", "X: with sprite"};

static struct {
  uint16_t species;
  uint16_t all[PDX_MAX_SPECIES]; /* every species the Pokedex lists */
  int n_all;
  uint16_t ids[PDX_MAX_SPECIES]; /* the partners shown */
  int n;
  int with_art; /* how many partners have a picture, in the side shown */
  bool body;    /* the species is the second half */
  bool only_art;
  bool pack;
  int cursor, top; /* the partner under the cursor; the first row shown */
  menu_sprite sprite;
  int sprite_of; /* the partner the sprite was made for (-1: none) */
  int sprite_body;
  uint16_t wait_for; /* the partner the wait is for */
  bool sprite_ok;
  float wait, t0;
} S;

static uint16_t head_of(uint16_t partner) { return S.body ? partner : S.species; }
static uint16_t body_of(uint16_t partner) { return S.body ? S.species : partner; }
static bool has_art(uint16_t partner) { return S.pack && ifpak_has(head_of(partner), body_of(partner)); }
static uint16_t partner_at(int i) { return i >= 0 && i < S.n ? S.ids[i] : 0; }

static void follow(void) {
  const int row = S.cursor / COLS;
  if (row < S.top) S.top = row;
  if (row >= S.top + VIEW_ROWS) S.top = row - VIEW_ROWS + 1;
}

/* the partners again (a side or the filter changed), the cursor on the partner it was on where that is still shown */
static void rebuild(void) {
  const uint16_t was = partner_at(S.cursor);
  S.n = S.with_art = S.cursor = S.top = 0;
  for (int i = 0; i < S.n_all; i++) {
    const bool art = has_art(S.all[i]);
    S.with_art += art;
    if (S.only_art && !art) continue;
    if (S.all[i] == was) S.cursor = S.n;
    S.ids[S.n++] = S.all[i];
  }
  follow();
  S.sprite_of = -1;
  S.sprite_ok = false;
  menu_sprite_free(&S.sprite);
  S.wait = 0;
}

static void move(int to) {
  if (to < 0 || to >= S.n || to == S.cursor) return;
  S.cursor = to;
  follow();
  ui_play_select();
}

static bool input(ui_screen* s, ui_button b) {
  (void)s;
  const int rows = (S.n + COLS - 1) / COLS;
  switch (b) {
    case BTN_LEFT: move(S.cursor - 1); return true;
    case BTN_RIGHT: move(S.cursor + 1); return true;
    case BTN_UP: /* from the first row round to the last, as the Pokedex list does */
      move(S.cursor >= COLS ? S.cursor - COLS : (rows - 1) * COLS + S.cursor < S.n ? (rows - 1) * COLS + S.cursor : S.n - 1);
      return true;
    case BTN_DOWN:
      move(S.cursor / COLS == rows - 1 ? S.cursor % COLS : S.cursor + COLS < S.n ? S.cursor + COLS : S.n - 1);
      return true;
    case BTN_CYCLE_SHINY: /* R */
    case BTN_CYCLE_FORM:  /* L */
      S.body = !S.body;
      rebuild();
      ui_play_select();
      return true;
    case BTN_CYCLE_TERA: /* X */
      S.only_art = !S.only_art;
      rebuild();
      ui_play_select();
      return true;
    case BTN_CANCEL:
      ui_play_select();
      ui_pop();
      return true;
    default: return true;
  }
}

static bool touch(ui_screen* s, float x, float y) {
  if (y >= HINT_Y - 8) {
    const int h = hint_at(TS_INSTRUCTIONS_TEXT, HINT_X, HINTS, 3, x);
    return h == 0 ? input(s, BTN_CANCEL) : h == 1 ? input(s, BTN_CYCLE_SHINY) : h == 2 ? input(s, BTN_CYCLE_TERA) : false;
  }
  if (y >= TAB_Y && y < TAB_Y + TAB_H) {
    for (int i = 0; i < 2; i++)
      if (x >= TAB_X(i) && x < TAB_X(i) + TAB_W) return (int)S.body == i ? true : input(s, BTN_CYCLE_SHINY);
    return false;
  }
  const float gx = x - GRID_X, gy = y - GRID_Y;
  if (gx < 0 || gy < 0 || gx >= COLS * CELL || gy >= VIEW_ROWS * CELL) return false;
  const int i = (S.top + (int)(gy / CELL)) * COLS + (int)(gx / CELL);
  if (i >= S.n) return false;
  move(i);
  return true;
}

static void update(ui_screen* s, float dt) {
  (void)s;
  pxa_tick(dt);
  const uint16_t p = partner_at(S.cursor);
  if (!p || (S.sprite_of == p && S.sprite_body == S.body)) return;
  if (S.sprite_of >= 0) { /* another cell: the last one's picture goes, and the wait starts again */
    menu_sprite_free(&S.sprite);
    S.sprite_of = -1;
    S.sprite_ok = false;
    S.wait = 0;
  }
  if (S.wait_for != p) S.wait_for = p, S.wait = 0;
  S.wait += dt; /* a held direction button does not read a sprite per cell from the SD card */
  if (S.wait < SPR_DELAY_MS) return;
  menu_mon m;
  memset(&m, 0, sizeof m);
  m.species = head_of(p);
  m.fusion = true;
  m.fusion_species = body_of(p);
  S.sprite_ok = menu_sprite_load(&S.sprite, &m, false);
  S.sprite_of = p;
  S.sprite_body = S.body;
  S.t0 = ui_real_now();
}

static void leave(ui_screen* s) {
  (void)s;
  menu_sprite_free(&S.sprite);
  S.sprite_ok = false;
  S.sprite_of = -1;
}

static const char* name_of(uint16_t id) {
  const char* n = i18n_species_name(id);
  return n ? n : "";
}

static void draw_top(void) {
  rr_rect(0, 0, TOP_W, TOP_H, BG_COLOR);
  ui_window(8, 8, TOP_W - 16, TOP_H - 16, WIN_NORMAL);
  const uint16_t p = partner_at(S.cursor);
  text_opts c = text_defaults();
  c.origin_x = 0.5f;
  if (!p) {
    text_draw(TS_WINDOW, SPR_X, 112, S.pack ? "No fusion here has a sprite." : "No Infinite Fusion pack on the card.", &c);
    return;
  }
  ui_platform("plains", SPR_X, FEET_Y - 4);
  if (S.sprite_ok && S.sprite_of == p) menu_sprite_stand(&S.sprite, (uint32_t)(ui_real_now() - S.t0), SPR_X, FEET_Y, SPR_MAX_H, RR_RGBA(255, 255, 255, 255));
  char name[96], pair[200];
  fused_mon_name(name, sizeof name, head_of(p), body_of(p));
  snprintf(pair, sizeof pair, "%s + %s", name_of(head_of(p)), name_of(body_of(p)));
  text_draw(TS_SUMMARY, SPR_X, 172, name, &c);
  text_draw(TS_SUMMARY_GRAY, SPR_X, 194, pair, &c);
  const bool art = has_art(p);
  text_draw(art ? TS_SUMMARY_GOLD : TS_SUMMARY_GRAY, SPR_X, 16,
            art ? "Custom sprite" : S.pack && ifpak_has(body_of(p), head_of(p)) ? "Reverse sprite only" : "No custom sprite", &c);
}

static void draw_bottom(void) {
  rr_rect(0, 0, 320, 240, BG_COLOR);
  for (int i = 0; i < 2; i++) {
    ui_window(TAB_X(i), TAB_Y, TAB_W, TAB_H, WIN_NORMAL);
    text_opts o = text_defaults();
    o.origin_x = 0.5f;
    text_draw((int)S.body == i ? TS_SUMMARY_GOLD : TS_SHADOW_TEXT, TAB_X(i) + TAB_W / 2, TAB_Y + 2, i ? "As body" : "As head", &o);
  }
  char t[64];
  snprintf(t, sizeof t, "%d / %d with sprite", S.with_art, S.n_all);
  text_opts r = text_defaults();
  r.origin_x = 1.0f;
  text_draw(TS_INSTRUCTIONS_TEXT, COUNT_RIGHT, COUNT_Y, t, &r);
  ui_window(LIST_X, LIST_Y, LIST_W, LIST_H, WIN_NORMAL);
  for (int i = S.top * COLS; i < (S.top + VIEW_ROWS) * COLS && i < S.n; i++) {
    const float x = (float)(GRID_X + (i % COLS) * CELL), y = (float)(GRID_Y + (i / COLS - S.top) * CELL);
    pxa_icon(S.ids[i], x + 1, y + 1, 1.0f, has_art(S.ids[i]) ? RR_RGBA(255, 255, 255, 255) : RR_RGBA(0x50, 0x50, 0x50, 255));
  }
  if (S.n) {
    const float x = (float)(GRID_X + (S.cursor % COLS) * CELL), y = (float)(GRID_Y + (S.cursor / COLS - S.top) * CELL);
    const rr_color w = RR_RGBA(255, 255, 255, 255);
    rr_rect(x, y, CELL, 2, w);
    rr_rect(x, y + CELL - 2, CELL, 2, w);
    rr_rect(x, y, 2, CELL, w);
    rr_rect(x + CELL - 2, y, 2, CELL, w);
  }
  scroll_bar_draw(SCROLL_X, GRID_Y, VIEW_ROWS * CELL, (float)S.top, VIEW_ROWS, (S.n + COLS - 1) / COLS);
  for (int i = 0; i < 3; i++)
    text_draw(TS_INSTRUCTIONS_TEXT, hint_x(TS_INSTRUCTIONS_TEXT, HINT_X, HINTS, i), HINT_Y, i == 2 && S.only_art ? "X: show all" : HINTS[i], NULL);
}

static void draw(ui_screen* s, rr_screen which) {
  (void)s;
  if (which == RR_TOP) {
    if (ui_space(UI_PHYS_TOP)) draw_top();
    return;
  }
  if (ui_space(UI_PHYS_BOTTOM)) draw_bottom();
}

static ui_screen g_screen = {"pokedex-fusions", UI_FADE, NULL, leave, NULL, input, update, draw, NULL, touch};

void pokedex_fusions_open(const gc_system* sys, uint16_t species) {
  static pdx_state list; /* only for its species numbers */
  memset(&S, 0, sizeof S);
  S.species = species;
  pdx_open(&list, sys);
  S.n_all = list.n;
  memcpy(S.all, list.ids, sizeof list.ids[0] * (size_t)list.n);
  S.pack = ifpak_open_default();
  S.sprite_of = -1;
  rebuild();
  ui_push(&g_screen);
}

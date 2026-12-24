/* The Pokedex list screen (see pokedex_screen.h). The bottom screen is the list alone, as wide as the screen: nine columns of icons at their own size and
 * five of the model's nine rows at a time (the model moves and scrolls as upstream's does; this screen shows the part of its page the cursor is on); the top
 * screen shows the species under the cursor in big, with its name, number and types. */
#include "pokedex_screen.h"

#include <stdio.h>
#include <string.h>

#include "i18n.h"
#include "pokedex_assets.h"
#include "pokedex_filter_menu.h"
#include "pokedex_model.h"
#include "pokedexpage_screen.h"
#include "radar_assets.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

/* the list (physical bottom-screen px): a window across the screen, nine columns of cells that hold an icon at its own 32 px, VIEW_ROWS rows of them */
#define CELL 34
#define GRID_X 5
#define GRID_Y 32
#define VIEW_ROWS 5 /* of the model's PDX_ROWS (9): the screen follows the cursor's row */
#define LIST_X 1
#define LIST_Y 28
#define LIST_W 318
#define LIST_H (VIEW_ROWS * CELL + 8)
#define ICON_SCALE 1.0f
#define ICON_PAD ((CELL - 32) / 2) /* the icon frame is 32 px, centred in its cell */
#define HINT_X 10
#define HINT_Y 224
#define SCROLL_X 312 /* GRID_X + 9 * CELL + 1 */
#define SCROLL_Y GRID_Y
#define SCROLL_W 4
#define SCROLL_H (VIEW_ROWS * CELL)

/* the filter button and the counts, in the band above the list */
#define FILTER_X 6
#define FILTER_Y 7
#define FILTER_W 80
#define FILTER_H 16
#define COUNTS_RIGHT 314
#define COUNTS_Y 11
#define DIAG_Y 212 /* the image-failure line, in the band below the list */

/* the top screen (physical px): the sprite's window on the left, what is known of the species on the right */
#define TOP_W 400
#define TOP_H 240
#define SPR_X 100
#define SPR_Y 100
#define SPR_MAX_H 140
#define SPR_DELAY_MS 140.0f /* the cursor has to rest this long before a sprite is read from the SD card */

#define BG_COLOR RR_RGBA(0x00, 0x68, 0x60, 255)

static const char* const HINTS[4] = {"B: back", "D-pad: move", "START: filter", "A: open"};
#define N_HINTS 4

static struct {
  pokedex_args args;
  pdx_state L;
  pdf_filter F; /* what the menu changes */
  bool left;
  int view_row; /* the model's row at the top of the rows shown */
  int dex_total, dex_caught, dex_seen; /* over every species the dex lists, whatever the filter */
  uint16_t want;                       /* the species the cursor is on (0: none) and the one the sprite belongs to */
  uint16_t sprite_species;
  bool sprite_ok;
  float sprite_wait, sprite_t0;
} S;

static const char* name_of(uint16_t id) {
  const char* n = i18n_species_name(id);
  return n ? n : "";
}

static uint16_t current_species(void) { return pdx_cell_visible(&S.L, S.L.cursor) ? S.L.cell_species[S.L.cursor] : 0; }

/* the filter changed: the list again, the cursor on its first species */
static void filter_changed(void* arg) {
  (void)arg;
  pdx_apply_filter(&S.L, &S.F);
  S.L.cursor = 0;
}

static void open_filter(void) {
  const pfm_args a = {&S.F, filter_changed, NULL};
  pfm_open(&a);
}

/* the rows shown follow the cursor: the first row shown moves only when the cursor's row would leave the window (a row is 0..PDX_ROWS - 1, so the first
 * one shown stays within 0..PDX_ROWS - VIEW_ROWS without a clamp) */
static void follow_cursor(void) {
  const int row = S.L.cursor / PDX_COLS;
  if (row < S.view_row) S.view_row = row;
  if (row >= S.view_row + VIEW_ROWS) S.view_row = row - VIEW_ROWS + 1;
}
/* A: the species page over the list, which is left as it was */
static void page_closed(void* arg) {
  (void)arg;
  ui_pop();
}

static bool open_page(void) {
  const uint16_t sp = current_species();
  if (!sp) return false; /* an empty cell (the filter left no species) */
  ui_play_select();
  const pokedexpage_args a = {S.args.sys, sp, NULL, page_closed, S.args.arg, S.args.buy, S.args.save, S.L.ids, S.L.n};
  pokedexpage_screen_open(&a);
  return true;
}

static float cell_x(int i) { return (float)(GRID_X + (i % PDX_COLS) * CELL); }
static float cell_y(int i) { return (float)(GRID_Y + (i / PDX_COLS - S.view_row) * CELL); }

static bool pd_input(ui_screen* s, ui_button b) {
  (void)s;
  if (S.left) return true;
  switch (b) {
    case BTN_UP:
      /* UP from the first row goes round to the last (lorenzo, 2026-11-23); upstream's filter bar is on START and the Filter button instead */
      if (S.L.scroll == 0 && S.L.cursor < PDX_COLS) {
        if (pdx_wrap_up(&S.L)) ui_play_select();
        return true;
      }
      /* fall through */
    case BTN_DOWN:
    case BTN_LEFT:
    case BTN_RIGHT: {
      pdx_mode mode = PDX_GRID;
      /* a press that enters upstream's filter text changes nothing here (not ported yet) */
      const bool moved = pdx_input(&S.L, (pdx_button)(b - BTN_UP), &mode);
      if (mode == PDX_FILTER_BAR) {
        ui_play_select();
        open_filter();
      } else if (moved && mode == PDX_GRID) ui_play_select();
      return true;
    }
    case BTN_ACTION: return open_page();
    case BTN_MENU:
      ui_play_select();
      open_filter();
      return true;
    case BTN_CANCEL:
      ui_play_select();
      S.left = true;
      if (S.args.on_exit) S.args.on_exit(S.args.arg);
      return true;
    default: return false;
  }
}

/* a tap on the bottom screen (physical px): a hint that names a button presses it, the Filter button opens the menu, an icon moves the cursor onto it and a
 * tap on the icon under the cursor opens its page */
static bool pd_touch(ui_screen* s, float x, float y) {
  (void)s;
  if (S.left) return true;
  if (y >= HINT_Y - 8) {
    const int h = hint_at(TS_INSTRUCTIONS_TEXT, HINT_X, HINTS, N_HINTS, x);
    return h == 0 ? pd_input(s, BTN_CANCEL) : h == 2 ? pd_input(s, BTN_MENU) : h == 3 ? pd_input(s, BTN_ACTION) : false; /* "D-pad: move" is only said */
  }
  if (x >= FILTER_X && x < FILTER_X + FILTER_W && y >= FILTER_Y && y < FILTER_Y + FILTER_H) {
    ui_play_select();
    open_filter();
    return true;
  }
  follow_cursor();
  const float gx = x - (float)GRID_X, gy = y - (float)GRID_Y;
  if (gx < 0 || gy < 0) return false;
  const int col = (int)(gx / CELL), row = S.view_row + (int)(gy / CELL);
  if (col >= PDX_COLS || row >= S.view_row + VIEW_ROWS) return false;
  if (row * PDX_COLS + col == S.L.cursor) return open_page();
  if (!pdx_select_cell(&S.L, row * PDX_COLS + col)) return false;
  ui_play_select();
  return true;
}

static void pd_update(ui_screen* s, float dt) {
  (void)s;
  pxa_tick(dt);
  if (S.left) return;
  const uint16_t sp = current_species();
  if (sp != S.want) {
    S.want = sp;
    S.sprite_wait = 0;
  }
  if (!sp || S.sprite_species == sp) return; /* none, or loaded (or tried and missing) already */
  /* the big sprite is read from the SD card once the cursor has rested: a held direction button does not load one per species */
  S.sprite_wait += dt;
  if (S.sprite_wait < SPR_DELAY_MS) return;
  S.sprite_ok = ra_sprite_load(sp, 0, 0, false); /* the base form, like the icon */
  S.sprite_species = sp;
  S.sprite_t0 = ui_now();
  S.sprite_wait = 0;
}

static void pd_leave(ui_screen* s) {
  (void)s;
  ra_sprite_free();
  S.sprite_ok = false;
  S.sprite_species = 0;
}

static void draw_scroll_bar(void) {
  /* upstream's ScrollBar: shown only when there are more rows than fit; the handle is the share of the rows on screen */
  const int total_rows = (S.L.n + PDX_COLS - 1) / PDX_COLS;
  if (total_rows <= VIEW_ROWS) return;
  const rr_frame* f = img_frame("images/ui/scroll_bar", NULL);
  if (f) rr_nineslice(f, SCROLL_X, SCROLL_Y, SCROLL_W, SCROLL_H, 2);
  else rr_rect(SCROLL_X, SCROLL_Y, SCROLL_W, SCROLL_H, RR_RGBA(0x30, 0x30, 0x30, 255));
  const float bottom_h = 2.0f;
  const float body_h = ((float)SCROLL_H - 1.0f - bottom_h) * VIEW_ROWS / (float)total_rows;
  const float y = 1.0f + (((float)SCROLL_H - 1.0f - bottom_h) / (float)total_rows) * (float)(S.L.scroll + S.view_row);
  rr_rect(SCROLL_X + 1, SCROLL_Y + y, SCROLL_W - 2, body_h, RR_RGBA(0xaa, 0xaa, 0xaa, 255));
  rr_rect(SCROLL_X + 1, SCROLL_Y + y + body_h, SCROLL_W - 2, bottom_h, RR_RGBA(0x70, 0x70, 0x70, 255));
}

/* the list: a window across the screen, the icons of the rows shown (tinted by what is known of the species; the one under the cursor, when its line is
 * caught, bobs between 0 and -2 every 200 ms like upstream's PokemonIconAnimHelper, ACTIVE) and the cursor round its cell */
static void draw_list(void) {
  ui_window(LIST_X, LIST_Y, LIST_W, LIST_H, WIN_NORMAL);
  if (S.L.n == 0) text_draw(TS_WINDOW, GRID_X + 6, GRID_Y + 40, "No species fit the filter.", NULL);
  follow_cursor();
  const int bob = ((int)(ui_now() / 200.0f)) & 1;
  const uint16_t cur_species = S.L.cell_species[S.L.cursor];
  const bool cur_caught = pdx_cell_visible(&S.L, S.L.cursor) && S.args.sys->dex[pdx_starter_of(cur_species)].caught_attr != 0;
  for (int i = S.view_row * PDX_COLS; i < (S.view_row + VIEW_ROWS) * PDX_COLS && i < PDX_CELLS; i++) {
    if (!pdx_cell_visible(&S.L, i)) continue;
    const char t = pdx_cell_tint(&S.L, i);
    const rr_color tint = t == 'c' ? RR_RGBA(255, 255, 255, 255) : t == 'g' ? RR_RGBA(0x80, 0x80, 0x80, 255) : RR_RGBA(0, 0, 0, 255);
    pxa_icon(S.L.cell_species[i], cell_x(i) + ICON_PAD, cell_y(i) + ICON_PAD - (i == S.L.cursor && cur_caught && bob ? 2 : 0), ICON_SCALE, tint);
  }
  if (pdx_cell_visible(&S.L, S.L.cursor)) {
    const float cx = cell_x(S.L.cursor), cy = cell_y(S.L.cursor);
    const rr_color c = RR_RGBA(255, 255, 255, 255);
    rr_rect(cx, cy, CELL, 2, c);
    rr_rect(cx, cy + CELL - 2, CELL, 2, c);
    rr_rect(cx, cy, 2, CELL, c);
    rr_rect(cx + CELL - 2, cy, 2, CELL, c);
  }
  draw_scroll_bar();
}

static void draw_bottom(void) {
  rr_rect(0, 0, 320, 240, BG_COLOR); /* the whole screen: no black band */
  /* the band above the list: the filter button and how much of the dex is known */
  {
    char label[24], counts[64];
    ui_window(FILTER_X, FILTER_Y, FILTER_W, FILTER_H, WIN_NORMAL);
    text_draw(TS_WINDOW, FILTER_X + 6, FILTER_Y + 2, pfm_button_label(&S.F, label, sizeof label), NULL);
    snprintf(counts, sizeof counts, "Caught %d / %d   Seen %d", S.dex_caught, S.dex_total, S.dex_seen);
    text_opts o = text_defaults();
    o.origin_x = 1.0f;
    text_draw(TS_INSTRUCTIONS_TEXT, COUNTS_RIGHT, COUNTS_Y, counts, &o);
  }
  draw_list();
  /* the band below it: a failed image load in small print, then the buttons */
  {
    char diag[96];
    if (pxa_image_failure(diag, sizeof diag)) {
      text_opts o = text_defaults();
      o.color = RR_RGBA(0xe8, 0xe8, 0xa8, 255);
      text_draw(TS_INSTRUCTIONS_TEXT, HINT_X, DIAG_Y, diag, &o);
    }
  }
  for (int i = 0; i < N_HINTS; i++) text_draw(TS_INSTRUCTIONS_TEXT, hint_x(TS_INSTRUCTIONS_TEXT, HINT_X, HINTS, i), HINT_Y, HINTS[i], NULL);
}

/* The top screen: the species under the cursor, the sprite and the words at the screen's own sizes. A species not seen is a black shape and "???". */
static void draw_top(void) {
  rr_rect(0, 0, TOP_W, TOP_H, BG_COLOR);
  const uint16_t sp = current_species();
  ui_window(8, 8, 184, 224, WIN_NORMAL);
  ui_window(200, 8, 192, 224, WIN_NORMAL);
  if (!sp) {
    text_draw(TS_WINDOW, 216, 20, "Nothing here.", NULL);
    return;
  }
  pdx_panel p;
  pdx_panel_of(&S.L, &p);
  const char tc = pdx_cell_tint(&S.L, S.L.cursor);
  const rr_color tint = tc == 'c' ? RR_RGBA(255, 255, 255, 255) : tc == 'g' ? RR_RGBA(0x80, 0x80, 0x80, 255) : RR_RGBA(0, 0, 0, 255);
  if (!(S.sprite_ok && S.sprite_species == sp && ra_sprite_draw_tinted(SPR_X, SPR_Y, (uint32_t)(ui_now() - S.sprite_t0), SPR_MAX_H, tint)))
    ra_icon(sp, 0, 0, false, SPR_X, SPR_Y, 2.0f, tint); /* the icon at twice its size while the sprite is not there (or has none) */

  text_opts c = text_defaults();
  c.origin_x = 0.5f;
  char number[64], dex[8];
  snprintf(dex, sizeof dex, "%04d", p.dex_number);
  i18n_t(number, sizeof number, "pokedexUiHandler:pokemonNumber", "dexNo", dex, NULL);
  const char* name = p.name_shown ? i18n_species_name(p.species) : "???";
  text_draw(TS_SUMMARY, SPR_X, 176, name ? name : "???", &c);
  text_draw(TS_SUMMARY_GRAY, SPR_X, 200, number, &c);

  /* the right window: how well the species is known, its types, how far the whole dex is */
  text_draw(tc == 'c' ? TS_SUMMARY_GOLD : TS_SUMMARY_GRAY, 214, 22, tc == 'c' ? "Caught" : tc == 'g' ? "Seen" : "Not seen yet", NULL);
  if (p.type1 >= 0) {
    text_draw(TS_SUMMARY_GRAY, 214, 58, "Type", NULL);
    pxa_type(p.type1, 214, 82);
    if (p.type2 >= 0) pxa_type(p.type2, 214 + 40, 82);
  }
  char t[64];
  snprintf(t, sizeof t, "Caught %d / %d", S.dex_caught, S.dex_total);
  text_draw(TS_WINDOW, 214, 150, t, NULL);
  snprintf(t, sizeof t, "Seen %d / %d", S.dex_seen, S.dex_total);
  text_draw(TS_WINDOW, 214, 176, t, NULL);
}

static void pd_draw(ui_screen* s, rr_screen which) {
  (void)s;
  if (which == RR_TOP) {
    if (ui_space(UI_PHYS_TOP)) draw_top();
    return;
  }
  if (!ui_space(UI_PHYS_BOTTOM)) return;
  draw_bottom();
}

static ui_screen g_screen = {"pokedex", UI_FADE, NULL, pd_leave, NULL, pd_input, pd_update, pd_draw, NULL, pd_touch};

void pokedex_screen_open(const pokedex_args* a) {
  memset(&S, 0, sizeof S);
  S.args = *a;
  pdx_open(&S.L, a->sys);
  S.L.name = name_of;
  S.L.pokerus = a->pokerus;
  pdf_reset(&S.F);
  /* how much of the dex is known, over every species it lists (the list's own count changes with the filter, these do not) */
  S.dex_total = S.L.n;
  for (int i = 0; i < S.L.n; i++) {
    S.dex_caught += pdx_caught_attr(a->sys, S.L.ids[i]) != 0;
    S.dex_seen += pdx_is_seen(a->sys, S.L.ids[i]);
  }
  ui_set(&g_screen);
}

/* The Pokedex list screen (see pokedex_screen.h). The grid's geometry is upstream's (a 320 x 180 canvas, centred on the bottom screen); the rest of the
 * 320 x 240 is the screen's own colour, and the top screen shows the species under the cursor in big. */
#include "pokedex_screen.h"

#include <stdio.h>
#include <string.h>

#include "i18n.h"
#include "pokedex_assets.h"
#include "pokedex_filter_menu.h"
#include "pokedex_model.h"
#include "radar_assets.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

#define CANVAS_W 320
#define CANVAS_H 180
#define CANVAS_Y 30 /* UI_BOTTOM_CANVAS: the canvas starts this far down the bottom screen; the bands above and below it are drawn in the screen's colour */
#define BOX_X 149 /* starterBoxContainer: speciesContainerX 143 + 6 */
#define BOX_Y 9
#define CELL_W 18
#define CELL_H 17
#define ROW0_Y 13 /* calcStarterPosition's yOffset */
#define NAME_X 6
#define NAME_Y 128
#define NUMBER_Y 141
#define TYPE_X 7 /* upstream's labels are 16 x 7 at (10, 158) and (28, 158); at 1:1 pixels they are drawn full size, 35 px apart, like the starter select */
#define TYPE_DX 35
#define TYPE_Y 155
#define HINT_X 10
#define HINT_Y 224
#define SCROLL_X 310 /* BOX_X + 161 */
#define SCROLL_Y 21  /* BOX_Y + 12 */
#define SCROLL_W 5
#define SCROLL_H 155 /* the window's 161 - 6 */

/* the filter button and the counts, in the band above the canvas (physical bottom-screen px) */
#define FILTER_X 6
#define FILTER_Y 7
#define FILTER_W 80
#define FILTER_H 16
#define COUNTS_RIGHT 314
#define COUNTS_Y 11
#define DIAG_Y 212 /* the image-failure line, in the band below the canvas */

/* the top screen (physical px): the sprite's window on the left, what is known of the species on the right */
#define TOP_W 400
#define TOP_H 240
#define SPR_X 100
#define SPR_Y 100
#define SPR_MAX_H 140
#define SPR_DELAY_MS 140.0f /* the cursor has to rest this long before a sprite is read from the SD card */

#define BG_COLOR RR_RGBA(0x00, 0x68, 0x60, 255)

static const char* const HINTS[3] = {"B: back", "D-pad: move", "START: filter"};
#define N_HINTS 3

static struct {
  pokedex_args args;
  pdx_state L;
  pdf_filter F; /* what the menu changes */
  bool left;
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

static float cell_x(int i) { return (float)(BOX_X + (i % PDX_COLS) * CELL_W); }
static float cell_y(int i) { return (float)(BOX_Y + ROW0_Y + (i / PDX_COLS) * CELL_H); }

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

/* a tap on the bottom screen (physical px): a hint that names a button presses it, the Filter button opens the menu, an icon moves the cursor onto it */
static bool pd_touch(ui_screen* s, float x, float y) {
  (void)s;
  if (S.left) return true;
  if (y >= HINT_Y - 8) {
    const int h = hint_at(TS_INSTRUCTIONS_TEXT, HINT_X, HINTS, N_HINTS, x);
    return h == 0 ? pd_input(s, BTN_CANCEL) : (h == 2 ? pd_input(s, BTN_MENU) : false); /* "D-pad: move" is only said */
  }
  if (x >= FILTER_X && x < FILTER_X + FILTER_W && y >= FILTER_Y && y < FILTER_Y + FILTER_H) {
    ui_play_select();
    open_filter();
    return true;
  }
  const float gx = x - (float)BOX_X, gy = y - (float)CANVAS_Y - (float)(BOX_Y + ROW0_Y);
  if (gx < 0 || gy < 0) return false;
  const int col = (int)(gx / CELL_W), row = (int)(gy / CELL_H);
  if (col >= PDX_COLS || row >= PDX_ROWS) return false;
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
  if (total_rows <= PDX_ROWS) return;
  const rr_frame* f = img_frame("images/ui/scroll_bar", NULL);
  if (f) rr_nineslice(f, SCROLL_X, SCROLL_Y, SCROLL_W, SCROLL_H, 2);
  else rr_rect(SCROLL_X, SCROLL_Y, SCROLL_W, SCROLL_H, RR_RGBA(0x30, 0x30, 0x30, 255));
  const float bottom_h = 2.0f;
  const float body_h = ((float)SCROLL_H - 1.0f - bottom_h) * PDX_ROWS / (float)total_rows;
  const float y = 1.0f + (((float)SCROLL_H - 1.0f - bottom_h) / (float)total_rows) * (float)S.L.scroll;
  rr_rect(SCROLL_X + 1, SCROLL_Y + y, SCROLL_W - 2, body_h, RR_RGBA(0xaa, 0xaa, 0xaa, 255));
  rr_rect(SCROLL_X + 1, SCROLL_Y + y + body_h, SCROLL_W - 2, bottom_h, RR_RGBA(0x70, 0x70, 0x70, 255));
}

static void draw_panel(void) {
  if (!pdx_cell_visible(&S.L, S.L.cursor)) return; /* an empty list has no species under the cursor */
  pdx_panel p;
  pdx_panel_of(&S.L, &p);
  char number[64], dex[8];
  snprintf(dex, sizeof dex, "%04d", p.dex_number);
  i18n_t(number, sizeof number, "pokedexUiHandler:pokemonNumber", "dexNo", dex, NULL);
  text_draw(TS_SUMMARY, NAME_X, NUMBER_Y, number, NULL);
  const char* name = p.name_shown ? i18n_species_name(p.species) : "???";
  text_draw(TS_SUMMARY, NAME_X, NAME_Y, name ? name : "???", NULL);
  if (p.type1 >= 0) pxa_type(p.type1, TYPE_X, TYPE_Y);
  if (p.type2 >= 0) pxa_type(p.type2, TYPE_X + TYPE_DX, TYPE_Y);
}

/* the canvas: upstream's grid, the species under the cursor on the left (its number, its name or "???", its two types) */
static void draw_canvas(void) {
  rr_rect(0, 0, CANVAS_W, CANVAS_H, BG_COLOR);
  ui_window(143, 18, 175, 161, WIN_NORMAL);
  img_draw("images/ui/starter_container_bg", NULL, 144, 19, 0, 0);
  draw_panel();
  if (S.L.n == 0) text_draw(TS_WINDOW, BOX_X + 6, 70, "No species fit the filter.", NULL);
  /* the icons: upstream's sprites at scale 0.5 at (-2, 2) in the cell, tinted by what is known of the species; the one under the cursor, when its
   * line is caught, bobs between 0 and -2 every 200 ms (PokemonIconAnimHelper, ACTIVE) */
  const int bob = ((int)(ui_now() / 200.0f)) & 1;
  const uint16_t cur_species = S.L.cell_species[S.L.cursor];
  const bool cur_caught = pdx_cell_visible(&S.L, S.L.cursor) && S.args.sys->dex[pdx_starter_of(cur_species)].caught_attr != 0;
  for (int i = 0; i < PDX_CELLS; i++) {
    if (!pdx_cell_visible(&S.L, i)) continue;
    const char t = pdx_cell_tint(&S.L, i);
    const rr_color tint = t == 'c' ? RR_RGBA(255, 255, 255, 255) : t == 'g' ? RR_RGBA(0x80, 0x80, 0x80, 255) : RR_RGBA(0, 0, 0, 255);
    pxa_icon(S.L.cell_species[i], cell_x(i) - 2, cell_y(i) + 2 - (i == S.L.cursor && cur_caught && bob ? 2 : 0), 0.5f, tint);
  }
  if (pdx_cell_visible(&S.L, S.L.cursor)) img_draw("images/ui/select_cursor", NULL, cell_x(S.L.cursor) - 1, cell_y(S.L.cursor) + 1, 0, 0);
  draw_scroll_bar();
}

static void draw_bottom(void) {
  rr_rect(0, 0, 320, 240, BG_COLOR); /* the whole screen: no black band round the canvas */
  /* the band above the canvas: the filter button and how much of the dex is known */
  {
    char label[24], counts[64];
    ui_window(FILTER_X, FILTER_Y, FILTER_W, FILTER_H, WIN_NORMAL);
    text_draw(TS_WINDOW, FILTER_X + 6, FILTER_Y + 2, pfm_button_label(&S.F, label, sizeof label), NULL);
    snprintf(counts, sizeof counts, "Caught %d / %d   Seen %d", S.dex_caught, S.dex_total, S.dex_seen);
    text_opts o = text_defaults();
    o.origin_x = 1.0f;
    text_draw(TS_INSTRUCTIONS_TEXT, COUNTS_RIGHT, COUNTS_Y, counts, &o);
  }
  if (ui_space(UI_BOTTOM_CANVAS)) draw_canvas();
  if (!ui_space(UI_PHYS_BOTTOM)) return;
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

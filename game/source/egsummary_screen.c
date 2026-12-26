/* The Egg Summary screen (see egsummary_screen.h). Upstream's handler has one 320 x 180 layout: a small info panel left of the 9 x 11 grid. At the 3DS's size
 * that panel cannot be read (seen in Azahar), so here the panel is the top screen, in the window face, and the grid is alone on the bottom screen at the icons'
 * own size, with the buttons below it. The backgrounds, bars and rows are cut out of upstream's picture. */
#include "egsummary_screen.h"

#include <stdio.h>
#include <string.h>

#include "egsummary_feed.h"
#include "gc/system.h"
#include "gm_enum_names.h"
#include "i18n.h"
#include "pokedex_assets.h"
#include "pr_data.h"
#include "radar_assets.h"
#include "starter_colors.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

/* the colours of upstream's egg_summary_bg, whose two dotted patterns, bars, rows and bands are used again here (cut out of it, not the whole picture) */
#define ART_BLACK RR_RGBA(0x10, 0x10, 0x10, 255)
#define ART_EDGE RR_RGBA(0x18, 0x18, 0x18, 255)
#define ART_BAR RR_RGBA(0x49, 0x49, 0x49, 255)
#define ART_BAR_EDGE RR_RGBA(0x38, 0x38, 0x38, 255)
#define ART_ROWS RR_RGBA(0x7b, 0x7b, 0x7b, 255)
#define ART_BAND RR_RGBA(0x9b, 0x9b, 0x9b, 255)
#define ART_BULLET RR_RGBA(0xa8, 0x9d, 0x9d, 255)
#define ART_DOT RR_RGBA(0x61, 0xe3, 0xf3, 255)
#define ART_FRAME RR_RGBA(0xba, 0xba, 0xba, 255)
/* the bottom screen: the 11 x 9 grid with its icons at their own size (40 x 30 frames; upstream halves them), so the cells are 28 x 24 */
#define CELL_W 28
#define CELL_H 24
#define ICON_X0 ((320 - ESS_COLS * CELL_W) / 2) /* 6 */
#define ICON_Y0 3
#define GRID_H (ICON_Y0 * 2 + ESS_ROWS * CELL_H) /* 222: the grid's panel, the hints under it */
#define SCROLL_X (ICON_X0 + ESS_COLS * CELL_W) /* the scroll bar: 4 wide, beside the icons */
#define SCROLL_Y (ICON_Y0 + 3)
#define SCROLL_W 4
#define SCROLL_H (ESS_ROWS * CELL_H - 6)
#define HINT_X 10
#define HINT_Y 222 /* the hints in the window face too, in the 18 px under the grid */
/* the top screen: two panels, the Pokemon on the left (its picture, a name bar, the rows), the IVs and egg moves on the right; every word in the window face
 * (16 px), each centred in its own row or bar */
#define LEFT_X 4
#define LEFT_W 192
#define RIGHT_X 200
#define RIGHT_W 196
#define TOP_Y 4
#define BOTTOM_Y 236
#define PICTURE_H 126
#define NAME_BAR_Y (TOP_Y + PICTURE_H) /* 130 */
#define BAR_HEIGHT 20
#define ABILITY_Y (NAME_BAR_Y + BAR_HEIGHT) /* 150: a 21 px row, a 4 px band, two nature rows of 19, a band, the form's row */
#define ABILITY_H 21
#define BAND_H 4
#define NATURE_Y (ABILITY_Y + ABILITY_H + BAND_H) /* 175 */
#define NATURE_H 38
#define FORM_Y (NATURE_Y + NATURE_H + BAND_H) /* 217 */
#define LABEL_X 78.0f /* a label ends here, its text starts 4 px on */
#define SPR_X 108.0f /* the hatched Pokemon's sprite, its centre; drawn at its own size unless taller than SPR_MAX_H */
#define SPR_Y 67.0f
#define SPR_MAX_H 122.0f
#define SPR_DELAY_MS 120.0f
#define CHART_CX 298.0f /* the IV hexagon */
#define CHART_CY 64.0f
#define CHART_R 32.0f
#define MOVES_BAR_Y 126 /* "Egg Moves", and the four bars under it */
#define BAR_X 212.0f
#define BAR_Y 147.0f
#define BAR_W 172.0f
#define BAR_H 20.0f
#define BAR_STEP 22.0f

static const char* const HINTS[2] = {"B: back", "D-pad: move"};

static const float MULT[6][2] = {{0, -1}, {0.825f, -0.5f}, {0.825f, 0.5f}, {-0.825f, -0.5f}, {-0.825f, 0.5f}, {0, 1}};
static const int CHART_IDX[6] = {0, 1, 2, 5, 4, 3}; /* the vertices in drawing order: special attack and speed swapped */

static struct {
  egsummary_args args;
  esm_hatch H[GC_MAX_EGGS]; /* in the order they are listed (egg tier, species) */
  esm_icon icon[GC_MAX_EGGS];
  uint8_t animate[GC_MAX_EGGS];
  ess_state G;
  esm_names names;
  esm_info info;
  int info_for; /* the hatch `info` was made for, -1: none */
  char label_form[32], label_ability[32], label_nature[32], label_moves[32];
  float opened_ms;
  bool left;
  int want, loaded; /* the sprite wanted (hatch index) and the one loaded */
  float sprite_wait;
  bool sprite_ok;
  float sprite_t0;
} S;

/* ------------------------------------------------------------------ names (the locale) */
static char g_buf[4][160];
static int g_buf_i;
static char* rot(void) {
  g_buf_i = (g_buf_i + 1) & 3;
  return g_buf[g_buf_i];
}

static bool loc_exists(void* ud, const char* key) {
  (void)ud;
  return i18n_exists(key);
}
static const char* loc_text(void* ud, const char* key) {
  (void)ud;
  const char* t = i18n_raw(key);
  return t ? t : key;
}
static const esf_i18n LOCALE = {loc_exists, loc_text, NULL};

static const char* n_species(void* ud, int id) {
  (void)ud;
  const char* n = i18n_species_name(id);
  return n ? n : "";
}
static const char* n_form(void* ud, int species, int form) {
  (void)ud;
  char* out = rot();
  return esf_form_text(species, form, &LOCALE, out, 160);
}
static const char* n_ability(void* ud, int id) {
  (void)ud;
  const char* n = i18n_ability_name(id);
  return n ? n : "";
}
static const char* n_nature(void* ud, int nature) {
  (void)ud;
  char* out = rot();
  return ra_nature_name(nature, out, 160);
}
static const char* n_move(void* ud, int move) {
  (void)ud;
  const char* n = i18n_move_name(move);
  return n ? n : "";
}
static int n_move_type(void* ud, int move) {
  (void)ud;
  return move > 0 && move < PR_MOVE_COUNT ? pr_moves[move].type : -1;
}
static const char* n_stat(void* ud, int stat) {
  (void)ud;
  static const char* const KEYS[6] = {"pokemonInfo:stat.hpShortened", "pokemonInfo:stat.atkShortened", "pokemonInfo:stat.defShortened",
                                      "pokemonInfo:stat.spatkShortened", "pokemonInfo:stat.spdefShortened", "pokemonInfo:stat.spdShortened"};
  const char* t = stat >= 0 && stat < 6 ? i18n_raw(KEYS[stat]) : NULL;
  return t ? t : "";
}

static void copy_text(char* out, size_t n, const char* key) {
  const char* raw = i18n_raw(key);
  snprintf(out, n, "%s", raw ? raw : key);
}

/* ------------------------------------------------------------------ state */
static void refresh_info(void) {
  if (S.info_for == S.G.detail) return;
  S.info_for = S.G.detail;
  esm_info_of(&S.H[S.G.detail], &S.names, &S.info);
}

static bool es_input(ui_screen* s, ui_button b) {
  (void)s;
  if (S.left) return true;
  switch (b) {
    case BTN_UP:
    case BTN_DOWN:
    case BTN_LEFT:
    case BTN_RIGHT:
      if (ess_input(&S.G, (sg_dir)(b - BTN_UP))) ui_play_select();
      return true;
    case BTN_CANCEL:
      if (ui_now() - S.opened_ms < (float)S.args.block_ms) { /* upstream's blockExit */
        ui_play_error();
        return true;
      }
      ui_play_select();
      S.left = true;
      if (S.args.on_exit) S.args.on_exit(S.args.arg);
      return true;
    default: return false;
  }
}

/* a tap on the bottom screen (physical px): the hint "B: back" leaves, an icon moves the cursor onto it */
static bool es_touch(ui_screen* s, float x, float y) {
  if (S.left) return true;
  if (y >= GRID_H) return hint_at(TS_WINDOW, HINT_X, HINTS, 2, x) == 0 ? es_input(s, BTN_CANCEL) : false;
  const float gx = x - (float)ICON_X0, gy = y - (float)ICON_Y0;
  if (gx < 0 || gy < 0) return false;
  const int col = (int)(gx / CELL_W), row = (int)(gy / CELL_H);
  if (col >= ESS_COLS || row >= ESS_ROWS) return false;
  const int cell = row * ESS_COLS + col;
  if (ess_cell_hatch(&S.G, cell) < 0) return false; /* an empty cell */
  if (ess_select_cell(&S.G, cell)) ui_play_select();
  return true;
}

static void es_update(ui_screen* s, float dt) {
  (void)s;
  pxa_tick(dt);
  if (S.left) return;
  if (S.want != S.G.detail) {
    S.want = S.G.detail;
    S.sprite_wait = 0;
  }
  if (S.loaded == S.want) return;
  /* the big sprite is read from the SD card once the cursor has rested: a held direction button does not load one per hatch */
  S.sprite_wait += dt;
  if (S.sprite_wait < SPR_DELAY_MS) return;
  const esm_hatch* h = &S.H[S.want];
  S.sprite_ok = ra_sprite_load(h->species, h->form, h->gender == 1 ? 1 : 0, h->shiny);
  S.loaded = S.want;
  S.sprite_t0 = ui_real_now();   /* its frames run on real time, not the game speed (ui.h) */
  S.sprite_wait = 0;
}

/* ------------------------------------------------------------------ drawing */
static rr_color rgb(uint32_t c, int a) { return RR_RGBA((c >> 16) & 255, (c >> 8) & 255, c & 255, a); }

/* a filled convex polygon, a row of pixels at a time (the app has no polygon primitive) */
static void fill_polygon(const float* px, const float* py, int n, rr_color c) {
  float y_min = py[0], y_max = py[0];
  for (int i = 1; i < n; i++) {
    if (py[i] < y_min) y_min = py[i];
    if (py[i] > y_max) y_max = py[i];
  }
  for (int y = (int)y_min; (float)y < y_max; y++) {
    const float yc = (float)y + 0.5f;
    float xs[8]; /* where the edges cross this row, in order: a low IV cuts a notch that stays empty */
    int k = 0;
    for (int i = 0; i < n && k < 8; i++) {
      const int j = (i + 1) % n;
      if ((py[i] <= yc && py[j] > yc) || (py[j] <= yc && py[i] > yc)) {
        const float x = px[i] + (yc - py[i]) * (px[j] - px[i]) / (py[j] - py[i]);
        int at = k++;
        while (at > 0 && xs[at - 1] > x) xs[at] = xs[at - 1], at--;
        xs[at] = x;
      }
    }
    for (int i = 0; i + 1 < k; i += 2)
      if (xs[i + 1] > xs[i]) rr_rect(xs[i], (float)y, xs[i + 1] - xs[i], 1, c);
  }
}

static void line(float x0, float y0, float x1, float y1, rr_color c) {
  const float dx = x1 - x0, dy = y1 - y0;
  const float len = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
  const int steps = (int)len + 1;
  for (int i = 0; i <= steps; i++) {
    const float t = (float)i / (float)steps;
    rr_rect(x0 + dx * t, y0 + dy * t, 1, 1, c);
  }
}

/* ---- pieces of upstream's egg_summary_bg ---- */
/* a part of the picture, repeated over a rectangle (the patterns repeat every 3 px, so a tile is a multiple of 3 each way); `plain` where the picture is missing */
static void tile(int sx, int sy, int tw, int th, int x, int y, int w, int h, rr_color plain) {
  const rr_frame* bg = img_frame("images/ui/egg_summary_bg", NULL);
  if (!bg) {
    rr_rect((float)x, (float)y, (float)w, (float)h, plain);
    return;
  }
  for (int dy = 0; dy < h; dy += th)
    for (int dx = 0; dx < w; dx += tw) {
      rr_frame f = *bg;
      f.x = (int16_t)(bg->x + sx);
      f.y = (int16_t)(bg->y + sy);
      f.w = f.src_w = (int16_t)(w - dx < tw ? w - dx : tw);
      f.h = f.src_h = (int16_t)(h - dy < th ? h - dy : th);
      f.off_x = f.off_y = 0;
      rr_draw(&f, (float)(x + dx), (float)(y + dy), &RR_DEFAULT_OPTS);
    }
}
/* the lighter pattern, behind the Pokemon, and the darker one of the box */
static void light_pattern(int x, int y, int w, int h) { tile(14, 40, 81, 60, x, y, w, h, RR_RGBA(0x8d, 0x8d, 0x8d, 255)); }
static void dark_pattern(int x, int y, int w, int h) { tile(108, 8, 192, 165, x, y, w, h, RR_RGBA(0x76, 0x74, 0x74, 255)); }

/* a title bar: dark, with upstream's small blue square at its left */
static void bar(int x, int y, int w) {
  rr_rect((float)x, (float)y, (float)w, 1, ART_EDGE);
  rr_rect((float)x, (float)y + 1, (float)w, BAR_HEIGHT - 2, ART_BAR);
  rr_rect((float)x, (float)y + BAR_HEIGHT - 1, (float)w, 1, ART_BAR_EDGE);
  rr_rect((float)x + 5, (float)y + 5, 4, 4, ART_DOT);
}

/* a panel's 2 px edge */
static void edge(int x, int y, int w, int h) {
  rr_rect((float)x, (float)y, (float)w, 2, ART_EDGE);
  rr_rect((float)x, (float)(y + h) - 2, (float)w, 2, ART_EDGE);
  rr_rect((float)x, (float)y, 2, (float)h, ART_EDGE);
  rr_rect((float)(x + w) - 2, (float)y, 2, (float)h, ART_EDGE);
}

static void draw_panels(void) {
  /* left: the picture in its light frame, the name bar, the rows with their bands and bullets */
  rr_rect(LEFT_X, TOP_Y, LEFT_W, PICTURE_H, ART_FRAME);
  light_pattern(LEFT_X + 5, TOP_Y + 5, LEFT_W - 10, PICTURE_H - 10);
  bar(LEFT_X, NAME_BAR_Y, LEFT_W);
  rr_rect(LEFT_X, ABILITY_Y, LEFT_W, BOTTOM_Y - ABILITY_Y, ART_ROWS);
  rr_rect(LEFT_X, ABILITY_Y + ABILITY_H, LEFT_W, BAND_H, ART_BAND);
  rr_rect(LEFT_X, NATURE_Y + NATURE_H, LEFT_W, BAND_H, ART_BAND);
  rr_rect(LEFT_X + 5, ABILITY_Y + 9, 4, 4, ART_BULLET);
  rr_rect(LEFT_X + 5, NATURE_Y + 8, 4, 4, ART_BULLET);
  edge(LEFT_X, TOP_Y, LEFT_W, BOTTOM_Y - TOP_Y);
  /* right: the IVs on the box's pattern, the egg moves under their title */
  dark_pattern(RIGHT_X, TOP_Y, RIGHT_W, MOVES_BAR_Y - TOP_Y);
  bar(RIGHT_X, MOVES_BAR_Y, RIGHT_W);
  rr_rect(RIGHT_X, MOVES_BAR_Y + BAR_HEIGHT, RIGHT_W, BOTTOM_Y - MOVES_BAR_Y - BAR_HEIGHT, ART_ROWS);
  edge(RIGHT_X, TOP_Y, RIGHT_W, BOTTOM_Y - TOP_Y);
}

/* a run of texts on one line, the first starting at `x` less `align` of the whole width: a stat's name, its IV and how much it grew each have a colour */
static void draw_run(float x, float y, float align, const char* const* text, const text_opts* opts, int n) {
  float w = 0;
  for (int i = 0; i < n; i++) w += text_width(TS_WINDOW, text[i], &opts[i]);
  x -= w * align;
  for (int i = 0; i < n; i++) {
    text_draw(TS_WINDOW, x, y, text[i], &opts[i]);
    x += text_width(TS_WINDOW, text[i], &opts[i]);
  }
}

/* the six IVs: each corner IV / 31 of the way out, the stat's name and the IV with how much it grew beside its corner: on one line above the top one and below
 * the bottom one, on two lines starting right of the right ones and ending left of the left ones, so that no number lies on the shape */
static void draw_hexagon(void) {
  const esm_info* I = &S.info;
  float bx[6], by[6], vx[6], vy[6];
  bool all31 = true;
  for (int i = 0; i < 6; i++) {
    const int k = CHART_IDX[i];
    bx[i] = CHART_CX + CHART_R * MULT[k][0];
    by[i] = CHART_CY + CHART_R * MULT[k][1];
    const float f = (float)I->iv[k].value / 31.0f;
    vx[i] = CHART_CX + CHART_R * MULT[k][0] * f;
    vy[i] = CHART_CY + CHART_R * MULT[k][1] * f;
    if (I->iv[k].value != 31) all31 = false;
  }
  fill_polygon(bx, by, 6, RR_RGBA(0xd8, 0xe0, 0xf0, 159)); /* 0xd8e0f0 at 0.625 */
  line(CHART_CX, CHART_CY - CHART_R, CHART_CX, CHART_CY + CHART_R, RR_RGBA(255, 255, 255, 255));
  line(CHART_CX - 0.825f * CHART_R, CHART_CY - 0.5f * CHART_R, CHART_CX + 0.825f * CHART_R, CHART_CY + 0.5f * CHART_R, RR_RGBA(255, 255, 255, 255));
  line(CHART_CX + 0.825f * CHART_R, CHART_CY - 0.5f * CHART_R, CHART_CX - 0.825f * CHART_R, CHART_CY + 0.5f * CHART_R, RR_RGBA(255, 255, 255, 255));
  fill_polygon(vx, vy, 6, all31 ? rgb(0xf8d038, 191) : rgb(0x98d8a0, 191)); /* 0.75 */
  for (int i = 0; i < 6; i++) line(bx[i], by[i], bx[(i + 1) % 6], by[(i + 1) % 6], rgb(0x484050, 255));
  for (int s = 0; s < 6; s++) {
    const float side = MULT[s][0] > 0 ? 1.0f : MULT[s][0] < 0 ? -1.0f : 0.0f;
    const float x = CHART_CX + CHART_R * MULT[s][0] + 4.0f * side;
    const float y = CHART_CY + CHART_R * MULT[s][1];
    const float align = side > 0 ? 0.0f : side < 0 ? 1.0f : 0.5f;
    /* the value, then " (+N)" or " (-)" */
    char name[32], val[16], diff[16];
    snprintf(val, sizeof val, "%d", I->iv[s].value);
    diff[0] = 0;
    if (I->iv[s].diff > 0) snprintf(diff, sizeof diff, " (+%d)", I->iv[s].diff);
    else if (I->iv[s].diff == -1) snprintf(diff, sizeof diff, " (-)");
    text_opts o[3] = {text_defaults(), text_defaults(), text_defaults()};
    if (I->iv[s].perfect) {
      o[1].color = text_color(TS_SUMMARY_GOLD, false);
      o[1].shadow = text_color(TS_SUMMARY_GOLD, true);
    }
    if (I->iv[s].diff > 0) {
      o[2].color = text_color(TS_SUMMARY_BLUE, false);
      o[2].shadow = text_color(TS_SUMMARY_BLUE, true);
    }
    if (side != 0) {
      const char* const top[1] = {n_stat(NULL, s)};
      const char* const under[2] = {val, diff};
      draw_run(x, y - 16.0f, align, top, o, 1);
      draw_run(x, y, align, under, o + 1, diff[0] ? 2 : 1);
    } else {
      snprintf(name, sizeof name, "%s ", n_stat(NULL, s));
      const char* const line_[3] = {name, val, diff};
      draw_run(x, MULT[s][1] < 0 ? y - 18.0f : y + 2.0f, align, line_, o, diff[0] ? 3 : 2);
    }
  }
}

static void draw_egg_moves(void) {
  const esm_info* I = &S.info;
  text_opts h = text_defaults();
  h.origin_x = 0.5f;
  text_draw(TS_WINDOW, BAR_X + BAR_W / 2, MOVES_BAR_Y + 2, S.label_moves, &h);
  for (int m = 0; m < 4; m++) {
    char name[24];
    if (I->egg_move[m].type >= 0) gm_enum_lower(GM_E_POKEMON_TYPE, I->egg_move[m].type, name, sizeof name);
    else snprintf(name, sizeof name, "unknown");
    const float y = BAR_Y + BAR_STEP * (float)m;
    const rr_frame* f = img_frame("images/ui/type_bgs", name);
    if (f) rr_nineslice(f, BAR_X, y, BAR_W, BAR_H, 1);
    else rr_rect(BAR_X, y, BAR_W, BAR_H, RR_RGBA(0x70, 0x70, 0x70, 255));
    text_opts o = text_defaults();
    o.origin_x = 0.5f;
    text_draw(TS_WINDOW, BAR_X + BAR_W / 2, y + 2.0f, I->egg_move[m].label, &o);
  }
}

static text_opts blue_text(void) {
  text_opts o = text_defaults();
  o.color = text_color(TS_SUMMARY_BLUE, false);
  o.shadow = text_color(TS_SUMMARY_BLUE, true);
  return o;
}

static void draw_labelled(float y, const char* label, bool blue, const char* text, bool money, float line_spacing) {
  text_opts l = blue ? blue_text() : text_defaults();
  l.origin_x = 1.0f;
  text_draw(TS_WINDOW, LABEL_X, y, label, &l);
  text_opts t = text_defaults();
  if (line_spacing > 0) t.line_spacing = line_spacing;
  if (money) {
    t.color = text_color(TS_MONEY, false);
    t.shadow = text_color(TS_MONEY, true);
  }
  text_draw(TS_WINDOW, LABEL_X + 4.0f, y, text, &t);
}

static void draw_details(void) {
  const esm_info* I = &S.info;
  const esm_hatch* h = &S.H[S.G.detail];
  draw_panels();
  /* the Pokemon */
  if (S.loaded == S.G.detail && S.sprite_ok) ra_sprite_draw(SPR_X, SPR_Y, (uint32_t)(ui_real_now() - S.sprite_t0), SPR_MAX_H);
  draw_egg_moves();
  draw_hexagon();
  /* the egg tier's picture, the candy and its count */
  {
    char frame[16];
    if (I->manaphy) snprintf(frame, sizeof frame, "manaphy");
    else snprintf(frame, sizeof frame, "%d", I->tier);
    rr_draw_opts o = RR_DEFAULT_OPTS;
    o.origin_x = 0.5f; /* the egg's own 13 x 14 px lie at (14, 14) of the 40 x 30 frame */
    o.origin_y = 0.7f;
    o.scale_x = o.scale_y = 2.0f;
    img_draw_opts("images/egg/egg_icons", frame, 26.0f, 108.0f, &o);
    uint32_t candy = 0xffffff, overlay = 0xffffff;
    starter_colors(h->species, &candy, &overlay);
    rr_draw_opts c = RR_DEFAULT_OPTS;
    c.tint = rgb(candy, 255);
    img_draw_opts("images/items", "candy", 6.0f, 6.0f, &c);
    c.tint = rgb(overlay, 255);
    img_draw_opts("images/items", "candy_overlay", 6.0f, 6.0f, &c);
    char count[24];
    snprintf(count, sizeof count, "\xC3\x97%d", I->candy);
    text_opts t = text_defaults();
    if (I->rainbow) { /* upstream tints the digits in rainbow colours: the gold here */
      t.color = text_color(TS_SUMMARY_GOLD, false);
      t.shadow = text_color(TS_SUMMARY_GOLD, true);
    }
    text_draw(TS_SUMMARY, 36.0f, 14.0f, count, &t);
  }
  /* the name and the number, in the name bar */
  {
    char num[8];
    snprintf(num, sizeof num, "%04d", I->dex_number);
    text_opts t = text_defaults();
    t.origin_x = 1.0f;
    text_draw(TS_EGG_SUMMARY_DEX, LEFT_X + LEFT_W - 8, NAME_BAR_Y + 2, num, &t);
    text_opts n = text_defaults();
    text_draw(TS_EGG_SUMMARY_NAME, LEFT_X + 14, NAME_BAR_Y + 2, I->name, &n);
  }
  /* gender and the shiny star, each with its "(+)" left of it */
  if (I->gender_visible) {
    text_opts g = text_defaults();
    g.color = I->gender == 1 ? RR_RGBA(0xf8, 0x98, 0x90, 255) : RR_RGBA(0x40, 0xc8, 0xf8, 255);
    g.shadow = I->gender == 1 ? RR_RGBA(0x98, 0x40, 0x38, 255) : RR_RGBA(0x00, 0x60, 0x90, 255);
    text_draw(TS_WINDOW, 176.0f, 10.0f, I->gender == 1 ? "\xE2\x99\x80" : "\xE2\x99\x82", &g);
    if (I->gender_new) {
      text_opts n = blue_text();
      n.origin_x = 1.0f;
      text_draw(TS_WINDOW, 174.0f, 10.0f, "(+)", &n);
    }
  }
  if (I->shiny) {
    static const uint32_t VARIANT_TINT[3] = {0xf8c020, 0x20f8f0, 0xe81048}; /* getVariantTint: the variant's colour; the first is the base shiny's */
    rr_draw_opts o = RR_DEFAULT_OPTS;
    o.tint = rgb(VARIANT_TINT[h->variant >= 0 && h->variant < 3 ? h->variant : 0], 255);
    img_draw_opts("images/ui/shiny", NULL, 176.0f, 31.0f, &o);
    if (I->shiny_new) {
      text_opts n = blue_text();
      n.origin_x = 1.0f;
      text_draw(TS_WINDOW, 174.0f, 30.0f, "(+)", &n);
    }
  }
  /* ability, nature (its two lines in two rows) and form, each in its row */
  draw_labelled(ABILITY_Y + 3, S.label_ability, I->ability_label_blue, I->ability, I->ability_money, 0);
  draw_labelled(NATURE_Y + 2, S.label_nature, I->nature_label_blue, I->nature, false, 3.0f * 6.0f);
  if (I->form_visible) {
    rr_rect(LEFT_X + 5, FORM_Y + 8, 4, 4, ART_BULLET);
    draw_labelled(FORM_Y + 2, S.label_form, I->form_label_blue, I->form, false, 0);
  }
}

static void draw_scroll_bar(void) {
  /* upstream's ScrollBar: shown only when there are more rows than fit; the handle is the share of the rows on screen */
  const int total_rows = (S.G.n + ESS_COLS - 1) / ESS_COLS;
  if (total_rows <= ESS_ROWS) return;
  const rr_frame* f = img_frame("images/ui/scroll_bar", NULL);
  if (f) rr_nineslice(f, SCROLL_X, SCROLL_Y, SCROLL_W, SCROLL_H, 2);
  else rr_rect(SCROLL_X, SCROLL_Y, SCROLL_W, SCROLL_H, RR_RGBA(0x30, 0x30, 0x30, 255));
  const float bottom_h = 2.0f;
  const float body_h = ((float)SCROLL_H - 1.0f - bottom_h) * ESS_ROWS / (float)total_rows;
  const float y = 1.0f + (((float)SCROLL_H - 1.0f - bottom_h) / (float)total_rows) * (float)S.G.grid.scroll;
  rr_rect(SCROLL_X + 1, SCROLL_Y + y, SCROLL_W - 2, body_h, RR_RGBA(0xaa, 0xaa, 0xaa, 255));
  rr_rect(SCROLL_X + 1, SCROLL_Y + y + body_h, SCROLL_W - 2, bottom_h, RR_RGBA(0x70, 0x70, 0x70, 255));
}

static void draw_icons(void) {
  const int bob = ((int)(ui_real_now() / 200.0f)) & 1; /* PokemonIconAnimHelper: the offset flips every 200 ms */
  for (int cell = 0; cell < ess_cell_count(&S.G); cell++) {
    const int i = ess_cell_hatch(&S.G, cell);
    if (i < 0) continue;
    const esm_hatch* h = &S.H[i];
    const float x = (float)(ICON_X0 + (cell % ESS_COLS) * CELL_W), y = (float)(ICON_Y0 + (cell / ESS_COLS) * CELL_H);
    const int mode = S.G.mode[cell];
    const float jump = mode == ESS_ANIM_ACTIVE ? -2.0f * (float)bob : mode == ESS_ANIM_PASSIVE ? -1.0f * (float)bob : 0.0f;
    /* the icon's centre: its art sits a little low in its frame */
    ra_icon(h->species, h->form, h->gender == 1 ? 1 : 0, h->shiny, x + (float)CELL_W / 2, y + 11.0f + jump, 1.0f, RR_RGBA(255, 255, 255, 255));
    const esm_icon* ic = &S.icon[i];
    rr_draw_opts o = RR_DEFAULT_OPTS;
    if (ic->shiny) {
      static const uint32_t VARIANT_TINT[3] = {0xf8c020, 0x20f8f0, 0xe81048};
      o.tint = rgb(VARIANT_TINT[h->variant >= 0 && h->variant < 3 ? h->variant : 0], 255);
      img_draw_opts("images/ui/shiny_small", NULL, x + 20.0f, y, &o);
      o.tint = RR_RGBA(255, 255, 255, 255);
    }
    if (ic->hidden_ability) img_draw_opts("images/ui/ha_capsule", NULL, x + 20.0f, y + 8.0f, &o);
    if (ic->owned) img_draw_opts("images/ui/icon_owned", NULL, x + 20.0f, y + 16.0f, &o);
    if (ic->egg_move) img_draw_opts("images/ui/icon_egg_move", NULL, x, y, &o);
  }
  const int c = S.G.cursor;
  if (c < 0) return;
  /* upstream's 18 px cursor, its corners kept at the cell's size */
  const rr_frame* f = img_frame("images/ui/select_cursor", NULL);
  if (f) rr_nineslice(f, (float)(ICON_X0 + (c % ESS_COLS) * CELL_W), (float)(ICON_Y0 + (c / ESS_COLS) * CELL_H), CELL_W, CELL_H, 6);
}

static void draw_grid(void) {
  rr_rect(0, 0, 320, 240, ART_EDGE);
  /* the box: its pattern over the whole width, its edges above and below */
  dark_pattern(0, 0, 320, GRID_H);
  rr_rect(0, 0, 320, 1, ART_BLACK);
  rr_rect(0, 1, 320, 1, ART_EDGE);
  rr_rect(0, 2, 320, 1, ART_BAR);
  rr_rect(0, GRID_H - 3, 320, 1, ART_BAR_EDGE);
  rr_rect(0, GRID_H - 2, 320, 1, ART_BAR);
  rr_rect(0, GRID_H - 1, 320, 1, ART_BLACK);
  rr_rect(0, 0, 2, GRID_H, ART_EDGE);
  rr_rect(318, 0, 2, GRID_H, ART_EDGE);
  draw_icons();
  draw_scroll_bar();
}

static void es_draw(ui_screen* s, rr_screen which) {
  (void)s;
  if (which == RR_TOP) {
    if (!ui_space(UI_PHYS_TOP)) return;
    rr_rect(0, 0, 400, 240, ART_BLACK);
    refresh_info();
    draw_details();
    return;
  }
  if (!ui_space(UI_PHYS_BOTTOM)) return;
  draw_grid();
  for (int i = 0; i < 2; i++) text_draw(TS_WINDOW, hint_x(TS_WINDOW, HINT_X, HINTS, i), HINT_Y, HINTS[i], NULL);
}

static ui_screen g_screen = {"egsummary", UI_FADE, NULL, NULL, NULL, es_input, es_update, es_draw, NULL, es_touch};

void egsummary_screen_open(const egsummary_args* a) {
  memset(&S, 0, sizeof S);
  S.args = *a;
  int n = a->n < 1 ? 1 : a->n > GC_MAX_EGGS ? GC_MAX_EGGS : a->n;
  if (a->n < 1) { /* nothing to show: leave at once */
    if (a->on_exit) a->on_exit(a->arg);
    return;
  }
  /* the listing order: egg tier, then species, ties in hatch order */
  int order[GC_MAX_EGGS];
  esm_order(a->hatches, n, order);
  for (int i = 0; i < n; i++) {
    S.H[i] = a->hatches[order[i]];
    esm_icon_of(&S.H[i], &S.icon[i]);
    S.animate[i] = S.icon[i].animate ? 1 : 0;
  }
  S.names = (esm_names){n_species, n_form, n_ability, n_nature, n_move, n_move_type, n_stat, NULL};
  copy_text(S.label_form, sizeof S.label_form, "pokemonInfoContainer:form");
  copy_text(S.label_ability, sizeof S.label_ability, "pokemonInfoContainer:ability");
  copy_text(S.label_nature, sizeof S.label_nature, "pokemonInfoContainer:nature");
  copy_text(S.label_moves, sizeof S.label_moves, "pokedexUiHandler:menuEggMoves");
  S.info_for = -1;
  S.want = S.loaded = -1;
  S.opened_ms = ui_now();
  ess_open(&S.G, n, S.animate);
  if (a->overlay) ui_push(&g_screen);
  else ui_set(&g_screen);
}

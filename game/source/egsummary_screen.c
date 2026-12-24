/* The Egg Summary screen (see egsummary_screen.h). Geometry is upstream's (a 320 x 180 canvas, centred on the bottom screen; the info panel is upstream's
 * PokemonHatchInfoContainer at (115 - 104, 9) in its egg summary layout), the rest of the 320 x 240 is the screen's own colour with the buttons below. */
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

#define CANVAS_W 320
#define CANVAS_H 180
#define CANVAS_Y 30 /* UI_BOTTOM_CANVAS: the canvas starts this far down the bottom screen */
#define BG_COLOR RR_RGBA(0x00, 0x68, 0x60, 255)
#define ICON_X0 112 /* iconContainerX / Y */
#define ICON_Y0 9
#define CELL 18
#define SCROLL_X (ICON_X0 + ESS_COLS * CELL) /* the scroll bar: 4 wide, 160 high, 3 below the icons' top */
#define SCROLL_Y (ICON_Y0 + 3)
#define SCROLL_W 4
#define SCROLL_H (CANVAS_H - 20)
#define PX 11 /* the info container: initialX 115 - infoWindowWidth 104 */
#define PY 9
#define HINT_X 10
#define HINT_Y 224
#define SPR_X 54.0f /* the hatched Pokemon's sprite (scale 0.8 upstream) */
#define SPR_Y 80.0f
#define SPR_MAX_H 77.0f
#define SPR_DELAY_MS 120.0f
/* the IV hexagon: the stats container at (41, 6), scale 0.7; its chart is centred at (48, 44) inside it with a radius of 24 */
#define CHART_SCALE 0.7f
#define CHART_CX (41.0f + 48.0f * CHART_SCALE)
#define CHART_CY (6.0f + 44.0f * CHART_SCALE)
#define CHART_R (24.0f * CHART_SCALE)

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
  char label_form[32], label_ability[32], label_nature[32];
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
  if (y >= HINT_Y - 8) return hint_at(TS_INSTRUCTIONS_TEXT, HINT_X, HINTS, 2, x) == 0 ? es_input(s, BTN_CANCEL) : false;
  const float gx = x - (float)ICON_X0, gy = y - (float)CANVAS_Y - (float)ICON_Y0;
  if (gx < 0 || gy < 0) return false;
  const int col = (int)(gx / CELL), row = (int)(gy / CELL);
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
  S.sprite_t0 = ui_now();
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
  /* the stat names and the IVs with how much they grew, centred on a point a third further out than the corner */
  for (int s = 0; s < 6; s++) {
    const float lx = CHART_CX + CHART_R * MULT[s][0] * 1.325f;
    const float ly = CHART_CY + CHART_R * MULT[s][1] * 1.325f - 4.0f * CHART_SCALE;
    text_opts o = text_defaults();
    o.font_px = (int)(64 * CHART_SCALE);
    o.origin_x = o.origin_y = 0.5f;
    text_draw(TS_STATS_HEXAGON, lx, ly, n_stat(NULL, s), &o);
    /* the value, then " (+N)" or " (-)" */
    char val[8], diff[16];
    snprintf(val, sizeof val, "%d", I->iv[s].value);
    diff[0] = 0;
    if (I->iv[s].diff > 0) snprintf(diff, sizeof diff, " (+%d)", I->iv[s].diff);
    else if (I->iv[s].diff == -1) snprintf(diff, sizeof diff, " (-)");
    text_opts v = o;
    v.origin_x = 0;
    const float w_val = text_width(TS_STATS_HEXAGON, val, &v), w_diff = diff[0] ? text_width(TS_STATS_HEXAGON, diff, &v) : 0.0f;
    const float x0 = lx - (w_val + w_diff) / 2.0f, y0 = ly + 8.0f * CHART_SCALE - 4.0f;
    if (I->iv[s].perfect) {
      v.color = text_color(TS_SUMMARY_GOLD, false);
      v.shadow = text_color(TS_SUMMARY_GOLD, true);
    }
    text_draw(TS_STATS_HEXAGON, x0, y0, val, &v);
    if (diff[0]) {
      text_opts d = o;
      d.origin_x = 0;
      if (I->iv[s].diff > 0) {
        d.color = text_color(TS_SUMMARY_BLUE, false);
        d.shadow = text_color(TS_SUMMARY_BLUE, true);
      }
      text_draw(TS_STATS_HEXAGON, x0 + w_val, y0, diff, &d);
    }
  }
}

static void draw_egg_moves(void) {
  const esm_info* I = &S.info;
  for (int m = 0; m < 4; m++) {
    char name[24];
    if (I->egg_move[m].type >= 0) gm_enum_lower(GM_E_POKEMON_TYPE, I->egg_move[m].type, name, sizeof name);
    else snprintf(name, sizeof name, "unknown");
    const float x = (float)PX + (70.0f - 92.0f) * 0.44f, y = (float)PY + 6.0f * (float)m, w = 92.0f * 0.44f, h = 14.0f * 0.44f;
    const rr_frame* f = img_frame("images/ui/type_bgs", name);
    if (f) rr_nineslice(f, x, y, w, h, 1);
    else rr_rect(x, y, w, h, RR_RGBA(0x70, 0x70, 0x70, 255));
    text_opts o = text_defaults();
    o.font_px = (int)(48 * 0.44f);
    o.origin_x = 0.5f;
    text_draw(TS_MOVE_LABEL, (float)PX + (70.0f - 46.0f) * 0.44f, y, I->egg_move[m].label, &o);
  }
}

static void draw_labelled(float y, const char* label, bool blue, const char* text, bool money, float line_spacing) {
  text_opts l = text_defaults();
  l.origin_x = 1.0f;
  if (blue) {
    l.color = text_color(TS_SUMMARY_BLUE, false);
    l.shadow = text_color(TS_SUMMARY_BLUE, true);
  }
  text_draw(TS_WINDOW, (float)PX + 23.0f, y, label, &l);
  text_opts t = text_defaults();
  if (line_spacing > 0) t.line_spacing = line_spacing;
  if (money) {
    t.color = text_color(TS_MONEY, false);
    t.shadow = text_color(TS_MONEY, true);
  }
  text_draw(TS_WINDOW, (float)PX + 25.0f, y, text, &t);
}

static void draw_panel(void) {
  const esm_info* I = &S.info;
  const esm_hatch* h = &S.H[S.G.detail];
  /* the Pokemon */
  if (S.loaded == S.G.detail && S.sprite_ok) ra_sprite_draw(SPR_X, SPR_Y, (uint32_t)(ui_now() - S.sprite_t0), SPR_MAX_H);
  draw_egg_moves();
  draw_hexagon();
  /* the egg tier's picture, the candy and its count */
  {
    char frame[16];
    if (I->manaphy) snprintf(frame, sizeof frame, "manaphy");
    else snprintf(frame, sizeof frame, "%d", I->tier);
    rr_draw_opts o = RR_DEFAULT_OPTS;
    o.origin_y = 0.2f;
    o.scale_x = o.scale_y = 0.8f;
    img_draw_opts("images/egg/egg_icons", frame, -5.0f, 90.0f, &o);
    uint32_t candy = 0xffffff, overlay = 0xffffff;
    starter_colors(h->species, &candy, &overlay);
    rr_draw_opts c = RR_DEFAULT_OPTS;
    c.scale_x = c.scale_y = 0.5f;
    c.tint = rgb(candy, 255);
    img_draw_opts("images/items", "candy", 4.5f, 40.0f, &c);
    c.tint = rgb(overlay, 255);
    img_draw_opts("images/items", "candy_overlay", 4.5f, 40.0f, &c);
    char count[24];
    snprintf(count, sizeof count, "\xC3\x97%d", I->candy);
    text_opts t = text_defaults();
    t.font_px = 56;
    if (I->rainbow) { /* upstream tints the digits in rainbow colours: the gold here */
      t.color = text_color(TS_SUMMARY_GOLD, false);
      t.shadow = text_color(TS_SUMMARY_GOLD, true);
    }
    text_draw(TS_SUMMARY, 14.0f, 40.0f, count, &t);
  }
  /* number and name */
  {
    char num[8];
    snprintf(num, sizeof num, "%04d", I->dex_number);
    text_opts t = text_defaults();
    t.font_px = 78;
    text_draw(TS_EGG_SUMMARY_DEX, 84.0f, 107.0f, num, &t);
    text_opts n = text_defaults();
    n.font_px = 64;
    text_draw(TS_EGG_SUMMARY_NAME, 7.0f, 109.0f, I->name, &n);
  }
  /* gender and the shiny star, each with its "(+)" */
  if (I->gender_visible) {
    text_opts g = text_defaults();
    g.color = I->gender == 1 ? RR_RGBA(0xf8, 0x98, 0x90, 255) : RR_RGBA(0x40, 0xc8, 0xf8, 255);
    g.shadow = I->gender == 1 ? RR_RGBA(0x98, 0x40, 0x38, 255) : RR_RGBA(0x00, 0x60, 0x90, 255);
    text_draw(TS_WINDOW, (float)PX + 89.0f, (float)PY - 2.0f, I->gender == 1 ? "\xE2\x99\x80" : "\xE2\x99\x82", &g);
    if (I->gender_new) {
      text_opts n = text_defaults();
      n.font_px = 64;
      n.color = text_color(TS_SUMMARY_BLUE, false);
      n.shadow = text_color(TS_SUMMARY_BLUE, true);
      text_draw(TS_WINDOW, (float)PX + 79.0f, (float)PY - 2.0f, "(+)", &n);
    }
  }
  if (I->shiny) {
    static const uint32_t VARIANT_TINT[3] = {0xf8c020, 0x20f8f0, 0xe81048}; /* getVariantTint: the variant's colour; the first is the base shiny's */
    rr_draw_opts o = RR_DEFAULT_OPTS;
    o.scale_x = o.scale_y = 0.75f;
    o.tint = rgb(VARIANT_TINT[h->variant >= 0 && h->variant < 3 ? h->variant : 0], 255);
    img_draw_opts("images/ui/shiny", NULL, (float)PX + 82.0f, (float)PY + 87.0f, &o);
    if (I->shiny_new) {
      text_opts n = text_defaults();
      n.font_px = 64;
      n.color = text_color(TS_SUMMARY_BLUE, false);
      n.shadow = text_color(TS_SUMMARY_BLUE, true);
      text_draw(TS_WINDOW, (float)PX + 72.0f, (float)PY + 87.0f, "(+)", &n);
    }
  }
  /* form, ability and nature */
  if (I->form_visible) draw_labelled((float)PY + 153.0f, S.label_form, I->form_label_blue, I->form, false, 0);
  draw_labelled((float)PY + 111.0f, S.label_ability, I->ability_label_blue, I->ability, I->ability_money, 0);
  draw_labelled((float)PY + 126.0f, S.label_nature, I->nature_label_blue, I->nature, false, 3.0f * 6.0f);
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
  const int bob = ((int)(ui_now() / 200.0f)) & 1; /* PokemonIconAnimHelper: the offset flips every 200 ms */
  for (int cell = 0; cell < ess_cell_count(&S.G); cell++) {
    const int i = ess_cell_hatch(&S.G, cell);
    if (i < 0) continue;
    const esm_hatch* h = &S.H[i];
    const float x = (float)(ICON_X0 + (cell % ESS_COLS) * CELL), y = (float)(ICON_Y0 + (cell / ESS_COLS) * CELL);
    const int mode = S.G.mode[cell];
    const float jump = mode == ESS_ANIM_ACTIVE ? -2.0f * (float)bob : mode == ESS_ANIM_PASSIVE ? -1.0f * (float)bob : 0.0f;
    /* the icon: 32 px at scale 0.5, its top left 2 px left of and below the cell's */
    ra_icon(h->species, h->form, h->gender == 1 ? 1 : 0, h->shiny, x - 2.0f + 8.0f, y + 2.0f + 8.0f + jump, 0.5f, RR_RGBA(255, 255, 255, 255));
    const esm_icon* ic = &S.icon[i];
    rr_draw_opts o = RR_DEFAULT_OPTS;
    o.scale_x = o.scale_y = 0.5f;
    if (ic->shiny) {
      static const uint32_t VARIANT_TINT[3] = {0xf8c020, 0x20f8f0, 0xe81048};
      o.tint = rgb(VARIANT_TINT[h->variant >= 0 && h->variant < 3 ? h->variant : 0], 255);
      img_draw_opts("images/ui/shiny_small", NULL, x + 12.0f, y + 2.0f, &o);
      o.tint = RR_RGBA(255, 255, 255, 255);
    }
    if (ic->hidden_ability) img_draw_opts("images/ui/ha_capsule", NULL, x + 12.0f, y + 8.0f, &o);
    if (ic->owned) img_draw_opts("images/ui/icon_owned", NULL, x + 12.0f, y + 14.0f, &o);
    if (ic->egg_move) img_draw_opts("images/ui/icon_egg_move", NULL, x, y + 2.0f, &o);
  }
  const int c = S.G.cursor;
  if (c >= 0) img_draw("images/ui/select_cursor", NULL, (float)(ICON_X0 - 1 + (c % ESS_COLS) * CELL), (float)(ICON_Y0 + 1 + (c / ESS_COLS) * CELL), 0, 0);
}

static void draw_canvas(void) {
  rr_rect(0, 0, CANVAS_W, CANVAS_H, BG_COLOR);
  img_draw("images/ui/egg_summary_bg", NULL, 0, 0, 0, 0);
  refresh_info();
  draw_panel();
  draw_icons();
  draw_scroll_bar();
}

static void es_draw(ui_screen* s, rr_screen which) {
  (void)s;
  if (which == RR_TOP) {
    if (ui_space(UI_PHYS_TOP)) rr_rect(0, 0, 400, 240, RR_RGBA(0x10, 0x10, 0x18, 255));
    return;
  }
  if (!ui_space(UI_PHYS_BOTTOM)) return;
  rr_rect(0, 0, 320, 240, BG_COLOR); /* the whole screen: no black band round the canvas */
  if (ui_space(UI_BOTTOM_CANVAS)) draw_canvas();
  if (!ui_space(UI_PHYS_BOTTOM)) return;
  for (int i = 0; i < 2; i++) text_draw(TS_INSTRUCTIONS_TEXT, hint_x(TS_INSTRUCTIONS_TEXT, HINT_X, HINTS, i), HINT_Y, HINTS[i], NULL);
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
  S.info_for = -1;
  S.want = S.loaded = -1;
  S.opened_ms = ui_now();
  ess_open(&S.G, n, S.animate);
  if (a->overlay) ui_push(&g_screen);
  else ui_set(&g_screen);
}

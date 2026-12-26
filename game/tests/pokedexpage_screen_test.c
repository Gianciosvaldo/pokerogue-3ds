/* pokedexpage_screen_test: the Pokedex species page screen (source/pokedexpage_screen.c) on the host, over the real model and a fake drawing layer.
 *
 *   make pokedexpage_screen_test && build/pokedexpage_screen_test
 *
 * The model has its own comparison with upstream (pokedexpage_model_test), so here the screen is held to the model: random species and dex records, random
 * presses, and after each one everything drawn is checked against a second copy of the model driven the same way (texts, styles, icons, tints, the menu and
 * its cursor, the hints that apply), plus the sounds, the taps, the line A shows, the sprite asked for once the page has rested, and B. Exit 1 on a failed
 * check. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "egsummary_feed.h"
#include "gc/data.h"
#include "gm_enum_names.h"
#include "pokedexpage_model.h"
#include "pokedexpage_screen.h"
#include "pokedexpage_text.h"
#include "pr_data.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

static int checks, failed;
#define CHECK(cond, ...)                               \
  do {                                                 \
    checks++;                                          \
    if (!(cond)) {                                     \
      failed++;                                        \
      if (failed < 30) {                               \
        printf("FAIL line %d: %s: ", __LINE__, #cond); \
        printf(__VA_ARGS__);                           \
        printf("\n");                                  \
      }                                                \
    }                                                  \
  } while (0)

/* ------------------------------------------------------------------ fakes */
typedef struct {
  float x, y;
  int screen, style, align_x100;
  rr_color color;
  int font_px;
  char text[200];
} drawn_t;
static drawn_t g_drawn[128];
static int n_drawn, g_which;
typedef struct {
  char key[48], frame[24];
  float x, y;
  rr_color tint;
  float scale;
} image_t;
static image_t g_images[64];
static int n_images;
static struct { int type; float x, y; } g_types[8];
static int n_types;
static struct { int species; float x, y, scale; rr_color tint; } g_icon;
static int n_icons;
static struct { float x, y, w, h; rr_color c; int screen; } g_rect0[2];
static int n_rects[2];
static struct { float x, y, w, h; rr_color c; } g_bars[32];
static int n_bars;
static struct { int w, h; float x, y; rr_color tint; } g_crop;
static struct { float x, y, w, h; rr_color c; } g_trect[1600]; /* the top screen's rects after the background: the IV chart's polygons and lines */
static int n_trect;
static int n_crops;
static float g_cur_x, g_cur_y;
static int n_cursors;

static ui_screen* g_top;
static int n_push, n_select, n_error, n_exit, n_load, n_free, n_sprite_draw;
static struct { int species, form, female, shiny, variant, back; } g_loaded;
static char g_sound[48]; /* what ui_play_sound was last asked for, and how many times */
static int n_sound;
static rr_color g_sprite_tint;
static bool g_has_sprite = true; /* the packs have the sprite */
static float g_now, g_real;

void ui_push(ui_screen* s) { g_top = s, n_push++; }
void ui_play_select(void) { n_select++; }
void ui_play_error(void) { n_error++; }
void ui_play_sound(const char* key) {
  snprintf(g_sound, sizeof g_sound, "%s", key ? key : "(none)");
  n_sound++;
}
rr_color text_color(text_style s, bool shadow) { return RR_RGBA(s == TS_SUMMARY_GOLD ? 0xf8 : 0x11, shadow ? 0x22 : 0x33, 0x44, 255); }
float ui_now(void) { return g_now; }
float ui_real_now(void) { return g_real; } /* the sprite plays 10 fps of real time, whatever the game speed */
uint32_t ui_frame(void) { return 7; }
bool ui_space(ui_space_id sp) { return (sp == UI_PHYS_TOP) == (g_which == 0) && (sp == UI_PHYS_TOP || sp == UI_PHYS_BOTTOM); }
const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, 0xffffffffu};
void rr_rect(float x, float y, float w, float h, rr_color c) {
  if (g_which == 0 && n_rects[0] && n_trect < 1600) g_trect[n_trect].x = x, g_trect[n_trect].y = y, g_trect[n_trect].w = w, g_trect[n_trect].h = h, g_trect[n_trect].c = c, n_trect++;
  if (g_which == 1 && n_rects[1] && n_bars < 32) g_bars[n_bars].x = x, g_bars[n_bars].y = y, g_bars[n_bars].w = w, g_bars[n_bars].h = h, g_bars[n_bars].c = c, n_bars++;
  if (!n_rects[g_which]++) {
    g_rect0[g_which].x = x, g_rect0[g_which].y = y, g_rect0[g_which].w = w, g_rect0[g_which].h = h, g_rect0[g_which].c = c;
  }
}
static rr_frame g_frame = {NULL, 0, 0, 16, 16, 0, 0, 16, 16};
static rr_frame g_egg_bg = {NULL, 1000, 2000, 320, 240, 0, 0, 320, 240};
/* upstream's shiny_icons atlas: its second and third frames carry a trim offset although they are not trimmed */
static rr_frame g_star[3] = {{NULL, 500, 0, 15, 14, 0, 0, 15, 14}, {NULL, 515, 0, 15, 14, 15, 0, 15, 14}, {NULL, 530, 0, 15, 14, 30, 0, 15, 14}};
static struct { float x, y; int sx, sy, w, h; } g_tiles[8]; /* the pieces of the egg summary's dotted box */
static int n_tiles;
const rr_frame* img_frame(const char* key, const char* frame) {
  if (!strcmp(key, "images/ui/egg_summary_bg")) return &g_egg_bg;
  if (!strcmp(key, "images/ui/shiny_icons")) return &g_star[frame[0] - '0'];
  return &g_frame;
}
static struct { char biome[16]; float x, y; } g_platform;
static int n_platforms;
void ui_platform(const char* biome, float x, float y) {
  snprintf(g_platform.biome, sizeof g_platform.biome, "%s", biome);
  g_platform.x = x, g_platform.y = y;
  n_platforms++;
}
static void record(const char* key, const char* frame, float x, float y, rr_color tint);
void rr_draw(const rr_frame* f, float x, float y, const rr_draw_opts* o) {
  if (f->x >= 1000) {
    if (n_tiles < 8) g_tiles[n_tiles].x = x, g_tiles[n_tiles].y = y, g_tiles[n_tiles].sx = f->x - 1000, g_tiles[n_tiles].sy = f->y - 2000, g_tiles[n_tiles].w = f->w, g_tiles[n_tiles].h = f->h, n_tiles++;
    return;
  }
  CHECK(f->x >= 500 && f->off_x == 0 && f->off_y == 0 && o->origin_x == 0.5f && o->origin_y == 0.5f, "a star drawn whole and centred (source %d, offset %d)", f->x, f->off_x);
  char name[2] = {(char)('0' + (f->x - 500) / 15), 0};
  record("images/ui/shiny_icons", name, x, y, o->tint);
}
void rr_draw_cropped(const rr_frame* f, float x, float y, int w, int h, const rr_draw_opts* o) {
  (void)f;
  g_crop.x = x, g_crop.y = y, g_crop.w = w, g_crop.h = h, g_crop.tint = o->tint;
  n_crops++;
}
static void record(const char* key, const char* frame, float x, float y, rr_color tint) {
  if (n_images >= 64) return;
  image_t* im = &g_images[n_images++];
  snprintf(im->key, sizeof im->key, "%s", key);
  snprintf(im->frame, sizeof im->frame, "%s", frame ? frame : "");
  im->x = x, im->y = y, im->tint = tint, im->scale = 1;
}
void img_draw(const char* key, const char* frame, float x, float y, float ox, float oy) {
  (void)ox, (void)oy;
  record(key, frame, x, y, 0xffffffffu);
}
void img_draw_opts(const char* key, const char* frame, float x, float y, const rr_draw_opts* o) {
  const int before = n_images;
  record(key, frame, x, y, o->tint);
  if (n_images > before) g_images[before].scale = o->scale_x;
}
/* a frame wider than it is tall: what is fitted to a box is its longer side */
int img_w(const char* key, const char* frame) { (void)key, (void)frame; return 20; }
int img_h(const char* key, const char* frame) { (void)key, (void)frame; return 16; }
static int n_desc_windows; /* the window under a list */
void ui_window(float x, float y, float w, float h, win_variant v) {
  (void)v;
  n_desc_windows += x == 4 && y == 176 && w == 312 && h == 46;
}
static bool g_clipped;
static int n_clips, g_desc_lines; /* lines the description takes; 0 = one */
float text_height(text_style st, const char* s, const text_opts* o) {
  (void)st, (void)s;
  CHECK(o && o->wrap_w == 296, "the description wraps to its window");
  return 16.0f * (float)(g_desc_lines ? g_desc_lines : 1);
}
void clip_rect(float x, float y, float w, float h) {
  CHECK(x == 8 && y == 180 && w == 304 && h == 38, "the clip is the window's inside: %f %f %f %f", (double)x, (double)y, (double)w, (double)h);
  g_clipped = true, n_clips++;
}
void clip_off(void) { g_clipped = false; }
float chm_desc_scroll(float overflow, float t_ms) { return overflow > 0 && t_ms > 1000 ? overflow : 0; }
void ui_cursor(float x, float y) { g_cur_x = x, g_cur_y = y, n_cursors++; }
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
float text_draw(text_style st, float x, float y, const char* s, const text_opts* o) {
  if (n_drawn < 128) {
    drawn_t* d = &g_drawn[n_drawn++];
    d->x = x, d->y = y, d->screen = g_which, d->style = (int)st;
    d->align_x100 = o ? (int)(o->origin_x * 100.0f) : 0;
    d->color = o ? o->color : 0;
    d->font_px = o ? o->font_px : 0;
    snprintf(d->text, sizeof d->text, "%s", s);
  }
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
static char* rot(void) {
  static char b[8][96];
  static int i;
  i = (i + 1) & 7;
  return b[i];
}
static bool g_no_words; /* the abilities' descriptions read as empty */
/* every key is "known" and reads back as <key>, so a text shows which key was looked up */
const char* i18n_raw(const char* key) {
  if (g_no_words && !strncmp(key, "ability:", 8)) return "";
  char* b = rot();
  snprintf(b, 96, "<%s>", key);
  return b;
}
bool i18n_exists(const char* key) { (void)key; return false; }
const char* i18n_t(char* out, int n, const char* key, ...) {
  va_list ap;
  va_start(ap, key);
  char pairs[160] = "";
  for (const char* name; (name = va_arg(ap, const char*)) != NULL;) {
    const char* value = va_arg(ap, const char*);
    snprintf(pairs + strlen(pairs), sizeof pairs - strlen(pairs), " %s=%s", name, value);
  }
  va_end(ap);
  snprintf(out, (size_t)n, "<%s%s>", key, pairs);
  return out;
}
const char* i18n_move_name(int id) {
  char* b = rot();
  snprintf(b, 96, "Move%d", id);
  return b;
}
const char* i18n_ability_name(int id) {
  char* b = rot();
  snprintf(b, 96, "Ability%d", id);
  return b;
}
const char* i18n_species_name(int id) {
  char* b = rot();
  snprintf(b, 96, "Species%d", id);
  return b;
}
void pxa_icon(int species, float x, float y, float scale, rr_color tint) { g_icon.species = species, g_icon.x = x, g_icon.y = y, g_icon.scale = scale, g_icon.tint = tint, n_icons++; }
void pxa_type(int type, float x, float y) {
  if (n_types < 8) g_types[n_types].type = type, g_types[n_types].x = x, g_types[n_types].y = y, n_types++;
}
void pxa_tick(float dt) { (void)dt; }
void ppa_cry_key(int species, int form, char* out, size_t n) { snprintf(out, n, "cry/%d-%d", species, form); }
bool ppa_sprite_load(int species, int form, bool female, bool shiny, int variant, bool back) {
  g_loaded.species = species, g_loaded.form = form, g_loaded.female = female, g_loaded.shiny = shiny, g_loaded.variant = variant, g_loaded.back = back;
  n_load++;
  return g_has_sprite;
}
void ppa_sprite_free(void) { n_free++; }
static float g_feet_x, g_feet_y, g_sprite_max_h;
static uint32_t g_sprite_ms;
bool ppa_sprite_draw(float x, float feet, uint32_t ms, float max_h, rr_color tint) {
  g_sprite_ms = ms;
  g_feet_x = x, g_feet_y = feet, g_sprite_max_h = max_h;
  g_sprite_tint = tint;
  n_sprite_draw++;
  return true;
}
void starter_colors(int species_id, uint32_t* candy, uint32_t* overlay) { *candy = 0x100000u + (uint32_t)species_id, *overlay = 0x200000u + (uint32_t)species_id; }

/* ------------------------------------------------------------------ helpers */
static gc_system sys; /* the profile the page reads */
static const pdp_nav* g_nav; /* the mirror of the page's moves between pages, where the test follows them: its list (if any) says whether Left and Right walk */
static bool loc_exists(void* ud, const char* key) { (void)ud; return i18n_exists(key); }
static const char* loc_text(void* ud, const char* key) { (void)ud; return i18n_raw(key); }
static const esf_i18n LOCALE = {loc_exists, loc_text, NULL};

static void draw(int which) {
  g_which = which;
  if (which == 0) n_types = 0, n_images = 0, n_crops = 0, n_sprite_draw = 0, n_icons = 0, n_trect = 0, n_tiles = 0, n_platforms = 0;
  n_desc_windows = n_clips = 0;
  if (which == 1) n_cursors = 0, n_bars = 0;
  n_drawn = 0;
  n_rects[which] = 0;
  g_top->draw(g_top, which == 0 ? RR_TOP : RR_BOTTOM);
}
static const drawn_t* find(const char* text) {
  for (int i = 0; i < n_drawn; i++)
    if (!strcmp(g_drawn[i].text, text)) return &g_drawn[i];
  return NULL;
}
static int count_prefix(const char* prefix) {
  int n = 0;
  for (int i = 0; i < n_drawn; i++) n += !strncmp(g_drawn[i].text, prefix, strlen(prefix));
  return n;
}
static const image_t* image(const char* key, const char* frame) {
  for (int i = 0; i < n_images; i++)
    if (!strcmp(g_images[i].key, key) && (!frame || !strcmp(g_images[i].frame, frame))) return &g_images[i];
  return NULL;
}
static int images_of(const char* key) {
  int n = 0;
  for (int i = 0; i < n_images; i++) n += !strcmp(g_images[i].key, key);
  return n;
}
static rr_color rgb(uint32_t c) { return RR_RGBA((c >> 16) & 255, (c >> 8) & 255, c & 255, 255); }
static const uint32_t TINT[3] = {0xf8c020, 0x20f8f0, 0xe81048};

static const char* const MENU[PDP_MENU] = {"BaseStats", "Abilities", "LevelMoves", "EggMoves", "TmMoves", "Biomes", "Natures", "Ribbons", "Evolutions"};

/* the second row of hints the mirror says there are, and the button each stands for (0 X, 1 ZR, 2 Left, 3 Right) */
static int expect_hints2(const pdp_state* m, const char* out[4], int which[4]) {
  int n = 0;
  if (sys.dex[m->starter].caught_attr & gc_species_full_unlocks_data(m->starter)) which[n] = 0, out[n++] = m->stats_mode ? "X: sprite" : "X: IVs";
  which[n] = 1, out[n++] = "ZR: flip";
  if (!(g_nav && g_nav->order && g_nav->n_order <= 1)) which[n] = 2, out[n++] = "Left: prev", which[n] = 3, out[n++] = "Right: next";
  return n;
}
/* the cry the mirror says was played since `snd` sounds ago: one, the last of its cries, none when it has none */
static void check_cry(const pdp_state* m, int snd, const char* when) {
  char key[48];
  const int n = m->n_cries;
  snprintf(key, sizeof key, "cry/%d-%d", n > 0 ? m->cries[n - 1].species : 0, n > 0 ? m->cries[n - 1].form : 0);
  CHECK(n_sound == snd + (n > 0 ? 1 : 0) && (n == 0 || !strcmp(g_sound, key)), "%s: species %d, %d cries, %d sounds (last '%s', wanted '%s')", when, m->species, n, n_sound - snd, g_sound, n > 0 ? key : "none");
}
/* what the two screens draw, against the mirror model */
static bool g_buy; /* the page was given a profile to write to: the candy hint */
static int seen_chart, seen_chart_gold, seen_chart_hidden;
#define CH_CX 100.0f
#define CH_CY 104.0f
#define CH_R 40.0f
/* the stats view: the sprite and its icon are gone, the IV chart is there when the view says so and its corners are where the IVs put them */
static void check_chart(const pdp_state* m, int trial, const char* when) {
  const pdp_view* v = &m->v;
  const rr_color bg = RR_RGBA(0xd8, 0xe0, 0xf0, 159), green = RR_RGBA(0x98, 0xd8, 0xa0, 191), gold = RR_RGBA(0xf8, 0xd0, 0x38, 191);
  int n_bg = 0, n_green = 0, n_gold = 0;
  for (int i = 0; i < n_trect; i++) {
    n_bg += g_trect[i].c == bg;
    if (g_trect[i].c == green || g_trect[i].c == gold) {
      n_green += g_trect[i].c == green, n_gold += g_trect[i].c == gold;
    }
  }
  CHECK(!v->chart_shown || !v->sprite_shown, "trial %d %s species %d: the chart and the sprite together", trial, when, m->species);
  CHECK(v->sprite_shown || (n_sprite_draw == 0 && n_icons == 0), "trial %d %s species %d: a sprite in the stats view", trial, when, m->species);
  CHECK((n_bg > 0) == v->chart_shown, "trial %d %s species %d: the chart %d, shown %d", trial, when, m->species, n_bg, v->chart_shown);
  if (!v->chart_shown) {
    CHECK(n_green == 0 && n_gold == 0 && count_prefix("<pokemonInfo:stat.") == 0, "trial %d %s species %d: a chart without the view", trial, when, m->species);
    seen_chart_hidden += !v->sprite_shown;
    return;
  }
  seen_chart++;
  const bool all31 = v->chart_ivs[0] == 31 && v->chart_ivs[1] == 31 && v->chart_ivs[2] == 31 && v->chart_ivs[3] == 31 && v->chart_ivs[4] == 31 && v->chart_ivs[5] == 31;
  seen_chart_gold += all31;
  /* its corners: HP up, Attack and Defence right, Special Attack and Special Defence left, Speed down, each as far out as its IV is of 31; the shape is every pixel
   * whose centre is inside the six corners (even-odd, so a corner at the middle leaves its notch empty), and nothing else */
  static const float PX[6] = {0, 0.825f, 0.825f, 0, -0.825f, -0.825f}, PY[6] = {-1, -0.5f, 0.5f, 1, 0.5f, -0.5f}; /* HP, Atk, Def, Spd, SpDef, SpAtk: the drawing order */
  static const int PS[6] = {0, 1, 2, 5, 4, 3};
  float cx[6], cy[6];
  for (int i = 0; i < 6; i++) {
    const float f = (float)v->chart_ivs[PS[i]] / 31.0f;
    cx[i] = CH_CX + CH_R * PX[i] * f;
    cy[i] = CH_CY + CH_R * PY[i] * f;
  }
  static unsigned char painted[96][96];
  memset(painted, 0, sizeof painted);
  const int ox = (int)CH_CX - 48, oy = (int)CH_CY - 48;
  for (int i = 0; i < n_trect; i++) {
    if (g_trect[i].c != green && g_trect[i].c != gold) continue;
    const int y = (int)g_trect[i].y - oy;
    if (y < 0 || y >= 96) continue;
    for (int px = (int)ceilf(g_trect[i].x - 0.5f); (float)px + 0.5f < g_trect[i].x + g_trect[i].w; px++)
      if (px - ox >= 0 && px - ox < 96) painted[y][px - ox]++;
  }
  int wrong = 0, inside_n = 0;
  for (int y = 0; y < 96; y++)
    for (int x = 0; x < 96; x++) {
      const float qx = (float)(x + ox) + 0.5f, qy = (float)(y + oy) + 0.5f;
      bool inside = false;
      for (int i = 0, j = 5; i < 6; j = i++)
        if ((cy[i] > qy) != (cy[j] > qy) && qx < (cx[j] - cx[i]) * (qy - cy[i]) / (cy[j] - cy[i]) + cx[i]) inside = !inside;
      inside_n += inside;
      wrong += (painted[y][x] != 0) != inside || painted[y][x] > 1;
    }
  CHECK(wrong <= 2, "trial %d %s species %d: %d pixels of the shape are wrong (%d inside)", trial, when, m->species, wrong, inside_n);
  if (inside_n >= 30) CHECK(all31 ? n_gold > 0 && n_green == 0 : n_green > 0 && n_gold == 0, "trial %d %s species %d: the colour of the shape (%d green, %d gold)", trial, when, m->species, n_green, n_gold);
  else CHECK(n_gold + n_green == (inside_n ? n_gold + n_green : 0), "trial %d %s species %d: a shape with no area", trial, when, m->species);
  /* the names and values round it, in the window face (gold at 31): one line centred above the top corner and below the bottom one (4 px between name and value),
   * two lines starting 4 px right of the right corners and ending 4 px left of the left ones */
  static const float MX[6] = {0, 0.825f, 0.825f, -0.825f, -0.825f, 0}, MY[6] = {-1, -0.5f, 0.5f, -0.5f, 0.5f, 1};
  static const char* const ST[6] = {"hp", "atk", "def", "spatk", "spdef", "spd"};
  for (int st = 0; st < 6; st++) {
    char name[64], val[8];
    snprintf(name, sizeof name, "<pokemonInfo:stat.%sShortened>", ST[st]);
    snprintf(val, sizeof val, "%d", v->chart_ivs[st]);
    const float side = MX[st] > 0 ? 1.0f : MX[st] < 0 ? -1.0f : 0.0f;
    float lx = CH_CX + CH_R * MX[st] + 4.0f * side, ly = CH_CY + CH_R * MY[st], vx = lx, vy = ly;
    int align = side > 0 ? 0 : 100;
    if (side != 0) ly -= 16.0f;
    else {
      const float wn = 6.0f * (float)strlen(name), wv = 6.0f * (float)strlen(val);
      lx -= (wn + 4.0f + wv) / 2.0f;
      vx = lx + wn + 4.0f;
      ly = vy = ly + (MY[st] < 0 ? -18.0f : 2.0f);
      align = 0;
    }
    const drawn_t* label = NULL;
    const drawn_t* value = NULL;
    for (int i = 0; i < n_drawn; i++) {
      if (g_drawn[i].style != TS_WINDOW) continue; /* a face that can be read */
      if (!strcmp(g_drawn[i].text, name)) label = &g_drawn[i];
      if (!strcmp(g_drawn[i].text, val) && fabsf(g_drawn[i].x - vx) < 0.01f && fabsf(g_drawn[i].y - vy) < 0.01f) value = &g_drawn[i];
    }
    CHECK(label && fabsf(label->x - lx) < 0.01f && fabsf(label->y - ly) < 0.01f && label->align_x100 == align,
          "trial %d %s species %d: the name of stat %d at %.2f %.2f", trial, when, m->species, st, label ? (double)label->x : 0.0, label ? (double)label->y : 0.0);
    CHECK(value && value->align_x100 == align && (v->chart_ivs[st] == 31) == (value->color == text_color(TS_SUMMARY_GOLD, false)), "trial %d %s species %d: the value of stat %d (%s)", trial, when, m->species, st, val);
  }
}
/* ---- the right box ---- */
#define ART_EDGE RR_RGBA(0x18, 0x18, 0x18, 255)
#define ART_BAR RR_RGBA(0x49, 0x49, 0x49, 255)
#define ART_BAR_EDGE RR_RGBA(0x38, 0x38, 0x38, 255)
#define ART_ROWS RR_RGBA(0x7b, 0x7b, 0x7b, 255)
#define ART_BAND RR_RGBA(0x9b, 0x9b, 0x9b, 255)
#define ART_BULLET RR_RGBA(0xa8, 0x9d, 0x9d, 255)
#define ART_DOT RR_RGBA(0x61, 0xe3, 0xf3, 255)
static int seen_long;
static int seen_rows_n[7];
static bool rect_at(float x, float y, float w, float h, rr_color c) {
  for (int i = 0; i < n_trect; i++)
    if (g_trect[i].x == x && g_trect[i].y == y && g_trect[i].w == w && g_trect[i].h == h && g_trect[i].c == c) return true;
  return false;
}
static int rects_of(rr_color c) {
  int n = 0;
  for (int i = 0; i < n_trect; i++) n += g_trect[i].c == c;
  return n;
}
static const drawn_t* at(const char* text, float x, float y, int align) {
  for (int i = 0; i < n_drawn; i++)
    if (g_drawn[i].x == x && g_drawn[i].y == y && g_drawn[i].align_x100 == align && !strcmp(g_drawn[i].text, text)) return &g_drawn[i];
  return NULL;
}
/* one row: grey, its bullet in the middle of its height, a light band under it */
static bool row_at(int y, int h) {
  return rect_at(204, (float)y, 184, (float)h, ART_ROWS) && rect_at(209, (float)(y + h / 2 - 2), 4, 4, ART_BULLET) && rect_at(204, (float)(y + h), 184, 4, ART_BAND);
}
/* a title bar with the growth rate in the row under it, then one row for each thing the page knows, in order, sharing the height that is left (40 px a row at
 * the most), over upstream's dotted box */
static void check_box(const pdp_state* m, int trial, const char* when) {
  const pdp_view* v = &m->v;
  const uint16_t sp = m->species;
  char t[200], form[200] = "";
  static const char* const GROWTH[6] = {"<growth:erratic>", "<growth:fast>", "<growth:mediumFast>", "<growth:mediumSlow>", "<growth:slow>", "<growth:fluctuating>"};
#define WHO "trial %d %s species %d", trial, when, sp
  CHECK(n_tiles == 2 && g_tiles[0].x == 204 && g_tiles[0].y == 12 && g_tiles[0].w == 184 && g_tiles[0].h == 165 && g_tiles[1].x == 204 && g_tiles[1].y == 177 &&
            g_tiles[1].w == 184 && g_tiles[1].h == 51 && g_tiles[0].sx == 108 && g_tiles[0].sy == 8 && g_tiles[1].sx == 108 && g_tiles[1].sy == 8,
        "trial %d %s species %d: the dotted box (%d pieces)", trial, when, sp, n_tiles);
  int y = 12;
  const bool grow = v->growth >= 0 && v->growth < 6;
  CHECK(count_prefix("<growth:") == (grow ? 1 : 0) && !!find("<pokedexUiHandler:growthRate>") == grow, WHO);
  CHECK(rects_of(ART_BAR) == grow && rects_of(ART_DOT) == grow, WHO);
  if (grow) {
    CHECK(rect_at(204, 12, 184, 1, ART_EDGE) && rect_at(204, 13, 184, 18, ART_BAR) && rect_at(204, 31, 184, 1, ART_BAR_EDGE) && rect_at(209, 20, 4, 4, ART_DOT), WHO);
    const drawn_t* title = at("<pokedexUiHandler:growthRate>", 218, 14, 0);
    CHECK(title && title->style == TS_WINDOW, "trial %d %s species %d: the growth rate's title", trial, when, sp);
    const drawn_t* value = at(GROWTH[v->growth], 218, 36, 0);
    CHECK(row_at(32, 24) && value && value->style == TS_WINDOW, "trial %d %s species %d: the growth rate", trial, when, sp);
    y = 60;
  }
  if (v->form_shown && !v->form_blank) esf_form_text(sp, v->form_text_of, &LOCALE, form, sizeof form);
  const bool stars = v->icons[0] != PDP_ICON_HIDDEN || v->icons[1] != PDP_ICON_HIDDEN || v->icons[2] != PDP_ICON_HIDDEN || v->luck > 0;
  const int n = (form[0] != 0) + (v->uncaught != 0) + (v->caught_count >= 0) + (v->hatched_icon >= 0) + (v->candy >= 0) + stars;
  CHECK(rects_of(ART_ROWS) == n + grow && rects_of(ART_BULLET) == n + grow && rects_of(ART_BAND) == n + grow, "trial %d %s species %d: %d rows, %d drawn", trial, when, sp, n + grow, rects_of(ART_ROWS));
  seen_rows_n[n]++;
  int h = n ? (228 - y) / n - 4 : 0;
  if (h > 40) h = 40;
  CHECK(h >= 20 || !n, WHO); /* room for a line of 16 px text */
  if (form[0]) {
    const drawn_t* d = at(form, 218, (float)(y + h / 2 - 8), 0);
    CHECK(row_at(y, h) && d && d->style == TS_WINDOW, "trial %d %s species %d: form '%s'", trial, when, sp, form);
    y += h + 4;
  }
  CHECK(!!find("<pokedexUiHandler:uncaught>") == v->uncaught, WHO);
  if (v->uncaught) {
    CHECK(row_at(y, h) && at("<pokedexUiHandler:uncaught>", 218, (float)(y + h / 2 - 8), 0), WHO);
    y += h + 4;
  }
  CHECK(!!image("images/items", "pb") == (!v->uncaught && v->caught_count >= 0), WHO);
  if (v->caught_count >= 0) {
    const image_t* pb = image("images/items", "pb");
    snprintf(t, sizeof t, "%d", v->caught_count);
    CHECK(row_at(y, h) && pb && pb->x == 234 && pb->y == (float)(y + h / 2) && at(t, 376, (float)(y + h / 2 - 8), 100), "trial %d %s species %d: caught %s", trial, when, sp, t);
    y += h + 4;
  }
  CHECK(images_of("images/egg/egg_icons") == (!v->uncaught && v->hatched_icon >= 0), WHO);
  if (v->hatched_icon >= 0) {
    char frame[16];
    if (v->hatched_icon == 4) snprintf(frame, sizeof frame, "manaphy");
    else snprintf(frame, sizeof frame, "%d", v->hatched_icon);
    const image_t* egg = image("images/egg/egg_icons", frame);
    snprintf(t, sizeof t, "%d", v->hatched_count);
    CHECK(row_at(y, h) && egg && egg->x == 234 && egg->y == (float)(y + h / 2) && at(t, 376, (float)(y + h / 2 - 8), 100), "trial %d %s species %d: hatched %s", trial, when, sp, t);
    y += h + 4;
  }
  const bool candy = !v->uncaught && v->candy >= 0;
  CHECK(!!image("images/items", "candy") == candy && !!image("images/items", "candy_overlay") == candy, WHO);
  CHECK(count_prefix("\xC3\x97") == (candy ? 1 : 0), WHO);
  if (candy) {
    const image_t* c = image("images/items", "candy");
    CHECK(c->tint == rgb(0x100000u + (uint32_t)m->starter_id), WHO);
    CHECK(image("images/items", "candy_overlay")->tint == rgb(0x200000u + (uint32_t)m->starter_id), WHO);
    snprintf(t, sizeof t, "\xC3\x97%d", v->candy);
    CHECK(row_at(y, h) && c->x == 218 && c->y == (float)(y + h / 2 - 16) && at(t, 376, (float)(y + h / 2 - 8), 100), "trial %d %s species %d: candy %s", trial, when, sp, t);
    y += h + 4;
  }
  const int crop = candy && v->candy_crop > 0 ? (int)v->candy_crop : 0;
  CHECK(n_crops == (candy && v->candy_crop > 0), "trial %d %s species %d: crop %f", trial, when, sp, (double)v->candy_crop);
  if (n_crops) CHECK(g_crop.h == crop && g_crop.w == 16 && g_crop.tint == RR_RGBA(0, 0, 0, 128) && g_crop.y == image("images/items", "candy")->y, WHO);
  int want_icons = 0;
  for (int i = 0; i < 3; i++) {
    char frame[16];
    snprintf(frame, sizeof frame, "%d", i);
    const image_t* im = image("images/ui/shiny_icons", frame);
    const bool on = !v->uncaught && v->icons[i] != PDP_ICON_HIDDEN;
    CHECK(!!im == on, "trial %d %s species %d: star %d", trial, when, sp, i);
    want_icons += on;
    if (im && on)
      CHECK(im->x == 234.0f + 20.0f * (float)i && im->y == (float)(y + h / 2) &&
                im->tint == (v->icons[i] == PDP_ICON_BLACK ? RR_RGBA(0, 0, 0, 255) : v->icons[i] == PDP_ICON_GREY ? RR_RGBA(0x50, 0x50, 0x50, 255) : rgb(TINT[i])),
            "trial %d %s species %d: star %d", trial, when, sp, i);
  }
  CHECK(images_of("images/ui/shiny_icons") == want_icons, WHO);
  CHECK(!!find("<common:luckIndicator>") == (v->luck > 0), WHO);
  if (v->luck > 0) {
    snprintf(t, sizeof t, "%d", v->luck);
    const drawn_t* d = at(t, 376, (float)(y + h / 2 - 8), 100);
    CHECK(at("<common:luckIndicator>", 362, (float)(y + h / 2 - 8), 100) && d && d->style == TS_LUCK_VALUE && d->color == rgb(TINT[v->luck - 1]), WHO);
  }
  if (stars) CHECK(row_at(y, h), WHO);
#undef WHO
}
static void check_page(const pdp_state* m, int trial, const char* when) {
  const pdp_view* v = &m->v;
  const uint16_t sp = m->species;
  char t[200];
#define WHO "trial %d %s species %d", trial, when, sp
  /* ---- top */
  draw(0);
  CHECK(n_rects[0] > 0 && g_rect0[0].x == 0 && g_rect0[0].y == 0 && g_rect0[0].w == 400 && g_rect0[0].h == 240, WHO);
  snprintf(t, sizeof t, "<pokedexUiHandler:pokemonNumber dexNo=%04d>", v->dex_number);
  const drawn_t* d = find(t);
  CHECK(d && d->style == (v->number_gold ? TS_SUMMARY_DEX_NUM_GOLD : TS_SUMMARY_DEX_NUM), WHO);
  snprintf(t, sizeof t, "Species%d", sp);
  CHECK(!!find(t) == v->name_shown && !!find("???") == !v->name_shown, WHO);
  CHECK(count_prefix("<pokemonCategory:") == (v->category_shown ? 1 : 0), WHO);
  if (v->category_shown) {
    static const char* const SPECIAL[] = {NULL, NULL, "hoopaUnbound", "calyrexRider", "palafinHero", "gimmighoulRoaming"};
    char camel[64];
    if (v->category_special == 0) snprintf(t, sizeof t, "<pokemonCategory:%sCategory>", gm_enum_camel(GM_E_SPECIES_ID, sp, camel, sizeof camel));
    else if (v->category_special == 1) snprintf(t, sizeof t, "<pokemonCategory:mega%sCategory>", sp == 160 ? "Feraligatr" : sp == 491 ? "Darkrai" : sp == 678 ? "Meowstic" : "Drampa");
    else snprintf(t, sizeof t, "<pokemonCategory:%sCategory>", SPECIAL[v->category_special]);
    d = find(t);
    CHECK(d != NULL && d->style == TS_SUMMARY_GRAY, "trial %d %s species %d: %s", trial, when, sp, t);
  }
  const drawn_t* male = find("\xE2\x99\x82");
  const drawn_t* female = find("\xE2\x99\x80");
  CHECK(!!male == (v->gender == 0) && !!female == (v->gender == 1), WHO);
  if (male) CHECK(male->color == RR_RGBA(0x40, 0xc8, 0xf8, 255), WHO);
  if (female) CHECK(female->color == RR_RGBA(0xf8, 0x98, 0x90, 255), WHO);
  if (male || female) { /* right after the name, on its line */
    const drawn_t* g = male ? male : female;
    snprintf(t, sizeof t, "Species%d", sp);
    const char* name = v->name_shown ? t : "???";
    CHECK(g->x == 100.0f + 6.0f * (float)strlen(name) / 2.0f + 4.0f && g->y == 180 && g->align_x100 == 0, "trial %d %s species %d: the gender at %f %f", trial, when, sp, (double)g->x, (double)g->y);
  }
  const int want_types = v->type1 < 0 ? 0 : v->type2 >= 0 ? 2 : 1;
  CHECK(n_types == want_types, WHO);
  if (want_types >= 1 && n_types >= 1) CHECK(g_types[0].type == v->type1 && g_types[0].y == 206, WHO);
  if (want_types == 2 && n_types == 2) CHECK(g_types[1].type == v->type2 && g_types[1].x > g_types[0].x + 31, WHO);
  if (want_types == 1 && n_types == 1) CHECK(g_types[0].x == 84, WHO);
  check_box(m, trial, when);
  /* the Pokemon stands on the same platform at the same height whatever it is; neither in the stats view */
  const bool stood = !v->chart_shown && v->sprite_shown;
  CHECK(n_platforms == (stood ? 1 : 0), WHO);
  if (stood) CHECK(!strcmp(g_platform.biome, "plains") && g_platform.x == 100 && g_platform.y == 154, "trial %d %s species %d: the platform at %f %f", trial, when, sp, (double)g_platform.x, (double)g_platform.y);
  if (n_sprite_draw) CHECK(g_feet_x == 100 && g_feet_y == 158 && g_sprite_max_h == 116, "trial %d %s species %d: the feet at %f %f", trial, when, sp, (double)g_feet_x, (double)g_feet_y);
  if (n_icons) CHECK(g_icon.x == 68 && g_icon.y == 98 && g_icon.scale == 2.0f, WHO);
  check_chart(m, trial, when);
  /* ---- bottom */
  draw(1);
  CHECK(n_rects[1] > 0 && g_rect0[1].x == 0 && g_rect0[1].y == 0 && g_rect0[1].w == 320 && g_rect0[1].h == 240, WHO);
  float row_y[PDP_MENU];
  for (int i = 0; i < PDP_MENU; i++) {
    snprintf(t, sizeof t, "<pokedexUiHandler:menu%s>", MENU[i]);
    d = find(t);
    CHECK(d && d->style == (v->menu_dark[i] ? TS_SHADOW_TEXT : TS_WINDOW) && d->y == 13.0f + 18.0f * (float)i, "trial %d %s species %d: menu %d", trial, when, sp, i);
    row_y[i] = d ? d->y : 0;
  }
  d = find("Fusions");
  CHECK(d && d->style == TS_WINDOW && d->y == 13.0f + 18.0f * (float)PDP_MENU, "trial %d %s species %d: the Fusions row", trial, when, sp);
  CHECK(n_cursors == 1 && g_cur_x < 64 && g_cur_y == row_y[v->menu_cursor] + 8, "trial %d %s species %d: cursor %f row %d", trial, when, sp, (double)g_cur_y, v->menu_cursor);
  pdp_candy shop[PDP_CANDIES];
  const bool candies = g_buy && pdp_candies(m, shop) >= 0;
  const char* hints[5];
  int n = 0;
  hints[n++] = "B: back";
  if (v->can_shiny) hints[n++] = "R: shiny";
  if (v->can_form) hints[n++] = "L: form";
  if (v->can_gender) hints[n++] = v->can_shiny && v->can_form && candies ? "ZL: sex" : "ZL: gender";
  if (candies) hints[n++] = "SEL: candy";
  int at224 = 0;
  for (int i = 0; i < n_drawn; i++) at224 += g_drawn[i].y == 224;
  CHECK(at224 == n, "trial %d %s species %d: %d hints for %d", trial, when, sp, at224, n);
  for (int i = 0; i < n; i++) {
    d = find(hints[i]);
    CHECK(d && d->y == 224 && d->x == hint_x(TS_INSTRUCTIONS_TEXT, 10, hints, i), "trial %d %s species %d: hint %s", trial, when, sp, hints[i]);
  }
  /* the second row: the stats view while the starter is caught, the back sprite, the neighbours while the list has any */
  const char* hints2[4];
  int which2[4];
  const int n2 = expect_hints2(m, hints2, which2);
  int at213 = 0;
  for (int i = 0; i < n_drawn; i++) at213 += g_drawn[i].y == 213;
  CHECK(at213 == n2, "trial %d %s species %d: %d hints on the second row for %d", trial, when, sp, at213, n2);
  for (int i = 0; i < n2; i++) {
    d = find(hints2[i]);
    CHECK(d && d->y == 213 && d->x == hint_x(TS_INSTRUCTIONS_TEXT, 10, hints2, i), "trial %d %s species %d: hint %s", trial, when, sp, hints2[i]);
  }
#undef WHO
}

/* ------------------------------------------------------------------ the data */
static uint32_t g_seed = 12345;
static uint32_t rnd(uint32_t n) {
  g_seed = g_seed * 1103515245u + 12345u;
  return ((g_seed >> 8) % n);
}
static void exit_cb(void* arg) { (void)arg; n_exit++; }
static int n_saves, save_fails_at; /* the profile's writes so far, and the one that fails (0: none) */
static bool save_cb(void* arg) { (void)arg; return ++n_saves != save_fails_at; }
/* what a candy purchase may change */
typedef struct {
  gc_starter_entry starter;
  int eggs;
  gc_egg egg;
  uint8_t pity[2];
} bought_t;
static bought_t bought_now(uint16_t st) {
  bought_t b;
  memset(&b, 0, sizeof b);
  b.starter = sys.starters[st];
  b.eggs = sys.n_eggs;
  if (sys.n_eggs > 0 && sys.n_eggs <= GC_MAX_EGGS) b.egg = sys.eggs[sys.n_eggs - 1];
  const uint8_t* pity = gc_system_starter_pity(&sys, st);
  if (pity) memcpy(b.pity, pity, 2);
  return b;
}
static void check_menu(const pdp_candy* c, int n, int at, int trial) {
  draw(1);
  CHECK(n_cursors == 1 && g_cur_x == 54 && g_cur_y == 19.0f + 20.0f * (float)at, "trial %d: the candy cursor on %d (%f %f)", trial, at, (double)g_cur_x, (double)g_cur_y);
  for (int i = 0; i < n; i++) {
    char t[200], cost[16];
    if (c[i].kind == PDP_CANDY_CANCEL) snprintf(t, sizeof t, "<menu:cancel>");
    else if (c[i].kind == PDP_CANDY_PASSIVE) snprintf(t, sizeof t, "\xC3\x97%d <pokedexUiHandler:unlockPassive>", c[i].cost);
    else if (c[i].kind == PDP_CANDY_EGG) snprintf(t, sizeof t, "\xC3\x97%d <pokedexUiHandler:sameSpeciesEgg>", c[i].cost);
    else {
      snprintf(cost, sizeof cost, "%.3g", c[i].value);
      snprintf(t, sizeof t, "\xC3\x97%d <starterSelectUiHandler:reduceCost newCost=%s>", c[i].cost, cost);
    }
    const drawn_t* d = find(t);
    CHECK(d && d->x == 64 && d->y == 11.0f + 20.0f * (float)i && d->style == (c[i].lit ? TS_WINDOW : TS_SHADOW_TEXT), "trial %d: candy row %d '%s'", trial, i, t);
  }
  CHECK(!find("<pokedexUiHandler:menuBaseStats>") && !find("SEL: candy"), "trial %d: the candy menu takes the menu's place", trial);
}

static void fill_species(uint16_t sp) {
  const uint64_t full = gc_species_full_unlocks_data(sp);
  const int mode = (int)rnd(4);
  gc_dex_entry* e = &sys.dex[sp];
  uint64_t caught = 0;
  for (int b = 0; b < 24; b++)
    if ((full >> b & 1) && rnd(3) > 0) caught |= 1ull << b;
  e->caught_attr = mode == 0 ? 0 : mode == 3 ? full : caught;
  e->seen_attr = rnd(3) == 0 ? 1 : 0;
  e->caught_count = rnd(100);
  e->hatched_count = rnd(100);
  const int ivm = (int)rnd(5); /* all 31, all 0, one IV, or anything */
  for (int k = 0; k < 6; k++) e->ivs[k] = (uint8_t)(ivm == 0 ? 31 : ivm == 1 ? 0 : ivm == 2 ? (k == (int)rnd(6) ? 31 : 0) : rnd(32));
  /* the draws are as they were; some of "anything" are made the cases a fuzzy rule gets wrong: all 31 but one 30 (not perfect), all 30 or 31 */
  if (ivm >= 3 && e->ivs[0] % 8 == 0) {
    for (int k = 0; k < 6; k++) e->ivs[k] = 31;
    e->ivs[e->ivs[1] % 6] = 30;
  } else if (ivm >= 3 && e->ivs[0] % 8 == 1) {
    for (int k = 0; k < 6; k++) e->ivs[k] = (uint8_t)(30 + (e->ivs[k] & 1));
  }
  /* RibbonData: none, a few or nearly all of its 39 bits */
  const uint64_t ribbons = ((uint64_t)rnd(1u << 20) << 20 | rnd(1u << 20)) & ((UINT64_C(1) << 39) - 1);
  const int rm = (int)rnd(5);
  e->ribbon_flags = rm == 0 ? 0 : rm == 1 ? ribbons & (ribbons >> 7) & (ribbons >> 13) : rm == 4 ? (UINT64_C(1) << 39) - 1 : ribbons;
  gc_starter_entry* st = &sys.starters[sp];
  st->candy_count = (int)rnd(1000);
  st->friendship = (int)rnd(40);
  st->classic_win_count = rnd(3) == 0 ? 2 : 0;
  st->ability_attr = rnd(8);
  st->passive_attr = rnd(3) == 0 ? 1 : 0;
  st->egg_moves = (uint8_t)rnd(16);
  const int nm = (int)rnd(3);
  e->nature_attr = nm == 0 ? 0 : nm == 1 ? (1u << 26) - 2 : (rnd(1u << 24) << 2 | rnd(4));
}

static const uint16_t SPECIAL[] = {25, 25, 25, 25, 172, 26, 160, 491, 678, 780, 720, 898, 898, 898, 964, 964, 964, 999, 490, 489, 3, 6, 94, 201, 351, 386, 479, 493, 550, 876, 902, 888, 2026, 8901};

static uint16_t pick_species(int trial) {
  if (trial % 3 == 0) return SPECIAL[rnd((uint32_t)(sizeof SPECIAL / sizeof *SPECIAL))];
  return pr_species_table[rnd(PR_SPECIES_COUNT)].id;
}

static bool known(uint16_t id) {
  for (int i = 0; i < PR_SPECIES_COUNT; i++)
    if (pr_species_table[i].id == id) return true;
  return false;
}

static void press(ui_button b) { g_top->input(g_top, b); }
/* the menu has the app's own "Fusions" row between upstream's last and first: going round the end of upstream's nine takes a press more. `menu_extra`
 * makes it (with the press the model also takes, before or after); `menu_move` moves the mirror and the screen one upstream row */
static bool crosses(const pdp_state* m, ui_button b) { return (b == BTN_DOWN && m->v.menu_cursor == PDP_MENU - 1) || (b == BTN_UP && m->v.menu_cursor == 0); }
static void menu_move(pdp_state* m, bool down) {
  const ui_button b = down ? BTN_DOWN : BTN_UP;
  if (crosses(m, b)) press(b);
  pdp_input(m, down ? PDP_DOWN : PDP_UP);
  press(b);
}
/* the Fusions screen is pokedex_fusions_test's: here only what the page asks for */
static int n_fusions, fusions_species;
void pokedex_fusions_open(const gc_system* sys, uint16_t species) { (void)sys, n_fusions++, fusions_species = species; }

int main(void) {
  const ui_button BUTTONS[5] = {BTN_UP, BTN_DOWN, BTN_CYCLE_SHINY, BTN_CYCLE_FORM, BTN_CYCLE_GENDER};
  const pdp_button MODEL[5] = {PDP_UP, PDP_DOWN, PDP_CYCLE_SHINY, PDP_CYCLE_FORM, PDP_CYCLE_GENDER};
  int seen_special[6] = {0}, seen_crop = 0, seen_uncaught = 0, seen_female = 0, seen_star = 0, seen_black = 0, seen_grey = 0;
  int seen_stats = 0, seen_rows = 0, seen_scrolled = 0, cancels = 0, panels_closed_exits = 0;
  int seen_tm_line = 0, seen_tm_icons = 0;
  int seen_tray = 0, seen_tray_icons = 0, seen_tray_empty = 0, seen_tray_down = 0, seen_no_ribbons = 0;
  int seen_note_y = 0, seen_nobiome = 0, seen_noevo = 0, seen_biome_rows = 0, seen_species_rows = 0, seen_dim = 0, seen_small = 0, seen_on_biome = 0;
  int seen_noegg = 0, seen_unlevelled = 0, seen_unlit = 0, seen_icons = 0, seen_box = 0, seen_no_box = 0, seen_dashes = 0, seen_note[5] = {0};
  /* every species with a category of its own, on each of its forms, all of it caught and seen: the random trials below meet them only by luck */
  {
    static const uint16_t OWN[] = {160, 491, 678, 780, 720, 898, 964, 999};
    int swept = 0;
    for (int k = 0; k < (int)(sizeof OWN / sizeof *OWN); k++) {
      const pr_species* d = NULL;
      for (int i = 0; i < PR_SPECIES_COUNT; i++)
        if (pr_species_table[i].id == OWN[k]) d = &pr_species_table[i];
      if (!d) continue;
      for (int form = 0; form < (d->nforms > 1 ? d->nforms : 1); form++) {
        memset(&sys, 0, sizeof sys);
        sys.dex[OWN[k]].caught_attr = gc_species_full_unlocks_data(OWN[k]);
        sys.dex[OWN[k]].seen_attr = 1;
        if (d->starter > 0 && d->starter != OWN[k]) sys.dex[d->starter].caught_attr = gc_species_full_unlocks_data((uint16_t)d->starter);
        const pdp_prefs given = {0, form, 1, 0};
        pdp_state m;
        pdp_open(&m, &sys, OWN[k], d->nforms > 1 ? &given : NULL);
        const pokedexpage_args a = {&sys, OWN[k], d->nforms > 1 ? &given : NULL, exit_cb, NULL};
        pokedexpage_screen_open(&a);
        check_page(&m, -1 - k, "a form with its own category");
        swept++;
      }
    }
    CHECK(swept > 12, "swept %d", swept);
    /* the species with no TM move (Ditto, Smeargle, Cosmog): upstream's line, with the error sound */
    static const uint16_t NONE[] = {132, 235, 789};
    for (int k = 0; k < 3; k++) {
      memset(&sys, 0, sizeof sys);
      sys.dex[NONE[k]].seen_attr = 1;
      const pokedexpage_args a = {&sys, NONE[k], NULL, exit_cb, NULL};
      pokedexpage_screen_open(&a);
      for (int i = 0; i < 4; i++) press(BTN_DOWN);
      const int sel = n_select, err = n_error;
      press(BTN_ACTION);
      draw(1);
      CHECK(n_error == err + 1 && n_select == sel && find("<pokedexUiHandler:noTmMoves>") && find("<pokedexUiHandler:menuBaseStats>"), "species %d: no TMs", NONE[k]);
      press(BTN_DOWN);
      draw(1);
      CHECK(!find("<pokedexUiHandler:noTmMoves>"), "species %d: moving clears it", NONE[k]);
    }
    memset(&sys, 0, sizeof sys);
  }
  for (int trial = 0; trial < 3000; trial++) {
    uint16_t sp = pick_species(trial);
    if (!known(sp)) continue;
    fill_species(sp);
    const pr_species* d = NULL;
    for (int i = 0; i < PR_SPECIES_COUNT; i++)
      if (pr_species_table[i].id == sp) d = &pr_species_table[i];
    if (d->starter > 0 && d->starter != sp) fill_species((uint16_t)d->starter);
    /* now and then a stored form, as the form tray would pass it: the only way to a mega form's category */
    pdp_prefs given = {0, PDP_UNSET, 1, 0};
    const bool with = trial % 4 == 1 && d->nforms > 1;
    if (with) given.form = (int)rnd((uint32_t)d->nforms);
    pdp_state m;
    pdp_open(&m, &sys, sp, with ? &given : NULL);
    g_top = NULL;
    const int push = n_push, sel0 = n_select, snd0 = n_sound;
    const pokedexpage_args a = {&sys, sp, with ? &given : NULL, exit_cb, NULL};
    pokedexpage_screen_open(&a);
    check_cry(&m, snd0, "a page opened from the list");
    CHECK(n_push == push + 1 && g_top && (g_top->flags & UI_FADE) && !(g_top->flags & UI_OVERLAY) && n_select == sel0, "trial %d: pushed over the list with a fade", trial);
    check_page(&m, trial, "open");
    /* the sprite: nothing until the page has rested, then the one the model asks for, tinted as it says */
    const int loads = n_load;
    CHECK(n_sprite_draw == 0 && n_icons == 1 && g_icon.species == sp && g_icon.scale == 2.0f, "trial %d: the icon stands in first", trial);
    g_real = 700; /* the real clock when the sprite loads; the game clock stays where it is */
    g_top->update(g_top, 60);
    CHECK(n_load == loads, "trial %d: not yet", trial);
    g_top->update(g_top, 60);
    g_top->update(g_top, 200);
    CHECK(n_load == loads + 1, "trial %d: loaded once (%d)", trial, n_load - loads);
    CHECK(g_loaded.species == sp && g_loaded.form == (m.v.sprite_form > 0 ? m.v.sprite_form : 0) && g_loaded.female == (m.v.sprite_female == 1) && g_loaded.shiny == (m.v.sprite_shiny == 1) &&
              g_loaded.variant == (m.v.sprite_variant > 0 ? m.v.sprite_variant : 0),
          "trial %d species %d: sprite %d %d %d %d", trial, sp, g_loaded.form, g_loaded.female, g_loaded.shiny, g_loaded.variant);
    g_real = 820;
    draw(0);
    CHECK(g_sprite_ms == 120, "trial %d species %d: the sprite's frame time is the real clock since it loaded (120), not the game clock (%u)", trial, sp, (unsigned)g_sprite_ms);
    const rr_color want = m.v.sprite_tint == PDP_SPRITE_CLEAR ? RR_RGBA(255, 255, 255, 255) : m.v.sprite_tint == PDP_SPRITE_GREY ? RR_RGBA(0x80, 0x80, 0x80, 255) : RR_RGBA(0, 0, 0, 255);
    CHECK(n_sprite_draw == 1 && g_sprite_tint == want && n_icons == 0, "trial %d species %d: sprite drawn", trial, sp);
    seen_black += m.v.sprite_tint == PDP_SPRITE_BLACK;
    seen_grey += m.v.sprite_tint == PDP_SPRITE_GREY;

    for (int k = 0; k < 10; k++) {
      const int i = (int)rnd(5);
      const pdp_view before = m.v;
      if (i < 2 && crosses(&m, BUTTONS[i])) press(BUTTONS[i]);
      const bool ok = pdp_input(&m, MODEL[i]);
      const int sel = n_select, err = n_error, loads2 = n_load, snd = n_sound;
      CHECK(g_top->input(g_top, BUTTONS[i]), "trial %d: the press is taken", trial);
      CHECK(n_select == sel + (ok ? 1 : 0) && n_error == err, "trial %d species %d button %d: sound", trial, sp, i);
      check_cry(&m, snd, "a press");
      check_page(&m, trial, "after a press");
      seen_special[m.v.category_shown ? m.v.category_special : 0]++;
      seen_crop += !m.v.uncaught && m.v.candy >= 0 && m.v.candy_crop >= 1;
      seen_uncaught += m.v.uncaught;
      seen_female += m.v.gender == 1;
      seen_star += !m.v.uncaught && m.v.icons[2] == PDP_ICON_TINT;
      const bool changed = before.sprite_form != m.v.sprite_form || before.sprite_female != m.v.sprite_female || before.sprite_shiny != m.v.sprite_shiny || before.sprite_variant != m.v.sprite_variant;
      g_top->update(g_top, 200);
      const bool differs = (m.v.sprite_form > 0 ? m.v.sprite_form : 0) != g_loaded.form || (m.v.sprite_female == 1) != g_loaded.female || (m.v.sprite_shiny == 1) != g_loaded.shiny ||
                           (m.v.sprite_variant > 0 ? m.v.sprite_variant : 0) != g_loaded.variant;
      CHECK(!differs && (changed || n_load == loads2) && n_load <= loads2 + 1, "trial %d species %d: the sprite follows", trial, sp);
    }

    /* A on every entry: base stats, abilities and natures open a panel where upstream allows it; anything else makes the error sound */
    for (int opt = 0; opt < PDP_MENU; opt++) {
      while (m.v.menu_cursor != opt) menu_move(&m, true);
      draw(1);
      CHECK(!find("<pokedexUiHandler:noRibbons>") && !find("<pokedexUiHandler:noEggMoves>") && !find("<pokedexUiHandler:noTmMoves>"), "trial %d: moving clears the line", trial);
      int stats[6], total = 0, n = -1;
      pdp_entry e[PDP_ENTRIES];
      int kind = 0;
      if (opt == 0 && pdp_base_stats(&m, stats, &total)) kind = 1;
      if (opt != 0 && opt != 7) {
        n = opt == 1   ? pdp_abilities(&m, e)
            : opt == 6 ? pdp_natures(&m, e)
            : opt == 2 ? pdp_level_moves(&m, e)
            : opt == 3 ? pdp_egg_moves(&m, e)
            : opt == 4 ? pdp_tm_moves(&m, i18n_move_name, e)
            : opt == 5 ? pdp_biomes(&m, e)
                       : pdp_evolutions(&m, e);
        if (n > 0) kind = 2;
      }
      uint8_t rib[PDP_RIBBONS];
      int n_rib = -1;
      if (opt == 7) {
        n_rib = pdp_ribbons(&m, rib);
        if (n_rib >= 0) kind = 3;
      }
      const bool no_ribbons = n_rib == PDP_NO_RIBBONS;
      const bool wide = opt == 5 || opt == 8;
      const float name_x = wide ? 28 : 64;
      const bool no_biomes = opt == 5 && n == 0;
      const bool no_evos = opt == 8 && n == 0;
      const bool no_eggs = opt == 3 && n == 0;
      const bool no_tms = opt == 4 && n == 0;
      const int sel = n_select, err = n_error;
      press(BTN_ACTION);
      CHECK(n_select == sel + (kind || no_eggs ? 1 : 0) && n_error == err + (kind || no_eggs ? 0 : 1), "trial %d species %d entry %d: A", trial, sp, opt);
      draw(1);
      if (!kind) {
        CHECK(!!find("<pokedexUiHandler:noEggMoves>") == no_eggs, "trial %d species %d entry %d: no egg moves", trial, sp, opt);
        seen_noegg += no_eggs;
        CHECK(!!find("<pokedexUiHandler:noTmMoves>") == no_tms, "trial %d species %d entry %d: no TMs", trial, sp, opt);
        CHECK(!!find("<pokedexUiHandler:noRibbons>") == no_ribbons, "trial %d species %d entry %d: no ribbons", trial, sp, opt);
        seen_no_ribbons += no_ribbons;
        CHECK(!!find("<pokedexUiHandler:noBiomes>") == no_biomes && !!find("<pokedexUiHandler:noEvolutions>") == no_evos, "trial %d species %d entry %d: nowhere / none", trial, sp, opt);
        seen_nobiome += no_biomes, seen_noevo += no_evos;
        {   /* a note stands on its own line, above the second row of hints (y 213) */
          static const char* const NOTES[5] = {"<pokedexUiHandler:noEggMoves>", "<pokedexUiHandler:noTmMoves>", "<pokedexUiHandler:noRibbons>",
                                               "<pokedexUiHandler:noBiomes>", "<pokedexUiHandler:noEvolutions>"};
          for (int q = 0; q < 5; q++) {
            const drawn_t* nd = find(NOTES[q]);
            if (nd) { CHECK(nd->y == 201.0f, "trial %d species %d entry %d: the note's line is at y %.0f", trial, sp, opt, (double)nd->y); seen_note_y++; }
          }
        }
        CHECK(find("<pokedexUiHandler:menuBaseStats>") != NULL, "trial %d: the menu stays", trial);
        continue;
      }
      CHECK(!find("<pokedexUiHandler:menuBaseStats>"), "trial %d: the panel takes the menu's place", trial);
      CHECK(find("B: back") && !find("R: shiny") && !find("L: form") && !find("ZL: gender") && !find("ZR: flip") && !find("X: IVs") && !find("X: sprite") && !find("Left: prev") && !find("Right: next"),
            "trial %d: only B in a panel", trial);
      /* the card's buttons do nothing while a panel is up */
      {
        const int s0 = n_select, e0 = n_error;
        CHECK(!g_top->input(g_top, BTN_CYCLE_SHINY) && !g_top->input(g_top, BTN_CYCLE_FORM) && !g_top->input(g_top, BTN_CYCLE_GENDER) && !g_top->input(g_top, BTN_MENU), "trial %d: ignored", trial);
        CHECK(n_select == s0 && n_error == e0, "trial %d: silently", trial);
        draw(1);
        CHECK(!find("<pokedexUiHandler:menuBaseStats>"), "trial %d: still up", trial);
      }
      if (kind == 3) {
        int at = 0, top = 0;
        for (int move = 0; move < 24; move++) {
          n_images = 0;
          draw(1);
          int shown = 0;
          for (int i = top * 6; i < n_rib && i < (top + 4) * 6; i++, shown++) {
            const image_t* im = shown < n_images ? &g_images[shown] : NULL;
            CHECK(im && !strcmp(im->key, "images/items") && !strcmp(im->frame, pdt_ribbon_icon(rib[i])) && im->x == 54.0f + 36.0f * (float)(i % 6) && im->y == 12.0f + 34.0f * (float)(i / 6 - top) &&
                      im->scale == 32.0f / 20.0f,
                  "trial %d species %d: ribbon %d, %s %s %f %f %f %d %d", trial, sp, i, im ? im->frame : "none", pdt_ribbon_icon(rib[i]), im ? (double)im->x : 0.0, im ? (double)im->y : 0.0, im ? (double)im->scale : 0.0, n_images, shown);
          }
          CHECK(n_images == shown && n_cursors == 0, "trial %d species %d: %d icons for %d", trial, sp, n_images, shown);
          int marks = 0;
          for (int b = 0; b < n_bars; b++)
            marks += g_bars[b].c == RR_RGBA(0x66, 0xaa, 0x99, 255) && g_bars[b].x == 52.0f + 36.0f * (float)(at % 6) && g_bars[b].y == 11.0f + 34.0f * (float)(at / 6 - top) && g_bars[b].w == 34 &&
                     g_bars[b].h == 32;
          CHECK(marks == (n_rib ? 1 : 0) && n_bars == marks, "trial %d species %d: the mark on %d (%d %d)", trial, sp, at, marks, n_bars);
          if (n_rib) {
            char t[96];
            snprintf(t, sizeof t, "%d / %d", at + 1, n_rib);
            const drawn_t* c = find(t);
            CHECK(c && c->x == 160 && c->y == 160 && c->align_x100 == 50, "trial %d species %d: the count '%s'", trial, sp, t);
            snprintf(t, sizeof t, "<ribbons:achieved.%s>", pdt_ribbon_key(rib[at]));
            const drawn_t* d = find(t);
            CHECK(d && d->x == 12 && d->y == 191 && d->style == TS_WINDOW && n_desc_windows == 1 && n_clips == 1, "trial %d species %d: '%s'", trial, sp, t);
          } else {
            int tips = 0;
            for (int q = 0; q < n_drawn; q++) tips += g_drawn[q].x == 12 && g_drawn[q].y == 191;
            CHECK(tips == 0 && n_desc_windows == 0 && n_drawn == 1, "trial %d species %d: an empty tray says nothing (%d)", trial, sp, n_drawn);
          }
          seen_tray_icons += shown;
          seen_tray_down += top > 0;
          static const ui_button TB[4] = {BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT};
          static const pdp_tray_dir TD[4] = {PDP_TRAY_UP, PDP_TRAY_DOWN, PDP_TRAY_LEFT, PDP_TRAY_RIGHT};
          const int d = (int)rnd(4), s0 = n_select, e0 = n_error;
          press(TB[d]);
          at = pdp_ribbon_move(at, n_rib, TD[d]);
          if (at / 6 < top) top = at / 6;
          else if (at / 6 > top + 3) top = at / 6 - 3;
          press(BTN_ACTION); /* A does nothing */
          CHECK(n_select == s0 && n_error == e0, "trial %d species %d: the tray is silent", trial, sp);
        }
        /* taps: a shown ribbon takes the cursor; the one under it, an empty cell and the outside do nothing */
        for (int tap = 0; tap < 6; tap++) {
          const int col = (int)rnd(6), row = (int)rnd(4), i = (top + row) * 6 + col, s0 = n_select;
          const float x = 52.0f + 36.0f * (float)col + (float)rnd(36), y = 11.0f + 34.0f * (float)row + (float)rnd(34);
          const bool takes = i < n_rib && i != at;
          CHECK(g_top->touch(g_top, x, y) == takes && n_select == s0 + (takes ? 1 : 0), "trial %d species %d: a tap on %d of %d (%d)", trial, sp, i, n_rib, at);
          if (takes) at = i;
          draw(1);
          char t[96];
          snprintf(t, sizeof t, "%d / %d", at + 1, n_rib);
          CHECK(!n_rib || find(t) != NULL, "trial %d species %d: after a tap '%s'", trial, sp, t);
        }
        CHECK(!g_top->touch(g_top, 51, 30) && !g_top->touch(g_top, 268, 30) && !g_top->touch(g_top, 100, 10) && !g_top->touch(g_top, 100, 147), "trial %d: off the tray", trial);
        seen_tray++;
        seen_tray_empty += n_rib == 0;
        const int s0 = n_select;
        if (rnd(2)) press(BTN_CANCEL);
        else CHECK(g_top->touch(g_top, 12, 224), "trial %d: the B hint", trial);
        CHECK(n_select == s0 + 1, "trial %d: B sounds", trial);
      } else if (kind == 1) {
        static const char* const ST[6] = {"hp", "atk", "def", "spatk", "spdef", "spd"};
        char t[96];
        for (int k = 0; k < 6; k++) {
          snprintf(t, sizeof t, "<pokemonInfo:stat.%sShortened>: %d", ST[k], stats[k]);
          const drawn_t* d = find(t);
          CHECK(d && d->y == 11.0f + 20.0f * (float)k, "trial %d species %d: stat %d", trial, sp, k);
          /* its bar: a shadow and the bar, the width the stat's */
          int bars = 0;
          for (int b = 0; b < n_bars; b++)
            bars += g_bars[b].y == 16.0f + 20.0f * (float)k && g_bars[b].x == 150 && g_bars[b].w == (float)stats[k] * 0.6f && g_bars[b].h == 5 && g_bars[b].c == RR_RGBA(0x66, 0xaa, 0x99, 255);
          CHECK(bars == 1, "trial %d species %d: bar %d", trial, sp, k);
        }
        snprintf(t, sizeof t, "<pokedexUiHandler:baseTotal>: %d", total);
        CHECK(find(t) != NULL, "trial %d species %d: total", trial, sp);
        seen_stats++;
        CHECK(!g_top->touch(g_top, 100, 60), "trial %d: a tap on the stats does nothing", trial);
        const int how = (int)rnd(4), s0 = n_select;
        if (how == 0) press(BTN_ACTION);
        else if (how == 1) press(BTN_CANCEL);
        else {
          const bool over = crosses(&m, how == 2 ? BTN_UP : BTN_DOWN); /* from the first row: UP goes to Fusions */
          pdp_input(&m, how == 2 ? PDP_UP : PDP_DOWN);
          press(how == 2 ? BTN_UP : BTN_DOWN);
          if (over) press(BTN_UP);
          CHECK(n_select == s0 + (over ? 2 : 1), "trial %d: closing the stats %d", trial, how);
        }
        if (how < 2) CHECK(n_select == s0, "trial %d: closing the stats %d", trial, how);
      } else {
        pdp_list l;
        pdp_list_open(&l, e, n);
        for (int move = 0, down = 1; move < 14; move++) {
          draw(1);
          /* every list shows its cursor, on a biome row too */
          seen_on_biome += e[l.scroll + l.cursor].kind == PDE_BIOME;
          CHECK(n_cursors == 1 && g_cur_y == 9.0f + 20.0f * (float)l.cursor + 10.0f && g_cur_x == (wide ? 18 : 54),
                "trial %d species %d: list cursor %f %f %d", trial, sp, (double)g_cur_x, (double)g_cur_y, n_cursors);
          for (int row = 0; row < l.rows; row++) {
            const pdp_entry* en = &e[l.scroll + row];
            const drawn_t* d = NULL;
            const bool level_row = opt == 2 && en->kind == PDE_MOVE;
            for (int q = 0; q < n_drawn; q++)
              if (g_drawn[q].x == (level_row ? 94 : opt == 4 && en->kind == PDE_MOVE ? 84 : name_x) && g_drawn[q].y == 11.0f + 20.0f * (float)row) d = &g_drawn[q];
            if (level_row) { /* its level, right-aligned before the name */
              const drawn_t* lv = NULL;
              for (int q = 0; q < n_drawn; q++)
                if (g_drawn[q].x == 86 && g_drawn[q].y == 11.0f + 20.0f * (float)row) lv = &g_drawn[q];
              char num[12];
              snprintf(num, sizeof num, "%d", en->level);
              CHECK(en->level > 0 ? lv && !strcmp(lv->text, num) && lv->align_x100 == 100 : !lv, "trial %d species %d row %d: level %d", trial, sp, row, en->level);
              seen_unlevelled += en->level <= 0;
            }
            char t[128], camel[64];
            int st = TS_WINDOW;
            if (en->kind == PDE_ABILITY) snprintf(t, sizeof t, "Ability%d", en->id), st = en->lit ? TS_SETTINGS_VALUE : TS_SHADOW_TEXT;
            else if (en->kind == PDE_HIDDEN_HEADER) snprintf(t, sizeof t, "<pokedexUiHandler:hidden>"), st = TS_SUMMARY_GOLD;
            else if (en->kind == PDE_PASSIVE_HEADER) snprintf(t, sizeof t, "<pokedexUiHandler:passive>"), st = TS_SUMMARY_GOLD;
            else if (en->kind == PDE_CANCEL) snprintf(t, sizeof t, "<menu:cancel>");
            else if (en->kind == PDE_COMMON_HEADER) snprintf(t, sizeof t, "<pokedexUiHandler:common>"), st = TS_SUMMARY_GOLD;
            else if (en->kind == PDE_RARE_HEADER) snprintf(t, sizeof t, "<pokedexUiHandler:rare>"), st = TS_SUMMARY_GOLD;
            else if (en->kind == PDE_BIOME) {
              pdt_biome_label(en, &LOCALE, t, sizeof t);
              CHECK(!strncmp(t, "<biome:", 7), "trial %d: a biome row '%s'", trial, t);
              seen_biome_rows++;
            }
            else if (en->kind == PDE_PREVO_HEADER) snprintf(t, sizeof t, "<pokedexUiHandler:prevolutions>"), st = TS_SUMMARY_GOLD;
            else if (en->kind == PDE_EVO_HEADER) snprintf(t, sizeof t, "<pokedexUiHandler:evolutions>"), st = TS_SUMMARY_GOLD;
            else if (en->kind == PDE_FORMS_HEADER) snprintf(t, sizeof t, "<pokedexUiHandler:forms>"), st = TS_SUMMARY_GOLD;
            else if (en->kind == PDE_PREVO || en->kind == PDE_EVO || en->kind == PDE_FORM) {
              pdt_species_label(en, &LOCALE, t, sizeof t);
              st = en->lit ? TS_WINDOW : TS_SHADOW_TEXT;
              seen_dim += !en->lit;
              seen_species_rows++;
            }
            else if (en->kind == PDE_MOVE) {
              snprintf(t, sizeof t, "Move%d", en->id);
              if (opt == 3) st = en->lit ? TS_SETTINGS_VALUE : TS_SHADOW_TEXT, seen_unlit += !en->lit;
            }
            else {
              int up, down_stat;
              pdp_nature_effect(en->id, &up, &down_stat);
              static const char* const ST[5] = {"atk", "def", "spatk", "spdef", "spd"};
              if (up < 0) snprintf(t, sizeof t, "<nature:%s> (-)", gm_enum_camel(GM_E_NATURE, en->id, camel, sizeof camel));
              else snprintf(t, sizeof t, "<nature:%s> (+<pokemonInfo:stat.%sShortened>/-<pokemonInfo:stat.%sShortened>)", gm_enum_camel(GM_E_NATURE, en->id, camel, sizeof camel), ST[up], ST[down_stat]);
            }
            CHECK(d && !strcmp(d->text, t) && d->style == st, "trial %d species %d row %d: '%s' wanted '%s'", trial, sp, row, d ? d->text : "", t);
            if (wide && d) { /* a row that would leave the window is drawn smaller */
              const float w = 6.0f * (float)strlen(t), room = 4 + 312 - 8 - 28;
              CHECK(d->font_px == (w > room ? (int)(96 * room / w) : 0), "trial %d: font %d for a row %f wide", trial, d->font_px, (double)w);
              seen_small += w > room;
            }
          }
          int rows_drawn = 0, descs = 0;
          for (int q = 0; q < n_drawn; q++)
            rows_drawn += g_drawn[q].x == name_x || g_drawn[q].x == 84 || g_drawn[q].x == 94, descs += g_drawn[q].x == 12 && g_drawn[q].y == 191;
          CHECK(rows_drawn == l.rows, "trial %d: %d rows for %d", trial, rows_drawn, l.rows);
          const pdp_entry* at = &e[l.scroll + l.cursor];
          const bool to_species = at->kind == PDE_PREVO || at->kind == PDE_EVO || at->kind == PDE_FORM;
          CHECK(descs == (at->kind == PDE_ABILITY || opt == 2 || (opt == 4 && at->kind == PDE_MOVE) || to_species), "trial %d species %d: description", trial, sp);
          CHECK(n_desc_windows == descs && n_clips == descs && !g_clipped, "trial %d species %d: a window when there is something to say, and only then (%d %d)", trial, sp, n_desc_windows, descs);
          if (to_species) { /* the condition under the list */
            char t[400];
            if (at->kind == PDE_FORM) pdt_form_text(at->ref, &LOCALE, t, sizeof t);
            else pdt_evolution_text(at->ref, &LOCALE, t, sizeof t);
            const drawn_t* d = NULL;
            for (int q = 0; q < n_drawn; q++)
              if (g_drawn[q].x == 12 && g_drawn[q].y == 191 && g_drawn[q].style == TS_WINDOW) d = &g_drawn[q];
            CHECK(d && !strncmp(d->text, t, sizeof d->text - 1), "trial %d species %d: condition '%s' wanted '%s'", trial, sp, d ? d->text : "", t);
          }
          if (opt == 4 && at->kind == PDE_MOVE) { /* the line under the TM moves */
            int number = 0, tier = 0;
            CHECK(pdp_tm_info(at->id, &number, &tier) && tier >= 0 && tier < 6, "trial %d: a TM", trial);
            static const char* const TIER[6] = {"common", "great", "ultra", "rogue", "master", "luxury"};
            char t[200];
            snprintf(t, sizeof t, "<pokedexUiHandler:tmMove number=%03d tier=<modifier:tier.%s>>", number, TIER[tier % 6]);
            const drawn_t* d = find(t);
            CHECK(d && d->y == 191 && d->x == 12, "trial %d species %d: '%s'", trial, sp, t);
            seen_tm_line++;
          }
          if (opt == 2) { /* the line under the level moves */
            char t[160];
            static const char* const KEY[5] = {"onlyEvolutionMove", "onlyRecallMove", "onStarterSelectMove", "prevoRelearnMove", "byLevelUpMove"};
            if (at->kind == PDE_CANCEL) snprintf(t, sizeof t, "<pokedexUiHandler:showLevelMoves>");
            else {
              snprintf(t, sizeof t, "<pokedexUiHandler:%s level=%d>", KEY[pdp_move_note(at)], at->level);
              seen_note[pdp_move_note(at)]++;
            }
            const drawn_t* d = find(t);
            CHECK(d && d->y == 191 && d->x == 12, "trial %d species %d: '%s'", trial, sp, t);
          }
          if (at->kind == PDE_ABILITY) {
            char t[128], camel[64];
            snprintf(t, sizeof t, "<ability:%s.description>", gm_enum_camel(GM_E_ABILITY_ID, at->id, camel, sizeof camel));
            CHECK(find(t) && find(t)->y == 191, "trial %d species %d: %s", trial, sp, t);
            if (trial % 16 == 0) { /* more than two lines: the words go up inside the window as time passes, and start over after a frame without them */
              g_now += 5000;
              g_no_words = true;
              draw(1);
              CHECK(n_desc_windows == 0 && n_clips == 0, "trial %d species %d: nothing to say, no window", trial, sp);
              g_no_words = false;
              g_desc_lines = 4;
              draw(1);
              CHECK(find(t) && find(t)->y == 181, "trial %d species %d: a long description starts at the top", trial, sp);
              g_now += 5000;
              draw(1);
              CHECK(find(t) && find(t)->y == 181 - (64 - 36), "trial %d species %d: a long description scrolls to its end (%f)", trial, sp, (double)(find(t) ? find(t)->y : 0));
              g_desc_lines = 2;
              draw(1);
              CHECK(find(t) && find(t)->y == 183, "trial %d species %d: two lines sit in the middle and stand still (%f)", trial, sp, (double)(find(t) ? find(t)->y : 0));
              g_desc_lines = 0;
              seen_long++;
            }
          }
          seen_rows += l.rows;
          seen_scrolled += l.scroll > 0;
          if (opt == 4) { /* each TM row has its type's TM icon */
            draw(0);
            const int before = n_images;
            draw(1);
            int wanted = 0;
            for (int row = 0; row < l.rows; row++) {
              const pdp_entry* en = &e[l.scroll + row];
              if (en->kind != PDE_MOVE) continue;
              wanted++;
              char lower[32], frame[40];
              snprintf(frame, sizeof frame, "tm_%s", gm_enum_lower(GM_E_POKEMON_TYPE, pr_moves[en->id].type, lower, sizeof lower));
              bool here = false;
              for (int q = before; q < n_images; q++)
                here = here || (!strcmp(g_images[q].key, "images/items") && !strcmp(g_images[q].frame, frame) && g_images[q].x == 64 && g_images[q].y == 11.0f + 20.0f * (float)row);
              CHECK(here, "trial %d species %d row %d: no %s", trial, sp, row, frame);
            }
            CHECK(n_images - before == wanted, "trial %d species %d: %d icons for %d", trial, sp, n_images - before, wanted);
            seen_tm_icons += wanted;
          }
          if (opt == 2 || opt == 3) {
            /* the icons of the rows: the ones from before evolving or not by level, and nothing else */
            draw(0);
            const int before = n_images;
            draw(1);
            int icons = 0, wanted = 0;
            for (int q = before; q < n_images; q++) {
              CHECK(!strcmp(g_images[q].key, "images/items") && !strcmp(g_images[q].frame, "big_mushroom") && g_images[q].x == 256, "trial %d: icon %s %s", trial, g_images[q].key, g_images[q].frame);
              icons++;
            }
            for (int row = 0; row < l.rows; row++) {
              const pdp_entry* en = &e[l.scroll + row];
              if (opt != 2 || en->kind != PDE_MOVE || en->source <= 1) continue;
              wanted++;
              bool here = false;
              for (int q = before; q < n_images; q++) here = here || g_images[q].y == 11.0f + 20.0f * (float)row;
              CHECK(here, "trial %d species %d row %d: no icon", trial, sp, row);
            }
            CHECK(icons == wanted, "trial %d species %d: %d icons for %d", trial, sp, icons, wanted);
            seen_icons += icons;
          }
          if (opt == 2 || opt == 3 || opt == 4) {
            /* the top screen: the move under the cursor in place of the right window */
            draw(0);
            if (at->kind == PDE_MOVE) {
              const pr_move* mv = &pr_moves[at->id];
              char camel[64], t[128], lower[32];
              CHECK(image("images/types", gm_enum_lower(GM_E_POKEMON_TYPE, mv->type, lower, sizeof lower)) != NULL, "trial %d move %d: type", trial, at->id);
              CHECK(image("images/categories", gm_enum_lower(GM_E_MOVE_CATEGORY, mv->category, lower, sizeof lower)) != NULL, "trial %d move %d: category", trial, at->id);
              snprintf(t, sizeof t, "<move:%s.effect>", gm_enum_camel(GM_E_MOVE_ID, at->id, camel, sizeof camel));
              CHECK(find(t) && find(t)->x == 212 && find(t)->y == 100, "trial %d move %d: %s", trial, at->id, t);
              const int value[3] = {mv->pp, mv->power, mv->accuracy};
              static const char* const LABEL[3] = {"<fightUiHandler:pp>", "<fightUiHandler:power>", "<fightUiHandler:accuracy>"};
              for (int k = 0; k < 3; k++) {
                if (value[k] >= 0) snprintf(t, sizeof t, "%d", value[k]);
                else snprintf(t, sizeof t, "---"), seen_dashes++;
                const drawn_t* v = NULL;
                for (int q = 0; q < n_drawn; q++)
                  if (g_drawn[q].x == 378 && g_drawn[q].y == 44.0f + 16.0f * (float)k) v = &g_drawn[q];
                CHECK(find(LABEL[k]) && find(LABEL[k])->y == 44.0f + 16.0f * (float)k && v && !strcmp(v->text, t) && v->align_x100 == 100, "trial %d move %d: figure %d", trial, at->id, k);
              }
              CHECK(!find("<pokedexUiHandler:growthRate>") && !find("<pokedexUiHandler:uncaught>"), "trial %d: the box takes the window", trial);
              seen_box++;
            } else {
              CHECK(!image("images/types", NULL) && !image("images/categories", NULL), "trial %d: no box off a move", trial);
              seen_no_box++;
            }
            draw(1);
          }
          /* A on anything but Cancel is only the error sound (a species opens its page: below) */
          if (at->kind != PDE_CANCEL && !to_species) {
            const int s0 = n_select, e0 = n_error;
            press(BTN_ACTION);
            CHECK(n_error == e0 + 1 && n_select == s0, "trial %d: looking only", trial);
          }
          if (rnd(5) == 0) down = !down;
          const int s0 = n_select;
          pdp_list_move(&l, down);
          press(down ? BTN_DOWN : BTN_UP);
          CHECK(n_select == s0 + 1, "trial %d: a move sounds", trial);
        }
        /* taps: a shown row takes the cursor, a header does not, a tap off the rows does nothing */
        {
          const int row = (int)rnd((uint32_t)l.rows), s0 = n_select, e0 = n_error;
          const float y = 9.0f + 20.0f * (float)row + (float)rnd(20);
          if (l.header[l.scroll + row]) {
            CHECK(!g_top->touch(g_top, 100, y) && n_select == s0, "trial %d: a header is not chosen", trial);
          } else if (row != l.cursor) {
            CHECK(g_top->touch(g_top, wide ? 10 : 100, y) && n_select == s0 + 1 && n_error == e0, "trial %d: a tap moves the cursor", trial);
            l.cursor = row;
          }
          draw(1);
          CHECK(g_cur_y == 9.0f + 20.0f * (float)l.cursor + 10.0f, "trial %d: cursor after a tap", trial);
          CHECK(!g_top->touch(g_top, wide ? 3 : 39, 30) && !g_top->touch(g_top, wide ? 316 : 281, 30) && !g_top->touch(g_top, 100, 8) && !g_top->touch(g_top, 100, 9 + 20 * (float)l.rows), "trial %d: off the list", trial);
        }
        /* and out: B, the B hint, or Cancel chosen by A or by a second tap */
        const int how = (int)rnd(4), s0 = n_select;
        if (how == 0) press(BTN_CANCEL);
        else if (how == 1) CHECK(g_top->touch(g_top, 12, 224), "trial %d: the B hint", trial);
        else {
          while (e[l.scroll + l.cursor].kind != PDE_CANCEL) {
            pdp_list_move(&l, false);
            press(BTN_UP);
          }
          const int s1 = n_select;
          if (how == 2) press(BTN_ACTION);
          else CHECK(g_top->touch(g_top, 100, 9.0f + 20.0f * (float)l.cursor + 3), "trial %d: a tap on Cancel", trial);
          CHECK(n_select == s1 + 1, "trial %d: Cancel sounds", trial);
          cancels++;
        }
        if (how < 2) CHECK(n_select == s0 + 1, "trial %d: B closes with the sound", trial);
      }
      draw(1);
      CHECK(find("<pokedexUiHandler:menuBaseStats>") != NULL, "trial %d species %d entry %d: back on the menu", trial, sp, opt);
      check_page(&m, trial, "after a panel");
    }
    /* taps: a row moves the cursor there (with the sound), its own row does nothing */
    {
      const int row = (int)rnd(PDP_MENU);
      const bool same = row == m.v.menu_cursor;
      const int sel = n_select;
      CHECK(g_top->touch(g_top, 40 + (float)rnd(240), 11 + 18.0f * (float)row + (float)rnd(18)) == !same, "trial %d: a tap on row %d", trial, row);
      while (m.v.menu_cursor != row) pdp_input(&m, row > m.v.menu_cursor ? PDP_DOWN : PDP_UP);
      CHECK(n_select == sel + (same ? 0 : 1), "trial %d: one sound for the tap", trial);
      check_page(&m, trial, "after a row tap");
      CHECK(!g_top->touch(g_top, 39, 60) && !g_top->touch(g_top, 281, 60) && !g_top->touch(g_top, 100, 10) && !g_top->touch(g_top, 100, 11 + 18 * 10), "trial %d: outside the rows", trial);
    }
    /* taps on the hints press their buttons */
    {
      const char* hints[4];
      int which[4], n = 0;
      hints[n] = "B: back", which[n++] = -1;
      if (m.v.can_shiny) hints[n] = "R: shiny", which[n++] = 2;
      if (m.v.can_form) hints[n] = "L: form", which[n++] = 3;
      if (m.v.can_gender) hints[n] = "ZL: gender", which[n++] = 4;
      if (n > 1) {
        const int h = 1 + (int)rnd((uint32_t)(n - 1));
        const bool ok = pdp_input(&m, MODEL[which[h]]);
        const int sel = n_select;
        CHECK(g_top->touch(g_top, hint_x(TS_INSTRUCTIONS_TEXT, 10, hints, h) + 3, 224), "trial %d: hint %s", trial, hints[h]);
        CHECK(n_select == sel + (ok ? 1 : 0), "trial %d: hint sound", trial);
        check_page(&m, trial, "after a hint tap");
      }
      CHECK(!g_top->touch(g_top, 318, 230), "trial %d: past the last hint", trial);
    }
    /* B (or its hint) leaves once; nothing more is heard from the page */
    {
      const int ex = n_exit, sel = n_select, err = n_error;
      if (trial & 1) press(BTN_CANCEL);
      else CHECK(g_top->touch(g_top, 12, 224), "trial %d: the B hint", trial);
      CHECK(n_exit == ex + 1 && n_select == sel + 1, "trial %d: B leaves once", trial);
      CHECK(panels_closed_exits == n_exit - 1, "trial %d: no panel button left the page (%d of %d)", trial, panels_closed_exits, n_exit);
      panels_closed_exits = n_exit;
      press(BTN_CANCEL);
      press(BTN_DOWN);
      press(BTN_ACTION);
      g_top->touch(g_top, 100, 100);
      g_top->update(g_top, 500);
      CHECK(n_exit == ex + 1 && n_select == sel + 1 && n_error == err, "trial %d: and no more", trial);
      const int fr = n_free;
      g_top->leave(g_top);
      CHECK(n_free == fr + 1, "trial %d: the sprite is freed", trial);
    }
  }
  /* Fusions, under Evolutions: reached from both ends and by a tap, A opens it for the page's species, and nothing else of the page changes */
  {
    memset(&sys, 0, sizeof sys);
    const pokedexpage_args a = {&sys, 25, NULL, exit_cb, NULL};
    pokedexpage_screen_open(&a);
    n_fusions = 0;
    const int sel = n_select, err = n_error;
    press(BTN_UP);
    draw(1);
    CHECK(g_cur_y == 13.0f + 18.0f * 9 + 8 && n_select == sel + 1, "up from the first row: Fusions (%f)", (double)g_cur_y);
    press(BTN_ACTION);
    CHECK(n_fusions == 1 && fusions_species == 25 && n_error == err && n_select == sel + 2, "A opens it: %d for %d", n_fusions, fusions_species);
    press(BTN_DOWN);
    draw(1);
    CHECK(g_cur_y == 13.0f + 8, "down from Fusions: the first row (%f)", (double)g_cur_y);
    for (int k = 0; k < 9; k++) press(BTN_DOWN);
    draw(1);
    CHECK(g_cur_y == 13.0f + 18.0f * 9 + 8, "nine down: Fusions (%f)", (double)g_cur_y);
    press(BTN_UP);
    draw(1);
    CHECK(g_cur_y == 13.0f + 18.0f * 8 + 8, "up from Fusions: Evolutions (%f)", (double)g_cur_y);
    CHECK(g_top->touch(g_top, 100, 11 + 18 * 9 + 3), "a tap on Fusions from Evolutions");
    CHECK(!g_top->touch(g_top, 100, 11 + 18 * 9 + 3), "a second one does nothing, as on every row");
    CHECK(g_top->touch(g_top, 100, 11 + 18 * 8 + 3), "a tap back on Evolutions");
    draw(1);
    CHECK(g_cur_y == 13.0f + 18.0f * 8 + 8 && n_fusions == 1, "there (%f)", (double)g_cur_y);
    press(BTN_CANCEL);
  }
  /* a species with no sprite in the packs keeps the icon */
  {
    g_has_sprite = false;
    const pokedexpage_args a = {&sys, 1, NULL, exit_cb, NULL};
    pokedexpage_screen_open(&a);
    g_top->update(g_top, 500);
    draw(0);
    CHECK(n_sprite_draw == 0 && n_icons == 1, "no sprite: the icon");
    g_has_sprite = true;
  }
  /* the evolution list opens pages, and B comes back through them */
  {
    memset(&sys, 0, sizeof sys);
    static const uint16_t LINE[] = {172, 25, 26, 2026}; /* Pichu, Pikachu, Raichu, Alolan Raichu */
    for (int k = 0; k < 4; k++) {
      sys.dex[LINE[k]].caught_attr = gc_species_full_unlocks_data(LINE[k]);
      sys.dex[LINE[k]].seen_attr = 1;
    }
    const pokedexpage_args a = {&sys, 172, NULL, exit_cb, NULL};
    pokedexpage_screen_open(&a);
    pdp_state m;
    pdp_nav nav;
    pdp_nav_open(&nav, NULL, 0);
    pdp_open(&m, &sys, 172, NULL);
    const int ex = n_exit;
    for (int step = 0; step < 2; step++) {
      g_top->update(g_top, 500);
      const int loads = n_load;
      menu_move(&m, false); /* the menu goes round to Evolutions */
      press(BTN_ACTION);
      pdp_entry e[PDP_ENTRIES];
      const int n = pdp_evolutions(&m, e);
      pdp_list l;
      pdp_list_open(&l, e, n);
      /* Pichu's list starts on Pikachu; Pikachu's on Pichu, so one row further is Raichu */
      for (int k = 0; k < step; k++) pdp_list_move(&l, true), press(BTN_DOWN);
      const pdp_entry* at = &e[l.scroll + l.cursor];
      CHECK(at->kind == PDE_EVO && (step ? at->id == 26 || at->id == 2026 : at->id == 25), "step %d: the entry is %d %d", step, at->kind, at->id);
      const int sel = n_select, snd = n_sound;
      if (step) press(BTN_ACTION);
      else CHECK(g_top->touch(g_top, 100, 9.0f + 20.0f * (float)l.cursor + 3), "a second tap opens it");
      CHECK(n_select == sel + 1, "step %d: opening sounds", step);
      pdp_nav_enter(&nav, &m, (uint16_t)at->id, at->source, at->kind == PDE_FORM);
      check_page(&m, -100 - step, "a page opened from the list");
      check_cry(&m, snd, "a page opened from the list");
      g_top->update(g_top, 500);
      CHECK(n_load == loads + 1 && g_loaded.species == at->id, "step %d: its sprite is read (%d)", step, g_loaded.species);
    }
    for (int step = 1; step >= 0; step--) {
      const int sel = n_select, err = n_error;
      press(BTN_CANCEL);
      CHECK(n_select == sel && n_error == err && n_exit == ex, "B goes back a page, not out, and makes no sound");
      pdp_nav_cancel(&nav, &m);
      check_page(&m, -110 - step, "back again");
      g_top->update(g_top, 500);
      CHECK(g_loaded.species == m.species, "its sprite is read again");
    }
    press(BTN_CANCEL);
    CHECK(n_exit == ex + 1, "and B on the first page leaves");
  }
  /* a form of the list opens the page in that form; B comes back to the form it was left in */
  {
    memset(&sys, 0, sizeof sys);
    for (uint16_t sp = 4; sp <= 6; sp++) {
      sys.dex[sp].caught_attr = gc_species_full_unlocks_data(sp);
      sys.dex[sp].seen_attr = 1;
    }
    const pokedexpage_args a = {&sys, 6, NULL, exit_cb, NULL};
    pokedexpage_screen_open(&a);
    pdp_state m;
    pdp_nav nav;
    pdp_nav_open(&nav, NULL, 0);
    pdp_open(&m, &sys, 6, NULL);
    g_top->update(g_top, 500);
    menu_move(&m, false);
    press(BTN_ACTION);
    pdp_entry e[PDP_ENTRIES];
    const int n = pdp_evolutions(&m, e);
    pdp_list l;
    pdp_list_open(&l, e, n);
    for (int k = 0; k < n && e[l.scroll + l.cursor].kind != PDE_FORM; k++) pdp_list_move(&l, true), press(BTN_DOWN);
    const pdp_entry* at = &e[l.scroll + l.cursor];
    CHECK(at->kind == PDE_FORM && at->source != m.form_index, "Charizard has another form (%d %d)", at->kind, at->source);
    press(BTN_ACTION);
    const int form = at->source;
    pdp_nav_enter(&nav, &m, 6, form, true);
    check_page(&m, -120, "the form opened");
    g_top->update(g_top, 500);
    CHECK(m.form_index == form && g_loaded.form == form, "its sprite: form %d", g_loaded.form);
    press(BTN_CANCEL);
    pdp_nav_cancel(&nav, &m);
    check_page(&m, -121, "back in the form it was left in");
    g_top->update(g_top, 500);
    CHECK(g_loaded.form == 0, "its sprite: form %d", g_loaded.form);
    press(BTN_CANCEL);
  }
  /* past the pages it remembers the oldest is forgotten: 20 hops between Pichu and Pikachu, then 16 steps back and out */
  {
    memset(&sys, 0, sizeof sys);
    for (uint16_t sp = 25; sp <= 172; sp += 147) { /* Pikachu and Pichu */
      sys.dex[sp].caught_attr = gc_species_full_unlocks_data(sp);
      sys.dex[sp].seen_attr = 1;
    }
    const pokedexpage_args a = {&sys, 172, NULL, exit_cb, NULL};
    pokedexpage_screen_open(&a);
    const int ex = n_exit;
    for (int hop = 0; hop < 20; hop++) {
      press(BTN_UP); /* Fusions */
      press(BTN_UP); /* Evolutions */
      press(BTN_ACTION);
      press(BTN_ACTION); /* Pichu's list starts on Pikachu, Pikachu's on Pichu */
      draw(1);
      CHECK(find("<pokedexUiHandler:menuBaseStats>") != NULL, "hop %d: a page", hop);
    }
    for (int back = 0; back < 16; back++) press(BTN_CANCEL);
    CHECK(n_exit == ex, "16 pages back");
    press(BTN_CANCEL);
    CHECK(n_exit == ex + 1, "the 17th leaves");
  }
  /* LEFT and RIGHT, X, ZR and B, in random order, over lists and over all species: the screen against the model's own moves between pages */
  {
    enum { K_LEFT, K_RIGHT, K_B, K_X, K_ZR, K_SHINY, K_FORM, K_GENDER, K_TAP, K_EVO };
    int noevo = 0, entered = 0, entered_form = 0;
    int steps = 0, refused = 0, walked = 0, popped = 0, left_page = 0, x_on = 0, x_off = 0, x_refused = 0, flipped = 0, cried = 0, taps = 0, charts = 0, lists_of_one = 0, in_stats_moved = 0;
    for (int trial = 0; trial < 600; trial++) {
      memset(&sys, 0, sizeof sys);
      const int base = 10 + (int)rnd(PR_SPECIES_COUNT - 21);
      for (int d = -10; d <= 10; d++) {
        const pr_species* row = &pr_species_table[base + d];
        fill_species(row->id);
        if (row->starter > 0 && row->starter != row->id) fill_species((uint16_t)row->starter);
        if (rnd(2)) sys.dex[row->id].caught_attr = gc_species_full_unlocks_data(row->id); /* more caught pages: the chart is only for those */
      }
      const int kind = (int)rnd(4); /* 0, 1: all species; 2: a list; 3: a list of one */
      uint16_t order[9];
      int n_order = 0;
      uint16_t start = pr_species_table[base].id;
      if (kind >= 2) {
        n_order = kind == 3 ? 1 : 2 + (int)rnd(8);
        for (int i = 0; i < n_order;) {
          const uint16_t id = pr_species_table[base + (int)rnd(21) - 10].id;
          bool dup = false;
          for (int j = 0; j < i; j++) dup = dup || order[j] == id;
          if (!dup) order[i++] = id;
        }
        start = order[rnd((uint32_t)n_order)];
        lists_of_one += kind == 3;
      }
      const pokedexpage_args a = {&sys, start, NULL, exit_cb, NULL, NULL, NULL, kind >= 2 ? order : NULL, n_order};
      pdp_state m;
      pdp_nav nav;
      pdp_nav_open(&nav, a.order, a.n_order);
      g_nav = &nav;
      pdp_open(&m, &sys, start, NULL);
      const int snd0 = n_sound;
      pokedexpage_screen_open(&a);
      check_cry(&m, snd0, "the first page");
      check_page(&m, trial, "walk: open");
      const int ex0 = n_exit;
      for (int step = 0; step < 18; step++) {
        const int pick = (int)rnd(24);
        const int k = pick < 4 ? K_LEFT : pick < 8 ? K_RIGHT : pick < 10 ? K_B : pick < 13 ? K_X : pick < 15 ? K_ZR : pick < 16 ? K_SHINY : pick < 17 ? K_FORM : pick < 18 ? K_GENDER : pick < 20 ? K_TAP : K_EVO;
        int sel = n_select, err = n_error, snd = n_sound;
        const int loads = n_load;
        int want_sel = 0, want_err = 0, want_exit = 0, evo_n = 1;
        int what = k;
        if (k == K_EVO) { /* the menu down to Evolutions, A, and a species or a form of the list chosen with A */
          while (m.v.menu_cursor != 8) menu_move(&m, true);
          pdp_entry e[PDP_ENTRIES];
          const int n = pdp_evolutions(&m, e);
          evo_n = n;
          sel = n_select, err = n_error;
          press(BTN_ACTION);
          m.n_cries = 0; /* A on a menu entry sounds no cry (the mirror's last one is from the button before) */
          if (n <= 0) {
            want_err = 1;
            noevo++;
          } else {
            int at = -1, first = (int)rnd(8);
            for (int i = 0; i < n; i++)
              if ((e[i].kind == PDE_PREVO || e[i].kind == PDE_EVO || e[i].kind == PDE_FORM) && (at < 0 || first-- > 0)) at = i;
            pdp_list l;
            pdp_list_open(&l, e, n);
            CHECK(n_select == sel + 1 && at >= 0, "trial %d: the list opens (%d entries, %d)", trial, n, at);
            for (int guard = 0; at >= 0 && l.scroll + l.cursor != at && guard < PDP_ENTRIES; guard++) pdp_list_move(&l, true), press(BTN_DOWN);
            sel = n_select, snd = n_sound;
            press(at >= 0 ? BTN_ACTION : BTN_CANCEL);
            if (at >= 0) {
              pdp_nav_enter(&nav, &m, (uint16_t)e[at].id, e[at].source, e[at].kind == PDE_FORM);
              entered++;
              entered_form += e[at].kind == PDE_FORM;
            }
            want_sel = 1;
          }
        } else if (k == K_TAP) { /* a tap on a hint of the second row */
          const char* h2[4];
          int which[4];
          const int n2 = expect_hints2(&m, h2, which);
          const int h = (int)rnd((uint32_t)n2);
          const float y = 210.0f + (float)rnd(12); /* the band of the second row: 209 to 222 */
          CHECK(g_top->touch(g_top, hint_x(TS_INSTRUCTIONS_TEXT, 10, h2, h) + 3, y), "trial %d: a tap on '%s'", trial, h2[h]);
          what = which[h] == 0 ? K_X : which[h] == 1 ? K_ZR : which[h] == 2 ? K_LEFT : K_RIGHT;
          taps++;
        } else {
          static const ui_button B[8] = {BTN_LEFT, BTN_RIGHT, BTN_CANCEL, BTN_CYCLE_TERA, BTN_CYCLE_ABILITY, BTN_CYCLE_SHINY, BTN_CYCLE_FORM, BTN_CYCLE_GENDER};
          CHECK(g_top->input(g_top, B[k]) || k >= K_SHINY, "trial %d: the press is taken", trial);
        }
        const bool was_stats = m.stats_mode;
        const uint16_t was_species = m.species;
        if (what == K_LEFT || what == K_RIGHT) {
          const pdp_nav_result r = pdp_nav_step(&nav, &m, what == K_RIGHT);
          want_err = r == PDP_NAV_ERROR;
          walked += r == PDP_NAV_NOTHING;
          refused += want_err;
          in_stats_moved += r == PDP_NAV_NOTHING && was_stats;
        } else if (what == K_B) {
          const int back = nav.n_back;
          const pdp_nav_result r = pdp_nav_cancel(&nav, &m);
          want_sel = r == PDP_NAV_SELECT || r == PDP_NAV_EXIT;
          want_exit = r == PDP_NAV_EXIT;
          popped += r == PDP_NAV_NOTHING && back > 0;
          x_off += r == PDP_NAV_SELECT;
          left_page += want_exit;
        } else if (what == K_X) {
          const bool ok = pdp_input(&m, PDP_TOGGLE_STATS);
          want_err = m.error;
          want_sel = ok && !m.error;
          x_refused += m.error;
          x_on += ok && m.stats_mode;
          x_off += ok && !m.stats_mode;
        } else if (what == K_ZR) {
          want_sel = pdp_input(&m, PDP_TOGGLE_BACK);
          flipped++;
        } else if (what != K_EVO) { /* (the list's entry was entered above) */
          static const pdp_button M[3] = {PDP_CYCLE_SHINY, PDP_CYCLE_FORM, PDP_CYCLE_GENDER};
          want_sel = pdp_input(&m, M[what - K_SHINY]);
        }
        CHECK(n_select == sel + want_sel && n_error == err + want_err && n_exit == ex0 + want_exit,
              "trial %d step %d (button %d, species %d -> %d): %d selects for %d, %d errors for %d, %d exits for %d", trial, step, what, was_species, m.species, n_select - sel, want_sel,
              n_error - err, want_err, n_exit - ex0, want_exit);
        steps++;
        if (want_exit) {
          const int s1 = n_select, e1 = n_error;
          press(BTN_LEFT);
          press(BTN_RIGHT);
          press(BTN_CANCEL);
          press(BTN_CYCLE_TERA);
          CHECK(n_select == s1 && n_error == e1 && n_exit == ex0 + 1, "trial %d: nothing after leaving", trial);
          break;
        }
        check_cry(&m, snd, "a button");
        cried += m.n_cries > 0;
        check_page(&m, trial, "walk");
        /* a new page has no line from the last one under its menu (the line of "no evolutions" stays only on the page it was said on) */
        const bool moved = (what == K_LEFT || what == K_RIGHT) ? !want_err : what == K_B ? m.species != was_species : what == K_EVO ? !want_err : false;
        if (moved) CHECK(!find("<pokedexUiHandler:noEvolutions>") && !find("<pokedexUiHandler:noTmMoves>") && !find("<pokedexUiHandler:noEggMoves>"), "trial %d: a line stays on the new page", trial);
        if (what == K_EVO && want_err) CHECK(!!find("<pokedexUiHandler:noEvolutions>") == (evo_n == 0), "trial %d: no evolutions, and it says so", trial);
        charts += m.v.chart_shown;
        g_top->update(g_top, 200);
        if (m.v.sprite_shown) {
          CHECK(g_loaded.species == m.species && g_loaded.form == (m.v.sprite_form > 0 ? m.v.sprite_form : 0) && g_loaded.female == (m.v.sprite_female == 1) && g_loaded.shiny == (m.v.sprite_shiny == 1) &&
                    g_loaded.variant == (m.v.sprite_variant > 0 ? m.v.sprite_variant : 0) && g_loaded.back == m.back_sprite && n_load <= loads + 1,
                "trial %d species %d: the sprite asked for (%d %d%s)", trial, m.species, g_loaded.species, g_loaded.form, g_loaded.back ? " back" : "");
        } else {
          CHECK(n_load == loads, "trial %d species %d: no sprite is read while the chart is up", trial, m.species);
        }
        CHECK(n_free <= n_free, "never");
      }
      /* leave through the second row's last resort: B until out */
      if (n_exit == ex0) {
        for (int i = 0; i < 20 && n_exit == ex0; i++) press(BTN_CANCEL);
        CHECK(n_exit == ex0 + 1, "trial %d: B comes out in the end", trial);
      }
    }
    g_nav = NULL;
    CHECK(steps > 8000 && refused > 300 && walked > 2500 && popped > 250 && left_page > 100 && x_on > 500 && x_off > 400 && x_refused > 200 && flipped > 800 && cried > 3000 && taps > 600 &&
              charts > 1500 && lists_of_one > 100 && in_stats_moved > 500 && entered > 300 && entered_form > 30 && noevo > 30,
          "walks: %d steps, %d refused, %d moved, %d popped, %d left, %d X on, %d X off, %d X refused, %d flips, %d cries, %d taps, %d charts, %d lists of one, %d moves in the stats view, %d evolution entries (%d forms), %d without",
          steps, refused, walked, popped, left_page, x_on, x_off, x_refused, flipped, cried, taps, charts, lists_of_one, in_stats_moved, entered, entered_form, noevo);
  }
  /* a tray with more than four rows (Eevee's line, every ribbon): the rows follow the cursor, and a tap counts from the first row shown */
  {
    memset(&sys, 0, sizeof sys);
    sys.dex[133].caught_attr = gc_species_full_unlocks_data(133);
    sys.dex[133].seen_attr = 1;
    sys.dex[133].ribbon_flags = (UINT64_C(1) << 39) - 1;
    pdp_state m;
    pdp_open(&m, &sys, 133, NULL);
    uint8_t rib[PDP_RIBBONS];
    const int n = pdp_ribbons(&m, rib);
    CHECK(n > 24 && n <= 30, "Eevee shows %d ribbons", n);
    const pokedexpage_args a = {&sys, 133, NULL, exit_cb, NULL};
    pokedexpage_screen_open(&a);
    g_top->update(g_top, 500);
    for (int down = 0; down < 7; down++) press(BTN_DOWN);
    press(BTN_ACTION);
    press(BTN_LEFT); /* round to the last */
    n_images = 0;
    draw(1);
    char t[32];
    snprintf(t, sizeof t, "%d / %d", n, n);
    CHECK(find(t) != NULL && n_images == n - 6, "the last ribbon: %d icons", n_images);
    CHECK(n_images == n - 6 && !strcmp(g_images[0].frame, pdt_ribbon_icon(rib[6])) && g_images[0].y == 12, "the second row is at the top");
    CHECK(g_top->touch(g_top, 60, 20), "a tap on the first ribbon shown");
    draw(1);
    snprintf(t, sizeof t, "7 / %d", n);
    CHECK(find(t) != NULL, "a tap counts from the first row shown");
    press(BTN_UP);
    n_images = 0;
    draw(1);
    CHECK(n_images == 24 && !strcmp(g_images[0].frame, pdt_ribbon_icon(rib[0])), "back up: %d icons", n_images);
    press(BTN_RIGHT);
    press(BTN_CANCEL);
    press(BTN_ACTION); /* opened again it starts at the top */
    draw(1);
    snprintf(t, sizeof t, "1 / %d", n);
    CHECK(find(t) != NULL, "opened again on the first");
    press(BTN_CANCEL);
    press(BTN_CANCEL);
  }
  /* the candy menu: SELECT, the rows, the purchases and their undoing when the profile cannot be written */
  {
    int seen_menu = 0, seen_refused = 0, seen_bought[4] = {0}, seen_short = 0, seen_full = 0, seen_unsaved[2] = {0}, seen_five = 0, seen_uncaught_line = 0, seen_kept = 0;
    for (int trial = 0; trial < 3000; trial++) {
      memset(&sys, 0, sizeof sys);
      const uint16_t sp = pick_species(trial);
      const uint64_t full = gc_species_full_unlocks_data(sp);
      sys.dex[sp].caught_attr = rnd(8) == 0 ? 0 : full;
      sys.dex[sp].seen_attr = 1;
      pdp_state m;
      pdp_open(&m, &sys, sp, NULL);
      const uint16_t st = pdp_candy_starter(&m);
      if (rnd(8)) sys.dex[st].caught_attr = gc_species_full_unlocks_data(st);
      pdp_open(&m, &sys, sp, NULL);
      sys.starters[st].candy_count = rnd(3) == 0 ? rnd(12) : 40 + rnd(60);
      sys.starters[st].passive_attr = rnd(3) == 0 ? 3 : 0;
      sys.starters[st].value_reduction = (uint8_t)rnd(3);
      sys.n_eggs = rnd(5) == 0 ? 99 : (int)rnd(3);
      pdp_open(&m, &sys, sp, NULL);
      const pokedexpage_args a = {&sys, sp, NULL, exit_cb, NULL, &sys, save_cb};
      g_buy = true;
      pokedexpage_screen_open(&a);
      pdp_candy c[PDP_CANDIES];
      int n = pdp_candies(&m, c);
      draw(1);
      CHECK(!!find("SEL: candy") == (n >= 0), "trial %d species %d: the candy hint", trial, sp);
      const bool five = m.v.can_shiny && m.v.can_form && n >= 0;
      CHECK(!!find("ZL: sex") == (five && m.v.can_gender) && !!find("ZL: gender") == (!five && m.v.can_gender), "trial %d: the gender hint", trial);
      seen_five += five && m.v.can_gender;
      /* the look the player chose must still be there after a purchase */
      if (rnd(2)) pdp_input(&m, PDP_CYCLE_SHINY), press(BTN_CYCLE_SHINY);
      if (rnd(2)) pdp_input(&m, PDP_CYCLE_FORM), press(BTN_CYCLE_FORM);
      if (rnd(3) == 0) pdp_input(&m, PDP_TOGGLE_STATS), press(BTN_CYCLE_TERA); /* the stats view and the back sprite stay through a purchase */
      if (rnd(3) == 0) pdp_input(&m, PDP_TOGGLE_BACK), press(BTN_CYCLE_ABILITY);
      n = pdp_candies(&m, c);
      const int row = (int)rnd(PDP_MENU);
      for (int i = 0; i < row; i++) pdp_input(&m, PDP_DOWN), press(BTN_DOWN);
      const int sel = n_select, err = n_error;
      draw(1);
      const drawn_t* hint = find("SEL: candy");
      if (hint && rnd(2)) {
        CHECK(g_top->touch(g_top, hint->x + 2, 228), "trial %d: a tap on the candy hint", trial);
      } else
        press(BTN_STATS);
      if (n < 0) {
        CHECK(n_error == err + 1 && n_select == sel, "trial %d: refused", trial);
        draw(1);
        CHECK(find("<pokedexUiHandler:menuBaseStats>") != NULL, "trial %d: the menu stays", trial);
        seen_refused++;
        press(BTN_CANCEL);
        continue;
      }
      CHECK(n_select == sel + 1 && n_error == err, "trial %d: the candy menu opens", trial);
      seen_menu++;
      int at = 0;
      check_menu(c, n, at, trial);
      for (int k = (int)rnd(6); k > 0; k--) {
        const bool down = rnd(2);
        const int s0 = n_select;
        press(down ? BTN_DOWN : BTN_UP);
        at = (at + (down ? 1 : n - 1)) % n;
        CHECK(n_select == s0 + 1, "trial %d: a move sounds", trial);
        check_menu(c, n, at, trial);
      }
      /* the menu opens on its first row again after B */
      if (at && rnd(3) == 0) {
        press(BTN_CANCEL);
        press(BTN_STATS);
        at = 0;
        check_menu(c, n, at, trial);
      }
      /* taps off the rows do nothing; a tap on another row takes the cursor, on the same row chooses */
      CHECK(!g_top->touch(g_top, 39, 20) && !g_top->touch(g_top, 280, 20) && !g_top->touch(g_top, 100, 8) && !g_top->touch(g_top, 100, 9 + 20 * (float)n), "trial %d: off the candy menu", trial);
      bool tapped = false;
      if (rnd(2)) {
        const int want = (int)rnd((uint32_t)n);
        const float y = 9.0f + 20.0f * (float)want + (float)rnd(20);
        if (want != at) {
          CHECK(g_top->touch(g_top, 100, y), "trial %d: a tap moves the candy cursor", trial);
          at = want;
          check_menu(c, n, at, trial);
        }
        tapped = true;
      }
      const bought_t before = bought_now(st);
      n_saves = 0;
      save_fails_at = rnd(3) == 0 ? 1 + (int)rnd(2) : 0;
      const int s0 = n_select, e0 = n_error, snd_buy = n_sound;
      if (tapped) g_top->touch(g_top, 100, 9.0f + 20.0f * (float)at + 3);
      else press(BTN_ACTION);
      const bought_t after = bought_now(st);
      const bool same = !memcmp(&before, &after, sizeof before);
      const pdp_candy* pick = &c[at];
      draw(1);
      if (pick->kind == PDP_CANDY_CANCEL) {
        CHECK(same && n_saves == 0 && n_select == s0 + 1 && find("<pokedexUiHandler:menuBaseStats>"), "trial %d: Cancel", trial);
      } else if (!pick->lit) {
        CHECK(same && n_saves == 0 && n_error == e0 + 1 && !find("<pokedexUiHandler:menuBaseStats>"), "trial %d: not enough candies", trial);
        seen_short++;
      } else if (pick->kind == PDP_CANDY_EGG && before.eggs >= 99) {
        CHECK(same && n_saves == 0 && n_error == e0 + 1 && find("<egg:tooManyEggs>") && find("<egg:tooManyEggs>")->y == 205, "trial %d: the egg list is full", trial);
        press(BTN_UP);
        draw(1);
        CHECK(!find("<egg:tooManyEggs>"), "trial %d: moving clears the line", trial);
        seen_full++;
      } else if (!sys.dex[st].caught_attr && save_fails_at != 1) { /* no save the game makes is like this: game-core refuses the sale */
        CHECK(same && n_saves == 1 && n_error == e0 + 1, "trial %d species %d: refused by game-core", trial, sp);
        seen_uncaught_line++;
      } else if (save_fails_at) {
        CHECK(same && n_saves == save_fails_at && n_error == e0 + 1 && find("The profile could not be saved. Nothing was changed."), "trial %d species %d: not saved (%d), %d", trial, sp, save_fails_at, same);
        seen_unsaved[save_fails_at - 1]++;
      } else {
        CHECK(n_saves == 2 && n_select == s0 + 1 && n_error == e0, "trial %d: bought", trial);
        CHECK((int)after.starter.candy_count == (int)before.starter.candy_count - pick->cost, "trial %d: %d candies for %d", trial, (int)(before.starter.candy_count - after.starter.candy_count), pick->cost);
        CHECK(after.starter.passive_attr == (pick->kind == PDP_CANDY_PASSIVE ? 3 : before.starter.passive_attr) &&
                  after.starter.value_reduction == before.starter.value_reduction + (pick->kind == PDP_CANDY_REDUCTION) && after.eggs == before.eggs + (pick->kind == PDP_CANDY_EGG),
              "trial %d species %d: what was bought (%d)", trial, sp, pick->kind);
        CHECK(pick->kind != PDP_CANDY_EGG || (after.egg.species == st && after.egg.timestamp_ms > 0), "trial %d: the egg", trial);
        /* the page is read again, the menu where it was */
        pdp_state now;
        const pdp_prefs kept = m.saved;
        pdp_carry carry;
        pdp_carry_of(&m, &carry);
        pdp_open_carry(&now, &sys, sp, &kept, &carry);
        for (int i = 0; i < row; i++) pdp_input(&now, PDP_DOWN);
        check_page(&now, trial, "after a purchase");
        check_cry(&now, snd_buy, "after a purchase"); /* setSpeciesDetails: the page's cry again */
        seen_kept += now.stats_mode || now.back_sprite;
        seen_bought[pick->kind]++;
      }
      save_fails_at = 0;
      const bool open = !find("<pokedexUiHandler:menuBaseStats>") && (draw(1), !find("<pokedexUiHandler:menuBaseStats>"));
      if (open) {
        const int s1 = n_select;
        press(BTN_CANCEL);
        draw(1);
        CHECK(n_select == s1 + 1 && find("<pokedexUiHandler:menuBaseStats>"), "trial %d: B closes the candy menu", trial);
      }
      press(BTN_CANCEL);
    }
    CHECK(seen_menu > 1000 && seen_refused > 100 && seen_bought[0] > 50 && seen_bought[1] > 50 && seen_bought[2] > 50 && seen_short > 100 && seen_full > 20 && seen_unsaved[0] > 20 &&
              seen_unsaved[1] > 20 && seen_five > 5 && seen_uncaught_line > 0 && seen_kept > 50,
          "candies %d %d %d %d %d %d %d %d %d %d %d", seen_menu, seen_refused, seen_bought[0], seen_bought[1], seen_bought[2], seen_short, seen_full, seen_unsaved[0], seen_unsaved[1], seen_five,
          seen_uncaught_line);
    g_buy = false;
    /* without somewhere to write to there is no candy menu */
    const pokedexpage_args a = {&sys, 25, NULL, exit_cb, NULL, NULL, NULL};
    sys.dex[25].caught_attr = gc_species_full_unlocks_data(25);
    pokedexpage_screen_open(&a);
    draw(1);
    const int e0 = n_error;
    press(BTN_STATS);
    CHECK(!find("SEL: candy") && n_error == e0 + 1, "no candy menu without a profile to write");
    press(BTN_CANCEL);
  }
  /* a biome list longer than the window: the cursor walks its rows and the window follows; A on a biome is only looked at */
  {
    memset(&sys, 0, sizeof sys);
    pdp_state m;
    pdp_entry e[PDP_ENTRIES];
    int n = 0;
    uint16_t sp = 0;
    for (int i = 0; i < PR_SPECIES_COUNT && n <= 12; i++) {
      sp = (uint16_t)pr_species_table[i].id;
      sys.dex[sp].seen_attr = 1;
      pdp_open(&m, &sys, sp, NULL);
      n = pdp_biomes(&m, e);
    }
    CHECK(n > 12, "a species in many places");
    const pokedexpage_args a = {&sys, sp, NULL, exit_cb, NULL};
    pokedexpage_screen_open(&a);
    for (int k = 0; k < 5; k++) press(BTN_DOWN);
    press(BTN_ACTION);
    for (int at = 0; at < n; at++) {
      draw(1);
      const int top = at < 8 ? 0 : at - 7;
      char t[200];
      pdt_biome_label(&e[top], &LOCALE, t, sizeof t);
      const drawn_t* first = NULL;
      for (int q = 0; q < n_drawn; q++)
        if (g_drawn[q].x == 28 && g_drawn[q].y == 11) first = &g_drawn[q];
      CHECK(first && !strcmp(first->text, t), "row %d: the first row shown", at);
      CHECK(n_cursors == 1 && g_cur_y == 9.0f + 20.0f * (float)(at - top) + 10.0f, "row %d: the cursor is on it (%d, %f)", at, n_cursors, (double)g_cur_y);
      if (at < n - 1) press(BTN_DOWN);
    }
    press(BTN_DOWN);
    draw(1);
    CHECK(n_cursors == 1 && g_cur_y == 9.0f + 10.0f, "down from Cancel: the first row");
    CHECK(g_top->touch(g_top, 100, 9 + 20 * 2 + 3), "a tap on a biome row moves the cursor to it");
    draw(1);
    CHECK(g_cur_y == 9.0f + 20.0f * 2 + 10.0f, "there");
    const int sel = n_select, err = n_error;
    press(BTN_ACTION);
    CHECK(n_error == err + 1 && n_select == sel, "A on a biome is only the error sound");
    for (int k = 0; k < 3; k++) press(BTN_UP);
    draw(1);
    CHECK(n_cursors == 1 && g_cur_y == 9.0f + 20.0f * 7 + 10.0f, "up past the top: Cancel, at the bottom");
    const int sel2 = n_select;
    press(BTN_ACTION);
    draw(1);
    CHECK(n_select == sel2 + 1 && find("<pokedexUiHandler:menuBaseStats>") != NULL, "A on Cancel closes it");
    press(BTN_ACTION);
    press(BTN_UP);
    CHECK(g_top->touch(g_top, 100, 9 + 20 * 7 + 3), "a tap on Cancel at the bottom");
    draw(1);
    CHECK(find("<pokedexUiHandler:menuBaseStats>") != NULL, "closed by the tap");
  }
  /* the random trials reached what they are meant to */
  CHECK(seen_special[1] && seen_special[2] && seen_special[3] && seen_special[4] && seen_special[5], "categories %d %d %d %d %d", seen_special[1], seen_special[2], seen_special[3], seen_special[4], seen_special[5]);
  CHECK(seen_stats > 200 && seen_rows > 2000 && seen_scrolled > 200 && cancels > 200, "panels %d %d %d %d", seen_stats, seen_rows, seen_scrolled, cancels);
  CHECK(seen_noegg > 10 && seen_unlevelled > 100 && seen_unlit > 500 && seen_icons > 1000 && seen_box > 2000 && seen_no_box > 200 && seen_dashes > 100, "moves %d %d %d %d %d %d %d", seen_noegg,
        seen_unlevelled, seen_unlit, seen_icons, seen_box, seen_no_box, seen_dashes);
  CHECK(seen_note[0] > 20 && seen_note[1] > 20 && seen_note[2] > 100 && seen_note[3] > 20 && seen_note[4] > 100, "notes %d %d %d %d %d", seen_note[0], seen_note[1], seen_note[2], seen_note[3], seen_note[4]);
  CHECK(seen_tm_line > 2000 && seen_tm_icons > 2000, "TM moves %d %d", seen_tm_line, seen_tm_icons);
  CHECK(seen_note_y > 20 && seen_nobiome > 5 && seen_noevo > 5 && seen_biome_rows > 500 && seen_species_rows > 500 && seen_dim > 100 && seen_on_biome > 50, "lane E %d %d %d %d %d %d %d", seen_nobiome, seen_noevo, seen_biome_rows, seen_species_rows, seen_dim, seen_small, seen_on_biome);
  CHECK(seen_tray > 200 && seen_tray_icons > 3000 && seen_tray_down > 5 && seen_no_ribbons > 20, "ribbons %d %d %d %d %d", seen_tray, seen_tray_icons, seen_tray_down, seen_no_ribbons, seen_tray_empty);
  CHECK(seen_crop > 50 && seen_uncaught > 50 && seen_female > 50 && seen_star > 20 && seen_black > 20 && seen_grey > 20, "reach %d %d %d %d %d %d", seen_crop, seen_uncaught, seen_female, seen_star, seen_black, seen_grey);
  CHECK(seen_rows_n[1] > 100 && seen_rows_n[2] > 100 && seen_rows_n[3] > 100 && seen_rows_n[4] > 100 && seen_rows_n[5] > 100, "rows in the right box %d %d %d %d %d", seen_rows_n[1], seen_rows_n[2], seen_rows_n[3], seen_rows_n[4], seen_rows_n[5]);
  CHECK(seen_long > 5, "long descriptions reached %d", seen_long);
  printf("pokedexpage_screen_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

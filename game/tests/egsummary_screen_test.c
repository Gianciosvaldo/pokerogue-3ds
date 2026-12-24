/* egsummary_screen_test: the Egg Summary screen (source/egsummary_screen.c) on the host, over the real model and data feed and a fake drawing layer.
 *
 *   make egsummary_screen_test && build/egsummary_screen_test
 *
 * Checks: the listing order, each cell's icon at upstream's place in the centred grid (the icon's top left 2 px left of and below the cell, scale 0.5) with
 * its marks (star, capsule, ball, egg-move marker) at upstream's offsets and the star's variant tint, the cursor, the bob (the active icon 2 px, a new one
 * 1 px, every 200 ms), on the top screen the details of the hatch under the cursor (number, name, candy, tier icon, gender and "(+)", shiny, form, ability,
 * nature with their labels and colours, the six stats and IVs beside the hexagon, the four egg-move bars), D-pad moves with the sound only when something
 * moved, the details following the cursor, scrolling past nine rows with the scroll bar (only over 99 hatches), a tap on an icon, B refused with the error
 * sound until the block has passed and leaving once after it, the sprite loaded only after the cursor has rested, the hatches are copied, no details on the
 * bottom screen and no icons on the top one, both screens filled whole, the bottom canvas 30 px down. Exit 1 on a failed check. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "egsummary_screen.h"
#include "gm_enum_names.h"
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
  int screen, style, font_px, align_x100;
  rr_color color;
  char text[160];
} drawn_t;
#define DRAWN_MAX 512
static drawn_t g_drawn[DRAWN_MAX];
static int n_drawn, g_which;

typedef struct {
  char key[48], frame[24];
  float x, y, scale;
  rr_color tint;
  int screen;
} image_t;
#define IMAGES_MAX 1024
static image_t g_images[IMAGES_MAX];
static int n_images;

typedef struct {
  int species, form, gender, shiny;
  float x, y, scale;
  rr_color tint;
} icon_t;
static icon_t g_icons[256];
static int n_icons;

typedef struct { float x, y, w, h; rr_color c; int screen; } rect_t;
static rect_t g_rects[4096];
static int n_rects;
static float g_nine_x[16], g_nine_y[16], g_nine_w[16], g_nine_h[16];
static char g_nine_key[16][64];
static int n_nine;

static struct { float x, y, w, h; int screen; } g_wins[8];
static int n_wins;

static ui_screen* g_top;
static int n_select, n_error, n_exit, n_sprite_load, n_sprite_draw, n_tick;
static int g_sprite_species = -1, g_sprite_form = -1, g_sprite_gender = -1, g_sprite_shiny = -1;
static float g_now, g_oy;

int g_pushed;
void ui_set(ui_screen* s) { g_top = s; }
void ui_push(ui_screen* s) { g_top = s; g_pushed++; }
void ui_play_select(void) { n_select++; }
void ui_play_error(void) { n_error++; }
float ui_now(void) { return g_now; }
bool ui_space(ui_space_id sp) {
  const bool top = sp == UI_FIELD || sp == UI_FIELD_UI || sp == UI_TOP_CANVAS || sp == UI_TOP_CANVAS_UI || sp == UI_PHYS_TOP;
  if (top != (g_which == 0)) return false;
  g_oy = sp == UI_BOTTOM_CANVAS ? 30.0f : 0.0f;
  return true;
}
const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, 0xffffffffu};
void rr_rect(float x, float y, float w, float h, rr_color c) {
  if (n_rects < 4096) g_rects[n_rects] = (rect_t){x, y + g_oy, w, h, c, g_which};
  n_rects++;
}
static struct {
  char key[48], frame[24];
  rr_frame f;
} g_frames[64];
static int n_frames;
const rr_frame* img_frame(const char* key, const char* frame) {
  const char* fr = frame ? frame : "";
  for (int i = 0; i < n_frames; i++)
    if (!strcmp(g_frames[i].key, key) && !strcmp(g_frames[i].frame, fr)) return &g_frames[i].f;
  if (n_frames >= 64) return NULL;
  snprintf(g_frames[n_frames].key, sizeof g_frames[n_frames].key, "%s", key);
  snprintf(g_frames[n_frames].frame, sizeof g_frames[n_frames].frame, "%s", fr);
  return &g_frames[n_frames++].f;
}
void rr_nineslice(const rr_frame* f, float x, float y, float w, float h, int e) {
  (void)e;
  if (n_nine >= 16) return;
  g_nine_key[n_nine][0] = 0;
  for (int i = 0; i < n_frames; i++)
    if (&g_frames[i].f == f) snprintf(g_nine_key[n_nine], sizeof g_nine_key[n_nine], "%s/%s", g_frames[i].key, g_frames[i].frame);
  g_nine_x[n_nine] = x;
  g_nine_y[n_nine] = y;
  g_nine_w[n_nine] = w;
  g_nine_h[n_nine] = h;
  n_nine++;
}
void ui_window(float x, float y, float w, float h, win_variant v) {
  (void)v;
  if (n_wins >= 8) return;
  g_wins[n_wins].x = x, g_wins[n_wins].y = y, g_wins[n_wins].w = w, g_wins[n_wins].h = h, g_wins[n_wins].screen = g_which;
  n_wins++;
}
static void record(const char* key, const char* frame, float x, float y, float scale, rr_color tint) {
  if (n_images >= IMAGES_MAX) return;
  image_t* im = &g_images[n_images++];
  snprintf(im->key, sizeof im->key, "%s", key);
  snprintf(im->frame, sizeof im->frame, "%s", frame ? frame : "");
  im->x = x;
  im->y = y;
  im->scale = scale;
  im->tint = tint;
  im->screen = g_which;
}
void img_draw(const char* key, const char* frame, float x, float y, float ox, float oy) {
  (void)ox, (void)oy;
  record(key, frame, x, y, 1.0f, 0xffffffffu);
}
void img_draw_opts(const char* key, const char* frame, float x, float y, const rr_draw_opts* o) { record(key, frame, x, y, o->scale_x, o->tint); }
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
rr_color text_color(text_style s, bool shadow) { return (rr_color)(0x01000000u | ((unsigned)s << 8) | (shadow ? 1u : 0u)); }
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
    d->font_px = o ? o->font_px : 0;
    d->align_x100 = o ? (int)(o->origin_x * 100.0f) : 0;
    d->color = o ? o->color : 0;
    snprintf(d->text, sizeof d->text, "%s", s);
  }
  return 6.0f * (float)strlen(s);
}
const char* i18n_raw(const char* key) {
  static const struct {
    const char *key, *text;
  } LOC[] = {{"pokemonInfoContainer:form", "Form"}, {"pokemonInfoContainer:ability", "Ability"}, {"pokemonInfoContainer:nature", "Nature"}, {"pokedexUiHandler:menuEggMoves", "Egg Moves"},
             {"pokemonInfo:stat.hpShortened", "HP"}, {"pokemonInfo:stat.atkShortened", "Atk"}, {"pokemonInfo:stat.defShortened", "Def"},
             {"pokemonInfo:stat.spatkShortened", "SpAtk"}, {"pokemonInfo:stat.spdefShortened", "SpDef"}, {"pokemonInfo:stat.spdShortened", "Spd"}};
  for (size_t i = 0; i < sizeof LOC / sizeof LOC[0]; i++)
    if (!strcmp(key, LOC[i].key)) return LOC[i].text;
  return NULL;
}
bool i18n_exists(const char* key) { return i18n_raw(key) != NULL; }
static char* rotbuf(void) {
  static char b[4][48];
  static int i;
  i = (i + 1) & 3;
  return b[i];
}
const char* i18n_species_name(int id) {
  char* b = rotbuf();
  snprintf(b, 48, "Species%d", id);
  return b;
}
const char* i18n_ability_name(int id) {
  char* b = rotbuf();
  snprintf(b, 48, "Ability%d", id);
  return b;
}
const char* i18n_move_name(int id) {
  char* b = rotbuf();
  snprintf(b, 48, "Move%d", id);
  return b;
}
const char* ra_nature_name(int nature, char* out, size_t n) {
  snprintf(out, n, "Nature%d", nature);
  return out;
}
void ra_icon(int species, int form, int gender, bool shiny, float x, float y, float scale, rr_color tint) {
  if (n_icons < 256) g_icons[n_icons++] = (icon_t){species, form, gender, shiny, x, y, scale, tint};
}
bool ra_sprite_load(int species, int form, int gender, bool shiny) {
  n_sprite_load++;
  g_sprite_species = species;
  g_sprite_form = form;
  g_sprite_gender = gender;
  g_sprite_shiny = shiny;
  return true;
}
static float g_spr_x, g_spr_y, g_spr_h;
bool ra_sprite_draw(float x, float y, uint32_t ms, float max_h) {
  (void)ms;
  g_spr_x = x;
  g_spr_y = y;
  g_spr_h = max_h;
  n_sprite_draw++;
  return true;
}
void pxa_tick(float dt) {
  (void)dt;
  n_tick++;
}
void starter_colors(int species_id, uint32_t* candy, uint32_t* overlay) {
  *candy = 0x100000u + (uint32_t)species_id;
  *overlay = 0x200000u + (uint32_t)species_id;
}

/* ------------------------------------------------------------------ helpers */
static esm_hatch H[120];
static int one = 1;
static void exited(void* arg) { n_exit += *(int*)arg; }

static void draw(int which) {
  n_drawn = n_images = n_rects = n_nine = n_icons = n_sprite_draw = n_wins = 0;
  g_oy = 0;
  g_which = which;
  g_top->draw(g_top, which ? RR_BOTTOM : RR_TOP);
}
static void press(ui_button b) { g_top->input(g_top, b); }
static void tick(float dt) {
  g_now += dt;
  g_top->update(g_top, dt);
}
static const drawn_t* text_at(float x, float y) {
  for (int i = 0; i < n_drawn; i++)
    if (g_drawn[i].x == x && g_drawn[i].y == y) return &g_drawn[i];
  return NULL;
}
static const drawn_t* text_is(const char* s) {
  for (int i = 0; i < n_drawn; i++)
    if (!strcmp(g_drawn[i].text, s)) return &g_drawn[i];
  return NULL;
}
static const image_t* frame_at(const char* key, const char* frame, float x, float y) {
  for (int i = 0; i < n_images; i++)
    if (!strcmp(g_images[i].key, key) && !strcmp(g_images[i].frame, frame) && g_images[i].x == x && g_images[i].y == y) return &g_images[i];
  return NULL;
}
static const image_t* image_at(const char* key, float x, float y) {
  for (int i = 0; i < n_images; i++)
    if (!strcmp(g_images[i].key, key) && g_images[i].x == x && g_images[i].y == y) return &g_images[i];
  return NULL;
}
static int count_images(const char* key) {
  int c = 0;
  for (int i = 0; i < n_images; i++)
    if (!strcmp(g_images[i].key, key)) c++;
  return c;
}
static const icon_t* icon_of(int species) {
  for (int i = 0; i < n_icons; i++)
    if (g_icons[i].species == species) return &g_icons[i];
  return NULL;
}

static esm_hatch mk(int species, int tier) {
  esm_hatch h;
  memset(&h, 0, sizeof h);
  h.species = species;
  h.tier = tier;
  h.gender = -1;
  h.nature = 3;
  h.caught_before = 1 | 4 | 16 | 128; /* a normal male of the first form and variant */
  h.ability_attr_before = 7;
  for (int i = 0; i < 6; i++) h.ivs[i] = 10 + i;
  h.candy = 17;
  h.root_ability[0] = 65;
  h.root_ability[1] = 65;
  h.root_ability[2] = 34;
  h.ability_id = 65;
  for (int i = 0; i < 4; i++) h.egg_move[i] = -1;
  return h;
}

static void open(int n, int block_ms) {
  egsummary_args a = {H, n, block_ms, exited, &one};
  egsummary_screen_open(&a);
}

static bool near(float a, float b) { return a - b < 0.01f && b - a < 0.01f; }
static bool window_at(float x, float y, float w, float h) {
  for (int i = 0; i < n_wins; i++)
    if (near(g_wins[i].x, x) && near(g_wins[i].y, y) && near(g_wins[i].w, w) && near(g_wins[i].h, h)) return true;
  return false;
}
/* the grid's left edge: 11 cells of 18 px, centred on the 320 px screen */
#define GX 61
/* the six names and values beside the hexagon (centre 296, 70, radius 40): centred above the top corner and below the bottom one, starting 4 px right of the
 * right corners, ending 4 px left of the left ones; the value and its "(+N)" one line under the name */
static void check_stats(const int iv[6], const char* const diff[6], const char* when) {
  static const char* const NAMES[6] = {"HP", "Atk", "Def", "SpAtk", "SpDef", "Spd"};
  static const float X[6] = {296, 333, 333, 259, 259, 296}, Y[6] = {12, 42, 82, 42, 82, 113};
  static const int ALIGN[6] = {50, 0, 0, 100, 100, 50};
  for (int s = 0; s < 6; s++) {
    const drawn_t* t = text_is(NAMES[s]);
    CHECK(t && t->style == TS_INSTRUCTIONS_TEXT && t->font_px == 0 && near(t->x, X[s]) && near(t->y, Y[s]) && t->align_x100 == ALIGN[s], "%s: the name of stat %s: %g,%g", when,
          NAMES[s], t ? (double)t->x : 0.0, t ? (double)t->y : 0.0);
    char v[16];
    snprintf(v, sizeof v, "%d", iv[s]);
    const float wv = 6.0f * (float)strlen(v), wd = diff[s] ? 6.0f * (float)strlen(diff[s]) : 0.0f;
    const float x0 = X[s] - (wv + wd) * (float)ALIGN[s] / 100.0f;
    const drawn_t* val = text_at(x0, Y[s] + 8);
    CHECK(val && !strcmp(val->text, v) && val->style == TS_INSTRUCTIONS_TEXT && val->align_x100 == 0, "%s: the value of stat %s at %g: %s", when, NAMES[s], (double)x0, val ? val->text : "none");
    const drawn_t* d = text_at(x0 + wv, Y[s] + 8);
    if (diff[s]) CHECK(d && !strcmp(d->text, diff[s]) && d->style == TS_INSTRUCTIONS_TEXT, "%s: the growth of stat %s: %s", when, NAMES[s], d ? d->text : "none");
    else CHECK(!d, "%s: no growth for stat %s", when, NAMES[s]);
  }
}

static void test_layout(void) {
  /* four hatches given out of order: tier 1 species 9; tier 0 species 25 (a new catch, shiny variant 1, female, hidden ability, an egg move); tier 0 species 4; tier 0 species 25 again */
  H[0] = mk(9, 1);
  H[1] = mk(25, 0);
  H[1].caught_before = 0;
  H[1].shiny = true;
  H[1].variant = 1;
  H[1].gender = 1;
  H[1].ability_index = 2;
  H[1].ability_id = 34;
  H[1].ability_attr_before = 0; /* it did not own the ability */
  H[1].egg_move_unlocked = true;
  H[1].egg_moves_now = 1;
  H[1].egg_move[0] = 33; /* Tackle */
  H[1].egg_move[1] = 45;
  H[1].egg_move[2] = 52;
  H[1].egg_move[3] = 53;
  H[1].candy = 9999;
  H[2] = mk(4, 0);
  H[3] = mk(25, 0);
  g_now = 5000;
  n_exit = n_select = n_error = 0;
  open(4, 1000);
  CHECK(g_top != NULL && !strcmp(g_top->name, "egsummary"), "the screen is set");
  draw(1);
  /* the order: tier 0 species 4, then 25, 25, then tier 1 species 9 */
  const icon_t* i4 = icon_of(4);
  const icon_t* i9 = icon_of(9);
  CHECK(i4 && i9 && n_icons == 4, "four icons: %d", n_icons);
  if (i4 && i9) {
    /* cell 0 of the grid: its container at (112, 9), the icon's top left 2 px left and 2 px below, 32 px at 0.5: the centre 6 px right and 10 px below */
    const int bob = ((int)(g_now / 200.0f)) & 1;
    CHECK(i4->x == GX - 2 + 8 && i4->y == 9 + 2 + 8 - 2 * bob, "species 4 first, under the cursor (bobs 2 px): %g,%g", i4->x, i4->y);
    CHECK(i4->scale == 0.5f && i4->tint == RR_RGBA(255, 255, 255, 255), "icon scale %g and no tint", i4->scale);
    CHECK(i9->x == GX + 3 * 18 - 2 + 8, "species 9 in cell 3 (x %g)", i9->x);
  }
  /* cells 1 and 2 are Pikachu: the first one a new catch (bobs 1 px, female, shiny), the second a known one (still) */
  int found25 = 0;
  const int bob = ((int)(g_now / 200.0f)) & 1;
  for (int i = 0; i < n_icons; i++)
    if (g_icons[i].species == 25) {
      found25++;
      const bool first = g_icons[i].x == GX + 18 - 2 + 8;
      CHECK(first || g_icons[i].x == GX + 36 - 2 + 8, "Pikachu in cell 1 or 2: x %g", g_icons[i].x);
      CHECK(g_icons[i].y == 9 + 2 + 8 - (first ? bob : 0), "Pikachu y %g (first %d)", g_icons[i].y, first);
      CHECK(g_icons[i].gender == (first ? 1 : 0) && g_icons[i].shiny == first, "gender %d shiny %d", g_icons[i].gender, g_icons[i].shiny);
    }
  CHECK(found25 == 2, "two Pikachu icons: %d", found25);
  /* marks of cell 1 (x 79, y 9): the shiny star tinted by variant 1, the hidden-ability capsule, the owned ball and the egg-move marker */
  const image_t* star = image_at("images/ui/shiny_small", 79 + 12, 9 + 2);
  CHECK(star && star->scale == 0.5f && star->tint == RR_RGBA(0x20, 0xf8, 0xf0, 255), "star: %p", (const void*)star);
  CHECK(image_at("images/ui/ha_capsule", 79 + 12, 9 + 8), "capsule");
  CHECK(image_at("images/ui/icon_owned", 79 + 12, 9 + 14), "owned ball");
  CHECK(image_at("images/ui/icon_egg_move", 79, 9 + 2), "egg move marker");
  CHECK(count_images("images/ui/shiny_small") == 1 && count_images("images/ui/ha_capsule") == 1 && count_images("images/ui/icon_owned") == 1 &&
            count_images("images/ui/icon_egg_move") == 1,
        "the other icons have no marks");
  CHECK(image_at("images/ui/select_cursor", GX - 1, 9 + 1), "the cursor on cell 0");
  CHECK(n_wins == 1 && window_at(GX - 6, 3, 214, 174), "one window, round the grid");
  CHECK(!count_images("images/ui/egg_summary_bg"), "upstream's one-screen background is not drawn");
}

static void test_panel(void) {
  /* the details of species 4 (cell 0), on the top screen */
  draw(0);
  CHECK(n_wins == 2 && window_at(8, 8, 184, 224) && window_at(200, 8, 192, 224), "two windows");
  const drawn_t* d = text_at(18, 14);
  CHECK(d && !strcmp(d->text, "0004") && d->style == TS_EGG_SUMMARY_DEX && d->font_px == 0, "number: %s", d ? d->text : "none");
  d = text_at(100, 126);
  CHECK(d && !strcmp(d->text, "Species4") && d->style == TS_EGG_SUMMARY_NAME && d->font_px == 0 && d->align_x100 == 50, "name: %s", d ? d->text : "none");
  d = text_at(30, 40);
  CHECK(d && !strcmp(d->text, "\xC3\x97" "17") && d->style == TS_SUMMARY && d->font_px == 0 && d->color == 0, "candy: %s", d ? d->text : "none");
  const image_t* egg = image_at("images/egg/egg_icons", 16, 100);
  CHECK(egg && egg->scale == 0.8f && !strcmp(egg->frame, "0"), "tier icon");
  const image_t* candy = frame_at("images/items", "candy", 16, 42);
  const image_t* overlay = frame_at("images/items", "candy_overlay", 16, 42);
  CHECK(candy && candy->scale == 0.5f && candy->tint == RR_RGBA(0x10, 0x00, 0x04, 255), "candy icon, tinted with the species' colour");
  CHECK(overlay && overlay->scale == 0.5f && overlay->tint == RR_RGBA(0x20, 0x00, 0x04, 255), "candy overlay, tinted with the other colour");
  /* labels end at x 70, texts start at x 74: ability y 166, nature y 186 (form hidden: the species has no form text) */
  d = text_at(70, 166);
  CHECK(d && !strcmp(d->text, "Ability") && d->align_x100 == 100 && d->style == TS_WINDOW, "ability label");
  d = text_at(74, 166);
  CHECK(d && !strcmp(d->text, "Ability65"), "ability text");
  d = text_at(70, 186);
  CHECK(d && !strcmp(d->text, "Nature"), "nature label");
  d = text_at(74, 186);
  CHECK(d && strstr(d->text, "Nature3"), "nature text: %s", d ? d->text : "none");
  CHECK(!text_at(70, 146), "no form label");
  CHECK(!text_at(172, 14) && !image_at("images/ui/shiny", 172, 36), "genderless, not shiny: no gender, no star");
  /* the six stat names and values beside the hexagon: a new species, so no growth */
  static const int IV[6] = {10, 11, 12, 13, 14, 15};
  static const char* diff[6];
  for (int s = 0; s < 6; s++) {
    static char b[6][16];
    snprintf(b[s], sizeof b[s], " (+%d)", IV[s]); /* caught before with IVs of 0: each grew by itself */
    diff[s] = b[s];
  }
  check_stats(IV, diff, "species 4");
  /* four egg-move bars under their title: 168 x 17 at x 212, every 18 px from y 154, the type frame "unknown" (no egg moves) */
  d = text_at(296, 136);
  CHECK(d && !strcmp(d->text, "Egg Moves") && d->align_x100 == 50, "the egg moves' title");
  int bars = 0;
  for (int i = 0; i < n_nine; i++)
    if (!strncmp(g_nine_key[i], "images/ui/type_bgs", 18)) {
      CHECK(near(g_nine_x[i], 212) && near(g_nine_y[i], 154 + 18 * bars) && near(g_nine_w[i], 168) && near(g_nine_h[i], 17), "bar %d: %g,%g %gx%g", bars, g_nine_x[i], g_nine_y[i], g_nine_w[i], g_nine_h[i]);
      bars++;
    }
  CHECK(bars == 4, "four bars: %d", bars);
  CHECK(n_icons == 0, "no icons on the top screen");
  draw(1);
  CHECK(!text_is("0004") && !text_is("Species4") && !text_is("HP") && !text_is("Egg Moves"), "no details on the bottom screen");
}

static const drawn_t* text_near(float x, float y) {
  for (int i = 0; i < n_drawn; i++)
    if (near(g_drawn[i].x, x) && near(g_drawn[i].y, y)) return &g_drawn[i];
  return NULL;
}

/* the form row, a male, the IV differences, all 31 (the gold chart), Manaphy's tier icon, the hexagon's rows and the type bars */
static void test_panel2(void) {
  H[0] = mk(25, 0);
  H[0].form = 1; /* Partner: a form the player does not own */
  H[0].gender = 0;
  H[0].caught_before = 1 | 4 | 16 | 128;
  for (int i = 0; i < 6; i++) {
    H[0].ivs[i] = 31;
    H[0].ivs_before[i] = i < 2 ? 31 : 20;
  }
  H[0].ivs[2] = 25;
  H[0].ivs_before[2] = 24; /* grew by 1 */
  H[0].ivs[3] = 26;
  H[0].egg_move[0] = 33;
  H[0].egg_moves_now = 1;
  H[1] = mk(489, 0);
  g_now = 120000;
  open(2, 0);
  draw(0);
  /* order: the same tier, species 25 first */
  const drawn_t* d = text_at(70, 146);
  CHECK(d && !strcmp(d->text, "Form") && d->color == text_color(TS_SUMMARY_BLUE, false), "the form label, blue: a form not owned");
  d = text_at(74, 146);
  CHECK(d && !strcmp(d->text, "Partner"), "the form text: %s", d ? d->text : "none");
  d = text_at(172, 14);
  CHECK(d && !strcmp(d->text, "\xE2\x99\x82") && d->color == RR_RGBA(0x40, 0xc8, 0xf8, 255), "male sign in its blue");
  CHECK(text_near(170, 14) == NULL, "no gender (+): the male was caught");
  CHECK(image_at("images/ui/shiny", 172, 36) == NULL, "not shiny");
  draw(1);
  {
    const icon_t* pi = icon_of(25);
    CHECK(pi && pi->form == 1 && pi->shiny == 0, "the icon is of the hatched form: %d", pi ? pi->form : -1);
  }
  draw(0);
  /* the stat line: a perfect IV is gold, "(+N)" is blue, an unchanged one has "(-)" */
  CHECK(text_is(" (-)") != NULL, "unchanged IVs: (-)");
  CHECK(text_is(" (+11)") != NULL && text_is(" (+11)")->color == text_color(TS_SUMMARY_BLUE, false), "an IV that grew by 11 (31 against 20): (+N), blue");
  CHECK(text_is(" (+1)") != NULL, "an IV that grew by 1 (25 against 24)");
  CHECK(text_is(" (+6)") != NULL, "an IV that grew by 6 (26 against 20)");
  int gold = 0;
  for (int i = 0; i < n_drawn; i++) gold += g_drawn[i].style == TS_INSTRUCTIONS_TEXT && g_drawn[i].color == text_color(TS_SUMMARY_GOLD, false);
  CHECK(gold == 4, "four IVs of 31 are gold: %d", gold);
  {
    static const int IV[6] = {31, 31, 25, 26, 31, 31};
    static const char* const DIFF[6] = {" (-)", " (-)", " (+1)", " (+6)", " (+11)", " (+11)"};
    check_stats(IV, DIFF, "grown");
  }
  /* the hexagon: rows of the background polygon (alpha 159, 0xd8e0f0) between y 20 and 54, the fill (alpha 191) smaller; the fill is gold only when all six are 31 */
  int bg_rows = 0, green = 0, goldfill = 0;
  float y_lo = 999, y_hi = -999, x_lo = 999, x_hi = -999;
  for (int i = 0; i < n_rects; i++) {
    if (g_rects[i].screen != 0 || g_rects[i].h != 1 || g_rects[i].w <= 1) continue;
    if (g_rects[i].c == RR_RGBA(0xd8, 0xe0, 0xf0, 159)) {
      bg_rows++;
      if (g_rects[i].y < y_lo) y_lo = g_rects[i].y;
      if (g_rects[i].y > y_hi) y_hi = g_rects[i].y;
      if (g_rects[i].x < x_lo) x_lo = g_rects[i].x;
      if (g_rects[i].x + g_rects[i].w > x_hi) x_hi = g_rects[i].x + g_rects[i].w;
    }
    green += g_rects[i].c == RR_RGBA(0x98, 0xd8, 0xa0, 191);
    goldfill += g_rects[i].c == RR_RGBA(0xf8, 0xd0, 0x38, 191);
  }
  const float cx = 296, cy = 70, r = 40;
  CHECK(bg_rows >= 76 && bg_rows <= 82, "the hexagon's background has about 2 x 40 rows: %d", bg_rows);
  CHECK(y_lo >= cy - r - 1 && y_hi <= cy + r + 1 && x_lo >= cx - 0.825f * r - 1 && x_hi <= cx + 0.825f * r + 1, "inside its box: y %g..%g x %g..%g", y_lo, y_hi, x_lo, x_hi);
  CHECK(green > 0 && goldfill == 0, "not all 31: the green fill");
  /* the shape: the rows near the top are narrower than the widest, which is 1.65 R; at 0.25 R below the top corner the width is 0.825 R */
  float widest = 0, at_quarter = -1;
  for (int i = 0; i < n_rects; i++)
    if (g_rects[i].screen == 0 && g_rects[i].h == 1 && g_rects[i].c == RR_RGBA(0xd8, 0xe0, 0xf0, 159)) {
      if (g_rects[i].w > widest) widest = g_rects[i].w;
      if (g_rects[i].y == (float)(int)(cy - 0.75f * r)) at_quarter = g_rects[i].w;
    }
  CHECK(widest > 1.65f * r - 1.5f && widest < 1.65f * r + 1.5f, "the widest row is 1.65 R: %g (R %g)", widest, r);
  CHECK(at_quarter > 0.825f * r - 2 && at_quarter < 0.825f * r + 2, "a quarter of the way down it is 0.825 R wide: %g", at_quarter);
  /* the egg-move bar: the move's type frame, its label centred at x 21.56 */
  int normal = 0;
  for (int i = 0; i < n_nine; i++) normal += !strcmp(g_nine_key[i], "images/ui/type_bgs/normal");
  CHECK(normal == 1, "the unlocked egg move's bar has its type's frame");
  d = text_near(296, 158);
  CHECK(d && !strcmp(d->text, "(+) Move33") && d->style == TS_MOVE_LABEL && d->font_px == 0 && d->align_x100 == 50, "the egg move label centred on its bar");
  /* five 31 and a 30: still the green fill */
  for (int i = 0; i < 6; i++) H[0].ivs[i] = 31;
  H[0].ivs[4] = 30;
  open(2, 0);
  draw(0);
  goldfill = green = 0;
  for (int i = 0; i < n_rects; i++) {
    goldfill += g_rects[i].c == RR_RGBA(0xf8, 0xd0, 0x38, 191);
    green += g_rects[i].c == RR_RGBA(0x98, 0xd8, 0xa0, 191);
  }
  CHECK(green > 0 && goldfill == 0, "a 30 among the 31s is not gold");
  /* all six 31: gold fill; and Manaphy's tier icon */
  H[0].ivs[4] = 31;
  open(2, 0);
  draw(0);
  goldfill = green = 0;
  for (int i = 0; i < n_rects; i++) {
    goldfill += g_rects[i].c == RR_RGBA(0xf8, 0xd0, 0x38, 191);
    green += g_rects[i].c == RR_RGBA(0x98, 0xd8, 0xa0, 191);
  }
  CHECK(goldfill > 0 && green == 0, "all six 31: the gold fill");
  int bgrows = 0;
  for (int i = 0; i < n_rects; i++) bgrows += g_rects[i].c == RR_RGBA(0xd8, 0xe0, 0xf0, 159);
  CHECK(goldfill == bgrows, "at 31 of 31 the fill is the whole hexagon: %d rows against %d", goldfill, bgrows);
  /* 31 and 8 in turn around the drawing order (vertices 0, 1, 2, 5, 4, 3): a three-pointed star. Upstream's polygon leaves the notches empty, so the rows
   * below the lower notch have two runs of fill; the shape is about 8 / 31 of the hexagon */
  {
    static const int STAR[6] = {31, 8, 31, 8, 31, 8};
    for (int i = 0; i < 6; i++) H[0].ivs[i] = (uint8_t)STAR[i];
    open(2, 0);
    draw(0);
    int rows = 0, split = 0;
    float area = 0, hexagon = 0;
    for (int i = 0; i < n_rects; i++) {
      if (g_rects[i].screen != 0 || g_rects[i].h != 1) continue;
      if (g_rects[i].c == RR_RGBA(0xd8, 0xe0, 0xf0, 159)) hexagon += g_rects[i].w;
      if (g_rects[i].c != RR_RGBA(0x98, 0xd8, 0xa0, 191)) continue;
      area += g_rects[i].w;
      int first = 1, again = 0;
      for (int k = 0; k < n_rects; k++) {
        if (k == i || g_rects[k].screen != 0 || g_rects[k].h != 1 || g_rects[k].c != g_rects[i].c || g_rects[k].y != g_rects[i].y) continue;
        if (k < i) first = 0;
        else again = 1;
      }
      rows += first;
      split += first && again;
    }
    CHECK(rows > 10 && split >= 3, "a notched shape has rows with two runs: %d of %d", split, rows);
    CHECK(area > 0.18f * hexagon && area < 0.34f * hexagon, "the notches are not filled: %g of %g px", (double)area, (double)hexagon);
  }
  press(BTN_RIGHT);
  draw(0);
  CHECK(image_at("images/egg/egg_icons", 16, 100) && !strcmp(image_at("images/egg/egg_icons", 16, 100)->frame, "manaphy"), "Manaphy's own egg icon");
}

static void test_cursor_panel(void) {
  /* the cursor moves to the first Pikachu (cell 1): the panel is its */
  const int s0 = n_select;
  press(BTN_RIGHT);
  CHECK(n_select == s0 + 1, "the sound");
  draw(0);
  CHECK(text_is("0025") != NULL && text_is("Species25") != NULL, "Pikachu's number and name");
  CHECK(text_at(172, 14) && !strcmp(text_at(172, 14)->text, "\xE2\x99\x80"), "female sign at (172, 14)");
  const drawn_t* c = text_at(30, 40);
  CHECK(c && !strcmp(c->text, "\xC3\x97" "9999") && c->color == text_color(TS_SUMMARY_GOLD, false), "the candy count at the cap is gold");
  const drawn_t* ab = text_at(74, 166);
  CHECK(ab && !strcmp(ab->text, "Ability34") && ab->color == text_color(TS_MONEY, false), "the hidden ability in the money colour");
  const image_t* pstar = image_at("images/ui/shiny", 172, 36);
  CHECK(pstar != NULL && pstar->scale == 0.75f && pstar->tint == RR_RGBA(0x20, 0xf8, 0xf0, 255), "the shiny star at (172, 36), the variant's tint");
  const drawn_t* nw = text_at(170, 14);
  CHECK(nw && !strcmp(nw->text, "(+)") && nw->align_x100 == 100, "gender (+) ending left of the sign");
  const drawn_t* snew = text_at(170, 34);
  CHECK(snew && !strcmp(snew->text, "(+)") && snew->align_x100 == 100, "shiny (+) ending left of the star");
  const drawn_t* ln = text_at(70, 166);
  CHECK(ln && ln->color == text_color(TS_SUMMARY_BLUE, false), "the ability label is blue: not owned");
  /* the egg moves' labels */
  CHECK(text_is("(+) Move33") != NULL, "the unlocked egg move");
  CHECK(text_is("???") != NULL, "a locked one");
  /* moving where nothing is: left of cell 0 wraps (the grid wraps), a move that changes nothing makes no sound */
  const int s1 = n_select;
  press(BTN_RIGHT);
  press(BTN_RIGHT);
  CHECK(n_select == s1 + 2, "two more moves");
  press(BTN_LEFT);
  CHECK(n_select == s1 + 3, "left");
  press(BTN_ACTION); /* no meaning */
}

static void test_edges(void) {
  H[0] = mk(1, 0);
  g_now = 15000;
  open(1, 0);
  n_select = 0;
  press(BTN_DOWN);
  press(BTN_UP);
  press(BTN_LEFT);
  press(BTN_RIGHT);
  CHECK(n_select == 0, "one hatch: no move changes anything, no sound (%d)", n_select);
}

static void test_cancel(void) {
  g_now = 20000;
  n_exit = n_select = n_error = 0;
  open(4, 1000);
  press(BTN_CANCEL);
  CHECK(n_error == 1 && n_exit == 0 && n_select == 0, "B is refused during the block: error %d exit %d", n_error, n_exit);
  tick(900);
  press(BTN_CANCEL);
  CHECK(n_error == 2 && n_exit == 0, "still blocked at 900 ms");
  tick(150);
  press(BTN_CANCEL);
  CHECK(n_error == 2 && n_exit == 1 && n_select == 1, "B leaves once the block has passed: exit %d", n_exit);
  press(BTN_CANCEL);
  press(BTN_DOWN);
  CHECK(n_exit == 1, "and only once");
  /* Always: 2 s */
  g_now = 40000;
  n_exit = n_error = 0;
  open(4, 2000);
  tick(1500);
  press(BTN_CANCEL);
  CHECK(n_exit == 0 && n_error == 1, "2 s block");
  tick(600);
  press(BTN_CANCEL);
  CHECK(n_exit == 1, "left after 2.1 s");
}

static void test_sprite_and_tick(void) {
  g_now = 60000;
  H[0] = mk(25, 0);
  H[0].form = 3;
  H[0].gender = 1;
  H[0].shiny = true;
  H[1] = mk(26, 0);
  H[2] = mk(27, 0);
  H[3] = mk(28, 0);
  open(4, 0);
  n_sprite_load = 0;
  n_tick = 0;
  tick(50);
  CHECK(n_tick == 1 && n_sprite_load == 0, "the sprite waits for the cursor to rest");
  tick(100);
  CHECK(n_sprite_load == 1 && g_sprite_species == 25 && g_sprite_form == 3 && g_sprite_gender == 1 && g_sprite_shiny == 1, "the first hatch's sprite loads: %d form %d gender %d shiny %d x%d",
        g_sprite_species, g_sprite_form, g_sprite_gender, g_sprite_shiny, n_sprite_load);
  tick(500);
  CHECK(n_sprite_load == 1, "loaded once");
  draw(0);
  CHECK(n_sprite_draw == 1 && g_spr_x == 100 && g_spr_y == 78 && g_spr_h == 84, "and drawn at (100, 78), at most 84 px tall: %g,%g %g", g_spr_x, g_spr_y, g_spr_h);
  press(BTN_RIGHT);
  tick(100);
  press(BTN_RIGHT);
  tick(100);
  CHECK(n_sprite_load == 1, "a held direction loads nothing: each press starts the wait again");
  tick(50);
  CHECK(n_sprite_load == 2 && g_sprite_species == 27 && g_sprite_gender == 0 && g_sprite_form == 0 && g_sprite_shiny == 0, "the sprite of the one it rests on: %d gender %d", g_sprite_species, g_sprite_gender);
}

static void test_top_and_bottom(void) {
  open(4, 0);
  draw(0);
  CHECK(g_rects[0].x == 0 && g_rects[0].y == 0 && g_rects[0].w == 400 && g_rects[0].h == 240 && g_rects[0].screen == 0, "the top screen filled");
  CHECK(n_drawn > 0 && n_wins == 2 && n_icons == 0 && !text_is("B: back"), "details on top, no grid, no hints");
  draw(1);
  CHECK(g_rects[0].x == 0 && g_rects[0].y == 0 && g_rects[0].w == 320 && g_rects[0].h == 240, "the bottom screen filled");
  CHECK(g_rects[1].w == 320 && g_rects[1].h == 180 && g_rects[1].y == 30, "the canvas is centred: 30 px down");
  const drawn_t* h = text_is("B: back");
  CHECK(h && h->y == 224 && h->x == 10, "the hint");
  CHECK(text_is("D-pad: move") != NULL, "the other hint");
}

static void test_scroll(void) {
  for (int i = 0; i < 120; i++) H[i] = mk(1 + i % 50, i % 4);
  g_now = 80000;
  open(100, 0);
  draw(1);
  CHECK(n_icons == 99, "99 icons for 100 hatches: %d", n_icons);
  int bar = 0;
  for (int i = 0; i < n_nine; i++) bar += !strcmp(g_nine_key[i], "images/ui/scroll_bar/");
  CHECK(bar == 1, "the scroll bar shows over 99: %d", bar);
  for (int i = 0; i < 9; i++) press(BTN_DOWN);
  draw(1);
  CHECK(n_icons == 100 - 11, "one row down: 89 hatches left to show (%d)", n_icons);
  for (int i = 0; i < n_nine; i++)
    if (!strcmp(g_nine_key[i], "images/ui/scroll_bar/")) CHECK(g_nine_x[i] == GX + 11 * 18 && g_nine_y[i] == 12 && g_nine_w[i] == 4 && g_nine_h[i] == 160, "the bar right of the grid, 4 x 160: %g,%g %gx%g", g_nine_x[i], g_nine_y[i], g_nine_w[i], g_nine_h[i]);
  /* a tap on the column where the scroll bar is does not pick a hatch, and one on the bottom row of icons does (it is below the hint band's top) */
  g_top = g_top;
  CHECK(!g_top->touch(g_top, GX + 11 * 18 + 2, 30 + 9 + 5), "a tap right of the last column");
  CHECK(g_top->touch(g_top, GX + 5, 30 + 9 + 8 * 18 + 5), "a tap on the bottom row of icons");
  open(99, 0);
  draw(1);
  bar = 0;
  for (int i = 0; i < n_nine; i++) bar += !strcmp(g_nine_key[i], "images/ui/scroll_bar/");
  CHECK(bar == 0 && n_icons == 99, "99 hatches are nine rows: no scroll bar");
  open(40, 0);
  draw(1);
  bar = 0;
  for (int i = 0; i < n_nine; i++) bar += !strcmp(g_nine_key[i], "images/ui/scroll_bar/");
  CHECK(bar == 0 && n_icons == 40, "no scroll bar over 40 hatches");
}

static void test_touch(void) {
  for (int i = 0; i < 4; i++) H[i] = mk(1 + i, 0);
  g_now = 100000;
  open(4, 0);
  n_select = 0;
  /* a tap on cell 2 (x 97..115, y 9..27 of the canvas, 30 px down): the cursor goes there */
  CHECK(g_top->touch(g_top, GX + 2 * 18 + 5, 30 + 9 + 5), "tap on an icon");
  CHECK(n_select == 1, "its sound");
  draw(0);
  CHECK(text_is("Species3") != NULL, "the panel is Species3's");
  CHECK(!g_top->touch(g_top, GX + 8 * 18 + 5, 30 + 9 + 5), "an empty cell is not a tap");
  n_exit = 0;
  CHECK(g_top->touch(g_top, 12, 226), "tap on the B hint");
  CHECK(n_exit == 1, "leaves");
}

static void test_copy_and_empty(void) {
  H[0] = mk(1, 0);
  open(1, 0);
  H[0].species = 99;
  draw(0);
  CHECK(text_is("Species1") != NULL && text_is("Species99") == NULL, "the hatches are copied");
  n_exit = 0;
  g_top = NULL;
  egsummary_args a = {H, 0, 0, exited, &one};
  egsummary_screen_open(&a);
  CHECK(n_exit == 1 && g_top == NULL, "nothing to show: leaves at once, no screen");
  /* overlay: pushed over the screen below, not set in its place */
  n_exit = 0;
  g_pushed = 0;
  H[0] = mk(4, 0);
  egsummary_args o = {H, 1, 0, exited, &one, true};
  egsummary_screen_open(&o);
  CHECK(g_pushed == 1 && g_top != NULL, "overlay: ui_push");
  g_pushed = 0;
  open(1, 0);
  CHECK(g_pushed == 0 && g_top != NULL, "otherwise ui_set");
}

int main(void) {
  test_layout();
  test_panel();
  test_cursor_panel();
  test_panel2();
  test_edges();
  test_cancel();
  test_sprite_and_tick();
  test_top_and_bottom();
  test_scroll();
  test_touch();
  test_copy_and_empty();
  printf("egsummary_screen_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

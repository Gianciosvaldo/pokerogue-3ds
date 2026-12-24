/* egsummary_screen_test: the Egg Summary screen (source/egsummary_screen.c) on the host, over the real model and data feed and a fake drawing layer.
 *
 *   make egsummary_screen_test && build/egsummary_screen_test
 *
 * Checks: the listing order, each cell's icon at upstream's place (the icon's top left 2 px left of and below the cell, scale 0.5) with its marks (star, capsule,
 * ball, egg-move marker) at upstream's offsets and the star's variant tint, the cursor, the bob (the active icon 2 px, a new one 1 px, every 200 ms), the
 * panel for the hatch under the cursor (number, name, candy, tier icon, gender and "(+)", shiny, form, ability, nature with their labels and colours, the six
 * stats and IVs of the hexagon, the four egg-move bars) at upstream's x and y, D-pad moves with the sound only when something moved, the panel following
 * the cursor, scrolling past nine rows with the scroll bar (only over 99 hatches), a tap on an icon, B refused with the error sound until the block has
 * passed and leaving once after it, the sprite loaded only after the cursor has rested, the hatches are copied, nothing on the top screen but the background,
 * the bottom screen filled over its whole 320 x 240 with the canvas 30 px down. Exit 1 on a failed check. */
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
  } LOC[] = {{"pokemonInfoContainer:form", "Form"}, {"pokemonInfoContainer:ability", "Ability"}, {"pokemonInfoContainer:nature", "Nature"},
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
  n_drawn = n_images = n_rects = n_nine = n_icons = n_sprite_draw = 0;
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
    if (g_drawn[i].screen == 1 && g_drawn[i].x == x && g_drawn[i].y == y) return &g_drawn[i];
  return NULL;
}
static const drawn_t* text_is(const char* s) {
  for (int i = 0; i < n_drawn; i++)
    if (g_drawn[i].screen == 1 && !strcmp(g_drawn[i].text, s)) return &g_drawn[i];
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
    CHECK(i4->x == 112 - 2 + 8 && i4->y == 9 + 2 + 8 - 2 * bob, "species 4 first, under the cursor (bobs 2 px): %g,%g", i4->x, i4->y);
    CHECK(i4->scale == 0.5f && i4->tint == RR_RGBA(255, 255, 255, 255), "icon scale %g and no tint", i4->scale);
    CHECK(i9->x == 112 + 3 * 18 - 2 + 8, "species 9 in cell 3 (x %g)", i9->x);
  }
  /* cells 1 and 2 are Pikachu: the first one a new catch (bobs 1 px, female, shiny), the second a known one (still) */
  int found25 = 0;
  const int bob = ((int)(g_now / 200.0f)) & 1;
  for (int i = 0; i < n_icons; i++)
    if (g_icons[i].species == 25) {
      found25++;
      const bool first = g_icons[i].x == 112 + 18 - 2 + 8;
      CHECK(first || g_icons[i].x == 112 + 36 - 2 + 8, "Pikachu in cell 1 or 2: x %g", g_icons[i].x);
      CHECK(g_icons[i].y == 9 + 2 + 8 - (first ? bob : 0), "Pikachu y %g (first %d)", g_icons[i].y, first);
      CHECK(g_icons[i].gender == (first ? 1 : 0) && g_icons[i].shiny == first, "gender %d shiny %d", g_icons[i].gender, g_icons[i].shiny);
    }
  CHECK(found25 == 2, "two Pikachu icons: %d", found25);
  /* marks of cell 1 (x 130, y 9): the shiny star tinted by variant 1, the hidden-ability capsule, the owned ball and the egg-move marker */
  const image_t* star = image_at("images/ui/shiny_small", 130 + 12, 9 + 2);
  CHECK(star && star->scale == 0.5f && star->tint == RR_RGBA(0x20, 0xf8, 0xf0, 255), "star: %p", (const void*)star);
  CHECK(image_at("images/ui/ha_capsule", 130 + 12, 9 + 8), "capsule");
  CHECK(image_at("images/ui/icon_owned", 130 + 12, 9 + 14), "owned ball");
  CHECK(image_at("images/ui/icon_egg_move", 130, 9 + 2), "egg move marker");
  CHECK(count_images("images/ui/shiny_small") == 1 && count_images("images/ui/ha_capsule") == 1 && count_images("images/ui/icon_owned") == 1 &&
            count_images("images/ui/icon_egg_move") == 1,
        "the other icons have no marks");
  CHECK(image_at("images/ui/select_cursor", 112 - 1, 9 + 1), "the cursor on cell 0");
  CHECK(image_at("images/ui/egg_summary_bg", 0, 0), "the background");
}

static void test_panel(void) {
  /* the panel of species 4 (cell 0): number, name, candy, tier icon, labels */
  draw(1);
  const drawn_t* d = text_at(84, 107);
  CHECK(d && !strcmp(d->text, "0004") && d->style == TS_EGG_SUMMARY_DEX && d->font_px == 78, "number: %s", d ? d->text : "none");
  d = text_at(7, 109);
  CHECK(d && !strcmp(d->text, "Species4") && d->style == TS_EGG_SUMMARY_NAME && d->font_px == 64, "name: %s", d ? d->text : "none");
  d = text_at(14, 40);
  CHECK(d && !strcmp(d->text, "\xC3\x97" "17") && d->style == TS_SUMMARY && d->font_px == 56, "candy: %s", d ? d->text : "none");
  const image_t* egg = image_at("images/egg/egg_icons", -5, 90);
  CHECK(egg && egg->scale == 0.8f && !strcmp(egg->frame, "0"), "tier icon");
  const image_t* candy = frame_at("images/items", "candy", 4.5f, 40);
  const image_t* overlay = frame_at("images/items", "candy_overlay", 4.5f, 40);
  CHECK(candy && candy->scale == 0.5f && candy->tint == RR_RGBA(0x10, 0x00, 0x04, 255), "candy icon, tinted with the species' colour");
  CHECK(overlay && overlay->scale == 0.5f && overlay->tint == RR_RGBA(0x20, 0x00, 0x04, 255), "candy overlay, tinted with the other colour");
  /* labels right-aligned at x 34, texts at x 36: ability y 120, nature y 135 (form hidden: the species has no form text) */
  d = text_at(34, 120);
  CHECK(d && !strcmp(d->text, "Ability") && d->align_x100 == 100, "ability label");
  d = text_at(36, 120);
  CHECK(d && !strcmp(d->text, "Ability65"), "ability text");
  d = text_at(34, 135);
  CHECK(d && !strcmp(d->text, "Nature"), "nature label");
  d = text_at(36, 135);
  CHECK(d && strstr(d->text, "Nature3"), "nature text: %s", d ? d->text : "none");
  CHECK(!text_at(34, 162), "no form label");
  CHECK(!text_at(100, 7) && !text_at(93, 96), "genderless, not shiny: no gender, no star");
  /* the six stat names and values around the hexagon */
  const char* const names[6] = {"HP", "Atk", "Def", "SpAtk", "SpDef", "Spd"};
  for (int s = 0; s < 6; s++) {
    const drawn_t* t = text_is(names[s]);
    CHECK(t && t->style == TS_STATS_HEXAGON && t->font_px == 44, "stat %s", names[s]);
    char v[16];
    snprintf(v, sizeof v, "%d", 10 + s);
    const drawn_t* val = text_is(v);
    CHECK(val != NULL, "iv %s", v);
  }
  /* four egg-move bars: 40.48 wide, at y = 9, 15, 21, 27, the type frame "unknown" (no egg moves) */
  int bars = 0;
  for (int i = 0; i < n_nine; i++)
    if (!strncmp(g_nine_key[i], "images/ui/type_bgs", 18)) {
      CHECK(g_nine_y[i] == 9 + 6 * bars, "bar %d at y %g", bars, g_nine_y[i]);
      CHECK(near(g_nine_x[i], 11 + (70.0f - 92.0f) * 0.44f) && near(g_nine_w[i], 92 * 0.44f) && near(g_nine_h[i], 14 * 0.44f), "bar %d: %g,%g %gx%g", bars, g_nine_x[i], g_nine_y[i], g_nine_w[i], g_nine_h[i]);
      bars++;
    }
  CHECK(bars == 4, "four bars: %d", bars);
}


static const drawn_t* text_near(float x, float y) {
  for (int i = 0; i < n_drawn; i++)
    if (g_drawn[i].screen == 1 && near(g_drawn[i].x, x) && near(g_drawn[i].y, y)) return &g_drawn[i];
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
  draw(1);
  /* order: the same tier, species 25 first */
  const drawn_t* d = text_at(34, 162);
  CHECK(d && !strcmp(d->text, "Form") && d->color == text_color(TS_SUMMARY_BLUE, false), "the form label, blue: a form not owned");
  d = text_at(36, 162);
  CHECK(d && !strcmp(d->text, "Partner"), "the form text: %s", d ? d->text : "none");
  d = text_at(100, 7);
  CHECK(d && !strcmp(d->text, "\xE2\x99\x82") && d->color == RR_RGBA(0x40, 0xc8, 0xf8, 255), "male sign in its blue");
  CHECK(text_near(11 + 79, 9 - 2) == NULL, "no gender (+): the male was caught");
  CHECK(image_at("images/ui/shiny", 93, 96) == NULL, "not shiny");
  /* the stat line: a perfect IV is gold, "(+N)" is blue, an unchanged one has "(-)" */
  const icon_t* pi = icon_of(25);
  CHECK(pi && pi->form == 1 && pi->shiny == 0, "the icon is of the hatched form: %d", pi ? pi->form : -1);
  CHECK(text_is(" (-)") != NULL, "unchanged IVs: (-)");
  CHECK(text_is(" (+11)") != NULL && text_is(" (+11)")->color == text_color(TS_SUMMARY_BLUE, false), "an IV that grew by 11 (31 against 20): (+N), blue");
  CHECK(text_is(" (+1)") != NULL, "an IV that grew by 1 (25 against 24)");
  CHECK(text_is(" (+6)") != NULL, "an IV that grew by 6 (26 against 20)");
  int gold = 0;
  for (int i = 0; i < n_drawn; i++) gold += g_drawn[i].screen == 1 && g_drawn[i].style == TS_STATS_HEXAGON && g_drawn[i].color == text_color(TS_SUMMARY_GOLD, false);
  CHECK(gold == 4, "four IVs of 31 are gold: %d", gold);
  /* the hexagon: rows of the background polygon (alpha 159, 0xd8e0f0) between y 20 and 54, the fill (alpha 191) smaller; the fill is gold only when all six are 31 */
  int bg_rows = 0, green = 0, goldfill = 0;
  float y_lo = 999, y_hi = -999, x_lo = 999, x_hi = -999;
  for (int i = 0; i < n_rects; i++) {
    if (g_rects[i].screen != 1 || g_rects[i].h != 1 || g_rects[i].w <= 1) continue;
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
  const float cx = 41.0f + 48.0f * 0.7f, cy = 6.0f + 44.0f * 0.7f, r = 24.0f * 0.7f;
  CHECK(bg_rows >= 30 && bg_rows <= 36, "the hexagon's background has about 2 x 16.8 rows: %d", bg_rows);
  CHECK(y_lo >= 30 + cy - r - 1 && y_hi <= 30 + cy + r + 1 && x_lo >= cx - 0.825f * r - 1 && x_hi <= cx + 0.825f * r + 1, "inside its box: y %g..%g x %g..%g", y_lo, y_hi, x_lo, x_hi);
  CHECK(green > 0 && goldfill == 0, "not all 31: the green fill");
  /* the shape: the rows near the top are narrower than the widest, which is 1.65 R; at 0.25 R below the top corner the width is 0.825 R */
  float widest = 0, at_quarter = -1;
  for (int i = 0; i < n_rects; i++)
    if (g_rects[i].screen == 1 && g_rects[i].h == 1 && g_rects[i].c == RR_RGBA(0xd8, 0xe0, 0xf0, 159)) {
      if (g_rects[i].w > widest) widest = g_rects[i].w;
      if (g_rects[i].y == (float)(int)(30 + cy - 0.75f * r)) at_quarter = g_rects[i].w;
    }
  CHECK(widest > 1.65f * r - 1.5f && widest < 1.65f * r + 1.5f, "the widest row is 1.65 R: %g (R %g)", widest, r);
  CHECK(at_quarter > 0.825f * r - 1.5f && at_quarter < 0.825f * r + 1.5f, "a quarter of the way down it is 0.825 R wide: %g", at_quarter);
  /* the stat labels at upstream's points: HP above the top corner */
  CHECK(text_near(cx, cy - r * 1.325f - 4.0f * 0.7f) && !strcmp(text_near(cx, cy - r * 1.325f - 4.0f * 0.7f)->text, "HP"), "the HP label above the top corner");
  CHECK(text_near(cx + r * 0.825f * 1.325f, cy + r * 0.5f * 1.325f - 2.8f) != NULL, "the Def label right of the lower right corner");
  /* the egg-move bar: the move's type frame, its label centred at x 21.56 */
  int normal = 0;
  for (int i = 0; i < n_nine; i++) normal += !strcmp(g_nine_key[i], "images/ui/type_bgs/normal");
  CHECK(normal == 1, "the unlocked egg move's bar has its type's frame");
  d = text_near(11 + (70.0f - 46.0f) * 0.44f, 9);
  CHECK(d && !strcmp(d->text, "(+) Move33") && d->font_px == 21 && d->align_x100 == 50, "the egg move label centred on its bar");
  /* five 31 and a 30: still the green fill */
  for (int i = 0; i < 6; i++) H[0].ivs[i] = 31;
  H[0].ivs[4] = 30;
  open(2, 0);
  draw(1);
  goldfill = green = 0;
  for (int i = 0; i < n_rects; i++) {
    goldfill += g_rects[i].c == RR_RGBA(0xf8, 0xd0, 0x38, 191);
    green += g_rects[i].c == RR_RGBA(0x98, 0xd8, 0xa0, 191);
  }
  CHECK(green > 0 && goldfill == 0, "a 30 among the 31s is not gold");
  /* all six 31: gold fill; and Manaphy's tier icon */
  H[0].ivs[4] = 31;
  open(2, 0);
  draw(1);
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
    draw(1);
    int rows = 0, split = 0;
    float area = 0, hexagon = 0;
    for (int i = 0; i < n_rects; i++) {
      if (g_rects[i].screen != 1 || g_rects[i].h != 1) continue;
      if (g_rects[i].c == RR_RGBA(0xd8, 0xe0, 0xf0, 159)) hexagon += g_rects[i].w;
      if (g_rects[i].c != RR_RGBA(0x98, 0xd8, 0xa0, 191)) continue;
      area += g_rects[i].w;
      int first = 1, again = 0;
      for (int k = 0; k < n_rects; k++) {
        if (k == i || g_rects[k].screen != 1 || g_rects[k].h != 1 || g_rects[k].c != g_rects[i].c || g_rects[k].y != g_rects[i].y) continue;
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
  draw(1);
  CHECK(image_at("images/egg/egg_icons", -5, 90) && !strcmp(image_at("images/egg/egg_icons", -5, 90)->frame, "manaphy"), "Manaphy's own egg icon");
}

static void test_cursor_panel(void) {
  /* the cursor moves to the first Pikachu (cell 1): the panel is its */
  const int s0 = n_select;
  press(BTN_RIGHT);
  CHECK(n_select == s0 + 1, "the sound");
  draw(1);
  CHECK(text_is("0025") != NULL && text_is("Species25") != NULL, "Pikachu's number and name");
  CHECK(text_at(100, 7) && !strcmp(text_at(100, 7)->text, "\xE2\x99\x80"), "female sign at (100, 7)");
  const drawn_t* c = text_at(14, 40);
  CHECK(c && !strcmp(c->text, "\xC3\x97" "9999") && c->color == text_color(TS_SUMMARY_GOLD, false), "the candy count at the cap is gold");
  const drawn_t* ab = text_at(36, 120);
  CHECK(ab && !strcmp(ab->text, "Ability34") && ab->color == text_color(TS_MONEY, false), "the hidden ability in the money colour");
  const image_t* pstar = image_at("images/ui/shiny", 11 + 82, 9 + 87);
  CHECK(pstar != NULL && pstar->scale == 0.75f && pstar->tint == RR_RGBA(0x20, 0xf8, 0xf0, 255), "the shiny star at (93, 96), the variant's tint");
  const drawn_t* nw = text_at(11 + 79, 9 - 2);
  CHECK(nw && !strcmp(nw->text, "(+)"), "gender (+) at (90, 7)");
  const drawn_t* snew = text_at(11 + 72, 9 + 87);
  CHECK(snew && !strcmp(snew->text, "(+)"), "shiny (+) at (83, 96)");
  const drawn_t* ln = text_at(34, 120);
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
  draw(1);
  CHECK(n_sprite_draw == 1 && g_spr_x == 54 && g_spr_y == 80 && g_spr_h == 77, "and drawn at (54, 80), at most 77 px tall: %g,%g %g", g_spr_x, g_spr_y, g_spr_h);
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
  CHECK(n_rects == 1 && g_rects[0].w == 400 && g_rects[0].h == 240 && n_drawn == 0 && n_images == 0, "the top screen: only the background (%d rects)", n_rects);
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
    if (!strcmp(g_nine_key[i], "images/ui/scroll_bar/")) CHECK(g_nine_x[i] == 310 && g_nine_y[i] == 12 && g_nine_w[i] == 4 && g_nine_h[i] == 160, "the bar at (310, 12), 4 x 160: %g,%g %gx%g", g_nine_x[i], g_nine_y[i], g_nine_w[i], g_nine_h[i]);
  /* a tap on the column where the scroll bar is does not pick a hatch, and one on the bottom row of icons does (it is below the hint band's top) */
  g_top = g_top;
  CHECK(!g_top->touch(g_top, 112 + 11 * 18 + 2, 30 + 9 + 5), "a tap right of the last column");
  CHECK(g_top->touch(g_top, 112 + 5, 30 + 9 + 8 * 18 + 5), "a tap on the bottom row of icons");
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
  /* a tap on cell 2 (x 148..166, y 9..27 of the canvas, 30 px down): the cursor goes there */
  CHECK(g_top->touch(g_top, 112 + 2 * 18 + 5, 30 + 9 + 5), "tap on an icon");
  CHECK(n_select == 1, "its sound");
  draw(1);
  CHECK(text_is("Species3") != NULL, "the panel is Species3's");
  CHECK(!g_top->touch(g_top, 112 + 8 * 18 + 5, 30 + 9 + 5), "an empty cell is not a tap");
  n_exit = 0;
  CHECK(g_top->touch(g_top, 12, 226), "tap on the B hint");
  CHECK(n_exit == 1, "leaves");
}

static void test_copy_and_empty(void) {
  H[0] = mk(1, 0);
  open(1, 0);
  H[0].species = 99;
  draw(1);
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

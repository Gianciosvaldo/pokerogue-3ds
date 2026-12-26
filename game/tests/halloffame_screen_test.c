/* halloffame_screen_test: the Hall of Fame screen (source/halloffame_screen.c) on the host, over a fake UI stack, drawing layer, sprite loader and Summary
 * screen (no pixels: the fakes record what was drawn where, which sprites were asked for and with what, the sounds and what the Summary screen was given).
 *
 *   make halloffame_screen_test && build/halloffame_screen_test
 *
 * Checks, against halloffame_screen.h (lorenzo 2026-12-26: "a hall of fame tab ... the teams you've won the game with ... a fusion with a custom sprite should
 * display that fused pokemon with the sprite that was selected when the game was over", the top screen like Infinite Fusion's, the bottom for the team's details):
 * an empty and an unreadable hall say so and take no action; the newest team opens first and its Pokemon are read one a frame; the top screen is the striped
 * backdrop with the two dark bars, "Hall of Fame No. N", the team at its own size (whole pixels) in one row (up to three) or two (the lower drawn after), "Welcome to the Hall of
 * Fame!" with the date and the mode; the bottom screen has the title bar and "i/n", one row for each Pokemon (icon, name, level), the panel (when, mode, wave and
 * the run's name, or the picked Pokemon's four moves) and the hints; UP / DOWN cycle through the Pokemon and the whole team (the others fade on the top screen,
 * the cry plays), LEFT / RIGHT and L / R go through the teams and wrap (one team: the error sound), A picks and then opens the Summary screen over the team,
 * B leaves once; every Pokemon is loaded with the picture it was drawn with at the win (menu_mon.design_fixed / design_tag); taps. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "halloffame_screen.h"
#include "i18n.h"
#include "menus.h"
#include "run_text.h"
#include "screen_clip.h"
#include "summary_starter.h"
#include "system_data.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

static int checks, failed;
#define CHECK(cond, ...)                                  \
  do {                                                    \
    checks++;                                             \
    if (!(cond)) {                                        \
      failed++;                                           \
      if (failed < 40) {                                  \
        printf("FAIL line %d: %s: ", __LINE__, #cond);    \
        printf(__VA_ARGS__);                              \
        printf("\n");                                     \
      }                                                   \
    }                                                     \
  } while (0)

/* ------------------------------------------------------------------ fakes */

static ui_screen* g_screen;
static ui_screen* g_stack[4];
static int g_depth;
static int n_set, n_select, n_error;
static char g_sound[64];
static int n_sound;
void ui_set(ui_screen* s) {
  g_screen = s;
  g_stack[0] = s;
  g_depth = 1;
  n_set++;
}
void ui_push(ui_screen* s) { g_stack[g_depth++] = s; }
void ui_pop(void) {
  if (g_depth > 1) g_depth--;
}
ui_screen* ui_top(void) { return g_stack[g_depth - 1]; }
void ui_play_select(void) { n_select++; }
void ui_play_error(void) { n_error++; }
void ui_play_sound(const char* key) {
  n_sound++;
  snprintf(g_sound, sizeof g_sound, "%s", key ? key : "(none)");
}
float ui_real_now(void) { return 1234.0f; }

static int g_which; /* 0 top, 1 bottom */
static ui_space_id g_space = UI_PHYS_TOP;
bool ui_space(ui_space_id sp) {
  const bool top = sp == UI_FIELD || sp == UI_FIELD_UI || sp == UI_TOP_CANVAS || sp == UI_TOP_CANVAS_UI || sp == UI_PHYS_TOP;
  if (top != (g_which == 0)) return false;
  g_space = sp;
  return true;
}
void clip_to_screen(void) {}
void clip_off(void) {}

typedef struct {
  float x, y, w, h;
  rr_color c;
  ui_space_id space;
} rect_t;
#define MAX_RECTS 2048
static rect_t g_rects[MAX_RECTS];
static int n_rects;
void rr_rect(float x, float y, float w, float h, rr_color c) {
  if (n_rects < MAX_RECTS) g_rects[n_rects++] = (rect_t){x, y, w, h, c, g_space};
}

static bool g_art; /* the packs hold upstream's egg_summary_bg and select_cursor */
static rr_frame g_frame = {NULL, 10, 20, 300, 300, 0, 0, 300, 300};
const rr_frame* img_frame(const char* key, const char* frame) {
  (void)key, (void)frame;
  return g_art ? &g_frame : NULL;
}
bool img_has(const char* key) {
  (void)key;
  return g_art;
}
static int n_tiles;
void rr_draw(const rr_frame* f, float x, float y, const rr_draw_opts* o) {
  (void)f, (void)x, (void)y, (void)o;
  n_tiles++;
}
static int n_nine;
static float g_nine_y;
void rr_nineslice(const rr_frame* f, float x, float y, float w, float h, int border) {
  (void)f, (void)x, (void)w, (void)h, (void)border;
  n_nine++;
  g_nine_y = y;
}
const rr_draw_opts RR_DEFAULT_OPTS = {0};

const char* rt_mode_name(int mode, char* out, int n) {
  snprintf(out, (size_t)n, mode == 0 ? "Classic" : "Endless");
  return out;
}

typedef struct {
  float x, y, origin_x;
  char text[200];
  text_style style;
  int font_px;
  ui_space_id space;
} drawn_t;
static drawn_t g_drawn[512];
static int n_drawn;
static int style_px(text_style st) {
  switch (st) {
    case TS_WINDOW: return 96;
    default: printf("style_px: add style %d to the test's table\n", (int)st); exit(2);
  }
}
text_opts text_defaults(void) {
  text_opts o;
  memset(&o, 0, sizeof o);
  o.chars = TEXT_ALL;
  return o;
}
static rr_color g_last_color, g_last_shadow;
float text_draw(text_style st, float x, float y, const char* s, const text_opts* o) {
  if (n_drawn < 512) {
    drawn_t* d = &g_drawn[n_drawn++];
    d->x = x;
    d->y = y;
    d->origin_x = o ? o->origin_x : 0;
    snprintf(d->text, sizeof d->text, "%s", s);
    d->style = st;
    d->font_px = o && o->font_px ? o->font_px : style_px(st);
    d->space = g_space;
    g_last_color = o ? o->color : 0;
    g_last_shadow = o ? o->shadow : 0;
  }
  return 6.0f * (float)strlen(s);
}
int text_lines(text_style st, const char* s, const text_opts* o) {
  (void)st, (void)s, (void)o;
  return 1;
}
float text_line_pitch(text_style st, const text_opts* o) {
  (void)st, (void)o;
  return 14.83f;
}
float text_width(text_style st, const char* s, const text_opts* o) {
  (void)st, (void)o;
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
const char* i18n_t(char* out, int n, const char* key, ...) {
  snprintf(out, (size_t)n, "%s", !strcmp(key, "saveSlotSelectUiHandler:wave") ? "Wave" : key);
  return out;
}
const char* menu_move_name(uint16_t id) {
  static char b[8][24];
  static int i;
  i = (i + 1) % 8;
  snprintf(b[i], sizeof b[i], "Move%u", (unsigned)id);
  return b[i];
}
void menu_cry_key(const menu_mon* m, char* out, size_t n) { snprintf(out, n, "cry/%u", (unsigned)m->species); }

/* the icons */
static int n_icons;
static struct { uint16_t species; float x, y, ox, oy; } g_icon[16];
void menu_draw_icon(const menu_mon* m, float x, float y, float ox, float oy) {
  if (n_icons < 16) g_icon[n_icons] = (typeof(g_icon[0])){m->species, x, y, ox, oy};
  n_icons++;
}

static int n_stand_in;
static struct { uint16_t species; float x, y, ox, oy, scale; rr_color tint; } g_stand_in[16];
void menu_draw_icon_tinted(const menu_mon* m, float x, float y, float ox, float oy, float scale, rr_color tint) {
  if (n_stand_in < 16) g_stand_in[n_stand_in] = (typeof(g_stand_in[0])){m->species, x, y, ox, oy, scale, tint};
  n_stand_in++;
}

/* the sprites: what each load was given, and where each was stood. s->n carries the species so the draw can say whose it is */
typedef struct {
  uint16_t species;
  bool fixed, fusion;
  uint32_t tag;
} load_t;
static load_t g_loads[64];
static int n_loads, n_free;
static int g_fail_species = -1; /* a species whose sprite does not load */
bool menu_sprite_load(menu_sprite* s, const menu_mon* m, bool back) {
  CHECK(!back, "the Hall of Fame shows fronts");
  if (n_loads < 64) g_loads[n_loads] = (load_t){m->species, m->design_fixed, m->fusion, m->design_tag};
  n_loads++;
  if ((int)m->species == g_fail_species) return false;
  memset(s, 0, sizeof *s);
  s->n = m->species;
  return true;
}
void menu_sprite_free(menu_sprite* s) {
  (void)s;
  n_free++;
}
typedef struct {
  int species;
  float x, feet, scale, max_h;
  rr_color tint;
} stood_t;
static stood_t g_stood[16];
static int n_stood;
bool menu_sprite_stand_scaled(const menu_sprite* s, uint32_t ms, float x, float feet, float scale, float max_h, rr_color tint) {
  (void)ms;
  if (n_stood < 16) g_stood[n_stood] = (stood_t){s->n, x, feet, scale, max_h, tint};
  n_stood++;
  return true;
}

/* the candy row (summary_starter.c has its own test) */
static char g_sys_marker;
gc_system* sysd_get(void) { return (gc_system*)&g_sys_marker; }
static int n_fill;
void summary_fill_starters(menu_mon* mons, int n, const gc_system* sys) {
  (void)sys;
  n_fill++;
  for (int i = 0; i < n; i++) mons[i].candy_count = (uint16_t)(1000 + i);
}

/* the Summary screen: what it was asked to show */
static int n_summary_open, n_summary_input, n_summary_update, n_summary_draw, n_mui_tick, n_summary_touch;
static bool g_summary_active;
static summary_args g_sum_args;
static menu_mon g_sum_party[HOF_PARTY];
static summary_events g_sum_ev;
static float g_sum_touch_x, g_sum_touch_y;
void summary_open(const summary_args* args, const summary_events* ev) {
  n_summary_open++;
  g_sum_args = *args;
  memcpy(g_sum_party, args->party, sizeof(menu_mon) * (size_t)args->n);
  g_sum_ev = *ev;
  g_summary_active = true;
}
void summary_close(void) { g_summary_active = false; }
bool summary_active(void) { return g_summary_active; }
bool summary_input(mui_button b) {
  (void)b;
  n_summary_input++;
  return true;
}
bool summary_touch(float x, float y) {
  n_summary_touch++;
  g_sum_touch_x = x, g_sum_touch_y = y;
  return true;
}
void summary_update(float dt) { (void)dt, n_summary_update++; }
void summary_draw(void) { n_summary_draw++; }
void mui_tick(float dt) { (void)dt, n_mui_tick++; }
void mui_set_origin(rr_screen s, int px, int py) { (void)s, (void)px, (void)py; }

/* ------------------------------------------------------------------ the hall the screen reads */

static hof_entry H[4];
static int n_hall;
static int g_total = 7;
int hof_count(void) { return n_hall; }
const hof_entry* hof_get(int i) { return i >= 0 && i < n_hall ? &H[i] : NULL; }
int hof_number(int i) { return g_total - i; }

static hof_mon hmon(int species, int level, bool fused, uint32_t tag) {
  hof_mon m;
  memset(&m, 0, sizeof m);
  m.mon.species = (uint16_t)species;
  m.mon.level = (uint32_t)level;
  m.mon.hp = 80;
  m.mon.stats[0] = 100;
  m.mon.n_moves = 3;
  for (int i = 0; i < 3; i++) m.mon.moves[i] = (uint16_t)(100 + species + i);
  m.mon.types[0] = 9;
  m.mon.types[1] = -1;
  snprintf(m.name, sizeof m.name, "Mon%d", species);
  m.fused = fused;
  if (fused) {
    m.fusion_species = (uint16_t)(species + 500);
    m.design = tag;
  }
  return m;
}

static void make_hall(void) {
  memset(H, 0, sizeof H);
  n_hall = 3;
  /* the newest: six, three of them fused */
  H[0].time = 1760000000;
  H[0].mode = 0;
  H[0].wave = 200;
  H[0].n_party = 6;
  snprintf(H[0].name, sizeof H[0].name, "Run of the year");
  for (int i = 0; i < 6; i++) H[0].party[i] = hmon(10 + i, 50 + i, i == 0 || i == 2 || i == 4, i == 0 ? 0x61000001u : i == 2 ? 0xFFFFFFFFu : 0u);
  /* the one before: a single Pokemon, in Endless */
  H[1].time = 1750000000;
  H[1].mode = 1;
  H[1].wave = 1000;
  H[1].n_party = 1;
  H[1].party[0] = hmon(25, 100, false, 0);
  /* the oldest: three, a Bizarre run with no name */
  H[2].time = 1740000000;
  H[2].mode = 0;
  H[2].bizarre = true;
  H[2].wave = 195;
  H[2].n_party = 3;
  for (int i = 0; i < 3; i++) H[2].party[i] = hmon(40 + i, 70 + i, false, 0);
}

static int n_exit;
static void on_exit_cb(void* arg) { (void)arg, n_exit++; }
static void open_screen(hof_status st) {
  n_exit = 0;
  const hof_args a = {st, on_exit_cb, NULL};
  halloffame_screen_open(&a);
}
static bool press(ui_button b) { return ui_top()->input(ui_top(), b); }
static void reset_draw(void) {
  n_drawn = n_icons = n_rects = n_tiles = n_nine = n_stood = n_stand_in = 0;
}
static void draw(int which) {
  reset_draw();
  g_which = which == RR_BOTTOM ? 1 : 0;
  for (int d = 0; d < g_depth; d++) g_stack[d]->draw(g_stack[d], which == RR_BOTTOM ? RR_BOTTOM : RR_TOP);
  g_which = 0;
}
static void frames(int n) {
  for (int i = 0; i < n; i++)
    for (int d = 0; d < g_depth; d++)
      if (g_stack[d]->update) g_stack[d]->update(g_stack[d], 33.0f);
}
static void settle(void) { frames(10); }
static const drawn_t* find(const char* s) {
  for (int i = 0; i < n_drawn; i++)
    if (!strcmp(g_drawn[i].text, s)) return &g_drawn[i];
  return NULL;
}
static const drawn_t* find_prefix(const char* s) {
  for (int i = 0; i < n_drawn; i++)
    if (!strncmp(g_drawn[i].text, s, strlen(s))) return &g_drawn[i];
  return NULL;
}
static int count_rects(rr_color c) {
  int n = 0;
  for (int i = 0; i < n_rects; i++)
    if (g_rects[i].c == c) n++;
  return n;
}
static bool valid_utf8(const char* s) {
  const unsigned char* p = (const unsigned char*)s;
  while (*p) {
    int more = *p < 0x80 ? 0 : (*p >> 5) == 6 ? 1 : (*p >> 4) == 14 ? 2 : (*p >> 3) == 30 ? 3 : -1;
    if (more < 0) return false;
    p++;
    while (more--) {
      if ((*p & 0xC0) != 0x80) return false;
      p++;
    }
  }
  return true;
}
static void date_of(int64_t t, char* out, size_t n) {
  const time_t tt = (time_t)t;
  const struct tm* tm = localtime(&tt);
  snprintf(out, n, "%04d-%02d-%02d", tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday);
}
static void leave_screen(void) {
  while (g_depth > 1) ui_pop();
  if (g_screen->leave) g_screen->leave(g_screen);
}

#define WHITE RR_RGBA(248, 248, 248, 255)
#define BLACK RR_RGBA(0, 0, 0, 255)
#define BG_A RR_RGBA(176, 192, 232, 255)
#define BG_B RR_RGBA(160, 176, 232, 255)
#define BAR_A RR_RGBA(72, 80, 96, 255)
#define BAR_B RR_RGBA(64, 72, 96, 255)
#define DIM RR_RGBA(255, 255, 255, 72)
#define FULL RR_RGBA(255, 255, 255, 255)
#define ROWS RR_RGBA(0x7b, 0x7b, 0x7b, 255)

/* ------------------------------------------------------------------ the tests */

int main(void) {
  setenv("TZ", "UTC", 1);
  tzset();

  /* ---- an empty hall */
  n_hall = 0;
  open_screen(HOF_OK);
  CHECK(g_screen && n_set == 1 && !strcmp(g_screen->name, "halloffame") && (g_screen->flags & UI_FADE), "the Hall of Fame is the screen, faded to");
  draw(RR_TOP);
  CHECK(find("The Hall of Fame is empty.") && find("Win a run to enter it."), "an empty hall says so on the top screen");
  CHECK(!find_prefix("Hall of Fame No."), "... without a number");
  draw(RR_BOTTOM);
  CHECK(find("Nothing here yet.") && find("B: back") && !find("A: summary"), "... and on the bottom screen, with only B: back");
  {
    const int s = n_select, e = n_error;
    CHECK(!press(BTN_ACTION) || ui_top() == g_screen, "A opens nothing");
    press(BTN_UP);
    press(BTN_DOWN);
    press(BTN_LEFT);
    press(BTN_RIGHT);
    press(BTN_CYCLE_FORM);
    press(BTN_CYCLE_SHINY);
    CHECK(g_depth == 1 && n_summary_open == 0 && n_select == s && n_error == e && n_sound == 0, "no button does anything on an empty hall (no sound either)");
  }
  settle();
  draw(RR_TOP);
  CHECK(n_loads == 0 && n_stood == 0, "no Pokemon are loaded");
  CHECK(!ui_top()->touch(ui_top(), 200, 100) && !ui_top()->touch(ui_top(), 20, 20), "a tap on an empty hall takes nothing");
  CHECK(ui_top()->touch(ui_top(), 20, 218) && n_exit == 1, "a tap on B: back leaves");
  CHECK(press(BTN_CANCEL) && n_exit == 1, "and a B after leaving is taken without leaving again");
  open_screen(HOF_OK);
  CHECK(press(BTN_CANCEL) && n_exit == 1, "B leaves");
  open_screen(HOF_UNREADABLE);
  draw(RR_TOP);
  CHECK(find("The Hall of Fame can't be read.") && find("Its file is left as it is.") && !find("The Hall of Fame is empty."), "an unreadable hall says so (top)");
  draw(RR_BOTTOM);
  CHECK(find("The Hall of Fame can't be read.") && !find("Nothing here yet."), "(bottom)");

  /* ---- the newest team opens first, its Pokemon one a frame */
  make_hall();
  open_screen(HOF_OK);
  CHECK(n_loads == 0, "nothing is read on opening");
  frames(1);
  CHECK(n_loads == 1 && g_loads[0].species == 10, "one Pokemon is read in the first frame (%d)", n_loads);
  frames(2);
  CHECK(n_loads == 3, "three in three");
  draw(RR_TOP);
  CHECK(n_stood == 3 && n_stand_in == 0, "only what has been read is drawn, and nothing stands in for the rest (%d, %d)", n_stood, n_stand_in);
  frames(20);
  CHECK(n_loads == 6, "the team's six, no more (%d)", n_loads);

  /* the pictures: each Pokemon is asked for with the design it was won with */
  CHECK(g_loads[0].species == 10 && g_loads[0].fixed && g_loads[0].fusion && g_loads[0].tag == 0x61000001u, "a fusion keeps the design chosen at the win (tag %08x)", (unsigned)g_loads[0].tag);
  CHECK(!g_loads[1].fixed && !g_loads[1].fusion, "a Pokemon with no fusion half has no design to keep");
  CHECK(g_loads[2].fixed && g_loads[2].tag == 0xFFFFFFFFu, "a fusion drawn with PokeRogue's own sprite keeps that (tag %08x)", (unsigned)g_loads[2].tag);
  CHECK(g_loads[4].fixed && g_loads[4].tag == 0, "the main art is tag 0 and also kept");

  /* ---- the top screen */
  draw(RR_TOP);
  CHECK(n_rects >= 3 && g_rects[0].x == 0 && g_rects[0].y == 0 && g_rects[0].w == 400 && g_rects[0].h == 240 && g_rects[0].c == BG_A, "the backdrop covers the 400 x 240 screen");
  {
    bool phys = n_drawn > 0, fine = true, inside = true;
    for (int i = 0; i < n_drawn; i++) {
      if (g_drawn[i].space != UI_PHYS_TOP) phys = false;
      if (g_drawn[i].font_px != 96 || g_drawn[i].style != TS_WINDOW) fine = false;
      if (g_drawn[i].x < 0 || g_drawn[i].x >= 400 || g_drawn[i].y < 0 || g_drawn[i].y + 16 > 240) inside = false;
    }
    CHECK(phys, "the top screen is drawn in physical pixels");
    CHECK(fine, "every word on it is the 16 px style (the only size that reads on the console)");
    CHECK(inside, "every word starts on the screen and ends above its bottom edge");
    CHECK(count_rects(BG_B) > 40 && count_rects(BAR_B) > 5, "two-row stripes in two colours (%d, %d)", count_rects(BG_B), count_rects(BAR_B));
    bool bars = false, band = false;
    for (int i = 0; i < n_rects; i++) {
      if (g_rects[i].c == BAR_A && g_rects[i].y == 0 && g_rects[i].w == 400) bars = true;
      if (g_rects[i].c == BAR_A && g_rects[i].y == 180 && g_rects[i].w == 400) band = true;
    }
    CHECK(bars && band, "a dark bar across the top and a dark band across the bottom");
  }
  {
    const drawn_t* no = find("Hall of Fame No. 7");
    CHECK(no && no->x == 200 && no->y == 2 && no->origin_x == 0.5f, "\"Hall of Fame No. 7\" is centred in the top bar (x %.0f y %.0f)", no ? no->x : -1, no ? no->y : -1);
    const drawn_t* w = find("Welcome to the Hall of Fame!");
    CHECK(w && w->x == 200 && w->y >= 180 && w->origin_x == 0.5f, "the welcome is centred in the band");
    char date[16];
    date_of(1760000000, date, sizeof date);
    const drawn_t* d = find(date);
    const drawn_t* m = find("Classic");
    CHECK(!strcmp(date, "2025-10-09"), "the date reads year-month-day (%s)", date);
    CHECK(d && m && d->y == m->y && d->y > w->y && d->x < 200 && m->x > 200 && d->y + 16 <= 240, "the date at the band's left and the mode at its right, on the line under the welcome");
    CHECK(d && d->origin_x == 0.5f && m->origin_x == 0.5f, "(both centred on their places)");
    CHECK(!find("Lv. 50"), "the whole team shows no Pokemon's name");
  }
  /* the words are white with a black shadow */
  {
    reset_draw();
    g_which = 0;
    g_screen->draw(g_screen, RR_TOP);
    CHECK(g_last_color == WHITE && g_last_shadow == BLACK, "white words with a black shadow of their own (%08x / %08x)", (unsigned)g_last_color, (unsigned)g_last_shadow);
  }
  /* six Pokemon in two rows of three, the upper row first */
  draw(RR_TOP);
  CHECK(n_stood == 6, "all six are drawn (%d)", n_stood);
  {
    const float want_x[6] = {70, 200, 330, 70, 200, 330};
    bool ok = n_stood == 6;
    for (int i = 0; i < 6 && ok; i++) {
      const stood_t* s = &g_stood[i];
      if (s->species != 10 + i || s->x != want_x[i] || s->feet != (i < 3 ? 116.0f : 180.0f) || s->scale != 1.0f || s->tint != FULL || s->max_h != (i < 3 ? 96.0f : 120.0f)) ok = false;
    }
    CHECK(ok, "six: three over three, in order, at their own size (1.0: whole pixels), full strength");
    bool fits = true;
    for (int i = 0; i < n_stood; i++)
      if (g_stood[i].feet > 180 || g_stood[i].feet - g_stood[i].max_h < 20) fits = false;
    CHECK(fits, "the lower row's feet stand above the band and no head can reach the top bar (20 px)");
    CHECK(g_stood[3].feet > g_stood[0].feet, "the lower row is drawn after (over) the upper one");
  }

  /* ---- the bottom screen */
  g_art = false;
  draw(RR_BOTTOM);
  {
    bool phys = n_drawn > 0, fine = true;
    for (int i = 0; i < n_drawn; i++) {
      if (g_drawn[i].space != UI_PHYS_BOTTOM) phys = false;
      if (g_drawn[i].font_px != 96 || g_drawn[i].style != TS_WINDOW) fine = false;
      if (g_drawn[i].y + 16 > 240 || g_drawn[i].x < 0) fine = false;
    }
    CHECK(phys && fine, "the bottom screen is physical pixels and 16 px words, all on the screen");
  }
  CHECK(find("Hall of Fame No. 7") && find("1/3"), "the title bar: the team's number and its place in the hall");
  CHECK(find("1/3")->origin_x == 1.0f && find("1/3")->x == 314, "(the place is right-aligned in the bar)");
  CHECK(n_icons == 6, "an icon for each of the six (%d)", n_icons);
  for (int i = 0; i < 6; i++) {
    char nm[16], lv[16];
    snprintf(nm, sizeof nm, "Mon%d", 10 + i);
    snprintf(lv, sizeof lv, "Lv. %d", 50 + i);
    const drawn_t* a = find(nm);
    const drawn_t* b = find(lv);
    CHECK(a && b && a->y == b->y && a->y == 20 + 28 * i + 5 && b->origin_x == 1.0f, "row %d: name and level on one line (%s, %s)", i, nm, lv);
    CHECK(g_icon[i].species == 10 + i && g_icon[i].y == 20 + 28 * i + 13, "row %d: its icon in the row's middle", i);
  }
  CHECK(count_rects(ROWS) == 6, "six striped rows (%d)", count_rects(ROWS));
  {
    char date[16], panel[64];
    date_of(1760000000, date, sizeof date);
    snprintf(panel, sizeof panel, "%s   Classic", date);
    const drawn_t* p = find(panel);
    const drawn_t* w = find("Wave 200   Run of the year");
    CHECK(p && w && p->y == 188 + 3 && w->y == 188 + 18, "the panel: when and how it won, then the wave and the run's name (%s)", p ? p->text : "-");
  }
  {
    const char* const want[4] = {"A: summary", "B: back", "</>: team", "^/v: pick"};
    bool ok = true;
    for (int i = 0; i < 4; i++) {
      const drawn_t* h = find(want[i]);
      if (!h || h->y != 222 || h->x != hint_x(TS_WINDOW, 10, want, i)) ok = false;
    }
    CHECK(ok, "the four hints follow each other along y 222 from x 10");
    const drawn_t* last = find("^/v: pick");
    CHECK(last && last->x + text_width(TS_WINDOW, "^/v: pick", NULL) <= 320 - 4, "and fit the screen");
  }
  CHECK(n_nine == 0, "no cursor while the whole team is on show");
  CHECK(n_tiles == 0 && count_rects(RR_RGBA(0x76, 0x74, 0x74, 255)) == 1, "no egg_summary_bg in the packs: a flat colour instead");
  g_art = true;
  draw(RR_BOTTOM);
  CHECK(n_tiles >= 1 && count_rects(RR_RGBA(0x76, 0x74, 0x74, 255)) == 0, "with it, upstream's dotted pattern tiles the bottom screen (%d tiles)", n_tiles);
  g_art = false;

  /* ---- UP / DOWN: the Pokemon, and the whole team between the ends */
  {
    const int s = n_select;
    n_sound = 0;
    CHECK(press(BTN_DOWN) && n_select == s + 1, "DOWN picks the first Pokemon (select sound)");
    CHECK(n_sound == 1 && !strcmp(g_sound, "cry/10"), "its cry plays (%s)", g_sound);
    draw(RR_TOP);
    {
      bool ok = n_stood == 6;
      for (int i = 0; i < n_stood && ok; i++) ok = g_stood[i].tint == (g_stood[i].species == 10 ? FULL : DIM);
      CHECK(ok, "the others fade on the top screen, the picked one stays whole");
      CHECK(g_stood[5].species == 10 && g_stood[0].species == 11, "and it is drawn last, so nothing faded covers it");
    }
    CHECK(find("Mon10") && find("Lv. 50") && !find("Welcome to the Hall of Fame!"), "the band names the picked Pokemon and its level");
    CHECK(find("Mon10")->x == 200 && find("Lv. 50")->y > find("Mon10")->y, "(centred, the level under the name)");
    CHECK(find("Hall of Fame No. 7"), "the top bar keeps the number");
    g_art = true;
    draw(RR_BOTTOM);
    CHECK(n_nine == 1 && g_nine_y == 20, "the cursor frames the picked row (y %.0f)", g_nine_y);
    CHECK(find("Move110") && find("Move111") && find("Move112") && find("-"), "the panel shows its three moves and a dash for the fourth");
    {
      const drawn_t* a = find("Move110");
      const drawn_t* b = find("Move111");
      const drawn_t* c = find("Move112");
      const drawn_t* d = find("-");
      CHECK(a && b && c && d && a->y == b->y && c->y == d->y && c->y > a->y && b->x > a->x && c->x == a->x && d->x == b->x && c->y + 16 <= 222, "two by two, above the hints");
    }
    g_art = false;
    for (int i = 1; i < 6; i++) CHECK(press(BTN_DOWN), "DOWN %d", i);
    draw(RR_TOP);
    CHECK(g_stood[5].tint == FULL && g_stood[0].tint == DIM && find("Mon15") && find("Lv. 55"), "the sixth is the picked one");
    CHECK(!strcmp(g_sound, "cry/15"), "(its cry: %s)", g_sound);
    n_sound = 0;
    CHECK(press(BTN_DOWN), "DOWN from the last");
    CHECK(n_sound == 0, "goes back to the whole team (no cry)");
    draw(RR_TOP);
    CHECK(find("Welcome to the Hall of Fame!") && g_stood[0].tint == FULL && g_stood[5].tint == FULL, "with every Pokemon whole again");
    CHECK(press(BTN_UP), "UP from the whole team");
    draw(RR_TOP);
    CHECK(find("Mon15") && g_stood[5].tint == FULL && g_stood[4].tint == DIM, "wraps to the last Pokemon");
    for (int i = 0; i < 5; i++) press(BTN_UP);
    draw(RR_TOP);
    CHECK(find("Mon10"), "five more UPs reach the first");
    press(BTN_UP);
    draw(RR_TOP);
    CHECK(find("Welcome to the Hall of Fame!"), "and one more is the whole team");
  }

  /* ---- A: pick, then the Summary screen over the team */
  {
    const int sel = n_select;
    CHECK(press(BTN_ACTION) && n_summary_open == 0 && n_select == sel + 1, "A on the whole team picks the first Pokemon");
    draw(RR_TOP);
    CHECK(find("Mon10"), "(it is picked)");
    press(BTN_DOWN);
    CHECK(press(BTN_ACTION) && n_summary_open == 1 && g_depth == 2 && !strcmp(ui_top()->name, "halloffame-summary"), "A on a Pokemon opens its Summary screen over the team");
    CHECK(g_sum_args.index == 1 && g_sum_args.n == 6 && g_sum_args.from_party && g_sum_args.mode == SUMMARY_DEFAULT, "at the picked Pokemon of this team (index %d of %d)", g_sum_args.index, g_sum_args.n);
    CHECK(n_fill == 1, "the candy row was filled once");
    for (int i = 0; i < 6; i++) CHECK(g_sum_party[i].candy_count == 1000 + i, "Pokemon %d got its candy row", i);
    CHECK(g_sum_party[1].species == 11 && g_sum_party[1].level == 51 && !strcmp(g_sum_party[1].name, "Mon11") && g_sum_party[1].nmoves == 3 &&
              g_sum_party[1].moves[2].id == 113 && g_sum_party[1].max_hp == 100 && g_sum_party[1].hp == 80 && g_sum_party[1].types[0] == 9,
          "its fields reach the Summary screen");
    CHECK(g_sum_party[0].fusion && g_sum_party[0].fusion_species == 510 && g_sum_party[0].design_fixed && g_sum_party[0].design_tag == 0x61000001u,
          "a fusion reaches it with its half and the design it won with");
    CHECK(!g_sum_party[1].fusion && !g_sum_party[1].design_fixed, "a Pokemon with no half keeps no design");
    n_summary_input = 0;
    press(BTN_DOWN);
    CHECK(n_summary_input == 1, "buttons go to the Summary screen while it is up");
    frames(1);
    CHECK(n_summary_update == 1 && n_mui_tick == 1, "and the frames");
    draw(RR_BOTTOM);
    CHECK(n_summary_draw == 1, "and the drawing");
    draw(RR_TOP);
    CHECK(n_summary_draw == 1, "(the Summary screen has nothing for the top screen: the team shows)");
    CHECK(ui_top()->touch(ui_top(), 50, 100) && n_summary_touch == 1 && g_sum_touch_x == 50 && g_sum_touch_y == 70, "taps go to it on its canvas (y 100 is 70)");
    g_sum_ev.on_close(g_sum_ev.ctx);
    CHECK(g_depth == 1 && ui_top() == g_screen, "closing it comes back to the team");
    g_sum_ev.on_move_swap(g_sum_ev.ctx, 0, 0, 1);
    CHECK(g_depth == 1, "(a swap in it changes nothing: a past team is not edited)");
    draw(RR_TOP);
    CHECK(find("Mon11"), "the same Pokemon is still picked");
    press(BTN_UP);
    press(BTN_UP);
  }

  /* ---- LEFT / RIGHT: the teams */
  {
    const int free0 = n_free, loads0 = n_loads, sel = n_select;
    CHECK(press(BTN_LEFT) && n_select == sel + 1, "LEFT goes to the team before (older)");
    CHECK(n_free == free0 + 6, "the six sprites of the one left are freed (%d)", n_free - free0);
    draw(RR_TOP);
    CHECK(n_stood == 0, "none of the new team's sprites is read yet");
    frames(1);
    draw(RR_TOP);
    CHECK(n_stood == 1 && n_loads == loads0 + 1 && g_loads[loads0].species == 25 && !g_loads[loads0].fixed, "the new team's only Pokemon, with no design to keep");
    CHECK(g_stood[0].x == 200 && g_stood[0].feet == 156 && g_stood[0].scale == 1.0f && g_stood[0].tint == FULL, "a team of one stands in the middle (x %.0f, feet %.0f)", g_stood[0].x, g_stood[0].feet);
    CHECK(find("Hall of Fame No. 6") && find("Welcome to the Hall of Fame!"), "the whole team is on show again, with its own number");
    {
      char date[16];
      date_of(1750000000, date, sizeof date);
      CHECK(find(date) && find("Endless"), "its date and mode (%s)", date);
    }
    draw(RR_BOTTOM);
    CHECK(find("2/3") && n_icons == 1 && find("Pikachu") == NULL && find("Mon25") && find("Lv. 100"), "bottom: 2 of 3, one row");
    CHECK(count_rects(ROWS) == 1, "one striped row");
    CHECK(find("Wave 1000") && !find("Wave 1000   "), "the panel: the wave alone for a run with no name");
    CHECK(press(BTN_LEFT), "LEFT again");
    settle();
    draw(RR_TOP);
    CHECK(find("Hall of Fame No. 5") && n_stood == 3, "the oldest team, three Pokemon");
    {
      const float want_x[3] = {70, 200, 330};
      bool ok = n_stood == 3;
      for (int i = 0; i < 3 && ok; i++) ok = g_stood[i].x == want_x[i] && g_stood[i].feet == 156;
      CHECK(ok, "three stand in a row");
    }
    draw(RR_BOTTOM);
    CHECK(find("3/3"), "3 of 3");
    char date[16], panel[64];
    date_of(1740000000, date, sizeof date);
    snprintf(panel, sizeof panel, "%s   Classic (Bizarre)", date);
    CHECK(find(panel), "the panel names the Bizarre variant (%s)", panel);
    draw(RR_TOP);
    CHECK(find("Classic (Bizarre)"), "(so does the band)");
    n_select = 0;
    CHECK(press(BTN_LEFT) && n_select == 1, "LEFT from the oldest wraps");
    settle();
    draw(RR_TOP);
    CHECK(find("Hall of Fame No. 7") && n_stood == 6, "to the newest");
    CHECK(press(BTN_RIGHT), "RIGHT from the newest");
    settle();
    draw(RR_TOP);
    CHECK(find("Hall of Fame No. 5"), "wraps to the oldest");
    CHECK(press(BTN_RIGHT) && (settle(), draw(RR_TOP), find("Hall of Fame No. 6")), "RIGHT is the team after (newer)");
    CHECK(press(BTN_CYCLE_FORM) && (settle(), draw(RR_TOP), find("Hall of Fame No. 5")), "L is LEFT");
    CHECK(press(BTN_CYCLE_SHINY) && (settle(), draw(RR_TOP), find("Hall of Fame No. 6")), "R is RIGHT");
    press(BTN_RIGHT);
    settle();
  }

  /* a Pokemon picked in one team is not picked in the next */
  press(BTN_DOWN);
  press(BTN_LEFT);
  settle();
  draw(RR_TOP);
  CHECK(find("Hall of Fame No. 6") && find("Welcome to the Hall of Fame!") && n_stood == 1 && g_stood[0].tint == FULL, "a new team begins on the whole team");

  /* ---- taps (physical bottom-screen pixels) */
  press(BTN_RIGHT);
  settle();
  draw(RR_BOTTOM);
  {
    ui_screen* sc = ui_top();
    const int e0 = n_error;
    CHECK(sc->touch != NULL, "the screen takes taps");
    CHECK(sc->touch(sc, 40, 8), "a tap on the title bar's left half goes to the older team");
    settle();
    draw(RR_BOTTOM);
    CHECK(find("2/3") || find("1/3"), "(it moved: %s)", find("2/3") ? "2/3" : find("1/3") ? "1/3" : "-");
    CHECK(sc->touch(sc, 280, 8), "... and the right half to the newer");
    settle();
    draw(RR_BOTTOM);
    CHECK(find("1/3") || find("3/3"), "(it moved)");
    CHECK(n_error == e0, "(no error sound)");
    /* find the newest again */
    while (!find("1/3")) {
      sc->touch(sc, 280, 8);
      settle();
      draw(RR_BOTTOM);
    }
    const int sel = n_select;
    CHECK(sc->touch(sc, 100, 20 + 28 * 2 + 10) && n_select == sel + 1, "a tap on the third row picks it");
    draw(RR_TOP);
    CHECK(find("Mon12") && find("Lv. 52"), "(the band names it)");
    CHECK(!sc->touch(sc, 100, 20 + 28 * 2 + 10) || n_summary_open == 2, "a second tap on it is A: the Summary screen");
    CHECK(g_depth == 2 && g_sum_args.index == 2, "(index %d)", g_sum_args.index);
    g_sum_ev.on_close(g_sum_ev.ctx);
    CHECK(sc->touch(sc, 100, 20 + 28 * 5 + 10), "a tap on the sixth row picks it");
    draw(RR_TOP);
    CHECK(find("Mon15"), "(it is the sixth)");
    CHECK(!sc->touch(sc, 100, 200) && !sc->touch(sc, 300, 205) && !sc->touch(sc, 12, 213), "a tap on the panel, even just above the hints, takes nothing");
    CHECK(sc->touch(sc, 12, 218) && g_depth == 2, "a tap on A: summary opens the Summary screen of the picked Pokemon");
    g_sum_ev.on_close(g_sum_ev.ctx);
    CHECK(!sc->touch(sc, 160, 218) && !sc->touch(sc, 250, 218), "the team and pick hints are not buttons");
    const int out = n_exit;
    CHECK(sc->touch(sc, 100, 218) && n_exit == out + 1, "a tap on B: back leaves");
  }

  /* ---- one team: nowhere to go */
  n_hall = 1;
  open_screen(HOF_OK);
  settle();
  {
    const int e = n_error;
    CHECK(press(BTN_LEFT) && n_error == e + 1, "LEFT with one team is the error sound");
    CHECK(press(BTN_RIGHT) && n_error == e + 2, "RIGHT too");
    draw(RR_BOTTOM);
    CHECK(find("1/1"), "(1/1)");
    CHECK(find_prefix("Hall of Fame No. 7"), "(still the same team)");
  }

  /* ---- layouts for one to six Pokemon */
  {
    static const float X[7][6] = {
        {0},
        {200},
        {135, 265},
        {70, 200, 330},
        {135, 265, 135, 265},
        {70, 200, 330, 135, 265},
        {70, 200, 330, 70, 200, 330},
    };
    static const float FEET[7][6] = {
        {0}, {156}, {156, 156}, {156, 156, 156}, {116, 116, 180, 180}, {116, 116, 116, 180, 180}, {116, 116, 116, 180, 180, 180},
    };
    for (int n = 1; n <= 6; n++) {
      make_hall();
      H[0].n_party = (uint8_t)n;
      n_hall = 1;
      open_screen(HOF_OK);
      settle();
      draw(RR_TOP);
      bool ok = n_stood == n;
      for (int i = 0; i < n && ok; i++) ok = g_stood[i].x == X[n][i] && g_stood[i].feet == FEET[n][i] && g_stood[i].max_h == (n > 3 && i < (n + 1) / 2 ? 96.0f : 120.0f);
      CHECK(ok, "%d Pokemon stand where the layout puts them", n);
      bool apart = true;
      for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
          if (g_stood[i].feet == g_stood[j].feet && (g_stood[i].x - g_stood[j].x < 130 && g_stood[j].x - g_stood[i].x < 130)) apart = false;
      CHECK(apart, "(%d: no two of one row closer than 130 px)", n);
      CHECK(find("Welcome to the Hall of Fame!"), "(%d: the welcome)", n);
      draw(RR_BOTTOM);
      CHECK(n_icons == n && count_rects(ROWS) == n, "(%d: that many rows)", n);
    }
  }

  /* ---- a sprite that will not load leaves the others */
  make_hall();
  n_hall = 1;
  g_fail_species = 12;
  open_screen(HOF_OK);
  settle();
  draw(RR_TOP);
  CHECK(n_stood == 5, "a Pokemon whose picture failed is not drawn as one, the other five are (%d)", n_stood);
  CHECK(n_stand_in == 1 && g_stand_in[0].species == 12 && g_stand_in[0].x == 330 && g_stand_in[0].y == 116 && g_stand_in[0].ox == 0.5f && g_stand_in[0].oy == 1.0f &&
            g_stand_in[0].scale == 2.0f && g_stand_in[0].tint == FULL,
        "its icon stands in its place at 2.0 (%d: species %d at %.0f, %.0f scale %.1f)", n_stand_in, g_stand_in[0].species, g_stand_in[0].x, g_stand_in[0].y, g_stand_in[0].scale);
  press(BTN_DOWN); /* the first is picked */
  draw(RR_TOP);
  CHECK(n_stand_in == 1 && g_stand_in[0].tint == DIM, "faded like the others when another is picked");
  press(BTN_DOWN);
  press(BTN_DOWN); /* the third: the one that has no picture */
  draw(RR_TOP);
  CHECK(n_stand_in == 1 && g_stand_in[0].tint == FULL && n_stood == 5, "and whole when it is the picked one");
  g_fail_species = -1;
  n_free = 0;
  leave_screen();
  CHECK(n_free == 5, "leaving frees the five that were loaded (%d)", n_free);
  n_free = 0;
  leave_screen();
  CHECK(n_free == 0, "and nothing is freed twice");

  /* ---- long names are cut at a whole character, and fit */
  make_hall();
  n_hall = 1;
  H[0].n_party = 2;
  memset(H[0].party[0].name, 'W', 83);
  H[0].party[0].name[83] = 0;
  for (int i = 0; i < 40; i++) memcpy(H[0].party[1].name + 2 * i, "\xc3\xa9", 2); /* 40 times é: 80 bytes */
  H[0].party[1].name[80] = 0;
  snprintf(H[0].name, sizeof H[0].name, "%s", "A run with a name that is much too long to fit on one line of the panel at all");
  open_screen(HOF_OK);
  settle();
  draw(RR_BOTTOM);
  {
    const drawn_t* a = find_prefix("WWW");
    const drawn_t* b = find_prefix("\xc3\xa9");
    CHECK(a && b, "both long names are drawn");
    CHECK(a && strlen(a->text) <= 31 + 2 && !strcmp(a->text + strlen(a->text) - 2, ".."), "the first is cut with .. to its column (%s)", a ? a->text : "-");
    CHECK(b && valid_utf8(b->text) && !strcmp(b->text + strlen(b->text) - 2, ".."), "the second is cut between two characters, not inside one");
    CHECK(a && 6 * (int)strlen(a->text) <= 190 && b && 6 * (int)strlen(b->text) <= 190, "(both within 190 px of the fake font)");
    const drawn_t* w = find_prefix("Wave 200");
    CHECK(w && 6 * (int)strlen(w->text) <= 304 && strstr(w->text, ".."), "the panel's line is cut to the screen too (%s)", w ? w->text : "-");
  }
  press(BTN_DOWN);
  draw(RR_TOP);
  CHECK(find_prefix("WWW") && strlen(find_prefix("WWW")->text) <= 60 + 2, "the band's name is cut too");
  press(BTN_DOWN);
  draw(RR_TOP);
  {
    const drawn_t* b = find_prefix("\xc3\xa9");
    CHECK(b && valid_utf8(b->text), "(and a UTF-8 name stays whole)");
  }

  printf("halloffame_screen_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

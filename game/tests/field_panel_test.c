/* field_panel_test: the Field view's panel (source/field_panel.c + field_panel_state.c), upstream's arena flyout. A fake i18n writes the key it was asked for, so
 * the name of each effect is checked as the locale key arena-flyout.json has it (the list below is that file's, written out here, not taken from the code),
 * and a recording text/window layer shows what is drawn where.
 *
 *   make field_panel_test && build/field_panel_test
 *
 * Checks: every weather (9), terrain (4) and arena tag type (27) has its key; the Field column starts with the weather, then the terrain, then the tags of
 * both sides; the Player and Enemy columns hold their side's tags; "(left/max)" follows an effect with a duration and nothing follows one without
 * (upstream's maxDuration 0); a hazard says "(layers)" from two layers on; tags are sorted by turns left, stable among equals, hazards (no turns) first; a tag
 * with no name (PENDING_HEAL) or none (NONE) is left out; a column keeps FP_MAX_LINES lines; the state is a copy (fp_snapshot of a battle, fp_set_state, NULL
 * clears); the drawing (Emerald 12 px, lorenzo 2026-12-13: upstream's 8 px was unreadable): the two windows, the header, the time-of-day widget (once, at the header's right
 * edge and middle, after the header's text and before the headings; a fake of tod_draw, the widget has its own test), the three headings in upstream's colours, every
 * line at its column's edge, a window as tall as its fullest column needs, lines that do not fit left out with a "+N", nothing past the window.
 *
 * The foes' flyouts (battle-flyout.ts), over battle-core's real move table (the PP of each move): a foe's moves are listed once its PP used is above 0 at a
 * settle, first use first, up to four, and stay listed when the PP comes back (Leppa Berry); the PP used follows the move's slot, or stays at the last seen
 * once the Pokemon no longer has the move; a loaded run's foe is read the same way; each foe has its own list (Pokemon.id), the list of the newest 16 is
 * kept; a Pokemon that is not on the field, has fainted, or is not there is not shown; a transformed foe's own moves are read; the cells say "Move  left/PP"
 * and "???" (left never below 0); the drawing: one foe has the screen's width and the 2 x 2 cells, two have half each and four rows, the name above the cells,
 * a text wider than its room is drawn a step smaller, to a floor of 48. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "field_panel.h"
#include "tod_widget.h"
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
static bool short_keys;   /* the drawing tests of the arena's lines: "tailwind  (3/4)" for "arenaFlyout:tailwind  (3/4)", a line as long as the real name */
const char* i18n_t(char* out, int n, const char* key, ...) {
  if (short_keys && !strncmp(key, "arenaFlyout:", 12)) key += 12;
  snprintf(out, (size_t)n, "%s", key);
  return out;
}

const char* i18n_species_name(int id) {
  static char name[16];
  snprintf(name, sizeof name, "S%d", id);
  return name;
}

typedef struct {
  char text[FP_LINE_CHARS];
  float x, y, origin_x;
  int style, font_px;
} drawn_text;
static drawn_text T[64];
static int n_text;
typedef struct {
  float x, y, w, h;
  int variant;
} drawn_window;
static drawn_window W[8];
static int n_win;

const char* i18n_move_name(int move_id) {
  static char buf[4][24];
  static int k;
  char* b = buf[k++ & 3];
  if (move_id == 900) return "Light That Burns the Sky";   /* the longest English name: 24 characters */
  if (move_id == 902) return "Bbbbbbbbbbbbbbbbbbbbb";       /* 21 */
  if (move_id == 903) return "Ccccccc";                      /* 7: with "  5/5" 12 characters, 72 px at 72 */
  if (move_id == 904) return "Dddddddddddddddddddd";         /* 20: with "  5/5" 25 characters, 150.5 px at 72: half a pixel over a cell in a whole window */
  snprintf(b, 24, "M%d", move_id);
  return b;
}
/* 6 px a character at the usual 72 (a text's width grows with its font size, as the real one's does), and half a pixel more for a text of an odd length, so that
 * a width can fall between two whole numbers and the room a text is given is tested to the pixel */
float text_width(text_style st, const char* s, const text_opts* o) {
  (void)st;
  return (float)strlen(s) * (float)(o && o->font_px ? o->font_px : 72) / 12.0f + (strlen(s) % 2 ? 0.5f : 0.0f);
}

text_opts text_defaults(void) {
  text_opts o;
  memset(&o, 0, sizeof o);
  o.chars = TEXT_ALL;
  return o;
}
float text_draw(text_style st, float x, float y, const char* s, const text_opts* o) {
  if (n_text < 64) {
    drawn_text* d = &T[n_text++];
    snprintf(d->text, sizeof d->text, "%s", s);
    d->x = x;
    d->y = y;
    d->style = (int)st;
    d->origin_x = o ? o->origin_x : 0;
    d->font_px = o ? o->font_px : 0;
  }
  return 0;
}
void ui_window(float x, float y, float w, float h, win_variant v) {
  if (n_win < 8) W[n_win++] = (drawn_window){x, y, w, h, (int)v};
}
/* the time-of-day widget (tod_widget.c has its own test): where it was drawn, and what had been drawn when it was */
static int n_tod, tod_after_texts, tod_after_wins;
static float tod_x, tod_y;
void tod_draw(float cx, float cy) {
  n_tod++;
  tod_x = cx, tod_y = cy;
  tod_after_texts = n_text, tod_after_wins = n_win;
}

/* ------------------------------------------------------------------ the locale's own list (arena-flyout.json, pinned) */
static const char* const WEATHER_KEYS[10] = {NULL, "sunny", "rain", "sandstorm", "hail", "snow", "fog", "heavyRain", "harshSun", "strongWinds"};
static const char* const TERRAIN_KEYS[5] = {NULL, "misty", "electric", "grassy", "psychic"};
/* ArenaTagType 1..27 in upstream's enum order (28 is PENDING_HEAL: no key) */
static const char* const TAG_KEYS[28] = {NULL, "mudSport", "waterSport", "spikes", "toxicSpikes", "mist", "stealthRock", "stickyWeb", "trickRoom", "gravity",
                                         "reflect", "lightScreen", "auroraVeil", "quickGuard", "wideGuard", "matBlock", "craftyShield", "tailwind", "happyHour",
                                         "safeguard", "noCrit", "imprison", "ionDeluge", "fireGrassPledge", "waterFirePledge", "grassWaterPledge", "fairyLock",
                                         "neutralizingGas"};
enum { SPIKES = 3, TOXIC_SPIKES = 4, STEALTH_ROCK = 6, TRICK_ROOM = 8, REFLECT = 10, LIGHT_SCREEN = 11, TAILWIND = 17, PENDING_HEAL = 28 };
enum { BOTH = 0, PLAYER = 1, ENEMY = 2 };

static bool line_is(const fp_view* v, int col, int i, const char* name, const char* suffix) {
  char want[FP_LINE_CHARS];
  snprintf(want, sizeof want, "arenaFlyout:%s%s", name, suffix);
  return i < v->n[col] && !strcmp(v->line[col][i], want);
}

static fp_state S;
static void clear(void) { memset(&S, 0, sizeof S); }
static void tag(int type, int side, int left, int max, int layers) {
  fp_tag* t = &S.tags[S.n_tags++];
  t->type = (uint8_t)type;
  t->side = (uint8_t)side;
  t->turns_left = (int16_t)left;
  t->max_duration = (int16_t)max;
  t->layers = (int8_t)layers;
}

/* a Pokemon on the field with four moves and no PP used */
static void foe(pr_pokemon* p, uint32_t id, int a, int b, int c, int d) {
  memset(p, 0, sizeof *p);
  p->id = id;
  p->on_field = true;
  p->hp = 10;
  p->n_moves = 4;
  p->moves[0] = (uint16_t)a;
  p->moves[1] = (uint16_t)b;
  p->moves[2] = (uint16_t)c;
  p->moves[3] = (uint16_t)d;
}

int main(void) {
  fp_view v;
  /* ---- every name, as the locale file has it */
  for (int w = 1; w <= 9; w++) {
    clear();
    S.weather = (uint8_t)w;
    S.weather_left = 3;
    S.weather_max = 5;
    fp_build(&S, &v);
    CHECK(v.n[FP_COL_FIELD] == 1 && v.n[FP_COL_PLAYER] == 0 && v.n[FP_COL_ENEMY] == 0 && line_is(&v, FP_COL_FIELD, 0, WEATHER_KEYS[w], "  (3/5)"), "weather %d: %s", w, v.line[1][0]);
  }
  for (int t = 1; t <= 4; t++) {
    clear();
    S.terrain = (uint8_t)t;
    S.terrain_left = 1;
    S.terrain_max = 5;
    fp_build(&S, &v);
    CHECK(v.n[FP_COL_FIELD] == 1 && line_is(&v, FP_COL_FIELD, 0, TERRAIN_KEYS[t], "  (1/5)"), "terrain %d: %s", t, v.line[1][0]);
  }
  for (int t = 1; t <= 27; t++) {
    for (int side = BOTH; side <= ENEMY; side++) {
      clear();
      tag(t, side, 2, 4, 1);
      fp_build(&S, &v);
      const int col = side == PLAYER ? FP_COL_PLAYER : side == ENEMY ? FP_COL_ENEMY : FP_COL_FIELD;
      CHECK(v.n[col] == 1 && v.n[0] + v.n[1] + v.n[2] == 1 && line_is(&v, col, 0, TAG_KEYS[t], "  (2/4)"), "tag %d side %d: %s", t, side, v.line[col][0]);
    }
  }
  /* PENDING_HEAL has no name in the locale and NONE is not a tag: neither is listed */
  clear();
  tag(PENDING_HEAL, PLAYER, 1, 1, 1);
  tag(0, ENEMY, 1, 1, 1);
  fp_build(&S, &v);
  CHECK(v.n[0] == 0 && v.n[1] == 0 && v.n[2] == 0, "unnamed tags listed");

  /* ---- the Field column: weather, terrain, then the tags of both sides; no duration for a weather that lasts for ever */
  clear();
  S.weather = 8;   /* Harsh Sun: maxDuration 0 */
  S.terrain = 3;
  S.terrain_left = 4;
  S.terrain_max = 5;
  tag(TRICK_ROOM, BOTH, 5, 5, 1);
  fp_build(&S, &v);
  CHECK(v.n[FP_COL_FIELD] == 3 && line_is(&v, 1, 0, "harshSun", "") && line_is(&v, 1, 1, "grassy", "  (4/5)") && line_is(&v, 1, 2, "trickRoom", "  (5/5)"), "field column");
  /* a terrain alone, a tag alone: no gap */
  clear();
  S.terrain = 2;
  S.terrain_left = 5;
  S.terrain_max = 5;
  fp_build(&S, &v);
  CHECK(v.n[1] == 1 && line_is(&v, 1, 0, "electric", "  (5/5)"), "terrain alone");
  /* an unknown terrain or weather value (past the enums) or tag type is not listed and does not crash */
  clear();
  S.terrain = 9;
  S.weather = 200;
  fp_build(&S, &v);
  CHECK(v.n[0] == 0 && v.n[1] == 0 && v.n[2] == 0, "out of range weather and terrain are listed");
  clear();
  S.terrain = 5;   /* the first value past the enum */
  fp_build(&S, &v);
  CHECK(v.n[0] == 0 && v.n[1] == 0 && v.n[2] == 0, "terrain 5 listed");
  /* a one-turn effect (Quick Guard, a pledge's last turn) shows its count like any other: "(1/1)" */
  clear();
  tag(TAILWIND, ENEMY, 1, 1, 1);
  fp_build(&S, &v);
  CHECK(v.n[2] == 1 && line_is(&v, 2, 0, "tailwind", "  (1/1)"), "one-turn effect: %s", v.line[2][0]);
  clear();
  tag(200, PLAYER, 1, 1, 1);   /* no such tag */
  fp_build(&S, &v);
  CHECK(v.n[0] == 0 && v.n[1] == 0 && v.n[2] == 0, "an unknown tag listed");

  /* ---- sides, order and layers */
  clear();
  tag(REFLECT, PLAYER, 4, 5, 1);
  tag(LIGHT_SCREEN, ENEMY, 2, 5, 1);
  tag(TAILWIND, PLAYER, 3, 4, 1);
  tag(SPIKES, ENEMY, 0, 0, 2);          /* two layers: no turns, "(2)" */
  tag(STEALTH_ROCK, ENEMY, 0, 0, 1);    /* one layer: no turns, no number */
  tag(TOXIC_SPIKES, PLAYER, 0, 0, 2);
  tag(SPIKES, PLAYER, 0, 0, 1);         /* one layer of Spikes: no number either (upstream's first layer has no trapLayers event) */
  tag(SPIKES, BOTH, 0, 0, 3);           /* three */
  fp_build(&S, &v);
  CHECK(v.n[FP_COL_PLAYER] == 4 && v.n[FP_COL_ENEMY] == 3 && v.n[FP_COL_FIELD] == 1, "counts %d %d %d", v.n[0], v.n[2], v.n[1]);
  /* the hazards (0 turns) first in the order they were added, then by turns left: Tailwind 3, Reflect 4 */
  CHECK(line_is(&v, 0, 0, "toxicSpikes", " (2)") && line_is(&v, 0, 1, "spikes", "") && line_is(&v, 0, 2, "tailwind", "  (3/4)") && line_is(&v, 0, 3, "reflect", "  (4/5)"), "player: %s | %s | %s | %s", v.line[0][0], v.line[0][1], v.line[0][2], v.line[0][3]);
  CHECK(line_is(&v, 2, 0, "spikes", " (2)") && line_is(&v, 2, 1, "stealthRock", "") && line_is(&v, 2, 2, "lightScreen", "  (2/5)"), "enemy: %s | %s | %s", v.line[2][0], v.line[2][1], v.line[2][2]);
  CHECK(line_is(&v, 1, 0, "spikes", " (3)"), "field: %s", v.line[1][0]);
  /* equal turns keep the order they were added in (a stable sort), both ways round */
  clear();
  tag(REFLECT, PLAYER, 3, 5, 1);
  tag(TAILWIND, PLAYER, 3, 4, 1);
  fp_build(&S, &v);
  CHECK(line_is(&v, 0, 0, "reflect", "  (3/5)") && line_is(&v, 0, 1, "tailwind", "  (3/4)"), "stable");
  clear();
  tag(TAILWIND, PLAYER, 3, 4, 1);
  tag(REFLECT, PLAYER, 3, 5, 1);
  fp_build(&S, &v);
  CHECK(line_is(&v, 0, 0, "tailwind", "  (3/4)") && line_is(&v, 0, 1, "reflect", "  (3/5)"), "stable 2");
  /* a longer-lasting tag added first comes after a shorter one added later */
  clear();
  tag(REFLECT, ENEMY, 5, 5, 1);
  tag(LIGHT_SCREEN, ENEMY, 1, 5, 1);
  tag(TAILWIND, ENEMY, 4, 4, 1);
  fp_build(&S, &v);
  CHECK(line_is(&v, 2, 0, "lightScreen", "  (1/5)") && line_is(&v, 2, 1, "tailwind", "  (4/4)") && line_is(&v, 2, 2, "reflect", "  (5/5)"), "by turns");
  /* the sort is among the listed tags: an unnamed tag between them changes nothing */
  clear();
  tag(REFLECT, PLAYER, 5, 5, 1);
  tag(PENDING_HEAL, PLAYER, 1, 1, 1);
  tag(TAILWIND, PLAYER, 2, 4, 1);
  fp_build(&S, &v);
  CHECK(v.n[0] == 2 && line_is(&v, 0, 0, "tailwind", "  (2/4)") && line_is(&v, 0, 1, "reflect", "  (5/5)"), "with an unnamed one");

  /* ---- a column holds FP_MAX_LINES lines; the rest is cut, the other columns are not touched */
  clear();
  for (int i = 0; i < 14; i++) tag(REFLECT + (i % 3), PLAYER, 1 + i, 20, 1);
  tag(TAILWIND, ENEMY, 2, 4, 1);
  fp_build(&S, &v);
  CHECK(v.n[0] == FP_MAX_LINES && v.n[2] == 1 && line_is(&v, 0, 0, "reflect", "  (1/20)"), "cap");
  clear();
  S.weather = 1;
  S.weather_left = 1;
  S.weather_max = 5;
  for (int i = 0; i < PR_MAX_ARENA_TAGS; i++) tag(REFLECT, BOTH, 1 + i, 60, 1);
  fp_build(&S, &v);
  CHECK(v.n[1] == FP_MAX_LINES && line_is(&v, 1, 0, "sunny", "  (1/5)") && line_is(&v, 1, 1, "reflect", "  (1/60)"), "field cap");
  /* NULL: nothing */
  memset(&v, 0x55, sizeof v);
  fp_build(NULL, &v);
  CHECK(v.n[0] == 0 && v.n[1] == 0 && v.n[2] == 0 && !v.line[0][0][0], "NULL state");

  /* ---- the state: copied from a battle, kept as a copy, cleared by NULL */
  static pr_battle bt;
  memset(&bt, 0, sizeof bt);
  bt.weather = 2;
  bt.weather_turns_left = 3;
  bt.weather_max_duration = 5;
  bt.terrain = 4;
  bt.terrain_turns_left = 2;
  bt.terrain_max_duration = 5;
  bt.n_arena_tags = 3;
  bt.arena_tags[0] = (pr_arena_tag){.type = REFLECT, .side = PLAYER, .turn_count = 4, .max_duration = 5, .layers = 1};
  bt.arena_tags[1] = (pr_arena_tag){.type = SPIKES, .side = ENEMY, .turn_count = 0, .max_duration = 0, .layers = 2};
  bt.arena_tags[2] = (pr_arena_tag){.type = TRICK_ROOM, .side = BOTH, .turn_count = 5, .max_duration = 5, .layers = 1};
  fp_state st;
  memset(&st, 0xAA, sizeof st);
  fp_state_of(&bt, &st);
  CHECK(st.weather == 2 && st.weather_left == 3 && st.weather_max == 5 && st.terrain == 4 && st.terrain_left == 2 && st.terrain_max == 5 && st.n_tags == 3, "state_of");
  CHECK(st.tags[0].type == REFLECT && st.tags[0].side == PLAYER && st.tags[0].turns_left == 4 && st.tags[0].max_duration == 5 && st.tags[0].layers == 1, "tag 0");
  CHECK(st.tags[1].type == SPIKES && st.tags[1].side == ENEMY && st.tags[1].turns_left == 0 && st.tags[1].max_duration == 0 && st.tags[1].layers == 2, "tag 1");
  CHECK(st.tags[2].type == TRICK_ROOM && st.tags[2].side == BOTH && st.tags[2].turns_left == 5 && st.tags[2].max_duration == 5, "tag 2");
  fp_state_of(NULL, &st);
  CHECK(st.weather == 0 && st.terrain == 0 && st.n_tags == 0, "state_of NULL");
  fp_snapshot(&bt, NULL, NULL);
  CHECK(fp_current()->weather == 2 && fp_current()->n_tags == 3 && fp_current()->tags[2].type == TRICK_ROOM, "snapshot");
  bt.weather = 7;   /* the copy does not follow the battle */
  bt.arena_tags[0].turn_count = 1;
  bt.n_arena_tags = 0;
  CHECK(fp_current()->weather == 2 && fp_current()->n_tags == 3 && fp_current()->tags[0].turns_left == 4, "a copy");
  fp_snapshot(&bt, NULL, NULL);
  CHECK(fp_current()->weather == 7 && fp_current()->n_tags == 0, "snapshot again");
  fp_snapshot(NULL, NULL, NULL);
  CHECK(fp_current()->weather == 0 && fp_current()->n_tags == 0, "snapshot NULL");
  clear();
  S.weather = 5;
  S.weather_left = 2;
  S.weather_max = 5;
  fp_set_state(&S);
  S.weather = 1;   /* a copy too */
  CHECK(fp_current()->weather == 5 && fp_current()->weather_left == 2, "set_state");
  fp_set_state(NULL);
  CHECK(fp_current()->weather == 0 && fp_current()->weather_left == 0 && fp_current()->n_tags == 0, "set_state NULL");

  /* ---- the drawing: an empty arena shows the frame (a window one line tall) and the three headings, nothing else */
  fp_set_state(NULL);
  n_text = n_win = n_tod = 0;
  fp_draw();
  CHECK(n_win == 2 && W[0].variant == WIN_THIN && W[0].x == 6 && W[0].y == 40 && W[0].w == 308 && W[0].h == 49, "body window %g", W[0].h);
  CHECK(W[1].variant == WIN_XTHIN && W[1].x == 6 + 308 / 4 && W[1].y == 40 && W[1].w == 154 && W[1].h == 16, "header window");
  CHECK(n_text == 4, "empty: %d texts", n_text);
  /* the time-of-day widget: once, at the header's right edge (6 + 308 / 4 + 154 = 237) and its middle (40 + 8), after the two windows and the header's text and before the headings */
  CHECK(n_tod == 1 && tod_x == 237 && tod_y == 48, "tod widget drawn %d times at (%g, %g)", n_tod, tod_x, tod_y);
  CHECK(tod_after_wins == 2 && tod_after_texts == 1 && !strcmp(T[0].text, "arenaFlyout:activeBattleEffects"), "tod widget after %d windows and %d texts", tod_after_wins, tod_after_texts);
  CHECK(!strcmp(T[0].text, "arenaFlyout:activeBattleEffects") && T[0].x == 160 && T[0].y == 41 && T[0].origin_x == 0.5f && T[0].style == TS_BATTLE_INFO && T[0].font_px == 84, "header");
  CHECK(!strcmp(T[1].text, "arenaFlyout:player") && T[1].x == 16 && T[1].y == 59 && T[1].origin_x == 0 && T[1].style == TS_SUMMARY_BLUE && T[1].font_px == 72, "player heading");
  CHECK(!strcmp(T[2].text, "arenaFlyout:field") && T[2].x == 160 && T[2].y == 59 && T[2].origin_x == 0.5f && T[2].style == TS_SUMMARY_GREEN && T[2].font_px == 72, "field heading");
  CHECK(!strcmp(T[3].text, "arenaFlyout:enemy") && T[3].x == 304 && T[3].y == 59 && T[3].origin_x == 1.0f && T[3].style == TS_SUMMARY_RED && T[3].font_px == 72, "enemy heading");
  /* with effects: each column's lines at its edge, 12 px apart from y 73, in the battle-info style at 72 (a line wider than its third of the window, 96 px,
   * a step smaller: "lightScreen  (2/5)" is 108 px at 72, 99 at 66 and 90 at 60) */
  short_keys = true;
  clear();
  S.weather = 1;
  S.weather_left = 3;
  S.weather_max = 5;
  tag(REFLECT, PLAYER, 4, 5, 1);
  tag(TAILWIND, PLAYER, 3, 4, 1);
  tag(LIGHT_SCREEN, ENEMY, 2, 5, 1);
  fp_set_state(&S);
  n_text = n_win = 0;
  fp_draw();
  CHECK(n_text == 4 + 4, "texts %d", n_text);
  CHECK(n_win == 2 && W[0].h == 33 + 2 * 12 + 4, "two lines tall: %g", W[0].h);   /* the Player column has two */
  int seen = 0;
  for (int i = 4; i < n_text; i++) {
    const drawn_text* d = &T[i];
    CHECK(d->style == TS_BATTLE_INFO, "line style");
    if (!strcmp(d->text, "tailwind  (3/4)")) { seen |= 1; CHECK(d->x == 16 && d->y == 73 && d->origin_x == 0 && d->font_px == 72, "tailwind at %g,%g,%d", d->x, d->y, d->font_px); }
    else if (!strcmp(d->text, "reflect  (4/5)")) { seen |= 2; CHECK(d->x == 16 && d->y == 85 && d->origin_x == 0 && d->font_px == 72, "reflect at %g,%g", d->x, d->y); }
    else if (!strcmp(d->text, "sunny  (3/5)")) { seen |= 4; CHECK(d->x == 160 && d->y == 73 && d->origin_x == 0.5f && d->font_px == 72, "sunny at %g,%g", d->x, d->y); }
    else if (!strcmp(d->text, "lightScreen  (2/5)")) { seen |= 8; CHECK(d->x == 304 && d->y == 73 && d->origin_x == 1.0f && d->font_px == 60, "light screen at %g,%g,%d", d->x, d->y, d->font_px); }
  }
  CHECK(seen == 15, "all four lines drawn: %d", seen);
  /* the fullest column (FP_MAX_LINES = 6) fits with no foe on the field: the window is 6 lines tall and ends inside the screen */
  clear();
  for (int i = 0; i < 14; i++) tag(REFLECT, ENEMY, 1 + i, 20, 1);
  fp_set_state(&S);
  n_text = n_win = 0;
  fp_draw();
  CHECK(n_text == 4 + FP_MAX_LINES, "a full column: %d texts", n_text);
  CHECK(W[0].h == 33 + 6 * 12 + 4 && W[0].y + W[0].h <= 188, "six lines tall: %g", W[0].h);
  for (int i = 0; i < n_text; i++) CHECK(T[i].y + 12 <= W[0].y + W[0].h && T[i].y >= 40, "inside the window: %g", T[i].y);
  CHECK(T[n_text - 1].y == 73 + 5 * 12, "last line at %g", T[n_text - 1].y);
  short_keys = false;
  fp_set_state(NULL);


  /* ---- the foes' flyouts: the tracker over battle-core's real move table (Tackle 35 PP, Flamethrower 15, Splash 40, Protect 5, Quick Attack 30, Thunderbolt 15) */
  enum { TACKLE = 33, FLAMETHROWER = 53, THUNDERBOLT = 85, AGILITY = 97, QUICK_ATTACK = 98, SPLASH = 150, PROTECT = 182 };
  static pr_pokemon F[24];
  memset(&bt, 0, sizeof bt);
  fp_new_battle();
  fp_snapshot(&bt, "A", "B");
  CHECK(!fp_current()->foes[0].present && !fp_current()->foes[1].present, "no foes on the field");
  foe(&F[0], 7, TACKLE, FLAMETHROWER, SPLASH, PROTECT);
  bt.field[2] = &F[0];
  fp_snapshot(&bt, "Rattata", "Pidgey");
  CHECK(fp_current()->foes[0].present && fp_current()->foes[0].id == 7 && !strcmp(fp_current()->foes[0].name, "Rattata") && fp_current()->foes[0].n_moves == 0 && !fp_current()->foes[1].present,
        "a foe with no PP used: %d moves", fp_current()->foes[0].n_moves);
  char cells[FP_FOE_MOVES][FP_LINE_CHARS];
  fp_foe_cells(&fp_current()->foes[0], cells);
  CHECK(!strcmp(cells[0], "???") && !strcmp(cells[1], "???") && !strcmp(cells[2], "???") && !strcmp(cells[3], "???"), "four ???");
  /* a first use: listed with the PP used and the move's own PP */
  F[0].pp_used[1] = 3;
  fp_snapshot(&bt, "Rattata", "Pidgey");
  CHECK(fp_current()->foes[0].n_moves == 1 && fp_current()->foes[0].moves[0].move == FLAMETHROWER && fp_current()->foes[0].moves[0].used == 3 && fp_current()->foes[0].moves[0].pp == 15, "first use");
  fp_foe_cells(&fp_current()->foes[0], cells);
  CHECK(!strcmp(cells[0], "M53  12/15") && !strcmp(cells[1], "???") && !strcmp(cells[3], "???"), "cells: %s | %s", cells[0], cells[1]);
  /* a second move, the first used again: first use first, each with the PP used now */
  F[0].pp_used[0] = 1;
  F[0].pp_used[1] = 4;
  fp_snapshot(&bt, "Rattata", "Pidgey");
  CHECK(fp_current()->foes[0].n_moves == 2 && fp_current()->foes[0].moves[0].move == FLAMETHROWER && fp_current()->foes[0].moves[0].used == 4 &&
            fp_current()->foes[0].moves[1].move == TACKLE && fp_current()->foes[0].moves[1].used == 1 && fp_current()->foes[0].moves[1].pp == 35, "second move");
  fp_foe_cells(&fp_current()->foes[0], cells);
  CHECK(!strcmp(cells[0], "M53  11/15") && !strcmp(cells[1], "M33  34/35") && !strcmp(cells[2], "???"), "cells 2: %s | %s | %s", cells[0], cells[1], cells[2]);
  /* a Leppa Berry brings the PP back: the move stays listed, with the PP it has now; a move never seen is not listed because its PP is 0 */
  F[0].pp_used[1] = 0;
  fp_snapshot(&bt, "Rattata", "Pidgey");
  CHECK(fp_current()->foes[0].n_moves == 2 && fp_current()->foes[0].moves[0].move == FLAMETHROWER && fp_current()->foes[0].moves[0].used == 0, "Leppa: stays");
  fp_foe_cells(&fp_current()->foes[0], cells);
  CHECK(!strcmp(cells[0], "M53  15/15"), "Leppa cell %s", cells[0]);
  /* two first uses in one settle: slot order (the order they were used in is not known to a settle) */
  F[0].pp_used[3] = 1;
  F[0].pp_used[2] = 2;
  fp_snapshot(&bt, "Rattata", "Pidgey");
  CHECK(fp_current()->foes[0].n_moves == 4 && fp_current()->foes[0].moves[2].move == SPLASH && fp_current()->foes[0].moves[2].used == 2 && fp_current()->foes[0].moves[2].pp == 40 &&
            fp_current()->foes[0].moves[3].move == PROTECT && fp_current()->foes[0].moves[3].used == 1 && fp_current()->foes[0].moves[3].pp == 5, "slot order");
  fp_foe_cells(&fp_current()->foes[0], cells);
  CHECK(!strcmp(cells[2], "M150  38/40") && !strcmp(cells[3], "M182  4/5"), "cells 4: %s | %s", cells[2], cells[3]);
  /* a fifth move (Mimic, Transform) is not listed: four cells, and the old slot's move keeps the PP it was last seen with */
  F[0].moves[0] = AGILITY;
  F[0].pp_used[0] = 2;
  fp_snapshot(&bt, "Rattata", "Pidgey");
  CHECK(fp_current()->foes[0].n_moves == 4 && fp_current()->foes[0].moves[1].move == TACKLE && fp_current()->foes[0].moves[1].used == 1 && fp_current()->foes[0].moves[0].move == FLAMETHROWER,
        "a fifth move: %d, tackle used %d", fp_current()->foes[0].n_moves, fp_current()->foes[0].moves[1].used);
  /* two first uses at once come in slot order, not in the order of the table */
  fp_new_battle();
  foe(&F[1], 8, TACKLE, FLAMETHROWER, SPLASH, PROTECT);
  F[1].pp_used[2] = 1;
  F[1].pp_used[0] = 2;
  bt.field[2] = &F[1];
  fp_snapshot(&bt, "x", "y");
  CHECK(fp_current()->foes[0].n_moves == 2 && fp_current()->foes[0].moves[0].move == TACKLE && fp_current()->foes[0].moves[1].move == SPLASH, "slot order 2");
  /* a move not in the table (id 0, one past the end) is not a move */
  fp_new_battle();
  foe(&F[1], 8, 0, PR_MOVE_COUNT, TACKLE, 0);
  F[1].pp_used[0] = 3;
  F[1].pp_used[1] = 3;
  fp_snapshot(&bt, "x", "y");
  CHECK(fp_current()->foes[0].n_moves == 0, "bad move ids listed: %d", fp_current()->foes[0].n_moves);
  /* ... the last one in the table is */
  F[1].moves[3] = PR_MOVE_COUNT - 1;
  F[1].pp_used[3] = 1;
  fp_snapshot(&bt, "x", "y");
  CHECK(fp_current()->foes[0].n_moves == 1 && fp_current()->foes[0].moves[0].move == PR_MOVE_COUNT - 1 && fp_current()->foes[0].moves[0].used == 1 &&
            fp_current()->foes[0].moves[0].pp == pr_moves[PR_MOVE_COUNT - 1].pp, "the last move of the table");
  /* only the moves the Pokemon has: n_moves = 2 leaves slots 2 and 3 alone */
  fp_new_battle();
  foe(&F[1], 8, TACKLE, FLAMETHROWER, SPLASH, PROTECT);
  F[1].n_moves = 2;
  F[1].pp_used[3] = 5;
  F[1].pp_used[1] = 1;
  fp_snapshot(&bt, "x", "y");
  CHECK(fp_current()->foes[0].n_moves == 1 && fp_current()->foes[0].moves[0].move == FLAMETHROWER, "past n_moves: %d", fp_current()->foes[0].n_moves);
  /* a transformed foe: its own moves and PP, not the permanent ones */
  fp_new_battle();
  foe(&F[2], 21, TACKLE, FLAMETHROWER, SPLASH, PROTECT);
  F[2].pp_used[0] = 9;
  F[2].transformed = true;
  F[2].transform_n_moves = 2;
  F[2].transform_moves[0] = QUICK_ATTACK;
  F[2].transform_moves[1] = THUNDERBOLT;
  F[2].transform_pp_used[1] = 2;
  F[2].transform_moves[2] = AGILITY;   /* past transform_n_moves: not one of its moves */
  F[2].transform_pp_used[2] = 4;
  bt.field[2] = &F[2];
  fp_snapshot(&bt, "Ditto", "");
  CHECK(fp_current()->foes[0].n_moves == 1 && fp_current()->foes[0].moves[0].move == THUNDERBOLT && fp_current()->foes[0].moves[0].used == 2 && fp_current()->foes[0].moves[0].pp == 15, "transformed");
  /* a Pokemon borrowing a move without transforming (summon moves) reads the borrowed set too */
  fp_new_battle();
  foe(&F[2], 21, TACKLE, FLAMETHROWER, SPLASH, PROTECT);
  F[2].summon_moves_active = true;
  F[2].transform_moves[0] = QUICK_ATTACK;
  F[2].transform_pp_used[0] = 3;
  F[2].pp_used[1] = 4;
  fp_snapshot(&bt, "Smeargle", "");
  CHECK(fp_current()->foes[0].n_moves == 1 && fp_current()->foes[0].moves[0].move == QUICK_ATTACK && fp_current()->foes[0].moves[0].used == 3 && fp_current()->foes[0].moves[0].pp == 30, "summon moves");
  /* each foe has its own list, kept while it is away; a double battle's two foes */
  fp_new_battle();
  foe(&F[2], 31, TACKLE, FLAMETHROWER, SPLASH, PROTECT);
  foe(&F[3], 32, TACKLE, FLAMETHROWER, SPLASH, PROTECT);
  F[2].pp_used[0] = 2;
  F[3].pp_used[2] = 1;
  bt.field[2] = &F[2];
  bt.field[3] = &F[3];
  fp_snapshot(&bt, "One", "Two");
  CHECK(fp_current()->foes[0].present && fp_current()->foes[0].id == 31 && !strcmp(fp_current()->foes[0].name, "One") && fp_current()->foes[0].n_moves == 1 && fp_current()->foes[0].moves[0].move == TACKLE &&
            fp_current()->foes[0].moves[0].used == 2, "double: first");
  CHECK(fp_current()->foes[1].present && fp_current()->foes[1].id == 32 && !strcmp(fp_current()->foes[1].name, "Two") && fp_current()->foes[1].n_moves == 1 && fp_current()->foes[1].moves[0].move == SPLASH &&
            fp_current()->foes[1].moves[0].used == 1, "double: second");
  bt.field[2] = &F[3];
  bt.field[3] = NULL;
  fp_snapshot(&bt, "Two", "");
  CHECK(fp_current()->foes[0].id == 32 && fp_current()->foes[0].n_moves == 1 && fp_current()->foes[0].moves[0].move == SPLASH && !fp_current()->foes[1].present, "the other foe alone");
  F[2].pp_used[0] = 0;   /* its PP came back while it was away */
  bt.field[2] = &F[2];
  fp_snapshot(&bt, "One", "");
  CHECK(fp_current()->foes[0].id == 31 && fp_current()->foes[0].n_moves == 1 && fp_current()->foes[0].moves[0].move == TACKLE && fp_current()->foes[0].moves[0].used == 0, "kept while away");
  /* a new battle forgets; a foe whose PP is already down (a loaded run) is listed from it */
  fp_new_battle();
  fp_snapshot(&bt, "One", "");
  CHECK(fp_current()->foes[0].n_moves == 0, "forgotten by a new battle: %d", fp_current()->foes[0].n_moves);
  F[2].pp_used[0] = 7;
  fp_snapshot(&bt, "One", "");
  CHECK(fp_current()->foes[0].n_moves == 1 && fp_current()->foes[0].moves[0].used == 7, "read from a loaded run");
  /* not on the field, fainted: not shown; the second battler alone */
  foe(&F[4], 41, TACKLE, FLAMETHROWER, SPLASH, PROTECT);
  F[4].pp_used[0] = 1;
  F[4].on_field = false;
  bt.field[2] = &F[4];
  bt.field[3] = NULL;
  fp_snapshot(&bt, "x", "y");
  CHECK(!fp_current()->foes[0].present && !fp_current()->foes[1].present, "off the field");
  F[4].on_field = true;
  F[4].hp = 0;
  fp_snapshot(&bt, "x", "y");
  CHECK(!fp_current()->foes[0].present, "fainted");
  F[4].hp = 1;
  bt.field[2] = NULL;
  bt.field[3] = &F[4];
  fp_snapshot(&bt, "x", "y");
  CHECK(!fp_current()->foes[0].present && fp_current()->foes[1].present && !strcmp(fp_current()->foes[1].name, "y") && fp_current()->foes[1].id == 41, "second battler alone");
  /* the names: cut to what fits, none = empty */
  char longname[FP_NAME_CHARS * 2];
  memset(longname, 'n', sizeof longname);
  longname[sizeof longname - 1] = 0;
  fp_snapshot(&bt, "x", longname);
  CHECK(strlen(fp_current()->foes[1].name) == FP_NAME_CHARS - 1, "long name: %d", (int)strlen(fp_current()->foes[1].name));
  fp_snapshot(&bt, "x", NULL);
  CHECK(fp_current()->foes[1].present && fp_current()->foes[1].name[0] == 0, "no name");
  /* the newest 16 foes are kept: the 17th pushes the first out */
  fp_new_battle();
  bt.field[3] = NULL;
  for (int k = 1; k <= 17; k++) {
    foe(&F[k], 100 + (uint32_t)k, TACKLE, FLAMETHROWER, SPLASH, PROTECT);
    F[k].pp_used[0] = 1;
    bt.field[2] = &F[k];
    fp_snapshot(&bt, "x", "y");
  }
  foe(&F[20], 102, TACKLE, FLAMETHROWER, SPLASH, PROTECT);   /* the oldest still kept, its PP down in the record only */
  bt.field[2] = &F[20];
  fp_snapshot(&bt, "x", "y");
  CHECK(fp_current()->foes[0].n_moves == 1, "the 16th newest is kept: %d", fp_current()->foes[0].n_moves);
  foe(&F[21], 101, TACKLE, FLAMETHROWER, SPLASH, PROTECT);
  bt.field[2] = &F[21];
  fp_snapshot(&bt, "x", "y");
  CHECK(fp_current()->foes[0].n_moves == 0, "the 17th newest is forgotten: %d", fp_current()->foes[0].n_moves);
  foe(&F[22], 117, TACKLE, FLAMETHROWER, SPLASH, PROTECT);
  bt.field[2] = &F[22];
  fp_snapshot(&bt, "x", "y");
  CHECK(fp_current()->foes[0].n_moves == 1, "the newest is kept: %d", fp_current()->foes[0].n_moves);
  /* a snapshot of no battle leaves the record and shows no foes */
  fp_snapshot(NULL, "x", "y");
  CHECK(!fp_current()->foes[0].present && !fp_current()->foes[1].present, "no battle, no foes");

  /* ---- the cells by hand: left never below 0, four moves fill the four cells, a foe of nobody has none */
  fp_foe hand;
  memset(&hand, 0, sizeof hand);
  hand.present = true;
  hand.n_moves = 2;
  hand.moves[0] = (fp_foe_move){FLAMETHROWER, 15, 15};
  hand.moves[1] = (fp_foe_move){TACKLE, 200, 35};
  fp_foe_cells(&hand, cells);
  CHECK(!strcmp(cells[0], "M53  0/15") && !strcmp(cells[1], "M33  0/35") && !strcmp(cells[2], "???") && !strcmp(cells[3], "???"), "hand cells: %s | %s", cells[0], cells[1]);
  hand.n_moves = 4;
  hand.moves[2] = (fp_foe_move){SPLASH, 1, 40};
  hand.moves[3] = (fp_foe_move){PROTECT, 4, 5};
  fp_foe_cells(&hand, cells);
  CHECK(!strcmp(cells[2], "M150  39/40") && !strcmp(cells[3], "M182  1/5"), "four moves: %s | %s", cells[2], cells[3]);
  fp_foe_cells(NULL, cells);
  CHECK(!strcmp(cells[0], "???") && !strcmp(cells[3], "???"), "NULL foe");

  /* ---- the drawing of the foes: the arena's four texts and two windows come first (an empty arena: 49 px tall, the foes' windows start 3 px under it at y 92);
   * no foe, nothing more */
  fp_state fs;
  memset(&fs, 0, sizeof fs);
  fp_set_state(&fs);
  n_text = n_win = 0;
  fp_draw();
  CHECK(n_win == 2 && n_text == 4, "no foe: %d windows, %d texts", n_win, n_text);
  /* one foe: the screen's width, the name, the four cells at the quarters' centres, 12 px a row */
  fs.foes[0].present = true;
  fs.foes[0].id = 1;
  snprintf(fs.foes[0].name, sizeof fs.foes[0].name, "Rattata");
  fs.foes[0].n_moves = 1;
  fs.foes[0].moves[0] = (fp_foe_move){FLAMETHROWER, 3, 15};
  fp_set_state(&fs);
  n_text = n_win = 0;
  fp_draw();
  CHECK(n_win == 3 && W[2].variant == WIN_THIN && W[2].x == 6 && W[2].y == 92 && W[2].w == 308 && W[2].h == 17 + 2 * 12 + 4, "one foe's window %g,%g %gx%g", W[2].x, W[2].y, W[2].w, W[2].h);
  CHECK(W[0].y + W[0].h + 3 == W[2].y && W[2].y + W[2].h <= 188, "the foes 3 px under the arena, ending above the message strip");
  CHECK(n_text == 4 + 5, "one foe: %d texts", n_text);
  CHECK(!strcmp(T[4].text, "Rattata") && T[4].x == 160 && T[4].y == 95 && T[4].origin_x == 0.5f && T[4].font_px == 84 && T[4].style == TS_BATTLE_INFO, "name at %g,%g", T[4].x, T[4].y);
  CHECK(!strcmp(T[5].text, "M53  12/15") && T[5].x == 83 && T[5].y == 109 && T[5].origin_x == 0.5f && T[5].font_px == 72 && T[5].style == TS_BATTLE_INFO, "cell 0 at %g,%g", T[5].x, T[5].y);
  CHECK(!strcmp(T[6].text, "???") && T[6].x == 237 && T[6].y == 109 && T[6].font_px == 72, "cell 1 at %g,%g", T[6].x, T[6].y);
  CHECK(!strcmp(T[7].text, "???") && T[7].x == 83 && T[7].y == 121 && T[7].font_px == 72, "cell 2 at %g,%g", T[7].x, T[7].y);
  CHECK(!strcmp(T[8].text, "???") && T[8].x == 237 && T[8].y == 121 && T[8].font_px == 72, "cell 3 at %g,%g", T[8].x, T[8].y);
  CHECK(!strcmp(T[0].text, "arenaFlyout:activeBattleEffects") && T[3].y == 59, "the arena's texts are where they were");
  /* the second battler alone takes the whole width too, with its own name */
  memset(&fs, 0, sizeof fs);
  fs.foes[1].present = true;
  snprintf(fs.foes[1].name, sizeof fs.foes[1].name, "Pidgey");
  fp_set_state(&fs);
  n_text = n_win = 0;
  fp_draw();
  CHECK(n_win == 3 && W[2].x == 6 && W[2].w == 308 && n_text == 4 + 5 && !strcmp(T[4].text, "Pidgey") && T[4].x == 160, "the second alone");
  /* two foes: half each, a gap of 4 between them, each with its own name and a list of four rows (half a window is too narrow for two cells a row) */
  fs.foes[0].present = true;
  snprintf(fs.foes[0].name, sizeof fs.foes[0].name, "Rattata");
  fs.foes[0].n_moves = 1;
  fs.foes[0].moves[0] = (fp_foe_move){FLAMETHROWER, 3, 15};
  fp_set_state(&fs);
  n_text = n_win = 0;
  fp_draw();
  CHECK(n_win == 4 && W[2].x == 6 && W[2].y == 92 && W[2].w == 152 && W[2].h == 17 + 4 * 12 + 4 && W[3].x == 162 && W[3].y == 92 && W[3].w == 152 && W[3].h == 17 + 4 * 12 + 4 && W[3].variant == WIN_THIN, "two windows");
  CHECK(W[2].y + W[2].h <= 188, "two foes end above the message strip: %g", W[2].y + W[2].h);
  CHECK(n_text == 4 + 10, "two foes: %d texts", n_text);
  CHECK(!strcmp(T[4].text, "Rattata") && T[4].x == 82 && T[4].y == 95, "first name at %g,%g", T[4].x, T[4].y);
  CHECK(!strcmp(T[5].text, "M53  12/15") && T[5].x == 14 && T[5].y == 109 && T[5].origin_x == 0 && !strcmp(T[6].text, "???") && T[6].x == 14 && T[6].y == 121 && T[7].x == 14 && T[7].y == 133 && T[8].x == 14 && T[8].y == 145, "first rows");
  CHECK(!strcmp(T[9].text, "Pidgey") && T[9].x == 238 && T[9].y == 95, "second name at %g,%g", T[9].x, T[9].y);
  CHECK(T[10].x == 170 && T[10].y == 109 && T[11].x == 170 && T[11].y == 121 && T[12].x == 170 && T[12].y == 133 && T[13].x == 170 && T[13].y == 145, "second rows");
  for (int i = 4; i < n_text; i++) CHECK(T[i].y >= 92 && T[i].y + 12 <= 92 + W[2].h && T[i].x > 6 && T[i].x < 314, "inside the foes' windows: %g,%g", T[i].x, T[i].y);
  for (int i = 4; i < n_text; i++) CHECK(T[i].style == TS_BATTLE_INFO && T[i].font_px == (i == 4 || i == 9 ? 84 : 72), "the foes' texts' style and size: %d", i);
  /* a text wider than its room is drawn a step smaller, to a floor of 48: the name in one foe's window (288 wide at most; 7 px a character at 84) ... */
  memset(&fs, 0, sizeof fs);
  fs.foes[0].present = true;
  const int name_chars[8] = {40, 42, 45, 48, 52, 60, FP_NAME_CHARS - 1, 0};
  const int name_font[8] = {84, 78, 72, 72, 66, 54, 48, 84};   /* 48 characters: 288 px at 72, exactly as wide as the room, so not smaller */
  for (int k = 0; k < 8; k++) {
    memset(fs.foes[0].name, 'W', (size_t)name_chars[k]);
    fs.foes[0].name[name_chars[k]] = 0;
    fp_set_state(&fs);
    n_text = n_win = 0;
    fp_draw();
    CHECK(T[4].font_px == name_font[k], "%d characters of name at %d", name_chars[k], T[4].font_px);
  }
  /* ... and a cell (150 px in a whole window): 29 characters go to 60, 25 (150.5, half a pixel over) and 26 to 66, 12 (72 px) stay at 72; in half a window (a row
   * 136 px wide) the 29 go to 54, the 25 and 26 to 60, and the 12 stay at 72 */
  fs.foes[0].name[0] = 0;
  fs.foes[0].n_moves = 4;
  fs.foes[0].moves[0] = (fp_foe_move){900, 0, 5};
  fs.foes[0].moves[1] = (fp_foe_move){904, 0, 5};
  fs.foes[0].moves[2] = (fp_foe_move){902, 0, 5};
  fs.foes[0].moves[3] = (fp_foe_move){903, 0, 5};
  fp_set_state(&fs);
  n_text = n_win = 0;
  fp_draw();
  CHECK(!strcmp(T[5].text, "Light That Burns the Sky  5/5") && T[5].font_px == 60, "29 characters at %d", T[5].font_px);
  CHECK(!strcmp(T[6].text, "Dddddddddddddddddddd  5/5") && T[6].font_px == 66, "25 characters at %d", T[6].font_px);
  CHECK(!strcmp(T[7].text, "Bbbbbbbbbbbbbbbbbbbbb  5/5") && T[7].font_px == 66, "26 characters at %d", T[7].font_px);
  CHECK(!strcmp(T[8].text, "Ccccccc  5/5") && T[8].font_px == 72, "12 characters at %d", T[8].font_px);
  fs.foes[1].present = true;
  fp_set_state(&fs);
  n_text = n_win = 0;
  fp_draw();
  CHECK(T[5].font_px == 54 && T[6].font_px == 60 && T[7].font_px == 60 && T[8].font_px == 72, "in half a window: %d %d %d %d", T[5].font_px, T[6].font_px, T[7].font_px, T[8].font_px);

  /* ---- a fused foe (lorenzo, 2026-12-23): "(tap)" after its name; a tap on its window shows its two halves for the moves, another one the moves again */
  memset(&fs, 0, sizeof fs);
  fs.foes[0].present = true;
  fs.foes[0].id = 7;
  snprintf(fs.foes[0].name, sizeof fs.foes[0].name, "Charmewtwo");
  fp_set_state(&fs);
  CHECK(!fp_touch(160, 110), "not a fusion: the tap is not the panel's");
  fp_set_halves(0, 4, 150);
  fp_set_halves(-1, 1, 1), fp_set_halves(2, 1, 1);
  CHECK(fp_current()->foes[0].species == 4 && fp_current()->foes[0].fusion_species == 150 && fp_current()->foes[1].fusion_species == 0, "the halves");
  n_text = n_win = 0;
  fp_draw();
  CHECK(n_text == 4 + 5 && !strcmp(T[4].text, "Charmewtwo  (tap)") && !strcmp(T[5].text, "???"), "a fused foe's moves: %s", T[4].text);
  CHECK(!fp_touch(160, 91) && !fp_touch(160, W[2].y + W[2].h) && !fp_touch(5, 110) && !fp_touch(314, 110) && !fp_touch(160, 60), "beside the window");
  CHECK(fp_touch(6, 92), "the window's corner");
  n_text = n_win = 0;
  fp_draw();
  CHECK(n_win == 3 && n_text == 4 + 3 && !strcmp(T[5].text, "S4") && !strcmp(T[6].text, "+ S150"), "the halves: %d texts", n_text);
  CHECK(T[5].x == 160 && T[5].y == 109 && T[6].x == 160 && T[6].y == 121 && T[5].origin_x == 0.5f && T[6].origin_x == 0.5f && T[5].font_px == 72, "their place");
  /* it stays over a settle, and another Pokemon in the slot starts with its moves */
  fp_set_state(&fs), fp_set_halves(0, 4, 150);
  n_text = 0, fp_draw();
  CHECK(n_text == 4 + 3, "kept over a settle");
  fs.foes[0].id = 8;
  fp_set_state(&fs), fp_set_halves(0, 4, 150);
  n_text = 0, fp_draw();
  CHECK(n_text == 4 + 5, "the next Pokemon's moves");
  fs.foes[0].id = 7;
  fp_set_state(&fs), fp_set_halves(0, 4, 150);
  CHECK(fp_touch(313, 136), "the other corner");
  n_text = 0, fp_draw();
  CHECK(n_text == 4 + 5, "the moves again");
  /* two foes: each window is its own */
  fs.foes[1].present = true;
  fs.foes[1].id = 9;
  fp_set_state(&fs), fp_set_halves(0, 4, 150), fp_set_halves(1, 25, 1);
  CHECK(!fp_touch(160, 110) && fp_touch(162, 160), "the gap, the second window");
  n_text = 0, fp_draw();
  CHECK(n_text == 4 + 5 + 3 && !strcmp(T[5].text, "???") && !strcmp(T[10].text, "S25") && T[10].x == 238 && !strcmp(T[11].text, "+ S1"), "the second's halves");
  CHECK(fp_touch(157, 110) && fp_touch(162, 110), "the first on, the second off");
  n_text = 0, fp_draw();
  CHECK(n_text == 4 + 3 + 5 && !strcmp(T[5].text, "S4") && T[5].x == 82, "the first's halves");
  fs.foes[0].present = fs.foes[1].present = false;
  fp_set_state(&fs);
  CHECK(!fp_touch(160, 110), "no foe");

  /* ---- the arena yields to the foes: a column with more lines than fit shows the ones that fit and "+N" for the rest, and the foes never end below 188 */
  short_keys = true;
  memset(&fs, 0, sizeof fs);
  fp_set_state(&fs);
  clear();
  for (int i = 0; i < 14; i++) tag(REFLECT, ENEMY, 1 + i, 20, 1);   /* six lines (FP_MAX_LINES) in the Enemy column */
  S.foes[0].present = true;
  snprintf(S.foes[0].name, sizeof S.foes[0].name, "Rattata");
  fp_set_state(&S);
  n_text = n_win = 0;
  fp_draw();
  /* one foe (45 px + 3): the arena holds (188 - 40 - 48 - 33 - 4) / 12 = 5 lines: four lines and "+2" */
  CHECK(W[0].h == 33 + 5 * 12 + 4 && W[2].y + W[2].h <= 188 && W[2].y == 40 + W[0].h + 3, "one foe under a full column: %g", W[0].h);
  CHECK(!strcmp(T[n_text - 1 - 5].text, "+2") && T[n_text - 1 - 5].x == 304 && T[n_text - 1 - 5].y == 73 + 4 * 12 && T[n_text - 1 - 5].origin_x == 1.0f && T[n_text - 1 - 5].style == TS_BATTLE_INFO && T[n_text - 1 - 5].font_px == 72, "the rest as +2: %s", T[n_text - 1 - 5].text);
  S.foes[1].present = true;
  snprintf(S.foes[1].name, sizeof S.foes[1].name, "Pidgey");
  fp_set_state(&S);
  n_text = n_win = 0;
  fp_draw();
  /* two foes (69 px + 3): the arena holds (188 - 40 - 72 - 37) / 12 = 3 lines: two lines and "+4" */
  CHECK(W[0].h == 33 + 3 * 12 + 4 && W[2].y + W[2].h <= 188, "two foes under a full column: %g", W[0].h);
  int plus = 0;
  for (int i = 4; i < n_text; i++) if (!strcmp(T[i].text, "+4") && T[i].x == 304 && T[i].y == 73 + 2 * 12 && T[i].style == TS_BATTLE_INFO && T[i].font_px == 72) plus++;
  CHECK(plus == 1, "the rest as +4");
  /* a column that exactly fills the room has no "+": two foes, three lines */
  clear();
  for (int i = 0; i < 3; i++) tag(REFLECT, ENEMY, 1 + i, 20, 1);
  S.foes[0].present = S.foes[1].present = true;
  fp_set_state(&S);
  n_text = n_win = 0;
  fp_draw();
  plus = 0;
  for (int i = 4; i < n_text; i++) plus += T[i].text[0] == '+';
  CHECK(plus == 0 && W[0].h == 33 + 3 * 12 + 4, "three lines in three rows, no +");
  short_keys = false;
  fp_set_state(NULL);

  printf("field_panel_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

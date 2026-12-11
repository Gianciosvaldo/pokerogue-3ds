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
 * clears); the drawing: the two windows, the header, the three headings in upstream's colours, every line at its column's edge, nothing past the window. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "field_panel.h"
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
const char* i18n_t(char* out, int n, const char* key, ...) {
  snprintf(out, (size_t)n, "%s", key);
  return out;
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
  fp_snapshot(&bt);
  CHECK(fp_current()->weather == 2 && fp_current()->n_tags == 3 && fp_current()->tags[2].type == TRICK_ROOM, "snapshot");
  bt.weather = 7;   /* the copy does not follow the battle */
  bt.arena_tags[0].turn_count = 1;
  bt.n_arena_tags = 0;
  CHECK(fp_current()->weather == 2 && fp_current()->n_tags == 3 && fp_current()->tags[0].turns_left == 4, "a copy");
  fp_snapshot(&bt);
  CHECK(fp_current()->weather == 7 && fp_current()->n_tags == 0, "snapshot again");
  fp_snapshot(NULL);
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

  /* ---- the drawing: an empty arena shows the frame and the three headings, nothing else */
  fp_set_state(NULL);
  n_text = n_win = 0;
  fp_draw();
  CHECK(n_win == 2 && W[0].variant == WIN_THIN && W[0].x == 6 && W[0].y == 40 && W[0].w == 308 && W[0].h == 148, "body window");
  CHECK(W[1].variant == WIN_XTHIN && W[1].x == 6 + 308 / 4 && W[1].y == 40 && W[1].w == 154 && W[1].h == 14, "header window");
  CHECK(n_text == 4, "empty: %d texts", n_text);
  CHECK(!strcmp(T[0].text, "arenaFlyout:activeBattleEffects") && T[0].x == 160 && T[0].y == 43 && T[0].origin_x == 0.5f && T[0].style == TS_BATTLE_INFO && T[0].font_px == 54, "header");
  CHECK(!strcmp(T[1].text, "arenaFlyout:player") && T[1].x == 16 && T[1].y == 58 && T[1].origin_x == 0 && T[1].style == TS_SUMMARY_BLUE && T[1].font_px == 54, "player heading");
  CHECK(!strcmp(T[2].text, "arenaFlyout:field") && T[2].x == 160 && T[2].y == 58 && T[2].origin_x == 0.5f && T[2].style == TS_SUMMARY_GREEN, "field heading");
  CHECK(!strcmp(T[3].text, "arenaFlyout:enemy") && T[3].x == 304 && T[3].y == 58 && T[3].origin_x == 1.0f && T[3].style == TS_SUMMARY_RED, "enemy heading");
  /* with effects: each column's lines at its edge, 11 px apart from y 70, in the battle-info style at 48 */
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
  int seen = 0;
  for (int i = 4; i < n_text; i++) {
    const drawn_text* d = &T[i];
    CHECK(d->style == TS_BATTLE_INFO && d->font_px == 48, "line style");
    if (!strcmp(d->text, "arenaFlyout:tailwind  (3/4)")) { seen |= 1; CHECK(d->x == 16 && d->y == 70 && d->origin_x == 0, "tailwind at %g,%g", d->x, d->y); }
    else if (!strcmp(d->text, "arenaFlyout:reflect  (4/5)")) { seen |= 2; CHECK(d->x == 16 && d->y == 81 && d->origin_x == 0, "reflect at %g,%g", d->x, d->y); }
    else if (!strcmp(d->text, "arenaFlyout:sunny  (3/5)")) { seen |= 4; CHECK(d->x == 160 && d->y == 70 && d->origin_x == 0.5f, "sunny at %g,%g", d->x, d->y); }
    else if (!strcmp(d->text, "arenaFlyout:lightScreen  (2/5)")) { seen |= 8; CHECK(d->x == 304 && d->y == 70 && d->origin_x == 1.0f, "light screen at %g,%g", d->x, d->y); }
  }
  CHECK(seen == 15, "all four lines drawn: %d", seen);
  /* the fullest column ends inside the window (a line is 8 px tall) */
  clear();
  for (int i = 0; i < 14; i++) tag(REFLECT, ENEMY, 1 + i, 20, 1);
  fp_set_state(&S);
  n_text = n_win = 0;
  fp_draw();
  CHECK(n_text == 4 + FP_MAX_LINES, "a full column: %d texts", n_text);
  for (int i = 0; i < n_text; i++) CHECK(T[i].y + 8 <= 40 + 148 && T[i].y >= 40, "inside the window: %g", T[i].y);
  CHECK(T[n_text - 1].y == 70 + 9 * 11, "last line at %g", T[n_text - 1].y);
  fp_set_state(NULL);

  printf("field_panel_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

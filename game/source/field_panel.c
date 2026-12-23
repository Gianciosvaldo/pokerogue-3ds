/* The Field view's panel: see field_panel.h. */
#include "field_panel.h"

#include <stdio.h>
#include <string.h>

#include "gm_enum_names.h"
#include "i18n.h"
#include "tod_widget.h"
#include "ui_text.h"
#include "ui_widgets.h"

enum { SIDE_BOTH = 0, SIDE_PLAYER = 1, SIDE_ENEMY = 2 };
enum { TAG_NONE = 0 };

static const char* const TERRAIN_KEYS[5] = {NULL, "misty", "electric", "grassy", "psychic"};

/* "Name  (left/max)": the count of an effect that lasts for ever (maxDuration 0) is not shown */
static void add_line(fp_view* v, int col, const char* name, int left, int max, int layers) {
  if (v->n[col] >= FP_MAX_LINES) return;
  char* t = v->line[col][v->n[col]++];
  int len = snprintf(t, FP_LINE_CHARS, "%s", name);
  if (layers >= 2 && len < FP_LINE_CHARS) len += snprintf(t + len, (size_t)(FP_LINE_CHARS - len), " (%d)", layers);
  if (max > 0 && len < FP_LINE_CHARS) snprintf(t + len, (size_t)(FP_LINE_CHARS - len), "  (%d/%d)", left, max);
}

static void effect_name(char* out, int n, const char* camel) {
  char key[64];
  snprintf(key, sizeof key, "arenaFlyout:%s", camel);
  i18n_t(out, n, key, NULL);
}

void fp_build(const fp_state* st, fp_view* out) {
  memset(out, 0, sizeof *out);
  if (!st) return;
  char name[FP_LINE_CHARS], camel[48];
  if (gm_enum_name(GM_E_WEATHER_TYPE, st->weather) && st->weather) {
    gm_enum_camel(GM_E_WEATHER_TYPE, st->weather, camel, sizeof camel);
    effect_name(name, sizeof name, camel);
    add_line(out, FP_COL_FIELD, name, st->weather_left, st->weather_max, 1);
  }
  if (st->terrain > 0 && st->terrain < 5) {
    effect_name(name, sizeof name, TERRAIN_KEYS[st->terrain]);
    add_line(out, FP_COL_FIELD, name, st->terrain_left, st->terrain_max, 1);
  }
  /* the tags by turns left, shortest first, in the order they were added among equals (arenaTags.sort is stable) */
  int order[PR_MAX_ARENA_TAGS], n = 0;
  for (int i = 0; i < st->n_tags && i < PR_MAX_ARENA_TAGS; i++) {
    const fp_tag* t = &st->tags[i];
    if (t->type == TAG_NONE || !gm_enum_name(GM_E_ARENA_TAG_TYPE, t->type)) continue;   /* none, or a value that is no tag */
    gm_enum_camel(GM_E_ARENA_TAG_TYPE, t->type, camel, sizeof camel);
    if (!strcmp(camel, "pendingHeal")) continue;   /* no name in arena-flyout.json: upstream would print the key */
    int k = n++;
    while (k > 0 && st->tags[order[k - 1]].turns_left > t->turns_left) {
      order[k] = order[k - 1];
      k--;
    }
    order[k] = i;
  }
  for (int j = 0; j < n; j++) {
    const fp_tag* t = &st->tags[order[j]];
    gm_enum_camel(GM_E_ARENA_TAG_TYPE, t->type, camel, sizeof camel);
    effect_name(name, sizeof name, camel);
    const int col = t->side == SIDE_PLAYER ? FP_COL_PLAYER : t->side == SIDE_ENEMY ? FP_COL_ENEMY : FP_COL_FIELD;
    add_line(out, col, name, t->turns_left, t->max_duration, t->layers);
  }
}

/* ---------------------------------------------------------------- drawing */

/* the layout, in the bottom screen's physical px. The text is Emerald at 12 px (72 canvas px) for the lines and cells and 14 px for the header (upstream's own are
 * 8 and 9 px, which smear into an unreadable grey at 1:1 on the console: lorenzo, 2026-12-13: "way too small to read"). That costs room, so the arena window is
 * as tall as its fullest column needs (at least one line) and the foes' windows hang under it; a column with more lines than the screen holds shows the ones
 * that fit and "+N" for the rest. The arena window starts at y 40, under the X / Y and HUD rows, and the foes' windows end at 188, above the message strip the
 * bottom screen keeps. */
#define WIN_X 6.0f
#define WIN_Y 40.0f
#define WIN_W 308.0f
#define WIN_BOTTOM 188.0f
#define HEAD_H 16.0f
#define COL_Y 19.0f         /* the column headings, below the window's top */
#define LINE_Y 33.0f        /* the first line */
#define LINE_H 12.0f
#define ARENA_PAD 4.0f      /* below the last line */
#define PAD 10.0f
#define HEAD_PX 84
#define TEXT_PX 72
/* a foe's window: its name, then the cells (one foe: upstream's 2 x 2, left to right and top to bottom; two foes: half a window each, so a list of four rows) */
#define FOE_GAP_Y 3.0f
#define FOE_GAP 4.0f
#define FOE_NAME_Y 3.0f
#define FOE_ROW_Y 17.0f
#define FOE_ROW_H 12.0f
#define FOE_PAD 4.0f
#define FOE_H_ONE (FOE_ROW_Y + 2 * FOE_ROW_H + FOE_PAD)
#define FOE_H_TWO (FOE_ROW_Y + 4 * FOE_ROW_H + FOE_PAD)
#define FIT_STEP 6
#define FIT_MIN_PX 48

/* a text drawn smaller, a step at a time, until it is no wider than max_w: the font's widths are not measured and a long move name would run into the next cell */
static void draw_fit(text_style st, float x, float y, const char* s, int font_px, float origin_x, float max_w) {
  text_opts o = text_defaults();
  o.origin_x = origin_x;
  o.font_px = font_px;
  while (o.font_px - FIT_STEP >= FIT_MIN_PX && text_width(st, s, &o) > max_w) o.font_px -= FIT_STEP;
  text_draw(st, x, y, s, &o);
}

void fp_foe_cells(const fp_foe* foe, char cells[FP_FOE_MOVES][FP_LINE_CHARS]) {
  for (int i = 0; i < FP_FOE_MOVES; i++) {
    if (foe && i < foe->n_moves && i < FP_FOE_MOVES) {
      const fp_foe_move* m = &foe->moves[i];
      snprintf(cells[i], FP_LINE_CHARS, "%s  %d/%d", i18n_move_name(m->move), m->pp > m->used ? m->pp - m->used : 0, m->pp);
    } else {
      snprintf(cells[i], FP_LINE_CHARS, "???");
    }
  }
}

/* the windows' heights for a state: the foes' (none, one foe's, or two foes' side by side) and how many lines the arena window can hold above them */
typedef struct {
  int n_foes;
  int rows;          /* the lines the arena window shows (1 .. cap) */
  float arena_h;
  float foe_y, foe_h;
} fp_layout;

static void fp_layout_of(const fp_state* st, const fp_view* v, fp_layout* l) {
  memset(l, 0, sizeof *l);
  for (int i = 0; i < FP_FOES; i++) l->n_foes += st->foes[i].present;
  l->foe_h = l->n_foes == 0 ? 0 : l->n_foes == 1 ? FOE_H_ONE : FOE_H_TWO;
  const float room = WIN_BOTTOM - WIN_Y - (l->foe_h > 0 ? FOE_GAP_Y + l->foe_h : 0) - LINE_Y - ARENA_PAD;
  const int cap = (int)(room / LINE_H);   /* 3 rows at the least (two foes), with these constants */
  int most = 1;
  for (int c = 0; c < FP_COLS; c++)
    if (v->n[c] > most) most = v->n[c];
  l->rows = most < cap ? most : cap;
  l->arena_h = LINE_Y + LINE_H * (float)l->rows + ARENA_PAD;
  l->foe_y = WIN_Y + l->arena_h + FOE_GAP_Y;
}

/* the foes whose window shows their halves: Pokemon.id by slot, so another Pokemon in the slot starts with its moves */
static uint32_t g_halves_id[FP_FOES];
static bool shows_halves(const fp_state* st, int i) { return st->foes[i].fusion_species > 0 && st->foes[i].id != 0 && g_halves_id[i] == st->foes[i].id; }

bool fp_touch(float x, float y) {
  const fp_state* st = fp_current();
  fp_view v;
  fp_build(st, &v);
  fp_layout l;
  fp_layout_of(st, &v, &l);
  if (y < l.foe_y || y >= l.foe_y + l.foe_h) return false;
  const float w = l.n_foes == 1 ? WIN_W : (WIN_W - FOE_GAP) / 2;
  for (int i = 0, k = 0; i < FP_FOES; i++) {
    if (!st->foes[i].present) continue;
    const float left = WIN_X + (float)k++ * (w + FOE_GAP);
    if (x < left || x >= left + w) continue;
    if (st->foes[i].fusion_species <= 0) return false;
    g_halves_id[i] = shows_halves(st, i) ? 0 : st->foes[i].id;
    return true;
  }
  return false;
}

static void draw_foes(const fp_layout* l) {
  const fp_state* st = fp_current();
  int shown[FP_FOES], n = 0;
  for (int i = 0; i < FP_FOES; i++)
    if (st->foes[i].present) shown[n++] = i;
  const float w = n == 1 ? WIN_W : (WIN_W - FOE_GAP) / 2;
  for (int k = 0; k < n; k++) {
    const fp_foe* foe = &st->foes[shown[k]];
    const float x = WIN_X + k * (w + FOE_GAP);
    ui_window(x, l->foe_y, w, l->foe_h, WIN_THIN);
    char name[FP_NAME_CHARS + 8];
    snprintf(name, sizeof name, "%s%s", foe->name, foe->fusion_species > 0 ? "  (tap)" : "");
    draw_fit(TS_BATTLE_INFO, x + w / 2, l->foe_y + FOE_NAME_Y, name, HEAD_PX, 0.5f, w - 2 * PAD);
    if (shows_halves(st, shown[k])) {
      char half[FP_LINE_CHARS];
      snprintf(half, sizeof half, "%s", i18n_species_name(foe->species));
      draw_fit(TS_BATTLE_INFO, x + w / 2, l->foe_y + FOE_ROW_Y, half, TEXT_PX, 0.5f, w - 4 * FOE_PAD);
      snprintf(half, sizeof half, "+ %s", i18n_species_name(foe->fusion_species));
      draw_fit(TS_BATTLE_INFO, x + w / 2, l->foe_y + FOE_ROW_Y + FOE_ROW_H, half, TEXT_PX, 0.5f, w - 4 * FOE_PAD);
      continue;
    }
    char cells[FP_FOE_MOVES][FP_LINE_CHARS];
    fp_foe_cells(foe, cells);
    for (int c = 0; c < FP_FOE_MOVES; c++) {
      if (n == 1)   /* upstream's 2 x 2, the centre of each quarter */
        draw_fit(TS_BATTLE_INFO, x + w / 4 + (w / 2) * (float)(c % 2), l->foe_y + FOE_ROW_Y + FOE_ROW_H * (float)(c / 2), cells[c], TEXT_PX, 0.5f, w / 2 - 4);
      else          /* half a window is too narrow for two cells a row at this size: four rows */
        draw_fit(TS_BATTLE_INFO, x + FOE_PAD * 2, l->foe_y + FOE_ROW_Y + FOE_ROW_H * (float)c, cells[c], TEXT_PX, 0.0f, w - 4 * FOE_PAD);
    }
  }
}

void fp_draw(void) {
  fp_view v;
  fp_build(fp_current(), &v);
  fp_layout l;
  fp_layout_of(fp_current(), &v, &l);
  ui_window(WIN_X, WIN_Y, WIN_W, l.arena_h, WIN_THIN);
  ui_window(WIN_X + WIN_W / 4, WIN_Y, WIN_W / 2, HEAD_H, WIN_XTHIN);
  char t[FP_LINE_CHARS];
  text_opts c = text_defaults();
  c.origin_x = 0.5f;
  c.font_px = HEAD_PX;
  i18n_t(t, sizeof t, "arenaFlyout:activeBattleEffects", NULL);
  text_draw(TS_BATTLE_INFO, WIN_X + WIN_W / 2, WIN_Y + 1, t, &c);
  /* the time-of-day widget (TimeOfDayWidget at the header's right edge, FLYOUT_WIDTH / 2 + the header's width / 2, and the header's middle), after the header's text as upstream adds it */
  tod_draw(WIN_X + WIN_W * 3 / 4, WIN_Y + HEAD_H / 2);
  /* the column headings: Player left, Field centred, Enemy right, in the colours of upstream's SUMMARY_BLUE / GREEN / RED */
  text_opts h = text_defaults();
  h.font_px = TEXT_PX;
  i18n_t(t, sizeof t, "arenaFlyout:player", NULL);
  text_draw(TS_SUMMARY_BLUE, WIN_X + PAD, WIN_Y + COL_Y, t, &h);
  h.origin_x = 0.5f;
  i18n_t(t, sizeof t, "arenaFlyout:field", NULL);
  text_draw(TS_SUMMARY_GREEN, WIN_X + WIN_W / 2, WIN_Y + COL_Y, t, &h);
  h.origin_x = 1.0f;
  i18n_t(t, sizeof t, "arenaFlyout:enemy", NULL);
  text_draw(TS_SUMMARY_RED, WIN_X + WIN_W - PAD, WIN_Y + COL_Y, t, &h);
  for (int col = 0; col < FP_COLS; col++) {
    text_opts o = text_defaults();
    o.font_px = TEXT_PX;
    o.origin_x = col == FP_COL_PLAYER ? 0.0f : col == FP_COL_FIELD ? 0.5f : 1.0f;
    const float x = col == FP_COL_PLAYER ? WIN_X + PAD : col == FP_COL_FIELD ? WIN_X + WIN_W / 2 : WIN_X + WIN_W - PAD;
    const float w = (WIN_W - 2 * PAD) / FP_COLS;   /* a third of the window: a longer name is drawn smaller */
    /* more lines than fit: the last row says how many are left out */
    const int shown = v.n[col] > l.rows ? l.rows - 1 : v.n[col];
    for (int i = 0; i < shown; i++) draw_fit(TS_BATTLE_INFO, x, WIN_Y + LINE_Y + i * LINE_H, v.line[col][i], TEXT_PX, o.origin_x, w);
    if (shown < v.n[col]) {
      snprintf(t, sizeof t, "+%d", v.n[col] - shown);
      text_draw(TS_BATTLE_INFO, x, WIN_Y + LINE_Y + (float)shown * LINE_H, t, &o);
    }
  }
  draw_foes(&l);
}

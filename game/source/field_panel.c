/* The Field view's panel: see field_panel.h. */
#include "field_panel.h"

#include <stdio.h>
#include <string.h>

#include "gm_enum_names.h"
#include "i18n.h"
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

/* the layout: the flyout's 170 x 51 window scaled up to the bottom screen's width (upstream's own text sizes: header 54, columns 54, lines 48 canvas px) */
#define WIN_X 6.0f
#define WIN_Y 40.0f
#define WIN_W 308.0f
#define WIN_H 148.0f
#define HEAD_H 14.0f
#define COL_Y 58.0f
#define LINE_Y 70.0f
#define LINE_H 11.0f
#define PAD 10.0f

void fp_draw(void) {
  fp_view v;
  fp_build(fp_current(), &v);
  ui_window(WIN_X, WIN_Y, WIN_W, WIN_H, WIN_THIN);
  ui_window(WIN_X + WIN_W / 4, WIN_Y, WIN_W / 2, HEAD_H, WIN_XTHIN);
  char t[FP_LINE_CHARS];
  text_opts c = text_defaults();
  c.origin_x = 0.5f;
  c.font_px = 54;
  i18n_t(t, sizeof t, "arenaFlyout:activeBattleEffects", NULL);
  text_draw(TS_BATTLE_INFO, WIN_X + WIN_W / 2, WIN_Y + 3, t, &c);
  /* the column headings: Player left, Field centred, Enemy right, in the colours of upstream's SUMMARY_BLUE / GREEN / RED */
  text_opts h = text_defaults();
  h.font_px = 54;
  i18n_t(t, sizeof t, "arenaFlyout:player", NULL);
  text_draw(TS_SUMMARY_BLUE, WIN_X + PAD, COL_Y, t, &h);
  h.origin_x = 0.5f;
  i18n_t(t, sizeof t, "arenaFlyout:field", NULL);
  text_draw(TS_SUMMARY_GREEN, WIN_X + WIN_W / 2, COL_Y, t, &h);
  h.origin_x = 1.0f;
  i18n_t(t, sizeof t, "arenaFlyout:enemy", NULL);
  text_draw(TS_SUMMARY_RED, WIN_X + WIN_W - PAD, COL_Y, t, &h);
  for (int col = 0; col < FP_COLS; col++) {
    text_opts o = text_defaults();
    o.font_px = 48;
    o.origin_x = col == FP_COL_PLAYER ? 0.0f : col == FP_COL_FIELD ? 0.5f : 1.0f;
    const float x = col == FP_COL_PLAYER ? WIN_X + PAD : col == FP_COL_FIELD ? WIN_X + WIN_W / 2 : WIN_X + WIN_W - PAD;
    for (int i = 0; i < v.n[col]; i++) text_draw(TS_BATTLE_INFO, x, LINE_Y + i * LINE_H, v.line[col][i], &o);
  }
}

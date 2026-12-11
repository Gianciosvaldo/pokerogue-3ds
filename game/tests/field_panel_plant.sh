#!/bin/sh
# The Field view's panel: show field_panel_test can fail. Each plant changes one line of a copy of source/field_panel.c or source/field_panel_state.c,
# rebuilds the test with it and runs it; every copy must fail (a non-zero exit: the test's own, or the sanitizers').
# Usage: tests/field_panel_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/field-panel-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
# plant NAME SED-EXPRESSION SOURCE-FILE MAKE-VARIABLE (FPN_SRC for field_panel.c, FPN_STATE for field_panel_state.c)
plant() {
  NAME=$1; EXPR=$2; F=$3; V=$4
  cp "$HERE/../source/$F" "$WORK/$F"
  sed -i "$EXPR" "$WORK/$F"
  n=$(diff "$HERE/../source/$F" "$WORK/$F" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" $V="$WORK/$F" FPN_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
P=field_panel.c; PV=FPN_SRC
plant weather-not-listed         's/  if (gm_enum_name(GM_E_WEATHER_TYPE, st->weather) \&\& st->weather) {/  if (0) {/' $P $PV
plant weather-unknown-listed     's/  if (gm_enum_name(GM_E_WEATHER_TYPE, st->weather) \&\& st->weather) {/  if (st->weather) {/' $P $PV
plant weather-names-from-tags    's/gm_enum_camel(GM_E_WEATHER_TYPE, st->weather, camel, sizeof camel);/gm_enum_camel(GM_E_ARENA_TAG_TYPE, st->weather, camel, sizeof camel);/' $P $PV
plant weather-duration-swapped   's/add_line(out, FP_COL_FIELD, name, st->weather_left, st->weather_max, 1);/add_line(out, FP_COL_FIELD, name, st->weather_max, st->weather_left, 1);/' $P $PV
plant weather-in-player-column   's/add_line(out, FP_COL_FIELD, name, st->weather_left, st->weather_max, 1);/add_line(out, FP_COL_PLAYER, name, st->weather_left, st->weather_max, 1);/' $P $PV
plant terrain-none-listed        's/  if (st->terrain > 0 \&\& st->terrain < 5) {/  if (st->terrain >= 0 \&\& st->terrain < 5) {/' $P $PV
plant terrain-last-missing       's/  if (st->terrain > 0 \&\& st->terrain < 5) {/  if (st->terrain > 0 \&\& st->terrain < 4) {/' $P $PV
plant terrain-past-end-listed    's/  if (st->terrain > 0 \&\& st->terrain < 5) {/  if (st->terrain > 0 \&\& st->terrain < 6) {/' $P $PV
plant terrain-first-missing      's/  if (st->terrain > 0 \&\& st->terrain < 5) {/  if (st->terrain > 1 \&\& st->terrain < 5) {/' $P $PV
plant terrain-duration-swapped   's/add_line(out, FP_COL_FIELD, name, st->terrain_left, st->terrain_max, 1);/add_line(out, FP_COL_FIELD, name, st->terrain_max, st->terrain_left, 1);/' $P $PV
plant terrain-key-misty-electric 's/static const char\* const TERRAIN_KEYS\[5\] = {NULL, "misty", "electric", "grassy", "psychic"};/static const char* const TERRAIN_KEYS[5] = {NULL, "electric", "misty", "grassy", "psychic"};/' $P $PV
plant terrain-key-psychic        's/static const char\* const TERRAIN_KEYS\[5\] = {NULL, "misty", "electric", "grassy", "psychic"};/static const char* const TERRAIN_KEYS[5] = {NULL, "misty", "electric", "grassy", "grassy"};/' $P $PV
plant duration-always-shown      's/  if (max > 0 \&\& len < FP_LINE_CHARS) /  if (len < FP_LINE_CHARS) /' $P $PV
plant duration-needs-two         's/  if (max > 0 \&\& len < FP_LINE_CHARS) /  if (max > 1 \&\& len < FP_LINE_CHARS) /' $P $PV
plant duration-one-space         's/"  (%d\/%d)"/" (%d\/%d)"/' $P $PV
plant duration-max-first         's/(size_t)(FP_LINE_CHARS - len), "  (%d\/%d)", left, max);/(size_t)(FP_LINE_CHARS - len), "  (%d\/%d)", max, left);/' $P $PV
plant layers-from-one            's/  if (layers >= 2 \&\& len < FP_LINE_CHARS)/  if (layers >= 1 \&\& len < FP_LINE_CHARS)/' $P $PV
plant layers-from-three          's/  if (layers >= 2 \&\& len < FP_LINE_CHARS)/  if (layers >= 3 \&\& len < FP_LINE_CHARS)/' $P $PV
plant layers-no-space            's/" (%d)", layers);/"(%d)", layers);/' $P $PV
plant line-cap-off-by-one        's/  if (v->n\[col\] >= FP_MAX_LINES) return;/  if (v->n[col] > FP_MAX_LINES) return;/' $P $PV
plant line-cap-early             's/  if (v->n\[col\] >= FP_MAX_LINES) return;/  if (v->n[col] >= FP_MAX_LINES - 1) return;/' $P $PV
plant locale-namespace           's/"arenaFlyout:%s"/"arenaFlyout.%s"/' $P $PV
plant tag-none-listed            's/    if (t->type == TAG_NONE || !gm_enum_name(GM_E_ARENA_TAG_TYPE, t->type)) continue;/    if (!gm_enum_name(GM_E_ARENA_TAG_TYPE, t->type)) continue;/' $P $PV
plant tag-unknown-listed         's/    if (t->type == TAG_NONE || !gm_enum_name(GM_E_ARENA_TAG_TYPE, t->type)) continue;/    if (t->type == TAG_NONE) continue;/' $P $PV
plant pending-heal-listed        's/    if (!strcmp(camel, "pendingHeal")) continue; /    if (0) continue; /' $P $PV
plant sort-unstable              's/    while (k > 0 \&\& st->tags\[order\[k - 1\]\].turns_left > t->turns_left) {/    while (k > 0 \&\& st->tags[order[k - 1]].turns_left >= t->turns_left) {/' $P $PV
plant sort-descending            's/    while (k > 0 \&\& st->tags\[order\[k - 1\]\].turns_left > t->turns_left) {/    while (k > 0 \&\& st->tags[order[k - 1]].turns_left < t->turns_left) {/' $P $PV
plant sort-none                  's/    while (k > 0 \&\& st->tags\[order\[k - 1\]\].turns_left > t->turns_left) {/    while (0 \&\& st->tags[order[k - 1]].turns_left > t->turns_left) {/' $P $PV
plant side-player-enemy-swapped  's/    const int col = t->side == SIDE_PLAYER ? FP_COL_PLAYER : t->side == SIDE_ENEMY ? FP_COL_ENEMY : FP_COL_FIELD;/    const int col = t->side == SIDE_PLAYER ? FP_COL_ENEMY : t->side == SIDE_ENEMY ? FP_COL_PLAYER : FP_COL_FIELD;/' $P $PV
plant side-both-to-player        's/ : FP_COL_FIELD;$/ : FP_COL_PLAYER;/' $P $PV
plant side-enemy-to-field        's/t->side == SIDE_ENEMY ? FP_COL_ENEMY : FP_COL_FIELD;/t->side == SIDE_ENEMY ? FP_COL_FIELD : FP_COL_FIELD;/' $P $PV
plant tag-duration-swapped       's/    add_line(out, col, name, t->turns_left, t->max_duration, t->layers);/    add_line(out, col, name, t->max_duration, t->turns_left, t->layers);/' $P $PV
plant tag-layers-ignored         's/    add_line(out, col, name, t->turns_left, t->max_duration, t->layers);/    add_line(out, col, name, t->turns_left, t->max_duration, 1);/' $P $PV
plant null-state-drawn           's/  if (!st) return;/  if (!st) st = \&(fp_state){.weather = 1, .weather_left = 1, .weather_max = 1};/' $P $PV
plant draw-reads-nothing         's/  fp_build(fp_current(), \&v);/  fp_build(NULL, \&v);/' $P $PV
plant win-x                      's/^#define WIN_X 6.0f/#define WIN_X 7.0f/' $P $PV
plant win-y                      's/^#define WIN_Y 40.0f/#define WIN_Y 41.0f/' $P $PV
plant win-w                      's/^#define WIN_W 308.0f/#define WIN_W 306.0f/' $P $PV
plant win-h                      's/^#define WIN_H 148.0f/#define WIN_H 140.0f/' $P $PV
plant head-h                     's/^#define HEAD_H 14.0f/#define HEAD_H 13.0f/' $P $PV
plant col-y                      's/^#define COL_Y 58.0f/#define COL_Y 57.0f/' $P $PV
plant line-y                     's/^#define LINE_Y 70.0f/#define LINE_Y 69.0f/' $P $PV
plant line-h                     's/^#define LINE_H 11.0f/#define LINE_H 10.0f/' $P $PV
plant pad                        's/^#define PAD 10.0f/#define PAD 12.0f/' $P $PV
plant window-body-variant        's/  ui_window(WIN_X, WIN_Y, WIN_W, WIN_H, WIN_THIN);/  ui_window(WIN_X, WIN_Y, WIN_W, WIN_H, WIN_NORMAL);/' $P $PV
plant window-header-variant      's/WIN_W \/ 2, HEAD_H, WIN_XTHIN);/WIN_W \/ 2, HEAD_H, WIN_THIN);/' $P $PV
plant window-header-x            's/  ui_window(WIN_X + WIN_W \/ 4, WIN_Y, WIN_W \/ 2, HEAD_H, WIN_XTHIN);/  ui_window(WIN_X + WIN_W \/ 3, WIN_Y, WIN_W \/ 2, HEAD_H, WIN_XTHIN);/' $P $PV
plant header-key                 's/"arenaFlyout:activeBattleEffects"/"arenaFlyout:field"/' $P $PV
plant header-origin              's/  c.origin_x = 0.5f;/  c.origin_x = 0.0f;/' $P $PV
plant header-font                's/  c.font_px = 54;/  c.font_px = 48;/' $P $PV
plant header-y                   's/  text_draw(TS_BATTLE_INFO, WIN_X + WIN_W \/ 2, WIN_Y + 3, t, \&c);/  text_draw(TS_BATTLE_INFO, WIN_X + WIN_W \/ 2, WIN_Y + 4, t, \&c);/' $P $PV
plant heading-font               's/  h.font_px = 54;/  h.font_px = 48;/' $P $PV
plant heading-player-colour      's/TS_SUMMARY_BLUE/TS_SUMMARY_RED/' $P $PV
plant heading-field-colour       's/TS_SUMMARY_GREEN/TS_SUMMARY_BLUE/' $P $PV
plant heading-enemy-colour       's/TS_SUMMARY_RED/TS_SUMMARY_GREEN/' $P $PV
plant heading-field-origin       's/^  h.origin_x = 0.5f;/  h.origin_x = 0.0f;/' $P $PV
plant heading-enemy-origin       's/^  h.origin_x = 1.0f;/  h.origin_x = 0.5f;/' $P $PV
plant heading-player-key         's/"arenaFlyout:player"/"arenaFlyout:enemy"/' $P $PV
plant heading-enemy-x            's/WIN_X + WIN_W - PAD, COL_Y, t, \&h);/WIN_X + WIN_W - PAD - 1, COL_Y, t, \&h);/' $P $PV
plant heading-field-x            's/  text_draw(TS_SUMMARY_GREEN, WIN_X + WIN_W \/ 2, COL_Y, t, \&h);/  text_draw(TS_SUMMARY_GREEN, WIN_X + WIN_W \/ 2 + 1, COL_Y, t, \&h);/' $P $PV
plant line-font                  's/    o.font_px = 48;/    o.font_px = 54;/' $P $PV
plant line-origins               's/    o.origin_x = col == FP_COL_PLAYER ? 0.0f : col == FP_COL_FIELD ? 0.5f : 1.0f;/    o.origin_x = col == FP_COL_PLAYER ? 0.0f : col == FP_COL_FIELD ? 1.0f : 0.5f;/' $P $PV
plant line-x-field               's/col == FP_COL_FIELD ? WIN_X + WIN_W \/ 2 : WIN_X + WIN_W - PAD;/col == FP_COL_FIELD ? WIN_X + WIN_W \/ 2 + 2 : WIN_X + WIN_W - PAD;/' $P $PV
plant line-x-enemy               's/col == FP_COL_FIELD ? WIN_X + WIN_W \/ 2 : WIN_X + WIN_W - PAD;/col == FP_COL_FIELD ? WIN_X + WIN_W \/ 2 : WIN_X + WIN_W - PAD - 2;/' $P $PV
plant line-style                 's/text_draw(TS_BATTLE_INFO, x, LINE_Y + i \* LINE_H/text_draw(TS_MESSAGE, x, LINE_Y + i * LINE_H/' $P $PV
plant line-rows-from-one         's/    for (int i = 0; i < v.n\[col\]; i++) text_draw/    for (int i = 1; i < v.n[col]; i++) text_draw/' $P $PV
plant line-rows-one-short        's/    for (int i = 0; i < v.n\[col\]; i++) text_draw/    for (int i = 0; i < v.n[col] - 1; i++) text_draw/' $P $PV
S=field_panel_state.c; SV=FPN_STATE
plant state-null-battle          's/  if (!bt) return;/  ;/' $S $SV
plant state-weather              's/  out->weather = bt->weather;/  out->weather = bt->terrain;/' $S $SV
plant state-weather-left         's/  out->weather_left = bt->weather_turns_left;/  out->weather_left = bt->weather_max_duration;/' $S $SV
plant state-weather-max          's/  out->weather_max = bt->weather_max_duration;/  out->weather_max = bt->weather_turns_left;/' $S $SV
plant state-terrain              's/  out->terrain = bt->terrain;/  out->terrain = bt->weather;/' $S $SV
plant state-terrain-left         's/  out->terrain_left = bt->terrain_turns_left;/  out->terrain_left = bt->terrain_max_duration;/' $S $SV
plant state-terrain-max          's/  out->terrain_max = bt->terrain_max_duration;/  out->terrain_max = bt->terrain_turns_left;/' $S $SV
plant state-tags-last-dropped    's/  for (int i = 0; i < bt->n_arena_tags \&\& i < PR_MAX_ARENA_TAGS; i++) {/  for (int i = 0; i < bt->n_arena_tags - 1 \&\& i < PR_MAX_ARENA_TAGS; i++) {/' $S $SV
plant state-tag-type             's/    o->type = t->type;/    o->type = t->side;/' $S $SV
plant state-tag-side             's/    o->side = t->side;/    o->side = t->type;/' $S $SV
plant state-tag-turns            's/    o->turns_left = t->turn_count;/    o->turns_left = t->max_duration;/' $S $SV
plant state-tag-max              's/    o->max_duration = t->max_duration;/    o->max_duration = t->turn_count;/' $S $SV
plant state-tag-layers           's/    o->layers = t->layers;/    o->layers = 1;/' $S $SV
plant set-state-null-keeps       's/  else memset(\&g_state, 0, sizeof g_state);/  else ;/' $S $SV
plant set-state-ignored          's/  if (st) g_state = \*st;/  if (st) ;/' $S $SV
plant snapshot-null-battle       's/void fp_snapshot(const pr_battle\* bt) { fp_state_of(bt, \&g_state); }/void fp_snapshot(const pr_battle* bt) { fp_state_of(NULL, \&g_state); }/' $S $SV
plant current-is-null            's/const fp_state\* fp_current(void) { return \&g_state; }/const fp_state* fp_current(void) { return NULL; }/' $S $SV
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

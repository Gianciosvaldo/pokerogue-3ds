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
plant win-h                      's/^#define WIN_H 90.0f/#define WIN_H 89.0f/' $P $PV
plant head-h                     's/^#define HEAD_H 14.0f/#define HEAD_H 13.0f/' $P $PV
plant col-y                      's/^#define COL_Y 57.0f/#define COL_Y 56.0f/' $P $PV
plant line-y                     's/^#define LINE_Y 68.0f/#define LINE_Y 67.0f/' $P $PV
plant line-h                     's/^#define LINE_H 10.0f/#define LINE_H 11.0f/' $P $PV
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
plant cells-left-unclamped       's/m->pp > m->used ? m->pp - m->used : 0, m->pp);/m->pp - m->used, m->pp);/' $P $PV
plant cells-used-for-left        's/m->pp > m->used ? m->pp - m->used : 0, m->pp);/m->used, m->pp);/' $P $PV
plant cells-pp-swapped           's/m->pp > m->used ? m->pp - m->used : 0, m->pp);/m->pp, m->pp > m->used ? m->pp - m->used : 0);/' $P $PV
plant cells-one-space            's/"%s  %d\/%d"/"%s %d\/%d"/' $P $PV
plant cells-placeholder          's/snprintf(cells\[i\], FP_LINE_CHARS, "???");/snprintf(cells[i], FP_LINE_CHARS, "...");/' $P $PV
plant cells-one-too-many         's/    if (foe \&\& i < foe->n_moves \&\& i < FP_FOE_MOVES) {/    if (foe \&\& i <= foe->n_moves \&\& i < FP_FOE_MOVES) {/' $P $PV
plant cells-null-foe             's/    if (foe \&\& i < foe->n_moves/    if (i < foe->n_moves/' $P $PV
plant cells-move-name            's/i18n_move_name(m->move)/i18n_move_name(m->used)/' $P $PV
plant foes-none-first            's/    if (st->foes\[i\].present) shown\[n++\] = i;/    if (!st->foes[i].present) shown[n++] = i;/' $P $PV
plant foes-width-one             's/  const float w = n == 1 ? WIN_W : (WIN_W - FOE_GAP) \/ 2;/  const float w = n == 1 ? WIN_W \/ 2 : (WIN_W - FOE_GAP) \/ 2;/' $P $PV
plant foes-width-two             's/  const float w = n == 1 ? WIN_W : (WIN_W - FOE_GAP) \/ 2;/  const float w = n == 1 ? WIN_W : WIN_W \/ 2;/' $P $PV
plant foes-x-step                's/    const float x = WIN_X + k \* (w + FOE_GAP);/    const float x = WIN_X + k * w;/' $P $PV
plant foes-window-variant        's/    ui_window(x, FOE_Y, w, FOE_H, WIN_THIN);/    ui_window(x, FOE_Y, w, FOE_H, WIN_NORMAL);/' $P $PV
plant foes-name-style            's/    draw_fit(TS_BATTLE_INFO, x + w \/ 2, FOE_Y + FOE_NAME_Y, foe->name, 54, 0.5f, w - 2 \* PAD);/    draw_fit(TS_MESSAGE, x + w \/ 2, FOE_Y + FOE_NAME_Y, foe->name, 54, 0.5f, w - 2 * PAD);/' $P $PV
plant foes-name-font             's/foe->name, 54, 0.5f, w - 2 \* PAD);/foe->name, 48, 0.5f, w - 2 * PAD);/' $P $PV
plant foes-name-origin           's/foe->name, 54, 0.5f, w - 2 \* PAD);/foe->name, 54, 0.0f, w - 2 * PAD);/' $P $PV
plant foes-name-pad              's/foe->name, 54, 0.5f, w - 2 \* PAD);/foe->name, 54, 0.5f, w - PAD);/' $P $PV
plant foes-name-unfitted         's/foe->name, 54, 0.5f, w - 2 \* PAD);/foe->name, 54, 0.5f, 100000.0f);/' $P $PV
plant foes-name-centre           's/draw_fit(TS_BATTLE_INFO, x + w \/ 2, FOE_Y + FOE_NAME_Y/draw_fit(TS_BATTLE_INFO, x + w \/ 3, FOE_Y + FOE_NAME_Y/' $P $PV
plant foes-cell-font             's/cells\[c\], 48, 0.5f, w \/ 2 - 4);/cells[c], 54, 0.5f, w \/ 2 - 4);/' $P $PV
plant foes-cell-origin           's/cells\[c\], 48, 0.5f, w \/ 2 - 4);/cells[c], 48, 0.0f, w \/ 2 - 4);/' $P $PV
plant foes-cell-width            's/cells\[c\], 48, 0.5f, w \/ 2 - 4);/cells[c], 48, 0.5f, w);/' $P $PV
plant foes-cell-pad              's/cells\[c\], 48, 0.5f, w \/ 2 - 4);/cells[c], 48, 0.5f, w \/ 2 - 3);/' $P $PV
plant foes-cell-column           's/x + w \/ 4 + (w \/ 2) \* (float)(c % 2)/x + w \/ 4 + (w \/ 2) * (float)(c \/ 2)/' $P $PV
plant foes-cell-column-origin    's/x + w \/ 4 + (w \/ 2) \* (float)(c % 2)/x + (w \/ 2) * (float)(c % 2)/' $P $PV
plant foes-cell-row              's/FOE_ROW_H \* (float)(c \/ 2)/FOE_ROW_H * (float)(c % 2)/' $P $PV
plant foes-cell-style            's/      draw_fit(TS_BATTLE_INFO, x + w \/ 4/      draw_fit(TS_MESSAGE, x + w \/ 4/' $P $PV
plant foe-y                      's/^#define FOE_Y 133.0f/#define FOE_Y 134.0f/' $P $PV
plant foe-h                      's/^#define FOE_H 55.0f/#define FOE_H 54.0f/' $P $PV
plant foe-gap                    's/^#define FOE_GAP 4.0f/#define FOE_GAP 3.0f/' $P $PV
plant foe-name-y                 's/^#define FOE_NAME_Y 3.0f/#define FOE_NAME_Y 4.0f/' $P $PV
plant foe-grid-y                 's/^#define FOE_GRID_Y 16.0f/#define FOE_GRID_Y 17.0f/' $P $PV
plant foe-row-h                  's/^#define FOE_ROW_H 18.0f/#define FOE_ROW_H 17.0f/' $P $PV
plant foe-cell-y                 's/^#define FOE_CELL_Y 5.0f/#define FOE_CELL_Y 6.0f/' $P $PV
plant fit-step-small             's/^#define FIT_STEP 6/#define FIT_STEP 4/' $P $PV
plant fit-step-big               's/^#define FIT_STEP 6/#define FIT_STEP 9/' $P $PV
plant fit-floor-low              's/^#define FIT_MIN_PX 36/#define FIT_MIN_PX 30/' $P $PV
plant fit-floor-high             's/^#define FIT_MIN_PX 36/#define FIT_MIN_PX 42/' $P $PV
plant fit-floor-off-by-one       's/  while (o.font_px - FIT_STEP >= FIT_MIN_PX \&\&/  while (o.font_px - FIT_STEP > FIT_MIN_PX \&\&/' $P $PV
plant fit-equal-shrinks          's/text_width(st, s, \&o) > max_w) o.font_px -= FIT_STEP;/text_width(st, s, \&o) >= max_w) o.font_px -= FIT_STEP;/' $P $PV
plant fit-never                  's/text_width(st, s, \&o) > max_w) o.font_px -= FIT_STEP;/text_width(st, s, \&o) > 100000.0f) o.font_px -= FIT_STEP;/' $P $PV
plant fit-ignores-font           's/^  o.font_px = font_px;/  o.font_px = 48;/' $P $PV
plant fit-ignores-origin         's/^  o.origin_x = origin_x;/  o.origin_x = 0;/' $P $PV
plant foes-not-drawn             's/^  draw_foes();/  ;/' $P $PV
S=field_panel_state.c; SV=FPN_STATE
plant state-null-battle          '/memset(out, 0, sizeof \*out);/{n;s/  if (!bt) return;/  ;/}' $S $SV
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
plant snapshot-null-battle       's/^  fp_state_of(bt, \&g_state);/  fp_state_of(NULL, \&g_state);/' $S $SV
plant current-is-null            's/const fp_state\* fp_current(void) { return \&g_state; }/const fp_state* fp_current(void) { return NULL; }/' $S $SV
plant snapshot-no-battle-reads   '/fp_state_of(bt, &g_state);/{n;s/  if (!bt) return;/  ;/}' $S $SV
plant snapshot-foe-slot-2        's/  read_foe(bt->field\[2\], name2, \&g_state.foes\[0\]);/  read_foe(bt->field[3], name2, \&g_state.foes[0]);/' $S $SV
plant snapshot-foe-slot-3        's/  read_foe(bt->field\[3\], name3, \&g_state.foes\[1\]);/  read_foe(bt->field[2], name3, \&g_state.foes[1]);/' $S $SV
plant snapshot-foe-into-0        's/  read_foe(bt->field\[3\], name3, \&g_state.foes\[1\]);/  read_foe(bt->field[3], name3, \&g_state.foes[0]);/' $S $SV
plant snapshot-names-swapped     's/  read_foe(bt->field\[2\], name2, \&g_state.foes\[0\]);/  read_foe(bt->field[2], name3, \&g_state.foes[0]);/' $S $SV
plant new-battle-keeps           's/void fp_new_battle(void) { g_n_track = 0; }/void fp_new_battle(void) { ; }/' $S $SV
plant track-max-small            's/^#define TRACK_MAX 16/#define TRACK_MAX 15/' $S $SV
plant track-max-big              's/^#define TRACK_MAX 16/#define TRACK_MAX 17/' $S $SV
plant track-full-early           's/  if (g_n_track == TRACK_MAX) {/  if (g_n_track == TRACK_MAX - 1) {/' $S $SV
plant track-never-found          's/    if (g_track\[i\].id == id) return \&g_track\[i\];/    if (0) return \&g_track[i];/' $S $SV
plant track-one-for-all          's/    if (g_track\[i\].id == id) return \&g_track\[i\];/    return \&g_track[i];/' $S $SV
plant track-id-zero              's/  t->id = id;/  t->id = 0;/' $S $SV
plant foe-fainted-shown          's/  if (!p || !p->on_field || p->hp <= 0) return;/  if (!p || !p->on_field) return;/' $S $SV
plant foe-hp-zero-shown          's/  if (!p || !p->on_field || p->hp <= 0) return;/  if (!p || !p->on_field || p->hp < 0) return;/' $S $SV
plant foe-off-field-shown        's/  if (!p || !p->on_field || p->hp <= 0) return;/  if (!p || p->hp <= 0) return;/' $S $SV
plant foe-null-read              's/  if (!p || !p->on_field || p->hp <= 0) return;/  if (!p->on_field || p->hp <= 0) return;/' $S $SV
plant foe-never-present          's/  out->present = true;/  out->present = false;/' $S $SV
plant foe-id-zero                's/  out->id = p->id;/  out->id = 0;/' $S $SV
plant foe-name-null              's/"%s", name ? name : "");/"%s", name);/' $S $SV
plant foe-name-short             's/  snprintf(out->name, sizeof out->name, /  snprintf(out->name, sizeof out->name - 1, /' $S $SV
plant foe-moves-transform        's/  const uint16_t\* moves = PR_MOVES(p);/  const uint16_t* moves = p->moves;/' $S $SV
plant foe-pp-transform           's/  const uint8_t\* used = PR_PP_USED(p);/  const uint8_t* used = p->pp_used;/' $S $SV
plant foe-all-four-moves         's/  const int n = PR_N_MOVES(p) < 4 ? PR_N_MOVES(p) : 4;/  const int n = 4;/' $S $SV
plant foe-permanent-count        's/  const int n = PR_N_MOVES(p) < 4 ? PR_N_MOVES(p) : 4;/  const int n = p->n_moves < 4 ? p->n_moves : 4;/' $S $SV
plant move-zero-listed           's/    if (moves\[i\] == 0 || moves\[i\] >= PR_MOVE_COUNT) continue;/    if (moves[i] >= PR_MOVE_COUNT) continue;/' $S $SV
plant move-past-table-listed     's/    if (moves\[i\] == 0 || moves\[i\] >= PR_MOVE_COUNT) continue;/    if (moves[i] == 0 || moves[i] > PR_MOVE_COUNT) continue;/' $S $SV
plant move-last-in-table-skipped 's/    if (moves\[i\] == 0 || moves\[i\] >= PR_MOVE_COUNT) continue;/    if (moves[i] == 0 || moves[i] >= PR_MOVE_COUNT - 1) continue;/' $S $SV
plant seen-needs-two             's/    else if (used\[i\] > 0 \&\& t->n < FP_FOE_MOVES) {/    else if (used[i] > 1 \&\& t->n < FP_FOE_MOVES) {/' $S $SV
plant seen-at-zero               's/    else if (used\[i\] > 0 \&\& t->n < FP_FOE_MOVES) {/    else if (used[i] >= 0 \&\& t->n < FP_FOE_MOVES) {/' $S $SV
plant seen-cap-five              's/    else if (used\[i\] > 0 \&\& t->n < FP_FOE_MOVES) {/    else if (used[i] > 0 \&\& t->n <= FP_FOE_MOVES) {/' $S $SV
plant seen-cap-three             's/    else if (used\[i\] > 0 \&\& t->n < FP_FOE_MOVES) {/    else if (used[i] > 0 \&\& t->n < FP_FOE_MOVES - 1) {/' $S $SV
plant seen-used-stale            's/    if (k < t->n) t->m\[k\].used = used\[i\];/    if (k < t->n) ;/' $S $SV
plant seen-used-only-up          's/    if (k < t->n) t->m\[k\].used = used\[i\];/    if (k < t->n \&\& used[i] > t->m[k].used) t->m[k].used = used[i];/' $S $SV
plant seen-new-used-zero         's/      t->m\[t->n\].used = used\[i\];/      t->m[t->n].used = 0;/' $S $SV
plant seen-new-move-wrong        's/      t->m\[t->n\].move = moves\[i\];/      t->m[t->n].move = moves[0];/' $S $SV
plant seen-lookup-none           's/    while (k < t->n \&\& t->m\[k\].move != moves\[i\]) k++;/    while (0) k++;/' $S $SV
plant seen-count-kept-off        's/^  out->n_moves = t->n;/  out->n_moves = t->n > 0 ? t->n - 1 : 0;/' $S $SV
plant out-pp-wrong-field         's/(uint8_t)pr_moves\[t->m\[k\].move\].pp};/(uint8_t)pr_moves[t->m[k].move].accuracy};/' $S $SV
plant out-used-zero              's/out->moves\[k\] = (fp_foe_move){t->m\[k\].move, t->m\[k\].used,/out->moves[k] = (fp_foe_move){t->m[k].move, 0,/' $S $SV
plant out-loop-short             's/  for (int k = 0; k < t->n; k++) {/  for (int k = 0; k < t->n - 1; k++) {/' $S $SV
# the time-of-day widget on the header
plant tod-never                  '/^  tod_draw(WIN_X + WIN_W \* 3 \/ 4, WIN_Y + HEAD_H \/ 2);/s/.*/  ;/' $P $PV
plant tod-x-middle               's/^  tod_draw(WIN_X + WIN_W \* 3 \/ 4, /  tod_draw(WIN_X + WIN_W \/ 2, /' $P $PV
plant tod-x-left-edge            's/^  tod_draw(WIN_X + WIN_W \* 3 \/ 4, /  tod_draw(WIN_X + WIN_W \/ 4, /' $P $PV
plant tod-y-top                  's/^  tod_draw(WIN_X + WIN_W \* 3 \/ 4, WIN_Y + HEAD_H \/ 2);/  tod_draw(WIN_X + WIN_W * 3 \/ 4, WIN_Y);/' $P $PV
plant tod-y-bottom               's/^  tod_draw(WIN_X + WIN_W \* 3 \/ 4, WIN_Y + HEAD_H \/ 2);/  tod_draw(WIN_X + WIN_W * 3 \/ 4, WIN_Y + HEAD_H);/' $P $PV
plant tod-before-the-windows     '/^  tod_draw(WIN_X + WIN_W \* 3 \/ 4, WIN_Y + HEAD_H \/ 2);/d
/^  ui_window(WIN_X, WIN_Y, WIN_W, WIN_H, WIN_THIN);/i\  tod_draw(WIN_X + WIN_W * 3 / 4, WIN_Y + HEAD_H / 2);' $P $PV
plant tod-after-the-headings     '/^  tod_draw(WIN_X + WIN_W \* 3 \/ 4, WIN_Y + HEAD_H \/ 2);/d
/^  text_draw(TS_SUMMARY_BLUE, WIN_X + PAD, COL_Y, t, &h);/a\  tod_draw(WIN_X + WIN_W * 3 / 4, WIN_Y + HEAD_H / 2);' $P $PV
plant tod-twice                  's/^  tod_draw(WIN_X + WIN_W \* 3 \/ 4, WIN_Y + HEAD_H \/ 2);/  tod_draw(WIN_X + WIN_W * 3 \/ 4, WIN_Y + HEAD_H \/ 2); tod_draw(WIN_X + WIN_W * 3 \/ 4, WIN_Y + HEAD_H \/ 2);/' $P $PV
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

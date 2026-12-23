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
plant win-x                      's|^#define WIN_X 6.0f|#define WIN_X 7.0f|' $P $PV
plant win-y                      's|^#define WIN_Y 40.0f|#define WIN_Y 41.0f|' $P $PV
plant win-w                      's|^#define WIN_W 308.0f|#define WIN_W 306.0f|' $P $PV
plant win-bottom-low             's|^#define WIN_BOTTOM 188.0f|#define WIN_BOTTOM 176.0f|' $P $PV
plant win-bottom-high            's|^#define WIN_BOTTOM 188.0f|#define WIN_BOTTOM 200.0f|' $P $PV
plant head-h                     's|^#define HEAD_H 16.0f|#define HEAD_H 15.0f|' $P $PV
plant col-y                      's|^#define COL_Y 19.0f|#define COL_Y 18.0f|' $P $PV
plant line-y                     's|^#define LINE_Y 33.0f|#define LINE_Y 32.0f|' $P $PV
plant line-h-more                's|^#define LINE_H 12.0f|#define LINE_H 13.0f|' $P $PV
plant line-h-less                's|^#define LINE_H 12.0f|#define LINE_H 11.0f|' $P $PV
plant arena-pad                  's|^#define ARENA_PAD 4.0f|#define ARENA_PAD 5.0f|' $P $PV
plant pad                        's|^#define PAD 10.0f|#define PAD 12.0f|' $P $PV
plant head-px                    's|^#define HEAD_PX 84|#define HEAD_PX 78|' $P $PV
plant text-px                    's|^#define TEXT_PX 72|#define TEXT_PX 66|' $P $PV
plant foe-gap-y                  's|^#define FOE_GAP_Y 3.0f|#define FOE_GAP_Y 4.0f|' $P $PV
plant foe-gap                    's|^#define FOE_GAP 4.0f|#define FOE_GAP 3.0f|' $P $PV
plant foe-name-y                 's|^#define FOE_NAME_Y 3.0f|#define FOE_NAME_Y 4.0f|' $P $PV
plant foe-row-y                  's|^#define FOE_ROW_Y 17.0f|#define FOE_ROW_Y 18.0f|' $P $PV
plant foe-row-h                  's|^#define FOE_ROW_H 12.0f|#define FOE_ROW_H 11.0f|' $P $PV
plant foe-pad                    's|^#define FOE_PAD 4.0f|#define FOE_PAD 3.0f|' $P $PV
plant foe-h-one-rows             's|^#define FOE_H_ONE (FOE_ROW_Y + 2 \* FOE_ROW_H + FOE_PAD)|#define FOE_H_ONE (FOE_ROW_Y + 3 * FOE_ROW_H + FOE_PAD)|' $P $PV
plant foe-h-two-rows             's|^#define FOE_H_TWO (FOE_ROW_Y + 4 \* FOE_ROW_H + FOE_PAD)|#define FOE_H_TWO (FOE_ROW_Y + 3 * FOE_ROW_H + FOE_PAD)|' $P $PV
plant fit-step-small             's|^#define FIT_STEP 6|#define FIT_STEP 4|' $P $PV
plant fit-step-big               's|^#define FIT_STEP 6|#define FIT_STEP 9|' $P $PV
plant fit-floor-low              's|^#define FIT_MIN_PX 48|#define FIT_MIN_PX 42|' $P $PV
plant fit-floor-high             's|^#define FIT_MIN_PX 48|#define FIT_MIN_PX 54|' $P $PV
plant fit-floor-off-by-one       's|  while (o.font_px - FIT_STEP >= FIT_MIN_PX \&\&|  while (o.font_px - FIT_STEP > FIT_MIN_PX \&\&|' $P $PV
plant fit-equal-shrinks          's|text_width(st, s, \&o) > max_w) o.font_px -= FIT_STEP;|text_width(st, s, \&o) >= max_w) o.font_px -= FIT_STEP;|' $P $PV
plant fit-never                  's|text_width(st, s, \&o) > max_w) o.font_px -= FIT_STEP;|text_width(st, s, \&o) > 100000.0f) o.font_px -= FIT_STEP;|' $P $PV
plant fit-ignores-font           's|^  o.font_px = font_px;|  o.font_px = 72;|' $P $PV
plant fit-ignores-origin         's|^  o.origin_x = origin_x;|  o.origin_x = 0;|' $P $PV
plant layout-no-foes-counted     's|  for (int i = 0; i < FP_FOES; i++) l->n_foes += st->foes\[i\].present;|  for (int i = 1; i < FP_FOES; i++) l->n_foes += st->foes[i].present;|' $P $PV
plant layout-foe-h-swapped       's|  l->foe_h = l->n_foes == 0 ? 0 : l->n_foes == 1 ? FOE_H_ONE : FOE_H_TWO;|  l->foe_h = l->n_foes == 0 ? 0 : l->n_foes == 1 ? FOE_H_TWO : FOE_H_ONE;|' $P $PV
plant layout-no-foe-room         's|  const float room = WIN_BOTTOM - WIN_Y - (l->foe_h > 0 ? FOE_GAP_Y + l->foe_h : 0) - LINE_Y - ARENA_PAD;|  const float room = WIN_BOTTOM - WIN_Y - LINE_Y - ARENA_PAD;|' $P $PV
plant layout-room-ignores-line-y 's|  const float room = WIN_BOTTOM - WIN_Y - (l->foe_h > 0 ? FOE_GAP_Y + l->foe_h : 0) - LINE_Y - ARENA_PAD;|  const float room = WIN_BOTTOM - WIN_Y - (l->foe_h > 0 ? FOE_GAP_Y + l->foe_h : 0) - ARENA_PAD;|' $P $PV
plant layout-cap-rounds-up       's|  const int cap = (int)(room / LINE_H);|  const int cap = (int)(room / LINE_H + 0.99f);|' $P $PV
plant layout-most-from-zero      's|  int most = 1;|  int most = 0;|' $P $PV
plant layout-rows-uncapped       's|  l->rows = most < cap ? most : cap;|  l->rows = most;|' $P $PV
plant layout-rows-always-cap     's|  l->rows = most < cap ? most : cap;|  l->rows = cap;|' $P $PV
plant layout-arena-h             's|  l->arena_h = LINE_Y + LINE_H \* (float)l->rows + ARENA_PAD;|  l->arena_h = LINE_Y + LINE_H * (float)(l->rows + 1) + ARENA_PAD;|' $P $PV
plant layout-foe-y               's|  l->foe_y = WIN_Y + l->arena_h + FOE_GAP_Y;|  l->foe_y = WIN_Y + l->arena_h;|' $P $PV
plant window-body-variant        's|  ui_window(WIN_X, WIN_Y, WIN_W, l.arena_h, WIN_THIN);|  ui_window(WIN_X, WIN_Y, WIN_W, l.arena_h, WIN_NORMAL);|' $P $PV
plant window-body-height         's|  ui_window(WIN_X, WIN_Y, WIN_W, l.arena_h, WIN_THIN);|  ui_window(WIN_X, WIN_Y, WIN_W, l.arena_h + 1, WIN_THIN);|' $P $PV
plant window-header-variant      's|WIN_W / 2, HEAD_H, WIN_XTHIN);|WIN_W / 2, HEAD_H, WIN_THIN);|' $P $PV
plant window-header-x            's|  ui_window(WIN_X + WIN_W / 4, WIN_Y, WIN_W / 2, HEAD_H, WIN_XTHIN);|  ui_window(WIN_X + WIN_W / 3, WIN_Y, WIN_W / 2, HEAD_H, WIN_XTHIN);|' $P $PV
plant window-header-w            's|  ui_window(WIN_X + WIN_W / 4, WIN_Y, WIN_W / 2, HEAD_H, WIN_XTHIN);|  ui_window(WIN_X + WIN_W / 4, WIN_Y, WIN_W / 3, HEAD_H, WIN_XTHIN);|' $P $PV
plant header-key                 's|"arenaFlyout:activeBattleEffects"|"arenaFlyout:field"|' $P $PV
plant header-origin              's|  c.origin_x = 0.5f;|  c.origin_x = 0.0f;|' $P $PV
plant header-font                's|  c.font_px = HEAD_PX;|  c.font_px = TEXT_PX;|' $P $PV
plant header-y                   's|WIN_Y + 1, t, \&c);|WIN_Y + 2, t, \&c);|' $P $PV
plant header-style               's|  text_draw(TS_BATTLE_INFO, WIN_X + WIN_W / 2, WIN_Y + 1, t, \&c);|  text_draw(TS_MESSAGE, WIN_X + WIN_W / 2, WIN_Y + 1, t, \&c);|' $P $PV
plant heading-font               's|  h.font_px = TEXT_PX;|  h.font_px = HEAD_PX;|' $P $PV
plant heading-player-colour      's|TS_SUMMARY_BLUE|TS_SUMMARY_RED|' $P $PV
plant heading-field-colour       's|TS_SUMMARY_GREEN|TS_SUMMARY_BLUE|' $P $PV
plant heading-enemy-colour       's|TS_SUMMARY_RED|TS_SUMMARY_GREEN|' $P $PV
plant heading-field-origin       's|^  h.origin_x = 0.5f;|  h.origin_x = 0.0f;|' $P $PV
plant heading-enemy-origin       's|^  h.origin_x = 1.0f;|  h.origin_x = 0.5f;|' $P $PV
plant heading-player-key         's|"arenaFlyout:player"|"arenaFlyout:enemy"|' $P $PV
plant heading-player-x           's|text_draw(TS_SUMMARY_BLUE, WIN_X + PAD, WIN_Y + COL_Y, t, \&h);|text_draw(TS_SUMMARY_BLUE, WIN_X + PAD + 1, WIN_Y + COL_Y, t, \&h);|' $P $PV
plant heading-enemy-x            's|WIN_X + WIN_W - PAD, WIN_Y + COL_Y, t, \&h);|WIN_X + WIN_W - PAD - 1, WIN_Y + COL_Y, t, \&h);|' $P $PV
plant heading-field-x            's|  text_draw(TS_SUMMARY_GREEN, WIN_X + WIN_W / 2, WIN_Y + COL_Y, t, \&h);|  text_draw(TS_SUMMARY_GREEN, WIN_X + WIN_W / 2 + 1, WIN_Y + COL_Y, t, \&h);|' $P $PV
plant heading-field-y            's|  text_draw(TS_SUMMARY_GREEN, WIN_X + WIN_W / 2, WIN_Y + COL_Y, t, \&h);|  text_draw(TS_SUMMARY_GREEN, WIN_X + WIN_W / 2, WIN_Y + COL_Y + 1, t, \&h);|' $P $PV
plant more-font                  's|^    o.font_px = TEXT_PX;|    o.font_px = HEAD_PX;|' $P $PV
plant line-origins               's|    o.origin_x = col == FP_COL_PLAYER ? 0.0f : col == FP_COL_FIELD ? 0.5f : 1.0f;|    o.origin_x = col == FP_COL_PLAYER ? 0.0f : col == FP_COL_FIELD ? 1.0f : 0.5f;|' $P $PV
plant line-x-field               's|col == FP_COL_FIELD ? WIN_X + WIN_W / 2 : WIN_X + WIN_W - PAD;|col == FP_COL_FIELD ? WIN_X + WIN_W / 2 + 2 : WIN_X + WIN_W - PAD;|' $P $PV
plant line-x-enemy               's|col == FP_COL_FIELD ? WIN_X + WIN_W / 2 : WIN_X + WIN_W - PAD;|col == FP_COL_FIELD ? WIN_X + WIN_W / 2 : WIN_X + WIN_W - PAD - 2;|' $P $PV
plant line-x-player              's|const float x = col == FP_COL_PLAYER ? WIN_X + PAD :|const float x = col == FP_COL_PLAYER ? WIN_X + PAD + 2 :|' $P $PV
plant line-width                 's|  const float w = (WIN_W - 2 \* PAD) / FP_COLS; |  const float w = WIN_W / FP_COLS; |' $P $PV
plant line-style                 's|    for (int i = 0; i < shown; i++) draw_fit(TS_BATTLE_INFO,|    for (int i = 0; i < shown; i++) draw_fit(TS_MESSAGE,|' $P $PV
plant line-font                  's|v.line\[col\]\[i\], TEXT_PX, o.origin_x, w);|v.line[col][i], HEAD_PX, o.origin_x, w);|' $P $PV
plant line-origin-ignored        's|v.line\[col\]\[i\], TEXT_PX, o.origin_x, w);|v.line[col][i], TEXT_PX, 0.0f, w);|' $P $PV
plant line-row-y                 's|WIN_Y + LINE_Y + i \* LINE_H, v.line|WIN_Y + LINE_Y + i * (LINE_H + 1), v.line|' $P $PV
plant line-rows-from-one         's|    for (int i = 0; i < shown; i++) draw_fit|    for (int i = 1; i < shown; i++) draw_fit|' $P $PV
plant shown-all-fit-exactly      's|    const int shown = v.n\[col\] > l.rows ? l.rows - 1 : v.n\[col\];|    const int shown = v.n[col] >= l.rows ? l.rows - 1 : v.n[col];|' $P $PV
plant shown-no-room-for-more     's|    const int shown = v.n\[col\] > l.rows ? l.rows - 1 : v.n\[col\];|    const int shown = v.n[col] > l.rows ? l.rows : v.n[col];|' $P $PV
plant shown-two-rows-for-more    's|    const int shown = v.n\[col\] > l.rows ? l.rows - 1 : v.n\[col\];|    const int shown = v.n[col] > l.rows ? l.rows - 2 : v.n[col];|' $P $PV
plant shown-more-never           's|    const int shown = v.n\[col\] > l.rows ? l.rows - 1 : v.n\[col\];|    const int shown = v.n[col];|' $P $PV
plant more-count                 's|snprintf(t, sizeof t, "+%d", v.n\[col\] - shown);|snprintf(t, sizeof t, "+%d", v.n[col] - shown - 1);|' $P $PV
plant more-sign                  's|snprintf(t, sizeof t, "+%d", v.n\[col\] - shown);|snprintf(t, sizeof t, "-%d", v.n[col] - shown);|' $P $PV
plant more-y                     's|WIN_Y + LINE_Y + (float)shown \* LINE_H, t, \&o);|WIN_Y + LINE_Y + (float)(shown + 1) * LINE_H, t, \&o);|' $P $PV
plant more-style                 's|      text_draw(TS_BATTLE_INFO, x, WIN_Y + LINE_Y + (float)shown|      text_draw(TS_MESSAGE, x, WIN_Y + LINE_Y + (float)shown|' $P $PV
plant more-only-when-cut         's|    if (shown < v.n\[col\]) {|    if (shown <= v.n[col]) {|' $P $PV
plant foes-none-first            's|    if (st->foes\[i\].present) shown\[n++\] = i;|    if (!st->foes[i].present) shown[n++] = i;|' $P $PV
plant foes-width-one             's|  const float w = n == 1 ? WIN_W : (WIN_W - FOE_GAP) / 2;|  const float w = n == 1 ? WIN_W / 2 : (WIN_W - FOE_GAP) / 2;|' $P $PV
plant foes-width-two             's|  const float w = n == 1 ? WIN_W : (WIN_W - FOE_GAP) / 2;|  const float w = n == 1 ? WIN_W : WIN_W / 2;|' $P $PV
plant foes-x-step                's|    const float x = WIN_X + k \* (w + FOE_GAP);|    const float x = WIN_X + k * w;|' $P $PV
plant foes-window-variant        's|    ui_window(x, l->foe_y, w, l->foe_h, WIN_THIN);|    ui_window(x, l->foe_y, w, l->foe_h, WIN_NORMAL);|' $P $PV
plant foes-window-height         's|    ui_window(x, l->foe_y, w, l->foe_h, WIN_THIN);|    ui_window(x, l->foe_y, w, l->foe_h - 1, WIN_THIN);|' $P $PV
plant foes-name-style            's|    draw_fit(TS_BATTLE_INFO, x + w / 2, l->foe_y + FOE_NAME_Y, name, HEAD_PX, 0.5f, w - 2 \* PAD);|    draw_fit(TS_MESSAGE, x + w / 2, l->foe_y + FOE_NAME_Y, name, HEAD_PX, 0.5f, w - 2 * PAD);|' $P $PV
plant foes-name-font             's|name, HEAD_PX, 0.5f, w - 2 \* PAD);|name, TEXT_PX, 0.5f, w - 2 * PAD);|' $P $PV
plant foes-name-origin           's|name, HEAD_PX, 0.5f, w - 2 \* PAD);|name, HEAD_PX, 0.0f, w - 2 * PAD);|' $P $PV
plant foes-name-pad              's|name, HEAD_PX, 0.5f, w - 2 \* PAD);|name, HEAD_PX, 0.5f, w - PAD);|' $P $PV
plant foes-name-unfitted         's|name, HEAD_PX, 0.5f, w - 2 \* PAD);|name, HEAD_PX, 0.5f, 100000.0f);|' $P $PV
plant foes-name-centre           's|draw_fit(TS_BATTLE_INFO, x + w / 2, l->foe_y + FOE_NAME_Y|draw_fit(TS_BATTLE_INFO, x + w / 3, l->foe_y + FOE_NAME_Y|' $P $PV
plant foes-single-mode           's|      if (n == 1)   /\* upstream|      if (n >= 1)   /* upstream|' $P $PV
plant foes-cell-font             's|l->foe_y + FOE_ROW_Y + FOE_ROW_H \* (float)(c / 2), cells\[c\], TEXT_PX, 0.5f, w / 2 - 4);|l->foe_y + FOE_ROW_Y + FOE_ROW_H * (float)(c / 2), cells[c], HEAD_PX, 0.5f, w / 2 - 4);|' $P $PV
plant foes-cell-origin           's|cells\[c\], TEXT_PX, 0.5f, w / 2 - 4);|cells[c], TEXT_PX, 0.0f, w / 2 - 4);|' $P $PV
plant foes-cell-width            's|cells\[c\], TEXT_PX, 0.5f, w / 2 - 4);|cells[c], TEXT_PX, 0.5f, w);|' $P $PV
plant foes-cell-pad              's|cells\[c\], TEXT_PX, 0.5f, w / 2 - 4);|cells[c], TEXT_PX, 0.5f, w / 2 - 3);|' $P $PV
plant foes-cell-column           's|x + w / 4 + (w / 2) \* (float)(c % 2)|x + w / 4 + (w / 2) * (float)(c / 2)|' $P $PV
plant foes-cell-column-origin    's|x + w / 4 + (w / 2) \* (float)(c % 2)|x + (w / 2) * (float)(c % 2)|' $P $PV
plant foes-cell-row              's|FOE_ROW_H \* (float)(c / 2), cells|FOE_ROW_H * (float)(c % 2), cells|' $P $PV
plant foes-cell-style            's|        draw_fit(TS_BATTLE_INFO, x + w / 4|        draw_fit(TS_MESSAGE, x + w / 4|' $P $PV
plant foes-list-style            's|        draw_fit(TS_BATTLE_INFO, x + FOE_PAD \* 2|        draw_fit(TS_MESSAGE, x + FOE_PAD * 2|' $P $PV
plant foes-list-x                's|draw_fit(TS_BATTLE_INFO, x + FOE_PAD \* 2,|draw_fit(TS_BATTLE_INFO, x + FOE_PAD,|' $P $PV
plant foes-list-row              's|l->foe_y + FOE_ROW_Y + FOE_ROW_H \* (float)c, cells\[c\]|l->foe_y + FOE_ROW_Y + FOE_ROW_H * (float)(c / 2), cells[c]|' $P $PV
plant foes-list-font             's|cells\[c\], TEXT_PX, 0.0f, w - 4 \* FOE_PAD);|cells[c], HEAD_PX, 0.0f, w - 4 * FOE_PAD);|' $P $PV
plant foes-list-origin           's|cells\[c\], TEXT_PX, 0.0f, w - 4 \* FOE_PAD);|cells[c], TEXT_PX, 0.5f, w - 4 * FOE_PAD);|' $P $PV
plant foes-list-width            's|cells\[c\], TEXT_PX, 0.0f, w - 4 \* FOE_PAD);|cells[c], TEXT_PX, 0.0f, w - 2 * FOE_PAD);|' $P $PV
plant foes-not-drawn             's|^  draw_foes(\&l);|  ;|' $P $PV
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
/^  ui_window(WIN_X, WIN_Y, WIN_W, l.arena_h, WIN_THIN);/i\  tod_draw(WIN_X + WIN_W * 3 / 4, WIN_Y + HEAD_H / 2);' $P $PV
plant tod-after-the-headings     '/^  tod_draw(WIN_X + WIN_W \* 3 \/ 4, WIN_Y + HEAD_H \/ 2);/d
/^  text_draw(TS_SUMMARY_BLUE, WIN_X + PAD, WIN_Y + COL_Y, t, &h);/a\  tod_draw(WIN_X + WIN_W * 3 / 4, WIN_Y + HEAD_H / 2);' $P $PV
plant tod-twice                  's/^  tod_draw(WIN_X + WIN_W \* 3 \/ 4, WIN_Y + HEAD_H \/ 2);/  tod_draw(WIN_X + WIN_W * 3 \/ 4, WIN_Y + HEAD_H \/ 2); tod_draw(WIN_X + WIN_W * 3 \/ 4, WIN_Y + HEAD_H \/ 2);/' $P $PV
# a fused foe's two halves
plant tap-no-hint                's/foe->fusion_species > 0 ? "  (tap)" : ""/""/' $P $PV
plant tap-on-any-foe             's/^    if (st->foes\[i\].fusion_species <= 0) return false;/    ;/' $P $PV
plant tap-never-back             's/^    g_halves_id\[i\] = shows_halves(st, i) ? 0 : st->foes\[i\].id;/    g_halves_id[i] = st->foes[i].id;/' $P $PV
plant tap-by-slot-only           's/ \&\& g_halves_id\[i\] == st->foes\[i\].id; }/ \&\& g_halves_id[i] != 0; }/' $P $PV
plant tap-wrong-window           's/^    g_halves_id\[i\] = shows_halves(st, i)/    g_halves_id[0] = shows_halves(st, i)/' $P $PV
plant tap-under-the-window       's/y >= l.foe_y + l.foe_h) return false;/y >= l.foe_y + l.foe_h + 9) return false;/' $P $PV
plant halves-swapped             's/i18n_species_name(foe->fusion_species)/i18n_species_name(foe->species)/' $P $PV
plant halves-over-the-moves      '/^      snprintf(half, sizeof half, "+ %s"/,/^      continue;/s/^      continue;/      ;/' $P $PV
plant halves-not-kept            's/^  g_state.foes\[foe\].fusion_species = fusion_species;/  (void)fusion_species;/' $S $SV
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

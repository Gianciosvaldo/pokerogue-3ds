#!/bin/sh
# The Achievements list: show achv_screen_test can fail. Each plant changes one line of a copy of source/achv_screen.c, rebuilds the test with it and runs
# it; every copy must exit 1.
# Usage: tests/achv_screen_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/achv-screen-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/achv_screen.c" "$WORK/achv_screen.c"
  sed -i "$EXPR" "$WORK/achv_screen.c"
  n=$(diff "$HERE/../source/achv_screen.c" "$WORK/achv_screen.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" ACS_SCREEN="$WORK/achv_screen.c" ACS_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
plant up-does-not-wrap            's/case BTN_UP: select_to(A.sel == 0 ? GC_ACHV_COUNT - 1 : A.sel - 1); return true;/case BTN_UP: select_to(A.sel - 1); return true;/'
plant down-does-not-wrap          's/case BTN_DOWN: select_to(A.sel == GC_ACHV_COUNT - 1 ? 0 : A.sel + 1); return true;/case BTN_DOWN: select_to(A.sel + 1); return true;/'
plant up-wraps-to-the-wrong-end   's/select_to(A.sel == 0 ? GC_ACHV_COUNT - 1 : A.sel - 1)/select_to(A.sel == 0 ? GC_ACHV_COUNT - 2 : A.sel - 1)/'
plant paging-wraps                's/case BTN_RIGHT: page(1); return true;/case BTN_RIGHT: if (A.sel == GC_ACHV_COUNT - 1) select_to(0); else page(1); return true;/'
plant page-by-six                 's/int row = A.pos_row\[A.sel\] + dir \* VISIBLE;/int row = A.pos_row[A.sel] + dir * (VISIBLE - 1);/'
plant page-lands-on-title         's/  while (row > 0 \&\& row < A.n_rows - 1 \&\& A.row_pos\[row\] < 0) row += dir;/  ;/'
plant title-hidden-with-first     's/  const int top = row > 0 \&\& A.row_pos\[row - 1\] < 0 ? row - 1 : row;/  const int top = row;/'
plant scroll-keeps-last-row-hidden 's/  if (row >= A.scroll + VISIBLE) A.scroll = row - VISIBLE + 1;/  if (row >= A.scroll + VISIBLE) A.scroll = row - VISIBLE + 2;/'
plant touch-title-selects         's/    if (A.row_pos\[A.scroll + i\] < 0) return false;/    ;/'
plant touch-row-height            's/    const float top = LIST_Y + 4 + i \* ROW_H;/    const float top = LIST_Y + 4 + i * (ROW_H + 1);/'
plant section-title-not-drawn     's/    text_draw(TS_WINDOW, 12, y + 5, gc_achv_section_name(-1 - A.row_pos\[row\]), \&g);/    ;/'
plant top-not-filled              's/  rr_rect(0, 0, 400, 240, BG);/  rr_rect(40, 30, 320, 180, BG);/'
plant top-window-short            's/  ui_window(tx, TOP_PAD, tw, TOP_H, WIN_NORMAL);/  ui_window(tx, TOP_PAD, tw, TOP_H - 40, WIN_NORMAL);/'
plant top-picture-window-always   's/  if (character_file(id, \&battle)) {/  if (1) {/'
plant top-picture-window-never    's/  if (character_file(id, \&battle)) {/  if (0) {/'
plant top-section-missing         's/  if (part) {/  if (0) {/'
plant top-state-missing           's/  paragraph(TS_INSTRUCTIONS_TEXT, t, x, y, w, done ? GOLD : 0);/  ;/'
plant sprite-read-at-once         's/#define SPRITE_DELAY_MS 140.0f/#define SPRITE_DELAY_MS 0.0f/'
plant sprite-delay-too-long       's/#define SPRITE_DELAY_MS 140.0f/#define SPRITE_DELAY_MS 400.0f/'
plant sprite-wait-not-reset       's/  A.wait = 0;\r*$/  ;/'
plant sprite-never-dropped        's/  if (A.shown_key\[0\]) img_drop(A.shown_key);/  ;/'
plant sprite-kept-on-leave        '/^static void as_leave/,/^}/s/  drop_picture();/  ;/'
plant sprite-scale-always-one     's/  if (sc >= 1.0f) sc = floorf(sc);/  sc = 1.0f;/'
plant sprite-scale-not-floored    's/  if (sc >= 1.0f) sc = floorf(sc);/  ;/'
plant sprite-feet-high            's/(float)(TOP_PAD + TOP_H - 10)/(float)(TOP_PAD + TOP_H - 40)/'
plant sprite-origin-top           's/  o.origin_y = 1.0f;/  o.origin_y = 0.0f;/'
plant sprite-off-centre           's/draw_picture(TOP_PAD + PIC_W \/ 2.0f);/draw_picture(TOP_PAD);/'
plant battle-sprite-not-first     's/  if (A.want_battle) {/  if (0) {/'
plant darby-has-no-battle-flag    '/id == GC_ACHV_DARBY_REMATCH/{n;s/\*battle_first = true;/;/}'
plant jobin-punish-no-sprite      's/  if (id == GC_ACHV_JOBIN || id == GC_ACHV_JOBIN_PUNISH) {/  if (id == GC_ACHV_JOBIN) {/'
plant flawless-has-no-sprite      's/  const int j = gc_achv_character(id);/  const int j = id == gc_achv_jojo_id(gc_achv_character(id)) ? gc_achv_character(id) : -1;/'
plant sprite-after-leave          's/  if (A.left || !A.want\[0\] || !strcmp(A.want, A.shown)) return;/  if (!A.want[0] || !strcmp(A.want, A.shown)) return;/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

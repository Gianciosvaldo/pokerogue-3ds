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
plant up-does-not-wrap            's/case BTN_UP: select_to(A.sel == 0 ? N_POS - 1 : A.sel - 1); return true;/case BTN_UP: select_to(A.sel - 1); return true;/'
plant down-does-not-wrap          's/case BTN_DOWN: select_to(A.sel == N_POS - 1 ? 0 : A.sel + 1); return true;/case BTN_DOWN: select_to(A.sel + 1); return true;/'
plant up-wraps-to-the-wrong-end   's/select_to(A.sel == 0 ? N_POS - 1 : A.sel - 1)/select_to(A.sel == 0 ? N_POS - 2 : A.sel - 1)/'
plant paging-wraps                's/case BTN_RIGHT: page(1); return true;/case BTN_RIGHT: if (A.sel == N_POS - 1) select_to(0); else page(1); return true;/'
plant page-by-six                 's/int row = A.pos_row\[A.sel\] + dir \* VISIBLE;/int row = A.pos_row[A.sel] + dir * (VISIBLE - 1);/'
plant page-lands-on-title         's/  while (row > 0 \&\& row < A.n_rows - 1 \&\& A.row_pos\[row\] < 0) row += dir;/  ;/'
plant title-hidden-with-first     's/  const int top = row > 0 \&\& A.row_pos\[row - 1\] < 0 ? row - 1 : row;/  const int top = row;/'
plant scroll-keeps-last-row-hidden 's/  if (row >= A.scroll + VISIBLE) A.scroll = row - VISIBLE + 1;/  if (row >= A.scroll + VISIBLE) A.scroll = row - VISIBLE + 2;/'
plant up-clamped-to-custom         's/  if (i >= N_POS) i = N_POS - 1;/  if (i >= GC_ACHV_COUNT) i = GC_ACHV_COUNT - 1;/'
plant up-first-is-custom          's/static bool is_up(int pos) { return pos >= GC_ACHV_COUNT; }/static bool is_up(int pos) { return pos > GC_ACHV_COUNT; }/'
plant up-section-is-custom        's/static int section_of(int pos) { return is_up(pos) ? UP_SECTION : gc_achv_section(pos); }/static int section_of(int pos) { return is_up(pos) ? GC_SECTION_COUNT - 1 : gc_achv_section(pos); }/'
plant up-section-name-empty       's/static const char\* section_name(int sec) { return sec == UP_SECTION ? "PokeRogue" : gc_achv_section_name(sec); }/static const char* section_name(int sec) { return sec == UP_SECTION ? "" : gc_achv_section_name(sec); }/'
plant up-icon-tint-always         's/  if (!done \&\& !hidden) io.tint = RR_RGBA(0, 0, 0, 255);/  if (!done) io.tint = RR_RGBA(0, 0, 0, 255);/'
plant up-icon-tint-never          's/  if (!done \&\& !hidden) io.tint = RR_RGBA(0, 0, 0, 255);/  ;/'
plant up-icon-never-unknown       's/  mui_image_ex("items", hidden ? "unknown" : t.icon, x, y, \&io);/  mui_image_ex("items", t.icon, x, y, \&io);/'
plant up-icon-always-unknown      's/  mui_image_ex("items", hidden ? "unknown" : t.icon, x, y, \&io);/  mui_image_ex("items", "unknown", x, y, \&io);/'
plant up-icon-wrong-atlas         's/  mui_image_ex("items", hidden/  mui_image_ex("item", hidden/'
plant up-row-icon-full-size       's/  draw_up_icon(idx, 22, y + 2, 0.5f);/  draw_up_icon(idx, 22, y + 2, 1.0f);/'
plant up-top-icon-small           's/  draw_up_icon(idx, 400 - TOP_PAD - 12 - icon, 30, 2.0f);/  draw_up_icon(idx, 400 - TOP_PAD - 12 - icon, 30, 1.0f);/'
plant up-top-icon-outside         's/  draw_up_icon(idx, 400 - TOP_PAD - 12 - icon, 30, 2.0f);/  draw_up_icon(idx, 400 - icon, 30, 2.0f);/'
plant up-top-words-under-icon     's/  const float x = TOP_PAD + 12, icon = 64.0f, w = 400 - 2 \* TOP_PAD - 24 - icon - 8;/  const float x = TOP_PAD + 12, icon = 64.0f, w = 400 - 2 * TOP_PAD - 24;/'
plant up-top-window-short         's/  ui_window(TOP_PAD, TOP_PAD, 400 - 2 \* TOP_PAD, TOP_H, WIN_NORMAL);/  ui_window(TOP_PAD, TOP_PAD, 400 - 2 * TOP_PAD, TOP_H - 40, WIN_NORMAL);/'
plant up-top-name-always          's/  float y = paragraph(TS_WINDOW, done ? t.title : "???", x, 36, w, 0) + 10;/  float y = paragraph(TS_WINDOW, t.title, x, 36, w, 0) + 10;/'
plant up-top-name-never           's/  float y = paragraph(TS_WINDOW, done ? t.title : "???", x, 36, w, 0) + 10;/  float y = paragraph(TS_WINDOW, "???", x, 36, w, 0) + 10;/'
plant up-top-hidden-described     's/  if (!hidden) y = paragraph(TS_INSTRUCTIONS_TEXT, t.desc, x, y, w, 0);/  y = paragraph(TS_INSTRUCTIONS_TEXT, t.desc, x, y, w, 0);/'
plant up-top-desc-never           's/  if (!hidden) y = paragraph(TS_INSTRUCTIONS_TEXT, t.desc, x, y, w, 0);/  ;/'
plant up-top-points-with-plus     '0,/  snprintf(pts, sizeof pts, "%s", t.score + 1);/s//  snprintf(pts, sizeof pts, "%s", t.score);/'
plant up-row-points-with-plus     '0,/  snprintf(pts, sizeof pts, "%s", t.score + 1);/!s/  snprintf(pts, sizeof pts, "%s", t.score + 1);/  snprintf(pts, sizeof pts, "%s", t.score);/'
plant up-top-state-never-done     's/  paragraph(TS_INSTRUCTIONS_TEXT, done ? "Done" : "Not done yet", x, y, w, done ? GOLD : 0);/  paragraph(TS_INSTRUCTIONS_TEXT, "Not done yet", x, y, w, 0);/'
plant up-top-state-always-done    's/  paragraph(TS_INSTRUCTIONS_TEXT, done ? "Done" : "Not done yet", x, y, w, done ? GOLD : 0);/  paragraph(TS_INSTRUCTIONS_TEXT, "Done", x, y, w, GOLD);/'
plant up-top-section-missing      's/  text_draw(TS_INSTRUCTIONS_TEXT, x, 18, section_name(UP_SECTION), \&g);/  ;/'
plant up-row-name-always          's/  text_draw(TS_WINDOW, 44, y - 1, done ? t.title : "???", \&o);/  text_draw(TS_WINDOW, 44, y - 1, t.title, \&o);/'
plant up-row-name-never           's/  text_draw(TS_WINDOW, 44, y - 1, done ? t.title : "???", \&o);/  text_draw(TS_WINDOW, 44, y - 1, "???", \&o);/'
plant up-row-done-missing         's/    text_draw(TS_WINDOW, 308, y + 4, "Done", \&e);/    ;/'
plant up-row-done-always          's/^  if (done) {$/  if (1) {/'
plant up-count-ignores-upstream   's/  for (int i = 0; i < GC_UACHV_COUNT; i++) c += gc_up_achv_unlocked(A.args.sys, i);/  ;/'
plant up-count-total-custom       's/  snprintf(t, sizeof t, "%d\/%d", unlocked_count(), N_POS);/  snprintf(t, sizeof t, "%d\/%d", unlocked_count(), GC_ACHV_COUNT);/'
plant up-no-image-clock           's/  mui_tick(dt);   \/\* the icons/  ;   \/* the icons/'
plant touch-title-selects         's/    if (A.row_pos\[A.scroll + i\] < 0) return false;/    ;/'
plant touch-row-height            's/    const float top = LIST_Y + 4 + i \* ROW_H;/    const float top = LIST_Y + 4 + i * (ROW_H + 1);/'
plant section-title-not-drawn     's/    text_draw(TS_WINDOW, 12, y + 5, section_name(-1 - A.row_pos\[row\]), \&g);/    ;/'
plant top-not-filled              's/  rr_rect(0, 0, 400, 240, BG);/  rr_rect(40, 30, 320, 180, BG);/'
plant top-window-short            's/  ui_window(tx, TOP_PAD, tw, TOP_H, WIN_NORMAL);/  ui_window(tx, TOP_PAD, tw, TOP_H - 40, WIN_NORMAL);/'
plant top-picture-window-always   's/  if (has_pictures(id)) {/  if (1) {/'
plant top-picture-window-never    's/  if (has_pictures(id)) {/  if (0) {/'
plant top-section-missing         's/  if (part) {/  if (0) {/'
plant top-state-missing           's/  paragraph(TS_INSTRUCTIONS_TEXT, t, x, y, w, done ? GOLD : 0);/  ;/'
plant sprite-read-at-once         's/#define SPRITE_DELAY_MS 140.0f/#define SPRITE_DELAY_MS 0.0f/'
plant sprite-delay-too-long       's/#define SPRITE_DELAY_MS 140.0f/#define SPRITE_DELAY_MS 400.0f/'
plant sprite-wait-not-reset       's/  A.wait = 0;\r*$/  ;/'
plant sprite-never-dropped        's/    if (A.shown_key\[i\]\[0\]) img_drop(A.shown_key\[i\]);/    ;/'
plant sprite-kept-on-leave        '/^static void as_leave/,/^}/s/  drop_picture();/  ;/'
plant sprite-scale-always-one     's/  if (sc >= 1.0f) sc = floorf(sc);/  sc = 1.0f;/'
plant sprite-scale-not-floored    's/  if (sc >= 1.0f) sc = floorf(sc);/  ;/'
plant sprite-feet-high            's/(float)(TOP_PAD + TOP_H - 10)/(float)(TOP_PAD + TOP_H - 40)/'
plant sprite-origin-top           's/A.want_logo ? 0.5f : 1.0f;/A.want_logo ? 0.5f : 0.0f;/'
plant sprite-off-centre           's/TOP_PAD + col \* ((float)i + 0.5f)/TOP_PAD + col * (float)i/'
plant battle-sprite-not-first     's/    } else if (A.want_battle\[i\]) {/    } else if (0) {/'
plant darby-has-no-battle-flag    '/id == GC_ACHV_DARBY_REMATCH/{n;s/\*battle_first = true;/;/}'
plant jobin-punish-no-sprite      's/  if (id == GC_ACHV_JOBIN || id == GC_ACHV_JOBIN_PUNISH) {/  if (id == GC_ACHV_JOBIN) {/'
plant flawless-has-no-sprite      's/  const int j = gc_achv_character(id);/  const int j = id == gc_achv_jojo_id(gc_achv_character(id)) ? gc_achv_character(id) : -1;/'
plant sprite-after-leave          's/  if (A.left || !A.n_want || pictures_loaded()) return;/  if (!A.n_want || pictures_loaded()) return;/'
plant members-ignored             's/  const uint64_t members = gc_achv_members(id);/  const uint64_t members = 0;/'
plant members-only-one            's/#define MAX_PICS 3/#define MAX_PICS 1/'
plant members-all-characters      's/      if (members >> j \& 1) add_want(cc_jojo_chars\[j\].id, false);/      add_want(cc_jojo_chars[j].id, false);/'
plant members-window-missing      's/  return gc_achv_members(id) != 0 || character_file(id, \&battle) != NULL || achv_set_part(id) != 0;/  return character_file(id, \&battle) != NULL || achv_set_part(id) != 0;/'
plant member-columns-whole-window 's/const float col = (float)PIC_W \/ (float)A.n_want,/const float col = (float)PIC_W,/'
plant member-margin-of-a-lone-one 's/(A.n_want == 1 ? 16.0f : 4.0f)/16.0f/'
plant member-drop-first-only      's/  for (int i = 0; i < A.n_shown; i++) {/  for (int i = 0; i < 1 \&\& i < A.n_shown; i++) {/'
plant loaded-ignores-the-count    's/  if (A.n_want != A.n_shown) return false;/  ;/'
plant loaded-ignores-the-names    's/    if (strcmp(A.want\[i\], A.shown\[i\])) return false;/    ;/'
plant logo-never-wanted          's/  if (logo) {/  if (0) {/'
plant logo-part-off-by-one      's/    snprintf(name, sizeof name, "part%d", logo);/    snprintf(name, sizeof name, "part%d", logo - 1);/'
plant logo-no-window            's/  return gc_achv_members(id) != 0 || character_file(id, \&battle) != NULL || achv_set_part(id) != 0;/  return gc_achv_members(id) != 0 || character_file(id, \&battle) != NULL;/'
plant logo-read-as-trainer      's/      snprintf(key, sizeof key, "images\/achv\/%s", name);/      snprintf(key, sizeof key, "images\/trainer\/custom\/%s", name);/'
plant logo-falls-back-to-trainer 's/    if (!A.shown_ok\[i\] \&\& !A.want_logo) {/    if (!A.shown_ok[i]) {/'
plant logo-flag-kept            's/  A.want_logo = false;/  ;/'
plant logo-on-the-foot-line     's/    o.origin_y = A.want_logo ? 0.5f : 1.0f;/    o.origin_y = 1.0f;/'
plant phantom-blood-no-logo     's/  case GC_ACHV_PHANTOM_BLOOD: return 1;/  case GC_ACHV_PHANTOM_BLOOD: return 0;/'
plant jojolion-wrong-part       's/  case GC_ACHV_JOJOLION: return 8;/  case GC_ACHV_JOJOLION: return 7;/'
plant jojolands-no-logo         's/  case GC_ACHV_JOJOLANDS: return 9;/  case GC_ACHV_JOJOLANDS: return 0;/'
plant pillar-men-get-a-logo     's/  default: return 0;/  default: return id == 17 ? 2 : 0;/'
# the points total of the header
plant points-count-unlocked       '/^static void points_of_profile/,/^}/ s/    if (gc_up_achv_unlocked(A.args.sys, i)) e += gc_up_achv_defs\[i\].score;/    if (gc_up_achv_unlocked(A.args.sys, i)) e += 1;/'
plant points-count-all            '/^static void points_of_profile/,/^}/ s/    if (gc_up_achv_unlocked(A.args.sys, i)) e += gc_up_achv_defs\[i\].score;/    e += gc_up_achv_defs[i].score;/'
plant points-total-of-unlocked    '/^static void points_of_profile/,/^}/ s/    t += gc_up_achv_defs\[i\].score;/    t += gc_up_achv_unlocked(A.args.sys, i) ? gc_up_achv_defs[i].score : 0;/'
plant points-skip-last            '/^static void points_of_profile/,/^}/ s/for (int i = 0; i < GC_UACHV_COUNT; i++) {/for (int i = 0; i < GC_UACHV_COUNT - 1; i++) {/'
plant points-swapped              's/snprintf(pts, sizeof pts, "Points %d\/%d", earned, total);/snprintf(pts, sizeof pts, "Points %d\/%d", total, earned);/'
plant points-words                's/snprintf(pts, sizeof pts, "Points %d\/%d", earned, total);/snprintf(pts, sizeof pts, "Pts %d\/%d", earned, total);/'
plant points-hug-the-count        's/310 - text_width(TS_WINDOW, t, \&o) - 14, 5, pts/310 - text_width(TS_WINDOW, t, \&o) - 2, 5, pts/'
plant points-over-the-title       's/310 - text_width(TS_WINDOW, t, \&o) - 14, 5, pts/310 - text_width(TS_WINDOW, t, \&o) - 100, 5, pts/'
plant points-on-the-count         's/310 - text_width(TS_WINDOW, t, \&o) - 14, 5, pts/310, 5, pts/'
plant points-other-line           's/310 - text_width(TS_WINDOW, t, \&o) - 14, 5, pts/310 - text_width(TS_WINDOW, t, \&o) - 14, 6, pts/'
plant points-left-aligned         's/310 - text_width(TS_WINDOW, t, \&o) - 14, 5, pts, \&o/310 - text_width(TS_WINDOW, t, \&o) - 14, 5, pts, NULL/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

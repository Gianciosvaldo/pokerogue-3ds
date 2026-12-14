#!/bin/sh
# The Summary's moves page menu (Swap Move, Forget Move, Cancel and the Yes / No box): show summary_ui_test can fail. Each plant changes one line of a copy of
# menus/summary.c, rebuilds the test with it and runs it; every copy must fail (a non-zero exit).
# Usage: tests/summary_move_menu_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/summary-move-menu-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  case " ${ONLY:-$NAME} " in *" $NAME "*) ;; *) return 0;; esac
  cp "$HERE/../menus/summary.c" "$WORK/summary.c"
  sed -i "$EXPR" "$WORK/summary.c"
  n=$(diff "$HERE/../menus/summary.c" "$WORK/summary.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" SUMMARY_C="$WORK/summary.c" SUMMARY_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; timeout 120 "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
# when the menu opens
plant one-move-opens-menu      's/^  if (S.mon.nmoves <= 1) return false;/  if (S.mon.nmoves <= 0) return false;/'
plant two-moves-refused        's/^  if (S.mon.nmoves <= 1) return false;/  if (S.mon.nmoves <= 2) return false;/'
plant menu-never-opens         's/^  if (S.mon.nmoves <= 1) return false;/  return false;/'
plant error-is-silent          's/^            mui_sfx("ui\/error");$/            ;/'
# the rows
plant forget-always            's/^  if (S.a.in_reward_phase) ov_add(mui_t("pokemonSummary:deleteMove"));/  ov_add(mui_t("pokemonSummary:deleteMove"));/'
plant forget-never             's/^  if (S.a.in_reward_phase) ov_add(mui_t("pokemonSummary:deleteMove"));/  if (0) ov_add(mui_t("pokemonSummary:deleteMove"));/'
plant swap-label-cancel        's/^  ov_add(mui_t("pokemonSummary:swapMove"));/  ov_add(mui_t("pokemonSummary:cancel"));/'
plant rows-forget-first        's/S.ov.cursor == 0 ? OPT_SWAP : OPT_FORGET; }/S.ov.cursor == 0 ? OPT_FORGET : OPT_SWAP; }/'
plant cancel-is-first          's/^static int ov_option(void) { return S.ov.cursor == S.ov.n - 1 ? OPT_CANCEL/static int ov_option(void) { return S.ov.cursor == 1 ? OPT_CANCEL/'
# the buttons
plant up-down-no-wrap          's/(S.ov.cursor ? S.ov.cursor - 1 : S.ov.n - 1)/(S.ov.cursor ? S.ov.cursor - 1 : 0)/'
plant down-no-wrap             's/(S.ov.cursor < S.ov.n - 1 ? S.ov.cursor + 1 : 0)/(S.ov.cursor < S.ov.n - 1 ? S.ov.cursor + 1 : S.ov.n - 1)/'
plant up-down-swapped          's/S.ov.cursor = b == MB_UP ? (/S.ov.cursor = b == MB_DOWN ? (/'
plant cancel-button-picks-row  's/^      if (b == MB_CANCEL) S.ov.cursor = S.ov.n - 1;.*/      ;/'
plant other-buttons-fall-through 's/^    default: return false;$/    default: return true;/'
plant select-sound-missing     '/^    case MB_ACTION:/,/ov_pick();/s/^      mui_sfx("ui\/select");/      ;/'
# the swap
plant swap-picks-nothing       's/^      S.selected_move = S.move_cursor;$/      S.selected_move = -1;/'
# the box
plant box-no-delay             's/^      S.ov.block = 1000;/      S.ov.block = 0;/'
plant box-short-delay          's/^      S.ov.block = 1000;/      S.ov.block = 500;/'
plant box-delay-ignored        's/^      if (S.ov.block > 0) {$/      if (0) {/'
plant box-delay-never-ends     's/^  if (S.ov.block > 0) S.ov.block = S.ov.block > dt_ms ? S.ov.block - dt_ms : 0;/  ;/'
plant box-delay-blocks-cursor  's/^    case MB_UP:$/    case MB_UP: if (S.ov.block > 0) return false;/'
plant yes-is-no                's/^    const bool yes = S.ov.cursor == 0;/    const bool yes = S.ov.cursor == 1;/'
plant no-forgets               's/^    if (yes) forget_move();/    forget_move();/'
plant forget-never-asked       's/^    if (yes) forget_move();/    if (0) forget_move();/'
plant box-has-no-yes-first     's/^      snprintf(S.ov.label\[0\], sizeof S.ov.label\[0\], "%s", mui_t("menu:yes"));/      snprintf(S.ov.label[0], sizeof S.ov.label[0], "%s", mui_t("menu:no"));/'
plant box-one-row              's/^      S.ov.n = 2;/      S.ov.n = 1;/'
# forgetting
plant forget-shifts-nothing    's/^  for (int i = at; i + 1 < S.mon.nmoves; i++) S.mon.moves\[i\] = S.mon.moves\[i + 1\];/  ;/'
plant forget-shifts-from-start 's/^  for (int i = at; i + 1 < S.mon.nmoves; i++) S.mon.moves\[i\]/  for (int i = 0; i + 1 < S.mon.nmoves; i++) S.mon.moves[i]/'
plant forget-count-stays       's/^  S.mon.nmoves--;/  ;/'
plant forget-not-reported      's/^  if (S.ev.on_move_forget) S.ev.on_move_forget(S.ev.ctx, S.index, at);/  ;/'
plant forget-reports-first     's/S.ev.on_move_forget(S.ev.ctx, S.index, at);/S.ev.on_move_forget(S.ev.ctx, S.index, 0);/'
plant forget-reports-slot-0    's/S.ev.on_move_forget(S.ev.ctx, S.index, at);/S.ev.on_move_forget(S.ev.ctx, 0, at);/'
plant forget-description-stale 's/^  set_cursor(S.move_cursor); \/\* mine:.*/  ;/'
# where and how it is drawn
plant window-one-px-narrow     's/^  \*w = widest + 23;/  *w = widest + 22;/'
plant window-one-row-short     's/^  \*h = (S.ov.n + 1) \* 16 - 2;/  *h = S.ov.n * 16 - 2;/'
plant window-too-low           's/^  \*top = (MUI_H - 48) - \*h;/  *top = (MUI_H - 40) - *h;/'
plant window-off-right         's/^  \*left = (MUI_W - 1) - \*w;/  *left = MUI_W - *w;/'
plant text-x                   's/left + 15, top + 7 + 16 \* i, S.ov.label\[i\]);$/left + 14, top + 7 + 16 * i, S.ov.label[i]);/'
plant text-pitch               's/mui_text(TS_WINDOW, left + 15, top + 7 + 16 \* i, S.ov.label\[i\]);/mui_text(TS_WINDOW, left + 15, top + 7 + 15 * i, S.ov.label[i]);/'
plant cursor-x                 's/mui_image("ui\/cursor", NULL, left + 10, top + 15/mui_image("ui\/cursor", NULL, left + 9, top + 15/'
plant cursor-ignores-row       's/top + 15 + S.ov.cursor \* 16, 0.5f, 0.5f);/top + 15, 0.5f, 0.5f);/'
plant not-dimmed-in-delay      's/^  const bool dim = S.ov.block > 0;.*/  const bool dim = false;/'
plant always-dimmed            's/^  const bool dim = S.ov.block > 0;.*/  const bool dim = true;/'
plant overlay-not-drawn        's/^  ov_draw();$/  ;/'
# taps
plant tap-row-pitch            's/S.ov.cursor = (int)((y - top - 7) \/ 16);/S.ov.cursor = (int)((y - top - 7) \/ 15);/'
plant tap-outside-ignored      's/^    return ov_input(MB_CANCEL); \/\* a tap outside is B \*\//    return true;/'
plant tap-outside-picks        's/^    return ov_input(MB_CANCEL); \/\* a tap outside is B \*\//    return ov_input(MB_ACTION);/'
plant tap-not-routed           's/^  if (S.active \&\& !S.transitioning \&\& S.ov.kind) return ov_touch(x, y);/  if (0) return ov_touch(x, y);/'
# the menu has the buttons, and goes with the screen
plant buttons-leak-through     's/^  if (S.ov.kind) return ov_input(b);.*/  if (0) return ov_input(b);/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

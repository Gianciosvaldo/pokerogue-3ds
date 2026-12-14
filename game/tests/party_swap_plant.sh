#!/bin/sh
# Check Team's Swap (upstream 1.12.3.0 PartyOption.SWITCH): show party_item_test can fail on it. Each plant changes one line of a copy of menus/party.c
# (the option and the pick) or of source/party_screen.c (what reaches the run), rebuilds the test with it and runs it; every copy must fail.
# Usage: tests/party_swap_plant.sh   (from any folder; ONLY="name name" runs just those plants)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/party-swap-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {   # name file sed-expression
  NAME=$1; FILE=$2; EXPR=$3
  case " ${ONLY:-$NAME} " in *" $NAME "*) ;; *) return 0;; esac
  case $FILE in
    menu) SRC="$HERE/../menus/party.c"; VAR=PARTY_C ;;
    app) SRC="$HERE/../source/party_screen.c"; VAR=PARTY_SCREEN_C ;;
  esac
  cp "$SRC" "$WORK/copy.c"
  sed -i "$EXPR" "$WORK/copy.c"
  n=$(diff "$SRC" "$WORK/copy.c" | grep -c '^[<>]' || true)
  [ "$n" -ge 1 ] && [ "$n" -le 2 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" "$VAR=$WORK/copy.c" PARTY_ITEM_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; timeout 300 "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
# the option
plant option-needs-three        menu 's/^      if (P.n >= 2) {/      if (P.n >= 3) {/'
plant option-for-one            menu 's/^      if (P.n >= 2) {/      if (P.n >= 1) {/'
plant option-first-row          menu 's/^        const int at = P.nopt < 1 ? P.nopt : 1;/        const int at = 0;/'
plant option-last-row           menu 's/^        const int at = P.nopt < 1 ? P.nopt : 1;/        const int at = P.nopt;/'
# the pick
plant pick-not-marked           menu 's/^      P.swapping = true;/      P.swapping = false;/'
plant pick-wrong-member         menu 's/^      P.swap_from = P.cursor;/      P.swap_from = 0;/'
plant pick-refusal-silent       menu '/^static bool action_for_option/,/^}/{/^    play_error();$/{N;s/^    play_error();\n    show_text/    show_text/}}'
plant pick-refusal-no-text      menu '/^static bool action_for_option/,/^}/s/^    show_text(mui_t("partyUiHandler:cannotSwitch"), 0, NULL, false);/    ;/'
plant pick-ignores-can-swap     menu 's/^    if (P.ev.can_swap(P.ev.ctx, P.cursor)) {/    if (1) {/'
plant pick-not-highlighted      menu 's/(P.swapping \&\& P.swap_from == i)/false/'
# the second member
plant partner-ignores-can-swap  menu 's/^  if (!P.ev.can_swap(P.ev.ctx, P.cursor)) {/  if (0) {/'
plant partner-refusal-silent    menu '/^static bool swap_action/,/^}/{/^    play_error();$/{N;s/^    play_error();\n    show_text/    show_text/}}'
plant partner-refusal-no-text   menu '/^static bool swap_action/,/^}/s/^    show_text(mui_t("partyUiHandler:cannotSwitch"), 0, NULL, false);/    ;/'
plant swap-list-from-stays      menu 's/^  P.party\[from\] = P.party\[to\];/  ;/'
plant swap-list-to-stays        menu 's/^  P.party\[to\] = t;/  ;/'
plant swap-pick-stays           menu '/^  P.party\[to\] = t;$/{n;s/^  clear_swap();/  ;/}'
plant cancel-keeps-pick         menu 's/^  if (P.swapping) {$/  if (0) {/'
plant action-ignores-pick       menu 's/^  if (P.swapping) return swap_action();/  ;/'
# the app
plant app-check-unset           app 's/ev.can_swap=check_can_swap;//'
plant app-switch-unset          app 's/ev.on_switch=check_switch;//'
plant app-order-not-set         app 's/^  set_order(g_run_mut);/  ;/'
plant app-list-from-stays       app 's/^  S.party\[from\] = S.party\[to\];/  ;/'
plant app-list-to-stays         app 's/^  S.party\[to\] = t;/  ;/'
plant app-can-swap-always       app 's/^  return gc_party_swappable(g_run_mut, slot);/  return true;/'
plant app-run-untouched         app 's/^  gc_run_swap_party(g_run_mut, from, to);/  ;/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

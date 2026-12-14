#!/bin/sh
# The app's side of the Summary's moves page (source/party_screen.c: Swap Move and Forget Move reach the run, Forget Move is offered in the reward phase only):
# show party_item_test can fail. Each plant changes one line of a copy of source/party_screen.c, rebuilds the test with it and runs it; every copy must fail.
# Usage: tests/party_move_edit_plant.sh   (from any folder; ONLY="name name" runs just those plants)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/party-move-edit-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  case " ${ONLY:-$NAME} " in *" $NAME "*) ;; *) return 0;; esac
  cp "$HERE/../source/party_screen.c" "$WORK/party_screen.c"
  sed -i "$EXPR" "$WORK/party_screen.c"
  n=$(diff "$HERE/../source/party_screen.c" "$WORK/party_screen.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" PARTY_SCREEN_C="$WORK/party_screen.c" PARTY_ITEM_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; timeout 300 "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
# which screens offer Forget Move
plant forget-offered-everywhere   's/^  a.in_reward_phase = g_reward_screen;/  a.in_reward_phase = true;/'
plant forget-never-offered        's/^  a.in_reward_phase = g_reward_screen;/  a.in_reward_phase = false;/'
plant check-team-flag-not-set     's/^  g_reward_screen=a.in_reward_phase;party_open(&a,S.party,S.n,&ev);/  party_open(\&a,S.party,S.n,\&ev);/'
plant battle-screen-edits         's/^  if (S.bt || !g_run_mut || slot < 0/  if (!g_run_mut || slot < 0/'
# what a swap does
plant swap-not-in-the-run         's/^  if (!edit_target(slot, &storage) || !gc_run_swap_moves(g_run_mut, storage, a, b)) return;/  if (!edit_target(slot, \&storage)) return;/'
plant swap-not-in-the-list        's/^  S.party\[slot\].moves\[b\] = t;/  ;/'
plant swap-slot-is-storage        's/^  \*storage = storage_at(slot);/  *storage = slot;/'
# what a forget does
plant forget-not-in-the-run       's/^  if (!edit_target(slot, &storage) || !gc_run_forget_move(g_run_mut, storage, idx)) return;/  if (!edit_target(slot, \&storage)) return;/'
plant forget-list-not-shifted     's/^  for (int i = idx; i + 1 < m->nmoves; i++) m->moves\[i\] = m->moves\[i + 1\];/  ;/'
plant forget-list-count-stays     's/^  m->nmoves--;/  ;/'
plant forget-wrong-move           's/gc_run_forget_move(g_run_mut, storage, idx)/gc_run_forget_move(g_run_mut, storage, 0)/'
plant events-not-given            's/static const summary_events ev = {sum_close, sum_swap, NULL, NULL, sum_item_info, sum_forget};/static const summary_events ev = {sum_close, sum_swap, NULL, NULL, sum_item_info, NULL};/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

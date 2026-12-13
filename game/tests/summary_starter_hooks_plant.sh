#!/bin/sh
# The calls that give the Summary screen its candy row (summary_starter.h): show party_item_test and history_screen_test can fail. Each plant takes one call out of, or
# changes one call in, a copy of source/party_screen.c (the Summary opened from the party, the learn-move dialog's) or source/history_screen.c (the run history's),
# rebuilds the test with it and runs it; every copy must fail.
# Usage: tests/summary_starter_hooks_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/summary-starter-hooks-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
cd "$HERE"
# plant NAME SOURCE-FILE TEST-VARIABLE SED-EXPRESSION; the test is built from the Makefile's source list with the copy named in place of the real file
plant() {
  NAME=$1; F=$2; T=$3; EXPR=$4
  cp "$HERE/../source/$F" "$WORK/$F"
  sed -i "$EXPR" "$WORK/$F"
  n=$(diff "$HERE/../source/$F" "$WORK/$F" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  if [ "$T" = party_item_test ]; then V=PARTY_ITEM_SRCS; else V=HIST_SCREEN_SRCS; fi
  SRCS=$(make -s -C "$HERE" -pn "build/$T" 2>/dev/null | sed -n "s/^$V := //p")
  [ -n "$SRCS" ] || { echo "cannot read $V from the Makefile"; exit 2; }
  RS=$(echo "$SRCS" | sed "s#\.\./source/$F#$WORK/$F#")
  make -s -B -C "$HERE" "$V=$RS" "build/$T" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; timeout 300 "build/$T" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
}
P=party_screen.c; PT=party_item_test; H=history_screen.c; HT=history_screen_test
plant party-not-filled           $P $PT 's/^  summary_fill_starters(S.party, S.n, g_run ? g_run->sys : NULL);.*/  ;/'
plant party-one-short            $P $PT 's/^  summary_fill_starters(S.party, S.n, g_run/  summary_fill_starters(S.party, S.n - 1, g_run/'
plant party-no-system-data       $P $PT 's/^  summary_fill_starters(S.party, S.n, g_run ? g_run->sys : NULL);/  summary_fill_starters(S.party, S.n, NULL);/'
plant party-no-system-data-null  $P $PT 's/^  summary_fill_starters(S.party, S.n, g_run ? g_run->sys : NULL);/  summary_fill_starters(S.party, S.n, g_run->sys);/'
plant party-after-the-summary    $P $PT '/^  summary_fill_starters(S.party, S.n, g_run ? g_run->sys : NULL);/d
/^  summary_open(&a, &ev);/a\  summary_fill_starters(S.party, S.n, g_run ? g_run->sys : NULL);'
plant learn-not-filled           $P $PT 's/^  summary_fill_starters(L.party, L.n, g_run ? g_run->sys : NULL);.*/  ;/'
plant learn-one-short            $P $PT 's/^  summary_fill_starters(L.party, L.n, g_run/  summary_fill_starters(L.party, L.n - 1, g_run/'
plant learn-no-system-data       $P $PT 's/^  summary_fill_starters(L.party, L.n, g_run ? g_run->sys : NULL);/  summary_fill_starters(L.party, L.n, NULL);/'
plant learn-the-party-screens    $P $PT 's/^  summary_fill_starters(L.party, L.n, g_run/  summary_fill_starters(S.party, L.n, g_run/'
plant history-not-filled         $H $HT 's/^  summary_fill_starters(H.sum, e->n_party, sysd_get());.*/  ;/'
plant history-one-short          $H $HT 's/^  summary_fill_starters(H.sum, e->n_party, sysd_get());/  summary_fill_starters(H.sum, e->n_party - 1, sysd_get());/'
plant history-no-system-data     $H $HT 's/^  summary_fill_starters(H.sum, e->n_party, sysd_get());/  summary_fill_starters(H.sum, e->n_party, NULL);/'
plant history-after-the-summary  $H $HT '/^  summary_fill_starters(H.sum, e->n_party, sysd_get());/d
/^  summary_open(&a, &ev);/a\  summary_fill_starters(H.sum, e->n_party, sysd_get());'
make -s -B -C "$HERE" build/party_item_test build/history_screen_test >/dev/null 2>&1   # leave the real builds behind
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

#!/bin/sh
# The run driver's achievement hooks, upstream's side: show achv_hooks_test can fail. Each plant changes one line of a copy of source/achv_hooks.c, rebuilds the
# test with it and runs it; every copy must fail (a non-zero exit: the test's own, or the sanitizers').
# Usage: tests/achv_hooks_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/achv-hooks-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
make -s -C "$HERE" build/ptx_core.a >/dev/null 2>&1 || { echo "the core library doesn't build"; exit 2; }
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/achv_hooks.c" "$WORK/achv_hooks.c"
  sed -i "$EXPR" "$WORK/achv_hooks.c"
  n=$(diff "$HERE/../source/achv_hooks.c" "$WORK/achv_hooks.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" AHK_SRC="$WORK/achv_hooks.c" AHK_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-120)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
plant watch-notes-nothing        's/  for (int i = 0; i < GC_UACHV_COUNT; i++) H.up_seen\[i\] = gc_up_achv_unlocked(sys, i);/  H.up_seen[0] = 0;/'
plant watch-not-marked           's/  H.watching = true;/  H.watching = false;/'
plant first-screen-notes-nothing 's/^    ach_watch(sys); \/\* no start was told.*$/    \/\* no start was told \*\//'
plant first-screen-notes-empty   's/^    ach_watch(sys); \/\* no start was told.*$/    memset(H.up_seen, 0, sizeof H.up_seen); H.watching = true;/'
plant seven-are-told             's/ \&\& gc_up_achv_slot(i) > GC_ACHV_100_RIBBONS \&\& H.nq < QUEUE) {/ \&\& H.nq < QUEUE) {/'
plant seven-and-one-skipped      's/gc_up_achv_slot(i) > GC_ACHV_100_RIBBONS/gc_up_achv_slot(i) > GC_ACHV_100_RIBBONS + 1/'
plant six-skipped                's/gc_up_achv_slot(i) > GC_ACHV_100_RIBBONS/gc_up_achv_slot(i) >= GC_ACHV_100_RIBBONS/'
plant told-again                 's/    H.up_seen\[i\] = now;/    H.up_seen[i] = H.up_seen[i];/'
plant told-when-seen             's/    if (now \&\& !H.up_seen\[i\] \&\&/    if (now \&\&/'
plant told-when-locked           's/    if (now \&\& !H.up_seen\[i\] \&\&/    if (!now \&\& !H.up_seen[i] \&\&/'
plant id-is-the-index            's/      H.q\[H.nq++\] = (uint16_t)(GC_ACHV_COUNT + i);/      H.q[H.nq++] = (uint16_t)i;/'
plant id-is-off-by-one           's/      H.q\[H.nq++\] = (uint16_t)(GC_ACHV_COUNT + i);/      H.q[H.nq++] = (uint16_t)(GC_ACHV_COUNT + i + 1);/'
plant no-write-asked             's/      fresh = true;/      fresh = false;/'
plant watch-after-screen         's/  bool changed = watch_upstream(sys); .*/  bool changed = false;/'
plant watch-only-on-command      's/  bool changed = watch_upstream(sys); \/\*/  bool changed = kind == GC_SCREEN_COMMAND ? watch_upstream(sys) : false; \/*/'
plant queue-cap-is-one           's/    if (now \&\& !H.up_seen\[i\] \&\& gc_up_achv_slot(i) > GC_ACHV_100_RIBBONS \&\& H.nq < QUEUE) {/    if (now \&\& !H.up_seen[i] \&\& gc_up_achv_slot(i) > GC_ACHV_100_RIBBONS \&\& H.nq < 1) {/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

#!/bin/sh
# The list of Daily Runs won: show daily_clears_test can fail. Each plant changes one line of a copy of source/daily_clears.c, rebuilds the test with it and
# runs it; every copy must fail (a non-zero exit: the test's own, or the sanitizers').
# Usage: tests/daily_clears_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/daily-clears-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/daily_clears.c" "$WORK/daily_clears.c"
  sed -i "$EXPR" "$WORK/daily_clears.c"
  n=$(diff "$HERE/../source/daily_clears.c" "$WORK/daily_clears.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" DCL_OWN="daily_clears_test.c $WORK/daily_clears.c \$(APP)/source/save.c" build/daily_clears_test >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$HERE/build/daily_clears_test" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-120)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$HERE/build/daily_clears_test"
}
plant marks-twice                's/if (!valid(seed) || dc_cleared(seed)) return false;/if (!valid(seed)) return false;/'
plant write-failure-ignored      's/  if (do_write(buf, len) != SAVE_OK) return false;/  do_write(buf, len);/'
plant oldest-is-not-dropped      's/  const int drop = D.n >= DC_MAX ? 1 : 0;/  const int drop = 0;/'
plant newest-is-dropped          's/  for (int i = drop; i < D.n; i++) {/  for (int i = 0; i < D.n - drop; i++) {/'
plant space-is-a-seed            's/(unsigned char)s\[i\] < 33/(unsigned char)s[i] < 32/'
plant too-long-is-a-seed         '0,/if (n == 0 || n > DC_SEED_MAX) return false;/s//if (n == 0 || n > DC_SEED_MAX + 2) return false;/'
plant bad-lines-are-kept         's/      if (valid(line) \&\& D.n < DC_MAX) {/      if (D.n < DC_MAX) {/'
plant empty-is-a-seed            '0,/if (n == 0 || n > DC_SEED_MAX) return false;/s//if (n > DC_SEED_MAX) return false;/'
plant list-not-read              's/  if (do_read(\&text, \&len, \&backup) != SAVE_OK || !text) return;/  return;/'
plant cleared-matches-prefix     's/    if (!strcmp(D.seed\[i\], seed)) return true;/    if (!strncmp(D.seed[i], seed, strlen(seed))) return true;/'
plant write-forgets-new-seed     's/  memcpy(D.seed\[D.n++\], seed, n + 1);/  D.n += 0;/'
plant begin-any-mode             's/  run->daily_cleared_before = run->run.mode == GAME_MODES_DAILY \&\& seed_text(run, seed) \&\& dc_cleared(seed);/  run->daily_cleared_before = seed_text(run, seed) \&\& dc_cleared(seed);/'
plant won-any-mode               's/  return run->run.mode == GAME_MODES_DAILY \&\& seed_text(run, seed) \&\& dc_mark(seed);/  return seed_text(run, seed) \&\& dc_mark(seed);/'
plant begin-sets-nothing         's/  run->daily_cleared_before = run->run.mode == GAME_MODES_DAILY \&\& seed_text(run, seed) \&\& dc_cleared(seed);/  run->daily_cleared_before = false;/'
plant seed-text-drops-a-char     's/    out\[i\] = (char)c;/    out[i] = (char)(c + (i == n - 1));/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

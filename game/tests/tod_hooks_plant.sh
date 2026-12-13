#!/bin/sh
# The run driver's call to the time-of-day widget (tod_widget.h): show runtest can fail. Each plant changes the one tod_set call of a copy of source/run_screen.c
# (taken out, given the wrong wave, the wrong biome, no wave cycle offset, skipped for a loaded run's scene), rebuilds runtest with it and plays runs (the loading
# one with saves and resumes); every copy must fail.
# Usage: tests/tod_hooks_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/tod-hooks-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
cd "$HERE"
# the objects the real build links, with run_screen.c named from the copy
SRCS=$(make -s -C "$HERE" -pn build/runtest 2>/dev/null | sed -n 's/^RUN_SRCS := //p')
[ -n "$SRCS" ] || { echo "cannot read RUN_SRCS from the Makefile"; exit 2; }
plant() {
  NAME=$1; MODE=$2
  cp "$HERE/../source/run_screen.c" "$WORK/run_screen.c"
  python3 - "$NAME" "$WORK/run_screen.c" <<'PY'
import sys
n, p = sys.argv[1], sys.argv[2]
s = open(p).read()
CALL = '  tod_set(pr_run_get_time_of_day((int)w->b,(int)w->a,G.run.wave_cycle_offset));'
assert CALL in s
new = {
  'no-call': '  //tod_set(pr_run_get_time_of_day((int)w->b,(int)w->a,G.run.wave_cycle_offset));',
  'wave-plus-one': '  tod_set(pr_run_get_time_of_day((int)w->b,(int)w->a+1,G.run.wave_cycle_offset));',
  'wave-and-biome-swapped': '  tod_set(pr_run_get_time_of_day((int)w->a,(int)w->b,G.run.wave_cycle_offset));',
  'no-cycle-offset': '  tod_set(pr_run_get_time_of_day((int)w->b,(int)w->a,0));',
  'skipped-when-loaded': '  if(!loaded)tod_set(pr_run_get_time_of_day((int)w->b,(int)w->a,G.run.wave_cycle_offset));',
}[n]
s = s.replace(CALL, new, 1)
open(p, 'w').write(s)
PY
  cmp -s "$HERE/../source/run_screen.c" "$WORK/run_screen.c" && { echo "$NAME: the change didn't apply"; exit 2; }
  RS=$(echo "$SRCS" | sed "s#\.\./source/run_screen\.c#$WORK/run_screen.c#")
  CPPFLAGS="-I$HERE/../source" make -s -B -C "$HERE" RUN_SRCS="$RS" build/runtest >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0
  if [ "$MODE" = load ]; then RUNTEST_SYS=1 RUNTEST_SAVE=resume build/runtest 60 0 >"$WORK/out.txt" 2>&1 || st=$?
  else build/runtest 60 0 >"$WORK/out.txt" 2>&1 || st=$?; fi
  echo "$NAME: exit $st, $(grep -a 'time of day' "$WORK/out.txt" | head -1 | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
}
plant no-call run
plant wave-plus-one run
plant wave-and-biome-swapped run
plant no-cycle-offset run
plant skipped-when-loaded load
make -s -B -C "$HERE" build/runtest >/dev/null 2>&1   # leave the real build behind
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

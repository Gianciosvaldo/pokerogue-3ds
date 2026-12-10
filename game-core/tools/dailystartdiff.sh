#!/bin/sh
# The start of a Daily Run (TitlePhase.initDailyRun: the starters, their moves, their held items, the starting items, the starting biome) against the pinned
# upstream, one seed per call: the producer runs the real initDailyRun for each daily seed; the comparator replays the trace through gc_daily_make and
# gc_run_start_daily.
# usage: tools/dailystartdiff.sh <upstream checkout> [N=200] [seed=777]
set -eu
UP=${1:?pinned upstream dir}; N=${2:-200}; SEED=${3:-777}
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
UP=$(CDPATH= cd -- "$UP" && pwd)
NODE=${NODE:-node}; BUILD=${BUILD:-$HERE/build}
case "$("$NODE" --version)" in v22.*) ;; *) echo 'Node 22 required' >&2; exit 2;; esac
[ "$(git -C "$UP" rev-parse HEAD)" = 8555c08c823b856cbec4eb99ca84ea52a955836d ] || { echo 'Wrong upstream pin' >&2; exit 2; }
make -s -j2 -C "$HERE" BUILD="$BUILD" "$BUILD/daily_start_diff_test" 2>&1 | grep -v 'Makefile:' || true
mkdir -p "$UP/test/tests/zz-dump"
cp "$HERE/tests/daily-start.producer.test.ts" "$UP/test/tests/zz-dump/"
TRACE=${GC_DAILY_OUT:-$BUILD/daily-start-$SEED.txt}
rm -f "$TRACE"
(cd "$UP" && GC_DAILY_N="$N" GC_DAILY_SEED="$SEED" GC_DAILY_OUT="$TRACE" "$NODE" node_modules/vitest/vitest.mjs run --maxWorkers=1 test/tests/zz-dump/daily-start.producer.test.ts)
"$BUILD/daily_start_diff_test" "$TRACE"

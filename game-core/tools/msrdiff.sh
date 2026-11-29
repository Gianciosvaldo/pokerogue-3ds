#!/bin/sh
# Challenge Mode's Moveset Randomizer (learnsets, starters) against the pinned upstream, one seed per call: the producer runs the real
# Species.getLevelMoves, Pokemon.getLevelMoves and SelectStarterPhase.initBattle in a Challenge Mode game mode on random run seeds; the
# comparator replays the trace through game-core.
# usage: tools/msrdiff.sh <upstream checkout> [N=200] [seed=777]
set -eu
UP=${1:?pinned upstream dir}; N=${2:-200}; SEED=${3:-777}
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
UP=$(CDPATH= cd -- "$UP" && pwd)
NODE=${NODE:-node}; BUILD=${BUILD:-$HERE/build}
case "$("$NODE" --version)" in v22.*) ;; *) echo 'Node 22 required' >&2; exit 2;; esac
[ "$(git -C "$UP" rev-parse HEAD)" = 8555c08c823b856cbec4eb99ca84ea52a955836d ] || { echo 'Wrong upstream pin' >&2; exit 2; }
make -s -j2 -C "$HERE" BUILD="$BUILD" "$BUILD/moveset_randomizer_diff_test"
mkdir -p "$UP/test/tests/zz-dump"
cp "$HERE/tests/moveset-randomizer.producer.test.ts" "$UP/test/tests/zz-dump/"
TRACE=${GC_MSR_OUT:-$BUILD/msr-$SEED.txt}
rm -f "$TRACE"
(cd "$UP" && GC_MSR_N="$N" GC_MSR_SEED="$SEED" GC_MSR_OUT="$TRACE" "$NODE" node_modules/vitest/vitest.mjs run --maxWorkers=1 test/tests/zz-dump/moveset-randomizer.producer.test.ts)
"$BUILD/moveset_randomizer_diff_test" "$TRACE"

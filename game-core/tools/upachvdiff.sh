#!/bin/sh
# Upstream's own achievements (src/system/achv.ts: the amount classes, the tiers and every ChallengeAchv for EVERY combination of the ten challenges'
# values, 328,320 of them) against the pinned upstream: the producer runs the real validate() of each achievement; the comparator replays the trace
# through gc_up_achv.
# usage: tools/upachvdiff.sh <upstream checkout>
set -eu
UP=${1:?pinned upstream dir}
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
UP=$(CDPATH= cd -- "$UP" && pwd)
NODE=${NODE:-node}; BUILD=${BUILD:-$HERE/build}
case "$("$NODE" --version)" in v22.*) ;; *) echo 'Node 22 required' >&2; exit 2;; esac
[ "$(git -C "$UP" rev-parse HEAD)" = 8555c08c823b856cbec4eb99ca84ea52a955836d ] || { echo 'Wrong upstream pin' >&2; exit 2; }
make -s -j2 -C "$HERE" BUILD="$BUILD" "$BUILD/up_achv_diff_test" 2>&1 | grep -v 'Makefile:' || true
mkdir -p "$UP/test/tests/zz-dump"
cp "$HERE/tests/up-achv.producer.test.ts" "$UP/test/tests/zz-dump/"
TRACE=${GC_UACHV_OUT:-$BUILD/up-achv.txt}
rm -f "$TRACE"
(cd "$UP" && GC_UACHV_OUT="$TRACE" "$NODE" node_modules/vitest/vitest.mjs run --maxWorkers=1 test/tests/zz-dump/up-achv.producer.test.ts)
"$BUILD/up_achv_diff_test" "$TRACE"

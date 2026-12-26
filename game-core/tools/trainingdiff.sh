#!/bin/sh
# Slumbering Training Session (src/gc_training.c) against the pinned upstream: the real encounter's three options on random parties, compared by tests/mystery_training_diff_test.c: onInit's boss config, the fight (boss, status, moves, items, start-of-battle Snore, rewards, run RNG), the rest and the steal.
# The checkout of the encounter overlay (battle-core/tools/BALANCE-OVERLAY.md) follows upstream 1.12.3.0's rule: a fusion cannot be trained, and that is what the comparator expects in
# every mode but Classic (Fusion). For Classic (Fusion), which follows the pin's encounter, run it on the same checkout with src/data/mystery-encounters/encounters/training-session-encounter.ts
# as the PIN has it (plus the Ability Randomizer's disallow line, that overlay's) and GC_TRN_FUSION_MODE=1: the trace says `M 1`, fused Pokemon are picked and trained, and the fusion half's
# ability, its starter data and its form are compared too. tools/trainingplant.sh takes both traces.
# usage: tools/trainingdiff.sh <upstream checkout> [N=400] [seed=777]
set -eu
UP=${1:?pinned upstream dir}; N=${2:-400}; SEED=${3:-777}
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
UP=$(CDPATH= cd -- "$UP" && pwd)
NODE=${NODE:-node}; BUILD=${BUILD:-$HERE/build}
case "$("$NODE" --version)" in v22.*) ;; *) echo 'Node 22 required' >&2; exit 2;; esac
[ "$(git -C "$UP" rev-parse HEAD)" = 8555c08c823b856cbec4eb99ca84ea52a955836d ] || { echo 'Wrong upstream pin' >&2; exit 2; }
make -s -j2 -C "$HERE" BUILD="$BUILD" "$BUILD/mystery_training_diff_test"
mkdir -p "$UP/test/tests/zz-dump"
cp "$HERE/tests/mystery-training.producer.test.ts" "$UP/test/tests/zz-dump/"
TRACE=${GC_MYS_OUT:-$BUILD/training-$SEED.txt}
rm -f "${TRACE%.txt}-training.txt"
(cd "$UP" && GC_TRN_N="$N" GC_MYS_SEED="$SEED" GC_MYS_OUT="$TRACE" "$NODE" node_modules/vitest/vitest.mjs run --maxWorkers=1 test/tests/zz-dump/mystery-training.producer.test.ts)
"$BUILD/mystery_training_diff_test" "${TRACE%.txt}-training.txt"

#!/bin/sh
# In-battle healing with the Healing Charm (battle-core pr_heal_amount) against the pinned upstream's PokemonHealPhase.getHealAmount: random heals, maximum
# HPs, preventFullHeal, charm stacks and both sides, replayed by tests/healing_charm_test.c.
# usage: tools/healdiff.sh <upstream checkout> [N=5000] [seed=777]
set -eu
UP=${1:?pinned upstream dir}; N=${2:-5000}; SEED=${3:-777}
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
UP=$(CDPATH= cd -- "$UP" && pwd)
NODE=${NODE:-node}; BUILD=${BUILD:-$HERE/build}
case "$("$NODE" --version)" in v22.*) ;; *) echo 'Node 22 required' >&2; exit 2;; esac
[ "$(git -C "$UP" rev-parse HEAD)" = 8555c08c823b856cbec4eb99ca84ea52a955836d ] || { echo 'Wrong upstream pin' >&2; exit 2; }
make -s -j2 -C "$HERE" BUILD="$BUILD" "$BUILD/healing_charm_test"
mkdir -p "$UP/test/tests/zz-dump"
cp "$HERE/tests/healcharm.producer.test.ts" "$UP/test/tests/zz-dump/"
TRACE=${GC_HEAL_OUT:-$BUILD/healcharm-$SEED.txt}
rm -f "$TRACE"
(cd "$UP" && DIFF_N="$N" DIFF_SEED="$SEED" DIFF_OUT="$TRACE" "$NODE" node_modules/vitest/vitest.mjs run --maxWorkers=1 test/tests/zz-dump/healcharm.producer.test.ts >/dev/null)
"$BUILD/healing_charm_test" "$TRACE"

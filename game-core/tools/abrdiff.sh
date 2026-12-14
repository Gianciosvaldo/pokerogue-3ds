#!/bin/sh
# Challenge Mode's Ability Randomizer against upstream, one seed per call: the producer runs the real PokemonSpeciesForm.getAbility,
# PokemonSpecies.getPassiveAbility, Pokemon.getAbility / getPassiveAbility, GameData.getSpeciesStarterValue and SelectStarterPhase.initBattle in a
# Challenge Mode game mode on random run seeds; the comparator replays the trace through game-core and battle-core.
# The upstream is the pin (8555c08) with battle-core/tools/balance-overlay-1.12.3.0.patch and battle-core/tools/ability-randomizer-overlay-1.12.3.0.patch
# applied (git apply, in that order, in a scratch checkout; BALANCE-OVERLAY.md): the pin has no such challenge.
# usage: tools/abrdiff.sh <upstream checkout> [N=100] [seed=777]
set -eu
UP=${1:?pinned upstream dir with the overlays}; N=${2:-100}; SEED=${3:-777}
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
UP=$(CDPATH= cd -- "$UP" && pwd)
NODE=${NODE:-node}; BUILD=${BUILD:-$HERE/build}
case "$("$NODE" --version)" in v22.*) ;; *) echo 'Node 22 required' >&2; exit 2;; esac
[ "$(git -C "$UP" rev-parse HEAD)" = 8555c08c823b856cbec4eb99ca84ea52a955836d ] || { echo 'Wrong upstream pin' >&2; exit 2; }
grep -q ABILITY_RANDOMIZER "$UP/src/enums/challenges.ts" || { echo 'The upstream has no Ability Randomizer: apply the overlay patches' >&2; exit 2; }
make -s -j2 -C "$HERE" BUILD="$BUILD" "$BUILD/ability_randomizer_diff_test"
mkdir -p "$UP/test/tests/zz-dump"
cp "$HERE/tests/ability-randomizer.producer.test.ts" "$UP/test/tests/zz-dump/"
TRACE=${GC_ABR_OUT:-$BUILD/abr-$SEED.txt}
rm -f "$TRACE"
(cd "$UP" && GC_ABR_N="$N" GC_ABR_SEED="$SEED" GC_ABR_OUT="$TRACE" "$NODE" node_modules/vitest/vitest.mjs run --maxWorkers=1 test/tests/zz-dump/ability-randomizer.producer.test.ts)
"$BUILD/ability_randomizer_diff_test" "$TRACE"

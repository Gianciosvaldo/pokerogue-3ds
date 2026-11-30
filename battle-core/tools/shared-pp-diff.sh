#!/bin/sh
# PokemonMove objects that fill more than one moveset slot (the Moveset Randomizer's wave 200 Eternatus): replays the real classes' states and operations through battle-core.
# Usage: tools/shared-pp-diff.sh <pinned upstream> [N] [seed]
set -eu
UP=${1:?pinned upstream}; N=${2:-4000}; SEED=${3:-777}
HERE=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
UP=$(CDPATH= cd -- "$UP" && pwd)
[ "$(git -C "$UP" rev-parse HEAD)" = 8555c08c823b856cbec4eb99ca84ea52a955836d ] || exit 2
git -C "$UP" diff --quiet || exit 2
case "$(node --version)" in v22.*) ;; *) exit 2 ;; esac
make -s -C "$HERE" -j2 build/shared-pp-test
mkdir -p "$UP/test/tests/zz-dump"
cp "$HERE/tests/shared-pp.producer.test.ts" "$UP/test/tests/zz-dump/"
TRACE="$HERE/build/shared-pp-$SEED.txt"
(cd "$UP" && SHARED_PP_N="$N" SHARED_PP_SEED="$SEED" SHARED_PP_OUT="$TRACE" node node_modules/vitest/vitest.mjs run test/tests/zz-dump/shared-pp.producer.test.ts --maxWorkers=1) > "$HERE/build/shared-pp-source-$SEED.log" 2>&1
"$HERE/build/shared-pp-test" "$TRACE"

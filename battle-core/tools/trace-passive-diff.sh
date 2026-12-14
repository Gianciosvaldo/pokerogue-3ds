#!/bin/sh
# Trace as an ability and as a passive against upstream 1.12.3.0's change (a47918151). The pin has no passive Trace: run this in a scratch checkout of
# the pin with battle-core/tools/balance-overlay-1.12.3.0.patch and battle-core/tools/trace-passive-overlay-1.12.3.0.patch applied (git apply, in that
# order; BALANCE-OVERLAY.md). usage: tools/trace-passive-diff.sh <upstream checkout> [seed=777] [cases=24576]
set -eu
UP=${1:?pinned upstream checkout with the overlays}; SEED=${2:-777}; N=${3:-24576}
HERE=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
UP=$(CDPATH= cd -- "$UP" && pwd)
test "$(git -C "$UP" rev-parse HEAD)" = 8555c08c823b856cbec4eb99ca84ea52a955836d
grep -q targetAbilityId "$UP/src/data/abilities/ab-attrs.ts" || { echo 'The upstream lacks the Trace passive change: apply the overlay patches' >&2; exit 2; }
test "$(node -p 'process.versions.node.split(".")[0]')" = 22
make -s -C "$HERE" build/trace-passive-test
mkdir -p "$UP/test/tests/zz-dump"
python3 "$HERE/tools/build-trace-passive-proof.py" "$UP/test/tests/zz-dump/trace-passive.producer.test.ts"
RAW=${TRACE_PASSIVE_OUT:-"$HERE/build/trace-passive-$SEED.txt"}
(cd "$UP" && NODE_OPTIONS=--max-old-space-size=4096 TRACE_PASSIVE_SEED="$SEED" TRACE_PASSIVE_N="$N" TRACE_PASSIVE_OUT="$RAW" node node_modules/vitest/vitest.mjs run test/tests/zz-dump/trace-passive.producer.test.ts --maxWorkers=1)
TURNTEST_LOCALES="$UP/locales/en" "$HERE/build/trace-passive-test" "$RAW"

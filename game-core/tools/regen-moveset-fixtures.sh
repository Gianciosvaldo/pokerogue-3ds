#!/bin/sh
# Regenerate the fixtures that hold what upstream's own moveset generator makes (wild, wild boss, fused boss, constructor finish, Weird Dream) from a scratch
# upstream tree that has the 1.12.3.0 moveset generator (battle-core/tools/BALANCE-OVERLAY.md, "Moveset generator overlay"). Each producer runs in the tree
# (Node 22), its output is compressed into tests/fixtures, and the builders write the .inc files the host tests include.
# usage: tools/regen-moveset-fixtures.sh <upstream checkout>
set -eu
UP=${1:?upstream checkout}
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
UP=$(CDPATH= cd -- "$UP" && pwd)
NODE=${NODE:-node}
case "$("$NODE" --version)" in v22.*) ;; *) echo 'Node 22 required' >&2; exit 2;; esac
FX=$HERE/tests/fixtures
TMP=$(mktemp -d); trap 'rm -rf "$TMP"' EXIT
D=$UP/test/tests/zz-regen; rm -rf "$D"; mkdir -p "$D"
run() {   # run <producer name> VAR=value ...
  P=$1; shift
  cp "$HERE/tests/$P.producer.test.ts" "$D/$P.test.ts"
  (cd "$UP" && env "$@" "$NODE" node_modules/vitest/vitest.mjs run --maxWorkers=1 "test/tests/zz-regen/$P.test.ts" > "$TMP/$P.log" 2>&1) || { tail -30 "$TMP/$P.log"; exit 1; }
}
pack() { gzip -9 -n -c "$1" > "$2"; }
gzip -dc "$FX/wild-movesets.legacy-inputs.json.gz" > "$TMP/legacy-inputs.json"
# the retained producers replay the rows of the legacy inputs that the committed retained fixtures hold (by kind and index, in input order)
python3 - "$FX" "$TMP" <<'PY'
import gzip, json, sys
fx, tmp = sys.argv[1:]
inputs = json.load(open(tmp + '/legacy-inputs.json'))
for fixture, out in (('wild-movesets.legacy-native', 'wild-inputs.json'), ('wild-boss-movesets.retained', 'boss-inputs.json')):
    held = {(r['kind'], r['index']) for r in json.loads(gzip.decompress(open(f'{fx}/{fixture}.json.gz', 'rb').read()))['rows']}
    json.dump([r for r in inputs if (r['kind'], r['index']) in held], open(f'{tmp}/{out}', 'w'), separators=(',', ':'))
PY

run wild-movesets FUSED_MOVESET_OUT="$TMP/wild.json"
pack "$TMP/wild.json" "$FX/wild-movesets.native.json.gz"
run wild-movesets-retained LEGACY_MOVESET_INPUT="$TMP/wild-inputs.json" LEGACY_MOVESET_OUT="$TMP/wild-legacy.json"
pack "$TMP/wild-legacy.json" "$FX/wild-movesets.legacy-native.json.gz"
python3 "$HERE/tools/build-wild-movesets-proof.py" "$TMP/wild.json" "$TMP/wild-legacy.json" "$TMP/legacy-inputs.json" "$FX/wild-movesets.native.inc"

run wild-boss-movesets BOSS_MOVESET_OUT="$TMP/boss.json"
pack "$TMP/boss.json" "$FX/wild-boss-movesets.constructors.json.gz"
run wild-boss-movesets-retained LEGACY_MOVESET_INPUT="$TMP/boss-inputs.json" LEGACY_MOVESET_OUT="$TMP/boss-retained.json"
pack "$TMP/boss-retained.json" "$FX/wild-boss-movesets.retained.json.gz"
python3 "$HERE/tools/build-wild-boss-movesets-proof.py" "$TMP/boss.json" "$TMP/boss-retained.json" "$TMP/legacy-inputs.json" "$FX/wild-boss-movesets.native.inc"

# the rows the pinned clean factory answered (legacy flag): what upstream's generator makes for them is what tests/enemy_moveset_test.c compares with
python3 - "$TMP" <<'PY'
import json, sys
tmp = sys.argv[1]
inputs = [r for r in json.load(open(tmp + '/legacy-inputs.json')) if r['legacy']]
json.dump([r for r in inputs if not r['input']['boss']], open(tmp + '/adapter-wild-inputs.json', 'w'), separators=(',', ':'))
json.dump([r for r in inputs if r['input']['boss']], open(tmp + '/adapter-boss-inputs.json', 'w'), separators=(',', ':'))
PY
run wild-movesets-retained LEGACY_MOVESET_INPUT="$TMP/adapter-wild-inputs.json" LEGACY_MOVESET_OUT="$TMP/adapter-wild.json"
run wild-boss-movesets-retained LEGACY_MOVESET_INPUT="$TMP/adapter-boss-inputs.json" LEGACY_MOVESET_OUT="$TMP/adapter-boss.json"
python3 "$HERE/tools/build-adapter-legacy-native.py" "$TMP/adapter-wild.json" "$TMP/adapter-boss.json" "$TMP/legacy-inputs.json" "$FX/adapter-legacy.native.inc"

run fusion-power-focused FOCUSED_FUSION_POWER_OUT="$TMP/focused.json"
run fusion-power-constructors FUSED_BOSS_OUT="$TMP/constructors.json"
pack "$TMP/focused.json" "$FX/fusion-power.focused.json.gz"
pack "$TMP/constructors.json" "$FX/fusion-power.constructors.json.gz"
python3 "$HERE/tools/build-fusion-power-proof.py" "$TMP/focused.json" "$TMP/constructors.json" "$FX/fusion-power.native.inc"
python3 "$HERE/tools/build-fused-boss-owner-proof.py" "$TMP/focused.json" "$TMP/constructors.json" "$FX/fused-boss-owner.native.inc"

run constructor-finish CONSTRUCTOR_FINISH_OUT="$TMP/finish.json"
pack "$TMP/finish.json" "$FX/constructor-finish.native.json.gz"

# Weird Dream: 120 cases, seed 777, wave 42 (the header of the fixture says V 1 120)
run mystery-weird GC_W=42 GC_WD_N=120 GC_MYS_SEED=777 GC_MYS_OUT="$TMP/weird.txt"
pack "$TMP/weird-weird.txt" "$FX/mystery-weird.native.txt.gz"
rm -rf "$D"
echo regenerated

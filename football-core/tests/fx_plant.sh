#!/bin/sh
# One dive is one record: show fx_test can fail. Each plant changes one thing in football-core/src/football_live.c (restored afterwards, even on an interrupt), rebuilds
# fx_test and runs it; every changed copy must fail it (a non-zero exit from a test that built). The Makefile's fx-test target is the one it runs.
# Usage: football-core/tests/fx_plant.sh   (from any folder; needs the game-core libraries built, as make -C football-core test does)
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
L="$ROOT/football-core/src/football_live.c"
WORK=${WORK:-/tmp/fx-plant}
rm -rf "$WORK"; mkdir -p "$WORK"
cp "$L" "$WORK/live.orig"
restore() { cp "$WORK/live.orig" "$L"; }
trap 'restore' EXIT
trap 'restore; exit 130' INT TERM HUP PIPE
fails=0; total=0
plant() { # name file old new
  NAME=$1; FILE=$2; OLD=$3; NEW=$4
  if [ -n "${ONLY:-}" ] && ! echo " $ONLY " | grep -q " $NAME "; then return; fi   # ONLY="name name": try just those while writing a plant
  restore
  python3 -I - "$FILE" "$OLD" "$NEW" <<'PY' || { echo "$NAME: the change didn't apply exactly once"; exit 2; }
import sys
p, old, new = sys.argv[1:4]
s = open(p).read()
if s.count(old) != 1:
    sys.exit(1)
open(p, "w").write(s.replace(old, new))
PY
  rm -rf "$WORK/build"
  make -C "$ROOT/football-core" BUILD="$WORK/build" fx-test >"$WORK/out.txt" 2>&1
  st=$?
  if grep -q 'error:' "$WORK/out.txt"; then echo "$NAME: the changed copy doesn't build"; grep 'error:' "$WORK/out.txt" | head -3; exit 2; fi
  total=$((total + 1))
  echo "$NAME: exit $st, $(grep -m1 'Assertion\|Abort\|got ' "$WORK/out.txt" | cut -c1-140)"
  [ "$st" != 0 ] || fails=$((fails + 1))
}
# A press of A while the dive lasts is the same dive (lorenzo 2026-12-22)
plant dive-every-press      "$L" 'for(unsigned i=0;i<FB_FX_COUNT;++i)if(m->fx[i].kind==FB_FX_DIVE && m->fx[i].actor==actor && m->steps-m->fx[i].step<span)return;' '(void)span;'
plant dive-any-player       "$L" 'm->fx[i].kind==FB_FX_DIVE && m->fx[i].actor==actor && m->steps' 'm->fx[i].kind==FB_FX_DIVE && m->steps'
plant dive-span-short       "$L" 'm->steps-m->fx[i].step<span)return;' 'm->steps-m->fx[i].step<span-1)return;'
plant dive-span-long        "$L" 'm->steps-m->fx[i].step<span)return;' 'm->steps-m->fx[i].step<span+1)return;'
plant dive-any-kind         "$L" 'if(kind==FB_FX_DIVE){ /* the same player' 'if(kind!=FB_FX_TACKLE){ /* the same player'
plant dive-other-kind-blocks "$L" 'm->fx[i].kind==FB_FX_DIVE && m->fx[i].actor==actor' 'm->fx[i].kind!=FB_FX_NONE && m->fx[i].actor==actor'
plant dive-span-seconds     "$L" 'const uint32_t span=(uint32_t)(FB_FX_DIVE_SECONDS/FB_LIVE_STEP+.5f);' 'const uint32_t span=(uint32_t)(FB_FX_DIVE_SECONDS/FB_LIVE_STEP);'
echo "$((total - fails)) of $total planted changes were caught"
[ "$fails" = 0 ]

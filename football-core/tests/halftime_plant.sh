#!/bin/sh
# Halftime (FootballHalftime): show halftime_test can fail. Each plant changes one thing in the engine
# (restored afterwards, even on an interrupt), rebuilds the test that covers it and runs it; every changed copy must fail it (a non-zero exit from a test that built).
# Usage: football-core/tests/halftime_plant.sh   (from any folder; needs the game-core libraries built, as make -C football-core test does)
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
SRC="$ROOT/football-core/src"
INC="$ROOT/football-core/include"
L="$SRC/football_live.c"
WORK=${WORK:-/tmp/halftime-plant}
rm -rf "$WORK"; mkdir -p "$WORK"
for f in "$L"; do cp "$f" "$WORK/$(basename "$f").orig"; done
restore() { for f in "$L"; do cp "$WORK/$(basename "$f").orig" "$f"; done; }
trap 'restore' EXIT
trap 'restore; exit 130' INT TERM HUP PIPE
fails=0; total=0
plant() { # name file old new [target]
  NAME=$1; FILE=$2; OLD=$3; NEW=$4; TARGET=${5:-halftime-test}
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
  make -C "$ROOT/football-core" BUILD="$WORK/build" "$TARGET" >"$WORK/out.txt" 2>&1
  st=$?
  if grep -q 'error:' "$WORK/out.txt"; then echo "$NAME: the changed copy doesn't build"; grep 'error:' "$WORK/out.txt" | head -3; exit 2; fi
  total=$((total + 1))
  echo "$NAME: exit $st, $(grep -m1 'Assertion\|Abort\|got ' "$WORK/out.txt" | cut -c1-140)"
  [ "$st" != 0 ] || fails=$((fails + 1))
}
plant arm-always          "$L" 'm->halftime=m->rules.quarter<3?FB_HALFTIME_ARMED:FB_HALFTIME_DONE;' 'm->halftime=m->rules.quarter<3?FB_HALFTIME_ARMED:FB_HALFTIME_ARMED;'
plant arm-never           "$L" 'm->halftime=m->rules.quarter<3?FB_HALFTIME_ARMED:FB_HALFTIME_DONE;' 'm->halftime=m->rules.quarter<3?FB_HALFTIME_DONE:FB_HALFTIME_DONE;'
plant arm-edge-late       "$L" 'm->rules.quarter<3?FB_HALFTIME_ARMED' 'm->rules.quarter<=3?FB_HALFTIME_ARMED'
plant arm-edge-early      "$L" 'm->rules.quarter<3?FB_HALFTIME_ARMED' 'm->rules.quarter<2?FB_HALFTIME_ARMED'
plant arm-null-crash      "$L" 'void football_live_halftime_arm(FootballLive *m){if(m)m->halftime' 'void football_live_halftime_arm(FootballLive *m){m->halftime'
plant waiting-too-wide    "$L" 'return m && m->halftime==FB_HALFTIME_WAITING;' 'return m && m->halftime>=FB_HALFTIME_WAITING;'
plant waiting-null-crash  "$L" 'return m && m->halftime==FB_HALFTIME_WAITING;' 'return m->halftime==FB_HALFTIME_WAITING;'
plant continue-any-state  "$L" 'if(!m || m->halftime!=FB_HALFTIME_WAITING)return false;' 'if(!m || m->halftime==FB_HALFTIME_OFF)return false;'
plant continue-null-crash "$L" 'if(!m || m->halftime!=FB_HALFTIME_WAITING)return false;' 'if(m->halftime!=FB_HALFTIME_WAITING)return false;'
plant continue-no-lineup  "$L" '    if(lineup){
        unsigned seen=0;' '    if(lineup && 0){
        unsigned seen=0;'
plant continue-null-fails "$L" '    if(lineup){
        unsigned seen=0;' '    if(!lineup)return false;
    {
        unsigned seen=0;'
plant continue-range      "$L" 'if(lineup[i]>=22 || (seen&(1u<<lineup[i])))return false;' 'if(lineup[i]>22 || (seen&(1u<<lineup[i])))return false;'
plant continue-repeat     "$L" 'if(lineup[i]>=22 || (seen&(1u<<lineup[i])))return false;' 'if(lineup[i]>=22 || (seen&0u))return false;'
plant continue-copy-first "$L" 'if(lineup[i]>=22 || (seen&(1u<<lineup[i])))return false;' 'if(lineup[i]>=22 || (seen&(1u<<lineup[i]))){memcpy(m->lineup[FB_HOME],lineup,22);return false;}'
plant continue-away       "$L" 'memcpy(m->lineup[FB_HOME],lineup,22);' 'memcpy(m->lineup[FB_AWAY],lineup,22);'
plant continue-short      "$L" 'memcpy(m->lineup[FB_HOME],lineup,22);' 'memcpy(m->lineup[FB_HOME],lineup,21);'
plant continue-not-done         "$L" '    m->halftime=FB_HALFTIME_DONE;
    begin_next(m);' '    m->halftime=FB_HALFTIME_ARMED;
    begin_next(m);'
plant continue-off              "$L" '    m->halftime=FB_HALFTIME_DONE;
    begin_next(m);' '    m->halftime=FB_HALFTIME_OFF;
    begin_next(m);'
plant continue-waits-on         "$L" '    m->halftime=FB_HALFTIME_DONE;
    begin_next(m);' '    m->halftime=FB_HALFTIME_WAITING;
    begin_next(m);'
plant wait-keeps-clock    "$L" '        if(m->halftime==FB_HALFTIME_WAITING)return; /* the half: nothing moves until continue */
' ''
plant wait-trigger-unarmed "$L" 'if(m->halftime==FB_HALFTIME_ARMED && m->rules.quarter>=3 &&' 'if(m->halftime!=FB_HALFTIME_DONE && m->rules.quarter>=3 &&'
plant wait-trigger-early  "$L" 'm->halftime==FB_HALFTIME_ARMED && m->rules.quarter>=3 &&' 'm->halftime==FB_HALFTIME_ARMED && m->rules.quarter>=2 &&'
plant wait-trigger-late   "$L" 'm->halftime==FB_HALFTIME_ARMED && m->rules.quarter>=3 &&' 'm->halftime==FB_HALFTIME_ARMED && m->rules.quarter>=4 &&'
plant wait-before-try     "$L" 'm->rules.quarter>=3 && m->after!=FB_AFTER_CONVERSION){' 'm->rules.quarter>=3){'
plant wait-only-kickoff   "$L" 'm->rules.quarter>=3 && m->after!=FB_AFTER_CONVERSION){' 'm->rules.quarter>=3 && m->after==FB_AFTER_NONE){'
plant wait-goes-on        "$L" '{m->halftime=FB_HALFTIME_WAITING;return;}' '{m->halftime=FB_HALFTIME_WAITING;}'
plant wait-state-lost     "$L" '{m->halftime=FB_HALFTIME_WAITING;return;}' '{m->halftime=FB_HALFTIME_ARMED;return;}'
plant wait-hold-skipped   "$L" 'm->dead_time+=FB_LIVE_STEP;
        if(m->dead_time>=hold){' 'm->dead_time+=FB_LIVE_STEP;
        if(m->dead_time>=hold || m->halftime==FB_HALFTIME_ARMED){'
plant continue-no-kickoff "$L" '    begin_next(m); /* the kickoff is set up now, with the lineup just given, so the screen sees the second half'"'"'s teams at once */
' ''
echo "$((total - fails)) of $total planted changes were caught"
[ "$fails" = 0 ]

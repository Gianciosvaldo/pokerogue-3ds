#!/bin/sh
# Weather and terrain: show weather_test can fail. Each plant changes one thing in football-core/src/football_weather.c or football_live.c (restored
# afterwards, even on an interrupt), rebuilds weather_test and runs it; every changed copy must fail the test (a non-zero exit from a test that built).
# Usage: football-core/tests/weather_plant.sh   (from any folder; needs the game-core libraries built, as make -C football-core test does)
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
W="$ROOT/football-core/src/football_weather.c"
L="$ROOT/football-core/src/football_live.c"
WORK=${WORK:-/tmp/weather-plant}
rm -rf "$WORK"; mkdir -p "$WORK"
cp "$W" "$WORK/weather.orig"; cp "$L" "$WORK/live.orig"
restore() { cp "$WORK/weather.orig" "$W"; cp "$WORK/live.orig" "$L"; }
trap 'restore' EXIT
trap 'restore; exit 130' INT TERM HUP PIPE
fails=0; total=0
plant() { # name file old new
  NAME=$1; FILE=$2; OLD=$3; NEW=$4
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
  make -C "$ROOT/football-core" BUILD="$WORK/build" weather-test >"$WORK/out.txt" 2>&1
  st=$?
  if grep -q 'error:' "$WORK/out.txt"; then echo "$NAME: the changed copy doesn't build"; grep 'error:' "$WORK/out.txt" | head -3; exit 2; fi
  total=$((total + 1))
  echo "$NAME: exit $st, $(grep -m1 'weather_test.c:[0-9]*: .*Assertion\|Assertion\|Abort' "$WORK/out.txt" | cut -c1-140)"
  [ "$st" != 0 ] || fails=$((fails + 1))
}
plant fastest-summoner-stays   "$W" 'else if(s0!=s1)win=s0<s1?0:1;' 'else if(s0!=s1)win=s0<s1?1:0;'
plant tie-always-first         "$W" 'else win=football_live_random(m)&1;' 'else win=0;'
plant locked-not-preferred     "$W" 'if(locked0!=locked1)win=locked0?0:1;' 'if(locked0!=locked1 && locked0==locked1)win=locked0?0:1;'
plant used-not-recorded        "$W" 'for(unsigned i=0;i<k;++i)f->used[mine[i].side]|=1u<<mine[i].o.member;' ''
plant used-not-checked         "$W" 'if((f->used[side]>>i)&1u || !football_field_ability(m->ability[side][i],&o))continue;' 'if(!football_field_ability(m->ability[side][i],&o))continue;'
plant locked-can-be-overridden "$W" 'if(o.action==FB_FIELD_SET_WEATHER && (f->locked || f->weather==o.value))continue;' 'if(o.action==FB_FIELD_SET_WEATHER && f->weather==o.value)continue;'
plant same-weather-allowed     "$W" '(f->locked || f->weather==o.value))continue;' '(f->locked))continue;'
plant cloud-nine-needs-no-weather "$W" 'if(o.action==FB_FIELD_CLEAR_WEATHER && (!f->weather || f->locked))continue;' 'if(o.action==FB_FIELD_CLEAR_WEATHER && f->locked)continue;'
plant cloud-nine-clears-terrain "$W" 'f->weather=w->o.action==FB_FIELD_CLEAR_WEATHER?FB_WEATHER_CLEAR:w->o.value;' 'f->weather=w->o.action==FB_FIELD_CLEAR_WEATHER?FB_WEATHER_CLEAR:w->o.value;if(w->o.action==FB_FIELD_CLEAR_WEATHER)f->terrain=FB_TERRAIN_NONE;'
plant half-never-ends          "$W" '(f->weather || f->terrain) && f->half!=football_weather_half(m))' '(f->weather || f->terrain) && 0)'
plant overtime-is-a-third-half "$W" 'm->rules.quarter>=3?2:1;' 'm->rules.quarter>=3?(m->rules.quarter>4?3:2):1;'
plant first-half-lasts-longer  "$W" 'm->rules.quarter>=3?2:1;' 'm->rules.quarter>=4?2:1;'
plant notes-in-wrong-order     "$W" 'const unsigned who=k==2 && i==0?1-win:k==2?win:0;' 'const unsigned who=k==2 && i==0?win:k==2?1-win:0;'
plant cpu-resets-its-own-weather "$W" 'if(o[i].action==FB_FIELD_SET_WEATHER && (!f->weather || f->weather_side!=side))' 'if(o[i].action==FB_FIELD_SET_WEATHER)'
plant cpu-never-overrides      "$W" '(!f->weather || f->weather_side!=side))return o[i].member+1u;' '(!f->weather))return o[i].member+1u;'
plant cpu-sets-terrain-first   "$W" '    for(unsigned i=0;i<n;++i)if(o[i].action==FB_FIELD_SET_WEATHER && (!f->weather || f->weather_side!=side))return o[i].member+1u;
    for(unsigned i=0;i<n;++i)if(o[i].action==FB_FIELD_SET_TERRAIN && (!f->terrain || f->terrain_side!=side))return o[i].member+1u;' '    for(unsigned i=0;i<n;++i)if(o[i].action==FB_FIELD_SET_TERRAIN && (!f->terrain || f->terrain_side!=side))return o[i].member+1u;
    for(unsigned i=0;i<n;++i)if(o[i].action==FB_FIELD_SET_WEATHER && (!f->weather || f->weather_side!=side))return o[i].member+1u;'
plant undo-keeps-the-field     "$L" 'm->field=m->undo_field;m->rules=m->undo_rules;' 'm->rules=m->undo_rules;'
plant snapshot-after-commit    "$L" '    remember_call(m);football_weather_commit(m);
    if(football_live_cpu(m,(FootballSide)(1-m->rules.offense))){' '    football_weather_commit(m);remember_call(m);
    if(football_live_cpu(m,(FootballSide)(1-m->rules.offense))){'
plant kick-calls-skip-weather  "$L" '    remember_call(m);football_weather_commit(m);
    /* The extra point' '    remember_call(m);
    /* The extra point'
plant field-not-expired        "$L" '    football_weather_expire(m);
    m->credit_count=0;' '    m->credit_count=0;'
plant pick-not-validated       "$W" 'for(unsigned i=0;i<count;++i)if(o[i].member+1u==f->pending[side]){acts[n++]=(Act){(uint8_t)side,o[i]};break;}' 'if(count)acts[n++]=(Act){(uint8_t)side,o[0]};'
echo "$((total - fails)) of $total planted changes were caught"
[ "$fails" = 0 ]

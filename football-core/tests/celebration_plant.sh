#!/bin/sh
# The touchdown celebration (football_live_fx.c) and the bases under the players (football_live_art.c): show live_art_test can fail. Each plant changes one thing in one of the
# two files (restored afterwards, even on an interrupt), rebuilds live_art_test and runs it; every changed copy must fail it (a non-zero exit from a test that built).
# Usage: football-core/tests/celebration_plant.sh   (from any folder; needs the game-core libraries built, as make -C football-core test does)
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
FX="$ROOT/game/source/football_live_fx.c"
ART="$ROOT/game/source/football_live_art.c"
WORK=${WORK:-/tmp/celebration-plant}
rm -rf "$WORK"; mkdir -p "$WORK"
cp "$FX" "$WORK/fx.orig"; cp "$ART" "$WORK/art.orig"
restore() { cp "$WORK/fx.orig" "$FX"; cp "$WORK/art.orig" "$ART"; }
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
  make -C "$ROOT/football-core" BUILD="$WORK/build" live-art-test >"$WORK/out.txt" 2>&1
  st=$?
  if grep -q 'error:' "$WORK/out.txt"; then echo "$NAME: the changed copy doesn't build"; grep 'error:' "$WORK/out.txt" | head -3; exit 2; fi
  total=$((total + 1))
  echo "$NAME: exit $st, $(grep -m1 'Assertion\|Abort\|got ' "$WORK/out.txt" | cut -c1-140)"
  [ "$st" != 0 ] || fails=$((fails + 1))
}
# who is in the pile
plant max-five            "$FX" '#define CELEBRATE_MAX 4' '#define CELEBRATE_MAX 5'
plant max-three           "$FX" '#define CELEBRATE_MAX 4' '#define CELEBRATE_MAX 3'
plant reach-far           "$FX" '#define CELEBRATE_REACH 15.0f' '#define CELEBRATE_REACH 25.0f'
plant reach-near          "$FX" '#define CELEBRATE_REACH 15.0f' '#define CELEBRATE_REACH 10.0f'
plant other-team-joins    "$FX" 'if(scorer>=22 || actor>=22 || actor==scorer || (actor<11)!=(scorer<11))return false;' 'if(scorer>=22 || actor>=22 || actor==scorer)return false;'
plant farthest-first      "$FX" '!(d<mine || (d==mine && i<actor))' '!(d>mine || (d==mine && i<actor))'
plant tie-by-higher-index "$FX" '(d==mine && i<actor)' '(d==mine && i>actor)'
# where each stands
plant side-flipped        "$FX" 'const float side=me->x>=s->x?1.f:-1.f;' 'const float side=me->x>=s->x?-1.f:1.f;'
plant depth-ignores-side  "$FX" 'if((o->x>=s->x?1.f:-1.f)==side)++depth;' '++depth;'
plant depth-never         "$FX" 'if((o->x>=s->x?1.f:-1.f)==side)++depth;' ';'
plant first-place-wide    "$FX" 'side*(21.f+12.f*(float)depth)' 'side*(31.f+12.f*(float)depth)'
plant places-overlap      "$FX" 'side*(21.f+12.f*(float)depth)' 'side*(21.f+2.f*(float)depth)'
plant rows-same           "$FX" '((depth&1)?-4.f:3.f)' '3.f'
plant toward-wrong        "$FX" '*toward=-side;' '*toward=side;'
# how they get there
plant walk-not-ground     "$FX" 'p.gx+=gx*run;p.gy+=gy*run;p.dx+=gx*run;p.dy+=gy*run;' 'p.dx+=gx*run;p.dy+=gy*run;'
plant walk-no-sprite      "$FX" 'p.gx+=gx*run;p.gy+=gy*run;p.dx+=gx*run;p.dy+=gy*run;' 'p.gx+=gx*run;p.gy+=gy*run;'
plant walk-stops-short    "$FX" 'p.gx+=gx*run;p.gy+=gy*run;p.dx+=gx*run;p.dy+=gy*run;' 'p.gx+=gx*run*.8f;p.gy+=gy*run*.8f;p.dx+=gx*run*.8f;p.dy+=gy*run*.8f;'
plant walk-too-slow       "$FX" '#define CELEBRATE_RUN_SECONDS 1.0f' '#define CELEBRATE_RUN_SECONDS 2.0f'
# the jump
plant jump-off-beat       "$FX" 'fabsf(sinf(age/CELEBRATE_HOP_SECONDS*PI_F))*clampf' 'fabsf(sinf((age-CELEBRATE_JUMP_FROM)/CELEBRATE_HOP_SECONDS*PI_F))*clampf'
plant jump-never          "$FX" 'p.dy-=13*h;p.angle+=FB_FX_TURN*toward*.16f*h;' 'p.angle+=FB_FX_TURN*toward*.16f*h;'
plant jump-too-low        "$FX" 'p.dy-=13*h;p.angle+=FB_FX_TURN*toward*.16f*h;' 'p.dy-=6*h;p.angle+=FB_FX_TURN*toward*.16f*h;'
plant jump-down           "$FX" 'p.dy-=13*h;p.angle+=FB_FX_TURN*toward*.16f*h;' 'p.dy+=13*h;p.angle+=FB_FX_TURN*toward*.16f*h;'
plant jump-no-ease-in     "$FX" 'clampf((age-CELEBRATE_JUMP_FROM)/.25f,0,1);' '1;'
plant jump-goes-on        "$FX" 'if(age>=CELEBRATE_JUMP_FROM && age<2.1f){' 'if(age>=CELEBRATE_JUMP_FROM && age<2.6f){'
# the other side
plant beaten-far-too       "$FX" 'm->actors[f->actor].y)<12){' 'm->actors[f->actor].y)<40){'
plant beaten-none          "$FX" 'm->actors[f->actor].y)<12){' 'm->actors[f->actor].y)<0){'
plant beaten-up            "$FX" 'float k=ease_out(age/.4f);p.dy+=2*k;' 'float k=ease_out(age/.4f);p.dy-=2*k;'
plant beaten-teammates     "$FX" '}else if((actor<11)!=(f->actor<11) && hypotf(' '}else if(hypotf('
# the ball
plant spike-early          "$FX" 'age>=.25f && age<1.05f){float u=(age-.25f)/.8f;' 'age>=.0f && age<1.05f){float u=(age-.25f)/.8f;'
plant spike-no-decay       "$FX" '9*(1-u)*(1-u)*fabsf(sinf(u*3*PI_F))' '9*fabsf(sinf(u*3*PI_F))'
plant spike-two-hops       "$FX" '9*(1-u)*(1-u)*fabsf(sinf(u*3*PI_F))' '9*(1-u)*(1-u)*fabsf(sinf(u*2*PI_F))'
plant spike-too-high       "$FX" '9*(1-u)*(1-u)*fabsf(sinf(u*3*PI_F))' '19*(1-u)*(1-u)*fabsf(sinf(u*3*PI_F))'
# what is drawn under them
plant shadow-stays        "$ART" 'else rect(x+gx-shadow/2,y+gy+8,shadow,4,.10f,C2D_Color32(15,50,23,220));' 'else rect(x-shadow/2,y+gy+8,shadow,4,.10f,C2D_Color32(15,50,23,220));'
plant shadow-grows-on-run "$ART" 'float lift=pose.dy-pose.gy<0?pose.gy-pose.dy:0,' 'float lift=pose.dy<0?-pose.dy:0,'
echo "$((total - fails)) of $total planted changes were caught"
[ "$fails" = 0 ]

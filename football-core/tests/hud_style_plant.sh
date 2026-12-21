#!/bin/sh
# The match's HUD in the game's window look: show live_art_test can fail. Each plant changes one thing in game/source/football_live_art.c (restored afterwards, even on an interrupt),
# rebuilds live_art_test and runs it; every changed copy must fail it (a non-zero exit from a test that built). The rules it guards: the scoreboard, the banner, the candy line and the small
# labels are a dark outline, a light edge, a thin dark line and a grey fill (colours, insets and depths in front of each other), the words white and only numbers gold, a line is drawn in
# pieces each starting where the last ended (spaces counted, not measured), and no digit of a name or a hyphen is taken for a number.
# Not planted on purpose: the 9 px width a space falls back to when the font cannot say (the host stub always answers, so it never runs there).
# Usage: football-core/tests/hud_style_plant.sh   (from any folder; needs the game-core libraries built, as make -C football-core test does)
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
A="$ROOT/game/source/football_live_art.c"
WORK=${WORK:-/tmp/hud-style-plant}
rm -rf "$WORK"; mkdir -p "$WORK"
cp "$A" "$WORK/art.orig"
restore() { cp "$WORK/art.orig" "$A"; }
trap 'restore' EXIT
trap 'restore; exit 130' INT TERM HUP PIPE
fails=0; total=0
plant() { # name old new
  NAME=$1; OLD=$2; NEW=$3
  if [ -n "${ONLY:-}" ] && ! echo " $ONLY " | grep -q " $NAME "; then return; fi   # ONLY="name name": try just those while writing a plant
  restore
  python3 -I - "$A" "$OLD" "$NEW" <<'PY' || { echo "$NAME: the change didn't apply exactly once"; exit 2; }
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
# The colours of the window and of the words
plant fill-colour        '#define HUD_FILL C2D_Color32(65,65,65,255)' '#define HUD_FILL C2D_Color32(66,66,66,255)'
plant outline-colour     '#define HUD_OUTLINE C2D_Color32(24,24,24,255)' '#define HUD_OUTLINE C2D_Color32(25,25,25,255)'
plant edge-colour        '#define HUD_EDGE C2D_Color32(178,178,178,255)' '#define HUD_EDGE C2D_Color32(170,170,170,255)'
plant line-colour        '#define HUD_LINE C2D_Color32(48,48,48,255)' '#define HUD_LINE C2D_Color32(50,50,50,255)'
plant gold-is-old-gold   '#define HUD_GOLD C2D_Color32(232,232,168,255)' '#define HUD_GOLD C2D_Color32(255,210,63,255)'
plant white-is-field     '#define HUD_WHITE C2D_Color32(248,248,248,255)' '#define HUD_WHITE C2D_Color32(238,244,234,255)'
# The window's rectangles
plant corner-uncut       'hud_rect(clip,x+1,y,w-2,h,z,HUD_OUTLINE);hud_rect(clip,x,y+1,w,h-2,z,HUD_OUTLINE);' 'hud_rect(clip,x,y,w,h,z,HUD_OUTLINE);hud_rect(clip,x,y+1,w,h-2,z,HUD_OUTLINE);'
plant edge-inset         'hud_rect(clip,x+1,y+1,w-2,h-2,z+.001f,HUD_EDGE);' 'hud_rect(clip,x+2,y+2,w-4,h-4,z+.001f,HUD_EDGE);'
plant line-inset         'hud_rect(clip,x+3,y+3,w-6,h-6,z+.002f,HUD_LINE);' 'hud_rect(clip,x+2,y+2,w-4,h-4,z+.002f,HUD_LINE);'
plant fill-inset         'hud_rect(clip,x+4,y+4,w-8,h-8,z+.003f,HUD_FILL);' 'hud_rect(clip,x+3,y+3,w-6,h-6,z+.003f,HUD_FILL);'
plant edge-same-depth    'hud_rect(clip,x+1,y+1,w-2,h-2,z+.001f,HUD_EDGE);' 'hud_rect(clip,x+1,y+1,w-2,h-2,z,HUD_EDGE);'
plant fill-behind-line   'z+.003f,HUD_FILL);' 'z+.0005f,HUD_FILL);'
plant scoreboard-clipped 'hud_window(false,0,0,400,44,.8f);' 'hud_window(true,0,0,400,44,.8f);'
plant scoreboard-deep    'hud_window(false,0,0,400,44,.8f);' 'hud_window(false,0,0,400,44,.1f);'
# The scoreboard's words
plant score-plain        'label_runs(r,score,12,4,.53f);' 'label(r,score,12,4,.53f,HUD_WHITE);'
plant score-y            'label_runs(r,score,12,4,.53f);' 'label_runs(r,score,12,2,.53f);'
plant situation-plain    'label_runs(r,situation,12,24,.40f);' 'label(r,situation,12,24,.40f,HUD_WHITE);'
plant situation-y        'label_runs(r,situation,12,24,.40f);' 'label_runs(r,situation,12,23,.40f);'
plant tag-gold           ',24,.40f,HUD_WHITE);' ',24,.40f,HUD_GOLD);'
plant tag-y              'strlen(tag)*6.5f,24,.40f,HUD_WHITE);' 'strlen(tag)*6.5f,23,.40f,HUD_WHITE);'
# The banners and labels
plant banner-plain       'label_runs(r,line,200-width/2,top+5*pop,.8f*pop);' 'label(r,line,200-width/2,top+5*pop,.8f*pop,HUD_WHITE);'
plant banner-no-window   'hud_window(true,200-width/2-14,top,width+28,36*pop,.85f);' ';'
plant candy-no-window    'hud_window(true,gx-10,gy,gw+20,24,.85f);' ';'
plant candy-name-gold    'gx+=run_at(r,name,strlen(name),gx,gy+5,.45f,HUD_WHITE);' 'gx+=run_at(r,name,strlen(name),gx,gy+5,.45f,HUD_GOLD);'
plant candy-name-split   'gx+=run_at(r,name,strlen(name),gx,gy+5,.45f,HUD_WHITE);' 'label_runs(r,name,gx,gy+5,.45f);gx+=(float)strlen(name)*16.25f*.45f;'
plant candy-gap-lost     'gx+=run_at(r,"  ",2,gx,gy+5,.45f,HUD_WHITE);' ';'
plant notice-gold        'label(r,line,200-width/2,top+8,scale,HUD_WHITE);' 'label(r,line,200-width/2,top+8,scale,HUD_GOLD);'
plant notice-no-window   'hud_window(true,200-width/2-14,top,width+28,34,.85f);' ';'
plant target-white       'label(r,n,x-3,y,.5f,HUD_GOLD);' 'label(r,n,x-3,y,.5f,HUD_WHITE);'
plant target-no-chip     'hud_chip(x-7,y,18,19,.7f);label(r,n' 'label(r,n'
plant fair-gold          'label(r,"A: FAIR CATCH",138,217,.45f,HUD_WHITE);' 'label(r,"A: FAIR CATCH",138,217,.45f,HUD_GOLD);'
plant fair-no-chip       'hud_chip(132,214,104,19,.7f);' ''
plant zap-no-chip        'hud_chip(x-width/2-4,y-1,width+8,11,.7f);' ''
# What is a number, and where each piece goes
plant sign-plus-dropped  "((*p=='+' || *p=='-') && p[1]>='0' && p[1]<='9')" "((*p=='-') && p[1]>='0' && p[1]<='9')"
plant sign-unguarded     "((*p=='+' || *p=='-') && p[1]>='0' && p[1]<='9')" "(*p=='+' || *p=='-')"
plant zero-not-a-number  "(*p>='0' && *p<='9') ||" "(*p>='1' && *p<='9') ||"
plant colon-dropped      "|| c==':' ||" "||"
plant dot-dropped        "|| c=='.';" ";"
plant number-one-digit   'while(number_char(*e))++e;' 'while(number_char(*e) && 0)++e;'
plant word-one-letter    'else while(*e && !number_at(e))++e;' 'else ++e;'
plant space-probe-wrong  'width=wg-wt;' 'width=wg;'
plant space-unscaled     'const float space=space_width(r)*scale;' 'const float space=space_width(r);'
plant lead-not-drawn     'x+(float)a*space,y,.9f,scale,scale,color);' 'x,y,.9f,scale,scale,color);'
plant lead-not-counted   'return (float)a*space+w+(float)(n-b)*space;' 'return w+(float)(n-b)*space;'
plant trail-not-counted  'return (float)a*space+w+(float)(n-b)*space;' 'return (float)a*space+w;'
plant words-behind       'x+(float)a*space,y,.9f,scale,scale,color);' 'x+(float)a*space,y,.5f,scale,scale,color);'
echo "$((total - fails)) of $total planted changes were caught"
[ "$fails" = 0 ]

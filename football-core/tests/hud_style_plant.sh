#!/bin/sh
# The match's HUD in the game's windows and fonts: show live_art_test can fail. Each plant changes one thing in game/source/football_live_art.c (restored afterwards, even on an interrupt),
# rebuilds live_art_test and runs it; every changed copy must fail it (a non-zero exit from a test that built). The rules it guards: the scoreboard, the banner and the candy line are the
# game's own windows and fonts, drawn in front of the field with the depth put back to 0; the small labels are plain boxes with the game's font in them; the words white and only numbers
# gold, a line drawn in pieces each starting where the last ended, and no digit of a name or a hyphen taken for a number.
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
# The label boxes' colours and the words'
plant fill-colour        '#define HUD_FILL C2D_Color32(65,65,65,255)' '#define HUD_FILL C2D_Color32(66,66,66,255)'
plant outline-colour     '#define HUD_OUTLINE C2D_Color32(24,24,24,255)' '#define HUD_OUTLINE C2D_Color32(25,25,25,255)'
plant edge-colour        '#define HUD_EDGE C2D_Color32(178,178,178,255)' '#define HUD_EDGE C2D_Color32(170,170,170,255)'
plant gold-is-old-gold   '#define HUD_GOLD FM_GOLD' '#define HUD_GOLD RR_RGBA(255,210,63,255)'
plant white-is-field     '#define HUD_WHITE RR_RGBA(248,248,248,255)' '#define HUD_WHITE RR_RGBA(238,244,234,255)'
# The game's windows and the depth they and the words are drawn at
plant scoreboard-deep    'hud_window(0,0,400,44,.8f);' 'hud_window(0,0,400,44,.1f);'
plant window-no-depth    'rr_set_depth(z);ui_window(x,y,w,h,WIN_NORMAL);' 'rr_set_depth(z*0);ui_window(x,y,w,h,WIN_NORMAL);'
plant text-no-depth      'rr_set_depth(z);text_draw(' 'rr_set_depth(z*0);text_draw('
plant text-depth-kept    's,&o);rr_set_depth(0);' 's,&o);'
# The scoreboard's words
plant score-y            'label_runs(score,12,6,.9f,false);' 'label_runs(score,12,4,.9f,false);'
plant score-pixel        'label_runs(score,12,6,.9f,false);' 'label_runs(score,12,6,.9f,true);'
plant situation-y        'label_runs(situation,12,small?27:23,.9f,small);' 'label_runs(situation,12,small?27:22,.9f,small);'
plant situation-never-small 'const bool small=hud_width(situation,false)>380-(tag[0]?tag_w+8:0);' 'const bool small=false;'
plant situation-ignores-tag '>380-(tag[0]?tag_w+8:0);' '>380;'
plant tag-gold           'hud_text(tag,392-tag_w,23,.9f,false,HUD_WHITE);' 'hud_text(tag,392-tag_w,23,.9f,false,HUD_GOLD);'
plant tag-y              'hud_text(tag,392-tag_w,23,' 'hud_text(tag,392-tag_w,24,'
# The banner and the candy line
plant banner-no-window   'hud_window(200-boxw/2,top,boxw,boxh,.85f);' 'if(0)hud_window(200-boxw/2,top,boxw,boxh,.85f);'
plant banner-narrow      'boxw=(width+28)*pop' 'boxw=(width+8)*pop'
plant banner-no-pop-wide 'boxw=(width+28)*pop' 'boxw=(width+28)'
plant banner-no-pop-high 'boxh=32*pop' 'boxh=32'
plant banner-text-y      'label_runs(line,200-width/2,top+boxh/2-8,' 'label_runs(line,200-width/2,top+boxh/2-6,'
plant banner-text-behind 'top+boxh/2-8,.853f,false);' 'top+boxh/2-8,.84f,false);'
plant candy-no-window    'hud_window(gx-10,gy,gw+20,24,.85f);' 'if(0)hud_window(gx-10,gy,gw+20,24,.85f);'
plant candy-name-gold    'hud_text(name,gx,gy+4,.853f,false,HUD_WHITE);' 'hud_text(name,gx,gy+4,.853f,false,HUD_GOLD);'
plant candy-gap-lost     'gap=hud_width("  ",false)' 'gap=0'
plant candy-y            'hud_text(name,gx,gy+4,' 'hud_text(name,gx,gy+5,'
plant candy-amount-plain 'label_runs(amount,gx+name_w+gap,gy+4,.853f,false);' 'hud_text(amount,gx+name_w+gap,gy+4,.853f,false,HUD_WHITE);'
# The small labels
plant target-white       'y+1,.703f,false,HUD_GOLD);' 'y+1,.703f,false,HUD_WHITE);'
plant target-off         'x+2-hud_width(n,false)/2' 'x-3-hud_width(n,false)/2'
plant target-behind      'y+1,.703f,false,HUD_GOLD);' 'y+1,.7f,false,HUD_GOLD);'
plant target-no-chip     'hud_chip(x-7,y,18,19,.7f);hud_text(n' 'hud_text(n'
plant fair-gold          '215,.703f,false,HUD_WHITE);' '215,.703f,false,HUD_GOLD);'
plant fair-off           '184-hud_width("A: FAIR CATCH",false)/2' '170-hud_width("A: FAIR CATCH",false)/2'
plant fair-no-chip       'hud_chip(132,214,104,19,.7f);' ''
plant zap-no-chip        'hud_chip(x-width/2-4,y-1,width+8,11,.7f);' ''
plant zap-colours        'a->zap==2?RR_RGBA(90,230,255,255):RR_RGBA(250,215,60,255)' 'a->zap==2?RR_RGBA(250,215,60,255):RR_RGBA(90,230,255,255)'
plant zap-emerald        'y,.723f,true,' 'y,.723f,false,'
# What is a number, and where each piece goes
plant sign-plus-dropped  "((*p=='+' || *p=='-') && p[1]>='0' && p[1]<='9')" "((*p=='-') && p[1]>='0' && p[1]<='9')"
plant sign-unguarded     "((*p=='+' || *p=='-') && p[1]>='0' && p[1]<='9')" "(*p=='+' || *p=='-')"
plant zero-not-a-number  "(*p>='0' && *p<='9') ||" "(*p>='1' && *p<='9') ||"
plant colon-dropped      "|| c==':' ||" "||"
plant dot-dropped        "|| c=='.';" ";"
plant numbers-white      'number?HUD_GOLD:HUD_WHITE' 'HUD_WHITE'
plant words-gold         'number?HUD_GOLD:HUD_WHITE' 'HUD_GOLD'
plant lead-not-counted   'x+(float)lead*hud_width(" ",small)' 'x'
plant trail-not-counted  'x+=advance;' 'x+=hud_width(piece+lead,small);(void)advance;'
plant spaces-drawn       'hud_text(piece+lead,' 'hud_text(piece,'
echo "$((total - fails)) of $total planted changes were caught"
[ "$fails" = 0 ]

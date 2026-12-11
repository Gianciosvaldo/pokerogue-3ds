#!/bin/sh
# The stadium crowd: show crowd_test and live_screen_test can fail. Each plant changes one thing in football-core/src/football_crowd.c or
# game/source/football_live_screen.c (restored afterwards, even on an interrupt), rebuilds the test that must catch it and runs it; every
# changed copy must fail the test (a non-zero exit from a test that built).
# Usage: football-core/tests/crowd_plant.sh   (from any folder; needs the game-core libraries built, as make -C football-core test does)
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
MODEL="$ROOT/football-core/src/football_crowd.c"
SCREEN="$ROOT/game/source/football_live_screen.c"
WORK=${WORK:-/tmp/crowd-plant}
rm -rf "$WORK"; mkdir -p "$WORK"
cp "$MODEL" "$WORK/model.orig"; cp "$SCREEN" "$WORK/screen.orig"
restore() { cp "$WORK/model.orig" "$MODEL"; cp "$WORK/screen.orig" "$SCREEN"; }
trap 'restore' EXIT
trap 'restore; exit 130' INT TERM HUP PIPE
fails=0; total=0
plant() { # name file target old new
  NAME=$1; FILE=$2; TARGET=$3; OLD=$4; NEW=$5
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
  echo "$NAME: exit $st, $(grep -m1 'crowd_test: line\|Assertion\|ERROR\|Abort' "$WORK/out.txt" | cut -c1-120)"
  [ "$st" != 0 ] || fails=$((fails + 1))
}
M=$MODEL; S=$SCREEN
# his model, one number at a time (crowd_test compares the port with his own class tick by tick)
plant rise-time-slower       "$M" crowd-test '(target>c->ex?0.12:0.7)' '(target>c->ex?0.2:0.7)'
plant fall-time-faster       "$M" crowd-test '(target>c->ex?0.12:0.7)' '(target>c->ex?0.12:0.5)'
plant murmur-curve           "$M" crowd-test '(0.2+0.1*fmin(1,e))' '(0.2+0.12*fmin(1,e))'
plant murmur-dips-less       "$M" crowd-test '(1-0.45*smooth(0.7,1.4,e))' '(1-0.40*smooth(0.7,1.4,e))'
plant roar-starts-later      "$M" crowd-test '0.55*smooth(0.28,1.35,e)' '0.55*smooth(0.3,1.35,e)'
plant roar-louder            "$M" crowd-test '0.55*smooth(0.28,1.35,e)' '0.6*smooth(0.28,1.35,e)'
plant claps-quieter          "$M" crowd-test '0.32*smooth(0.55,1.15,e)' '0.30*smooth(0.55,1.15,e)'
plant claps-start-earlier    "$M" crowd-test '0.32*smooth(0.55,1.15,e)' '0.32*smooth(0.5,1.15,e)'
plant db-step-truncated      "$M" crowd-test 'floor(20*log10(level[i])+0.5)' 'floor(20*log10(level[i]))'
plant silence-threshold      "$M" crowd-test 'level[i]<0.003?-99' 'level[i]<0.03?-99'
plant layers-follow-slower   "$M" crowd-test 'c->tau[i]=up?0.08:0.35;' 'c->tau[i]=up?0.2:0.35;'
plant layers-follow-swapped  "$M" crowd-test 'c->tau[i]=up?0.08:0.35;' 'c->tau[i]=up?0.35:0.08;'
plant impulse-cap            "$M" crowd-test 'c->imp=fmin(1.6,c->imp+amount);' 'c->imp=fmin(2.0,c->imp+amount);'
plant impulse-tau-rule       "$M" crowd-test 'c->imp_tau=fmax(tau,c->imp>0.9?tau:1.2);' 'c->imp_tau=tau;'
plant impulse-never-decays   "$M" crowd-test '    c->imp*=exp(-dt/c->imp_tau);
' ''
plant impulse-tau-not-reset  "$M" crowd-test '    if(c->imp<0.3)c->imp_tau=1.6;
' ''
plant target-cap             "$M" crowd-test 'clampd(c->base+c->drive+c->imp,0,1.7)' 'clampd(c->base+c->drive+c->imp,0,2.0)'
plant long-frame-not-capped  "$M" crowd-test '    if(dt>0.5)dt=0.5;
' ''
plant nan-frame              "$M" crowd-test '!isfinite(dt) || dt<=0)return;
    if(dt>0.5)' 'dt<=0)return;
    if(dt>0.5)'
plant breathing-deeper       "$M" crowd-test 'depth[3]={0.1,0.06,0.035}' 'depth[3]={0.2,0.06,0.035}'
plant breathing-slower       "$M" crowd-test 'hz[3]={0.113,0.339,0.83}' 'hz[3]={0.1,0.339,0.83}'
plant fade-in-quick          "$M" crowd-test '#define FADE_IN_TAU 0.4 ' '#define FADE_IN_TAU 0.1 '
plant muffle-barely          "$M" crowd-test '#define MUFFLED 0.35 ' '#define MUFFLED 0.8 '
plant stop-never-ends        "$M" crowd-test 'c->stopping=true;c->fade_to=0;' 'c->stopping=true;'
plant done-before-stop       "$M" crowd-test 'return !c || (c->stopping && c->fade<0.003);' 'return !c || c->fade<0.003;'
plant headroom-gone          "$M" crowd-test '#define FB_CROWD_HEADROOM 0.6' '#define FB_CROWD_HEADROOM 1.0'
plant three-dee-scale-gone   "$M" crowd-test '#define HIS_TO_3DS 1.48' '#define HIS_TO_3DS 1.0'
# what is mine, for what it must do
plant home-ball-no-lift      "$M" crowd-test '        if(m->rules.offense==FB_HOME)base+=0.05;
' ''
plant third-down-no-lift     "$M" crowd-test '        if(m->rules.down>=3)base+=0.05;
' ''
plant close-game-any-lead    "$M" crowd-test 'lead>=-8 && lead<=8' 'lead>=-80 && lead<=80'
plant ball-in-air-no-drive   "$M" crowd-test '            if(m->flying)drive+=0.12;
' ''
plant red-zone-too-deep      "$M" crowd-test 'if(m->rules.ball>=80)drive+=0.18;' 'if(m->rules.ball>=90)drive+=0.18;'
plant drive-between-plays    "$M" crowd-test 'if(m->phase==FB_LIVE_PLAY){' 'if(m->phase!=FB_LIVE_END){'
plant crowd-after-the-end    "$M" crowd-test '    }else base=0;' '    }else base=0.3;'
plant touchdown-no-push      "$M" crowd-test 'case FB_SND_CROWD_CHEER_BIG:football_crowd_pump(c,1.2,2.6);break;' 'case FB_SND_CROWD_CHEER_BIG:football_crowd_pump(c,0.2,2.6);break;'
plant first-down-too-big     "$M" crowd-test 'case FB_SND_FIRST_DOWN:football_crowd_pump(c,0.2,1.2);break;' 'case FB_SND_FIRST_DOWN:football_crowd_pump(c,1.2,1.2);break;'
plant menu-sounds-excite     "$M" crowd-test '    default:break;
    }
}
/* His breathing' '    default:football_crowd_pump(c,0.3,1.0);break;
    }
}
/* His breathing'
plant score-against-roars    "$M" crowd-test 'case FB_SND_TOUCHDOWN_AGAINST:case FB_SND_SCORE_AGAINST:football_crowd_pump(c,0.15,1.2);break;' 'case FB_SND_TOUCHDOWN_AGAINST:case FB_SND_SCORE_AGAINST:football_crowd_pump(c,1.3,1.2);break;'
# the screen
plant stale-pack-still-starts "$S" live-screen-test 'for(unsigned i=0;i<FB_CROWD_LAYERS;++i)if(ui_sound_seconds(football_crowd_key(i))<=0)return;' ''
plant half-a-crowd-stays      "$S" live-screen-test 'if(L.loop[i]<0){for(unsigned j=0;j<i;++j)ui_loop_stop(L.loop[j]);return;}' 'if(L.loop[i]<0){return;}'
plant leaving-keeps-beds      "$S" live-screen-test '(void)s;crowd_stop_now();C3D_FrameSync();' '(void)s;C3D_FrameSync();'
plant legacy-keeps-beds       "$S" live-screen-test 'crowd_stop_now();L.crowd_tried=false; /*' 'L.crowd_tried=false; /*'
plant legacy-never-restarts   "$S" live-screen-test 'crowd_stop_now();L.crowd_tried=false; /*' 'crowd_stop_now(); /*'
plant pause-not-distant       "$S" live-screen-test 'crowd_frame(dt,ui_top()!=&live_screen);return;}' 'crowd_frame(dt,false);return;}'
plant pause-stops-the-crowd   "$S" live-screen-test 'crowd_frame(dt,ui_top()!=&live_screen);return;}' 'return;}'
plant sounds-not-heard        "$S" live-screen-test 'if(L.crowd_on)football_crowd_hear(&L.crowd,heard[i]);' ''
plant situation-not-read      "$S" live-screen-test 'if(playing)football_crowd_situation(&L.crowd,&c->live);else football_crowd_stop(&L.crowd);' 'if(!playing)football_crowd_stop(&L.crowd);'
plant match-end-no-fade       "$S" live-screen-test 'else football_crowd_stop(&L.crowd);' ';'
plant volume-never-given      "$S" live-screen-test '{ui_loop_volume(L.loop[i],v);L.loop_volume[i]=v;}' '{L.loop_volume[i]=v;}'
plant starts-every-frame      "$S" live-screen-test 'if(!L.crowd_on && !L.crowd_tried){L.crowd_tried=true;crowd_begin();}' 'if(!L.crowd_on){L.crowd_tried=true;crowd_begin();}'
plant starts-outside-match    "$S" live-screen-test 'if(c->phase==FB_CAREER_MATCH){if(!L.crowd_on && !L.crowd_tried)' 'if(c->phase!=FB_CAREER_DRAFT){if(!L.crowd_on && !L.crowd_tried)'
plant crowd-frame-skipped     "$S" live-screen-test '    crowd_frame(dt,false);
' ''
restore
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

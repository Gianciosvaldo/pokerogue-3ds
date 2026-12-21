#!/bin/sh
# The football menus' small text: show menu_test and live_screen_test can fail. Each plant changes one thing in game/source/football_menu.c (restored afterwards, even on an interrupt),
# rebuilds the test that covers it and runs it; every changed copy must fail it (a non-zero exit from a test that built). The rule: emerald text is never drawn below 14 logical px
# (84 canvas); anything smaller is the game's pixel font in the colour of the style it stands in for, cut with ".." and never shrunk.
# Usage: football-core/tests/menu_readable_plant.sh   (from any folder; needs the game-core libraries built, as make -C football-core test does)
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
M="$ROOT/game/source/football_menu.c"
WORK=${WORK:-/tmp/menu-readable-plant}
rm -rf "$WORK"; mkdir -p "$WORK"
cp "$M" "$WORK/menu.orig"
restore() { cp "$WORK/menu.orig" "$M"; }
trap 'restore' EXIT
trap 'restore; exit 130' INT TERM HUP PIPE
fails=0; total=0
plant() { # name old new target
  NAME=$1; OLD=$2; NEW=$3; TARGET=$4
  if [ -n "${ONLY:-}" ] && ! echo " $ONLY " | grep -q " $NAME "; then return; fi
  restore
  python3 -I - "$M" "$OLD" "$NEW" <<'PY' || { echo "$NAME: the change didn't apply exactly once"; exit 2; }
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
  echo "$NAME: exit $st, $(grep -m1 'Assertion\|Abort\|got \|too small' "$WORK/out.txt" | cut -c1-140)"
  [ "$st" != 0 ] || fails=$((fails + 1))
}
MT=menu-test; LS=live-screen-test
plant floor-lowered      'enum { READABLE_PX=84 };' 'enum { READABLE_PX=36 };' $MT
plant floor-lowered-live 'enum { READABLE_PX=84 };' 'enum { READABLE_PX=36 };' $LS
plant floor-raised       'enum { READABLE_PX=84 };' 'enum { READABLE_PX=96 };' $MT
plant step-skipped       'for(int p=px;p>=READABLE_PX;p-=6){' 'for(int p=px;p>=READABLE_PX;p-=12){' $MT
plant step-lowest        'for(int p=px;p>=READABLE_PX;p-=6){' 'for(int p=px;p>READABLE_PX;p-=6){' $MT
plant fits-ignored       'if(text_line_width(style,p,s,-1)>max_w)continue;' 'if(0)continue;' $MT
plant no-fallback        'return pixel(x,y+small_y(px),max_w,pixel_color_of(style),s,origin_x);' 'return 0;' $MT
plant fallback-no-cut    'return pixel(x,y+small_y(px),max_w,pixel_color_of(style),s,origin_x);' 'return pixel(x,y+small_y(px),99999,pixel_color_of(style),s,origin_x);' $MT
plant fallback-height    'return pixel(x,y+small_y(px),max_w,' 'return pixel(x,y,max_w,' $MT
plant wrap-keeps-small   'if(px<READABLE_PX){football_menu_pixel_wrap(' 'if(0){football_menu_pixel_wrap(' $MT
plant wrap-colour        'football_menu_pixel_wrap(x,y+small_y(px),w,max_lines,pixel_color_of(style),s);return;' 'football_menu_pixel_wrap(x,y+small_y(px),w,max_lines,0,s);return;' $MT
plant wrap-floor         'if(px<READABLE_PX){football_menu_pixel_wrap(' 'if(px<36){football_menu_pixel_wrap(' $MT
plant colour-gold        'case TS_SUMMARY_GOLD:case TS_MONEY:case TS_MONEY_WINDOW:return FM_GOLD;' 'case TS_SUMMARY_GOLD:case TS_MONEY_WINDOW:return FM_GOLD;' $MT
plant colour-green       'case TS_SUMMARY_GREEN:return FM_GREEN;' 'case TS_SUMMARY_GREEN:return FM_GOLD;' $MT
plant colour-red         'case TS_SUMMARY_RED:return FM_RED;' 'case TS_SUMMARY_RED:return FM_GREEN;' $MT
plant colour-grey        'case TS_SUMMARY_GRAY:case TS_SHADOW_TEXT:return FM_GREY;' 'case TS_SUMMARY_GRAY:return FM_GREY;' $MT
plant colour-label       'case TS_STATS_LABEL:return FM_ORANGE;' 'case TS_STATS_LABEL:return FM_GOLD;' $MT
plant colour-selected    'case TS_SETTINGS_SELECTED:return FM_PINK;' 'case TS_SETTINGS_SELECTED:return FM_RED;' $MT
plant colour-white       'default:return 0;
    }
}
static float small_y' 'default:return FM_GREY;
    }
}
static float small_y' $MT
plant offset-none        'return (float)(px>6*8?px/6-8:0)*.5f;' 'return 0*(float)px;' $MT
plant offset-small-only  'return (float)(px>6*8?px/6-8:0)*.5f;' 'return px>=READABLE_PX?0:(float)(px>6*8?px/6-8:0)*.5f;' $MT
plant offset-half        'return (float)(px>6*8?px/6-8:0)*.5f;' 'return (float)(px>6*8?px/6-8:0)*.25f;' $MT
echo "$((total - fails)) of $total plants were caught"
[ "$fails" = 0 ] || { echo "$fails plants were NOT caught"; exit 1; }

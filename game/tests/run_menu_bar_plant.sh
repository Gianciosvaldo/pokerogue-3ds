#!/bin/sh
# The in-run menu's calls to the "Music:" bar (bgm_bar.h): show run_menu_test can fail. Each plant changes one thing in a copy of source/run_menu.c (the bar
# not told to slide in, not told to slide out, told the wrong way, told at the wrong moment: before the menu is on the stack, before it has left it, after
# the menu's own callback), rebuilds the test with it and runs it; every copy must fail.
# Usage: tests/run_menu_bar_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/run-menu-bar-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
cd "$HERE"
plant() {
  NAME=$1
  cp "$HERE/../source/run_menu.c" "$WORK/run_menu.c"
  python3 - "$NAME" "$WORK/run_menu.c" <<'PY'
import sys
n, p = sys.argv[1], sys.argv[2]
s = open(p).read()
IN = 'bgmbar_show(true);   /* the "Music:" bar slides in'
OUT = 'bgmbar_show(false);   /* MenuUiHandler.clear: the "Music:" bar slides out */'
if n == 'no-slide-in': s = s.replace(IN, '/* ' + IN, 1)
elif n == 'no-slide-out': s = s.replace(OUT, '/* ' + OUT, 1)
elif n == 'in-before-push': s = s.replace('  ui_push(&g_screen);\n  bgmbar_show(true);', '  bgmbar_show(true);\n  ui_push(&g_screen);', 1)
elif n == 'out-before-pop': s = s.replace('  ui_pop();\n  bgmbar_show(false);', '  bgmbar_show(false);\n  ui_pop();', 1)
elif n == 'out-after-callback': s = s.replace('  bgmbar_show(false);   /* MenuUiHandler.clear: the "Music:" bar slides out */\n  if (fn) fn(arg);', '  if (fn) fn(arg);\n  bgmbar_show(false);', 1)
elif n == 'slide-in-wrong-way': s = s.replace(IN, 'bgmbar_show(false);   /* the "Music:" bar slides in', 1)
elif n == 'slide-out-wrong-way': s = s.replace(OUT, 'bgmbar_show(true);   /* MenuUiHandler.clear: the "Music:" bar slides out */', 1)
open(p, 'w').write(s)
PY
  cmp -s "$HERE/../source/run_menu.c" "$WORK/run_menu.c" && { echo "$NAME: the change didn't apply"; exit 2; }
  make -s -B -C "$HERE" RUN_MENU_SRCS="run_menu_test.c $WORK/run_menu.c" build/run_menu_test >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; build/run_menu_test >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-80)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
}
for p in no-slide-in no-slide-out in-before-push out-before-pop out-after-callback slide-in-wrong-way slide-out-wrong-way; do plant $p; done
make -s -B -C "$HERE" build/run_menu_test >/dev/null 2>&1   # leave the real build behind
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

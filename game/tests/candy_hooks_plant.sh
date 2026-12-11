#!/bin/sh
# The run driver's calls to the candy bar (candy_bar.h): show runtest can fail. Each plant takes one call out of a copy of source/run_screen.c (the reset when a
# run starts, the reset when one is loaded, the release when a screen settles), rebuilds runtest with it and plays runs (the loading one with saves and resumes);
# every copy must fail.
# Usage: tests/candy_hooks_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/candy-hooks-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
cd "$HERE"
# the objects the real build links, with run_screen.c named from the copy
SRCS=$(make -s -C "$HERE" -pn build/runtest 2>/dev/null | sed -n 's/^RUN_SRCS := //p')
[ -n "$SRCS" ] || { echo "cannot read RUN_SRCS from the Makefile"; exit 2; }
plant() {
  NAME=$1; MODE=$2
  cp "$HERE/../source/run_screen.c" "$WORK/run_screen.c"
  python3 - "$NAME" "$WORK/run_screen.c" <<'PY'
import sys
n, p = sys.argv[1], sys.argv[2]
s = open(p).read()
NEW = 'static bool new_run(bool from_black) {\n  G.st.runs++;\n  candybar_reset();'
LOAD = '  G.st.runs++;\n  candybar_reset();\n  G.st.loads++;'
REL = 'static void screen_step(void) {\n  candybar_release();'
if n == 'new-run-no-reset': s = s.replace(NEW, 'static bool new_run(bool from_black) {\n  G.st.runs++;\n  //candybar_reset();', 1)
elif n == 'load-no-reset': s = s.replace(LOAD, '  G.st.runs++;\n  //candybar_reset();\n  G.st.loads++;', 1)
elif n == 'no-release': s = s.replace(REL, 'static void screen_step(void) {\n  //candybar_release();', 1)
elif n == 'release-skips-command-screens': s = s.replace(REL + '   /* the events of the step have played: the candy it gave slides in (candy_bar.h) */\n  refresh_item_bars();\n  const gc_screen* s = gc_run_screen(&G.run);', 'static void screen_step(void) {\n  refresh_item_bars();\n  const gc_screen* s = gc_run_screen(&G.run);\n  if (s->kind == GC_SCREEN_COMMAND) {\n  } else {\n    candybar_release();\n  }', 1)
open(p, 'w').write(s)
PY
  cmp -s "$HERE/../source/run_screen.c" "$WORK/run_screen.c" && { echo "$NAME: the change didn't apply"; exit 2; }
  RS=$(echo "$SRCS" | sed "s#\.\./source/run_screen\.c#$WORK/run_screen.c#")
  CPPFLAGS="-I$HERE/../source" make -s -B -C "$HERE" RUN_SRCS="$RS" build/runtest >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0
  if [ "$MODE" = load ]; then RUNTEST_SYS=1 RUNTEST_SAVE=resume build/runtest 60 0 >"$WORK/out.txt" 2>&1 || st=$?
  else build/runtest 60 0 >"$WORK/out.txt" 2>&1 || st=$?; fi
  echo "$NAME: exit $st, $(grep -a 'candy bar' "$WORK/out.txt" | head -1 | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
}
plant new-run-no-reset run
plant load-no-reset load
plant no-release run
plant release-skips-command-screens run
make -s -B -C "$HERE" build/runtest >/dev/null 2>&1   # leave the real build behind
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

#!/bin/sh
# The screen stack's ui_pop_then: show ui_stack_test can fail. Each plant changes one thing in a copy of game/source/ui.c, rebuilds ui_stack_test with it and
# runs it; every copy must fail (a non-zero exit, or an ASan/UBSan report).
# Usage: tests/ui_stack_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
SRC="$HERE/../source/ui.c"
WORK=${WORK:-/tmp/ui-stack-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; OLD=$2; NEW=$3
  cp "$SRC" "$WORK/ui.c"
  python3 -I - "$WORK/ui.c" "$OLD" "$NEW" <<'PY' || { echo "$NAME: the change didn't apply exactly once"; exit 2; }
import sys
p, old, new = sys.argv[1:4]
s = open(p).read()
if s.count(old) != 1:
    sys.exit(1)
open(p, "w").write(s.replace(old, new))
PY
  make -s -C "$HERE" UI_STACK_C="$WORK/ui.c" UI_STACK_OUT="$WORK/t" "$WORK/t" >"$WORK/build.txt" 2>&1 || { echo "$NAME: the changed copy doesn't build"; tail -5 "$WORK/build.txt"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(grep -m1 'FAIL\|ERROR\|runtime error' "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
# the callback runs while the screen is still on the stack (what a plain ui_pop then the driver did)
plant callback-before-pop      '  do_pop(NULL);
  if (fn) fn(a);' '  if (fn) fn(a);
  do_pop(NULL);'
plant plain-pop-then-callback  '  if (top && (top->flags & UI_FADE))
    ui_fade(FADE_MS, FADE_HOLD_MS, FADE_MS, do_pop_then, NULL);
  else
    do_pop_then(NULL);
}

void ui_pop_to' '  (void)top;
  ui_pop();
  if (after) after(arg);
}

void ui_pop_to'
plant callback-never-stored    '  g_after_pop.fn = after;
  g_after_pop.arg = arg;' '  g_after_pop.arg = arg;'
plant callback-argument-lost   '  if (fn) fn(a);' '  if (fn) fn(NULL);'
plant screen-never-popped      '  g_after_pop.fn = NULL;
  do_pop(NULL);' '  g_after_pop.fn = NULL;'
plant fade-ignored             '  if (top && (top->flags & UI_FADE))
    ui_fade(FADE_MS, FADE_HOLD_MS, FADE_MS, do_pop_then, NULL);' '  if (0)
    ui_fade(FADE_MS, FADE_HOLD_MS, FADE_MS, do_pop_then, NULL);'
plant fade-pops-without-callback 'ui_fade(FADE_MS, FADE_HOLD_MS, FADE_MS, do_pop_then, NULL);
  else
    do_pop_then(NULL);' 'ui_fade(FADE_MS, FADE_HOLD_MS, FADE_MS, do_pop, NULL);
  else
    do_pop_then(NULL);'
plant no-fade-skips-callback   '  else
    do_pop_then(NULL);
}

void ui_pop_to' '  else
    do_pop(NULL);
}

void ui_pop_to'
plant fade-with-no-pop         '  void (*fn)(void*) = g_after_pop.fn;
  void* a = g_after_pop.arg;
  g_after_pop.fn = NULL;
  do_pop(NULL);' '  void (*fn)(void*) = g_after_pop.fn;
  void* a = g_after_pop.arg;
  g_after_pop.fn = NULL;
  if (g_depth > 2) do_pop(NULL);'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

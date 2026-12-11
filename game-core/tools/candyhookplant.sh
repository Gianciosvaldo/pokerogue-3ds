#!/bin/sh
# The candy hook (gc_system_set_candy_hook): show tests/candy_hook_test.c can fail. Each plant removes or bends one line of the hook (or of the add it hangs on) in a copy
# of the tree; the test must exit 1 on every plant. A plant that does not build (exit 2) is a broken plant, not a caught one. Do not edit sources while it runs.
# Usage: [ONLY=<plant name>] [JOBS=n] [DRY=1: only check each change applies as one line] tools/candyhookplant.sh
set -e
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd)
WORK=${WORK:-/tmp/game-core-candy-hookplant}
JOBS=${JOBS:-2}
fails=0; total=0
# One private copy of the tree and one build folder serve every plant (make rebuilds just the file that changed); each plant is put back before the next.
W="$WORK"
if [ -z "${DRY:-}" ]; then
  rm -rf "$W"; mkdir -p "$W/game-core"
  (cd "$HERE" && tar cf - --exclude=./build .) | tar xf - -C "$W/game-core"
  for d in run-core ai-core reward-core; do ln -s "$ROOT/$d" "$W/$d"; done
  mkdir -p "$W/battle-core"
  (cd "$ROOT/battle-core" && tar cf - --exclude=./build --exclude=./.git .) | tar xf - -C "$W/battle-core"
  export BATTLE_CORE="$W/battle-core"
  make -s -j"$JOBS" -C "$W/game-core" BUILD="$W/build" "$W/build/candy_hook_test" >"$W/build.txt" 2>&1 || true
  [ -x "$W/build/candy_hook_test" ] || { echo "the unchanged copy did not build (see $W/build.txt)"; exit 2; }
  st=0; "$W/build/candy_hook_test" >"$W/out.txt" 2>&1 || st=$?
  [ "$st" = 0 ] || { echo "the unchanged copy fails its own test: $(tail -1 "$W/out.txt")"; exit 2; }
  echo "unchanged copy: $(tail -1 "$W/out.txt")"
fi
# plant NAME SED-EXPRESSION FILE (a path under the repo root): the one changed line must be the only difference
plant() {
  NAME=$1; EXPR=$2; FILE=$3
  [ -z "${ONLY:-}" ] || [ "$ONLY" = "$NAME" ] || return 0
  n=$(sed "$EXPR" "$ROOT/$FILE" | diff "$ROOT/$FILE" - | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  [ -z "${DRY:-}" ] || { echo "$NAME: ok"; return 0; }
  sed "$EXPR" "$ROOT/$FILE" >"$W/$FILE"
  make -s -j"$JOBS" -C "$W/game-core" BUILD="$W/build" "$W/build/candy_hook_test" >"$W/build.txt" 2>&1 || { echo "$NAME: did not build (see $W/build.txt)"; exit 2; }
  st=0; "$W/build/candy_hook_test" >"$W/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$W/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
  cp "$ROOT/$FILE" "$W/$FILE"
}
S=game-core/src
# the add and its hook
plant hook-not-called 's/^\( *\)if (g_candy_hook) g_candy_hook(species_id, count, s->candy_count);.*/\1;/' $S/gc_system.c
plant told-the-total-as-the-gain 's/g_candy_hook(species_id, count, s->candy_count);/g_candy_hook(species_id, s->candy_count, s->candy_count);/' $S/gc_system.c
plant told-the-count-before 's/g_candy_hook(species_id, count, s->candy_count);/g_candy_hook(species_id, count, s->candy_count - count);/' $S/gc_system.c
plant told-the-wrong-species 's/g_candy_hook(species_id, count, s->candy_count);/g_candy_hook(species_id + 1, count, s->candy_count);/' $S/gc_system.c
plant told-the-clamped-gain 's/g_candy_hook(species_id, count, s->candy_count);/g_candy_hook(species_id, s->candy_count > 9999 - count ? 9999 : count, s->candy_count);/' $S/gc_system.c
plant told-at-the-cap 's/if (s->candy_count >= 9999) return false;/if (s->candy_count >= 9999) { if (g_candy_hook) g_candy_hook(species_id, count, 9999); return false; }/' $S/gc_system.c
plant told-before-the-clamp 's/^\( *\)if (s->candy_count > 9999) s->candy_count = 9999;/\1if (g_candy_hook) g_candy_hook(species_id, count, s->candy_count);\n\1if (s->candy_count > 9999) s->candy_count = 9999;/' $S/gc_system.c
plant no-clamp 's/^\( *\)if (s->candy_count > 9999) s->candy_count = 9999;.*/\1;/' $S/gc_system.c
plant set-keeps-the-first 's/^void gc_system_set_candy_hook(gc_candy_hook hook) { g_candy_hook = hook; }/void gc_system_set_candy_hook(gc_candy_hook hook) { if (!g_candy_hook) g_candy_hook = hook; }/' $S/gc_system.c
plant set-ignores-null 's/^void gc_system_set_candy_hook(gc_candy_hook hook) { g_candy_hook = hook; }/void gc_system_set_candy_hook(gc_candy_hook hook) { if (hook) g_candy_hook = hook; }/' $S/gc_system.c
# the callers that give candy
plant catch-gives-none 's/^\( *\)gc_system_add_starter_candy(sys, species_id, shiny_bonus \* egg_or_boss_bonus);/\1;/' $S/gc_system.c
plant friendship-gives-none 's/^\( *\)bool inc = gc_system_add_starter_candy(sys, starter_id, (int32_t)earned);/\1bool inc = true;/' $S/gc_system.c
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

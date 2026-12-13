#!/bin/sh
# An enemy switch-in whose Pokemon the next wave has replaced (enemy_switch_in_test.c, battle_events.c, run_screen.c): show the checks can fail.
# Part 1 changes one line of a copy of source/battle_events.c, rebuilds enemy_switch_in_test over it and runs it; every copy must fail.
# Part 2 changes one line of a copy of source/run_screen.c (the snapshot of the enemy party at each answer and what the converter is given),
# rebuilds runtest with it and plays the 100-run custom run that reached the bug (RUNTEST_CUSTOM=strong RUNTEST_SAVE=resume, runs 100 0); every
# copy must fail. Part 2 takes a few minutes a plant; ONLY=1 or ONLY=2 runs one part.
# Usage: tests/enemy_switch_in_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/enemy-switch-in-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
cd "$HERE"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/battle_events.c" "$WORK/battle_events.c"
  sed -i "$EXPR" "$WORK/battle_events.c"
  n=$(diff "$HERE/../source/battle_events.c" "$WORK/battle_events.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  CPPFLAGS="-I$HERE/../source" make -s -C "$HERE" ESI_EVENTS="$WORK/battle_events.c" ESI_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
}
if [ "${ONLY:-}" != 2 ]; then
plant never-looks-in-the-kept-party   's/if (!p \&\& side \&\& ev->field\[b\].pokemon_id_known \&\& view->earlier_enemy_party)/if (0 \&\& side \&\& ev->field[b].pokemon_id_known \&\& view->earlier_enemy_party)/'
plant kept-party-first                's/if (!p \&\& side \&\& ev->field\[b\].pokemon_id_known \&\& view->earlier_enemy_party)/if (side \&\& ev->field[b].pokemon_id_known \&\& view->earlier_enemy_party)/'
plant player-side-too                 's/if (!p \&\& side \&\& ev->field\[b\].pokemon_id_known \&\& view->earlier_enemy_party)/if (!p \&\& ev->field[b].pokemon_id_known \&\& view->earlier_enemy_party)/'
plant enemy-side-only-never           's/if (!p \&\& side \&\& ev->field\[b\].pokemon_id_known \&\& view->earlier_enemy_party)/if (!p \&\& !side \&\& ev->field[b].pokemon_id_known \&\& view->earlier_enemy_party)/'
plant no-id-needed                    's/if (!p \&\& side \&\& ev->field\[b\].pokemon_id_known \&\& view->earlier_enemy_party)/if (!p \&\& side \&\& view->earlier_enemy_party)/'
plant id-unknown-only                 's/if (!p \&\& side \&\& ev->field\[b\].pokemon_id_known \&\& view->earlier_enemy_party)/if (!p \&\& side \&\& !ev->field[b].pokemon_id_known \&\& view->earlier_enemy_party)/'
plant wrong-list                      's/p = be_switched_in(view->earlier_enemy_party, view->n_earlier_enemy_party, NULL, \&ev->field\[b\]);/p = be_switched_in(view->enemy_party, view->n_enemy_party, NULL, \&ev->field[b]);/'
plant only-the-first-kept             's/p = be_switched_in(view->earlier_enemy_party, view->n_earlier_enemy_party, NULL, \&ev->field\[b\]);/p = be_switched_in(view->earlier_enemy_party, 1, NULL, \&ev->field[b]);/'
plant none-kept                       's/p = be_switched_in(view->earlier_enemy_party, view->n_earlier_enemy_party, NULL, \&ev->field\[b\]);/p = be_switched_in(view->earlier_enemy_party, 0, NULL, \&ev->field[b]);/'
fi
if [ "${ONLY:-}" != 1 ]; then
# the objects the real build links, with run_screen.c named from the copy
SRCS=$(make -s -C "$HERE" -pn build/runtest 2>/dev/null | sed -n 's/^RUN_SRCS := //p')
[ -n "$SRCS" ] || { echo "cannot read RUN_SRCS from the Makefile"; exit 2; }
plant_run() {
  NAME=$1; OLD=$2; NEW=$3
  cp "$HERE/../source/run_screen.c" "$WORK/run_screen.c"
  python3 - "$WORK/run_screen.c" "$OLD" "$NEW" <<'PY'
import sys
p, old, new = sys.argv[1:4]
s = open(p).read()
if s.count(old) != 1: sys.exit(3)
open(p, 'w').write(s.replace(old, new, 1))
PY
  RS=$(echo "$SRCS" | sed "s#\.\./source/run_screen\.c#$WORK/run_screen.c#")
  CPPFLAGS="-I$HERE/../source" make -s -B -C "$HERE" RUN_SRCS="$RS" build/runtest >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0
  RUNTEST_CUSTOM=strong RUNTEST_SAVE=resume timeout 3000 build/runtest 100 0 >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(grep -a 'switch-ins not found' "$WORK/out.txt" | head -1 | cut -c1-150)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
}
plant_run no-copy-at-an-answer        '  for (int k = 0; k < g_n_earlier_enemy; k++) g_earlier_enemy[k] = G.run.enemy[k].b;
' '
'
plant_run nothing-kept                '  g_n_earlier_enemy = G.run.n_enemy < 6 ? G.run.n_enemy : 6;
' '  g_n_earlier_enemy = 0;
'
plant_run not-given-to-the-converter  '      v.earlier_enemy_party = earlier_ptr;
' '
'
plant_run only-the-first-one          '  g_n_earlier_enemy = G.run.n_enemy < 6 ? G.run.n_enemy : 6;
' '  g_n_earlier_enemy = G.run.n_enemy > 0 ? 1 : 0;
'
plant_run kept-after-the-answer       '  g_n_earlier_enemy = G.run.n_enemy < 6 ? G.run.n_enemy : 6;
  for (int k = 0; k < g_n_earlier_enemy; k++) g_earlier_enemy[k] = G.run.enemy[k].b;
  if (gc_run_choose(&G.run, c, &why)) {' '  if (gc_run_choose(&G.run, c, &why)) {
  g_n_earlier_enemy = G.run.n_enemy < 6 ? G.run.n_enemy : 6;
  for (int k = 0; k < g_n_earlier_enemy; k++) g_earlier_enemy[k] = G.run.enemy[k].b;'
fi
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

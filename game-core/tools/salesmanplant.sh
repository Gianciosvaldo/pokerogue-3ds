#!/bin/sh
# The Pokemon Salesman's moveset (pokemon.generateAndPopulateMoveset() of the PlayerPokemon, run by onInit): show the comparator can fail.
# Replays one trace (from tools/mysterydiff.sh, or tests/mystery-salesman.producer.test.ts alone) through copies of game-core, each with one line of
# src/gc_mystery.c changed, and prints each one's totals. Every copy must exit 1.
# Usage: tools/salesmanplant.sh <the -salesman.txt trace>
set -e
TRACE=$(CDPATH= cd -- "$(dirname "${1:?trace}")" && pwd)/$(basename "$1")
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd)
WORK=${WORK:-/tmp/game-core-salesman-plant}
fails=0; total=0
plant() {
  NAME=$1; EXPR=$2; FILE=gc_mystery.c
  W="$WORK/$NAME"
  rm -rf "$W"; mkdir -p "$W/game-core"
  (cd "$HERE" && tar cf - --exclude=./build .) | tar xf - -C "$W/game-core"
  for d in battle-core run-core ai-core reward-core; do ln -s "$ROOT/$d" "$W/$d"; done
  sed -i "$EXPR" "$W/game-core/src/$FILE"
  n=$(diff "$HERE/src/$FILE" "$W/game-core/src/$FILE" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -j2 -C "$W/game-core" BUILD="$W/build" "$W/build/mystery_salesman_diff_test" >/dev/null 2>&1
  st=0; "$W/build/mystery_salesman_diff_test" "$TRACE" >"$W/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(grep 'TOTAL' "$W/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
plant moveset-skipped 's/if (!gc_generate_moveset_player(run, &r, mon, NULL)) gc_port_enemy_moveset(run, mon);/gc_port_enemy_moveset(run, mon);/'
plant stand-in-after-buy '/^static void the_pokemon_salesman/,/^}/{/run->money = fmin(fmax(run->money - price, 0.0), 9007199254740991.0);/a\    gc_port_enemy_moveset(run, \&mon);
}'
plant run-rng 's/if (!gc_generate_moveset_player(run, &r, mon, NULL))/if (!gc_generate_moveset_player(run, \&run->run.rng, mon, NULL))/'
plant wild-pools 's/if (!gc_generate_moveset_player(run, &r, mon, NULL)) gc_port_enemy_moveset(run, mon);/if (!gc_generate_moveset_stale(run, \&r, mon, NULL, false)) gc_port_enemy_moveset(run, mon);/'
plant not-generated 's/if (!gc_generate_moveset_player(run, &r, mon, NULL))/if (0)/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

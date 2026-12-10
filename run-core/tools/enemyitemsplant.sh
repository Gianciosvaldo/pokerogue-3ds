#!/bin/sh
# The enemy item comparator (tests/enemyitemstest.c) must be able to fail on the trainers' own items (genModifiersFunc: Red, Steven, Wallace, Kieran, Guzma's second form,
# Rivals 5 and 6): replays one trace of tools/difftest.sh (build/enemyitems-cases.txt) through copies of run-core, each with one line of src/enemyitems.c changed, and prints
# each one's totals. Every copy must exit non-zero.
# Usage: BUILD=<the build dir of tools/difftest.sh> tools/enemyitemsplant.sh <trace>   (ITEMS_PLANT_FROM=<name> starts at that plant)
set -e
TRACE=$(CDPATH= cd -- "$(dirname "${1:?trace}")" && pwd)/$(basename "$1")
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd)
WORK=${WORK:-/tmp/run-core-enemyitems-plant}
BUILD=${BUILD:-/tmp/run-core-build}   # tools/difftest.sh's build: its battle-core library is reused
fails=0; total=0
started=0
plant() {
  NAME=$1; EXPR=$2; FILE=${3:-enemyitems.c}
  [ "$NAME" != "${ITEMS_PLANT_FROM:-}" ] || started=1
  [ -z "${ITEMS_PLANT_FROM:-}" ] || [ "$started" = 1 ] || return 0
  W="$WORK/$NAME"
  rm -rf "$W"; mkdir -p "$W/run-core"
  (cd "$HERE" && tar cf - --exclude=./build .) | tar xf - -C "$W/run-core"
  ln -s "$ROOT/battle-core" "$W/battle-core"   # battle-core is not changed
  mkdir -p "$W/build"
  [ ! -d "$BUILD/battle-core" ] || cp -a "$BUILD/battle-core" "$W/build/battle-core"
  sed -i "$EXPR" "$W/run-core/src/$FILE"
  n=$(diff "$HERE/src/$FILE" "$W/run-core/src/$FILE" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -j2 -C "$W/run-core" BUILD="$W/build" "$W/build/enemyitemstest" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$W/build/enemyitemstest" "$TRACE" >"$W/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(grep 'pass' "$W/out.txt" | tail -1 | tr -s ' ')"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -rf "$W"
}
plant red-no-light-ball        's/        if (n > 0) closure_add(out, 0, PR_CLOSURE_LIGHT_BALL);/        if (0) closure_add(out, 0, PR_CLOSURE_LIGHT_BALL);/'
plant steven-wrong-item        '/case TRAINER_TYPE_STEVEN:/{n;s/PR_CLOSURE_MYSTICAL_ROCK/PR_CLOSURE_TOXIC_ORB/}'
plant steven-no-rock           '/case TRAINER_TYPE_STEVEN:/{n;s/if (n > 0)/if (0)/}'
plant wallace-no-rock          '/case TRAINER_TYPE_WALLACE:/{n;s/if (n > 0)/if (0)/}'
plant wallace-orb-wrong-slot   's/closure_add(out, 5, PR_CLOSURE_TOXIC_ORB)/closure_add(out, 4, PR_CLOSURE_TOXIC_ORB)/'
plant wallace-orb-no-ability   's/if (n > 5 \&\& (p\[5\].abilities \& PR_IE_ABILITY_MARVEL_SCALE))/if (n > 5)/'
plant wallace-orb-wrong-bit    's/p\[5\].abilities \& PR_IE_ABILITY_MARVEL_SCALE/p[5].abilities \& PR_IE_ABILITY_GUTS/'
plant kieran-orb-wrong-slot    's/if (n > 2 \&\& (p\[2\].abilities \& PR_IE_ABILITY_POISON_HEAL)) closure_add(out, 2,/if (n > 2 \&\& (p[2].abilities \& PR_IE_ABILITY_POISON_HEAL)) closure_add(out, 1,/'
plant kieran-orb-no-ability    's/if (n > 2 \&\& (p\[2\].abilities \& PR_IE_ABILITY_POISON_HEAL))/if (n > 2)/'
plant guzma-orb-wrong-slot     's/if (n > 4 \&\& (p\[4\].abilities \& PR_IE_ABILITY_POISON_HEAL)) closure_add(out, 4,/if (n > 4 \&\& (p[4].abilities \& PR_IE_ABILITY_POISON_HEAL)) closure_add(out, 3,/'
plant guzma-orb-wrong-bit      's/if (n > 4 \&\& (p\[4\].abilities \& PR_IE_ABILITY_POISON_HEAL))/if (n > 4 \&\& (p[4].abilities \& PR_IE_ABILITY_GUTS))/'
plant rival-orb-no-species     's/p\[1\].species == SPECIES_ID_SWELLOW \&\& (p\[1\].abilities \& PR_IE_ABILITY_GUTS)/(p[1].abilities \& PR_IE_ABILITY_GUTS)/'
plant rival-orb-no-ability     's/p\[1\].species == SPECIES_ID_SWELLOW \&\& (p\[1\].abilities \& PR_IE_ABILITY_GUTS)/p[1].species == SPECIES_ID_SWELLOW/'
plant rival-orb-wrong-slot     's/closure_add(out, 1, PR_CLOSURE_FLAME_ORB)/closure_add(out, 0, PR_CLOSURE_FLAME_ORB)/'
plant rival-orb-wrong-item     's/closure_add(out, 1, PR_CLOSURE_FLAME_ORB)/closure_add(out, 1, PR_CLOSURE_TOXIC_ORB)/'
plant closure-still-unported   's/if (!trainer_closure_items(ctx, out)) {/if (1) {/'
echo "$total plants, $fails not caught"
[ "$fails" = 0 ]

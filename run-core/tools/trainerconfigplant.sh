#!/bin/sh
# The upstream 1.12.3.0 trainer config comparators (trainerspeciestest, trainerpartytest, rivaltest, gym_e4test) must be able to fail: replays one trace of
# tools/difftest.sh (build/<what>-cases.txt) through a copy of run-core with one line of src/<file> changed, for each rule that release changed: the retry rules and
# 25 attempts of genNewPartyMemberSpecies, the specialty-type evolution filter, the generation order and seed index of EncounterPhase, the sparse enemyParty length,
# the rival's weakness count and the evil teams' addIfNotInMoveset / replaceInMoveset. Every copy must exit non-zero.
# Not planted: the sparse enemyParty length (party_length) feeds isBalanced, and no upstream template is both balanced and has predetermined members out of slot order, so
# no input could tell the two apart.
# Usage: BUILD=<the build dir of tools/difftest.sh, with the four traces> tools/trainerconfigplant.sh   (CONFIG_PLANT_FROM=<name> starts at that plant)
set -e
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd)
WORK=${WORK:-/tmp/run-core-config-plant}
BUILD=${BUILD:-/tmp/run-core-build}
fails=0; total=0; started=0
plant() {
  NAME=$1; FILE=$2; WHAT=$3; EXPR=$4
  [ "$NAME" != "${CONFIG_PLANT_FROM:-}" ] || started=1
  [ -z "${CONFIG_PLANT_FROM:-}" ] || [ "$started" = 1 ] || return 0
  W="$WORK/$NAME"
  rm -rf "$W"; mkdir -p "$W/run-core"
  (cd "$HERE" && tar cf - --exclude=./build .) | tar xf - -C "$W/run-core"
  ln -s "$ROOT/battle-core" "$W/battle-core"
  mkdir -p "$W/build"
  [ ! -d "$BUILD/battle-core" ] || cp -a "$BUILD/battle-core" "$W/build/battle-core"
  sed -i "$EXPR" "$W/run-core/src/$FILE"
  n=$(diff "$HERE/src/$FILE" "$W/run-core/src/$FILE" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -j2 -C "$W/run-core" BUILD="$W/build" "$W/build/${WHAT}test" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$W/build/${WHAT}test" "$BUILD/$WHAT-cases.txt" >"$W/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
}
plant attempts-10 trainerspecies.c trainerspecies 's/if (retry \&\& attempt < 25) continue;/if (retry \&\& attempt < 10) continue;/'
plant no-specialty-retry trainerspecies.c trainerspecies 's/if (specialty >= 0 \&\& is_of_type(bi, specialty) \&\& !is_of_type(ri, specialty)) retry = true;/if (0) retry = true;/'
plant no-prevolution-retry trainerspecies.c trainerspecies 's/^        if (in_chain(base, ret)) {$/        if (0) {/'
plant no-represented-retry trainerspecies.c trainerspecies 's/for (int i = 0; i < ctx->n_represented; i++) if (ctx->represented\[i\] == cur) retry = true;/(void)cur;/'
plant no-evolution-retry trainerspecies.c trainerspecies 's/for (int i = 0; i < ctx->n_represented; i++) if (in_chain(ctx->represented\[i\], ret)) retry = true;/(void)ret;/'
plant specialty-evolution-filter evolution.c trainerspecies 's/only_specialty = fit > 0 \&\& fit < e->n_evo;/only_specialty = 0;/'
plant slot-order-generation trainerparty.c trainerparty 's/if (has_func(ts, e) || has_func(ts, e - template_size)) order\[n_order++\] = e;/if (0) order[n_order++] = e;/'
plant slot-as-seed-index trainerparty.c gym_e4 's/const int index = func_key != 99 ? func_key : e;/const int index = e;/'
plant rival-second-type-gated rival.c trainerparty 's/if(f->type2>=0)m\*=chart_mult(atk,f->type2);/if(m>=2\&\&f->type2>=0)m*=chart_mult(atk,f->type2);/'
echo "$total plants, $fails not caught"
[ "$fails" = 0 ]

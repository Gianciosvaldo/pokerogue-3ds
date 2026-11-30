#!/bin/sh
# The trainer party species comparator (tests/trainerspeciestest.c) must be able to fail: replays one trace of tools/difftest.sh (build/trainerspecies-cases.txt) through copies of
# run-core, each with one line of src/trainerspecies.c changed, and prints each one's totals. Every copy must exit non-zero (1 for a wrong answer or a question about other moves,
# a crash when the line was the guard against a missing callback).
# Usage: BUILD=<the build dir of tools/difftest.sh> tools/speciesplant.sh <trace>   (SPECIES_PLANT_FROM=<name> starts at that plant)
set -e
TRACE=$(CDPATH= cd -- "$(dirname "${1:?trace}")" && pwd)/$(basename "$1")
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd)
WORK=${WORK:-/tmp/run-core-species-plant}
BUILD=${BUILD:-/tmp/run-core-build}   # tools/difftest.sh's build: its battle-core library is reused
fails=0; total=0
started=0
plant() {
  NAME=$1; EXPR=$2; FILE=${3:-trainerspecies.c}
  [ "$NAME" != "${SPECIES_PLANT_FROM:-}" ] || started=1
  [ -z "${SPECIES_PLANT_FROM:-}" ] || [ "$started" = 1 ] || return 0
  W="$WORK/$NAME"
  rm -rf "$W"; mkdir -p "$W/run-core"
  (cd "$HERE" && tar cf - --exclude=./build .) | tar xf - -C "$W/run-core"
  ln -s "$ROOT/battle-core" "$W/battle-core"   # battle-core is not changed
  mkdir -p "$W/build"
  [ ! -d "$BUILD/battle-core" ] || cp -a "$BUILD/battle-core" "$W/build/battle-core"
  sed -i "$EXPR" "$W/run-core/src/$FILE"
  n=$(diff "$HERE/src/$FILE" "$W/run-core/src/$FILE" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -j2 -C "$W/run-core" BUILD="$W/build" "$W/build/trainerspeciestest" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$W/build/trainerspeciestest" "$TRACE" >"$W/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(grep 'genNewPartyMemberSpecies' "$W/out.txt" | tr -s ' ')"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
}
# the Moveset Randomizer's level moves (Baker, Doctor, Firebreather, Musician, Parasol Lady)
plant randomizer-ignored 's/ts->mfilter >= 0 \&\& run->mode == GAME_MODES_CHALLENGE \&\& run->challenge_moveset_randomizer) {/ts->mfilter >= 0 \&\& run->mode == GAME_MODES_CHALLENGE \&\& 0) {/'
plant randomizer-in-classic 's/ts->mfilter >= 0 \&\& run->mode == GAME_MODES_CHALLENGE \&\& run->challenge_moveset_randomizer) {/ts->mfilter >= 0 \&\& run->mode == GAME_MODES_CHALLENGE \&\& !run->challenge_moveset_randomizer) {/'
plant no-callback-is-not-refused 's/if (!ctx->level_moves_have) { run->unported |= PR_RUN_UNPORTED_TRAINER; return -1; }/if (0) { run->unported |= PR_RUN_UNPORTED_TRAINER; return -1; }/'
plant callback-always-yes 's/ctx->level_moves_have(ctx->level_moves_user, pr_species_gens\[i\].id, \&pr_trainer_move_filter_moves\[mf->moves_start\], mf->n_moves)/1/'
plant callback-always-no 's/ctx->level_moves_have(ctx->level_moves_user, pr_species_gens\[i\].id, \&pr_trainer_move_filter_moves\[mf->moves_start\], mf->n_moves)/0/'
plant callback-first-move-only 's/\&pr_trainer_move_filter_moves\[mf->moves_start\], mf->n_moves)))/\&pr_trainer_move_filter_moves[mf->moves_start], 1)))/'
plant callback-wrong-moves 's/\&pr_trainer_move_filter_moves\[mf->moves_start\], mf->n_moves)))/\&pr_trainer_move_filter_moves[0], mf->n_moves)))/'
plant callback-wrong-species 's/ctx->level_moves_have(ctx->level_moves_user, pr_species_gens\[i\].id,/ctx->level_moves_have(ctx->level_moves_user, pr_species_gens[i].id + 1,/'
plant own-rows-kept 's/            if (!filter_bit(mf->n_row, i)$/            if (!filter_bit(filter, i)/'
plant n-rows-dropped 's/            if (!filter_bit(mf->n_row, i)$/            if (1/'
plant n-row-is-p-row 's/            if (!filter_bit(mf->n_row, i)$/            if (!filter_bit(mf->p_row, i)/'
echo "$total plants, $fails not caught"
[ "$fails" = 0 ]

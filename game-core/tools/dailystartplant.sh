#!/bin/sh
# Daily Run start: show the comparator can fail. Replays one trace (from tools/dailystartdiff.sh) through copies of game-core and run-core, each with one
# line changed, and prints each one's totals. Every copy must exit 1.
# Not planted here: gc_daily.c's refusal of an event's 18-digit seed (no trace has one; tests/daily_start_host_test.c checks it), the 100-retry tier
# step of the held-item roll (it needs an item generator that gives nothing, which no daily party reaches) and the pool weights themselves (they are
# run-core's generated data: tools/difftest.sh enemyitems checks them).
# Needs a trace of about 1500 cases (tools/dailystartdiff.sh <upstream> 1500 <seed>): shiny starters are about 1 in 1000 and the full-stack
# substitute needs a duplicate held item, both rare.
# Usage: tools/dailystartplant.sh <trace>
set -e
TRACE=$(CDPATH= cd -- "$(dirname "${1:?trace}")" && pwd)/$(basename "$1")
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd)
WORK=${WORK:-/tmp/game-core-daily-plant}
fails=0; total=0
# plant NAME SED-EXPRESSION FILE (a path under the repo root): the one changed line must be the only difference
plant() {
  NAME=$1; EXPR=$2; FILE=$3
  W="$WORK/$NAME"
  rm -rf "$W"; mkdir -p "$W/game-core"
  (cd "$HERE" && tar cf - --exclude=./build .) | tar xf - -C "$W/game-core"
  for d in battle-core run-core ai-core reward-core; do
    case "$FILE" in
      $d/*) mkdir -p "$W/$d"; (cd "$ROOT/$d" && tar cf - --exclude=./build .) | tar xf - -C "$W/$d" ;;
      *) ln -s "$ROOT/$d" "$W/$d" ;;
    esac
  done
  sed -i "$EXPR" "$W/$FILE"
  n=$(diff "$ROOT/$FILE" "$W/$FILE" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -j2 -C "$W/game-core" BUILD="$W/build" "$W/build/daily_start_diff_test" >/dev/null 2>&1
  st=0; "$W/build/daily_start_diff_test" "$TRACE" >"$W/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(grep 'daily_start_diff:' "$W/out.txt" | tail -1 | sed 's/.*cases, //')"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
D=game-core/src/gc_daily.c
plant throwaway-moveset-skipped 's/    return constructor_moveset(run, rng, \&tmp) ? 0 : -1;/    return 0;/' $D
plant tera-draw-skipped 's/m->b.tera_type = types\[n == 1 ? 0 : pr_rng_integer_in_range(\&run->run.rng, 0, n - 1)\];/m->b.tera_type = types[0];/' $D
plant party-moveset-skipped 's/        if (!constructor_moveset(run, \&run->run.rng, m)) {/        if (0) {/' $D
plant biome-from-a-fresh-seed 's/    run->biome = pr_run_daily_starting_biome_roll(\&run->run.rng);/    run->biome = pr_run_get_daily_starting_biome(\&run->run);/' $D
plant first-item-held-to-the-maximum 's/    if (held \&\& held + 1 > gc_item_max_held/    if (held + 1 > gc_item_max_held/' $D
plant full-stack-gives-nothing 's/        gc_reward_add_pokeballs(run, pr_item_keys\[instead\]);/        (void)instead;/' $D
plant full-stack-wrong-tier 's/pr_player_pool_entries\[pr_player_pool\[tier\].start\].item/pr_player_pool_entries[pr_player_pool[0].start].item/' $D
plant two-exp-shares 's/gc_item_add(run, "EXP_SHARE", -1, 0, 3);/gc_item_add(run, "EXP_SHARE", -1, 0, 2);/' $D
plant two-golden-charms 's/gc_item_add(run, "GOLDEN_EXP_CHARM", -1, 0, 3);/gc_item_add(run, "GOLDEN_EXP_CHARM", -1, 0, 2);/' $D
plant no-map 's/gc_item_add(run, "MAP", -1, 0, 1);/(void)0;/' $D
plant no-ability-charm 's/gc_item_add(run, "ABILITY_CHARM", -1, 0, 1);/(void)0;/' $D
plant no-shiny-charm 's/gc_item_add(run, "SHINY_CHARM", -1, 0, 1);/(void)0;/' $D
plant session-not-counted 's/    gc_stats_session_started(run->sys, run->run.mode);/    (void)0;/' $D
plant trainer-ids-dropped 's/(uint16_t)run->trainer_id, (uint16_t)run->secret_id, throwaway_hook/0, 0, throwaway_hook/' $D
plant date-seed-padding 's/out\[o++\] = left > 1 ? B64\[v >> 6 \& 63\] : .=.;/out[o++] = left > 1 ? B64[v >> 6 \& 63] : '"'A'"';/' $D
R=run-core/src/daily.c
plant same-line-filter 's/^                if (sp->id == out_species\[k\]) {/                if (sp->id == out_species[k] || pr_run_species_root(sp->id) == pr_run_species_root(out_species[k])) {/' $R
plant starter-ids-dropped 's/        ctx.trainer_id = trainer_id;.*/        ctx.trainer_id = 0;/' $R
plant biome-weight 's/\[BIOME_ID_CAVE\] = 3,/[BIOME_ID_CAVE] = 2,/' $R
plant cost-rounding 's/int cost0 = (int)fmin(js_round(3.5 + fabs(z)), 8.0);/int cost0 = (int)fmin(floor(3.5 + fabs(z)), 8.0);/' $R
plant shiny-without-ids 's/out->shiny = (e ^ f) < BASE_SHINY_CHANCE;/out->shiny = f < BASE_SHINY_CHANCE;/' run-core/src/pokemongen.c
plant item-tier-cut 's/int tier = v > 25 ? 0 : v > 12 ? 1 : v > 4 ? 2 : v ? 3 : 4;/int tier = v > 26 ? 0 : v > 12 ? 1 : v > 4 ? 2 : v ? 3 : 4;/' run-core/src/enemyitems.c
plant item-tier-lost 's/(uint8_t)p, (uint8_t)tier}/(uint8_t)p, 0}/' run-core/src/enemyitems.c
plant generator-roll-skipped 's/            if (e->kind != PR_POOL_PLAIN) generate(run, e->kind, party, n_party);/            if (0) generate(run, e->kind, party, n_party);/' run-core/src/enemyitems.c
[ "$fails" = 0 ] || { echo "$fails of $total planted bug(s) not caught"; exit 1; }
echo "all $total planted bugs caught"

#!/bin/sh
# The Moveset Randomizer's learnsets and starters: show the comparator and the host test can fail. Each plant changes one line of a copy of game-core
# (or of run-core or reward-core); a trace plant replays tests/moveset-randomizer.producer.test.ts's trace (from tools/msrdiff.sh) through the copy and must make
# tests/moveset_randomizer_diff_test.c exit 1, a host plant must make tests/challenge_host_test.c exit 1.
# Usage: tools/msrplant.sh <trace>
set -e
TRACE=$(CDPATH= cd -- "$(dirname "${1:?trace}")" && pwd)/$(basename "$1")
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd)
WORK=${WORK:-/tmp/game-core-msr-plant}
fails=0; total=0
plant() {
  KIND=$1; NAME=$2; FILE=$3; EXPR=$4
  W="$WORK/$NAME"
  rm -rf "$W"; mkdir -p "$W/game-core"
  (cd "$HERE" && tar cf - --exclude=./build .) | tar xf - -C "$W/game-core"
  mkdir -p "$W/build"
  case $FILE in
  run-core/*|reward-core/*)
    for d in battle-core run-core ai-core reward-core; do mkdir -p "$W/$d"; (cd "$ROOT/$d" && tar cf - --exclude=./build --exclude=./node_modules .) | tar xf - -C "$W/$d"; done
    SRC="$ROOT/$FILE"; DST="$W/$FILE" ;;
  *)
    for d in battle-core run-core ai-core reward-core; do ln -s "$ROOT/$d" "$W/$d"; done
    for d in ai-core reward-core run-core; do [ ! -d "$HERE/build/$d" ] || cp -a "$HERE/build/$d" "$W/build/$d"; done
    SRC="$HERE/src/$FILE"; DST="$W/game-core/src/$FILE" ;;
  esac
  sed -i "$EXPR" "$DST"
  n=$(diff "$SRC" "$DST" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  if [ "$KIND" = trace ]; then TEST=moveset_randomizer_diff_test; else TEST=challenge_host_test; fi
  make -s -j8 -C "$W/game-core" BUILD="$W/build" "$W/build/$TEST" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0
  if [ "$KIND" = trace ]; then "$W/build/$TEST" "$TRACE" >"$W/out.txt" 2>&1 || st=$?; else "$W/build/$TEST" >"$W/out.txt" 2>&1 || st=$?; fi
  echo "$NAME ($TEST): exit $st, $(grep 'TOTAL' "$W/out.txt" || true)"
  total=$((total + 1)); [ "$st" = 1 ] || fails=$((fails + 1))
  [ -n "${KEEP_WORK:-}" ] || rm -rf "$W"   # each copy holds a build: the disk would fill
}
# the learnset (gc_learnset.c)
plant trace seed-root-not-starter gc_learnset.c 's/const int base = 2000 \* root_species_for_starter(species);/const int base = 2000 * gc_root_species(species);/'
plant trace seed-no-species-factor gc_learnset.c 's/const int base = 2000 \* root_species_for_starter(species);/const int base = 1000 * root_species_for_starter(species);/'
plant trace seed-no-move gc_learnset.c 's/base + out\[i\].move + (species/base + (species/'
plant trace seed-smeargle-no-level gc_learnset.c 's/(species == SPECIES_ID_SMEARGLE ? out\[i\].level : 0)/0/'
plant trace roll-skips-evo-and-relearn-rows gc_learnset.c 's/^        out\[i\].move = ids\[/        if (out[i].level > 0) out[i].move = ids[/'
plant trace roll-from-zero gc_learnset.c 's/pr_rng_integer_in_range(&r, 0, count - 1)/pr_rng_integer_in_range(\&r, 1, count - 1)/'
plant trace valid-has-unimplemented gc_learnset.c 's/ || pr_moves\[i\].unimplemented) continue;/) continue;/'
plant trace valid-has-hold-hands gc_learnset.c 's/id == MOVE_ID_HOLD_HANDS || //'
plant trace valid-has-splash gc_learnset.c 's/id == MOVE_ID_SPLASH || //'
plant trace not-sorted-after-roll gc_learnset.c 's/while (j > 0 \&\& out\[j - 1\].level > v.level) { out\[j\] = out\[j - 1\]; j--; }/while (0) { out[j] = out[j - 1]; j--; }/'
plant trace form-moves-not-rolled gc_learnset.c 's/if (rnd_ctx.value) randomize_level_moves(species, out, n);/if (rnd_ctx.value \&\& !form_key(sp, form)[0]) randomize_level_moves(species, out, n);/'
# the starter (gc_challenge.c)
plant trace starter-four-moves gc_challenge.c 's/for (int i = 0; i < total \&\& nl < 3; i++) list\[nl++\] = rows\[i\].move;/for (int i = 0; i < total \&\& nl < 4; i++) list[nl++] = rows[i].move;/'
plant trace starter-no-fallback gc_challenge.c 's/    if (!attacks) {/    if (0) {/'
plant trace starter-fallback-replaces gc_challenge.c 's/if (nl < 4) list\[nl++\] = fallback; else list\[0\] = fallback;/list[0] = fallback; if (!nl) nl = 1;/'
plant trace starter-fallback-grass gc_challenge.c 's/MOVE_ID_LEAFAGE,/MOVE_ID_VINE_WHIP,/'
plant trace starter-fallback-fire gc_challenge.c 's/MOVE_ID_EMBER,/MOVE_ID_FLAME_WHEEL,/'
plant trace starter-fallback-from-second-type gc_challenge.c 's/const int type = f0 ? f0->type1 : (sp ? 0 : -1);/const int type = f0 ? (f0->type2 >= 0 ? f0->type2 : f0->type1) : (sp ? 0 : -1);/'
plant trace starter-randomizer-beats-fresh-start gc_challenge.c 's/    if (!run->challenges.value\[CHALLENGES_FRESH_START\]) {/    if (!run->challenges.value[CHALLENGES_FRESH_START] || run->challenges.value[CHALLENGES_MOVESET_RANDOMIZER]) {/'
plant trace starter-moveset-not-validated gc_challenge.c 's/    if (run->challenges.value\[CHALLENGES_MOVESET_RANDOMIZER\]) validate_starter_moveset(run, m);/    (void)validate_starter_moveset;/'
plant trace starter-validation-level-5 gc_challenge.c 's/ok = rows\[k\].move == p->moves\[i\] \&\& rows\[k\].level <= 5;/ok = rows[k].move == p->moves[i] \&\& rows[k].level <= 4;/'
plant trace starter-validation-no-eggs gc_challenge.c 's/(run->sys->starters\[root\].egg_moves \& (1u << k))) ok = true;/0) ok = true;/'
# the TM shuffles (gc_learnset.c, reward-core's gen_tm and gc_reward.c's callback): the "T" lines' lists and the "H" lines' draws
plant trace tms-seed-offset gc_learnset.c 's/pr_seed_shift(&s, &rnd_ctx.seed, 500 \* species);/pr_seed_shift(\&s, \&rnd_ctx.seed, 400 * species);/'
plant trace tms-shuffle-bound gc_learnset.c 's/^        for (int i = n - 1; i > 0; i--) {$/        for (int i = n - 1; i > 1; i--) {/'
plant trace tms-global-list-all-moves gc_learnset.c 's/^            if (pr_tm_tier\[i\] >= 0) list\[n++\] = (uint16_t)i;$/            list[n++] = (uint16_t)i;/'
plant trace tms-cache-ignores-species gc_learnset.c 's/if (cached_species != species || cached_seed.len/if (cached_species < 0 || cached_seed.len/'
plant trace tms-one-short gc_learnset.c 's/^    const int k = count < cached_n ? count : cached_n;$/    const int k = count < cached_n ? (count > 0 ? count - 1 : 0) : cached_n;/'
plant trace tms-fusion-part-dropped gc_learnset.c 's/^    for (int part = 0; part < 2; part++) {$/    for (int part = 0; part < 1; part++) {/'
plant trace tms-fusion-duplicates gc_learnset.c 's/^            if (dup) continue;$/            if (0) continue;/'
plant trace tms-player-not-shuffled gc_learnset.c 's/    if (n < 0 || !rnd_ctx.value) return n;/    if (n < 0 || 1) return n;/'
plant trace tms-callback-not-set gc_reward.c 's/^    if (gc_moveset_randomizer_value()) { c->tm_compat = tm_compat;/    if (0) { c->tm_compat = tm_compat;/'
plant trace tms-reward-adds-species-lists reward-core/src/reward.c 's/for (int part = 0; part < 2 \&\& !ctx->tm_compat; part++) {/for (int part = 0; part < 2; part++) {/'
# move-based evolutions (gc_mon.c): value 2, Tyrogue, the fusion's evolutions
plant trace evo-value-1-applies gc_mon.c 's/if (gc_moveset_randomizer_value() < 2) return;/if (gc_moveset_randomizer_value() < 1) return;/'
plant trace evo-move-not-waived gc_mon.c 's/^    \*waive = 1u << GC_EVO_MOVE;$/    *waive = 0;/'
plant trace evo-level-49 gc_mon.c 's/if (e->level == 1) \*level = 50;/if (e->level == 1) *level = 49;/'
plant trace evo-level-51 gc_mon.c 's/if (e->level == 1) \*level = 50;/if (e->level == 1) *level = 51;/'
plant trace evo-level-always-50 gc_mon.c 's/if (e->level == 1) \*level = 50;/*level = 50;/'
plant trace evo-tyrogue-no-move-check gc_mon.c 's/ || m->b.moves\[k\] == MOVE_ID_RAPID_SPIN) return;/) return;/'
plant trace evo-tyrogue-seed gc_mon.c 's/pr_run_seed_offset_rng(&run->run, (int)m->b.id, NULL);/pr_run_seed_offset_rng(\&run->run, (int)m->b.id + 1, NULL);/'
plant trace evo-tyrogue-pick-of-two gc_mon.c 's/pr_rng_seed_int(&r, 3, 0)\]) \*waive = ~0u;/pr_rng_seed_int(\&r, 2, 0)]) *waive = ~0u;/'
plant trace evo-tyrogue-waives-moves-only gc_mon.c 's/\*waive = ~0u;/*waive = 1u << GC_EVO_MOVE;/'
plant trace evo-fusion-not-waived gc_mon.c 's/if (!conditions_fulfilled(run, m, e, false, true, waive, -1)) continue;/if (!conditions_fulfilled(run, m, e, false, true, 0, -1)) continue;/'
plant trace evo-fusion-level-unchanged gc_mon.c 's/if (e->item || m->b.level < level || !pre_form_identity(m, e, true)) continue;/if (e->item || m->b.level < e->level || !pre_form_identity(m, e, true)) continue;/'
# the mystery encounters' movesets (gc_me_randomize_moveset)
plant trace me-seed-offset gc_learnset.c 's/pr_seed_shift(&s, &rnd_ctx.seed, (int)m->b.id);/pr_seed_shift(\&s, \&rnd_ctx.seed, (int)m->b.id + 1);/'
plant trace me-shuffle-bound gc_learnset.c '/^bool gc_me_randomize_moveset/,/^}/s/for (int i = count - 1; i > 0; i--) {/for (int i = count - 1; i > 1; i--) {/'
plant trace me-first-move-kept gc_learnset.c 's/^    for (int k = 0; k < 4; k++) { m->b.max_pp_override\[k\] = -1; gc_mon_set_move(m, k, shuffled\[k\]); }/    for (int k = 1; k < 4; k++) { m->b.max_pp_override[k] = -1; gc_mon_set_move(m, k, shuffled[k]); }/'
plant trace me-fifth-move gc_learnset.c 's/^    for (int k = 0; k < 4; k++) { m->b.max_pp_override\[k\] = -1; gc_mon_set_move(m, k, shuffled\[k\]); }/    for (int k = 0; k < 4; k++) { m->b.max_pp_override[k] = -1; gc_mon_set_move(m, k, shuffled[k + 1]); }/'
plant trace me-pool-not-valid-moves gc_learnset.c 's/    const uint16_t \*valid = gc_moveset_randomizer_moves(&count);/    const uint16_t *valid = gc_moveset_randomizer_moves(\&count); count = count > 1 ? count - 1 : count;/'
# the host test: the value reaches the readers, a new run clears it, the egg moves, Eternatus
plant host sync-drops-value gc_challenge.c 's/    gc_moveset_randomizer_set(r->mode == GAME_MODES_CHALLENGE ? set->value\[CHALLENGES_MOVESET_RANDOMIZER\] : 0, \&r->seed);/    gc_moveset_randomizer_set(0, \&r->seed);/'
plant host new-run-keeps-value gc_run.c 's/    gc_moveset_randomizer_set(0, NULL);   \/\* a new run has no challenge \*\//    (void)0;/'
plant host sync-drops-run-field gc_challenge.c 's/    r->challenge_moveset_randomizer = set->value\[CHALLENGES_MOVESET_RANDOMIZER\];/    (void)0;/'
plant host egg-relearn-ignores-randomizer gc_reward.c 's/(run->challenges.value\[CHALLENGES_FRESH_START\] || run->challenges.value\[CHALLENGES_MOVESET_RANDOMIZER\]));/run->challenges.value[CHALLENGES_FRESH_START]);/'
plant host egg-relearn-ignores-fresh-start gc_reward.c 's/(run->challenges.value\[CHALLENGES_FRESH_START\] || run->challenges.value\[CHALLENGES_MOVESET_RANDOMIZER\]));/run->challenges.value[CHALLENGES_MOVESET_RANDOMIZER]);/'
plant host eternatus-any-wave run-core/src/pokemongen.c 's/run->challenge_moveset_randomizer \&\& ctx->wave == 200)/run->challenge_moveset_randomizer \&\& ctx->wave >= 199)/'
plant host eternatus-without-randomizer run-core/src/pokemongen.c 's/run->mode == GAME_MODES_CHALLENGE \&\& run->challenge_moveset_randomizer \&\& ctx->wave == 200)/run->mode == GAME_MODES_CHALLENGE \&\& ctx->wave == 200)/'
echo "moveset randomizer plants: $total run, $fails not caught"
[ "$fails" = 0 ]

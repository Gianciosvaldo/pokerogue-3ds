#!/bin/sh
# tests/challenge_host_test.c (and, for the plants that name one, tests/catch_test.c or tests/mystery_teleport_test.c): show they can fail. Each plant
# changes one line of a copy of game-core (or, for a FILE under battle-core/ or run-core/, of that core); every copy's test must exit with the plant's status
# (1, the tests' CHECK; 134, an assert's abort).
# Usage: tools/challengehostplant.sh
set -e
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd)
WORK=${WORK:-/tmp/game-core-challenge-host-plant}
fails=0; total=0
plant() {
  NAME=$1; FILE=$2; EXPR=$3; TEST=${4:-challenge_host_test}; WANT=${5:-1}
  W="$WORK/$NAME"
  rm -rf "$W"; mkdir -p "$W/game-core"
  (cd "$HERE" && tar cf - --exclude=./build .) | tar xf - -C "$W/game-core"
  mkdir -p "$W/build"
  case $FILE in
  battle-core/*|run-core/*)
    # a battle-core or run-core plant: copies of every core (run-core and ai-core build battle-core from their own ../battle-core), built from scratch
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
  make -s -j8 -C "$W/game-core" BUILD="$W/build" "$W/build/$TEST" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$W/build/$TEST" >"$W/out.txt" 2>&1 || st=$?
  echo "$NAME ($TEST): exit $st"
  total=$((total + 1)); [ "$st" = "$WANT" ] || fails=$((fails + 1))
  [ -n "${KEEP_WORK:-}" ] || rm -rf "$W"   # each copy holds a build: the disk would fill
}
plant randomizer-not-played gc_challenge.c 's/ | (1u << CHALLENGES_MOVESET_RANDOMIZER);/;/'
plant battle-rules-not-on-the-run-battle gc_challenge.c 's/    gc_challenge_to_battle(run, \&run->bt);/    (void)0;/'
plant nuzlocke-without-hardcore gc_challenge.c 's/v\[CHALLENGES_LIMITED_CATCH\] \&\& v\[CHALLENGES_HARDCORE\]) f |= GC_RIBBON_NUZLOCKE/v[CHALLENGES_LIMITED_CATCH]) f |= GC_RIBBON_NUZLOCKE/'
plant nuzlocke-without-fresh gc_challenge.c 's/v\[CHALLENGES_FRESH_START\] \&\& v\[CHALLENGES_LIMITED_CATCH\] \&\& v\[CHALLENGES_HARDCORE\]) f |= GC_RIBBON_NUZLOCKE/v[CHALLENGES_LIMITED_CATCH] \&\& v[CHALLENGES_HARDCORE]) f |= GC_RIBBON_NUZLOCKE/'
plant flip-inverse-keeps-others gc_challenge.c 's/if (flip_or_inverse) return flip_or_inverse;/if (flip_or_inverse) return f;/'
plant fresh-max-3 gc_challenge.c 's/    2,  \/\* FRESH_START \*\//    3,  \/* FRESH_START *\//'
plant moveset-randomizer-ribbons gc_challenge.c 's/if (v\[CHALLENGES_MOVESET_RANDOMIZER\]) return 0;//'
plant save-no-value-check gc_save.c 's/||!gc_challenge_set_valid(&chal,NULL)//'
# Not planted since 4c-2 (equivalent): the save's "a challenge this build does not play" refusal (gc_save.c, chal_flags & ~played). All ten challenges of allChallenges are
# played now and the two that are not (LOWER_MAX_STARTER_COST, LOWER_STARTER_POINTS) have no value above 0, so gc_challenge_set_valid refuses such a save first; the check stays
# as the guard for the next challenge a build knows without playing.
plant finish-takes-unplayed gc_classic.c 's/gc_challenges_unplayed(run)/0/'
plant party-never-valid gc_challenge.c 's/        any_valid |= valid;/        any_valid |= 0;/'
# Limited Support and Hardcore in the run's phases (PR 3)
plant support-value-not-synced gc_challenge.c 's/r->challenge_limited_support = set->value\[CHALLENGES_LIMITED_SUPPORT\];/r->challenge_limited_support = 0;/'
plant no-heal-still-heals gc_phases.c 's/if (pr_run_get_party_heal_status(\&run->run)) gc_rq_unshift/if (1) gc_rq_unshift/'
plant no-heal-no-screen gc_phases.c 's/            gc_rq_unshift(run, gc_rp(RP_SELECT_MODIFIER, 0, 0, 0));/            (void)0;/'
plant hardcore-heal-revives gc_phases.c 's/if (prevent_revive \&\& b->hp <= 0) continue;/if (0) continue;/'
plant hardcore-heal-skips-the-living gc_phases.c 's/if (prevent_revive \&\& b->hp <= 0) continue;/if (prevent_revive) continue;/'
# Limited Catch: the catch that does not join, the obtain that does, AttemptCapturePhase's text, Teleporting Hijinks' exception
plant catch-ignores-limited gc_catch.c 's/const bool added = p->c == 1 || gc_challenge_add_to_party_ok(run);/const bool added = true;/' catch_test
plant catch-obtain-refused gc_catch.c 's/const bool added = p->c == 1 || gc_challenge_add_to_party_ok(run);/const bool added = gc_challenge_add_to_party_ok(run);/' catch_test
plant catch-text-not-told gc_battle.c 's/bt->catch_not_added = !gc_challenge_add_to_party_ok(run);/bt->catch_not_added = false;/' catch_test
plant catch-safari-text gc_catch.c 's/if (p->c == 3) gc_ev_msg(run, added ? "battle:pokemonCaught" : "battle:pokemonCaughtButChallenge"/if (p->c == 3) gc_ev_msg(run, "battle:pokemonCaught"/' catch_test
plant catch-first-wave-off gc_challenge.c 's/return gc_int((gc_run \*)run)->me_teleport_catch || run->wave % 10 == 1;/return gc_int((gc_run *)run)->me_teleport_catch || run->wave % 10 == 0;/' catch_test
plant teleport-no-catch-flag gc_teleport.c 's/    gc_int(run)->me_teleport_catch = true;.*$/    (void)0;/' mystery_teleport_test 134
plant teleport-flag-not-cleared gc_encounter.c 's/    in->me_teleport_catch = false;/    (void)0;/' mystery_teleport_test 134
# Single Type (PR 4a): the admission, the party rule's soft step, isAllowedInChallenge, TurnInitPhase's switch, the party screens' refusal, ribbons
plant single-type-unplayed gc_challenge.c 's/ | (1u << CHALLENGES_HARDCORE) | (1u << CHALLENGES_SINGLE_TYPE)$/ | (1u << CHALLENGES_HARDCORE)/'
plant type-not-on-the-battle gc_challenge.c 's/bt->challenge_type = challenge ? run->run.challenge_type : 0;/bt->challenge_type = 0;/'
plant party-soft-alone-ok gc_challenge.c 's/    if (!any_valid) { \*why = "starterSelectUiHandler:invalidParty"; return false; }/    (void)any_valid;/'
plant soft-no-item-forms gc_challenge.c 's/if (r->species == species \&\& choice_valid(set, species, r->to)) return true;/(void)r;/'
plant allowed-counts-tera battle-core/src/damage.c 's/pr_get_types(p, types, PR_TYPES_NO_TERA | PR_TYPES_BYPASS_SUMMON | PR_TYPES_IGNORE_THIRD);/pr_get_types(p, types, PR_TYPES_BYPASS_SUMMON | PR_TYPES_IGNORE_THIRD);/'
plant allowed-judges-the-foe battle-core/src/damage.c 's/    if (!bt || !p || !p->is_player) return true;/    if (!bt || !p) return true;/'
plant allowed-no-castform battle-core/src/damage.c 's/if (!of_type \&\& !(want == POKEMON_TYPE_NORMAL \&\& p->species == SPECIES_ID_CASTFORM)) return false;/if (!of_type) return false;/'
plant allowed-fainted battle-core/src/damage.c 's/return p \&\& p->hp > 0 \&\& pr_challenge_allowed(bt, p);/return p \&\& pr_challenge_allowed(bt, p);/'
plant turn-init-no-check battle-core/src/engine.c 's/    if (!any) return false;/    return false;/'
plant turn-init-leaves-only battle-core/src/engine.c 's/if (n_allowed >= battlers || (bt->double_battle \&\& !first_active)) {/if (0) {/'
plant turn-init-not-in-game-core gc_phases.c 's/if (illegal >= 0) { after_stop(run, illegal); return true; }/(void)illegal;/'
plant switch-refusal-no-energy gc_phases.c 's/: barred ? "partyUiHandler:cantBeUsed" : "partyUiHandler:noEnergy";/: "partyUiHandler:noEnergy";/'
plant switch-takes-the-barred gc_battle.c 's/if (k < 0 || k >= run->n_party || run->party\[k\].b.on_field || !gc_mon_allowed(run, \&run->party\[k\])) {/if (k < 0 || k >= run->n_party || run->party[k].b.on_field || run->party[k].b.hp <= 0) {/'
plant ribbons-for-the-barred gc_classic.c 's/if(!pr_challenge_allowed(\&run->bt,/if(0\&\&!pr_challenge_allowed(\&run->bt,/'
plant switch-screen-offers-the-barred gc_battle.c 's/s->pick_ok\[i\] = gc_mon_allowed(run, \&run->party\[i\]) \&\& !run->party\[i\].b.on_field \&\& \&run->party\[i\].b != leaving;/s->pick_ok[i] = run->party[i].b.hp > 0 \&\& !run->party[i].b.on_field \&\& \&run->party[i].b != leaving;/'
# Single Generation (PR 4b): the admission and getFixedBattle's draws at VictoryPhase and SelectBiomePhase; the trainers themselves are
# tools/evilplant.sh's (run-core:newbattle.c), which the host test checks too
plant sg-not-played gc_challenge.c 's/           | (1u << CHALLENGES_SINGLE_GENERATION) | (1u << CHALLENGES_MOVESET_RANDOMIZER);/           | (1u << CHALLENGES_MOVESET_RANDOMIZER);/'
plant sg-victory-no-draws gc_phases.c 's/        pr_reward_fixed_battle_settings(\&run->run, wave, false, \&unused);/        (void)unused;/'
plant sg-victory-each-time gc_phases.c 's/    gc_int(run)->victory_queued = true;/    (void)0;/'
plant sg-victory-before-the-last gc_phases.c 's/    for (int i = 0; i < run->n_enemy; i++) if (run->enemy\[i\].b.hp > 0) return;/    (void)0;/'
plant sg-victory-stale-rng gc_phases.c 's/        run->run.rng = bt->rng;$/        (void)0;/'
plant sg-victory-rng-not-back gc_phases.c 's/        bt->rng = run->run.rng;$/        (void)0;/'
plant sg-victory-on-x0 gc_phases.c 's/if ((endless || !pr_run_is_wave_final(mode, wave)) \&\& wave % 10) {/if (endless || !pr_run_is_wave_final(mode, wave)) {/'
plant sg-biome-no-draws gc_phases.c 's/            pr_reward_fixed_battle_settings(\&run->run, run->wave, true, \&unused);/            (void)unused;/'
plant sg-boss-no-roll gc_encounter.c 's/|| wave == CLASSIC_FIXED_BOSS_WAVES_EVIL_BOSS_1 || wave == CLASSIC_FIXED_BOSS_WAVES_EVIL_BOSS_2) {/) {/'
# Moveset Randomizer (PR 4c-2): ME_MOVESET_MODIFY at each of the seven encounters' fights (tests/challenge_me_moveset_test.c); run-core's ported mask
plant me-strong-not-randomized gc_strong.c 's/^    gc_me_randomize_moveset(boss);.*$/    (void)0;/' challenge_me_moveset_test
plant me-avarice-not-randomized gc_avarice.c 's/^    gc_me_randomize_moveset(boss);.*$/    (void)0;/' challenge_me_moveset_test
plant me-chest-not-randomized gc_chest.c 's/^    gc_me_randomize_moveset(boss);.*$/    (void)0;/' challenge_me_moveset_test
plant me-trash-not-randomized gc_trash.c 's/^    gc_me_randomize_moveset(boss);.*$/    (void)0;/' challenge_me_moveset_test
plant me-winstrate-not-randomized gc_winstrate.c 's/^    gc_me_randomize_moveset(out);.*$/    (void)0;/' challenge_me_moveset_test
plant me-breeder-not-randomized gc_breeder.c 's/^    gc_me_randomize_moveset(m);.*$/    (void)0;/' challenge_me_moveset_test
plant me-clown-not-randomized gc_clown.c 's/^        gc_me_randomize_moveset(m);.*$/        (void)0;/' challenge_me_moveset_test
plant run-core-refuses-the-randomizer run-core/include/pr/run.h 's/^                                | PR_CHALLENGE_MOVESET_RANDOMIZER,$/                                ,/' challenge_me_moveset_test
# the TM shuffles' cache, the party screens' compatibility and the callback reward-core is given (tm_shuffles in the host test)
plant tm-cache-ignores-seed gc_learnset.c 's/if (cached_species != species || cached_seed.len != rnd_ctx.seed.len || memcmp(cached_seed.u, rnd_ctx.seed.u, rnd_ctx.seed.len \* sizeof(uint16_t))) {/if (cached_species != species) {/'
plant tm-cache-ignores-species gc_learnset.c 's/if (cached_species != species || cached_seed.len/if (cached_species < 0 || cached_seed.len/'
plant tm-teaching-filter-unshuffled gc_learnset.c 's/^    if (rnd_ctx.value) {$/    if (0) {/'
plant tm-reward-callback-off gc_reward.c 's/^    if (gc_moveset_randomizer_value()) { c->tm_compat = tm_compat;/    if (0) { c->tm_compat = tm_compat;/'
plant me-randomizes-when-off gc_learnset.c 's/^    if (!rnd_ctx.value) return false;$/    if (0) return false;/' challenge_me_moveset_test
# CanLearnMoveRequirement under the randomizer and Lost at Sea (can_learn_move in the host test): the three lists it is made of
plant can-learn-no-level-moves gc_learnset.c 's/for (int i = 0; i < n; i++) if (rows\[i\].move == move) return true;/for (int i = 0; i < n; i++) if (0 \&\& rows[i].move == move) return true;/'
plant can-learn-no-tms gc_learnset.c 's/^    if (tm_compatible(m, move)) return true;$/    if (0) return true;/'
plant can-learn-no-egg-moves gc_learnset.c 's/for (int i = 0; i < ne; i++) if (egg\[i\] == move) return true;/for (int i = 0; i < ne; i++) if (0 \&\& egg[i] == move) return true;/'
plant can-learn-level-moves-from-level-1 gc_learnset.c 's/const int n = gc_level_moves(m, m->b.level, false, false, false, rows, 64);/const int n = gc_level_moves(m, 1, false, false, false, rows, 64);/'
# the trainer species filters that read level moves (tests/trainer_level_moves_test.c): the reader's kept answers, the callback game-core gives run-core, run-core's copy of it
plant trainer-moves-wrong-bit gc_learnset.c 's/if (lm_rows\[i\].move == pr_trainer_move_filter_moves\[j\]) v |= (uint16_t)(1u << j);/if (lm_rows[i].move == pr_trainer_move_filter_moves[j]) v |= (uint16_t)(1u << 0);/' trainer_level_moves_test
plant trainer-moves-kept-across-seeds gc_learnset.c 's/^    if (!same) memset(lm_mask, 0, sizeof lm_mask);$/    if (0) memset(lm_mask, 0, sizeof lm_mask);/' trainer_level_moves_test
plant trainer-moves-seed-compared-by-length gc_learnset.c 's/for (size_t i = 0; same \&\& i < next.len \&\& i < sizeof next.u/for (size_t i = 0; same \&\& i < next.len \/ 64 \&\& i < sizeof next.u/' trainer_level_moves_test
plant trainer-moves-first-move-only gc_learnset.c 's/for (int k = 0; tracked \&\& k < n; k++) {/for (int k = 0; tracked \&\& k < 1; k++) {/' trainer_level_moves_test
plant trainer-moves-untracked-no-rows gc_learnset.c 's/^            if (lm_rows\[i\].move == moves\[k\]) return true;$/            if (lm_rows[i].move == moves[k]) return false;/' trainer_level_moves_test
plant trainer-moves-no-rows-read gc_learnset.c 's/int n = gc_species_level_moves(sp->id, 0, lm_rows, ROWS_MAX);/int n = gc_species_level_moves(sp->id, 0, lm_rows, 0);/' trainer_level_moves_test
plant trainer-moves-callback-not-given gc_encounter.c 's/^    tc.level_moves_have = trainer_level_moves_have;$/    tc.level_moves_have = NULL;/' trainer_level_moves_test
plant trainer-moves-callback-dropped-in-run-core run-core/src/trainerparty.c 's/^    sc.level_moves_have = ctx->level_moves_have;$/    sc.level_moves_have = NULL;/' trainer_level_moves_test
# the wave 200 Eternatus' four Metronomes reach the battle (final_boss in tests/challenge_me_moveset_test.c)
plant final-boss-metronomes-not-applied gc_encounter.c 's/^    moveset_modify(run, m);$/    (void)0;/' challenge_me_moveset_test
plant final-boss-metronomes-without-the-randomizer gc_encounter.c 's/ || !run->run.challenge_moveset_randomizer || run->wave != 200/ || run->wave != 200/' challenge_me_moveset_test
plant final-boss-three-metronomes gc_encounter.c 's/^    for (int k = 0; k < 4; k++) gc_mon_set_move(m, k, MOVE_ID_METRONOME);$/    for (int k = 0; k < 3; k++) gc_mon_set_move(m, k, MOVE_ID_METRONOME);/' challenge_me_moveset_test
plant final-boss-metronomes-at-the-wrong-wave gc_encounter.c 's/ || run->wave != 200 || m->b.species != SPECIES_ID_ETERNATUS) return;/ || run->wave != 199 || m->b.species != SPECIES_ID_ETERNATUS) return;/' challenge_me_moveset_test
# the clean factory and the battle rules (clean_factory_and_the_rules in the host test)
plant clean-factory-takes-rule-runs gc_moveset.c 's/^    if (run->run.has_challenges \&\& (run->run.challenge_flags \& rules)) return false;$/    if (0) return false;/' challenge_me_moveset_test
plant clean-factory-takes-inverse-runs gc_moveset.c 's/^    const uint32_t rules = (1u << CHALLENGES_INVERSE_BATTLE) | (1u << CHALLENGES_FLIP_STAT);$/    const uint32_t rules = (1u << CHALLENGES_FLIP_STAT);/' challenge_me_moveset_test
plant clean-factory-takes-flip-stat-runs gc_moveset.c 's/^    const uint32_t rules = (1u << CHALLENGES_INVERSE_BATTLE) | (1u << CHALLENGES_FLIP_STAT);$/    const uint32_t rules = (1u << CHALLENGES_INVERSE_BATTLE);/' challenge_me_moveset_test
plant final-boss-pp-not-shared gc_encounter.c 's/^    m->b.pp_shared_mask = 0x0F;/    m->b.pp_shared_mask = 0;/' challenge_me_moveset_test
plant final-boss-pp-mask-lost-by-refresh gc_encounter.c 's/^    m->b.pp_shared_mask = shared;/    m->b.pp_shared_mask = 0;/' challenge_me_moveset_test
echo "challenge host plants: $total run, $fails not caught"
[ "$fails" = 0 ]

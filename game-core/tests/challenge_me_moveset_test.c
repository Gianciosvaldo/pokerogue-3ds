/* The Moveset Randomizer at the mystery encounters (part 4c-2): ME_MOVESET_MODIFY is applied by initBattleWithEnemyConfig to every enemy Pokemon whose config
 * names a moveSet, in the seven encounters that list it (Absolute Avarice, Clowning Around, the Mysterious Chest, the Expert Pokemon Breeder, the Strong Stuff,
 * the Winstrate Challenge, Trash to Treasure). tests/moveset_randomizer_diff_test.c compares the function against upstream's; this runs each encounter's own fight
 * in a Challenge Mode run with the randomizer on, and checks that every enemy Pokemon of it has the moves gc_me_randomize_moveset gives its id (so the call
 * site is there), that the same fight without the randomizer keeps the config's moves, and that no other move was changed. It also plays wild fights in a Challenge
 * run (tools/movegendiff.sh with GC_MG_RND=1 compares the generator; this is the wiring): with the randomizer on, an enemy's moves are from its randomized
 * learnset or its shuffled TM list (never the species' own level moves or egg moves), and the native generator is the one that made them. Exit 1 on a failed check. */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run;
static gc_system sys;
static int checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "Challenge ME moveset line %d: %s (screen %d)\n", __LINE__, #x, run.screen.kind); exit(1); } } while (0)

static gc_challenge_set randomizer_set(int value)
{
    gc_challenge_set s;
    memset(&s, 0, sizeof s);
    s.value[CHALLENGES_MOVESET_RANDOMIZER] = (uint8_t)value;
    s.value[CHALLENGES_LIMITED_CATCH] = value ? 0 : 1;   /* a Challenge run needs one challenge on: the plain control run has Limited Catch */
    return s;
}

/* a Challenge Mode run with the challenges `set` and a party of `n` of `species` at `level`, the way the per-encounter tests make theirs */
static void start_challenge(const char *seed, gc_challenge_set set, int wave, int biome, const int *species, int n, int level)
{
    memset(&run, 0, sizeof run);
    gc_run_new(&run, GAME_MODES_CHALLENGE, seed, 7);
    gc_system_init_defaults(&sys);
    run.sys = &sys;
    const char *why = NULL;
    CHECK(gc_run_set_challenges(&run, &set, &why));
    run.wave = wave;
    run.biome = biome;
    run.money = 100000;
    gc_items_to_battle(&run);
    run.n_party = n;
    for (int i = 0; i < n; i++) {
        gc_starter s;
        memset(&s, 0, sizeof s);
        s.species = (uint16_t)species[i];
        s.tera_type = -1;
        for (int k = 0; k < 6; k++) s.ivs[k] = 15;
        s.moves[0] = MOVE_ID_TACKLE;
        gc_mon_new_player(&run, &run.party[i], &s, level);
        run.party[i].pause_evolutions = true;
        run.party[i].b.friendship = (uint8_t)(200 - 50 * i);
        run.party_order[i] = (int8_t)i;
    }
    gc_items_to_battle(&run);
    run.battle_type = BATTLE_TYPE_WILD;
    run.ask_switch = false;
}

/* the same with the Moveset Randomizer at `value`, 0 = Limited Catch only */
static void start_run(const char *seed, int value, int wave, int biome, const int *species, int n, int level)
{
    start_challenge(seed, randomizer_set(value), wave, biome, species, n, level);
    CHECK(gc_moveset_randomizer_value() == value);
}

static void open_encounter(int type, int tier)
{
    gc_rq_reset(&gc_int(&run)->rq);
    run.mystery_type = type;
    gc_rq_unshift(&run, gc_rp(RP_MYSTERY, type, tier, 0));
    gc_run_until_screen(&run);
    CHECK(run.screen.kind == GC_SCREEN_MYSTERY);
}

static void choose(int option)
{
    const char *why = NULL;
    gc_choice ch = {GC_CH_MYSTERY, (int16_t)option, 0, 0};
    CHECK(gc_run_choose(&run, &ch, &why));
}

/* every enemy: its four moves are the ones gc_me_randomize_moveset gives its id (value > 0), or the config's first move is still the first (0) */
static void check_enemies(int want_enemies, int randomized, int first_config_move)
{
    CHECK(run.n_enemy == want_enemies);
    int changed = 0;
    for (int k = 0; k < run.n_enemy; k++) {
        gc_mon expected = run.enemy[k];
        const bool applies = gc_me_randomize_moveset(&expected);
        CHECK(applies == (gc_moveset_randomizer_value() != 0));
        if (randomized) {
            CHECK(run.enemy[k].b.n_moves == 4);
            for (int m = 0; m < 4; m++) CHECK(run.enemy[k].b.moves[m] == expected.b.moves[m] && expected.b.moves[m] != 0);
            changed++;
        }
    }
    if (!randomized && first_config_move) CHECK(run.enemy[0].b.moves[0] == first_config_move);
    CHECK(!randomized || changed == want_enemies);
}

static void strong_stuff(void)
{
    static const int party[3] = {SPECIES_ID_PIKACHU, SPECIES_ID_LAPRAS, SPECIES_ID_ONIX};
    for (int value = 0; value <= 2; value++) {
        start_run("me-strong", value, 45, BIOME_ID_PLAINS, party, 3, 50);
        open_encounter(GC_ME_THE_STRONG_STUFF, GC_ME_GREAT);
        choose(1);
        CHECK(run.screen.kind == GC_SCREEN_COMMAND && run.enemy[0].b.species == SPECIES_ID_SHUCKLE);
        check_enemies(1, value != 0, MOVE_ID_INFESTATION);
    }
}

static void absolute_avarice(void)
{
    static const int party[3] = {SPECIES_ID_PIKACHU, SPECIES_ID_LAPRAS, SPECIES_ID_ONIX};
    for (int value = 0; value <= 1; value++) {
        start_run("me-avarice", value, 45, BIOME_ID_PLAINS, party, 3, 40);
        gc_item_add(&run, "BERRY", BERRY_TYPE_SITRUS, run.party[0].b.id, 2);
        gc_items_to_battle(&run);
        open_encounter(GC_ME_ABSOLUTE_AVARICE, GC_ME_GREAT);
        choose(0);
        CHECK(run.screen.kind == GC_SCREEN_COMMAND && run.enemy[0].b.species == SPECIES_ID_GREEDENT);
        check_enemies(1, value != 0, MOVE_ID_THRASH);
    }
}

static void mysterious_chest(void)
{
    static const int party[3] = {SPECIES_ID_PIKACHU, SPECIES_ID_LAPRAS, SPECIES_ID_ONIX};
    for (int value = 0; value <= 1; value++) {
        /* the trap band of the chest's roll (0..29) starts the Gimmighoul's fight */
        for (int n = 0;; n++) {
            char seed[32];
            snprintf(seed, sizeof seed, "me-chest-%d", n);
            start_run(seed, value, 45, BIOME_ID_PLAINS, party, 3, 60);
            CHECK(n < 5000);
            if (gc_chest_roll(&run) <= 29) break;
        }
        open_encounter(GC_ME_MYSTERIOUS_CHEST, GC_ME_COMMON);
        choose(0);
        CHECK(run.screen.kind == GC_SCREEN_COMMAND && run.enemy[0].b.species == SPECIES_ID_GIMMIGHOUL);
        check_enemies(1, value != 0, MOVE_ID_NASTY_PLOT);
    }
}

static void clowning_around(void)
{
    static const int party[3] = {SPECIES_ID_SNORLAX, SPECIES_ID_PIKACHU, SPECIES_ID_GENGAR};
    for (int value = 0; value <= 1; value++) {
        start_run("me-clown", value, 120, BIOME_ID_PLAINS, party, 3, 400);
        open_encounter(GC_ME_CLOWNING_AROUND, GC_ME_ULTRA);
        choose(0);
        CHECK(run.screen.kind == GC_SCREEN_COMMAND && run.enemy[0].b.species == SPECIES_ID_MR_MIME && run.enemy[1].b.species == SPECIES_ID_BLACEPHALON);
        check_enemies(2, value != 0, MOVE_ID_TEETER_DANCE);
    }
}

static void expert_pokemon_breeder(void)
{
    static const int party[4] = {SPECIES_ID_SNORLAX, SPECIES_ID_SNORLAX, SPECIES_ID_SNORLAX, SPECIES_ID_SNORLAX};
    /* Plains: only the Ace Cleffa's config names a moveSet; Space: the other two have one too */
    for (int space = 0; space <= 1; space++) {
        for (int value = 0; value <= 1; value++) {
            start_run("me-breeder", value, 63, space ? BIOME_ID_SPACE : BIOME_ID_PLAINS, party, 4, 100);
            open_encounter(GC_ME_THE_EXPERT_POKEMON_BREEDER, GC_ME_COMMON);
            int pick[3];
            CHECK(gc_breeder_picks(&run, pick));
            choose(1);
            CHECK(run.screen.kind == GC_SCREEN_COMMAND && run.n_enemy == 3);
            CHECK(run.enemy[0].b.species == SPECIES_ID_CLEFAIRY || run.enemy[0].b.species == SPECIES_ID_CLEFFA || run.enemy[0].b.species == SPECIES_ID_CLEFABLE);
            if (value == 0) { CHECK(run.enemy[0].b.moves[0] == MOVE_ID_FIRE_PUNCH); continue; }
            /* the randomized ones are the configured ones: the first always, the other two in Space */
            for (int k = 0; k < 3; k++) {
                gc_mon expected = run.enemy[k];
                CHECK(gc_me_randomize_moveset(&expected));
                const bool configured = k == 0 || space;
                bool same = true;
                for (int m = 0; m < 4; m++) same = same && run.enemy[k].b.moves[m] == expected.b.moves[m];
                CHECK(same == configured);
            }
        }
    }
}

static void winstrate_challenge(void)
{
    static const int party[3] = {SPECIES_ID_SNORLAX, SPECIES_ID_SNORLAX, SPECIES_ID_SNORLAX};
    for (int value = 0; value <= 1; value++) {
        start_run("me-winstrate", value, 154, BIOME_ID_PLAINS, party, 3, 400);
        open_encounter(GC_ME_THE_WINSTRATE_CHALLENGE, GC_ME_ROGUE);
        choose(0);
        CHECK(run.screen.kind == GC_SCREEN_COMMAND && run.n_enemy >= 1 && run.me_battle);
        check_enemies(run.n_enemy, value != 0, 0);
    }
}

static void trash_to_treasure(void)
{
    static const int party[3] = {SPECIES_ID_MEW, SPECIES_ID_MEW, SPECIES_ID_MEW};
    for (int value = 0; value <= 1; value++) {
        start_run("me-trash", value, 123, BIOME_ID_PLAINS, party, 3, 150);
        open_encounter(GC_ME_TRASH_TO_TREASURE, GC_ME_ULTRA);
        choose(0);
        CHECK(run.screen.kind == GC_SCREEN_COMMAND && run.enemy[0].b.species == SPECIES_ID_GARBODOR);
        check_enemies(1, value != 0, MOVE_ID_GUNK_SHOT);
    }
}

/* wild fights (a Pikachu party at 30 on Plains, waves 20..49): the moves come from the learnset the run sees, and most are made by the generator */
static void wild_fights(void)
{
    static const int party[1] = {SPECIES_ID_PIKACHU};
    for (int value = 0; value <= 2; value++) {
        int moves = 0, outside = 0, plain = 0, stand_ins = 0, battles = 0;
        for (int n = 0; n < 30; n++) {
            char seed[32];
            snprintf(seed, sizeof seed, "me-wild-%d", n);
            start_run(seed, value, 20 + n, BIOME_ID_PLAINS, party, 1, 30);
            gc_new_battle(&run);
            if (run.battle_type != BATTLE_TYPE_WILD) continue;   /* a mystery encounter or a trainer rolled instead */
            CHECK(run.n_enemy >= 1);
            battles++;
            stand_ins += (int)run.stubs[GC_STUB_ENEMY_MOVESET];
            for (int k = 0; k < run.n_enemy; k++) {
                const gc_mon *e = &run.enemy[k];
                static gc_learn_row rows[512];
                static uint16_t tms[PR_REWARD_MAX_TM_SET];
                const int nr = gc_level_moves(e, 1, true, true, true, rows, 512);
                const int nt = gc_mon_compatible_tms(e, tms, PR_REWARD_MAX_TM_SET);
                const pr_species *sp = gc_species(e->b.species);
                CHECK(nr > 0 && nt >= 0 && e->b.n_moves > 0);
                for (int m = 0; m < e->b.n_moves; m++) {
                    bool in = false, own = false;
                    for (int i = 0; i < nr; i++) in |= rows[i].move == e->b.moves[m];
                    for (int i = 0; i < nt; i++) in |= tms[i] == e->b.moves[m];
                    for (int i = 0; sp && i < sp->level_moves.n; i++) own |= sp->level_moves.v[i].move == e->b.moves[m];
                    moves++;
                    outside += !in;
                    plain += own;
                }
            }
        }
        CHECK(battles > 15 && moves > 60 && outside == 0);
        /* the randomizer's learnset has almost nothing of the species' own: a few coincidences only */
        if (value) CHECK(plain * 10 < moves);
        else CHECK(plain * 10 > moves * 8);
        CHECK(stand_ins * 3 < battles);   /* the generator made the moves of most of them */
    }
}

/* A run with the Ability Randomizer gets its enemies like any other: run-core did not list the challenge, so every battle was a stand-in (a lone wild Rattata),
 * and the generator did not list it either, so wild movesets were the stand-in's. The changed abilities are what the generator weighs moves by
 * (tools/movegendiff.sh with GC_MG_RND=1, tools/evildiff.sh with DIFF_AR=1 and run-core's wildenemy differential with DIFF_AR=1 compare all three) */
static void ability_randomizer_wilds(void)
{
    static const int party[1] = {SPECIES_ID_PIKACHU};
    for (int value = 1; value <= 3; value++) {
        int battles = 0;
        for (int n = 0; n < 30; n++) {
            char seed[32];
            snprintf(seed, sizeof seed, "ar-wild-%d", n);
            gc_challenge_set set;
            memset(&set, 0, sizeof set);
            set.value[CHALLENGES_ABILITY_RANDOMIZER] = (uint8_t)value;
            start_challenge(seed, set, 20 + n, BIOME_ID_PLAINS, party, 1, 30);
            gc_new_battle(&run);
            if (run.battle_type != BATTLE_TYPE_WILD) continue;
            battles++;
            CHECK(run.n_enemy >= 1 && run.enemy[0].b.n_moves > 0);
            CHECK(run.stubs[GC_STUB_UNPORTED_ENEMY] == 0 && run.stubs[GC_STUB_ENEMY_MOVESET] == 0);
        }
        CHECK(battles > 15);
        /* the rival's fight at wave 8 is still a trainer's */
        gc_challenge_set set;
        memset(&set, 0, sizeof set);
        set.value[CHALLENGES_ABILITY_RANDOMIZER] = (uint8_t)value;
        start_challenge("ar-rival", set, 7, BIOME_ID_PLAINS, party, 1, 30);
        gc_new_battle(&run);
        CHECK(run.wave == 8 && run.battle_type == BATTLE_TYPE_TRAINER && run.n_enemy >= 1);
        CHECK(run.stubs[GC_STUB_UNPORTED_ENEMY] == 0 && run.stubs[GC_STUB_ENEMY_MOVESET] == 0);
    }
}

/* ChallengeType.MOVESET_MODIFY (applyMovesetModify, the last step of EnemyPokemon's constructor): the wave 200 enemy Eternatus has four Metronomes. Played through the
 * real NewBattlePhase + EncounterPhase (gc_new_battle), not run-core's generated record: that one had them already and the battle did not */
static void final_boss(void)
{
    static const int party[1] = {SPECIES_ID_PIKACHU};
    for (int value = 0; value <= 2; value++) {
        for (int inverse = 0; inverse <= 1; inverse++) {
            for (int wave = 198; wave <= 199; wave++) {
                start_run("final-boss", value, wave, BIOME_ID_END, party, 1, 100);
                if (inverse) {
                    gc_challenge_set set = randomizer_set(value);
                    set.value[CHALLENGES_INVERSE_BATTLE] = 1;
                    const char *why = NULL;
                    CHECK(gc_run_set_challenges(&run, &set, &why));
                }
                run.run.mode = GAME_MODES_CHALLENGE;
                gc_new_battle(&run);
                CHECK(run.wave == wave + 1 && run.n_enemy >= 1);
                const gc_mon *e = &run.enemy[0];
                if (run.wave != 200) continue;   /* the neighbour wave has no Eternatus, and its enemy keeps its own moves */
                CHECK(e->b.species == SPECIES_ID_ETERNATUS);
                CHECK(e->b.n_moves == 4);
                int fixed[4];
                pr_run_get_eternatus_moveset(e->b.form, inverse != 0, fixed);
                for (int k = 0; k < 4; k++) {
                    CHECK(e->b.pp_used[k] == 0 && e->b.max_pp_override[k] == -1);
                    if (value) {
                        CHECK(e->b.moves[k] == MOVE_ID_METRONOME && e->b.pp_up[k] == 0);
                    } else {
                        CHECK(e->b.moves[k] == fixed[k] && e->b.moves[k] != MOVE_ID_METRONOME);   /* no randomizer: the usual set, the form's Recover with its -4 PP ups */
                        CHECK(e->b.pp_up[k] == (fixed[k] == MOVE_ID_RECOVER ? -4 : 0));
                    }
                }
            }
        }
    }
}

/* gc_enemy_moveset's clean factory (run-core's pr_run_enemy_moveset: Smeargle, Eternatus, Caterpie, Weedle, Magikarp and Ditto) knows no battle rule: a Challenge run with Inverse
 * Battle or Flip Stat goes to the weighted generator (gc_movegen.c, validated with both), which the first half of this file's final boss test depends on (Earth Power, not
 * Flamethrower). For each rule, 6 species x 34 levels x 40 seeds: the moves with the rule on (the guard) and with the run's has_challenges taken off for the call (what the clean
 * factory alone gives) are compared. Inverse Battle must differ for Eternatus (every case) and Passives for none (so it is not guarded).
 * 1.12.3.0: Caterpie, Weedle, Magikarp and Ditto no longer take the clean factory at all (it knows neither the Tera-type STAB move nor the two damaging moves, see gc_moveset.c), so
 * Flip Stat, which only changed those four, no longer differs between the two calls: both are the weighted generator. The counts as measured: Inverse 1,360 of 8,160, Flip Stat 0
 * (was 308 with the factory), Passives 0. */
static void clean_factory_and_the_rules(void)
{
    static const int species[6] = {SPECIES_ID_CATERPIE, SPECIES_ID_WEEDLE, SPECIES_ID_MAGIKARP, SPECIES_ID_DITTO, SPECIES_ID_SMEARGLE, SPECIES_ID_ETERNATUS};
    static const int rules[3] = {CHALLENGES_INVERSE_BATTLE, CHALLENGES_FLIP_STAT, CHALLENGES_PASSIVES};
    unsigned differ[3] = {0, 0, 0};
    for (int r = 0; r < 3; r++) {
        for (int si = 0; si < 6; si++) {
            for (int level = 1; level <= 100; level += 3) {
                for (int seed = 0; seed < 40; seed++) {
                    char name[16];
                    snprintf(name, sizeof name, "clean%d", seed);
                    memset(&run, 0, sizeof run);
                    gc_run_new(&run, GAME_MODES_CHALLENGE, name, 7);
                    gc_system_init_defaults(&sys);
                    run.sys = &sys;
                    gc_challenge_set set;
                    memset(&set, 0, sizeof set);
                    set.value[CHALLENGES_LIMITED_CATCH] = 1;
                    set.value[rules[r]] = rules[r] == CHALLENGES_PASSIVES ? 2 : 1;
                    const char *why = NULL;
                    CHECK(gc_run_set_challenges(&run, &set, &why));
                    run.wave = 50;
                    run.biome = BIOME_ID_PLAINS;
                    run.battle_type = BATTLE_TYPE_WILD;
                    pr_enemy_gen g;
                    memset(&g, 0, sizeof g);
                    g.fusion_species = -1;
                    static gc_mon on, off;
                    memset(&on, 0, sizeof on);
                    memset(&off, 0, sizeof off);
                    gc_mon_new_enemy(&run, &on, species[si], level, &g, 0);
                    off = on;
                    const pr_rng saved = run.run.rng;
                    const bool made_on = gc_enemy_moveset(&run, &on, &g);
                    const pr_rng after_on = run.run.rng;
                    run.run.rng = saved;
                    run.run.has_challenges = false;
                    const bool made_off = gc_enemy_moveset(&run, &off, &g);
                    run.run.has_challenges = true;
                    CHECK(made_on && made_off);
                    if (made_on != made_off || memcmp(on.b.moves, off.b.moves, sizeof on.b.moves) || memcmp(on.b.pp_up, off.b.pp_up, sizeof on.b.pp_up)
                        || memcmp(&after_on, &run.run.rng, sizeof after_on)) differ[r]++;
                }
            }
        }
    }
    CHECK(differ[0] >= 1000);   /* Eternatus in every case */
    CHECK(differ[1] == 0);
    CHECK(differ[2] == 0);
}

/* The four Metronomes are one PokemonMove object upstream (`new Array(4).fill(new PokemonMove(MoveId.METRONOME))`): one ppUsed for the four slots, so ten uses in all
 * (Metronome has 10 PP), then Struggle. Played through the real queue (NewBattlePhase + EncounterPhase, then the turns, the party only Splashing): the four slots show
 * the same PP used every turn, it rises by one a turn up to 10 (what the enemy chose is whichever slot it chose), it stops at 10, and the turn after that is Struggle's recoil.
 * Eternatus Eternamaxes when that recoil takes it under its last segment (a new moveset, not the randomizer's): the loop ends there. */
static void final_boss_pp(void)
{
    static const int party[6] = {SPECIES_ID_SHUCKLE, SPECIES_ID_SHUCKLE, SPECIES_ID_SHUCKLE, SPECIES_ID_SHUCKLE, SPECIES_ID_SHUCKLE, SPECIES_ID_SHUCKLE};
    for (int value = 1; value <= 2; value++) {
        start_run("final-boss-pp", value, 199, BIOME_ID_END, party, 6, 100);
        for (int i = 0; i < 6; i++) {
            run.party[i].b.n_moves = 1;
            run.party[i].b.moves[0] = MOVE_ID_SPLASH;
        }
        run.run.mode = GAME_MODES_CHALLENGE;
        gc_rq_push(&run, gc_rp(RP_NEW_BATTLE, 0, 0, 0));
        gc_run_until_screen(&run);
        gc_event ev;
        while (gc_run_next_event(&run, &ev)) {}
        CHECK(run.wave == 200 && run.screen.kind == GC_SCREEN_COMMAND);
        const pr_pokemon *e = run.bt.field[2];
        CHECK(e && e->species == SPECIES_ID_ETERNATUS && e->n_moves == 4 && e->pp_shared_mask == 0x0F);
        const uint32_t id = e->id;
        int used = 0, exhausted_turns = 0, last_hp = e->hp;
        for (int turn = 0; turn < 16; turn++) {
            const char *why = NULL;
            for (int guard = 0; guard < 8 && run.screen.kind == GC_SCREEN_SWITCH; guard++) {
                gc_choice pick = {GC_CH_PICK, -1, 0, 0};
                for (int k = 0; k < run.n_party && pick.a < 0; k++) if (run.party[k].b.hp > 0 && !run.party[k].b.on_field) pick.a = (int16_t)k;
                CHECK(pick.a >= 0 && gc_run_choose(&run, &pick, &why));
                while (gc_run_next_event(&run, &ev)) {}
            }
            CHECK(run.screen.kind == GC_SCREEN_COMMAND);
            gc_choice fight = {GC_CH_FIGHT, 0, -1, 0};
            CHECK(gc_run_choose(&run, &fight, &why));
            while (gc_run_next_event(&run, &ev)) {}
            e = run.bt.field[2];
            if (!e || e->id != id || e->species != SPECIES_ID_ETERNATUS || e->moves[0] != MOVE_ID_METRONOME) break;   /* Eternamax: its own moveset */
            CHECK(e->pp_used[0] == e->pp_used[1] && e->pp_used[1] == e->pp_used[2] && e->pp_used[2] == e->pp_used[3]);
            CHECK(e->pp_used[0] >= used && e->pp_used[0] <= 10);
            if (used < 10) CHECK(e->pp_used[0] <= used + 1);   /* one use a turn at most (the enemy moves once) */
            if (used == 10) {
                CHECK(e->pp_used[0] == 10);
                if (e->hp < last_hp) exhausted_turns++;   /* Struggle's recoil */
            }
            used = e->pp_used[0];
            last_hp = e->hp;
        }
        CHECK(used == 10);            /* the pool ran out within 16 turns: a slot of its own would last 40 */
        CHECK(exhausted_turns >= 1);  /* and the enemy then Struggled */
    }
}

int main(void)
{
    wild_fights();
    ability_randomizer_wilds();
    final_boss();
    clean_factory_and_the_rules();
    final_boss_pp();
    strong_stuff();
    absolute_avarice();
    mysterious_chest();
    clowning_around();
    expert_pokemon_breeder();
    winstrate_challenge();
    trash_to_treasure();
    printf("Challenge ME moveset: %d checks passed\n", checks);
    return 0;
}

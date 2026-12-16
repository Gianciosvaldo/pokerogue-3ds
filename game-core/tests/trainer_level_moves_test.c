#define _POSIX_C_SOURCE 200809L
/* The trainer species filters that read species.getLevelMoves() (Doctor/Nurse and Musician: upstream 1.12.3.0 dropped the level-move reads of Baker, Firebreather and Parasol Lady) under the Moveset Randomizer.
 * run-core's random_species asks game-core whether a species learns one of the filter's moves in this run (run-core/tools/difftest.sh ... trainerspecies compares that
 * against upstream with a recorded answer); this is the wiring and the reader:
 *  1. gc_level_moves_have_any answers what a direct read of gc_species_level_moves (the randomized rows, the reader tools/movegendiff.sh and the moveset randomizer's
 *     differential compare) says, for every species and each filter's move list, for two run seeds and both randomizer values; the answers differ from the species' own
 *     learnset and from one seed to the other, and come back when the seed does (the answers kept per species follow the value and the seed);
 *  2. a Challenge run with the randomizer draws these trainers' parties through gc_gen_trainer_party for real, with no run-core stand-in, and every member's root is one
 *     the filter keeps (read directly, not through the kept answers); the same draws without the randomizer keep to the species' own learnset.
 * Exit 1 on a failed check. */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static gc_run run;
static gc_system sys;
static int checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "Trainer level moves line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static const int FILTER_TRAINERS[2] = {TRAINER_TYPE_DOCTOR, TRAINER_TYPE_MUSICIAN};

static gc_challenge_set randomizer_set(int value)
{
    gc_challenge_set s;
    memset(&s, 0, sizeof s);
    s.value[CHALLENGES_MOVESET_RANDOMIZER] = (uint8_t)value;
    s.value[CHALLENGES_LIMITED_CATCH] = value ? 0 : 1;   /* a Challenge run needs one challenge on: the control run has Limited Catch */
    return s;
}

static void start_run(const char *seed, int value, int wave)
{
    memset(&run, 0, sizeof run);
    gc_run_new(&run, GAME_MODES_CHALLENGE, seed, 7);
    gc_system_init_defaults(&sys);
    run.sys = &sys;
    const gc_challenge_set set = randomizer_set(value);
    const char *why = NULL;
    CHECK(gc_run_set_challenges(&run, &set, &why));
    CHECK(gc_moveset_randomizer_value() == value && run.run.challenge_moveset_randomizer == value);
    run.wave = wave;
    run.biome = BIOME_ID_PLAINS;
}

/* the direct read: does the species' level moves (form 0, this run's rows) have any of the moves */
static bool direct_have(int species, const uint16_t *moves, int n)
{
    static gc_learn_row rows[768];
    const int total = gc_species_level_moves(species, 0, rows, 768);
    CHECK(total >= 0);
    for (int i = 0; i < total; i++)
        for (int k = 0; k < n; k++)
            if (rows[i].move == moves[k]) return true;
    return false;
}

/* the species' own learnset, what a run without the randomizer reads */
static bool plain_have(int species, const uint16_t *moves, int n)
{
    const pr_species *sp = gc_species(species);
    CHECK(sp != NULL);
    for (int i = 0; i < sp->level_moves.n; i++)
        for (int k = 0; k < n; k++)
            if (sp->level_moves.v[i].move == moves[k]) return true;
    return false;
}

static double now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
}

/* 1. the reader, over every species of the table and each of the two lists (a move no filter lists is read the long way) */
static unsigned answers[2][2][6];   /* [seed][value - 1][list]: how many species said yes */
static void reader(void)
{
    static const uint16_t untracked[1] = {MOVE_ID_TACKLE};
    CHECK(pr_trainer_move_filter_count == 2);
    for (int value = 1; value <= 2; value++) {
        for (int s = 0; s < 2; s++) {
            start_run(s ? "level-moves-seed-b" : "level-moves-seed-a", value, 30);
            unsigned differ_plain = 0;
            if (s == 0 && value == 1) {   /* what a first draw costs: every species' rows read once, then the kept answers */
                for (int round = 0; round < 2; round++) {
                    const double t0 = now_ms();
                    for (int i = 0; i < PR_SPECIES_COUNT; i++)
                        (void)gc_level_moves_have_any(pr_species_table[i].id, &pr_trainer_move_filter_moves[pr_trainer_move_filters[0].moves_start], pr_trainer_move_filters[0].n_moves);
                    printf("  %s answers for %d species: %.1f ms (host)\n", round ? "kept" : "first", PR_SPECIES_COUNT, now_ms() - t0);
                }
            }
            for (int pass = 0; pass < 2; pass++) {   /* the second pass reads the kept answers */
                for (int f = 0; f <= pr_trainer_move_filter_count; f++) {
                    const uint16_t *moves = f < pr_trainer_move_filter_count ? &pr_trainer_move_filter_moves[pr_trainer_move_filters[f].moves_start] : untracked;
                    const int n = f < pr_trainer_move_filter_count ? pr_trainer_move_filters[f].n_moves : 1;
                    unsigned yes = 0;
                    for (int i = 0; i < PR_SPECIES_COUNT; i++) {
                        const int id = pr_species_table[i].id;
                        if (i && !id) continue;
                        const bool direct = direct_have(id, moves, n);
                        CHECK(gc_level_moves_have_any(id, moves, n) == direct);
                        yes += direct;
                        if (pass == 0 && direct != plain_have(id, moves, n)) differ_plain++;
                    }
                    if (pass == 0) answers[s][value - 1][f] = yes;
                }
            }
            CHECK(differ_plain > 200);   /* the randomized rows are not the species' own */
        }
        /* a different seed gives other answers, the first one's give the same ones again */
        unsigned moved = 0;
        for (int f = 0; f < pr_trainer_move_filter_count; f++) moved += answers[0][value - 1][f] != answers[1][value - 1][f];
        CHECK(moved >= 2);   /* both lists (the pin's five needed three of them) */
        start_run("level-moves-seed-a", value, 30);
        for (int f = 0; f < pr_trainer_move_filter_count; f++) {
            const uint16_t *moves = &pr_trainer_move_filter_moves[pr_trainer_move_filters[f].moves_start];
            const int n = pr_trainer_move_filters[f].n_moves;
            unsigned yes = 0;
            for (int i = 0; i < PR_SPECIES_COUNT; i++) {
                const int id = pr_species_table[i].id;
                if (i && !id) continue;
                yes += gc_level_moves_have_any(id, moves, n);
            }
            CHECK(yes == answers[0][value - 1][f]);
        }
        /* the seed changes with no reset between (the value stays): the kept answers go, the other seed's come */
        start_run("level-moves-seed-b", value, 30);
        const pr_seedstr seed_b = run.run.seed;
        start_run("level-moves-seed-a", value, 30);
        for (int i = 0; i < PR_SPECIES_COUNT; i++)   /* every species' answers kept for seed a */
            for (int f = 0; f < pr_trainer_move_filter_count; f++)
                (void)gc_level_moves_have_any(pr_species_table[i].id, &pr_trainer_move_filter_moves[pr_trainer_move_filters[f].moves_start], pr_trainer_move_filters[f].n_moves);
        gc_moveset_randomizer_set(value, &seed_b);
        for (int f = 0; f < pr_trainer_move_filter_count; f++) {
            const uint16_t *moves = &pr_trainer_move_filter_moves[pr_trainer_move_filters[f].moves_start];
            const int n = pr_trainer_move_filters[f].n_moves;
            unsigned yes = 0;
            for (int i = 0; i < PR_SPECIES_COUNT; i++) yes += gc_level_moves_have_any(pr_species_table[i].id, moves, n);
            CHECK(yes == answers[1][value - 1][f]);
        }
    }
}

/* the species the trainer type's filter keeps in this run, as run-core's random_species reads it with a direct read of the rows */
static const pr_trainer_species *trainer_row(int type)
{
    for (int i = 0; i < pr_trainer_species_count; i++)
        if (pr_trainer_species_data[i].type == type) return &pr_trainer_species_data[i];
    return NULL;
}
static bool kept_root(const pr_trainer_species *ts, int root)
{
    const pr_trainer_move_filter *mf = &pr_trainer_move_filters[ts->mfilter];
    const uint16_t *moves = &pr_trainer_move_filter_moves[mf->moves_start];
    for (int i = 0; i < pr_species_gen_count; i++) {
        if (pr_species_trainer[i].root != root) continue;
        const bool n = pr_trainer_species_filters[mf->n_row * pr_trainer_filter_bytes + (i >> 3)] >> (i & 7) & 1;
        const bool p = pr_trainer_species_filters[mf->p_row * pr_trainer_filter_bytes + (i >> 3)] >> (i & 7) & 1;
        if (n || (p && direct_have(pr_species_gens[i].id, moves, mf->n_moves))) return true;
    }
    return false;
}
static int root_of(int species)
{
    for (int i = 0; i < pr_species_gen_count; i++)
        if (pr_species_gens[i].id == species) return pr_species_trainer[i].root;
    return -1;
}

/* 2. the parties: Challenge runs with the randomizer at 1 and 2, and the control without it */
static unsigned parties_made, members_made, unported_seen;
static void parties(int value)
{
    for (int t = 0; t < 2; t++) {
        const int type = FILTER_TRAINERS[t];
        const pr_trainer_species *ts = trainer_row(type);
        CHECK(ts && ts->mfilter >= 0 && ts->filter >= 0);
        for (int wave = 15; wave < 200; wave += 17) {
            for (int variant = TRAINER_VARIANT_DEFAULT; variant <= TRAINER_VARIANT_FEMALE; variant++) {
                char seed[48];
                snprintf(seed, sizeof seed, "level-moves-party-%d-%d-%d", type, wave, variant);
                start_run(seed, value, wave);
                run.trainer_type = type;
                run.battle_type = BATTLE_TYPE_TRAINER;
                run.double_battle = false;
                run.trainer_variant = variant;
                const pr_party_template *tpl = gc_party_template_of(&run, type, 0, wave);
                CHECK(tpl != NULL);
                uint8_t strengths[8];
                for (int i = 0; i < tpl->size && i < 8; i++) strengths[i] = (uint8_t)tpl->strengths[i];
                int levels[PR_MAX_PARTY_TEMPLATE];
                const int n = pr_run_get_party_levels(&run.run, wave, tpl->size, strengths, tpl->strength, false, levels);
                CHECK(n >= 1);
                run.run.unported = 0;
                const bool made = gc_gen_trainer_party(&run, tpl, type, variant, levels, n);
                if (run.run.unported & PR_RUN_UNPORTED_TRAINER) unported_seen++;
                CHECK(made && !(run.run.unported & PR_RUN_UNPORTED_TRAINER));
                CHECK(run.n_enemy == n);
                parties_made++;
                for (int e = 0; e < run.n_enemy; e++) {
                    const int root = root_of(run.enemy[e].b.species);
                    CHECK(root > 0);
                    CHECK(kept_root(ts, root));
                    members_made++;
                }
            }
        }
    }
}

int main(void)
{
    reader();
    for (int value = 0; value <= 2; value++) parties(value);
    CHECK(unported_seen == 0);
    printf("Trainer level moves: %d checks passed (%u parties of %u members, no stand-in)\n", checks, parties_made, members_made);
    return 0;
}

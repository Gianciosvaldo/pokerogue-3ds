/* The generic wild moveset generator (src/gc_movegen.c) against upstream at 8555c08: replays the trace of
 * tests/movegen.producer.test.ts. "M" records are a random Pokemon (species, form, level, ability slot, gender, nature, Tera type, IVs,
 * the arena's weather) whose moveset upstream's generateAndPopulateMoveset made in executeWithSeedOffset(.., offset, seed):
 * the moves in order and the next two draws of the RNG are compared, and the stats the Pokemon had. "E" records give the
 * Move.calculateEffectivePower(pokemon) of every damaging move for such a Pokemon with a given ability: each is compared
 * exactly. An "R <run seed> <Moveset Randomizer> <Fresh Start> <Limited Catch> <Limited Support> <Hardcore> <Single Type> <Single Generation> <Inverse Battle> <Flip Stat> <Passives>" record (a trace
 * made with GC_MG_RND=1) says the cases after it are a Challenge Mode run's: the run is made again with that seed and those challenges.
 * Usage: movegen_diff_test <trace> [planted]; exit 0 only with 0 mismatches. */
#include "../src/internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run;
static gc_system sys;
static FILE *f;

static long long integer(void) { long long v; if (fscanf(f, "%lld", &v) != 1) { fputs("malformed input\n", stderr); exit(2); } return v; }
static double real(void) { double v; if (fscanf(f, "%lf", &v) != 1) { fputs("malformed input\n", stderr); exit(2); } return v; }
static void word(char *out, size_t cap)
{
    char fmt[16];
    snprintf(fmt, sizeof fmt, "%%%zus", cap - 1);
    if (fscanf(f, fmt, out) != 1) { fputs("malformed input\n", stderr); exit(2); }
}

static int bad, shown;
#define CHECK(cond, ...) do { if (!(cond)) { bad++; if (shown < 14) { shown++; fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } } while (0)

typedef struct { int species, form, level, ability_index, gender, nature, tera, ivs[6]; } shape;

static void make_mon(gc_mon *m, const shape *s, int weather, int segments)
{
    pr_enemy_gen g;
    memset(&g, 0, sizeof g);
    g.ability_index = s->ability_index;
    g.fusion_species = -1;
    g.id = 1;
    for (int k = 0; k < 6; k++) g.ivs[k] = s->ivs[k];
    g.gender = s->gender;
    g.form = s->form;
    g.nature = s->nature;
    g.tera_type = s->tera;
    g.friendship = -1;
    run.bt.weather = (uint8_t)weather;
    g.boss_segments = segments;
    gc_mon_new_enemy(&run, m, s->species, s->level, &g, 0);
}

int main(int argc, char **argv)
{
    if (argc < 2 || !(f = fopen(argv[1], "r"))) { fputs("usage: movegen_diff_test <trace>\n", stderr); return 2; }
    char c;
    if (fscanf(f, " %c", &c) != 1 || c != 'V') return 2;
    integer();
    memset(&run, 0, sizeof run);
    gc_run_new(&run, GAME_MODES_CLASSIC, "movegen", 7);
    gc_system_init_defaults(&sys);
    run.sys = &sys;
    run.wave = 45;

    int boss_cases = 0, boss_moves = 0, boss_powers = 0;
    gc_mon last_boss;
    bool have_boss = false;
    int cases = 0, unsupported = 0, moves_checked = 0, powers_checked = 0, e_cases = 0, sig = 0, four = 0;
    static int by_weather[10];
    int challenge_runs = 0, challenge_unsupported = 0, randomizer_runs[3] = {0, 0, 0};
    bool daily = false;
    while (fscanf(f, " %c", &c) == 1) {
        if (c == 'Z') break;
        if (c == 'R') {
            char run_seed[64];
            word(run_seed, sizeof run_seed);
            const int randomizer = (int)integer();
            static const int ids[10] = {CHALLENGES_FRESH_START, CHALLENGES_LIMITED_CATCH, CHALLENGES_LIMITED_SUPPORT, CHALLENGES_HARDCORE, CHALLENGES_SINGLE_TYPE,
                                       CHALLENGES_SINGLE_GENERATION, CHALLENGES_INVERSE_BATTLE, CHALLENGES_FLIP_STAT, CHALLENGES_PASSIVES, CHALLENGES_ABILITY_RANDOMIZER};
            memset(&run, 0, sizeof run);
            gc_run_new(&run, GAME_MODES_CHALLENGE, run_seed, 7);
            gc_system_init_defaults(&sys);
            run.sys = &sys;
            run.wave = 45;
            memset(&run.challenges, 0, sizeof run.challenges);
            for (int k = 0; k < 10; k++) run.challenges.value[ids[k]] = (uint8_t)integer();
            run.challenges.value[CHALLENGES_MOVESET_RANDOMIZER] = (uint8_t)randomizer;
            gc_challenge_sync(&run);
            randomizer_runs[randomizer]++;
            challenge_runs++;
            continue;
        }
        if (c == 'D') {
            char run_seed[64];
            word(run_seed, sizeof run_seed);
            memset(&run, 0, sizeof run);
            gc_run_new(&run, GAME_MODES_DAILY, run_seed, 7);
            gc_system_init_defaults(&sys);
            run.sys = &sys;
            run.wave = 45;
            daily = true;
            continue;
        }
        if (c == 'M') {
            shape s;
            const int idx = (int)integer();
            s.species = (int)integer(); s.form = (int)integer(); s.level = (int)integer(); s.ability_index = (int)integer();
            const int forced = (int)integer(), ability = (int)integer();
            s.gender = (int)integer(); s.nature = (int)integer(); s.tera = (int)integer();
            for (int k = 0; k < 6; k++) s.ivs[k] = (int)integer();
            const int weather = (int)integer(), offset = (int)integer();
            char seed_text[64];
            word(seed_text, sizeof seed_text);
            int stats[6], n, up_moves[4] = {0};
            for (int k = 0; k < 6; k++) stats[k] = (int)integer();
            n = (int)integer();
            for (int k = 0; k < n && k < 4; k++) up_moves[k] = (int)integer();
            const int d1 = (int)integer(), d2 = (int)integer();
            cases++;
            by_weather[weather]++;

            gc_mon m;
            make_mon(&m, &s, weather, 0);
            if (forced >= 0) m.b.base_ability = m.b.ability = (uint16_t)forced;   /* customPokemonData.ability */
            CHECK(m.b.ability == ability, "case %d: species %d form %d ability slot %d is %d, upstream %d", idx, s.species, s.form, s.ability_index, m.b.ability, ability);
            (void)forced;
            pr_seedstr seed;
            pr_seed_from_ascii(&seed, seed_text);
            pr_rng r = pr_run_seed_offset_rng(&run.run, offset, &seed);
            if (!gc_generate_moveset(&run, &r, &m)) {
                unsupported++;
                challenge_unsupported += challenge_runs > 0;
                if (getenv("MG_VERBOSE")) fprintf(stderr, "unsupported: case %d species %d form %d level %d\n", idx, s.species, s.form, s.level);
                continue;
            }
            const int e1 = pr_rng_seed_int(&r, 1000000, 0), e2 = pr_rng_seed_int(&r, 1000000, 0);
            CHECK(m.b.n_moves == n, "case %d: species %d form %d level %d: %d moves, upstream %d", idx, s.species, s.form, s.level, m.b.n_moves, n);
            for (int k = 0; k < n && k < 4; k++) {
                moves_checked++;
                CHECK(m.b.moves[k] == up_moves[k], "case %d: species %d form %d level %d ability %d weather %d: move %d is %d, upstream %d", idx, s.species, s.form, s.level, ability, weather, k, m.b.moves[k], up_moves[k]);
            }
            CHECK(e1 == d1 && e2 == d2, "case %d: species %d level %d: the RNG afterwards gives %d %d, upstream %d %d", idx, s.species, s.level, e1, e2, d1, d2);
            pr_update_passive(&run.bt, &m.b);   /* as for the bosses below */
            pr_calculate_stats(&run.bt, &m.b);
            for (int k = 0; k < 6; k++) CHECK(m.b.stats[k] == stats[k], "case %d: stat %d is %d, upstream %d", idx, k, m.b.stats[k], stats[k]);
            if (n == 4) four++;
            (void)sig;
        } else if (c == 'B') {
            /* a boss: the same, plus its boss segments, the passive forced on it (-1 none) and the one it has, and a double battle */
            shape s;
            const int idx = (int)integer();
            s.species = (int)integer(); s.form = (int)integer(); s.level = (int)integer(); s.ability_index = (int)integer();
            const int forced = (int)integer(), ability = (int)integer();
            s.gender = (int)integer(); s.nature = (int)integer(); s.tera = (int)integer();
            for (int k = 0; k < 6; k++) s.ivs[k] = (int)integer();
            const int weather = (int)integer(), offset = (int)integer();
            char seed_text[64];
            word(seed_text, sizeof seed_text);
            const int segments = (int)integer(), forced_passive = (int)integer(), passive = (int)integer(), dbl = (int)integer();
            int stats[6], n, up_moves[4] = {0};
            for (int k = 0; k < 6; k++) stats[k] = (int)integer();
            n = (int)integer();
            for (int k = 0; k < n && k < 4; k++) up_moves[k] = (int)integer();
            const int d1 = (int)integer(), d2 = (int)integer();
            boss_cases++;
            by_weather[weather]++;

            gc_mon m;
            make_mon(&m, &s, weather, segments);
            if (forced >= 0) m.b.base_ability = m.b.ability = (uint16_t)forced;
            m.b.custom_passive = (int16_t)forced_passive;
            run.double_battle = dbl != 0;
            CHECK(m.b.ability == ability, "boss %d: species %d form %d ability slot %d is %d, upstream %d", idx, s.species, s.form, s.ability_index, m.b.ability, ability);
            pr_battle bt;
            memset(&bt, 0, sizeof bt);
            bt.game_mode = run.run.mode;
            bt.wave_index = run.wave;
            CHECK(pr_has_passive(&bt, &m.b) && pr_get_passive_ability(&m.b) == passive, "boss %d: species %d passive %d, upstream %d", idx, s.species, pr_get_passive_ability(&m.b), passive);
            pr_seedstr seed;
            pr_seed_from_ascii(&seed, seed_text);
            pr_rng r = pr_run_seed_offset_rng(&run.run, offset, &seed);
            if (!gc_generate_moveset(&run, &r, &m)) {
                unsupported++;
                challenge_unsupported += challenge_runs > 0;
                if (getenv("MG_VERBOSE")) fprintf(stderr, "unsupported boss: case %d species %d form %d level %d\n", idx, s.species, s.form, s.level);
                continue;
            }
            const int e1 = pr_rng_seed_int(&r, 1000000, 0), e2 = pr_rng_seed_int(&r, 1000000, 0);
            CHECK(m.b.n_moves == n, "boss %d: species %d form %d level %d: %d moves, upstream %d", idx, s.species, s.form, s.level, m.b.n_moves, n);
            for (int k = 0; k < n && k < 4; k++) {
                boss_moves++;
                CHECK(m.b.moves[k] == up_moves[k], "boss %d: species %d form %d level %d ability %d passive %d weather %d double %d: move %d is %d, upstream %d", idx, s.species, s.form, s.level, ability, passive, weather, dbl, k, m.b.moves[k], up_moves[k]);
            }
            CHECK(e1 == d1 && e2 == d2, "boss %d: species %d level %d: the RNG afterwards gives %d %d, upstream %d %d", idx, s.species, s.level, e1, e2, d1, d2);
            pr_update_passive(&bt, &m.b);   /* a passive the Ability Randomizer makes Wonder Guard sets the HP to 1 */
            pr_calculate_stats(&run.bt, &m.b);
            for (int k = 0; k < 6; k++) CHECK(m.b.stats[k] == stats[k], "boss %d: stat %d is %d, upstream %d", idx, k, m.b.stats[k], stats[k]);
            run.double_battle = false;
            last_boss = m;
            have_boss = true;
        } else if (c == 'F') {
            /* the effective powers of the boss just made: its passive's attributes apply after its ability's */
            const int idx = (int)integer(), n = (int)integer();
            static uint16_t moves[1024];
            static double up[1024], got[1024];
            for (int k = 0; k < n; k++) { moves[k] = (uint16_t)integer(); up[k] = real(); }
            if (!have_boss || !gc_mg_effective_powers(&run, &last_boss, moves, n, got)) { unsupported++; continue; }
            for (int k = 0; k < n; k++) {
                boss_powers++;
                CHECK(got[k] == up[k], "boss %d: species %d ability %d passive %d: move %d power %.17g, upstream %.17g", idx, last_boss.b.species, last_boss.b.ability, last_boss.b.custom_passive, moves[k], got[k], up[k]);
            }
        } else if (c == 'E') {
            shape s;
            const int idx = (int)integer();
            s.species = (int)integer(); s.form = (int)integer(); s.level = (int)integer(); s.ability_index = (int)integer();
            const int ability = (int)integer();
            s.gender = (int)integer(); s.nature = (int)integer(); s.tera = (int)integer();
            for (int k = 0; k < 6; k++) s.ivs[k] = (int)integer();
            const int weather = (int)integer();
            for (int k = 0; k < 6; k++) integer();
            const int n = (int)integer();
            static uint16_t moves[1024];
            static double up[1024], got[1024];
            for (int k = 0; k < n; k++) { moves[k] = (uint16_t)integer(); up[k] = real(); }
            gc_mon m;
            make_mon(&m, &s, weather, 0);
            m.b.base_ability = m.b.ability = (uint16_t)ability;
            e_cases++;
            if (!gc_mg_effective_powers(&run, &m, moves, n, got)) { unsupported++; continue; }
            for (int k = 0; k < n; k++) {
                powers_checked++;
                CHECK(got[k] == up[k], "E case %d: species %d form %d level %d ability %d gender %d weather %d: move %d power %.17g, upstream %.17g", idx, s.species, s.form, s.level, ability, s.gender, weather, moves[k], got[k], up[k]);
            }
        } else {
            fprintf(stderr, "wrong record %c\n", c);
            return 2;
        }
    }
    printf("movegen bosses: %d movesets (%d moves), %d effective powers\n", boss_cases, boss_moves, boss_powers);
    printf("movegen: %d movesets (%d with four moves, %d moves), %d effective-power records (%d powers), %d unsupported, weathers", cases, four, moves_checked, e_cases, powers_checked, unsupported);
    for (int w = 0; w < 10; w++) printf(" %d", by_weather[w]);
    /* a Challenge run's case the generator declines is not a pass: a refusal that came back would otherwise compare nothing */
    CHECK(challenge_unsupported == 0, "%d cases in Challenge Mode runs were declined by the generator", challenge_unsupported);
    CHECK(!daily || unsupported == 0, "%d Daily Run cases were declined by the generator", unsupported);
    if (daily) printf("\nDaily Run cases");
    printf("\n%d Challenge Mode runs (Moveset Randomizer 0 / 1 / 2: %d / %d / %d)\n", challenge_runs, randomizer_runs[0], randomizer_runs[1], randomizer_runs[2]);
    printf("TOTAL %d\n", bad);
    return bad ? 1 : 0;
}

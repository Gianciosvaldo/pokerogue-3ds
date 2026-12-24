/* Critical captures (data/pokeball.ts getCriticalCaptureChance): a thrown ball has `chance` in 256 of a single shake check. The chance grows with the number
 * of species caught, is 2.5 times in a Daily Run whatever that number is, is multiplied by the Catching Charm (2, 2.5, 3 for one to three) and is nothing
 * under Fresh Start. battle-core computes it from what game-core puts on the battle.
 * With a file argument (tools/critcapturediff.sh) it replays upstream's answers instead: "C mode freshStart caught charm rate expected" lines. */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run;
static gc_system sys;
static int checks;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "critical capture FAIL line %d: %s\n", __LINE__, #x); exit(1); } checks++; } while (0)

static int chance(int mode, bool fresh, int caught, int charm, int rate)
{
    static pr_battle bt;
    memset(&bt, 0, sizeof bt);
    bt.game_mode = (int8_t)mode;
    bt.challenge_flags = fresh ? 1u << CHALLENGES_FRESH_START : 0;
    bt.caught_species_count = caught;
    bt.catching_charm_stacks = (uint8_t)charm;
    return pr_critical_capture_chance(&bt, rate);
}

static void formula(void)
{
    /* the species-caught steps, at the capped rate: floor(multiplier * 255 / 6) */
    static const int step[][2] = {{0, 0}, {100, 0}, {101, 21}, {200, 21}, {201, 42}, {400, 42}, {401, 63}, {600, 63}, {601, 85}, {800, 85}, {801, 106}, {1025, 106}};
    for (unsigned i = 0; i < sizeof step / sizeof *step; i++) {
        CHECK(chance(GAME_MODES_CLASSIC, false, step[i][0], 0, 255) == step[i][1]);
        CHECK(chance(GAME_MODES_ENDLESS, false, step[i][0], 0, 1000) == step[i][1]);
        CHECK(chance(GAME_MODES_CHALLENGE, false, step[i][0], 0, 255) == step[i][1]);
        CHECK(chance(GAME_MODES_CHALLENGE, true, step[i][0], 3, 255) == 0);
        CHECK(chance(GAME_MODES_DAILY, false, step[i][0], 0, 255) == 106);
    }
    CHECK(chance(GAME_MODES_CLASSIC, false, 801, 1, 255) == 212);
    CHECK(chance(GAME_MODES_CLASSIC, false, 801, 2, 255) == 265);
    CHECK(chance(GAME_MODES_CLASSIC, false, 801, 3, 255) == 318);
    CHECK(chance(GAME_MODES_DAILY, false, 0, 1, 100) == 83);
    CHECK(chance(GAME_MODES_CLASSIC, false, 0, 3, 255) == 0);
}

/* the run's species caught and Catching Charms reach the battle a ball is thrown in */
static void wiring(void)
{
    static const int party[3] = {SPECIES_ID_BULBASAUR, SPECIES_ID_CHARMANDER, SPECIES_ID_SQUIRTLE};
    gc_starter team[3];
    memset(team, 0, sizeof team);
    for (int i = 0; i < 3; i++) {
        team[i].species = (uint16_t)party[i];
        team[i].tera_type = -1;
        for (int k = 0; k < 6; k++) team[i].ivs[k] = 15;
    }
    for (int attempt = 0;; attempt++) {
        CHECK(attempt < 64);
        char seed[32];
        snprintf(seed, sizeof seed, "crit-%d", attempt);
        memset(&run, 0, sizeof run);
        gc_run_new(&run, GAME_MODES_CLASSIC, seed, 7);
        const char *why = NULL;
        CHECK(gc_run_set_starters(&run, team, 3, &why));
        if (run.battle_type == BATTLE_TYPE_WILD && run.n_enemy == 1) break;
    }
    gc_system_init_defaults(&sys);
    for (int i = 0; i <= GC_MAX_SPECIES_ID; i++) sys.dex[i].caught_attr = 0;
    for (int i = 1; i <= 450; i++) sys.dex[i].caught_attr = 1;
    run.sys = &sys;
    gc_item_add(&run, "CATCHING_CHARM", 0, 0, 2);
    run.pokeballs[POKEBALL_TYPE_POKEBALL] = 3;
    gc_event ev;
    while (gc_run_next_event(&run, &ev)) {}
    CHECK(run.screen.kind == GC_SCREEN_COMMAND);
    /* a foe a Poke Ball does not hold: a catch would add its species to the count before this reads it */
    run.enemy[0].b.species = SPECIES_ID_MEWTWO;
    run.enemy[0].b.form = 0;
    const gc_choice throw_ball = {GC_CH_BALL, POKEBALL_TYPE_POKEBALL, 0, 0};
    const char *why = NULL;
    CHECK(gc_run_choose(&run, &throw_ball, &why));
    CHECK(run.screen.kind == GC_SCREEN_COMMAND && run.pokeballs[POKEBALL_TYPE_POKEBALL] == 2);
    CHECK(run.bt.caught_species_count == 450 && run.bt.catching_charm_stacks == 2);
    CHECK(pr_critical_capture_chance(&run.bt, 255) == 159);   /* floor(2.5 * 1.5 * 255 / 6) */
}

static int replay(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); return 2; }
    int cases = 0, bad = 0, nonzero = 0, mode, fresh, caught, charm, rate, expected;
    while (fscanf(f, " C %d %d %d %d %d %d", &mode, &fresh, &caught, &charm, &rate, &expected) == 6) {
        const int got = chance(mode, fresh != 0, caught, charm, rate);
        cases++;
        nonzero += expected != 0;
        if (got != expected && bad++ < 10) printf("MISMATCH mode %d fresh %d caught %d charm %d rate %d: %d, upstream %d\n", mode, fresh, caught, charm, rate, got, expected);
    }
    fclose(f);
    printf("critical capture chance: %d cases, %d above zero\nTOTAL %d cases, %d mismatches\n", cases, nonzero, cases, bad);
    return bad || !cases;
}

int main(int argc, char **argv)
{
    if (argc > 1) return replay(argv[1]);
    formula();
    wiring();
    printf("critical capture: %d checks passed\n", checks);
    return 0;
}

/* The start of a Daily Run, pinned to what upstream (8555c08) did for two dates: TitlePhase.initDailyRun run on a headless scene for each seed, its party, items
 * and biome copied here (tests/daily-start.producer.test.ts is the producer, tools/dailystartdiff.sh the 6000-case comparison). This test needs no upstream:
 * it holds those answers (the moves and PP since 2026-12-16 from upstream's 1.12.3.0 moveset generator, the same producer run on battle-core/tools/moveset-generator-overlay-1.12.3.0.patch), and checks what a run does with them (the first battle, the session count, the same run from the same seed, a save at wave 1). */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "daily start host line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

typedef struct {
    int species, form, level, ability_index, ability, nature, gender, shiny, variant, luck, tera;
    unsigned id;
    int hp, stats[6], ivs[6], moves[4], pp[4];
} want_mon;
typedef struct { int owner; const char *key; int arg, stack; } want_item;
typedef struct {
    const char *seed;
    int trainer_id, secret_id, biome, money;
    want_mon mon[3];
    int n_items;
    want_item items[16];
} want;

static const want WANT[] = {
    {"MjAyNC0wNS0xMA==", 50814, 32432, 14, 1000,
     {
      {870, 0, 20, 0, 4, 0, -1, 0, 0, 0, 1, 384588010, 58, 58, 49, 50, 34, 33, 38, 10, 20, 25, 8, 23, 15, 249, 29, 339, 182, 15, 15, 20, 5},
      {251, 0, 20, 0, 30, 22, -1, 0, 0, 0, 13, 3578569455, 75, 75, 48, 46, 45, 59, 40, 25, 19, 5, 2, 23, 30, 60, 345, 226, 73, 20, 20, 40, 10},
      {225, 0, 20, 1, 55, 3, 1, 0, 0, 0, 14, 1124598064, 52, 52, 32, 23, 28, 24, 44, 20, 14, 4, 7, 9, 31, 196, 332, 217, 0, 15, 20, 15, 0},
     },
     14,
     {
      {-1, "EXP_SHARE", -1, 3},
      {-1, "GOLDEN_EXP_CHARM", -1, 3},
      {-1, "MAP", -1, 1},
      {-1, "ABILITY_CHARM", -1, 1},
      {-1, "SHINY_CHARM", -1, 1},
      {0, "BERRY", 8, 1},
      {0, "REVIVER_SEED", -1, 1},
      {0, "BERRY", 5, 1},
      {1, "REVIVER_SEED", -1, 1},
      {1, "SOUL_DEW", -1, 1},
      {1, "ATTACK_TYPE_BOOSTER", 0, 1},
      {2, "BASE_STAT_BOOSTER", 5, 1},
      {2, "BERRY", 0, 1},
      {2, "ATTACK_TYPE_BOOSTER", 13, 1},
     }},
    {"MjAyNi0xMi0xMA==", 33252, 27547, 7, 1000,
     {
      {92, 0, 20, 0, 26, 24, 1, 0, 0, 0, 7, 1142856602, 42, 42, 20, 18, 48, 22, 41, 2, 8, 7, 18, 19, 23, 122, 123, 212, 174, 30, 20, 5, 10},
      {235, 0, 20, 1, 101, 23, 1, 0, 0, 0, 0, 4270602446, 53, 53, 18, 22, 13, 28, 41, 7, 29, 16, 13, 13, 30, 166, 0, 0, 0, 1, 0, 0, 0},
      {251, 0, 20, 0, 30, 20, -1, 0, 0, 0, 13, 1927107194, 75, 75, 40, 48, 48, 54, 47, 27, 1, 18, 16, 21, 13, 60, 345, 219, 226, 20, 20, 25, 40},
     },
     12,
     {
      {-1, "EXP_SHARE", -1, 3},
      {-1, "GOLDEN_EXP_CHARM", -1, 3},
      {-1, "MAP", -1, 1},
      {-1, "ABILITY_CHARM", -1, 1},
      {-1, "SHINY_CHARM", -1, 1},
      {0, "BERRY", 1, 1},
      {0, "BERRY", 10, 2},
      {1, "BERRY", 1, 2},
      {1, "BERRY", 6, 1},
      {2, "ATTACK_TYPE_BOOSTER", 3, 1},
      {2, "ATTACK_TYPE_BOOSTER", 7, 1},
      {2, "BERRY", 3, 1},
     }},
};

static gc_run run, twin, loaded;
static gc_system sys, twin_sys, loaded_sys;
static unsigned char saved[GC_SAVE_MAX];

static void fresh(gc_run *r, gc_system *s, const char *seed, uint32_t entropy, const want *w)
{
    memset(s, 0, sizeof *s);
    gc_system_init_defaults(s);
    gc_run_new(r, GAME_MODES_DAILY, seed, entropy);
    r->sys = s;
    r->trainer_id = w->trainer_id;   /* the save's ids decide what is shiny */
    r->secret_id = w->secret_id;
}

static int held_of(const gc_run *r, int owner, const char *key, int arg)
{
    int n = 0;
    for (int i = 0; i < r->n_items; i++) {
        const gc_item *it = &r->items[i];
        int o = -1;
        for (int k = 0; k < r->n_party; k++) if (it->pokemon_id && r->party[k].b.id == it->pokemon_id) o = k;
        if (o == owner && !strcmp(it->key, key) && (owner < 0 || it->arg == arg)) n += it->stack;
    }
    return n;
}

static void known_answers(void)
{
    for (size_t c = 0; c < sizeof WANT / sizeof *WANT; c++) {
        const want *w = &WANT[c];
        const char *why = "";
        fresh(&run, &sys, w->seed, 1u + (uint32_t)c, w);
        CHECK(run.screen.kind == GC_SCREEN_STARTERS);
        CHECK(gc_daily_make(&run, &why));
        CHECK(run.n_party == 3 && run.biome == w->biome && run.money == w->money);
        for (int k = 0; k < 3; k++) {
            const pr_pokemon *p = &run.party[k].b;
            const want_mon *m = &w->mon[k];
            CHECK(p->species == m->species && p->form == m->form && p->level == m->level && run.party[k].ability_index == m->ability_index && p->ability == m->ability);
            CHECK(p->nature == m->nature && p->gender == m->gender && p->shiny == m->shiny && run.party[k].variant == m->variant && run.party[k].luck == m->luck);
            CHECK(p->tera_type == m->tera && p->id == m->id && p->hp == m->hp);
            for (int j = 0; j < 6; j++) CHECK(p->stats[j] == m->stats[j] && p->ivs[j] == m->ivs[j]);
            for (int j = 0; j < 4; j++) {
                CHECK((j < p->n_moves ? p->moves[j] : 0) == m->moves[j]);
                if (j < p->n_moves) CHECK(gc_move_max_pp(p, j) - p->pp_used[j] == m->pp[j]);
            }
        }
        /* every item upstream listed is held, and nothing more */
        int total = 0;
        for (int i = 0; i < w->n_items; i++) {
            const want_item *it = &w->items[i];
            CHECK(held_of(&run, it->owner, it->key, it->arg) >= it->stack);
            total += it->stack;
        }
        int have = 0;
        for (int i = 0; i < run.n_items; i++) have += run.items[i].stack;
        CHECK(have == total);
        CHECK(run.pokeballs[POKEBALL_TYPE_POKEBALL] == 5);   /* no stack was full here */

        /* then the first battle */
        gc_daily_begin(&run);
        CHECK(run.wave == 1 && run.biome == w->biome && run.money == w->money);
        CHECK(run.screen.kind == GC_SCREEN_COMMAND || run.screen.kind == GC_SCREEN_CHECK_SWITCH);
        CHECK(sys.gstats.daily_run_sessions_played == 1);

        /* the same date is the same run, whoever plays it: only the save's ids differ with the entropy, so the party's ids, moves and biome are the same */
        fresh(&twin, &twin_sys, w->seed, 900u + (uint32_t)c, w);
        CHECK(gc_run_start_daily(&twin, &why));
        for (int k = 0; k < 3; k++) CHECK(twin.party[k].b.id == run.party[k].b.id && twin.party[k].b.species == run.party[k].b.species);
        CHECK(twin.biome == run.biome);
    }
}

/* "Will you switch?" is a setting of the player's (run->ask_switch): a Daily Run's first wave never asks it (EncounterPhase: waveIndex > 1 || !isDaily), a Classic run's does */
static void no_switch_question_on_wave_one(void)
{
    const char *why = "";
    const want *w = &WANT[0];
    fresh(&run, &sys, w->seed, 11, w);
    run.ask_switch = true;
    CHECK(gc_run_start_daily(&run, &why));
    CHECK(run.wave == 1 && run.screen.kind == GC_SCREEN_COMMAND);
    gc_run_new(&twin, GAME_MODES_CLASSIC, "ask", 3);
    twin.ask_switch = true;
    gc_starter team[3];
    memset(team, 0, sizeof team);
    team[0].species = SPECIES_ID_BULBASAUR; team[1].species = SPECIES_ID_CHARMANDER; team[2].species = SPECIES_ID_SQUIRTLE;
    for (int i = 0; i < 3; i++) { team[i].tera_type = -1; memset(team[i].ivs, 15, 6); }
    CHECK(gc_run_set_starters(&twin, team, 3, &why));
    CHECK(twin.screen.kind == GC_SCREEN_CHECK_SWITCH);
}

static void date_seeds(void)
{
    char s[17];
    gc_daily_seed(2024, 5, 10, s);
    CHECK(!strcmp(s, "MjAyNC0wNS0xMA=="));   /* btoa("2024-05-10") */
    gc_daily_seed(2026, 12, 10, s);
    CHECK(!strcmp(s, "MjAyNi0xMi0xMA=="));
    gc_daily_seed(999, 1, 2, s);
    CHECK(!strcmp(s, "MDk5OS0wMS0wMg=="));   /* btoa("0999-01-02") */
}

static void refusals(void)
{
    const char *why = "";
    const want *w = &WANT[0];
    /* an event's 18-digit seed is a config upstream reads (starters, biome, items): not ported, so no run is made from it */
    fresh(&run, &sys, "123456789012345678", 5, w);
    CHECK(!gc_run_start_daily(&run, &why) && why && *why);
    /* a Classic run has no Daily start */
    gc_run_new(&run, GAME_MODES_CLASSIC, "classic", 5);
    CHECK(!gc_daily_make(&run, &why));
    /* 17 and 19 digits are ordinary seeds */
    fresh(&run, &sys, "12345678901234567", 5, w);
    CHECK(gc_run_start_daily(&run, &why));
}

/* a Daily Run saved at its first command and loaded again goes on as the run it was */
static void save_and_load(void)
{
    const want *w = &WANT[1];
    const char *why = "";
    fresh(&run, &sys, w->seed, 3, w);
    CHECK(gc_run_start_daily(&run, &why));
    while (!gc_run_can_save(&run)) { gc_event ev; CHECK(gc_run_next_event(&run, &ev) || gc_run_can_save(&run)); }
    const size_t n = gc_run_save(&run, saved, sizeof saved);
    CHECK(n > 0);
    memset(&loaded_sys, 0, sizeof loaded_sys);
    gc_system_init_defaults(&loaded_sys);
    loaded.sys = &loaded_sys;
    CHECK(gc_run_load(&loaded, saved, n, &why));
    CHECK(loaded.run.mode == GAME_MODES_DAILY && loaded.wave == 1 && loaded.biome == run.biome && loaded.n_party == 3);
    for (int k = 0; k < 3; k++) CHECK(loaded.party[k].b.id == run.party[k].b.id && loaded.party[k].b.hp == run.party[k].b.hp);
    CHECK(loaded.n_items == run.n_items && !memcmp(&loaded.run.rng, &run.run.rng, sizeof run.run.rng));
}

int main(void)
{
    known_answers();
    date_seeds();
    no_switch_question_on_wave_one();
    refusals();
    save_and_load();
    printf("daily start host test: %u checks\n", checks);
    return 0;
}

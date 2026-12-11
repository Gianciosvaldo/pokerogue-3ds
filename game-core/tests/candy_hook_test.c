/* The candy hook (gc/system.h gc_system_set_candy_hook): upstream's GameData.addStarterCandy tells the candy bar of every gain, and so does game-core, once
 * for each add that happened. Checked: the arguments (the count asked for, the count after), the cap, the paths that give candy (a catch, a starter's
 * friendship bar), what tells nothing, and that without a hook nothing changes. make candy_hook_test && build/candy_hook_test; tools/candyhookplant.sh. */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run;
static gc_system sys;
static int checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "candy hook FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

typedef struct { uint16_t species; int32_t added, now; } told;
static told log_[32];
static int n_told;
static void hook(uint16_t species, int32_t added, int32_t now) {
    if (n_told < 32) log_[n_told] = (told){species, added, now};
    n_told++;
}
static void hook_b(uint16_t species, int32_t added, int32_t now) { (void)species, (void)added, (void)now; CHECK(0 && "the replaced hook was called"); }
static void clear(void) { n_told = 0; memset(log_, 0, sizeof log_); }
static void drain(void) { gc_event ev; while (gc_run_next_event(&run, &ev)) {} }

int main(void) {
    gc_system_init_defaults(&sys);

    /* no hook: the add is what it always was */
    gc_system_set_candy_hook(NULL);
    CHECK(gc_system_add_starter_candy(&sys, SPECIES_ID_PIKACHU, 5));
    CHECK(sys.starters[SPECIES_ID_PIKACHU].candy_count == 5);

    /* the arguments: who, how many were asked for, how many it has now */
    gc_system_set_candy_hook(hook);
    clear();
    CHECK(gc_system_add_starter_candy(&sys, SPECIES_ID_PIKACHU, 7));
    CHECK(n_told == 1 && log_[0].species == SPECIES_ID_PIKACHU && log_[0].added == 7 && log_[0].now == 12);
    CHECK(gc_system_add_starter_candy(&sys, SPECIES_ID_CATERPIE, 1));
    CHECK(n_told == 2 && log_[1].species == SPECIES_ID_CATERPIE && log_[1].added == 1 && log_[1].now == 1);
    CHECK(sys.starters[SPECIES_ID_PIKACHU].candy_count == 12 && sys.starters[SPECIES_ID_CATERPIE].candy_count == 1);

    /* the cap: the count asked for is told (the bar says "+count"), the count after is the clamped one; at the cap nothing is added and nothing told */
    clear();
    CHECK(gc_system_add_starter_candy(&sys, SPECIES_ID_PIKACHU, 20000));
    CHECK(n_told == 1 && log_[0].added == 20000 && log_[0].now == 9999 && sys.starters[SPECIES_ID_PIKACHU].candy_count == 9999);
    clear();
    CHECK(!gc_system_add_starter_candy(&sys, SPECIES_ID_PIKACHU, 3));
    CHECK(n_told == 0 && sys.starters[SPECIES_ID_PIKACHU].candy_count == 9999);

    /* a bad call tells nothing */
    clear();
    CHECK(!gc_system_add_starter_candy(NULL, SPECIES_ID_PIKACHU, 1));
    CHECK(!gc_system_add_starter_candy(&sys, 0, 1));
    CHECK(!gc_system_add_starter_candy(&sys, (uint16_t)(GC_MAX_SPECIES_ID + 1), 1));
    CHECK(n_told == 0);

    /* a starter's friendship bar: each full bar is a candy, told once with the whole count, and what is left over is not */
    {
        const int cap = getStarterValueFriendshipCap(gc_starter_cost(SPECIES_ID_BULBASAUR) < 1 ? 1 : gc_starter_cost(SPECIES_ID_BULBASAUR));
        CHECK(cap > 1);
        clear();
        const int before = sys.starters[SPECIES_ID_BULBASAUR].candy_count;
        CHECK(gc_system_add_starter_friendship(&sys, SPECIES_ID_BULBASAUR, cap - 1) == 0);
        CHECK(n_told == 0);   /* the bar is not full */
        CHECK(gc_system_add_starter_friendship(&sys, SPECIES_ID_BULBASAUR, 1) == 1);
        CHECK(n_told == 1 && log_[0].species == SPECIES_ID_BULBASAUR && log_[0].added == 1 && log_[0].now == before + 1);
        clear();
        CHECK(gc_system_add_starter_friendship(&sys, SPECIES_ID_BULBASAUR, 3 * cap) == 3);
        CHECK(n_told == 1 && log_[0].added == 3 && log_[0].now == before + 4);
    }

    /* a catch: a starter species caught for the first time gives its candy (a shiny one 5 x its variant tier, a boss 2 x) */
    {
        const char *why = NULL;
        gc_system_init_defaults(&sys);
        gc_run_new(&run, GAME_MODES_CLASSIC, "candy-hook", 7);
        gc_starter s = {.species = SPECIES_ID_CATERPIE, .tera_type = POKEMON_TYPE_BUG, .moves = {MOVE_ID_TACKLE}};
        memset(s.ivs, 15, sizeof s.ivs);
        CHECK(gc_run_set_starters(&run, &s, 1, &why));
        drain();
        run.sys = &sys;
        clear();
        CHECK(gc_system_set_pokemon_caught(&sys, &run.party[0], true, false));
        CHECK(n_told == 1 && log_[0].species == SPECIES_ID_CATERPIE && log_[0].added == 1 && log_[0].now == 1);
        clear();
        CHECK(gc_system_set_pokemon_caught(&sys, &run.party[0], true, true));   /* the same from an egg: twice the candy */
        CHECK(n_told == 1 && log_[0].added == 2 && log_[0].now == 3);
        clear();
        CHECK(gc_system_set_pokemon_caught(&sys, &run.party[0], false, false));   /* an update of the entry gives none */
        CHECK(n_told == 0);
    }

    /* the hook is replaced, not stacked, and NULL takes it away */
    gc_system_set_candy_hook(hook_b);
    gc_system_set_candy_hook(hook);
    clear();
    CHECK(gc_system_add_starter_candy(&sys, SPECIES_ID_RATTATA, 2));
    CHECK(n_told == 1);
    gc_system_set_candy_hook(NULL);
    clear();
    CHECK(gc_system_add_starter_candy(&sys, SPECIES_ID_RATTATA, 2));
    CHECK(n_told == 0 && sys.starters[SPECIES_ID_RATTATA].candy_count == 4);

    printf("candy hook: %d checks\n", checks);
    return 0;
}

/* Additive resume regression. Uses the unchanged soak chooser and save path. */
#define main gcplay_program_main
#include "../tools/gcplay.c"
#undef main
#include "../src/internal.h"

static int checks;
#define VERIFY(c) do { checks++; if (!(c)) { fprintf(stderr, "FAIL resume line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static int fixtures(void)
{
    static gc_run original, loaded;
    static uint8_t buf[GC_SAVE_MAX];
    const char *why = NULL;
    gc_starter team[3] = {0};
    team[0].species = SPECIES_ID_BULBASAUR;
    team[1].species = SPECIES_ID_CHARMANDER;
    team[2].species = SPECIES_ID_SQUIRTLE;
    for (int i = 0; i < 3; i++) { team[i].tera_type = -1; memset(team[i].ivs, 15, 6); }
    for (int trainer = 0; trainer < 2; trainer++) {
        gc_run_new(&original, GAME_MODES_CLASSIC, "resume-regression", 7);
        VERIFY(gc_run_set_starters(&original, team, 3, &why));
        if (trainer) {
            original.battle_type = BATTLE_TYPE_TRAINER;
            original.enemy[0].b.ability = original.enemy[0].b.base_ability = ABILITY_ID_INTIMIDATE;
            original.enemy[0].b.ability_override = ABILITY_ID_INTIMIDATE;
            gc_battle_setup_field(&original, true);
            VERIFY(original.party[original.party_order[0]].b.stat_stages[STAT_ATK - 1] == -1);
        }
        original.wave = original.bt.wave_index = 48;
        original.mystery_type = GC_ME_FIGHT_OR_FLIGHT;
        original.mystery_tier = GC_ME_COMMON;
        original.bt.battle_rng = original.run.rng;
        original.bt.battle_rng_live = true;
        pr_rng_seed_int(&original.bt.battle_rng, 4, 0);
        for (int history = 0; history <= GC_MAX_MYSTERY_HISTORY; history += GC_MAX_MYSTERY_HISTORY) {
            original.n_mystery_history = (uint8_t)history;
            for (int i = 0; i < history; i++)
                original.mystery_history[i] = (gc_mystery_seen){GC_ME_DEPARTMENT_STORE_SALE, GC_ME_COMMON, (uint16_t)(i + 1)};
            size_t len = gc_run_save(&original, buf, sizeof buf);
            VERIFY(len > 0);
            memset(&loaded, 0xA5, sizeof loaded);
            VERIFY(gc_run_load(&loaded, buf, len, &why) && !loaded.load_dropped);
            VERIFY(loaded.n_mystery_history == original.n_mystery_history);
            VERIFY(!memcmp(loaded.mystery_history, original.mystery_history, (size_t)history * sizeof(gc_mystery_seen)));
            VERIFY(loaded.mystery_type == original.mystery_type && loaded.mystery_tier == original.mystery_tier);
            VERIFY(!memcmp(loaded.party[loaded.party_order[0]].b.stat_stages,
                           original.party[original.party_order[0]].b.stat_stages, sizeof original.party[0].b.stat_stages));
            VERIFY(loaded.enemy[0].b.on_field == original.enemy[0].b.on_field);
            VERIFY(loaded.bt.field[2] == &loaded.enemy[0].b);
            VERIFY(loaded.bt.battle_rng_live);
            VERIFY(!memcmp(&loaded.bt.battle_rng, &original.bt.battle_rng, sizeof(pr_rng)));
            for (int i = 0; i < 128; i++) {
                original.run.rng = original.bt.battle_rng;
                loaded.run.rng = loaded.bt.battle_rng;
                int a = -1, b = -1, at = -1, bt = -1;
                VERIFY(gc_mystery_select(&original, &a, &at) == gc_mystery_select(&loaded, &b, &bt));
                VERIFY(a == b && at == bt);
                VERIFY(!memcmp(&original.run.rng, &loaded.run.rng, sizeof(pr_rng)));
                VERIFY(pr_rng_seed_int(&original.bt.battle_rng, 256, 0) == pr_rng_seed_int(&loaded.bt.battle_rng, 256, 0));
            }
        }
        original.n_mystery_history = GC_MAX_MYSTERY_HISTORY + 1;
        VERIFY(gc_run_save(&original, buf, sizeof buf) == 0);
        original.n_mystery_history = 1;
        original.mystery_history[0].type = GC_ME_COUNT;
        size_t len = gc_run_save(&original, buf, sizeof buf);
        VERIFY(len > 0 && !gc_run_load(&loaded, buf, len, &why));
    }
    return 0;
}

/* What a battle's start revealed to the enemy AI (waveData.abilityRevealed) must survive a load, which does not run the start again. A save
 * with nothing revealed has no such section and loads with none. */
static int revealed_abilities(void)
{
    static gc_run original, loaded;
    static uint8_t buf[GC_SAVE_MAX];
    const char *why = NULL;
    gc_starter team[3] = {0};
    team[0].species = SPECIES_ID_BULBASAUR;
    team[1].species = SPECIES_ID_CHARMANDER;
    team[2].species = SPECIES_ID_SQUIRTLE;
    for (int i = 0; i < 3; i++) { team[i].tera_type = -1; memset(team[i].ivs, 15, 6); }
    for (int which = 0; which < 4; which++) {      /* none, a party member, a foe, both */
        gc_run_new(&original, GAME_MODES_CLASSIC, "resume-revealed", 3);
        VERIFY(gc_run_set_starters(&original, team, 3, &why));
        gc_battle_setup_field(&original, true);
        gc_ai_reset(&original);
        gc_ai_enemy_party(&original);
        if (which & 1) pr_ai_mon_of(&gc_int(&original)->ai, &original.party[1].b)->ability_revealed = true;
        if (which & 2) pr_ai_mon_of(&gc_int(&original)->ai, &original.enemy[0].b)->ability_revealed = true;
        size_t len = gc_run_save(&original, buf, sizeof buf);
        VERIFY(len > 0);
        memset(&loaded, 0xA5, sizeof loaded);
        VERIFY(gc_run_load(&loaded, buf, len, &why) && !loaded.load_dropped);
        const pr_pokemon *mon[4] = {&loaded.party[0].b, &loaded.party[1].b, &loaded.enemy[0].b, NULL};
        const bool want[3] = {false, (which & 1) != 0, (which & 2) != 0};
        for (int i = 0; mon[i]; i++) {
            bool got = false;
            const pr_ai *ai = &gc_int(&loaded)->ai;
            for (int k = 0; k < ai->n_mons; k++) if (ai->mons[k].id == mon[i]->id) got = ai->mons[k].ability_revealed;
            VERIFY(got == want[i]);
        }
    }
    return 0;
}

/* An encounter wave is a new battle that is never double. One with no fight must not leave the battle scene at the width of the last fight:
 * the next wave's double-battle roll reads it, and a loaded save has it single. The second party member's Illuminate counts only in a
 * double, so the wave after must be the same whether the scene was left wide or not. */
static int encounter_width(void)
{
    static gc_run run;
    const char *why = NULL;
    gc_starter team[3] = {0};
    team[0].species = SPECIES_ID_BULBASAUR;
    team[1].species = SPECIES_ID_CHARMANDER;
    team[2].species = SPECIES_ID_SQUIRTLE;
    for (int i = 0; i < 3; i++) { team[i].tera_type = -1; memset(team[i].ivs, 15, 6); }
    for (int seed = 0; seed < 64; seed++) {
        char name[32];
        snprintf(name, sizeof name, "resume-width-%d", seed);
        int doubled[2];
        uint32_t roll[2];
        for (int wide = 0; wide < 2; wide++) {
            gc_run_new(&run, GAME_MODES_CLASSIC, name, 3);
            VERIFY(gc_run_set_starters(&run, team, 3, &why));
            run.party[1].b.ability = run.party[1].b.base_ability = ABILITY_ID_ILLUMINATE;
            run.wave = 11;
            gc_debug_force_mystery(GC_ME_DEPARTMENT_STORE_SALE, 1);
            gc_new_battle(&run);
            gc_debug_force_mystery(-1, 0);
            VERIFY(run.wave == 12 && run.battle_type == BATTLE_TYPE_MYSTERY_ENCOUNTER && !run.double_battle);
            run.bt.double_battle = wide;           /* left over from a double fight, or as a loaded save has it */
            gc_new_battle(&run);
            doubled[wide] = run.double_battle;
            roll[wide] = pr_rng_seed_int(&run.run.rng, 1 << 20, 0);
        }
        VERIFY(doubled[0] == doubled[1] && roll[0] == roll[1]);
    }
    return 0;
}

/* A reward whose effect is not ported (a Mint the scene does not apply, on a Pokemon that holds a vitamin) is kept as an item with the
 * reward's tier. Thief and Covet rank items by it, so a loaded save must have it */
static int consumable_tier_is_saved(void)
{
    static gc_run run, loaded;
    static uint8_t buf[GC_SAVE_MAX];
    const char *why = NULL;
    gc_starter team[1] = {0};
    team[0].species = SPECIES_ID_BULBASAUR;
    team[0].tera_type = -1;
    memset(team[0].ivs, 15, 6);
    gc_run_new(&run, GAME_MODES_CLASSIC, "resume-consumable", 3);
    VERIFY(gc_run_set_starters(&run, team, 1, &why));
    gc_item *it = &run.items[run.n_items++];
    memset(it, 0, sizeof *it);
    it->key = pr_item_keys[PR_ITEM_BASE_STAT_BOOSTER];
    it->arg = STAT_HP;
    it->pokemon_id = run.party[0].b.id;
    it->stack = 1;
    it->virtual_stack = 1;   /* a Mint still keeps the counted stand-in here; a plain vitamin no longer does (mint_host_test) */
    gc_items_to_battle(&run);
    gc_offer o;
    memset(&o, 0, sizeof o);
    o.key = pr_item_keys[PR_ITEM_MINT];
    o.arg = run.party[0].b.nature == NATURE_TIMID ? NATURE_BOLD : NATURE_TIMID;
    o.tier = 2;
    o.target = GC_TARGET_POKEMON;
    VERIFY(gc_port_apply_reward(&run, &o, 0, -1, &why));
    size_t len = gc_run_save(&run, buf, sizeof buf);
    VERIFY(len > 0 && gc_run_load(&loaded, buf, len, &why) && !loaded.load_dropped);
    int kept = 0;
    for (int i = 0; i < loaded.n_items; i++)
        if (!strcmp(loaded.items[i].key, "MINT")) { kept++; VERIFY(loaded.items[i].type_tier == 3); }
    VERIFY(kept == 1);
    return 0;
}

/* Unlike soak_one's legacy result, this check requires an observed terminal screen.
 * Keep the same chooser, seeds and 200000-step budget; never credit budget exhaustion. */
static int completion_check(int index, bool saves, int *steps)
{
    static gc_run run;
    static uint8_t buf[GC_SAVE_MAX];
    char seed[32]; const char *why = NULL; gc_starter team[6];
    snprintf(seed, sizeof seed, "soak%08d", index);
    rs = 0x9E3779B97F4A7C15ull ^ ((uint64_t)index * 0xD1B54A32D192ED03ull);
    rnd(1);
    gc_run_new(&run, GAME_MODES_CLASSIC, seed, (uint32_t)index);
    int n = random_team(team);
    VERIFY(gc_run_set_starters(&run, team, n, &why));
    int saved_wave = -1;
    for (int step = 0; step < 200000; step++) {
        gc_event e; while (gc_run_next_event(&run, &e)) {}
        if (saves && run.wave != saved_wave && gc_run_can_save(&run)) {
            size_t len = gc_run_save(&run, buf, sizeof buf);
            VERIFY(len > 0);
            memset(&run, 0xA5, sizeof run);
            VERIFY(gc_run_load(&run, buf, len, &why) && !run.load_dropped);
            saved_wave = run.wave;
            continue;
        }
        const gc_screen *screen = gc_run_screen(&run);
        if (screen->kind == GC_SCREEN_GAME_OVER || screen->kind == GC_SCREEN_CLEAR) {
            *steps = step; return 0;
        }
        if (!auto_choose(&run)) {
            fprintf(stderr, "FAIL completion %s save=%d step=%d: chooser stuck\n", seed, saves, step);
            return 1;
        }
    }
    fprintf(stderr, "FAIL completion %s save=%d: step budget exhausted\n", seed, saves);
    return 1;
}

int main(void)
{
    if (fixtures()) return 1;
    if (revealed_abilities() || encounter_width() || consumable_tier_is_saved()) return 1;
    const int seeds[] = {235, 431, 558, 849};
    for (size_t i = 0; i < sizeof seeds / sizeof seeds[0]; i++) {
        soak_result a = {0}, b = {0};
        save_test = 0; soak_one(seeds[i], 0, &a);
        save_test = 1; soak_one(seeds[i], 0, &b);
        VERIFY(a.status == 0 && b.status == 0);
        VERIFY(a.wave == b.wave && a.turns == b.turns && a.score == b.score && a.clear == b.clear);
        VERIFY(!memcmp(a.stubs, b.stubs, sizeof a.stubs));
        VERIFY(!memcmp(a.unported, b.unported, sizeof a.unported));
        VERIFY(!memcmp(a.run_core, b.run_core, sizeof a.run_core));
        printf("resume seed soak%08d: wave %d, turns %d, score %d, identical\n", seeds[i], a.wave, a.turns, a.score);
    }
    int max_steps[2] = {0};
    for (int saves = 0; saves < 2; saves++)
        for (int index = 0; index < 1000; index++) {
            int steps = 0;
            if (completion_check(index, saves != 0, &steps)) return 1;
            if (steps > max_steps[saves]) max_steps[saves] = steps;
        }
    printf("completion: 1000/1000 without saves, 1000/1000 with saves; max steps %d/%d; budget 200000\n", max_steps[0], max_steps[1]);
    printf("resume regression: %d checks passed\n", checks);
    return 0;
}

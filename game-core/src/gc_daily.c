/* The start of a Daily Run: TitlePhase.initDailyRun's generateDaily (src/phases/title-phase.ts), in the order it rolls.
 *
 *   gc_run_new(run, GAME_MODES_DAILY, seed)   setSeed(seed), resetSeed() and the starting money
 *   gc_run_start_daily(run)                   the rest, up to the first battle:
 *     1. getDailyRunStarters(): inside executeWithSeedOffset(.., 0, seed), three starters (run-core's pr_run_get_daily_starters_hooked). Each one is made, and thrown
 *        away, by getDailyRunStarter: a PlayerPokemon at the starting level whose constructor makes its moveset too (a Daily Run's does: generateAndPopulateMoveset),
 *        so the next starter's species is rolled after those draws.
 *     2. one addPlayerPokemon per starter on the wave-0 RNG, with the starter's own ability, form, gender, shininess, IVs and nature: the id, the tera type
 *        (randSeedItem over the types) and the moveset are the rolls left.
 *     3. regenerateModifierPoolThresholds(party, DAILY_STARTER) and getDailyRunStarterModifiers(party): three held items for each starter (run-core).
 *     4. the starting items (3 Exp. Share, 3 Golden EXP Charm, Map, Ability Charm, Shiny Charm), added with addModifier, which keeps a stack within its
 *        getMaxStackCount (an item a Pokemon cannot hold one more of is dropped), then updateModifiers (the stats).
 *     5. getStartingBiome(): getDailyStartingBiome's roll, on whatever the RNG holds now, then newArena and newBattle.
 * What a Daily Run does not do: SelectStarterPhase's work (no starter was picked: no dex entry, candy or Tera type from the dex) and the event dailies
 * (timedEventManager.getEventDailyStartingItems, a custom daily seed's config), which stay unported. */
#include "internal.h"
#include "gc/up_achv.h"
#include <stdio.h>
#include <string.h>

/* the Pokemon a starter becomes: the values getDailyRunStarter read off its own constructor */
static void starter_of(gc_starter *s, int species, const pr_enemy_gen *g, int tera_type)
{
    memset(s, 0, sizeof *s);
    s->species = (uint16_t)species;
    s->form = (uint8_t)g->form;
    s->ability_index = (uint8_t)g->ability_index;
    s->nature = (uint8_t)g->nature;
    s->female = g->gender == GENDER_FEMALE;
    s->shiny = g->shiny;
    s->variant = (uint8_t)g->variant;
    s->tera_type = (int8_t)tera_type;
    for (int i = 0; i < 6; i++) s->ivs[i] = (uint8_t)g->ivs[i];
}

/* the Pokemon constructor of a Daily Run's player Pokemon, after the nature and the tera type: `if (isDaily) generateAndPopulateMoveset()`; the default
 * moves a starter is handed (gc_starter_default_moves) are not part of it */
static bool constructor_moveset(gc_run *run, pr_rng *rng, gc_mon *m)
{
    m->b.n_moves = 0;
    memset(m->b.moves, 0, sizeof m->b.moves);
    memset(m->b.pp_used, 0, sizeof m->b.pp_used);
    memset(m->b.pp_up, 0, sizeof m->b.pp_up);
    for (int i = 0; i < 4; i++) m->b.max_pp_override[i] = -1;
    return gc_generate_moveset_player(run, rng, m, NULL);
}

/* getDailyRunStarter's throwaway Pokemon, after run-core rolled its constructor up to the tera type: its moveset, on the same offset-0 RNG */
static int throwaway_hook(void *user, pr_rng *rng, int index, int species, const pr_enemy_gen *g)
{
    (void)index;
    gc_run *run = user;
    gc_starter s;
    starter_of(&s, species, g, g->tera_type);
    static gc_mon tmp;
    gc_mon_new_player_id(run, &tmp, &s, pr_run_get_starting_level(&run->run), g->id);
    return constructor_moveset(run, rng, &tmp) ? 0 : -1;
}

/* the item `key`/`arg` onto party member `owner`, as scene.addModifier does it: an item the Pokemon holds none of yet is simply added (its stack may stand above
 * getMaxStackCount: a 0-IV stat booster is held once), one it holds already is added to that stack only while the stack stays within the maximum. When it
 * does not, addModifier says so and adds the first entry of the player pool at the item type's own tier instead (a Poke Ball: +5, a Master Ball +1) */
static void add_held(gc_run *run, const char *key, int arg, int owner, int tier)
{
    gc_mon *m = &run->party[owner];
    int held = 0;
    for (int i = 0; i < run->n_items; i++)
        if (run->items[i].pokemon_id == m->b.id && !strcmp(run->items[i].key, key) && run->items[i].arg == arg) held += run->items[i].stack;
    if (held && held + 1 > gc_item_max_held(run, key, (int16_t)arg, m)) {
        if (tier < 0 || tier >= 5) { gc_stub(run, GC_STUB_UNPORTED_ENEMY); return; }
        const int instead = pr_player_pool_entries[pr_player_pool[tier].start].item;
        gc_reward_add_pokeballs(run, pr_item_keys[instead]);
        return;
    }
    gc_item_add(run, key, (int16_t)arg, m->b.id, 1);
}

bool gc_daily_make(gc_run *run, const char **why)
{
    const char *dummy;
    if (!why) why = &dummy;
    if (run->screen.kind != GC_SCREEN_STARTERS || run->run.mode != GAME_MODES_DAILY) { *why = "not a new Daily Run"; return false; }
    if (run->run.daily_custom) { *why = "a custom daily seed is not ported"; return false; }
    /* trySetCustomDailyConfig: a seed of exactly 18 digits is an event's config (starters, biome, items), not a date or a random string */
    if (run->run.seed.len == 18) {
        size_t digits = 0;
        for (size_t i = 0; i < 18; i++) digits += run->run.seed.u[i] >= '0' && run->run.seed.u[i] <= '9';
        if (digits == 18) { *why = "a custom daily seed (18 digits) is not ported"; return false; }
    }

    /* 1. getDailyRunStarters() */
    pr_enemy_gen gens[3];
    int species[3];
    if (pr_run_get_daily_starters_hooked(&run->run, gens, species, (uint16_t)run->trainer_id, (uint16_t)run->secret_id, throwaway_hook, run) < 0) {
        gc_stub(run, GC_STUB_UNPORTED_ENEMY);
        *why = "the daily starters could not be made";
        return false;
    }

    /* 2. addPlayerPokemon for each, on the run's RNG: the id, the tera type, the moveset */
    const int level = pr_run_get_starting_level(&run->run);
    for (int i = 0; i < 3; i++) {
        gc_mon *m = &run->party[i];
        gc_starter s;
        starter_of(&s, species[i], &gens[i], -1);
        gc_mon_new_player(run, m, &s, level);
        int8_t types[2];
        pr_enemy_gen plain;
        memset(&plain, 0, sizeof plain);
        plain.form = m->b.form;
        plain.fusion_species = -1;
        const int n = pr_run_enemy_types(&plain, species[i], types);
        if (n < 1) { gc_stub(run, GC_STUB_UNPORTED_ENEMY); *why = "the starter's types are unknown"; return false; }
        m->b.tera_type = types[n == 1 ? 0 : pr_rng_integer_in_range(&run->run.rng, 0, n - 1)];
        if (!constructor_moveset(run, &run->run.rng, m)) {
            gc_stub(run, GC_STUB_ENEMY_MOVESET);
            *why = "the starter's moveset could not be made";
            return false;
        }
        run->party_order[i] = (int8_t)i;
    }
    run->n_party = 3;

    /* 3. the starters' held items */
    pr_item_enemy view[3];
    memset(view, 0, sizeof view);
    for (int i = 0; i < 3; i++) {
        const pr_pokemon *p = &run->party[i].b;
        view[i].species = p->species;
        for (int k = 0; k < p->n_moves; k++) {
            int8_t ty[2];
            if (!p->moves[k] || !pr_move_is_attack(p->moves[k])) continue;
            const int c = gc_types_for_item_spawn(run, &run->party[i], p->moves[k], ty);
            for (int j = 0; j < c && view[i].n_attack_types < 16; j++) view[i].attack_types[view[i].n_attack_types++] = ty[j];
        }
    }
    pr_daily_item rolled[3 * PR_DAILY_ITEMS_PER_STARTER];
    const int n_rolled = pr_run_generate_daily_starter_items(&run->run, view, 3, rolled);
    if (n_rolled < 0) { gc_stub(run, GC_STUB_UNPORTED_ENEMY); *why = "the starters' items could not be made"; return false; }

    /* 4. the starting items, then the ones rolled */
    gc_item_add(run, "EXP_SHARE", -1, 0, 3);
    gc_item_add(run, "GOLDEN_EXP_CHARM", -1, 0, 3);
    gc_item_add(run, "MAP", -1, 0, 1);
    gc_item_add(run, "ABILITY_CHARM", -1, 0, 1);
    gc_item_add(run, "SHINY_CHARM", -1, 0, 1);
    for (int i = 0; i < n_rolled; i++) add_held(run, pr_item_names[rolled[i].item], rolled[i].arg, rolled[i].owner, rolled[i].tier);
    gc_items_to_battle(run);
    for (int i = 0; i < run->n_party; i++) pr_recalculate_stats(&run->bt, &run->party[i].b);   /* updateModifiers */

    /* 5. getStartingBiome(): the roll comes after everything above */
    run->biome = pr_run_daily_starting_biome_roll(&run->run.rng);
    return true;
}

/* the session counts, then newArena() and newBattle() (whose resetSeed starts wave 1 from its own seed) */
void gc_daily_begin(gc_run *run)
{
    gc_stats_session_started(run->sys, run->run.mode);
    memset(&run->screen, 0, sizeof run->screen);
    gc_rq_push(run, gc_rp(RP_NEW_BATTLE, 0, 0, 0));
    gc_run_until_screen(run);
}

bool gc_run_start_daily(gc_run *run, const char **why)
{
    if (!gc_daily_make(run, why)) return false;
    gc_daily_begin(run);
    return true;
}

bool gc_daily_finish(gc_run *run, bool victory)
{
    if (!run || !run->sys || run->run.mode != GAME_MODES_DAILY || !victory || run->daily_cleared_before) return false;
    if (run->sys->gstats.daily_run_sessions_won < UINT32_MAX) run->sys->gstats.daily_run_sessions_won++;   /* gameStats.dailyRunSessionsWon++ */
    gc_up_achv_unlock(run->sys, GC_UACHV_DAILY_VICTORY);                                                      /* validateAchv(DAILY_VICTORY) */
    return true;
}

void gc_daily_seed(int year, int month, int day, char out[17])
{
    static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    char date[11];
    snprintf(date, sizeof date, "%04u-%02u-%02u", (unsigned)year % 10000u, (unsigned)month % 100u, (unsigned)day % 100u);
    int o = 0;
    for (int i = 0; i < 10; i += 3) {
        const int left = 10 - i < 3 ? 10 - i : 3;
        const unsigned v = ((unsigned char)date[i] << 16) | (left > 1 ? (unsigned char)date[i + 1] << 8 : 0) | (left > 2 ? (unsigned char)date[i + 2] : 0);
        out[o++] = B64[v >> 18 & 63];
        out[o++] = B64[v >> 12 & 63];
        out[o++] = left > 1 ? B64[v >> 6 & 63] : '=';
        out[o++] = left > 2 ? B64[v & 63] : '=';
    }
    out[o] = 0;
}

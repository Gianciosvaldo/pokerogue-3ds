/* Dark Deal (src/data/mystery-encounters/encounters/dark-deal-encounter.ts). Option 1, the deal:
 *   onPreOptionPhase (executeWithSeedOffset(.., getSeedOffset())): getRandomPlayerPokemon(true, false, true) - a random Pokemon of the
 *     party that has not fainted, or a fainted one when only one is left standing - leaves the party for good, with the held items
 *     it carried (form-change items aside, which stay behind and are lost with it); its types are remembered;
 *   onOptionPhase (.., getSeedOffset() * 500): ModifierRewardPhase(ROGUE_BALL) (five Rogue Balls), then a boss of 6/7/8/[9,10]
 *     starter strength (65 / 50 / 10 / 5 %: randSeedInt(100) >= 65 / >= 15 / >= 5 / below), chosen from the starters that share a
 *     type with the removed Pokemon (getRandomSpeciesByStarterCost), never an Ultra Beast, Paradox, Mythical or special form listed
 *     below. It fights with the removed Pokemon's held items, in order, and the form-index 0 when the species has forms
 *     (initBattleWithEnemyConfig with that one EnemyPokemonConfig: a boss of the wave's level, no item rolls, one boss).
 * Option 2 leaves with the heal shop (leaveEncounterWithoutBattle(true)). Rewards after the fight are the ordinary ones.
 * Known differences from upstream's state right after the option, all of them things upstream does later: the stats of a boss with forms
 * are made for form 0 (upstream assigns formIndex = 0 and leaves the stats of the form it was made with until something recalculates
 * them), the dex sighting and Terapagos' Tera Shift come with this port's battle start.
 * In Challenge Mode with a Single Type challenge the boss is drawn from that type alone, whatever the removed Pokemon was
 * (bossTypes = [value - 1] for every Single Type challenge with a value; the run has one, so the one type). */
#include "internal.h"
#include <math.h>
#include <string.h>

static const uint16_t excluded_bosses[] = {
    SPECIES_ID_ETERNATUS,
    /* Ultra Beasts */
    SPECIES_ID_NIHILEGO, SPECIES_ID_BUZZWOLE, SPECIES_ID_PHEROMOSA, SPECIES_ID_XURKITREE, SPECIES_ID_CELESTEELA, SPECIES_ID_KARTANA,
    SPECIES_ID_GUZZLORD, SPECIES_ID_POIPOLE, SPECIES_ID_NAGANADEL, SPECIES_ID_STAKATAKA, SPECIES_ID_BLACEPHALON, SPECIES_ID_COSMOG,
    SPECIES_ID_COSMOEM, SPECIES_ID_SOLGALEO, SPECIES_ID_LUNALA, SPECIES_ID_NECROZMA,
    /* Paradox */
    SPECIES_ID_GREAT_TUSK, SPECIES_ID_SCREAM_TAIL, SPECIES_ID_BRUTE_BONNET, SPECIES_ID_FLUTTER_MANE, SPECIES_ID_SLITHER_WING,
    SPECIES_ID_SANDY_SHOCKS, SPECIES_ID_ROARING_MOON, SPECIES_ID_WALKING_WAKE, SPECIES_ID_GOUGING_FIRE, SPECIES_ID_RAGING_BOLT,
    SPECIES_ID_KORAIDON, SPECIES_ID_IRON_TREADS, SPECIES_ID_IRON_BUNDLE, SPECIES_ID_IRON_HANDS, SPECIES_ID_IRON_JUGULIS,
    SPECIES_ID_IRON_MOTH, SPECIES_ID_IRON_THORNS, SPECIES_ID_IRON_VALIANT, SPECIES_ID_IRON_LEAVES, SPECIES_ID_IRON_BOULDER,
    SPECIES_ID_IRON_CROWN, SPECIES_ID_MIRAIDON,
    /* Mythical */
    SPECIES_ID_MEW, SPECIES_ID_CELEBI, SPECIES_ID_JIRACHI, SPECIES_ID_DEOXYS, SPECIES_ID_PHIONE, SPECIES_ID_MANAPHY, SPECIES_ID_DARKRAI,
    SPECIES_ID_SHAYMIN, SPECIES_ID_ARCEUS, SPECIES_ID_VICTINI, SPECIES_ID_KELDEO, SPECIES_ID_MELOETTA, SPECIES_ID_GENESECT,
    SPECIES_ID_DIANCIE, SPECIES_ID_HOOPA, SPECIES_ID_VOLCANION, SPECIES_ID_MAGEARNA, SPECIES_ID_MARSHADOW, SPECIES_ID_ZERAORA,
    SPECIES_ID_MELTAN, SPECIES_ID_MELMETAL, SPECIES_ID_ZARUDE, SPECIES_ID_PECHARUNT,
    /* special forms */
    SPECIES_ID_ETERNAL_FLOETTE, SPECIES_ID_BLOODMOON_URSALUNA, SPECIES_ID_BATTLE_BOND_GRENINJA,
};

static bool is_excluded(const uint16_t *list, int n, int id)
{
    for (int i = 0; i < n; i++) if (list[i] == id) return true;
    return false;
}

/* getRandomSpeciesByStarterCost([min, max], excluded, types, allowSubLegendary, allowLegendary, allowMythical): the starters in id order
 * (getAllStarters(true)) that are not in `excluded` and not of a kind not allowed, those sharing a type with `types` when it has any, the
 * tier range widened while it holds none (min down to 0, then max up to 10), randSeedInt(length) for the index, then
 * Phaser.Math.RND.shuffle (frac() * (i + 1) from the end) and the species at that index; Bulbasaur if nothing is left at all */
int gc_species_by_starter_cost(pr_rng *r, int min, int max, const uint16_t *excluded, int n_excluded, const int8_t *types, int n_types,
                               bool allow_sub_legendary, bool allow_legendary, bool allow_mythical)
{
    static uint16_t pool[GC_MAX_SPECIES_ID + 1], list[GC_MAX_SPECIES_ID + 1];
    static uint8_t cost[GC_MAX_SPECIES_ID + 1];
    int n = 0, len = 0;
    for (int i = 0; i < gc_starter_cost_count && n <= GC_MAX_SPECIES_ID; i++) {
        const int id = gc_starter_costs[i].id;
        const pr_species_gen *sg = gc_species_gen(id);
        if (!sg || is_excluded(excluded, n_excluded, id)) continue;
        if ((!allow_sub_legendary && sg->sub_legendary) || (!allow_legendary && sg->legendary) || (!allow_mythical && sg->mythical)) continue;
        if (n_types > 0) {
            const pr_form_gen *fg = &pr_form_gens[sg->form_start];
            bool shares = false;
            for (int t = 0; t < n_types; t++) if (types[t] == fg->type1 || (fg->type2 != -2 && types[t] == fg->type2)) shares = true;
            if (!shares) continue;
        }
        pool[n] = (uint16_t)id;
        cost[n++] = gc_starter_costs[i].cost;
    }
    for (;;) {
        len = 0;
        for (int k = 0; k < n; k++) if (cost[k] >= min && cost[k] <= max) list[len++] = pool[k];
        if (len > 0 || (min == 0 && max == 10)) break;
        if (min > 0) min--; else max++;
    }
    if (!len) return SPECIES_ID_BULBASAUR;
    const int index = pr_rng_seed_int(r, len, 0);
    for (int i = len - 1; i > 0; i--) {
        const int j = (int)floor(pr_rng_frac(r) * (i + 1));
        const uint16_t t = list[j];
        list[j] = list[i];
        list[i] = t;
    }
    return list[index];
}

/* getRandomPlayerPokemon(true, false, true) on `r`: the party index (in party order) of the Pokemon it returns. isAllowed true: only
 * Pokemon isAllowedInChallenge() (a Single Type or Single Generation run can hold one that is not: a Pokemon that changed type, a
 * trade...); the fainted are left out (isFainted false) unless it is the last able one: then a fainted legal one, if there is any.
 * Past that: any allowed one, even fainted, and last of all any Pokemon of the party. */
static int random_player_pokemon(gc_run *run, pr_rng *r)
{
    int legal[6], n_legal = 0, fainted_legal[6], n_fainted_legal = 0, allowed[6], n_allowed = 0;
    for (int k = 0; k < run->n_party; k++) {
        const pr_pokemon *p = &run->party[run->party_order[k]].b;
        if (!pr_challenge_allowed(&run->bt, p)) continue;
        allowed[n_allowed++] = k;
        if (p->hp > 0) legal[n_legal++] = k;
        else fainted_legal[n_fainted_legal++] = k;
    }
    if (n_legal == 1 && n_fainted_legal > 0) return fainted_legal[pr_rng_seed_int(r, n_fainted_legal, 0)];
    if (n_legal > 0) return legal[pr_rng_seed_int(r, n_legal, 0)];
    if (n_allowed > 0) return allowed[pr_rng_seed_int(r, n_allowed, 0)];
    return pr_rng_seed_int(r, run->n_party, 0);
}

static bool is_form_change_item(const gc_item *it)
{
    return !strcmp(it->key, "FORM_CHANGE_ITEM") || !strcmp(it->key, "RARE_FORM_CHANGE_ITEM");
}

/* new EnemyPokemon(species, level, trainer_slot, boss) on `r` (a seed-offset stream), and with `second_iv` addEnemyPokemon's second IV
 * roll (a boss made without a data source); the config's form index 0 is applied by the caller. A trainer's Pokemon (trainer_slot
 * TRAINER_SLOT_TRAINER) needs run->trainer_type, battle_type, double_battle and trainer_variant set first: its moveset reads them */
bool gc_me_new_enemy_slot(gc_run *run, pr_rng *r, int species, int level, bool boss, bool second_iv, int trainer_slot, gc_mon *out)
{
    pr_enemy_gen_ctx ec;
    gc_enemy_ctx(run, &ec);
    ec.species = species;
    ec.level = level;
    ec.boss = boss;
    ec.trainer_slot = trainer_slot;
    pr_enemy_gen g;
    memset(&g, 0, sizeof g);
    g.fusion_species = -1;
    g.friendship = -1;
    if (pr_run_enemy_pokemon_base_rng(r, &run->run, &ec, &g) < 0) return false;
    g.boss_segments = boss ? pr_run_get_encounter_boss_segments(&run->run, run->wave, level, species, true) : 0;
    gc_mon_new_enemy(run, out, species, level, &g, trainer_slot);
    if (!gc_generate_moveset(run, r, out)) gc_port_enemy_moveset(run, out);
    const pr_rng saved = run->run.rng;
    run->run.rng = *r;
    ec.boss = second_iv;   /* the finish rolls the second IVs of a boss */
    const int rc = pr_run_enemy_pokemon_finish(&run->run, &ec, &g);
    *r = run->run.rng;
    run->run.rng = saved;
    if (rc < 0) return false;
    gc_refresh_enemy(run, out, species, level, &g, trainer_slot);
    return true;
}

bool gc_me_new_enemy(gc_run *run, pr_rng *r, int species, int level, bool boss, bool second_iv, gc_mon *out)
{
    return gc_me_new_enemy_slot(run, r, species, level, boss, second_iv, 0, out);
}

bool gc_me_new_boss(gc_run *run, pr_rng *r, int species, int level, bool second_iv, gc_mon *out)
{
    return gc_me_new_enemy(run, r, species, level, true, second_iv, out);
}

void gc_dark_deal_execute(gc_run *run, int option)
{
    if (option != 0) { gc_me_leave_with_heal_shop(run); return; }

    /* onPreOptionPhase: the Pokemon, its types and its items; then it is gone */
    pr_rng pre = pr_run_seed_offset_rng(&run->run, run->wave * 1000 + 512, NULL);
    const int slot = random_player_pokemon(run, &pre);
    const int idx = run->party_order[slot];
    const pr_msg_arg removed_name = pr_arg_pokemon_name(&run->bt, "pokeName", &run->party[idx].b);
    gc_ev_msg(run, "mysteryEncounters/darkDeal:option.1.selectedDialogue", 1, removed_name);
    gc_ev_msg(run, "mysteryEncounters/darkDeal:option.1.selectedMessage", 1, removed_name);
    int8_t types[PR_MAX_TYPES];
    const int n_types = pr_get_types(&run->party[idx].b, types, PR_TYPES_NO_TERA);
    static gc_item kept[GC_MAX_ITEMS];
    int n_kept = 0;
    for (int i = 0; i < run->n_items; i++) {
        const gc_item *it = &run->items[i];
        if (it->pokemon_id == run->party[idx].b.id && it->pokemon_id != 0 && !is_form_change_item(it)) kept[n_kept++] = *it;
    }
    gc_party_remove(run, idx);
    gc_me_prune_items(run);
    gc_me_update_modifiers(run);

    /* onOptionPhase: the encounter's battle is a single battle (EnemyPartyConfig.doubleBattle unset) */
    run->double_battle = false;
    pr_rng r = pr_run_seed_offset_rng(&run->run, (run->wave * 1000 + 512) * 500, NULL);
    gc_event *said = gc_reward_gain(run, "ROGUE_BALL");
    if (said) said->prompt = true;
    const int roll = pr_rng_seed_int(&r, 100, 0);
    const int lo = roll >= 65 ? 6 : roll >= 15 ? 7 : roll >= 5 ? 8 : 9;
    const int hi = roll >= 5 ? lo : 10;
    /* "If this is a mono-type challenge, always ensure the required type is filtered for": gameMode.isChallenge and a Single Type value */
    int n_boss_types = n_types > 0 ? n_types : 0;
    if (run->run.mode == GAME_MODES_CHALLENGE && run->run.challenge_type) {
        types[0] = (int8_t)(run->run.challenge_type - 1);
        n_boss_types = 1;
    }
    const int species = gc_species_by_starter_cost(&r, lo, hi, excluded_bosses, (int)(sizeof excluded_bosses / sizeof excluded_bosses[0]), types,
                                                   n_boss_types, true, true, true);
    /* initBattleWithEnemyConfig: battle.enemyLevels = [getLevelForWave()], rolled on the same stream */
    const int level = pr_run_get_level_for_wave(&run->run, &r, run->wave);
    gc_mon *boss = &run->enemy[0];
    if (!gc_me_new_boss(run, &r, species, level, true, boss)) {
        /* a species run-core has no rolls for: nobody fights, the encounter ends as if declined */
        gc_stub(run, GC_STUB_UNPORTED_ENEMY);
        run->n_enemy = 0;
        gc_me_leave_with_heal_shop(run);
        return;
    }
    run->n_enemy = 1;
    const pr_species_gen *sg = gc_species_gen(species);
    if (sg && sg->n_forms > 0) {
        /* config.formIndex = 0, then setBoss: the stats are made again for the form */
        boss->b.form = 0;
        pr_update_passive(&run->bt, &boss->b);
        pr_calculate_stats(&run->bt, &boss->b);
        boss->b.hp = boss->b.stats[STAT_HP];
    }

    run->battle_type = BATTLE_TYPE_WILD;
    gc_enemy_finish_party_items(run, kept, n_kept);
    gc_me_begin_battle(run, GC_ME_DARK_DEAL);
}

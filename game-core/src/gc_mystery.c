/* Mystery Encounter dispatcher (Task 45).
 * Selection order mirrors BattleScene.getMysteryEncounter() and mystery-encounter-biomes.ts
 * at pinned upstream 8555c08. Encounter actions are intentionally Task 46. */
#include "internal.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    int8_t tier;
    int16_t min_wave, max_wave;   /* 180 does not fit an int8_t */
    int8_t max_seen, min_party;
    uint16_t disallowed_challenges;
    double money_mult;
    uint8_t wave_mod_mask; /* bit r means wave % 10 == r is legal; 0 = no modulus gate */
} me_rule;

/* max_seen is 1 for every upstream encounter: MysteryEncounter's constructor sets `maxAllowedEncounters = (max ?? tier === ROGUE) ? 1 : 2`, and the builder's default max is 3
 * (truthy), so even Delibirdy's explicit 4 and the plain Common encounters end up at one per run. */
static const me_rule me_rules[GC_ME_COUNT] = {
    [GC_ME_MYSTERIOUS_CHALLENGERS] = {GC_ME_GREAT, 10,180,1,0,0,0,0},
    [GC_ME_MYSTERIOUS_CHEST]       = {GC_ME_COMMON,10,180,1,2,0,0,0},
    [GC_ME_DARK_DEAL]               = {GC_ME_ROGUE, 30,180,1,2,(1u<<0)|(1u<<9),0,0},
    [GC_ME_FIGHT_OR_FLIGHT]         = {GC_ME_COMMON,10,180,1,0,0,0,0},
    [GC_ME_SLUMBERING_SNORLAX]      = {GC_ME_GREAT, 15,150,1,0,(1u<<11),0,0},
    [GC_ME_TRAINING_SESSION]        = {GC_ME_ULTRA, 10,180,1,2,(1u<<12),0,0},   /* withDisallowedChallenges(ABILITY_RANDOMIZER) */
    [GC_ME_DEPARTMENT_STORE_SALE]   = {GC_ME_COMMON,10,100,1,0,0,0,0},
    [GC_ME_SHADY_VITAMIN_DEALER]    = {GC_ME_COMMON,10,180,1,0,0,1.5,0},
    [GC_ME_FIELD_TRIP]              = {GC_ME_COMMON,10,100,1,0,0,0,0},
    [GC_ME_SAFARI_ZONE]             = {GC_ME_GREAT, 10,180,1,0,0,2.0,0},
    [GC_ME_LOST_AT_SEA]             = {GC_ME_COMMON,10,180,1,0,0,0,0},
    [GC_ME_FIERY_FALLOUT]           = {GC_ME_COMMON,40,180,1,0,0,0,0},
    [GC_ME_THE_STRONG_STUFF]        = {GC_ME_COMMON,10,180,1,3,0,0,0},
    [GC_ME_THE_POKEMON_SALESMAN]    = {GC_ME_ULTRA, 10,180,1,0,0,4.0,0},
    [GC_ME_AN_OFFER_YOU_CANT_REFUSE]= {GC_ME_GREAT, 10,180,1,2,0,0,0},
    [GC_ME_DELIBIRDY]               = {GC_ME_GREAT, 10,180,1,0,0,2.0,0},
    [GC_ME_ABSOLUTE_AVARICE]        = {GC_ME_GREAT, 20,180,1,0,0,0,0},
    [GC_ME_A_TRAINERS_TEST]         = {GC_ME_ROGUE,100,180,1,0,0,0,0},
    [GC_ME_TRASH_TO_TREASURE]       = {GC_ME_ULTRA,100,180,1,3,0,0,0},
    [GC_ME_BERRIES_ABOUND]          = {GC_ME_COMMON,10,180,1,0,0,0,0},
    [GC_ME_CLOWNING_AROUND]         = {GC_ME_ULTRA, 80,180,1,0,(1u<<1),0,0},
    [GC_ME_PART_TIMER]              = {GC_ME_COMMON,10,180,1,0,0,0,0},
    [GC_ME_DANCING_LESSONS]         = {GC_ME_GREAT, 30,180,1,0,0,0,0},
    [GC_ME_WEIRD_DREAM]             = {GC_ME_ROGUE, 30,140,1,3,(1u<<0)|(1u<<1),0,0},
    [GC_ME_THE_WINSTRATE_CHALLENGE] = {GC_ME_ROGUE,100,180,1,3,0,0,0},
    [GC_ME_TELEPORTING_HIJINKS]     = {GC_ME_COMMON,10,180,1,0,0,1.75,(1u<<2)|(1u<<3)|(1u<<4)},
    [GC_ME_BUG_TYPE_SUPERFAN]       = {GC_ME_GREAT, 30,180,1,3,0,0,0},
    [GC_ME_FUN_AND_GAMES]           = {GC_ME_GREAT, 10,180,1,0,0,1.5,0},
    [GC_ME_UNCOMMON_BREED]          = {GC_ME_COMMON,10,180,1,0,0,0,0},
    [GC_ME_GLOBAL_TRADE_SYSTEM]     = {GC_ME_COMMON,10,180,1,0,0,0,0},
    [GC_ME_THE_EXPERT_POKEMON_BREEDER]={GC_ME_ULTRA,25,180,1,4,(1u<<9),0,0},
    [GC_ME_PILLAR_MEN]              = {GC_ME_GREAT, 10,180,0,0,0,0,0},   /* Mysterious Challengers' rule, beside it (custom runs) */
    [GC_ME_JOBIN]                   = {GC_ME_GREAT, 20,140,1,0,0,0,0},   /* lorenzo's own (Bizarre runs, 2026-11-23): Great, waves 20..140, any biome, once per run; a loaned beetle covers a party without one of its own */
    [GC_ME_TONIO]                   = {GC_ME_COMMON,20,180,1,0,0,GC_TONIO_MONEY_MULTIPLIER,0},   /* lorenzo's own (Bizarre runs, 2026-12-20): Common, from wave 20 (his words); default: up to wave 180, any biome, once per run, needs the money for one meal */
    [GC_ME_DARBY]                   = {GC_ME_ULTRA, 40,160,1,4,0,0,0},   /* lorenzo's own (Bizarre runs): waves 40..160 (the rematch needs trainer waves up to 172), any biome, a party of four, once per run */
};

/* mysteryEncountersByBiome (mystery-encounter-biomes.ts): the biome's own entries, then the non-extreme, human-transitable, civilization and any-biome groups. Compared with
 * the upstream map by tests/mystery_rules_diff_test.c. */
static bool biome_has_id(int b, int type)
{
    bool non_extreme = b != BIOME_ID_SEA && b != BIOME_ID_SEABED && b != BIOME_ID_BADLANDS
        && b != BIOME_ID_DESERT && b != BIOME_ID_ICE_CAVE && b != BIOME_ID_VOLCANO
        && b != BIOME_ID_WASTELAND && b != BIOME_ID_ABYSS && b != BIOME_ID_SPACE && b != BIOME_ID_END;
    bool human = b != BIOME_ID_SEA && b != BIOME_ID_SEABED && b != BIOME_ID_VOLCANO
        && b != BIOME_ID_WASTELAND && b != BIOME_ID_ABYSS && b != BIOME_ID_SPACE && b != BIOME_ID_END;
    bool civ = b == BIOME_ID_TOWN || b == BIOME_ID_PLAINS || b == BIOME_ID_GRASS || b == BIOME_ID_TALL_GRASS
        || b == BIOME_ID_METROPOLIS || b == BIOME_ID_BEACH || b == BIOME_ID_LAKE || b == BIOME_ID_MEADOW
        || b == BIOME_ID_POWER_PLANT || b == BIOME_ID_GRAVEYARD || b == BIOME_ID_DOJO || b == BIOME_ID_FACTORY
        || b == BIOME_ID_CONSTRUCTION_SITE || b == BIOME_ID_SLUM || b == BIOME_ID_ISLAND;

    if (type == GC_ME_BUG_TYPE_SUPERFAN && non_extreme) return true;
    if (type == GC_ME_THE_EXPERT_POKEMON_BREEDER && b == BIOME_ID_SPACE) return true;   /* its own entry beside the human-transitable group */
    if ((type == GC_ME_MYSTERIOUS_CHALLENGERS || type == GC_ME_PILLAR_MEN || type == GC_ME_SHADY_VITAMIN_DEALER
         || type == GC_ME_THE_POKEMON_SALESMAN || type == GC_ME_THE_WINSTRATE_CHALLENGE
         || type == GC_ME_THE_EXPERT_POKEMON_BREEDER) && human) return true;
    if ((type == GC_ME_DEPARTMENT_STORE_SALE || type == GC_ME_PART_TIMER
         || type == GC_ME_FUN_AND_GAMES || type == GC_ME_GLOBAL_TRADE_SYSTEM) && civ) return true;

    switch (type) {
    case GC_ME_FIGHT_OR_FLIGHT: case GC_ME_DARK_DEAL: case GC_ME_MYSTERIOUS_CHEST:
    case GC_ME_TRAINING_SESSION: case GC_ME_DELIBIRDY: case GC_ME_A_TRAINERS_TEST:
    case GC_ME_TRASH_TO_TREASURE: case GC_ME_BERRIES_ABOUND: case GC_ME_CLOWNING_AROUND:
    case GC_ME_WEIRD_DREAM: case GC_ME_TELEPORTING_HIJINKS: case GC_ME_UNCOMMON_BREED:
    case GC_ME_DARBY: case GC_ME_JOBIN: case GC_ME_TONIO:
        return true; /* all biomes */
    case GC_ME_SLUMBERING_SNORLAX:
        return b == BIOME_ID_PLAINS || b == BIOME_ID_GRASS || b == BIOME_ID_TALL_GRASS;
    case GC_ME_ABSOLUTE_AVARICE:
        return b == BIOME_ID_GRASS || b == BIOME_ID_TALL_GRASS || b == BIOME_ID_FOREST;
    case GC_ME_DANCING_LESSONS:
        return b == BIOME_ID_GRASS || b == BIOME_ID_TALL_GRASS || b == BIOME_ID_BEACH
            || b == BIOME_ID_BADLANDS || b == BIOME_ID_MEADOW || b == BIOME_ID_GRAVEYARD
            || b == BIOME_ID_RUINS || b == BIOME_ID_TEMPLE || b == BIOME_ID_ISLAND;
    case GC_ME_SAFARI_ZONE:
        return b == BIOME_ID_FOREST || b == BIOME_ID_SWAMP || b == BIOME_ID_JUNGLE;
    case GC_ME_LOST_AT_SEA:
        return b == BIOME_ID_SEA;
    case GC_ME_FIERY_FALLOUT:
        return b == BIOME_ID_VOLCANO;
    case GC_ME_THE_STRONG_STUFF:
        return b == BIOME_ID_CAVE;
    default:
        return false;
    }
}

static bool biome_has(const gc_run *r, int type) { return biome_has_id(r->biome, type); }

bool gc_mystery_in_biome(int biome, int type) { return type >= 0 && type < GC_ME_COUNT && biome_has_id(biome, type); }

/* the selection table, for the upstream comparator */
bool gc_mystery_rule(int type, int *tier, int *min_wave, int *max_wave, int *max_seen, int *min_party, int *challenges, double *money, int *mod_mask)
{
    if (type < 0 || type >= GC_ME_COUNT) return false;
    const me_rule *q = &me_rules[type];
    *tier = q->tier; *min_wave = q->min_wave; *max_wave = q->max_wave; *max_seen = q->max_seen; *min_party = q->min_party;
    *challenges = q->disallowed_challenges; *money = q->money_mult; *mod_mask = q->wave_mod_mask;
    return true;
}

static int seen_count(const gc_run *r, int type)
{
    int n = 0;
    for (int i = 0; i < r->n_mystery_history; i++) if (r->mystery_history[i].type == type) n++;
    return n;
}

static int legal_party(const gc_run *r)
{
    int n = 0;
    for (int i = 0; i < r->n_party; i++) if (gc_mon_allowed(r, &r->party[i])) n++;
    return n;
}

/* HealthRatioRequirement([0.51, 1]): Pokemon.getHpRatio() is Math.round((hp / getMaxHp()) * 100) / 100, so a Pokemon
 * at 50.5% of its HP already counts as 0.51 */
static bool hp_ratio_in_half_to_full(const pr_pokemon *p)
{
    if (p->stats[0] <= 0) return false;
    const double ratio = js_round((double)p->hp / p->stats[0] * 100.0) / 100.0;
    return ratio >= 0.51 && ratio <= 1.0;
}

static bool any_over_half_hp(const gc_run *r)
{
    for (int i = 0; i < r->n_party; i++)
        if (hp_ratio_in_half_to_full(&r->party[i].b)) return true;
    return false;
}

/* The party screen's selectableFilter of the option (null = selectable), for the encounters whose options pick a
 * Pokemon: Shady Vitamin Dealer's cheap deal needs a Pokemon in the HealthRatioRequirement's range, the expensive one
 * any Pokemon that is not fainted */
bool gc_mystery_pick_ok(const gc_run *run, int type, int option, int idx)
{
    if (run->screen.me_stage == GC_ME_STAGE_TUTOR && type == GC_ME_BUG_TYPE_SUPERFAN) return option < 4 && idx >= 0 && idx < run->n_party;   /* the tutor: any Pokemon learns any of the four */
    if (run->screen.me_stage == GC_ME_STAGE_ABILITY && type == GC_ME_CLOWNING_AROUND) return option == 0 && idx >= 0 && idx < run->n_party;   /* selectPokemonForOption without a filter: any Pokemon */
    if (idx < 0 || idx >= run->n_party) return false;
    const gc_mon *m = &run->party[idx];
    if (type == GC_ME_SHADY_VITAMIN_DEALER) {
        if (!pr_challenge_allowed(&run->bt, &m->b)) return false;   /* isAllowedInChallenge(), first: partyUiHandler:cantBeUsed */
        if (option == 0) return hp_ratio_in_half_to_full(&m->b);
        if (option == 1) return gc_mon_allowed(run, m);
    }
    /* Part Timer's first two options: isPokemonValidForEncounterOptionSelection, any Pokemon that is not fainted */
    if (type == GC_ME_PART_TIMER && option < 2) return gc_mon_allowed(run, m);
    /* Fun and Games!: isPokemonValidForEncounterOptionSelection, any Pokemon that is not fainted */
    if (type == GC_ME_FUN_AND_GAMES && option == 0) return gc_fg_pick_ok(run, idx);
    if (type == GC_ME_GLOBAL_TRADE_SYSTEM) return gc_gts_pick_ok(run, option, idx);
    if (type == GC_ME_DELIBIRDY && option >= 1 && option <= 2) return gc_delibirdy_pick_ok(run, option, idx);
    if (type == GC_ME_BUG_TYPE_SUPERFAN && option == 2) return gc_superfan_pick_ok(run, idx);
    if (type == GC_ME_TRAINING_SESSION && option < 3) return gc_training_pick_ok(run, idx);
    if (type == GC_ME_DANCING_LESSONS) return gc_dance_pick_ok(run, option, idx);
    if (type == GC_ME_DARBY) return gc_darby_pick_ok(run, option, idx);
    if (type == GC_ME_JOBIN) return gc_jobin_pick_ok(run, option, idx);
    if (type == GC_ME_TONIO) return gc_tonio_pick_ok(run, option, idx);
    return false;
}

static bool any_pick_ok(const gc_run *run, int type, int option)
{
    for (int i = 0; i < run->n_party; i++) if (gc_mystery_pick_ok(run, type, option, i)) return true;
    return false;
}

/* the tier an encounter is drawn in: its own, except for the timed event that moves Delibird-y from GREAT to COMMON (getMysteryEncounterTierForEvent) */
static int me_tier(const gc_run *r, int type)
{
    if (type == GC_ME_DELIBIRDY && gc_event_effects_now(r).delibirdy_common) return GC_ME_COMMON;
    return me_rules[type].tier;
}

/* `force` is the developer hook: the biome, the wave window, the wave modulus and the money rule are waived, every rule about the party and the run stays */
static bool available_ex(const gc_run *r, int type, int tier, bool force)
{
    if (type < 0 || type >= GC_ME_COUNT || (!force && !biome_has(r, type))) return false;
    const me_rule *q = &me_rules[type];
    if (me_tier(r, type) != tier || (!force && (r->wave < q->min_wave || r->wave > q->max_wave))) return false;
    if (r->n_mystery_history && r->mystery_history[r->n_mystery_history - 1].type == type) return false;
    if (q->max_seen && seen_count(r, type) >= q->max_seen) return false;
    if (q->min_party && legal_party(r) < q->min_party) return false;
    if (q->disallowed_challenges && (r->run.challenge_flags & q->disallowed_challenges)) return false;
    if (!force && q->wave_mod_mask && !(q->wave_mod_mask & (1u << (r->wave % 10)))) return false;
    if (!force && q->money_mult > 0 && r->money < pr_run_get_wave_money_amount(r->wave, q->money_mult)) return false;

    /* Encounter-level requirements whose state already exists in game-core. */
    /* the encounters that are lorenzo's own (Pillar Men and every type after it) are on offer only in the runs the app's hook calls Bizarre */
    if (type >= GC_ME_UPSTREAM_COUNT && !gc_pillar_offered(r)) return false;
    /* lorenzo 2026-12-13: a Bizarre run has no Mysterious Challengers (the Pillar Men are its challengers); every other run keeps it */
    if (type == GC_ME_MYSTERIOUS_CHALLENGERS && gc_custom_bizarre(r)) return false;
    if (type == GC_ME_ABSOLUTE_AVARICE && !gc_avarice_spawnable(r)) return false;
    if (type == GC_ME_SHADY_VITAMIN_DEALER && !any_over_half_hp(r)) return false;

    /* These encounters have additional held-item/primary-Pokemon spawn gates upstream.
     * If the simple sufficient condition below is not met, exclude instead of selecting an
     * encounter upstream may reject. */
    if (type == GC_ME_BUG_TYPE_SUPERFAN && !gc_superfan_spawnable(r)) return false;
    if (type == GC_ME_DELIBIRDY && !gc_delibirdy_spawnable(r)) return false;
    /* onInit reads the three Pokemon allowed in battle with the least friendship: with fewer it throws, so the encounter is not offered then */
    if (type == GC_ME_THE_EXPERT_POKEMON_BREEDER && !gc_breeder_picks(r, (int[3]){0})) return false;
    /* Training Session (upstream 1.12.3.0, 8473de9f9): PartyRequirement(pokemon => !pokemon.isFusion(), 1) over the whole party, fainted Pokemon included */
    if (type == GC_ME_TRAINING_SESSION && !gc_training_party_ok(r)) return false;
    return true;
}

static bool available(const gc_run *r, int type, int tier) { return available_ex(r, type, tier, false); }

/* Developer hook (sdmc:/3ds/pokerogue/rundriver.txt "mystery="): the first plain wave from `min_wave` on, once per run, becomes this encounter, so a Rogue-tier one can be played
 * without waiting for the draw. Off (type -1) unless the app sets it; custom runs only use it for the custom encounters (gc_debug_mystery_custom). */
static int force_type = -1, force_min_wave = 1;
void gc_debug_force_mystery(int type, int min_wave)
{
    force_type = type >= 0 && type < GC_ME_COUNT ? type : -1;
    force_min_wave = min_wave > 1 ? min_wave : 1;
}
/* lorenzo's own encounters (D'Arby) only exist in Bizarre runs, which are custom runs: the hook reaches custom runs for those alone */
bool gc_debug_mystery_custom(void) { return force_type >= GC_ME_UPSTREAM_COUNT; }
bool gc_debug_mystery_pending(const gc_run *run, int wave)
{
    if (force_type < 0 || wave < force_min_wave || wave % 10 == 0) return false;
    for (int i = 0; i < run->n_mystery_history; i++) if (run->mystery_history[i].type == force_type) return false;
    return available_ex(run, force_type, me_tier(run, force_type), true);
}

bool gc_mystery_select(gc_run *run, int *out_type, int *out_tier)
{
    if (gc_debug_mystery_pending(run, run->wave)) {
        *out_type = force_type;
        *out_tier = me_rules[force_type].tier;   /* SeenEncounterData holds encounter.encounterTier, the encounter's own */
        return true;
    }
    int weights[4] = {66, 40, 19, 3};
    for (int i = 0; i < run->n_mystery_history; i++) {
        if (run->mystery_history[i].tier == GC_ME_COMMON) weights[0] -= 6;
        else if (run->mystery_history[i].tier == GC_ME_GREAT) weights[1] -= 4;
    }
    for (int i = 0; i < 4; i++) if (weights[i] < 0) weights[i] = 0;
    int total = weights[0] + weights[1] + weights[2] + weights[3];
    if (total <= 0) return false;

    int roll = pr_rng_seed_int(&run->run.rng, total, 0);
    int tier = GC_ME_COMMON;
    if (roll > weights[0] + weights[1] + weights[2]) tier = GC_ME_ROGUE;
    else if (roll > weights[0] + weights[1]) tier = GC_ME_ULTRA;
    else if (roll > weights[0]) tier = GC_ME_GREAT;

    int candidates[GC_ME_COUNT], n = 0;
    for (;;) {
        n = 0;
        for (int t = 0; t < GC_ME_COUNT; t++) if (available(run, t, tier)) candidates[n++] = t;
        if (n || tier == GC_ME_COMMON) break;
        tier--;
    }

    /* upstream's last resort when nothing is on offer down to the Common tier is Mysterious Challengers, which a Bizarre run does not have (lorenzo 2026-12-13):
     * it takes the first tier above the drawn one that has an encounter (the Pillar Men, Great, are on offer on every wave 10..180 unless they were the last one) */
    if (!n && gc_custom_bizarre(run)) {
        for (int up = tier + 1; up <= GC_ME_ROGUE && !n; up++) {
            for (int t = 0; t < GC_ME_COUNT; t++) if (available(run, t, up)) candidates[n++] = t;
            if (n) tier = up;
        }
    }

    int type = n ? candidates[n == 1 ? 0 : pr_rng_integer_in_range(&run->run.rng, 0, n - 1)]
                 : GC_ME_MYSTERIOUS_CHALLENGERS;
    *out_type = type;
    *out_tier = n ? me_rules[type].tier : tier;   /* SeenEncounterData(encounter.encounterTier): the encounter's own, which is the drawn one unless an event moved it */
    return true;
}

void gc_mystery_record(gc_run *run, int type, int tier)
{
    if (run->n_mystery_history < GC_MAX_MYSTERY_HISTORY) {
        gc_mystery_seen *s = &run->mystery_history[run->n_mystery_history++];
        s->type = (int8_t)type; s->tier = (int8_t)tier; s->wave = (int16_t)run->wave;
    }
    run->me.n_encountered++;
    run->me.last_encounter_wave = run->wave;
    run->me.spawn_chance = 3;
    run->mystery_type = (int8_t)type;
    run->mystery_tier = (int8_t)tier;
    gc_weird_start(run);
}

void gc_mystery_increment_miss(gc_run *run)
{
    if (run->me.spawn_chance < 256) {
        run->me.spawn_chance += 3;
        if (run->me.spawn_chance > 256) run->me.spawn_chance = 256;
    }
}

/* applyDamageToPokemon(pokemon, damage): a Pokemon that is allowed in battle and would faint is left at 1 HP;
 * applyHpChangeToPokemon rounds, clamps to 0..max HP */
static void me_apply_damage(const gc_run *run, gc_mon *m, int damage)
{
    if (gc_mon_allowed(run, m) && m->b.hp - damage <= 0) damage = m->b.hp - 1;
    const int next = m->b.hp - damage;
    m->b.hp = next < m->b.stats[0] ? (next > 0 ? next : 0) : m->b.stats[0];
}

static bool lost_at_sea_move_ok(const gc_run *run, int option)
{
    const int move = option == 0 ? MOVE_ID_SURF : MOVE_ID_FLY;
    for (int i = 0; i < run->n_party; i++)
        if (gc_mon_allowed(run, &run->party[i]) && gc_can_learn_move(&run->party[i], move)) return true;
    return false;
}

/* EXTORTION_MOVES / EXTORTION_ABILITIES (requirement-groups.ts) */
static int extortion_move_of(const gc_mon *m)
{
    static const int moves[] = {MOVE_ID_BIND, MOVE_ID_CLAMP, MOVE_ID_INFESTATION, MOVE_ID_SAND_TOMB, MOVE_ID_SNAP_TRAP,
        MOVE_ID_THUNDER_CAGE, MOVE_ID_WRAP, MOVE_ID_SPIRIT_SHACKLE, MOVE_ID_MEAN_LOOK, MOVE_ID_JAW_LOCK, MOVE_ID_BLOCK,
        MOVE_ID_SPIDER_WEB, MOVE_ID_ANCHOR_SHOT, MOVE_ID_OCTOLOCK, MOVE_ID_PURSUIT, MOVE_ID_CONSTRICT, MOVE_ID_BEAT_UP,
        MOVE_ID_COIL, MOVE_ID_WRING_OUT, MOVE_ID_STRING_SHOT};
    for (int k = 0; k < m->b.n_moves; k++)
        for (size_t j = 0; j < sizeof moves / sizeof moves[0]; j++) if (m->b.moves[k] > 0 && m->b.moves[k] == moves[j]) return m->b.moves[k];
    return 0;
}

static bool has_extortion_move(const gc_mon *m) { return extortion_move_of(m) != 0; }

/* Pokemon.hasAbility(a, false): the ability, or the passive when it is unlocked and enabled */
static int extortion_ability_of(const gc_mon *m)
{
    static const int abilities[] = {ABILITY_ID_INTIMIDATE, ABILITY_ID_ARENA_TRAP, ABILITY_ID_SHADOW_TAG, ABILITY_ID_SUCTION_CUPS, ABILITY_ID_STICKY_HOLD};
    for (size_t j = 0; j < sizeof abilities / sizeof abilities[0]; j++)
        if (m->b.ability == abilities[j] || (m->b.passive_flag && m->b.passive == abilities[j])) return abilities[j];
    return 0;
}

static bool has_extortion_ability(const gc_mon *m) { return extortion_ability_of(m) != 0; }

/* STEALING_MOVES (requirement-groups.ts) and MoveRequirement(STEALING_MOVES, true): allowed in battle, one of the moves among its moves */
static bool has_stealing_move(const gc_run *run, const gc_mon *m)
{
    static const int moves[] = {MOVE_ID_PLUCK, MOVE_ID_COVET, MOVE_ID_KNOCK_OFF, MOVE_ID_THIEF, MOVE_ID_TRICK, MOVE_ID_SWITCHEROO};
    if (!gc_mon_allowed(run, m)) return false;
    for (int k = 0; k < m->b.n_moves; k++)
        for (size_t j = 0; j < sizeof moves / sizeof moves[0]; j++) if (m->b.moves[k] > 0 && m->b.moves[k] == moves[j]) return true;
    return false;
}

/* CHARMING_MOVES (src/data/mystery-encounters/requirements/requirement-groups.ts) */
static bool is_charming_move(int move)
{
    return move == MOVE_ID_CHARM || move == MOVE_ID_FLATTER || move == MOVE_ID_DRAGON_CHEER || move == MOVE_ID_ALLURING_VOICE
        || move == MOVE_ID_ATTRACT || move == MOVE_ID_SWEET_SCENT || move == MOVE_ID_CAPTIVATE || move == MOVE_ID_AROMATIC_MIST;
}

/* MoveRequirement(CHARMING_MOVES, true): a Pokemon allowed in battle with a charming move among its moves */
static bool has_charming_move(const gc_run *run, const gc_mon *m)
{
    if (!gc_mon_allowed(run, m)) return false;
    for (int k = 0; k < m->b.n_moves; k++) if (m->b.moves[k] > 0 && is_charming_move(m->b.moves[k])) return true;
    return false;
}

/* The first move of the Pokemon that CHARMING_MOVES names, for Part Timer's third option text */
static int charming_move_of(const gc_mon *m)
{
    for (int k = 0; k < m->b.n_moves; k++) if (m->b.moves[k] > 0 && is_charming_move(m->b.moves[k])) return m->b.moves[k];
    return 0;
}

static void screen_arg(gc_screen *s, pr_msg_arg a)
{
    if (s->n_me_args < (int)(sizeof s->me_args / sizeof *s->me_args)) s->me_args[s->n_me_args++] = a;
}

/* what the screen needs to word the encounter and to ask for the picks (see gc_screen.me_args): only for the encounters whose texts are
 * ported; the others leave the tokens out and the app words what it can */
static void setup_texts(gc_run *run)
{
    gc_screen *s = &run->screen;
    const int type = s->mystery_type;
    s->n_me_args = 0;
    memset(s->option_pick, 0, sizeof s->option_pick);
    switch (type) {
    case GC_ME_A_TRAINERS_TEST: {
        static char key[48];
        snprintf(key, sizeof key, "trainerNames:%s", gc_trtest_key(gc_trtest_pick(run)));
        screen_arg(s, pr_arg_key("statTrainerName", key));   /* onInit's setDialogueToken */
        screen_arg(s, pr_arg_int("trainerPick", gc_trtest_pick(run)));
        break;
    }
    case GC_ME_CLOWNING_AROUND: {
        int ability;
        gc_clown_roll(run, &ability, NULL, NULL);
        screen_arg(s, pr_arg_ability("ability", ability));   /* onInit's setDialogueToken("ability", allAbilities[ability].name) */
        screen_arg(s, pr_arg_key("blacephalonName", "pokemon:blacephalon"));
        break;
    }
    case GC_ME_TRASH_TO_TREASURE:
        screen_arg(s, (pr_msg_arg){"costMultiplier",PR_ARG_STR,0,"2.5"});
        break;
    case GC_ME_MYSTERIOUS_CHEST:
        screen_arg(s, pr_arg_key("gimmighoulName", "pokemon:gimmighoul"));
        screen_arg(s, pr_arg_int("trapPercent", 30));
        screen_arg(s, pr_arg_int("commonPercent", 25));
        screen_arg(s, pr_arg_int("ultraPercent", 30));
        screen_arg(s, pr_arg_int("roguePercent", 10));
        screen_arg(s, pr_arg_int("masterPercent", 5));
        break;
    case GC_ME_BUG_TYPE_SUPERFAN: {
        /* option 3 asks for a Pokemon and then for its Bug item; numBugTypes is the count (the app words it, and picks option 2's text by it) and
         * requiredBugItems the three items the encounter names ("Quick Claw/Grip Claw/Silver Powder") */
        s->option_pick[2] = GC_PICK_MEMBER_ITEM;
        screen_arg(s, pr_arg_int("numBugTypes", gc_superfan_num_bug_types(run)));
        static char items[200];
        const pr_msg_arg booster = gc_m_item_arg("booster", "ATTACK_TYPE_BOOSTER", POKEMON_TYPE_BUG);
        snprintf(items, sizeof items, "$t(modifierType:ModifierType.QUICK_CLAW.name)/$t(modifierType:ModifierType.GRIP_CLAW.name)/%s", booster.s ? booster.s : "");
        screen_arg(s, (pr_msg_arg){"requiredBugItems", PR_ARG_TEMPLATE, 0, items, 0});
        break;
    }
    case GC_ME_SHADY_VITAMIN_DEALER:
        s->option_pick[0] = s->option_pick[1] = GC_PICK_MEMBER;
        screen_arg(s, pr_arg_money_en_us("option1Money", pr_run_get_wave_money_amount(run->wave, 1.5)));
        screen_arg(s, pr_arg_money_en_us("option2Money", pr_run_get_wave_money_amount(run->wave, 5.0)));
        break;
    case GC_ME_PART_TIMER: {
        s->option_pick[0] = s->option_pick[1] = GC_PICK_MEMBER;
        const int p = gc_mystery_primary_pokemon(run, type, 2);
        if (p >= 0) {
            screen_arg(s, pr_arg_pokemon_name(&run->bt, "option3PrimaryName", &run->party[p].b));
            screen_arg(s, pr_arg_move("option3PrimaryMove", charming_move_of(&run->party[p])));
        }
        break;
    }
    case GC_ME_LOST_AT_SEA:
        for (int o = 0; o < 2; o++) {
            const int p = gc_mystery_primary_pokemon(run, type, o);
            const char *pn = o == 0 ? "option1PrimaryName" : "option2PrimaryName";
            const char *mv = o == 0 ? "option1RequiredMove" : "option2RequiredMove";
            if (p >= 0) screen_arg(s, pr_arg_pokemon_name(&run->bt, pn, &run->party[p].b));
            screen_arg(s, pr_arg_move(mv, o == 0 ? MOVE_ID_SURF : MOVE_ID_FLY));
        }
        screen_arg(s, pr_arg_int("damagePercentage", 25));
        break;
    case GC_ME_FIELD_TRIP:
        s->option_pick[0] = s->option_pick[1] = s->option_pick[2] = GC_PICK_MEMBER_MOVE;
        break;
    case GC_ME_TELEPORTING_HIJINKS: {
        double price;
        int p;
        gc_teleport_tokens(run, &price, &p);
        screen_arg(s, pr_arg_money_en_us("price", price));
        if (p >= 0) screen_arg(s, pr_arg_pokemon_name(&run->bt, "option2PrimaryName", &run->party[p].b));
        break;
    }
    case GC_ME_DANCING_LESSONS: {
        pr_msg_arg name;
        gc_dance_tokens(run, &name);
        screen_arg(s, name);
        s->option_pick[1] = GC_PICK_MEMBER;
        s->option_pick[2] = GC_PICK_MEMBER_MOVE;
        const int p = gc_mystery_primary_pokemon(run, type, 2);
        if (p >= 0) {
            screen_arg(s, pr_arg_pokemon_name(&run->bt, "option3PrimaryName", &run->party[p].b));
            screen_arg(s, pr_arg_move("option3PrimaryMove", gc_dance_first_move(&run->party[p])));
        }
        break;
    }
    case GC_ME_UNCOMMON_BREED: {
        pr_msg_arg enemy;
        if (gc_breed_tokens(run, &enemy)) screen_arg(s, enemy);
        const int p = gc_mystery_primary_pokemon(run, type, 2);
        if (p >= 0) {
            screen_arg(s, pr_arg_pokemon_name(&run->bt, "option3PrimaryName", &run->party[p].b));
            screen_arg(s, pr_arg_move("option3PrimaryMove", charming_move_of(&run->party[p])));
        }
        break;
    }
    case GC_ME_FIERY_FALLOUT: {
        screen_arg(s, pr_arg_key("volcaronaName", "pokemon:volcarona"));
        const int p = gc_fiery_primary(run);
        if (p >= 0) screen_arg(s, pr_arg_pokemon_name(&run->bt, "option3PrimaryName", &run->party[p].b));
        break;
    }
    case GC_ME_BERRIES_ABOUND: {
        pr_msg_arg enemy, fastest;
        int grab = 0;
        if (gc_berries_tokens(run, &enemy, &fastest, &grab)) { screen_arg(s, enemy); screen_arg(s, fastest); screen_arg(s, pr_arg_int("numBerries", grab)); screen_arg(s, pr_arg_int("raceLost", gc_berries_race_lost(run))); }
        break;
    }
    case GC_ME_THE_EXPERT_POKEMON_BREEDER: {
        /* pokemon1Name..pokemon3Name and, for each, the Common and Rare Eggs the fight earns (the tooltips' numbers) */
        int pick[3];
        if (gc_breeder_picks(run, pick)) {
            static const char *const names[3] = {"pokemon1Name", "pokemon2Name", "pokemon3Name"};
            static const char *const commons[3] = {"pokemon1CommonEggs", "pokemon2CommonEggs", "pokemon3CommonEggs"};
            static const char *const rares[3] = {"pokemon1RareEggs", "pokemon2RareEggs", "pokemon3RareEggs"};
            for (int k = 0; k < 3; k++) {
                int c, r;
                gc_breeder_eggs(&run->party[pick[k]], &c, &r);
                screen_arg(s, pr_arg_pokemon_name(&run->bt, names[k], &run->party[pick[k]].b));
                screen_arg(s, pr_arg_int(commons[k], c));
                screen_arg(s, pr_arg_int(rares[k], r));
            }
        }
        break;
    }
    case GC_ME_FIGHT_OR_FLIGHT: {
        pr_msg_arg enemy, item;
        if (gc_fof_tokens(run, &enemy, &item)) { screen_arg(s, enemy); screen_arg(s, item); }
        const int p = gc_mystery_primary_pokemon(run, type, 1);
        if (p >= 0) {
            screen_arg(s, pr_arg_pokemon_name(&run->bt, "option2PrimaryName", &run->party[p].b));
            int move = 0;
            for (int k = 0; k < run->party[p].b.n_moves && !move; k++) {
                const int m = run->party[p].b.moves[k];
                if (m == MOVE_ID_PLUCK || m == MOVE_ID_COVET || m == MOVE_ID_KNOCK_OFF || m == MOVE_ID_THIEF || m == MOVE_ID_TRICK || m == MOVE_ID_SWITCHEROO) move = m;
            }
            screen_arg(s, pr_arg_move("option2PrimaryMove", move));
        }
        break;
    }
    case GC_ME_SLUMBERING_SNORLAX: {
        pr_msg_arg name;
        gc_snorlax_tokens(run, &name);
        screen_arg(s, name);
        const int p = gc_mystery_primary_pokemon(run, type, 2);
        if (p >= 0) {
            screen_arg(s, pr_arg_pokemon_name(&run->bt, "option3PrimaryName", &run->party[p].b));
            int move = 0;
            for (int k = 0; k < run->party[p].b.n_moves && !move; k++) {
                const int m = run->party[p].b.moves[k];
                if (m == MOVE_ID_PLUCK || m == MOVE_ID_COVET || m == MOVE_ID_KNOCK_OFF || m == MOVE_ID_THIEF || m == MOVE_ID_TRICK || m == MOVE_ID_SWITCHEROO) move = m;
            }
            screen_arg(s, pr_arg_move("option3PrimaryMove", move));
        }
        break;
    }
    case GC_ME_SAFARI_ZONE:
        screen_arg(s, pr_arg_int("numEncounters", 3));
        screen_arg(s, pr_arg_money_en_us("money", gc_safari_cost(run)));
        break;
    case GC_ME_ABSOLUTE_AVARICE: {
        pr_msg_arg name;
        gc_avarice_tokens(run, &name);
        screen_arg(s, name);
        break;
    }
    case GC_ME_DARBY:
        s->option_pick[GC_DARBY_STANDARD] = GC_PICK_MEMBER;   /* the Standard wager's one soul; All-In asks for its three after the choice */
        break;
    case GC_ME_JOBIN:
        gc_jobin_setup_screen(run);   /* option 0 asks for a beetle of the party (greyed out without one), the screen names Jobin's */
        break;
    case GC_ME_TONIO:
        gc_tonio_setup_screen(run);   /* option 0 asks for a Pokemon to eat (greyed out when nobody can), the price in the texts */
        break;
    case GC_ME_FUN_AND_GAMES:
        s->option_pick[0] = GC_PICK_MEMBER;
        screen_arg(s, pr_arg_money_en_us("option1Money", pr_run_get_wave_money_amount(run->wave, 1.5)));
        screen_arg(s, pr_arg_key("wobbuffetName", "pokemon:wobbuffet"));
        break;
    case GC_ME_GLOBAL_TRADE_SYSTEM:
        s->option_pick[0] = GC_PICK_MEMBER_TRADE;
        s->option_pick[1] = GC_PICK_MEMBER;
        s->option_pick[2] = GC_PICK_MEMBER_ITEM;
        break;
    case GC_ME_THE_POKEMON_SALESMAN: {
        static gc_mon offer;
        double price;
        if (gc_salesman_offer(run, &offer, &price)) {
            screen_arg(s, pr_arg_pokemon_name(&run->bt, "purchasePokemon", &offer.b));
            screen_arg(s, pr_arg_money_en_us("price", price));
            screen_arg(s, pr_arg_int("salesmanShiny", offer.b.shiny));
        }
        break;
    }
    case GC_ME_AN_OFFER_YOU_CANT_REFUSE: {
        double price;
        const int strongest = gc_offer_terms(run, &price);
        if (strongest >= 0) {
            screen_arg(s, pr_arg_pokemon_name(&run->bt, "strongestPokemon", &run->party[strongest].b));
            screen_arg(s, pr_arg_money_en_us("price", price));
        }
        screen_arg(s, gc_m_item("itemName", "SHINY_CHARM"));
        screen_arg(s, pr_arg_key("liepardName", "pokemon:liepard"));
        const int primary = gc_mystery_primary_pokemon(run, type, 1);
        if (primary >= 0) {
            const gc_mon *m = &run->party[primary];
            screen_arg(s, pr_arg_pokemon_name(&run->bt, "option2PrimaryName", &m->b));
            const int move = extortion_move_of(m);
            screen_arg(s, move ? pr_arg_move("moveOrAbility", move) : pr_arg_ability("moveOrAbility", extortion_ability_of(m)));
        }
        break;
    }
    case GC_ME_DELIBIRDY:
        s->option_pick[1] = s->option_pick[2] = GC_PICK_MEMBER_ITEM;
        screen_arg(s, pr_arg_key("delibirdName", "pokemon:delibird"));
        screen_arg(s, pr_arg_money_en_us("money", gc_delibirdy_price(run)));
        break;
    case GC_ME_TRAINING_SESSION:
        s->option_pick[0] = GC_PICK_MEMBER;
        s->option_pick[1] = GC_PICK_MEMBER_NATURE;
        s->option_pick[2] = GC_PICK_MEMBER_ABILITY;
        break;
    default:
        break;
    }
}

/* the locale key of a nature's name */
static const char *const nature_keys[25] = {
    "nature:hardy", "nature:lonely", "nature:brave", "nature:adamant", "nature:naughty", "nature:bold", "nature:docile",
    "nature:relaxed", "nature:impish", "nature:lax", "nature:timid", "nature:hasty", "nature:serious", "nature:jolly",
    "nature:naive", "nature:modest", "nature:mild", "nature:quiet", "nature:bashful", "nature:rash", "nature:calm",
    "nature:gentle", "nature:sassy", "nature:careful", "nature:quirky"};
const char *gc_nature_key(int nature) { return nature >= 0 && nature < 25 ? nature_keys[nature] : "nature:hardy"; }

/* the second list of GC_PICK_MEMBER_ITEM: see run.h */
int gc_mystery_held_items(const gc_run *run, int option, int member, int *out, int max)
{
    int held[GC_MAX_ITEMS];
    int n = 0;
    if (run->screen.mystery_type == GC_ME_DELIBIRDY) n = gc_delibirdy_held_items(run, option, member, held);
    else if (run->screen.mystery_type == GC_ME_GLOBAL_TRADE_SYSTEM) n = gc_gts_held_items(run, member, held);
    else if (run->screen.mystery_type == GC_ME_BUG_TYPE_SUPERFAN && option == 2) n = gc_superfan_held_items(run, member, held);
    if (n > max) n = max;
    for (int i = 0; i < n; i++) out[i] = held[i];
    return n;
}

bool gc_mystery_member_ok(const gc_run *run, int option, int idx)
{
    const int type = run->screen.mystery_type;
    if (option < 0 || option >= run->screen.n_options || !run->screen.option_pick[option]) return false;
    if (type == GC_ME_FIELD_TRIP) return idx >= 0 && idx < run->n_party;   /* the party screen has no filter */
    return gc_mystery_pick_ok(run, type, option, idx);
}

bool gc_mystery_move_ok(const gc_run *run, int option, int member, int slot)
{
    const int type = run->screen.mystery_type;
    if (member < 0 || member >= run->n_party || slot < 0 || slot >= run->party[member].b.n_moves || run->party[member].b.moves[slot] <= 0) return false;
    if (type == GC_ME_DANCING_LESSONS) return option == 2 && gc_dance_move_ok(run, member, slot);
    return true;   /* Field Trip: any move */
}

void gc_mystery_setup_screen(gc_run *run)
{
    gc_screen *s = &run->screen;
    const int type = s->mystery_type;
    int n = 2;
    switch (type) {
    case GC_ME_MYSTERIOUS_CHALLENGERS: case GC_ME_FIGHT_OR_FLIGHT: case GC_ME_SLUMBERING_SNORLAX:
    case GC_ME_SHADY_VITAMIN_DEALER: case GC_ME_LOST_AT_SEA: case GC_ME_FIERY_FALLOUT:
    case GC_ME_ABSOLUTE_AVARICE: case GC_ME_CLOWNING_AROUND: case GC_ME_PART_TIMER:
    case GC_ME_DANCING_LESSONS: case GC_ME_WEIRD_DREAM: case GC_ME_TELEPORTING_HIJINKS:
    case GC_ME_UNCOMMON_BREED: case GC_ME_THE_EXPERT_POKEMON_BREEDER: case GC_ME_FIELD_TRIP:
    case GC_ME_AN_OFFER_YOU_CANT_REFUSE: case GC_ME_PILLAR_MEN: case GC_ME_BERRIES_ABOUND: case GC_ME_DELIBIRDY:
    case GC_ME_BUG_TYPE_SUPERFAN: case GC_ME_DARBY: case GC_ME_JOBIN:
        n = 3; break;
    case GC_ME_TRAINING_SESSION: case GC_ME_DEPARTMENT_STORE_SALE:
    case GC_ME_GLOBAL_TRADE_SYSTEM:
        n = 4; break;
    default:
        n = 2; break;
    }

    s->n_options = n;
    for (int i = 0; i < 8; i++) s->option_ok[i] = i < n;
    for (int i = 0; i < 3; i++) s->mc_trainer[i] = -1;
    if (type == GC_ME_MYSTERIOUS_CHALLENGERS) {
        int t[3], v[3];
        gc_mc_trainers(run, t, v);
        for (int i = 0; i < 3; i++) { s->mc_trainer[i] = (int16_t)t[i]; s->mc_variant[i] = (int8_t)v[i]; }
    }

    if (type == GC_ME_AN_OFFER_YOU_CANT_REFUSE) {
        /* selling and leaving need nothing; extorting needs a Pokemon allowed in battle with an extortion move or ability */
        s->option_ok[1] = gc_mystery_primary_pokemon(run, type, 1) >= 0;
    } else if (type == GC_ME_FIGHT_OR_FLIGHT) {
        /* the battle and leaving need nothing; stealing needs a Pokemon allowed in battle with a stealing move */
        s->option_ok[1] = gc_mystery_primary_pokemon(run, type, 1) >= 0;
    } else if (type == GC_ME_SLUMBERING_SNORLAX) {
        /* the battle and the rest need nothing; stealing needs a Pokemon allowed in battle with a stealing move */
        s->option_ok[2] = gc_mystery_primary_pokemon(run, type, 2) >= 0;
    } else if (type == GC_ME_TRAINING_SESSION) {
        /* the three trainings need a Pokemon the party screen lets the player pick (isPokemonValidForEncounterOptionSelection); leaving needs nothing */
        for (int o = 0; o < 3; o++) s->option_ok[o] = any_pick_ok(run, type, o);
    } else if (type == GC_ME_SAFARI_ZONE) {
        /* MoneyRequirement(0, 2) on the entry; leaving needs nothing */
        s->option_ok[0] = run->money >= gc_safari_cost(run);
    } else if (type == GC_ME_DARK_DEAL) {
        /* both options are open: the encounter's own requirement is a party of two */
    } else if (type == GC_ME_SHADY_VITAMIN_DEALER) {
        /* MoneyRequirement(0, 1.5) / (0, 5): the option is disabled without the money; it also needs a Pokemon the
         * party screen would let the player pick */
        s->option_ok[0] = run->money >= pr_run_get_wave_money_amount(run->wave, 1.5) && any_pick_ok(run, type, 0);
        s->option_ok[1] = run->money >= pr_run_get_wave_money_amount(run->wave, 5.0) && any_pick_ok(run, type, 1);
    } else if (type == GC_ME_LOST_AT_SEA) {
        s->option_ok[0] = lost_at_sea_move_ok(run, 0);
        s->option_ok[1] = lost_at_sea_move_ok(run, 1);
    } else if (type == GC_ME_PART_TIMER) {
        s->option_ok[0] = any_pick_ok(run, type, 0);
        s->option_ok[1] = any_pick_ok(run, type, 1);
        s->option_ok[2] = gc_mystery_primary_pokemon(run, type, 2) >= 0;
    } else if (type == GC_ME_DANCING_LESSONS) {
        /* the battle and learning its dance need nothing; showing a dance needs a Pokemon allowed in battle with a dance move */
        s->option_ok[2] = gc_mystery_primary_pokemon(run, type, 2) >= 0;
    } else if (type == GC_ME_UNCOMMON_BREED) {
        /* 4 stacks of held berries for the food, a Pokemon allowed in battle with a charming move for the charm */
        s->option_ok[1] = gc_breed_food_ok(run);
        s->option_ok[2] = gc_mystery_primary_pokemon(run, type, 2) >= 0;
    } else if (type == GC_ME_FUN_AND_GAMES) {
        /* MoneyRequirement(0, 1.5) on the option; leaving needs nothing. The party screen needs a Pokemon the filter passes */
        s->option_ok[0] = run->money >= pr_run_get_wave_money_amount(run->wave, 1.5) && any_pick_ok(run, type, 0);
    } else if (type == GC_ME_THE_POKEMON_SALESMAN) {
        /* MoneyRequirement(0, 4): the wave's money times the most the Pokemon can cost. A full party is asked what to
         * release when the Pokemon is bought, as when one is caught */
        s->option_ok[0] = run->money >= pr_run_get_wave_money_amount(run->wave, 4.0);
    } else if (type == GC_ME_DELIBIRDY) {
        /* MoneyRequirement(0, 2) on the first option; a Pokemon holding a Berry or Reviver Seed / any other transferable item for the others */
        for (int o = 0; o < 3; o++) s->option_ok[o] = gc_delibirdy_option_ok(run, o);
    } else if (type == GC_ME_TELEPORTING_HIJINKS) {
        /* MoneyRequirement(0, 1.75) on the first option; a Steel or Electric Pokemon that is not fainted for the second */
        double price;
        int p;
        gc_teleport_tokens(run, &price, &p);
        s->option_ok[0] = run->money >= price;
        s->option_ok[1] = gc_teleport_helper_ok(run);
    } else if (type == GC_ME_FIERY_FALLOUT) {
        /* the battle and the hunkering need nothing; calming them needs a Fire Pokemon that is not fainted or a fire resistant ability */
        gc_fiery_init(run);
        s->option_ok[2] = gc_fiery_option_ok(run);
    } else if (type == GC_ME_BUG_TYPE_SUPERFAN) {
        /* the fight needs nothing; a Bug type on the team for the second, a Quick Claw, a Grip Claw or a Bug attack type booster for the third */
        for (int o = 0; o < 3; o++) s->option_ok[o] = gc_superfan_option_ok(run, o);
    } else if (type == GC_ME_WEIRD_DREAM) {
        /* onInit: the new species of every party member are chosen when the encounter starts, whatever the player picks (and widen the BST ranges when short) */
        gc_weird_plan(run);
    } else if (type == GC_ME_GLOBAL_TRADE_SYSTEM) {
        /* Check Trade Offers and Wonder Trade need two Pokemon allowed in battle; the item trade and Leave are always on
         * (the item trade's party screen filters on a transferable held item) */
        s->option_ok[0] = s->option_ok[1] = gc_gts_allowed(run) >= 2;
    }
    setup_texts(run);
}

static void end_mystery_encounter_leave(gc_run *run)
{
    gc_internal *in = gc_int(run);
    /* PostMysteryEncounterPhase: the outro the encounter set, after its shop and ahead of the next wave */
    if (in->me_post.pending) {
        in->me_post.pending = false;
        gc_rq_push(run, gc_rp(RP_ME_POST, in->me_post.a, in->me_post.b, in->me_post.c));
    }
    in->me_tera_static = 0;
    /* leaveEncounterWithoutBattle -> handleMysteryEncounterVictory pushes MysteryEncounterRewardsPhase and an EggLapsePhase */
    if (run->sys) gc_system_increment_egg_steps(run->sys);
    run->in_battle = false;
    run->mystery_type = run->mystery_tier = -1;
    if (gc_is_new_biome(run, run->wave)) gc_rq_push(run, gc_rp(RP_SELECT_BIOME, 0, 0, 0));
    gc_rq_push(run, gc_rp(RP_NEW_BATTLE, 0, 0, 0));
}

static void init_player_mon(gc_run *run, gc_mon *m, int species, int level)
{
    memset(m, 0, sizeof *m);
    m->b.species = (uint16_t)(species > 0 ? species : SPECIES_ID_BULBASAUR);
    m->b.level = level > 0 ? level : 10;
    m->b.is_player = true;
    m->met_wave = (int16_t)run->wave;
    m->met_level = m->b.level;
    m->met_biome = (int8_t)run->biome;
    m->met_species = m->b.species;
    m->pokeball = POKEBALL_TYPE_POKEBALL;

    for (int i = 0; i < 6; i++) m->b.ivs[i] = 15;
    gc_starter_default_moves(m->b.species, m->b.moves);
    m->b.n_moves = 0;
    for (int i = 0; i < 4; i++) {
        if (m->b.moves[i] > 0) {
            m->b.n_moves++;
            m->b.pp_used[i] = 0;
        }
    }

    pr_reset_summon_data(&m->b);
    pr_reset_turn_data(&m->b);
    pr_calculate_stats(&run->bt, &m->b);
    m->b.hp = m->b.stats[0];
}

/* MysteryEncounter.catchAllowed: the encounters built withCatchAllowed(true) */
static bool me_catch_allowed(int type)
{
    switch (type) {
    case GC_ME_FIGHT_OR_FLIGHT: case GC_ME_TELEPORTING_HIJINKS: case GC_ME_DARK_DEAL: case GC_ME_MYSTERIOUS_CHEST:
    case GC_ME_BERRIES_ABOUND: case GC_ME_SLUMBERING_SNORLAX: case GC_ME_FIERY_FALLOUT: case GC_ME_UNCOMMON_BREED:
    case GC_ME_DANCING_LESSONS:
        return true;
    default:
        return false;
    }
}

static void start_mystery_wild_battle(gc_run *run, int species, int level, bool is_boss, int boss_segments, int omni_boost)
{
    /* the encounter's battle is a BattleType.MYSTERY_ENCOUNTER upstream; here it runs as a wild one, and what a
     * ball may do in it is the encounter's own rule */
    run->me_battle = true;
    gc_int(run)->at_save_point = false;   /* the encounter's one save is the one at its start */
    run->me_catch_allowed = me_catch_allowed(run->mystery_type >= 0 ? run->mystery_type : run->screen.mystery_type);
    run->mystery_type = run->mystery_tier = -1;
    run->in_battle = true;
    run->battle_type = BATTLE_TYPE_WILD;
    int lvl = level > 0 ? level : (int)pr_run_get_max_exp_level(&run->run, run->wave, false);

    if (species <= 0 && !gc_gen_wild(run, lvl)) {
        /* run-core cannot roll a species for this biome and wave: a Rattata of the level stands in, counted, as in newBattle's last resort */
        gc_stub(run, GC_STUB_UNPORTED_ENEMY);
        species = SPECIES_ID_RATTATA;
    }
    if (species > 0) {
        pr_enemy_gen g;
        memset(&g, 0, sizeof g);
        g.id = (uint32_t)floor(pr_rng_real_in_range(&run->run.rng, 0, 4294967296.0));
        g.fusion_species = -1;
        g.friendship = -1;

        gc_mon *m = &run->enemy[0];
        gc_mon_new_enemy(run, m, species, lvl, &g, 0);
        gc_port_enemy_moveset(run, m);
        run->n_enemy = 1;
    }

    gc_mon *m = &run->enemy[0];
    if (is_boss) {
        /* setBoss(true, bossSegments): the encounter's own count */
        m->b.boss_segments = (uint8_t)(boss_segments > 0 ? boss_segments : 2);
        m->b.boss_segment_index = (uint8_t)(m->b.boss_segments - 1);
        m->b.is_boss = true;
        if (omni_boost > 0) {
            for (int k = 1; k <= 6; k++) m->b.stat_stages[k] = (int8_t)omni_boost;
        }
    }
    /* what EncounterPhase does to the enemy party of any battle: passive, stats (a species rolled by gc_gen_wild has none yet), seen flags,
     * its held items and the AI */
    gc_enemy_finish_party(run);
    gc_battle_setup_field(run, true);
    gc_rq_push(run, gc_rp(RP_TURN_INIT, 0, 0, 0));
}

void gc_me_begin_battle(gc_run *run, int type)
{
    run->me_battle = true;
    gc_int(run)->at_save_point = false;   /* the encounter's one save is the one at its start */
    run->me_catch_allowed = me_catch_allowed(type);
    run->mystery_type = run->mystery_tier = -1;
    run->in_battle = true;
    run->battle_type = BATTLE_TYPE_WILD;
    /* disableSwitch: no CheckSwitchPhase */
    const bool ask_switch = run->ask_switch;
    if (gc_int(run)->me_no_switch) run->ask_switch = false;
    gc_int(run)->me_no_switch = false;
    gc_battle_setup_field(run, true);
    run->ask_switch = ask_switch;
    /* CheckSwitchPhase, in the SWITCH style, unless the encounter disabled switching */
    if (run->eng.awaiting_confirm) gc_rq_unshift(run, gc_rp(RP_CHECK_SWITCH, 0, 0, 0));
    gc_rq_push(run, gc_rp(RP_TURN_INIT, 0, 0, 0));
}

/* MysteryEncounterOptionSelectedPhase: the option's code runs in executeWithSeedOffset(.., getSeedOffset() * 500),
 * and the seed offset is wave * 1000 + 512 on an encounter's first option select. The run's RNG is untouched */
static pr_rng me_option_rng(const gc_run *run)
{
    return pr_run_seed_offset_rng(&run->run, (run->wave * 1000 + 512) * 500, NULL);
}

/* setEncounterRewards({guaranteedModifierTypeFuncs: funcs, fillRemaining: false}): the shop the encounter opens
 * once it has left without a battle (MysteryEncounterRewardsPhase -> SelectModifierPhase(0, undefined, settings)) */
static void me_set_shop_funcs(gc_run *run, const char *const *keys, const int *which, int n)
{
    pr_reward_custom *c = &gc_int(run)->reward.me_custom;
    memset(c, 0, sizeof *c);
    for (int i = 0; i < n && i < PR_REWARD_MAX_OPTIONS; i++) c->funcs[c->n_funcs++] = (uint16_t)gc_reward_item_index(keys[which[i]]);
    c->fill_remaining = false;
    c->reroll_multiplier = NAN;
    c->allow_luck_upgrades = true;
}

/* leaveEncounterWithoutBattle after a setEncounterRewards: the shop, then on to the next wave */
static void end_mystery_encounter_shop(gc_run *run)
{
    gc_rq_push(run, gc_rp(RP_SELECT_MODIFIER, 2, 0, 0));
    end_mystery_encounter_leave(run);
}

/* Department Store Sale (src/data/mystery-encounters/encounters/department-store-sale-encounter.ts): every option
 * rolls its shop's items with randSeedInt: 2/2/1 TM tiers, 2/1 Base Stat Booster vs PP Up, 4/1 X item vs Dire Hit,
 * 10/30/20/5 balls */
static void department_store_sale(gc_run *run, int option)
{
    static const char *const keys[] = {"TM_COMMON", "TM_GREAT", "TM_ULTRA", "PP_UP", "BASE_STAT_BOOSTER", "DIRE_HIT",
                                       "TEMP_STAT_STAGE_BOOSTER", "POKEBALL", "GREAT_BALL", "ULTRA_BALL", "ROGUE_BALL"};
    pr_rng r = me_option_rng(run);
    int which[5], n = 0;
    switch (option) {
    case 0:
        for (; n < 5; n++) { const int roll = pr_rng_seed_int(&r, 5, 0); which[n] = roll < 2 ? 0 : roll < 4 ? 1 : 2; }
        break;
    case 1:
        for (; n < 3; n++) which[n] = pr_rng_seed_int(&r, 3, 0) == 0 ? 3 : 4;
        break;
    case 2:
        for (; n < 5; n++) which[n] = pr_rng_seed_int(&r, 5, 0) == 0 ? 5 : 6;
        break;
    default:
        for (; n < 4; n++) { const int roll = pr_rng_seed_int(&r, 65, 0); which[n] = roll < 10 ? 7 : roll < 40 ? 8 : roll < 60 ? 9 : 10; }
        break;
    }
    me_set_shop_funcs(run, keys, which, n);
    end_mystery_encounter_shop(run);
}

/* Shady Vitamin Dealer (src/data/mystery-encounters/encounters/shady-vitamin-dealer-encounter.ts).
 * Picking a Pokemon on the party screen runs the option's onPreOptionPhase callback: updatePlayerMoney(-price) and two
 * generateModifierType(BASE_STAT_BOOSTER), which roll randSeedInt(6) each. The callback fires from the party screen,
 * after the executeWithSeedOffset that wrapped onPreOptionPhase has put the run's RNG back, so they draw from the run's
 * own RNG. The option phase (seed offset * 500, no draws) gives both vitamins to the Pokemon with
 * applyModifierTypeToPlayerPokemon and leaves with leaveEncounterWithoutBattle(true): the heal-only shop, then the
 * post-option phase (seed offset * 2000), then the next wave. */
static void me_update_modifiers(gc_run *run)
{
    /* BattleScene.updateModifiers: virtual stacks reset, every party member's stats calculated again */
    for (int i = 0; i < run->n_items; i++) run->items[i].virtual_stack = 0;
    gc_items_to_battle(run);
    for (int i = 0; i < run->n_party; i++) pr_recalculate_stats(&run->bt, &run->party[i].b);
}

/* applyModifierTypeToPlayerPokemon(pokemon, BASE_STAT_BOOSTER type): an existing stack at its maximum (the IV of the
 * stat) is left alone, else addModifier: a new one is added whatever the maximum (even one of 0: PersistentModifier.add
 * only checks it when it stacks onto an existing one) */
static void me_give_vitamin(gc_run *run, int idx, int stat)
{
    const gc_mon *m = &run->party[idx];
    const gc_item *existing = NULL;
    for (int i = 0; i < run->n_items; i++) {
        const gc_item *it = &run->items[i];
        if (!strcmp(it->key, "BASE_STAT_BOOSTER") && it->arg == stat && it->pokemon_id == m->b.id) existing = it;
    }
    if (existing && existing->stack + existing->virtual_stack >= m->b.ivs[stat]) return;
    if (!existing && (run->n_items >= GC_MAX_ITEMS || run->n_items >= PR_MAX_MODIFIERS)) { gc_stub(run, GC_STUB_REWARD_APPLY); return; }
    gc_item_add(run, "BASE_STAT_BOOSTER", (int16_t)stat, m->b.id, 1);
    me_update_modifiers(run);
}

/* leaveEncounterWithoutBattle(true): MysteryEncounterRewardsPhase puts the heal-only shop (SelectModifierPhase(0,
 * undefined, {fillRemaining: false, rerollMultiplier: -1})) in front of the PostMysteryEncounterPhase, which runs the
 * option's onPostOptionPhase and then queues the next wave */
static void me_leave_with_heal_shop(gc_run *run, bool post, int type, int mon, int option)
{
    gc_rq_push(run, gc_rp(RP_SELECT_MODIFIER, 1, 0, 0));
    if (post) gc_rq_push(run, gc_rp(RP_ME_POST, type, mon, option));
    end_mystery_encounter_leave(run);
}

/* for src/gc_pillar.c */
void gc_me_end_with_shop(gc_run *run) { end_mystery_encounter_shop(run); }

/* for src/gc_fungames.c */
void gc_me_leave_with_heal_shop(gc_run *run) { me_leave_with_heal_shop(run, false, GC_ME_FUN_AND_GAMES, 0, 0); }

void gc_me_leave_with_shop(gc_run *run, const char *key)
{
    const char *keys[1] = {key};
    const int which[1] = {0};
    me_set_shop_funcs(run, keys, which, 1);
    end_mystery_encounter_shop(run);
}

/* Lost at Sea (src/data/mystery-encounters/encounters/lost-at-sea-encounter.ts).
 * Surf and Fly: CanLearnMoveRequirement (default options) as the option's primary requirement. The option is enabled
 * when a Pokemon that is not fainted can learn the move (meetsRequirement filters the party to allowed ones), and the
 * primary Pokemon is the first of the whole party that can, fainted or not (meetsPrimaryRequirementAndPrimaryPokemon-
 * Selected queries getPlayerParty()). Both options give experience to that Pokemon alone: setEncounterExp(id, Lapras'
 * base exp, true), PartyExpPhase in the rewards phase, then leaveEncounterWithoutBattle() (no heal shop).
 * Wander aimlessly: applyDamageToPokemon(floor(maxHp * 25 / 100)) to every Pokemon allowed in battle, then leaves. */
/* the option's primaryPokemon (a storage index, -1 = none): the first of the whole party, fainted or not, whose
 * CanLearnMoveRequirement query passes */
int gc_mystery_primary_pokemon(const gc_run *run, int type, int option)
{
    if (type == GC_ME_AN_OFFER_YOU_CANT_REFUSE) {
        if (option != 1) return -1;
        /* CombinationPokemonRequirement.Some(MoveRequirement, AbilityRequirement): queryParty answers with the FIRST
         * requirement that matches anyone, so a Pokemon with one of the moves wins over every holder of an ability */
        for (int by_move = 1; by_move >= 0; by_move--)
            for (int k = 0; k < run->n_party; k++) {
                const gc_mon *m = &run->party[run->party_order[k]];
                if (!gc_mon_allowed(run, m)) continue;
                if (by_move ? has_extortion_move(m) : has_extortion_ability(m)) return run->party_order[k];
            }
        return -1;
    }
    if (type == GC_ME_FIGHT_OR_FLIGHT || type == GC_ME_SLUMBERING_SNORLAX) {
        /* MoveRequirement(STEALING_MOVES, true): the first Pokemon of the party allowed in battle with one of the moves */
        if (option != (type == GC_ME_FIGHT_OR_FLIGHT ? 1 : 2)) return -1;
        for (int k = 0; k < run->n_party; k++)
            if (has_stealing_move(run, &run->party[run->party_order[k]])) return run->party_order[k];
        return -1;
    }
    if (type == GC_ME_DANCING_LESSONS) {
        /* MoveRequirement(DANCING_MOVES, true): the first Pokemon of the party allowed in battle with a dance move */
        if (option != 2) return -1;
        for (int k = 0; k < run->n_party; k++)
            if (gc_dance_has_move(run, &run->party[run->party_order[k]])) return run->party_order[k];
        return -1;
    }
    if (type == GC_ME_PART_TIMER || type == GC_ME_UNCOMMON_BREED) {
        if (option != 2) return -1;
        for (int k = 0; k < run->n_party; k++)
            if (has_charming_move(run, &run->party[run->party_order[k]])) return run->party_order[k];
        return -1;
    }
    if (type != GC_ME_LOST_AT_SEA || option < 0 || option > 1 || !lost_at_sea_move_ok(run, option)) return -1;
    const int move = option == 0 ? MOVE_ID_SURF : MOVE_ID_FLY;
    for (int k = 0; k < run->n_party; k++)
        if (gc_can_learn_move(&run->party[run->party_order[k]], move)) return run->party_order[k];
    return -1;
}

static void lost_at_sea(gc_run *run, int option)
{
    if (option < 2) {
        const int primary = gc_mystery_primary_pokemon(run, GC_ME_LOST_AT_SEA, option);
        if (primary >= 0) {
            pr_exp_party pp;
            const uint32_t id = run->party[primary].b.id;
            gc_exp_party_build(run, &pp, &id, 1);
            pp.trainer_battle = false;
            pp.me_exp_multiplier = 1.0;   /* isBattleMysteryEncounter(): the encounter's expMultiplier, 1 */
            gc_exp_party_queue(run, &pp, gc_form(SPECIES_ID_LAPRAS, 0)->base_exp, true);
        }
    } else {
        for (int i = 0; i < run->n_party; i++)
            if (gc_mon_allowed(run, &run->party[i])) me_apply_damage(run, &run->party[i], (int)floor(run->party[i].b.stats[0] * 0.25));
    }
    end_mystery_encounter_leave(run);
}

/* Field Trip (src/data/mystery-encounters/encounters/field-trip-encounter.ts).
 * The three options differ in the move category they ask for (physical, special, status). Each one's onPreOptionPhase
 * opens the party screen (no filter: any Pokemon, fainted or not) and then the Pokemon's moves; choosing one runs
 * pokemonAndMoveChosen: a move of the asked category is correct, and sets the experience of that Pokemon alone (base 100,
 * scaled by the wave); a wrong one sets 50 for the whole party. The option phase then, for a correct move, sets the shop
 * (guaranteedModifierTypeOptions, five fixed items, no fill) and leaves without the heal shop; for a wrong one leaves with
 * leaveEncounterWithoutBattle(true): the heal-only shop. The experience phases come first either way.
 * b = the Pokemon (a storage index), c = the move slot; the app has no party/move screen for encounters yet, so a b or c
 * out of range is read as the first Pokemon of the party and the first move. */
static void field_trip(gc_run *run, int option, int b, int c)
{
    static const int category[3] = {MOVE_CATEGORY_PHYSICAL, MOVE_CATEGORY_SPECIAL, MOVE_CATEGORY_STATUS};
    const int mon = b >= 0 && b < run->n_party ? b : run->party_order[0];
    const gc_mon *m = &run->party[mon];
    const int slot = c >= 0 && c < m->b.n_moves ? c : 0;
    const bool correct = m->b.n_moves > 0 && pr_moves[m->b.moves[slot]].category == category[option];
    uint32_t ids[PR_MAX_PARTY] = {0};
    int n_ids = 0;
    if (correct) ids[n_ids++] = m->b.id;
    else for (int k = 0; k < run->n_party; k++) ids[n_ids++] = run->party[run->party_order[k]].b.id;
    {
        pr_exp_party pp;
        gc_exp_party_build(run, &pp, ids, n_ids);
        pp.trainer_battle = false;
        pp.me_exp_multiplier = 1.0;   /* isBattleMysteryEncounter(): the encounter's expMultiplier, 1 */
        gc_exp_party_queue(run, &pp, correct ? 100 : 50, true);
    }
    if (!correct) {
        me_leave_with_heal_shop(run, false, GC_ME_FIELD_TRIP, 0, option);
        return;
    }
    static const struct { int item, stat; } shops[3][5] = {
        {{PR_ITEM_TEMP_STAT_STAGE_BOOSTER, STAT_ATK}, {PR_ITEM_TEMP_STAT_STAGE_BOOSTER, STAT_DEF}, {PR_ITEM_TEMP_STAT_STAGE_BOOSTER, STAT_SPD},
         {PR_ITEM_DIRE_HIT, -1}, {PR_ITEM_RARER_CANDY, -1}},
        {{PR_ITEM_TEMP_STAT_STAGE_BOOSTER, STAT_SPATK}, {PR_ITEM_TEMP_STAT_STAGE_BOOSTER, STAT_SPDEF}, {PR_ITEM_TEMP_STAT_STAGE_BOOSTER, STAT_SPD},
         {PR_ITEM_DIRE_HIT, -1}, {PR_ITEM_RARER_CANDY, -1}},
        {{PR_ITEM_TEMP_STAT_STAGE_BOOSTER, STAT_ACC}, {PR_ITEM_TEMP_STAT_STAGE_BOOSTER, STAT_SPD}, {PR_ITEM_GREAT_BALL, -1},
         {PR_ITEM_IV_SCANNER, -1}, {PR_ITEM_RARER_CANDY, -1}}};
    pr_reward_custom *cs = &gc_int(run)->reward.me_custom;
    memset(cs, 0, sizeof *cs);
    pr_reward_ctx *ctx = gc_reward_ctx(run);
    for (int k = 0; k < 5; k++) cs->options[cs->n_options++] = pr_reward_pregen_option(ctx, shops[option][k].item, shops[option][k].stat);
    cs->fill_remaining = false;
    cs->reroll_multiplier = NAN;
    cs->allow_luck_upgrades = true;
    end_mystery_encounter_shop(run);
}

/* Part Timer (src/data/mystery-encounters/encounters/part-timer-encounter.ts).
 * Delivery work (option 1) is paid by the Pokemon's Speed, Strong Work (option 2) by its HP, Attack and Defense, against
 * a baseline Pokemon of the same level (Math.min(Math.max(2.5 * (1 + percentDiff), 1), 4) times the wave's money);
 * Assist with Sales (option 3, needs a Pokemon allowed in battle with a charming move: the first one in the party) always
 * pays 2.5. The party screen's callback (outside any seed offset: nothing is drawn) works the multiplier out, takes every
 * move of the Pokemon down to 2 PP at most and sets its experience (100, alone); the option phase pays the money (Amulet
 * Coin counted) with the messages, sets the shop (fillRemaining: true, the rolled items) and leaves without a heal shop.
 * The experience phase comes before the shop. b = the Pokemon (a storage index): one the filter refuses is taken as the first
 * that passes (the app has no party screen for encounters yet). */
double gc_part_timer_multiplier(const gc_mon *m, int option)
{
    const double level = m->b.level;
    if (option == 0) {
        const double baseline = floor((2 * 90 + 16) * level * 0.01) + 5;
        const double percent_diff = (m->b.stats[STAT_SPD] - baseline) / baseline;
        return fmin(fmax(2.5 * (1 + percent_diff), 1), 4);
    }
    if (option == 1) {
        const double baseline_hp = floor((2 * 75 + 16) * level * 0.01) + level + 10;
        const double baseline_atk_def = floor((2 * 75 + 16) * level * 0.01) + 5;
        const double baseline = baseline_hp + 1.5 * (baseline_atk_def * 2);
        const double strongest = m->b.stats[STAT_HP] + 1.5 * (m->b.stats[STAT_ATK] + m->b.stats[STAT_DEF]);
        const double percent_diff = (strongest - baseline) / baseline;
        return fmin(fmax(2.5 * (1 + percent_diff), 1), 4);
    }
    return 2.5;
}

static void part_timer(gc_run *run, int option, int b)
{
    int mon = -1;
    double multiplier = 2.5;
    if (option == 2) {
        mon = gc_mystery_primary_pokemon(run, GC_ME_PART_TIMER, 2);
    } else {
        mon = gc_mystery_pick_ok(run, GC_ME_PART_TIMER, option, b) ? b : -1;
        for (int i = 0; mon < 0 && i < run->n_party; i++) if (gc_mystery_pick_ok(run, GC_ME_PART_TIMER, option, i)) mon = i;
    }
    if (mon < 0) { end_mystery_encounter_leave(run); return; }
    gc_mon *m = &run->party[mon];
    multiplier = gc_part_timer_multiplier(m, option);
    for (int k = 0; k < m->b.n_moves; k++) {
        if (m->b.moves[k] <= 0) continue;
        const int new_pp_used = gc_move_max_pp(&m->b, k) - 2;
        if (m->b.pp_used[k] < new_pp_used) m->b.pp_used[k] = (uint8_t)new_pp_used;
    }
    {
        pr_exp_party pp;
        const uint32_t id = m->b.id;
        gc_exp_party_build(run, &pp, &id, 1);
        pp.trainer_battle = false;
        pp.me_exp_multiplier = 1.0;   /* isBattleMysteryEncounter(): the encounter's expMultiplier, 1 */
        gc_exp_party_queue(run, &pp, 100, true);
    }
    const pr_msg_arg name = pr_arg_pokemon_name(&run->bt, "selectedPokemon", &m->b);
    gc_ev_msg(run, multiplier > 2.5 || option == 2 ? "mysteryEncounters/partTimer:jobCompleteGood" : "mysteryEncounters/partTimer:jobCompleteBad", 1, name);
    double amount = pr_run_get_wave_money_amount(run->wave, multiplier);
    for (int i = 0; i < run->n_items; i++)
        if (!strcmp(run->items[i].key, "AMULET_COIN")) amount += floor(amount * 0.2 * run->items[i].stack);
    run->money = fmin(fmax(run->money + amount, 0.0), 9007199254740991.0);
    gc_ev_msg(run, "mysteryEncounterMessages:receiveMoney", 1, pr_arg_int("amount", (int32_t)amount));
    gc_ev_msg(run, "mysteryEncounters/partTimer:pokemonTired", 1, name);
    pr_reward_custom *cs = &gc_int(run)->reward.me_custom;
    memset(cs, 0, sizeof *cs);
    cs->fill_remaining = true;
    cs->reroll_multiplier = NAN;
    cs->allow_luck_upgrades = true;
    end_mystery_encounter_shop(run);
}

/* removePokemonFromPlayerParty(pokemon): out of party[] and of the party order; the storage behind it moves down, so a
 * storage index held across the call (an event, a choice) is stale */
void gc_party_remove(gc_run *run, int idx)
{
    if (idx < 0 || idx >= run->n_party) return;
    int w = 0;
    for (int k = 0; k < run->n_party; k++) {
        if (run->party_order[k] == idx) continue;
        run->party_order[w++] = (int8_t)(run->party_order[k] > idx ? run->party_order[k] - 1 : run->party_order[k]);
    }
    for (int i = idx; i < run->n_party - 1; i++) run->party[i] = run->party[i + 1];
    memset(&run->party[run->n_party - 1], 0, sizeof run->party[0]);
    run->n_party--;
    run->party_order[run->n_party] = 0;
}

/* Array.prototype.splice(index, 1) on the item list: a negative index counts from the end, one past it removes nothing */
static void js_splice_one(gc_run *run, int index)
{
    if (index < 0) { index += run->n_items; if (index < 0) index = 0; }
    if (index < run->n_items) gc_item_remove_at(run, index);
}

/* BattleScene.updateModifiers(true), the part that prunes the list: a held item whose holder is not in the party (or
 * an enemy) any more is dropped. The loop splices at m-- and then checks the SAME item again for a species it needs
 * (EvoTrackerModifier.getSpecies(): Gimmighoul's tracker): a missing holder fails that too, and that second splice
 * lands one place earlier (the last item when the dropped one was first) */
static void me_prune_items(gc_run *run)
{
    for (int m = 0; m < run->n_items; m++) {
        if (m < 0) continue;   /* modifiers[-1] is undefined: neither check applies */
        const gc_item it = run->items[m];
        if (it.pokemon_id == 0) continue;
        const gc_mon *holder = NULL;
        for (int i = 0; i < run->n_party; i++) if (run->party[i].b.id == it.pokemon_id) holder = &run->party[i];
        const bool tracker = !strcmp(it.key, "EVOLUTION_TRACKER_GIMMIGHOUL");
        if (!holder) {
            js_splice_one(run, m--);
            if (tracker) js_splice_one(run, m--);
        } else if (tracker && holder->b.species != SPECIES_ID_GIMMIGHOUL && holder->b.fusion_species != SPECIES_ID_GIMMIGHOUL) {
            js_splice_one(run, m--);
        }
    }
}

/* An Offer You Can't Refuse (src/data/mystery-encounters/encounters/an-offer-you-cant-refuse-encounter.ts).
 * onInit: the strongest Pokemon (the highest sum of its six stats, fainted ones too, the one nearer the front of the
 * party on a tie) and its price, the wave's money times max(3 * starter cost of its first stage (1 when it has none),
 * 10). Sell: the price is paid (with its message) and the Pokemon leaves the party (its held items stay in the item list
 * until the next updateModifiers prunes them), the Shiny Charm is given by a ModifierRewardPhase unshifted ahead of the
 * rewards phase, and the heal-only shop follows. Extort (needs the Some(extortion move, extortion ability) Pokemon):
 * the price is paid, Liepard's base experience goes to that Pokemon alone (before the shop), then the heal-only shop.
 * Leave: the heal-only shop. Nothing draws from the RNG. */
int gc_offer_terms(const gc_run *run, double *price)
{
    int best = -1;
    int best_total = 0;
    for (int k = 0; k < run->n_party; k++) {
        const gc_mon *m = &run->party[run->party_order[k]];
        if (!pr_challenge_allowed(&run->bt, &m->b)) continue;   /* getHighestStatTotalPlayerPokemon(isAllowed true, isFainted true) */
        int total = 0;
        for (int j = 0; j < 6; j++) total += m->b.stats[j];
        if (best < 0 || best_total < total) { best = run->party_order[k]; best_total = total; }
    }
    if (best < 0) return -1;
    if (price) {
        const int cost = gc_starter_cost(gc_root_species(run->party[best].b.species));
        const double starter_value = cost >= 0 ? cost : 1;
        const double multiplier = fmax((30 / 10) * starter_value, 10);
        *price = pr_run_get_wave_money_amount(run->wave, multiplier);
    }
    return best;
}

static void an_offer_you_cant_refuse(gc_run *run, int option)
{
    if (option == 2) {
        me_leave_with_heal_shop(run, false, GC_ME_AN_OFFER_YOU_CANT_REFUSE, 0, option);
        return;
    }
    double price = 0;
    const int strongest = gc_offer_terms(run, &price);
    if (strongest < 0) { end_mystery_encounter_leave(run); return; }
    if (option == 1) {
        const int primary = gc_mystery_primary_pokemon(run, GC_ME_AN_OFFER_YOU_CANT_REFUSE, 1);
        run->money = fmin(fmax(run->money + price, 0.0), 9007199254740991.0);
        gc_ev_msg(run, "mysteryEncounterMessages:receiveMoney", 1, pr_arg_int("amount", (int32_t)price));
        if (primary >= 0) {
            pr_exp_party pp;
            const uint32_t id = run->party[primary].b.id;
            gc_exp_party_build(run, &pp, &id, 1);
            pp.trainer_battle = false;
            pp.me_exp_multiplier = 1.0;   /* isBattleMysteryEncounter(): the encounter's expMultiplier, 1 */
            gc_exp_party_queue(run, &pp, gc_form(SPECIES_ID_LIEPARD, 0)->base_exp, true);
        }
        me_leave_with_heal_shop(run, false, GC_ME_AN_OFFER_YOU_CANT_REFUSE, 0, option);
        return;
    }
    run->money = fmin(fmax(run->money + price, 0.0), 9007199254740991.0);
    gc_ev_msg(run, "mysteryEncounterMessages:receiveMoney", 1, pr_arg_int("amount", (int32_t)price));
    gc_party_remove(run, strongest);
    me_prune_items(run);
    me_update_modifiers(run);
    gc_rphase reward = gc_rp(RP_MODIFIER_REWARD, 0, 0, 0);
    reward.key = "SHINY_CHARM";
    gc_rq_unshift(run, reward);
    me_leave_with_heal_shop(run, false, GC_ME_AN_OFFER_YOU_CANT_REFUSE, 0, option);
}

static void shady_vitamin_dealer(gc_run *run, int option, int b)
{
    if (option == 2) {   /* leave with nothing: no exp, no rewards */
        me_leave_with_heal_shop(run, false, GC_ME_SHADY_VITAMIN_DEALER, 0, option);
        return;
    }
    /* the Pokemon of the party screen; the screen would not let a Pokemon the filter refuses be picked, so a refused
     * one (the app has no party screen for encounters yet) is taken as the first that passes */
    int mon = gc_mystery_pick_ok(run, GC_ME_SHADY_VITAMIN_DEALER, option, b) ? b : -1;
    for (int i = 0; mon < 0 && i < run->n_party; i++) if (gc_mystery_pick_ok(run, GC_ME_SHADY_VITAMIN_DEALER, option, i)) mon = i;
    const double price = pr_run_get_wave_money_amount(run->wave, option == 0 ? 1.5 : 5.0);
    run->money = fmin(fmax(run->money - price, 0.0), 9007199254740991.0);
    gc_ev_msg(run, "mysteryEncounterMessages:paidMoney", 1, pr_arg_int("amount", (int32_t)price));
    const int first = pr_rng_seed_int(&run->run.rng, 6, 0);
    const int second = pr_rng_seed_int(&run->run.rng, 6, 0);
    static const char *const vitamin_names[] = {
        "modifierType:BaseStatBoosterItem.hp_up", "modifierType:BaseStatBoosterItem.protein",
        "modifierType:BaseStatBoosterItem.iron", "modifierType:BaseStatBoosterItem.calcium",
        "modifierType:BaseStatBoosterItem.zinc", "modifierType:BaseStatBoosterItem.carbos"
    };
    gc_ev_msg(run, "mysteryEncounters/shadyVitaminDealer:option.selected", 3,
              pr_arg_pokemon_name(&run->bt, "selectedPokemon", &run->party[mon].b),
              pr_arg_key("boost1", vitamin_names[first]), pr_arg_key("boost2", vitamin_names[second]));
    me_give_vitamin(run, mon, first);
    me_give_vitamin(run, mon, second);
    me_leave_with_heal_shop(run, true, GC_ME_SHADY_VITAMIN_DEALER, mon, option);
}

/* The Pokemon Salesman (src/data/mystery-encounters/encounters/the-pokemon-salesman-encounter.ts).
 * onInit, in executeWithSeedOffset(.., wave) (the run's RNG is untouched, and what it rolls is the same every time it is
 * worked out again): getSalesmanSpeciesOffer() = getRandomSpeciesByStarterCost([0, 5], the Paradox Pokemon, undefined,
 * false, false, false), up to five more offers while the species has no hidden ability, randSeedInt(100); a 0, or no
 * hidden ability and no event species (timed events are out), makes it a shiny Magikarp, else the species rolls its
 * hidden ability. The price is the wave's money times 4 * max(starter cost, 2.5) / 5, always times 4 for a shiny, and a
 * shiny that isn't an event species goes back to its first ability. The Pokemon is a PlayerPokemon of level 5.
 * Buying: the price comes off (no message), catchPokemon(.., isObtain) takes the Pokemon (see gc_catch_start: RP_CATCH
 * with c = 1), then leaveEncounterWithoutBattle(true): the heal-only shop. Leaving is the same without the Pokemon.
 * The moveset (generateAndPopulateMoveset, the last thing onInit rolls) is the stand-in's, not upstream's. */
static bool is_paradox(int id)
{
    switch (id) {
    case SPECIES_ID_GREAT_TUSK: case SPECIES_ID_SCREAM_TAIL: case SPECIES_ID_BRUTE_BONNET: case SPECIES_ID_FLUTTER_MANE:
    case SPECIES_ID_SLITHER_WING: case SPECIES_ID_SANDY_SHOCKS: case SPECIES_ID_ROARING_MOON: case SPECIES_ID_WALKING_WAKE:
    case SPECIES_ID_GOUGING_FIRE: case SPECIES_ID_RAGING_BOLT: case SPECIES_ID_IRON_TREADS: case SPECIES_ID_IRON_BUNDLE:
    case SPECIES_ID_IRON_HANDS: case SPECIES_ID_IRON_JUGULIS: case SPECIES_ID_IRON_MOTH: case SPECIES_ID_IRON_THORNS:
    case SPECIES_ID_IRON_VALIANT: case SPECIES_ID_IRON_LEAVES: case SPECIES_ID_IRON_BOULDER: case SPECIES_ID_IRON_CROWN:
        return true;
    default:
        return false;
    }
}

/* getRandomSpeciesByStarterCost([0, 5], NON_LEGEND_PARADOX_POKEMON, undefined, false, false, false): the starters in id
 * order (getAllStarters), the tier range widened while it holds none, randSeedInt(length) for the index, then
 * Phaser.Math.RND.shuffle (frac() * (i + 1) from the end) and the species at that index */
static int salesman_species_offer(pr_rng *r)
{
    uint16_t pool[GC_MAX_SPECIES_ID + 1], list[GC_MAX_SPECIES_ID + 1];
    uint8_t cost[GC_MAX_SPECIES_ID + 1];
    int n = 0, len = 0, min = 0, max = 5;
    for (int i = 0; i < gc_starter_cost_count && n <= GC_MAX_SPECIES_ID; i++) {
        const int id = gc_starter_costs[i].id;
        const pr_species_gen *sg = gc_species_gen(id);
        if (!sg || is_paradox(id) || sg->sub_legendary || sg->legendary || sg->mythical) continue;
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

bool gc_salesman_offer(gc_run *run, gc_mon *mon, double *price)
{
    pr_rng r = pr_run_seed_offset_rng(&run->run, run->wave, NULL);
    int species = salesman_species_offer(&r);
    const pr_species_gen *sg = gc_species_gen(species);
    for (int tries = 0; sg && !sg->has_hidden && tries < 5; tries++) {
        species = salesman_species_offer(&r);
        sg = gc_species_gen(species);
    }
    const int roll = pr_rng_seed_int(&r, 100, 0);
    int form = 0, shiny = -1;
    if (roll == 0 || !sg || !sg->has_hidden) {
        species = SPECIES_ID_MAGIKARP;
        form = -1;
        shiny = 1;
    }
    if (!gc_mon_roll_player(run, &r, mon, species, 5, 2, form, shiny)) return false;
    /* pokemon.generateAndPopulateMoveset(): the offer's own moveset, on the same offset RNG, before a shiny's ability flips back (the generator
     * reads it) and before calculateStats (the constructor's stats are the ones it reads, as in Weird Dream). A player's Pokemon: the pools of a
     * trainer's, no egg moves, no Tera. The old stand-in (the last four level moves) stays only for what the generator refuses. */
    if (!gc_generate_moveset_player(run, &r, mon, NULL)) gc_port_enemy_moveset(run, mon);

    const int tier = gc_starter_cost(species);
    double multiplier = 4.0 * (fmax(tier, 2.5) / 5);
    if (mon->b.shiny) {
        multiplier = 4.0;
        mon->ability_index = 0;
        mon->b.base_ability = mon->b.ability = (uint16_t)gc_form_ability(species, gc_form(species, mon->b.form), 0);
    }
    *price = pr_run_get_wave_money_amount(run->wave, multiplier);
    return true;
}

static void the_pokemon_salesman(gc_run *run, int option)
{
    gc_mon mon;
    double price = 0;
    if (option != 0 || !gc_salesman_offer(run, &mon, &price)) {
        me_leave_with_heal_shop(run, false, GC_ME_THE_POKEMON_SALESMAN, 0, option);
        return;
    }
    run->money = fmin(fmax(run->money - price, 0.0), 9007199254740991.0);
    /* data.player = false; data.toPokemon(): the Pokemon as an enemy, which catchPokemon then adds to the party */
    run->enemy[0] = mon;
    run->n_enemy = 1;
    gc_int(run)->thrown_ball = POKEBALL_TYPE_POKEBALL;
    gc_rq_unshift(run, gc_rp(RP_CATCH, 0, 0, 1));
    me_leave_with_heal_shop(run, false, GC_ME_THE_POKEMON_SALESMAN, 0, option);
}

/* PostMysteryEncounterPhase: the option's onPostOptionPhase in executeWithSeedOffset(.., getSeedOffset() * 2000). The
 * setEncounterExp(.., 100) both options end with only sets doEncounterExp; MysteryEncounterRewardsPhase has already
 * run by then and nothing calls it afterwards, so the experience is never given (traced in the producer) */
void gc_mystery_post(gc_run *run, const gc_rphase *p)
{
    if (p->a == GC_ME_THE_EXPERT_POKEMON_BREEDER) { gc_breeder_outro(run, p); return; }
    if (p->a == GC_ME_BUG_TYPE_SUPERFAN) { gc_superfan_outro(run); return; }
    if (p->a == GC_ME_A_TRAINERS_TEST) { gc_trtest_outro(run, p); return; }
    if (p->a != GC_ME_SHADY_VITAMIN_DEALER || p->b < 0 || p->b >= run->n_party) return;
    gc_mon *m = &run->party[p->b];
    if (p->c == 1) {
        gc_ev_msg(run, "mysteryEncounters/shadyVitaminDealer:noBadEffects", 0);
        return;
    }
    me_apply_damage(run, m, (int)floor(m->b.stats[0] / 2.0));
    /* the nature is drawn until it differs from Pokemon.nature, the base one (not a Mint's), and set as the custom one */
    pr_rng r = pr_run_seed_offset_rng(&run->run, (run->wave * 1000 + 512) * 2000, NULL);
    const int current = m->has_custom_nature ? m->base_nature : m->b.nature;
    int nature = pr_rng_seed_int(&r, 25, 0);
    while (nature == current) nature = pr_rng_seed_int(&r, 25, 0);
    if (!m->has_custom_nature) m->base_nature = m->b.nature;
    m->has_custom_nature = true;
    m->b.nature = (uint8_t)nature;
    gc_items_to_battle(run);
    pr_recalculate_stats(&run->bt, &m->b);
    gc_ev_msg(run, "mysteryEncounters/shadyVitaminDealer:cheapSideEffects", 2,
              pr_arg_pokemon_name(&run->bt, "selectedPokemon", &m->b), pr_arg_key("newNature", gc_nature_key(nature)));
}

bool gc_mystery_execute(gc_run *run, int option, int b, int c, const char **why, bool *ok)
{
    if (option < 0 || option >= run->screen.n_options || !run->screen.option_ok[option]) {
        *why = "option not allowed";
        *ok = false;
        return false;
    }
    *ok = true;
    const int type = run->mystery_type >= 0 ? run->mystery_type : run->screen.mystery_type;

    switch (type) {
    case GC_ME_PILLAR_MEN:
        gc_pillar_execute(run, option);
        return true;

    case GC_ME_TONIO:
        if (option == 0 && !gc_tonio_pick_ok(run, option, b)) { *why = "no such Pokemon"; *ok = false; return false; }
        gc_tonio_execute(run, option, option == 0 ? b : -1);
        return true;

    case GC_ME_JOBIN:
        if (option == GC_JOBIN_OWN && !gc_jobin_pick_ok(run, option, b)) { *why = "no such Pokemon"; *ok = false; return false; }
        gc_jobin_execute(run, option, option == GC_JOBIN_OWN ? b : -1);
        return true;

    case GC_ME_DARBY:
        if (option == GC_DARBY_STANDARD && !gc_darby_pick_ok(run, option, b)) { *why = "no such Pokemon"; *ok = false; return false; }
        gc_darby_execute(run, option, option == GC_DARBY_STANDARD ? b : -1);
        return true;

    case GC_ME_MYSTERIOUS_CHALLENGERS:
        gc_mc_execute(run, option);
        return true;

    case GC_ME_MYSTERIOUS_CHEST:
        gc_chest_execute(run, option);
        return true;

    case GC_ME_DARK_DEAL:
        gc_dark_deal_execute(run, option);
        return true;

    case GC_ME_FIGHT_OR_FLIGHT:
        gc_fof_execute(run, option);
        return true;

    case GC_ME_SLUMBERING_SNORLAX:
        gc_snorlax_execute(run, option);
        return true;

    case GC_ME_TRAINING_SESSION:
        gc_training_execute(run, option, b, c);
        return true;

    case GC_ME_DEPARTMENT_STORE_SALE:
        department_store_sale(run, option);
        return true;

    case GC_ME_SHADY_VITAMIN_DEALER:
        shady_vitamin_dealer(run, option, b);
        return true;

    case GC_ME_FIELD_TRIP:
        field_trip(run, option, b, c);
        return true;

    case GC_ME_SAFARI_ZONE:
        /* the Safari Zone (src/gc_safari.c): the entry, then the minigame's four actions on screens of their own */
        return gc_safari_execute(run, option);

    case GC_ME_LOST_AT_SEA:
        lost_at_sea(run, option);
        return true;

    case GC_ME_FIERY_FALLOUT:
        gc_fiery_execute(run, option);
        return true;

    case GC_ME_THE_STRONG_STUFF:
        gc_strong_execute(run, option);
        return true;

    case GC_ME_THE_POKEMON_SALESMAN:
        the_pokemon_salesman(run, option);
        return true;

    case GC_ME_AN_OFFER_YOU_CANT_REFUSE:
        an_offer_you_cant_refuse(run, option);
        return true;

    case GC_ME_DELIBIRDY:
        /* Delibird-y (src/gc_delibirdy.c); a rejected pick leaves the screen as it was */
        if (!gc_delibirdy_execute(run, option, b, c, why)) { *ok = false; return false; }
        return true;

    case GC_ME_ABSOLUTE_AVARICE:
        gc_avarice_execute(run, option);
        return true;

    case GC_ME_A_TRAINERS_TEST:
        gc_trtest_execute(run, option);
        return true;

    case GC_ME_TRASH_TO_TREASURE:
        gc_trash_execute(run,option);
        return true;

    case GC_ME_BERRIES_ABOUND:
        gc_berries_execute(run, option);
        return true;

    case GC_ME_CLOWNING_AROUND:
        gc_clown_execute(run, option);
        return true;

    case GC_ME_PART_TIMER:
        part_timer(run, option, b);
        return true;

    case GC_ME_DANCING_LESSONS:
        if (!gc_dance_execute(run, option, b, c)) {
            *why = "pick not allowed";
            *ok = false;
            return false;
        }
        return true;

    case GC_ME_WEIRD_DREAM:
        /* the transformation (option 0), the fight against the alternate team (option 1) and refusing it (option 2): src/gc_weird.c */
        gc_weird_execute(run, option);
        return true;

    case GC_ME_THE_WINSTRATE_CHALLENGE:
        gc_winstrate_execute(run, option);
        return true;

    case GC_ME_TELEPORTING_HIJINKS:
        gc_teleport_execute(run, option);
        return true;

    case GC_ME_BUG_TYPE_SUPERFAN:
        /* the fight (the Bug-type move tutor after the win is not ported yet), Show Your Bug-types and Gift a Bug Item (src/gc_superfan.c); a rejected pick leaves the screen as it was */
        if (!gc_superfan_execute(run, option, b, c, why)) { *ok = false; return false; }
        return true;

    case GC_ME_FUN_AND_GAMES:
        /* the minigame (src/gc_fungames.c), or "Leave": no rewards and no experience, but the heal-only shop */
        if (option == 0) gc_fg_start(run, b);
        else gc_me_leave_with_heal_shop(run);
        return true;

    case GC_ME_UNCOMMON_BREED:
        gc_breed_execute(run, option);
        return true;

    case GC_ME_GLOBAL_TRADE_SYSTEM:
        /* the Global Trade System (src/gc_gts.c); a rejected pick leaves the screen as it was */
        if (!gc_gts_execute(run, option, b, c, why)) { *ok = false; return false; }
        return true;

    case GC_ME_THE_EXPERT_POKEMON_BREEDER:
        gc_breeder_execute(run, option);
        return true;

    default:
        end_mystery_encounter_leave(run);
        return true;
    }
}

/* the mystery-encounter internals the Global Trade System (src/gc_gts.c) shares */
pr_rng gc_me_option_rng(const gc_run *run) { return me_option_rng(run); }
void gc_me_prune_items(gc_run *run) { me_prune_items(run); }
void gc_me_update_modifiers(gc_run *run) { me_update_modifiers(run); }
void gc_me_end_shop(gc_run *run) { end_mystery_encounter_shop(run); }
void gc_me_apply_damage(const gc_run *run, gc_mon *m, int damage) { me_apply_damage(run, m, damage); }

void gc_me_leave(gc_run *run) { end_mystery_encounter_leave(run); }
void gc_me_give_vitamin(gc_run *run, int idx, int stat) { if (idx >= 0 && idx < run->n_party && stat >= 0 && stat < 6) me_give_vitamin(run, idx, stat); }

void gc_me_add_start_effect(gc_run *run, int source, int target, int move)
{
    gc_internal *in = gc_int(run);
    if (in->n_me_start >= 4) return;
    in->me_start[in->n_me_start].source = (int8_t)source;
    in->me_start[in->n_me_start].target = (int8_t)target;
    in->me_start[in->n_me_start].move = (uint16_t)move;
    in->me_start[in->n_me_start].use_mode = MOVE_USE_MODE_IGNORE_PP;
    in->n_me_start++;
}

/* handleMysteryEncounterVictory for a fight whose option set rewards (setEncounterRewards): the battle's end, then the shop it set */
void gc_me_win_rewards(gc_run *run)
{
    gc_internal *in = gc_int(run);
    in->me_reward.active = false;
    gc_rq_push(run, gc_rp(RP_BATTLE_END, 1, 0, 0));
    if (in->me_reward.before) gc_rq_push(run, gc_rp(RP_ME_BEFORE_REWARDS, 0, 0, 0));   /* the callback setEncounterRewards was given */
    pr_reward_custom *c = &in->reward.me_custom;
    memset(c, 0, sizeof *c);
    if (in->me_reward.has_item) c->options[c->n_options++] = in->me_reward.item;
    for (int i = 0; i < in->me_reward.n_more && c->n_options < PR_REWARD_MAX_OPTIONS; i++) c->options[c->n_options++] = in->me_reward.more[i];
    if (in->me_reward.func >= 0) c->funcs[c->n_funcs++] = (uint16_t)in->me_reward.func;
    c->n_tiers=in->me_reward.n_tiers;
    for(int i=0;i<c->n_tiers;i++)c->tiers[i]=in->me_reward.tiers[i];
    c->fill_remaining = in->me_reward.fill;
    c->reroll_multiplier = NAN;
    c->allow_luck_upgrades = true;
    end_mystery_encounter_shop(run);
}

/* setEncounterExp(primary.id, baseExp, useWaveIndexMultiplier), the experience the Pokemon alone gets in the rewards phase */
void gc_me_exp_value(gc_run *run, int primary, double base_exp, bool use_wave_multiplier)
{
    pr_exp_party pp;
    const uint32_t id = run->party[primary].b.id;
    gc_exp_party_build(run, &pp, &id, 1);
    pp.trainer_battle = false;
    pp.me_exp_multiplier = 1.0;   /* isBattleMysteryEncounter(): the encounter's expMultiplier, 1 */
    gc_exp_party_queue(run, &pp, base_exp, use_wave_multiplier);
}

/* setEncounterExp(primary.id, species.baseExp) (useWaveIndexMultiplier) */
void gc_me_steal_exp(gc_run *run, int primary, int species)
{
    gc_me_exp_value(run, primary, gc_form(species, 0)->base_exp, true);
}

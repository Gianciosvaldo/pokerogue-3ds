/* generateMoveset (src/ai/ai-moveset-gen.ts @ 8555c08) for wild Pokemon and the
 * guarded fresh-trainer constructor domain below:
 * bosses, including fusions with their natural passive, are supported. This is what
 * every Pokemon of a mystery encounter (the Global Trade System's, the Salesman's, the Dark Deal boss) is made with. A boss adds
 * to the steps below: its pool drops a move that a better move of the pool makes redundant (SUPERCEDED_MOVES), then Pain Split,
 * the self-KO moves, the doubles-only moves in singles, the level-based denylist from level 70, the moves of the offensive
 * category its species must not use, weather or terrain setters when its ability or passive sets one and status moves under
 * Gorilla Tactics (and when that leaves nothing, the unfiltered pool again without the soft blocklists); its weights are raised
 * to 2 instead of 1.6; and a boss has its passive, whose attributes act after its ability's wherever the generator reads
 * abilities. Classic trainers also use their ordered TM pool and caps, egg moves where the trainer's config allows them (bosses), trainer
 * blocklists, weight adjustments and remaining-slot type diversity. Instant Tera (the config's own slots) is handled; so are the rivals' own signature moves (FORCED_RIVAL_SIGNATURE_MOVES). Power-table queries
 * include the resolved move type so an active type-changing
 * ability can affect a type-conditional passive. Explicit passive overrides on fusions remain outside this owner.
 *
 * Step by step, with the order upstream draws from the RNG:
 *  1. the level pool: getLevelMoves({startingLevel: 1, includeEvolutionMoves, includePrevolutionMoves}) in its own order, up
 *     to the Pokemon's level, each move once, unimplemented moves left out; the weight is the earliest level + 20, an
 *     evolution move 60, a level 1 move of power 70 or more ("move reminder") 50;
 *  2. filterMovePool: only Memento-like moves (SacrificialAttrOnHit) go for a wild Pokemon (and a boss's lists, above);
 *  3. adjustDamageMoveWeights: each damaging move's weight x clamp(effective power / the highest (40 to 120), 1/4, 1), and
 *     the ones that use the lower of Attack and Special Attack are scaled by min((lower/higher)^3 * 2, 1) (Body Press by
 *     min((Defense/higher)^3 * 1.3, 1.1)); effective power is Move.calculateEffectivePower with the Pokemon's ability;
 *  4. every weight becomes ceil(weight^1.6 * 100) (^2 for a boss);
 *  5. forceSignatureMove (a 60% coin, randSeedInt(100), only when a signature move is in the pool; randSeedItem for a list)
 *     and, unless that gave a damaging move of one of the Pokemon's types, forceStabMove (randSeedInt(total) over the STAB
 *     moves, walking with rand > weight);
 *  6. fillInRemainingMovesetSlots: randSeedInt(total) over what is left, until four moves or nothing is left; then
 *     filterUselessMoves may take one move out (a weather move without its use, a stat boost nothing profits from...), and
 *     the fill runs again for as long as it does and the pool it started from was not empty.
 * Things upstream does that this reproduces as written, because the differential sees them: effectivePowerAbilityCheck's
 * holders are objects, so `res?.maxMultiHit` and `res?.instantCharge` are truthy whenever a Pokemon is given (Triple Axel is
 * always 6 hits, a multi-hit move is never counted by its hit count and charging moves never cost a turn); a pool of nothing
 * stays empty. */
#include "internal.h"
#include "gc/movegen.h"
#include <math.h>
#include <string.h>

#define MG_POOL_MAX 640   /* Mew: every TM plus its level moves is over 256 (a Weird Dream Pokemon is a player's, so it gets the trainer pools); the arrays below are static: 10 KB each is too much for a 32 KB stack */

typedef struct { uint16_t move; double w; } mg_ent;
typedef struct { mg_ent e[MG_POOL_MAX]; int n; } mg_pool;

static int pool_find(const mg_pool *p, int move)
{
    for (int i = 0; i < p->n; i++) if (p->e[i].move == move) return i;
    return -1;
}
static void pool_delete(mg_pool *p, int move)
{
    const int i = pool_find(p, move);
    if (i < 0) return;
    memmove(&p->e[i], &p->e[i + 1], (size_t)(p->n - i - 1) * sizeof p->e[0]);
    p->n--;
}

/* the Pokemon being made and what it needs from the scene */
typedef struct {
    pr_battle bt;               /* the constructor's view: no modifiers, the arena's weather and terrain */
    pr_pokemon p;               /* the Pokemon with its constructor stats */
    int8_t types[PR_MAX_TYPES];
    int n_types;
    uint16_t ability;           /* getAbility() */
    uint16_t passive;           /* getPassiveAbility() when hasPassive() (a boss), else 0 */
    bool boss, single, trainer, allow_egg; /* isBoss(), singles, hasTrainer() */
    uint16_t moves[4];          /* the moveset so far */
    int n_moves;
    int tm_count, egg_count; /* include selected moves later removed as useless */
    bool eggs_allowed;       /* currentBattle.trainer.config.allowEggMoves (setBoss or setEggMovesAllowed) */
    bool will_tera;          /* hasTrainer() && willTerastallize(): the party slot is in the config's instantTeras */
    bool for_rival;          /* a rival's member (getRandomRivalPartyMemberFunc: addEnemyPokemon(..., forRival)): forceSignatureMove reads FORCED_RIVAL_SIGNATURE_MOVES first */
    unsigned char source_of[PR_MOVE_COUNT];   /* 1 = the TM pool, 2 = the egg pool */
} mg_ctx;

static const gc_mg_move *mgm(int move) { return &gc_mg_moves[move]; }
static bool mg_flag(int move, uint32_t f) { return (mgm(move)->flags & f) != 0; }
static bool mg_has_type(const mg_ctx *c, int type)
{
    for (int i = 0; i < c->n_types; i++) if (c->types[i] == type) return true;
    return false;
}
/* hasAbility(id): the ability or, with a passive, the passive */
static bool mg_ability_is(const mg_ctx *c, int id) { return c->p.base_ability == id || (c->passive && c->passive == id); }
static uint16_t mg_bits_of(int ability)
{
    return (unsigned)ability < (unsigned)gc_mg_ability_count ? gc_mg_abilities[ability].bits : 0;
}
/* hasAbilityWithAttr: the ability's attributes or the passive's */
static uint16_t mg_ab_bits(const mg_ctx *c)
{
    return (uint16_t)(mg_bits_of(c->ability) | (c->passive ? mg_bits_of(c->passive) : 0));
}

/* ---- Move.calculateEffectivePower(pokemon) ---- */

static const gc_mg_pow *find_pow(int ability, int move, int dim, int val)
{
    int lo = 0, hi = gc_mg_pow_count - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        const gc_mg_pow *r = &gc_mg_pows[mid];
        int cmp = (int)r->ability - ability;
        if (!cmp) cmp = (int)r->move - move;
        if (!cmp) cmp = (int)r->dim - dim;
        if (!cmp) cmp = (int)r->val - val;
        if (!cmp) return r;
        if (cmp < 0) lo = mid + 1; else hi = mid - 1;
    }
    return NULL;
}

/* effectivePowerAbilityCheck: what the Pokemon's ability does to this move's power and accuracy */
static void ability_stats_of(mg_ctx *c, int move, int ab, double *power_mult, double *acc_mult)
{
    *power_mult = 1;
    *acc_mult = 1;
    if (ab == ABILITY_ID_NEUROFORCE) {
        /* MovePowerBoostAbAttr((user, target, move) => target.getMoveEffectiveness(user, move) >= 2, 1.25), target = the user */
        if (pr_get_move_effectiveness(&c->bt, &c->p, &c->p, move) >= 2) *power_mult = 1.25;
        return;
    }
    const gc_mg_pow *row = find_pow(ab, move, 0, 0);
    const gc_mg_pow *alt = NULL;
    if (c->p.gender == 0 || c->p.gender == 1) alt = find_pow(ab, 0, 2, c->p.gender);
    if (!alt && c->bt.weather) alt = find_pow(ab, move, 1, c->bt.weather);
    /* the terrain summoners' boost is off for a Pokemon that is Flying or has Levitate or Eelevate (as ability or passive) */
    if (!alt && (mg_has_type(c, POKEMON_TYPE_FLYING)
                 || ((mg_bits_of(ab) & GC_MGA_TERRAIN_SUMMON) && (mg_ability_is(c, ABILITY_ID_LEVITATE) || mg_ability_is(c, ABILITY_ID_EELEVATE)))))
        alt = find_pow(ab, move, 3, 1);
    if (!alt) {
        const int type = pr_get_move_type(&c->bt, &c->p, move);
        alt = find_pow(ab, move, 4, type);
    }
    if (alt) row = alt;
    if (row) {
        *power_mult = row->power_mult;
        *acc_mult = row->acc_mult;
    }
}

/* applyAbAttrs runs the ability's attributes and then the passive's on the same holders, which they multiply */
static void ability_stats(mg_ctx *c, int move, double *power_mult, double *acc_mult)
{
    ability_stats_of(c, move, c->ability, power_mult, acc_mult);
    /* applySingleAbAttrs skips a passive that is the same ability as the active one */
    if (c->passive && c->passive != c->ability) {
        double pm, am;
        ability_stats_of(c, move, c->passive, &pm, &am);
        *power_mult *= pm;
        *acc_mult *= am;
    }
}

static double effective_power(mg_ctx *c, int move)
{
    const pr_move *mv = &pr_moves[move];
    if (mv->category == MOVE_CATEGORY_STATUS || mv->power <= 0) return 0;
    double power_mult, acc_mult;
    ability_stats(c, move, &power_mult, &acc_mult);
    double effective;
    if (mg_flag(move, GC_MGF_MULTIHIT_POWER_INC)) {
        /* `res?.maxMultiHit || ...`: the holder is always truthy */
        effective = mv->power * power_mult * 6 * acc_mult;
    } else {
        /* `multiHitAttr && !res?.maxMultiHit` is never true with a Pokemon */
        effective = mv->power * power_mult * (mv->accuracy == -1 ? 1 : fmin(mv->accuracy * acc_mult, 100) / 100);
    }
    int turns = 1;
    if (mg_flag(move, GC_MGF_DELAYED)) turns += 2;
    if (mg_flag(move, GC_MGF_RECHARGE)) turns += 1;
    /* a charging move costs a turn only `!res?.instantCharge`, a holder: never */
    return effective / turns;
}

/* ---- types ---- */

/* getMoveType(move, pokemon, willTera = false) of ai-moveset-gen.ts: VariableMoveTypeAttr.getTypeForMovegen */
static int movegen_type(mg_ctx *c, int move)
{
    const pr_move *mv = &pr_moves[move];
    if (mv->category == MOVE_CATEGORY_STATUS) return mv->type;
    int type = mv->type;
    /* TeraBlastTypeAttr / TeraStarstormTypeAttr / MatchUserTypeAttr with willTera */
    if (c->will_tera) {
        if (move == MOVE_ID_TERA_BLAST) return c->p.tera_type;
        if (move == MOVE_ID_TERA_STARSTORM && c->p.species == SPECIES_ID_TERAPAGOS) return POKEMON_TYPE_STELLAR;
        if (mgm(move)->vt_kind == GC_MGV_MATCH_USER_TYPE && c->p.tera_type != POKEMON_TYPE_STELLAR) return c->p.tera_type;
    }
    switch (mgm(move)->vt_kind) {
    case GC_MGV_FORM_CHANGE_ITEM: case GC_MGV_TECHNO_BLAST: case GC_MGV_RAGING_BULL: case GC_MGV_IVY_CUDGEL:
    case GC_MGV_HIDDEN_POWER:
        /* getTypesForItemSpawn(user, move)[0]: apply() on a holder that starts as the move's own type */
        pr_apply_variable_move_type(&c->bt, &c->p, move, &type);
        break;
    case GC_MGV_WEATHER_BALL: {
        /* the weather the Pokemon's own ability summons (getAbilityAttrs("PostSummonWeatherChangeAbAttr").at(-1)) */
        int w = (unsigned)c->ability < (unsigned)gc_mg_ability_count ? gc_mg_abilities[c->ability].summon_weather : -1;
        if (c->passive && (unsigned)c->passive < (unsigned)gc_mg_ability_count && gc_mg_abilities[c->passive].summon_weather >= 0)
            w = gc_mg_abilities[c->passive].summon_weather;   /* .at(-1): the passive's attribute comes last */
        switch (w) {
        case WEATHER_TYPE_SUNNY: case WEATHER_TYPE_HARSH_SUN: type = POKEMON_TYPE_FIRE; break;
        case WEATHER_TYPE_RAIN: case WEATHER_TYPE_HEAVY_RAIN: type = POKEMON_TYPE_WATER; break;
        case WEATHER_TYPE_SANDSTORM: type = POKEMON_TYPE_ROCK; break;
        case WEATHER_TYPE_HAIL: case WEATHER_TYPE_SNOW: type = POKEMON_TYPE_ICE; break;
        default: break;
        }
        break;
    }
    case GC_MGV_MATCH_USER_TYPE: {
        /* getTypes({includeTeraType: false, bypassSummonData: true, ignoreThirdType: true})[0] ?? move.type */
        int8_t t[PR_MAX_TYPES];
        if (pr_get_types(&c->p, t, PR_TYPES_NO_TERA | PR_TYPES_BYPASS_SUMMON | PR_TYPES_IGNORE_THIRD) > 0) type = t[0];
        break;
    }
    default:   /* Aura Wheel, Tera Blast and Starstorm (without willTera), Terrain Pulse, the Pledges: the move's own type */
        break;
    }
    return type;
}

static bool stab_blacklisted(int move)
{
    for (int i = 0; i < gc_mg_stab_blacklist_count; i++) if (gc_mg_stab_blacklist[i] == move) return true;
    return false;
}

/* ---- pools and the RNG ---- */

/* the walk of forceStabMove and fillInRemainingMovesetSlots: `while (rand > weight) rand -= weight[index++]` */
static int pick_weighted(pr_rng *rng, const mg_ent *pool, int n, double total)
{
    double rand = pr_rng_seed_int(rng, (int32_t)total, 0);
    int index = 0;
    while (index < n - 1 && rand > pool[index].w) rand -= pool[index++].w;
    return index;
}

static void add_to_moveset(mg_ctx *c, mg_pool *base, int move)
{
    pool_delete(base, move);
    if (c->source_of[move] == 1) c->tm_count++;
    else if (c->source_of[move] == 2) c->egg_count++;
    c->source_of[move] = 0;
    c->moves[c->n_moves++] = (uint16_t)move;
}

static bool in_moveset(const mg_ctx *c, int move)
{
    for (int i = 0; i < c->n_moves; i++) if (c->moves[i] == move) return true;
    return false;
}

/* forceSignatureMove: the move added, or -1 */
static int force_signature(mg_ctx *c, pr_rng *rng, mg_pool *base)
{
    const gc_mg_signature *sig = NULL;
    const uint16_t *sig_moves = gc_mg_sig_moves;
    /* forRival: FORCED_RIVAL_SIGNATURE_MOVES[species] ?? FORCED_SIGNATURE_MOVES[species] */
    if (c->for_rival) {
        for (int i = 0; i < gc_mg_rival_sig_count; i++) if (gc_mg_rival_signatures[i].species == c->p.species) sig = &gc_mg_rival_signatures[i];
        if (sig) sig_moves = gc_mg_rival_sig_moves;
    }
    if (!sig) for (int i = 0; i < gc_mg_sig_count; i++) if (gc_mg_signatures[i].species == c->p.species) sig = &gc_mg_signatures[i];
    if (!sig) return -1;
    int forced;
    if (!sig->is_list) {
        forced = sig_moves[sig->first];
        if (pool_find(base, forced) < 0) return -1;
        if (pr_rng_seed_int(rng, 100, 0) >= gc_mg_const.forced_signature_move_chance) return -1;
    } else {
        int avail[16], n = 0;
        for (int i = 0; i < sig->n && n < 16; i++) if (pool_find(base, sig_moves[sig->first + i]) >= 0) avail[n++] = sig_moves[sig->first + i];
        if (!n) return -1;
        if (pr_rng_seed_int(rng, 100, 0) >= gc_mg_const.forced_signature_move_chance) return -1;
        /* randSeedItem: no roll for a single item */
        forced = n == 1 ? avail[0] : avail[pr_rng_seed_int(rng, n, 0)];
    }
    add_to_moveset(c, base, forced);
    return forced;
}

/* 1.12.3.0: typesForStab = new Set(pokemon.getTypes({ forMoveGen: true })). getTypes's includeTeraType defaults to true and forMoveGen makes it answer the Tera
 * type alone, so EVERY Pokemon, wild or not, is forced a STAB move of its Tera type (the Pokemon's own types only if the Tera type is one of them) */
static void force_stab(mg_ctx *c, pr_rng *rng, mg_pool *base)
{
    static mg_ent chosen[MG_POOL_MAX];
    int n = 0;
    double total = 0;
    for (int i = 0; i < base->n; i++) {
        const int move = base->e[i].move;
        if (pr_moves[move].category == MOVE_CATEGORY_STATUS) continue;
        if (!(movegen_type(c, move) == pr_get_tera_type(&c->p) || (c->will_tera && move == MOVE_ID_TERA_BLAST && pr_get_tera_type(&c->p) != POKEMON_TYPE_STELLAR))
            || stab_blacklisted(move)) continue;
        /* 1.12.3.0: priority moves are not forced as the STAB move above PRIORITY_STAB_LEVEL_CUTOFF */
        if (c->p.level > gc_mg_const.priority_stab_level && pr_moves[move].priority > 0) continue;
        chosen[n++] = base->e[i];
        total += base->e[i].w;
    }
    if (!n) return;
    const int index = pick_weighted(rng, chosen, n, total);
    add_to_moveset(c, base, chosen[index].move);
}

/* ---- filterUselessMoves ---- */

static bool matches_offensive_category(int move, int category)
{
    return pr_moves[move].category == category
        && !mg_flag(move, GC_MGF_FIXED_DAMAGE | GC_MGF_DEF_ATK | GC_MGF_PHOTON | GC_MGF_SHELL_SIDE | GC_MGF_TARGET_ATK_USER_ATK);
}

/* getExistingDamageMoveTypes(pokemon, willTera, filter), as a bit per PokemonType; priority_only is the 1.12.3.0 `m => m.priority > 0` filter */
static uint32_t existing_damage_types(mg_ctx *c, bool tera, bool priority_only)
{
    const bool saved = c->will_tera;
    c->will_tera = tera && saved;
    uint32_t set = 0;
    for (int i = 0; i < c->n_moves; i++) {
        const int move = c->moves[i];
        if (pr_moves[move].category != MOVE_CATEGORY_STATUS && !mg_flag(move, GC_MGF_FIXED_DAMAGE) && (!priority_only || pr_moves[move].priority > 0))
            set |= 1u << movegen_type(c, move);
    }
    c->will_tera = saved;
    return set;
}

static bool any_instant_charge(const mg_ctx *c, int weather)
{
    for (int i = 0; i < c->n_moves; i++) if (mgm(c->moves[i])->weather_instant & (1u << weather)) return true;
    return false;
}

static bool should_remove_rain_dance(mg_ctx *c)
{
    if (existing_damage_types(c, false, false) & (1u << POKEMON_TYPE_WATER)) return false;
    static const int abilities[] = {ABILITY_ID_RAIN_DISH, ABILITY_ID_FORECAST, ABILITY_ID_SWIFT_SWIM, ABILITY_ID_DRY_SKIN};
    for (int i = 0; i < 4; i++) if (mg_ability_is(c, abilities[i])) return false;
    return !any_instant_charge(c, WEATHER_TYPE_RAIN);
}

static bool should_remove_sunny_day(mg_ctx *c)
{
    if (existing_damage_types(c, false, false) & (1u << POKEMON_TYPE_FIRE)) return false;
    static const int abilities[] = {ABILITY_ID_CHLOROPHYLL, ABILITY_ID_FLOWER_GIFT, ABILITY_ID_PROTOSYNTHESIS, ABILITY_ID_HARVEST, ABILITY_ID_FORECAST};
    for (int i = 0; i < 5; i++) if (mg_ability_is(c, abilities[i])) return false;
    const bool solar_power = mg_ability_is(c, ABILITY_ID_SOLAR_POWER);
    for (int i = 0; i < c->n_moves; i++) {
        const int move = c->moves[i];
        if (mg_flag(move, GC_MGF_WEATHER_BALL_TYPE) || move == MOVE_ID_HYDRO_STEAM
            || (pr_moves[move].category == MOVE_CATEGORY_SPECIAL && solar_power)
            || (mgm(move)->weather_instant & (1u << WEATHER_TYPE_SUNNY)))
            return false;
    }
    return true;
}

static bool should_remove_snowscape_hail(mg_ctx *c)
{
    int8_t t[PR_MAX_TYPES];
    const int n = pr_get_types(&c->p, t, PR_TYPES_NO_TERA);
    for (int i = 0; i < n; i++)
        if (t[i] == POKEMON_TYPE_ICE && (!c->will_tera || c->p.tera_type == POKEMON_TYPE_STELLAR || c->p.tera_type == POKEMON_TYPE_ICE)) return false;
    static const int abilities[] = {ABILITY_ID_SLUSH_RUSH, ABILITY_ID_FORECAST, ABILITY_ID_ICE_FACE, ABILITY_ID_SNOW_CLOAK, ABILITY_ID_ICE_BODY};
    for (int i = 0; i < 5; i++) if (mg_ability_is(c, abilities[i])) return false;
    for (int i = 0; i < c->n_moves; i++)
        if (c->moves[i] == MOVE_ID_AURORA_VEIL || (mgm(c->moves[i])->weather_instant & (1u << WEATHER_TYPE_SNOW))) return false;
    return true;
}

static bool should_remove_sandstorm(mg_ctx *c)
{
    int8_t t[PR_MAX_TYPES];
    const int n = pr_get_types(&c->p, t, PR_TYPES_NO_TERA);
    for (int i = 0; i < n; i++)
        if (t[i] == POKEMON_TYPE_ROCK && (!c->will_tera || c->p.tera_type == POKEMON_TYPE_STELLAR || c->p.tera_type == POKEMON_TYPE_ROCK)) return false;
    const uint32_t ground_steel_rock = (1u << POKEMON_TYPE_GROUND) | (1u << POKEMON_TYPE_STEEL) | (1u << POKEMON_TYPE_ROCK);
    if (mg_ability_is(c, ABILITY_ID_SAND_FORCE) && (existing_damage_types(c, false, false) & ground_steel_rock)) return false;
    static const int abilities[] = {ABILITY_ID_SAND_RUSH, ABILITY_ID_SAND_VEIL, ABILITY_ID_FORECAST};
    for (int i = 0; i < 3; i++) if (mg_ability_is(c, abilities[i])) return false;
    return !any_instant_charge(c, WEATHER_TYPE_SANDSTORM);
}

static bool has_sleep_inducing_move(const mg_ctx *c, bool self)
{
    for (int i = 0; i < c->n_moves; i++) if (mg_flag(c->moves[i], self ? GC_MGF_SLEEP_SELF : GC_MGF_SLEEP_STATUS)) return true;
    return false;
}

static bool remove_self_stat_boost(const mg_ctx *c, int move)
{
    const int cat = mgm(move)->boost_cat;
    if (!cat) return false;
    for (int i = 0; i < c->n_moves; i++) if (matches_offensive_category(c->moves[i], cat - 1)) return false;
    return true;
}

static bool has_sun_instant_charge(const mg_ctx *c)
{
    for (int i = 0; i < c->n_moves; i++) if (c->moves[i] == MOVE_ID_SUNNY_DAY) return true;
    return (mg_ab_bits(c) & GC_MGA_SUN_INSTANT) != 0;
}

static bool can_inflict_poison(const mg_ctx *c)
{
    const bool no_sheer_force = !mg_ability_is(c, ABILITY_ID_SHEER_FORCE);
    for (int i = 0; i < c->n_moves; i++) {
        const int move = c->moves[i];
        if (move == MOVE_ID_BANEFUL_BUNKER || (mg_flag(move, GC_MGF_POISON_ATTR) && (no_sheer_force || pr_moves[move].chance < 0))) return true;
    }
    const uint16_t bits = mg_ab_bits(c);
    if (bits & GC_MGA_DEF_POISON) return true;
    bool can_make_contact = false;
    for (int i = 0; i < c->n_moves; i++) if (pr_moves[c->moves[i]].flags & MOVE_FLAGS_MAKES_CONTACT) can_make_contact = true;
    can_make_contact = can_make_contact && !(bits & GC_MGA_IGNORE_CONTACT);
    return can_make_contact && (bits & (GC_MGA_ATK_POISON | GC_MGA_ATK_TOXIC));
}

static void splice_move(mg_ctx *c, int i)
{
    memmove(&c->moves[i], &c->moves[i + 1], (size_t)(c->n_moves - i - 1) * sizeof c->moves[0]);
    c->n_moves--;
}

/* filterUselessMoves(pokemon, false): true = a move was taken out */
static bool filter_useless_moves(mg_ctx *c)
{
    int weather_moves = 0;
    const bool overrides_weather = (mg_ab_bits(c) & (GC_MGA_WEATHER_CHANGE | GC_MGA_SUPPRESS_WEATHER | GC_MGA_PREATTACK_WEATHER)) != 0;
    for (int i = c->n_moves - 1; i >= 0; i--) {
        const int move = c->moves[i];
        if (mg_flag(move, GC_MGF_WEATHER_CHANGE)) weather_moves++;
        if ((mg_flag(move, GC_MGF_WEATHER_CHANGE) && overrides_weather)
            || (move == MOVE_ID_RAIN_DANCE && should_remove_rain_dance(c))
            || (move == MOVE_ID_SUNNY_DAY && should_remove_sunny_day(c))
            || ((move == MOVE_ID_SNOWSCAPE || move == MOVE_ID_HAIL) && should_remove_snowscape_hail(c))
            || (move == MOVE_ID_SANDSTORM && should_remove_sandstorm(c))
            || (mg_flag(move, GC_MGF_SELF_STATUS_SINGLE) && remove_self_stat_boost(c, move))
            || (mg_flag(move, GC_MGF_COND_TARGET_SLEEP) && !has_sleep_inducing_move(c, false))
            || (mg_flag(move, GC_MGF_COND_USER_SLEEP) && !has_sleep_inducing_move(c, true))
            || (move == MOVE_ID_AURORA_VEIL
                && !(mg_ability_is(c, ABILITY_ID_SNOW_WARNING) || in_moveset(c, MOVE_ID_HAIL) || in_moveset(c, MOVE_ID_SNOWSCAPE)))
            || ((move == MOVE_ID_SOLAR_BEAM || move == MOVE_ID_SOLAR_BLADE) && !has_sun_instant_charge(c))
            || (move == MOVE_ID_VENOM_DRENCH && !can_inflict_poison(c))) {
            splice_move(c, i);
            return true;
        }
    }
    if (weather_moves >= 2) {
        for (int i = 0; i < c->n_moves; i++) {
            if (mg_flag(c->moves[i], GC_MGF_WEATHER_CHANGE)) {
                splice_move(c, i);
                break;
            }
        }
        return true;
    }
    return false;
}

static int nonlevel_cap(int level, const int thresholds[4]);

/* ---- fillInRemainingMovesetSlots ---- */

/* getDamagingMoves(pokemon, false) (1.12.3.0): the moveset's damaging moves, not counting those that target the attacker (Counter, Mirror Coat) */
static int damaging_moves(const mg_ctx *c)
{
    int n = 0;
    for (int k = 0; k < c->n_moves; k++)
        n += pr_moves[c->moves[k]].category != MOVE_CATEGORY_STATUS && pr_moves[c->moves[k]].target != MOVE_TARGET_ATTACKER;
    return n;
}

/* 1.12.3.0: each pass filters baseWeights once and deletes from it what no longer qualifies (a move in the moveset, a TM or egg move past its
 * cap), keeps only damaging moves (not Counter and the like) while the moveset has fewer than two and the pool has one, and a trainer's pool is
 * reweighted by reWeightRemainingTrainerMovePool (priority moves count against priority moves only and get no STAB bonus) */
static void fill_remaining(mg_ctx *c, pr_rng *rng, mg_pool *base)
{
    while (c->n_moves < 4) {
        static mg_ent remaining[MG_POOL_MAX];
        int n = 0;
        double total = 0;
        const int damage_in_moveset = damaging_moves(c);
        int damaging_in_pool = 0;
        const int nonlevel = c->tm_count + c->egg_count;
        const int tm_cap = nonlevel_cap(c->p.level, gc_mg_trainer_const.tm_cap_level);
        const int egg_cap = nonlevel_cap(c->p.level, gc_mg_trainer_const.egg_cap_level);
        int kept = 0;
        for (int i = 0; i < base->n; i++) {
            const int move = base->e[i].move;
            bool taken = false;
            for (int k = 0; k < c->n_moves; k++)
                if (c->moves[k] == move || (mg_flag(move, GC_MGF_SACRIFICIAL) && mg_flag(c->moves[k], GC_MGF_SACRIFICIAL))) taken = true;
            if (taken || (nonlevel >= tm_cap && c->source_of[move] == 1) || (nonlevel >= egg_cap && c->source_of[move] == 2)) continue;   /* baseWeights.delete(move) */
            base->e[kept++] = base->e[i];
            remaining[n++] = base->e[i];
            if (pr_moves[move].category != MOVE_CATEGORY_STATUS && pr_moves[move].target != MOVE_TARGET_ATTACKER) damaging_in_pool++;
        }
        base->n = kept;
        if (damaging_in_pool > 0 && damage_in_moveset < 2) {
            int m = 0;
            for (int i = 0; i < n; i++)
                if (pr_moves[remaining[i].move].category != MOVE_CATEGORY_STATUS && pr_moves[remaining[i].move].target != MOVE_TARGET_ATTACKER) remaining[m++] = remaining[i];
            n = m;
        }
        if (!n) return;
        if (c->trainer) {
            const double denominator = fmax(js_pow(4, damage_in_moveset) / 8, .5);
            const uint32_t existing = existing_damage_types(c, true, false);
            const uint32_t existing_priority = existing_damage_types(c, true, true);
            for (int k = 0; k < n; k++) {
                const int move = remaining[k].move;
                if (pr_moves[move].category == MOVE_CATEGORY_STATUS) continue;
                const int type = movegen_type(c, move);
                const bool priority = pr_moves[move].priority > 0;
                double weight = remaining[k].w;
                if (type >= 0 && ((priority ? existing_priority : existing) & (1u << type))) weight = sqrt(weight);
                else {
                    weight /= denominator;
                    if ((mg_has_type(c, type) || (c->will_tera && type == c->p.tera_type)) && !(stab_blacklisted(move) || priority)) weight *= 20;
                }
                remaining[k].w = ceil(weight);
            }
        }
        total = 0;
        for (int k = 0; k < n; k++) total += remaining[k].w;
        const int index = pick_weighted(rng, remaining, n, total);
        add_to_moveset(c, base, remaining[index].move);
    }
}

/* ---- the boss's pool: filterSupercededMoves and filterMovePool ---- */

static bool sorted_has(const uint16_t *list, int n, int move)
{
    int lo = 0, hi = n - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (list[mid] == move) return true;
        if (list[mid] < move) lo = mid + 1; else hi = mid - 1;
    }
    return false;
}

/* filterSupercededMoves(pool): a move goes when any move that supercedes it is in the pool as it stood before the filter */
static void filter_superceded_extra(mg_pool *p, const mg_pool *a, const mg_pool *b)
{
    /* applyChallenges(AI_MOVE_GENERATION_SUPERCEDED_MAP): the Moveset Randomizer empties every move's list, so nothing is superceded */
    if (gc_moveset_randomizer_value()) return;
    static bool del[MG_POOL_MAX];
    memset(del, 0, sizeof del);
    for (int i = 0; i < p->n; i++) {
        int lo = 0, hi = gc_mg_superceded_count - 1;
        const gc_mg_superceded *row = NULL;
        while (lo <= hi) {
            const int mid = (lo + hi) / 2;
            if (gc_mg_supercededs[mid].move == p->e[i].move) { row = &gc_mg_supercededs[mid]; break; }
            if (gc_mg_supercededs[mid].move < p->e[i].move) lo = mid + 1; else hi = mid - 1;
        }
        if (!row) continue;
        for (int k = 0; k < row->n; k++)
            if (pool_find(p, gc_mg_superceded_moves[row->first + k]) >= 0
                || (a && pool_find(a, gc_mg_superceded_moves[row->first + k]) >= 0)
                || (b && pool_find(b, gc_mg_superceded_moves[row->first + k]) >= 0)) { del[i] = true; break; }
    }
    int out = 0;
    for (int i = 0; i < p->n; i++) if (!del[i]) p->e[out++] = p->e[i];
    p->n = out;
}

static void filter_superceded(mg_pool *p) { filter_superceded_extra(p, NULL, NULL); }

static int nonlevel_cap(int level, const int thresholds[4])
{
    int cap = 0;
    for (int i = 0; i < 4; i++) cap += level >= thresholds[i];
    return cap;
}

/* getAndWeightEggMoves: a trainer whose config allows egg moves, from level 80, gets the egg moves of its root species that are not already
 * in the level pool, weighted by 85% of the level pool's best weight (60 at most; the rare fourth at 5/6 of that, from level 170 and never
 * for a boss). Math.round is floor(x + .5). */
static bool egg_pool(const mg_ctx *c, const mg_pool *level, mg_pool *egg)
{
    egg->n = 0;
    if (!c->eggs_allowed || c->p.level < gc_mg_trainer_const.egg_level) return true;
    /* applyChallenges(AI_MOVE_GENERATION_EGG_POOL): the Moveset Randomizer clears the pool getEggPoolForSpecies just filled (no draw comes from it) */
    if (gc_moveset_randomizer_value()) return true;
    const bool exclude_rare = c->boss || c->p.level < gc_mg_trainer_const.rare_egg_level;
    double best = -INFINITY;   /* Math.max(...levelPool.values()) */
    for (int i = 0; i < level->n; i++) best = fmax(best, level->e[i].w);
    const double normal = fmin(floor(best * gc_mg_trainer_const.egg_to_level_weight + .5), gc_mg_trainer_const.egg_weight_max);
    const double rare = normal * (5.0 / 6);
    const int root = gc_root_species(c->p.species);
    for (int i = 0; i < gc_starter_egg_moves_count; i++) {
        const gc_starter_egg_moves *e = &gc_starter_egg_moves_data[i];
        if (e->species != root) continue;
        for (int k = 0; k < 4; k++) {
            const int move = e->egg_moves[k];
            if (!move || pool_find(level, move) >= 0 || (k == 3 && exclude_rare)) continue;
            const double w = k == 3 ? rare : normal;
            const int at = pool_find(egg, move);
            if (at >= 0) { if (w > egg->e[at].w) egg->e[at].w = w; continue; }
            if (egg->n >= MG_POOL_MAX) return false;
            egg->e[egg->n++] = (mg_ent){(uint16_t)move, w};
        }
        break;
    }
    return true;
}

/* Ordered native pools: TMs, then egg moves, then level moves. Ordinary configs disable eggs (an egg-enabled config is a boss or has
 * setEggMovesAllowed). Forced signature/STAB picks bypass the fill cap as upstream does. */
static bool trainer_pools(mg_ctx *c, mg_pool *level)
{
    static mg_pool tm, egg, combined;
    tm.n = combined.n = 0;
    if (!egg_pool(c, level, &egg)) return false;
    if (c->p.level >= gc_mg_trainer_const.tm_level[0]) {
        const pr_reward_species *species = NULL;
        int lo = 0, hi = pr_reward_species_count - 1;
        while (lo <= hi && !species) {
            const int mid = (lo + hi) / 2, id = pr_reward_species_data[mid].id;
            if (id == c->p.species) species = &pr_reward_species_data[mid];
            else if (id < c->p.species) lo = mid + 1;
            else hi = mid - 1;
        }
        if (!species) return false;
        const int form = species->n_forms && c->p.form < species->n_forms ? c->p.form : 0;
        const pr_tm_list *list = &pr_tm_lists[pr_reward_forms[species->form_start + form].tms];
        /* applyChallenges(ENEMY_TM_COMPATIBILITY): the Moveset Randomizer replaces species.getTms(formKey) with as many of its shuffled global TM list */
        static uint16_t shuffled[PR_REWARD_MAX_TM_SET];
        const bool randomized = gc_moveset_randomizer_value() != 0;
        int n_tms = (int)list->n;
        if (randomized) {
            if (n_tms > PR_REWARD_MAX_TM_SET) return false;
            n_tms = gc_moveset_randomizer_tms(c->p.species, n_tms, shuffled);
        }
        for (int k = 0; k < n_tms; k++) {
            const int move = randomized ? shuffled[k] : pr_tm_pool[list->start + k];
            if (move >= pr_tm_tier_count || move >= PR_MOVE_COUNT) return false;
            if (sorted_has(gc_mg_tm_forbidden, gc_mg_tm_forbidden_count, move)
                || pool_find(level, move) >= 0 || pool_find(&egg, move) >= 0 || pool_find(&tm, move) >= 0) continue;
            int tier = pr_tm_tier[move];
            if (tier < 0) continue;
            tier &= 7; /* bit 3 is isUnimplemented; filterMovePool owns that exclusion */
            if (tier > 2 || c->p.level < gc_mg_trainer_const.tm_level[tier]) continue;
            if (tm.n >= MG_POOL_MAX) return false;
            tm.e[tm.n++] = (mg_ent){move, gc_mg_trainer_const.tm_weight[tier]};
        }
        filter_superceded_extra(&tm, level, &egg);
    }
    if (tm.n + egg.n + level->n > MG_POOL_MAX) return false;
    for (int k = 0; k < tm.n; k++) {
        combined.e[combined.n++] = tm.e[k];
        c->source_of[tm.e[k].move] = 1;
    }
    for (int k = 0; k < egg.n; k++) {
        combined.e[combined.n++] = egg.e[k];
        c->source_of[egg.e[k].move] = 2;
    }
    for (int k = 0; k < level->n; k++) combined.e[combined.n++] = level->e[k];
    *level = combined;
    return true;
}

/* getSpeciesDeniedOffensiveStat(species, form): the MoveCategory the species must not generate, or -1 */
static int denied_offensive_stat(const mg_ctx *c)
{
    for (int i = 0; i < gc_mg_offstat_count; i++)
        if (gc_mg_offstats[i].species == c->p.species && (gc_mg_offstats[i].form < 0 || gc_mg_offstats[i].form == c->p.form))
            return gc_mg_offstats[i].stat;
    return -1;
}

/* move.hasCondition(c => c instanceof RequireTypeCondition && !types.includes(c.requiredType)) */
static bool lacks_required_type(int move, const int8_t *types, int n)
{
    for (int i = 0; i < gc_mg_require_type_count; i++) {
        if (gc_mg_require_types[i].move != move) continue;
        for (int k = 0; k < n; k++) if (types[k] == gc_mg_require_types[i].type) return false;
        return true;
    }
    return false;
}

/* filterMovePool(pool, isBoss, hasTrainer = false, pokemon, ignoreSoftBlocklists) */
static void filter_move_pool(const mg_ctx *c, mg_pool *p, bool ignore_soft)
{
    const uint16_t bits = mg_ab_bits(c);
    const bool block_weather = (bits & (GC_MGA_WEATHER_CHANGE | GC_MGA_SUPPRESS_WEATHER)) != 0;
    const bool block_terrain = (bits & GC_MGA_TERRAIN_SUMMON) != 0, gorilla = (bits & GC_MGA_GORILLA_TACTICS) != 0;
    const int denied = (c->boss || c->trainer) ? denied_offensive_stat(c) : -1;
    /* getTypes({includeTeraType: willTera, forMoveGen: true, returnOriginalTypesIfStellar: true}): the Tera type alone when the Pokemon will Terastallize
     * (unless it is Stellar), else its own types; a move with a RequireTypeCondition needs one of them */
    int8_t cond_types[PR_MAX_TYPES];
    int n_cond_types = 0;
    if (c->will_tera && pr_get_tera_type(&c->p) != POKEMON_TYPE_STELLAR) cond_types[n_cond_types++] = (int8_t)pr_get_tera_type(&c->p);
    else for (int k = 0; k < c->n_types; k++) cond_types[n_cond_types++] = c->types[k];
    int out = 0;
    for (int i = 0; i < p->n; i++) {
        const int move = p->e[i].move;
        bool drop = p->e[i].w <= 0 || pr_moves[move].unimplemented || mg_flag(move, GC_MGF_SACRIFICIAL_ON_HIT) || (c->trainer && mg_flag(move, GC_MGF_OHKO));
        if (!drop && (c->boss || c->trainer)) {
            const bool soft = !ignore_soft
                && ((c->single && sorted_has(gc_mg_forbidden_singles, gc_mg_forbidden_singles_count, move))
                    || (c->p.level >= gc_mg_const.level_based_denylist_threshold && sorted_has(gc_mg_level_denylist, gc_mg_level_denylist_count, move))
                    || (pr_moves[move].category != MOVE_CATEGORY_STATUS && !sorted_has(gc_mg_offstat_exempt, gc_mg_offstat_exempt_count, move)
                        && denied >= 0 && matches_offensive_category(move, denied)));
            drop = (c->boss && mg_flag(move, GC_MGF_SACRIFICIAL | GC_MGF_HP_SPLIT)) || soft
                || (mg_flag(move, GC_MGF_WEATHER_CHANGE) && block_weather) || (mg_flag(move, GC_MGF_TERRAIN_CHANGE) && block_terrain)
                || (gorilla && pr_moves[move].category == MOVE_CATEGORY_STATUS) || lacks_required_type(move, cond_types, n_cond_types);
        }
        if (!drop) p->e[out++] = p->e[i];
    }
    p->n = out;
}

/* ---- generateMoveset ---- */

/* the constructor's view of the Pokemon: before enemy items and summon effects, on a battle that has only the arena's weather */
static bool ctx_init(mg_ctx *c, const gc_run *run, const gc_mon *m, const gc_mon *stats_of)
{
    memset(c, 0, sizeof *c);
    c->bt.game_mode = run->run.mode;
    /* the challenges the constructor's calculateStats and hasPassive read (Flip Stat, Passives): without them a Challenge Mode battle's
     * flags are unknown, battle-core notes that, and every trainer's moveset fell back to the stand-in */
    gc_challenge_to_battle(run, &c->bt);
    c->bt.wave_index = run->wave;
    c->bt.weather = run->bt.weather;
    c->bt.terrain = run->bt.terrain;
    c->p = m->b;
    pr_update_passive(&c->bt, &c->p);
    pr_calculate_stats(&c->bt, &c->p);
    if (stats_of) {
        /* a postProcess regenerates the moveset after changing the form, ability or boss status by assignment: the stats are still the
         * constructor's (Pokemon.stats is only recalculated by calculateStats), the types, abilities and boss status are current */
        static pr_pokemon old;   /* 3.5 KB: off the 3DS stack */
        old = stats_of->b;
        pr_calculate_stats(&c->bt, &old);
        memcpy(c->p.stats, old.stats, sizeof c->p.stats);
    }
    c->ability = c->p.ability;
    c->passive = pr_has_passive(&c->bt, &c->p) ? c->p.passive : 0;
    c->boss = m->b.is_boss;
    c->trainer = m->b.has_trainer;
    c->allow_egg = c->trainer && run->trainer_type >= 0 && run->trainer_type < gc_mg_trainer_egg_count
        && gc_mg_trainer_egg[run->trainer_type];
    c->single = !run->double_battle;
    c->n_types = pr_get_types(&c->p, c->types, 0);
    return true;
}

bool gc_mg_effective_powers(gc_run *run, const gc_mon *m, const uint16_t *moves, int n, double *out)
{
    static mg_ctx c;
    if (!ctx_init(&c, run, m, NULL)) return false;
    for (int i = 0; i < n; i++) out[i] = effective_power(&c, moves[i]);
    return true;
}

/* All ten grunt configs have ordinary constructor pools, no egg moves or
 * member postProcess callbacks. Keep interleaved admin/boss IDs excluded. */
static bool plain_grunt(int type)
{
    switch (type) {
    case TRAINER_TYPE_ROCKET_GRUNT: case TRAINER_TYPE_MAGMA_GRUNT:
    case TRAINER_TYPE_AQUA_GRUNT: case TRAINER_TYPE_GALACTIC_GRUNT:
    case TRAINER_TYPE_PLASMA_GRUNT: case TRAINER_TYPE_FLARE_GRUNT:
    case TRAINER_TYPE_AETHER_GRUNT: case TRAINER_TYPE_SKULL_GRUNT:
    case TRAINER_TYPE_MACRO_GRUNT: case TRAINER_TYPE_STAR_GRUNT:
        return true;
    default: return false;
    }
}

/* The pinned plain Gym profiles whose configs are single battles but for Tate and Liza (a double there is not a state upstream produces). */
static bool plain_egg_gym(int type)
{
    return type == TRAINER_TYPE_BROCK || type == TRAINER_TYPE_ROXANNE
        || type == TRAINER_TYPE_TATE || type == TRAINER_TYPE_LIZA;
}

/* the constructor's moveset; gc_int(run)->ctor_will_tera is set by the caller that knows the member's party slot (willTerastallize) */
bool gc_generate_moveset(gc_run *run, pr_rng *rng, gc_mon *m) { return gc_generate_moveset_stale(run, rng, m, NULL, gc_int(run)->ctor_will_tera); }

static bool generate_moveset(gc_run *run, pr_rng *rng, gc_mon *m, const gc_mon *stats_of, bool will_tera, bool player);

bool gc_generate_moveset_stale(gc_run *run, pr_rng *rng, gc_mon *m, const gc_mon *stats_of, bool will_tera)
{
    return generate_moveset(run, rng, m, stats_of, will_tera, false);
}

/* Pokemon.generateAndPopulateMoveset() for a PlayerPokemon made inside a mystery encounter (Weird Dream's transformed Pokemon): hasTrainer() is true for the player's
 * Pokemon, so the pools are a trainer's (relearn moves, the TM pool, the trainer weights and blocklists), but there is no battle trainer to allow egg moves
 * (currentBattle.trainer is undefined), it is not a boss and it will not Terastallize; the encounter's wave is a single battle. Challenges do not change the pools
 * (applyChallenges(MOVESET_MODIFY) is the constructor's own step, which a Weird Dream Pokemon is made with a moveset of []). A species whose form changes on learning
 * a move (Keldeo with Secret Sword) is generated as usual; its QuietFormChangePhase is not run (see gc_weird.c). */
bool gc_generate_moveset_player(gc_run *run, pr_rng *rng, gc_mon *m, const gc_mon *stats_of)
{
    /* challenges only decline a trainer's or wild Pokemon's generator; this entry is a player's */
    const bool had_challenges = run->run.has_challenges;
    run->run.has_challenges = false;
    const bool ok = generate_moveset(run, rng, m, stats_of, false, true);
    run->run.has_challenges = had_challenges;
    return ok;
}

static bool generate_moveset(gc_run *run, pr_rng *rng, gc_mon *m, const gc_mon *stats_of, bool will_tera, bool player)
{
    if (gc_challenges_unplayed(run)) return false;
    /* a player's Pokemon is not a battle trainer's: these guards do not apply to it (its pools are made a trainer's below, in c.trainer) */
    const bool trainer = !player && (m->b.has_trainer || m->trainer_slot || m->b.trainer_slot);
    /* a Challenge run's wild and boss Pokemon: validated (tools/movegendiff.sh with GC_MG_RND=1) with the Moveset Randomizer at any value and with every other
     * challenge that is ported: Fresh Start, Limited Catch, Limited Support, Hardcore, Single Type, Single Generation and (the producer sets them before the
     * Pokemon is made) Flip Stat (the stats the generator reads), Inverse Battle (Eternatus's scripted set) and Passives (a passive on every wild Pokemon at value 2).
     * A flag bit outside this mask still keeps the stand-in (wild_movesets_host_test case 13). Before the challenge flags reached this file's scratch
     * battle, battle-core's unknown-flags note made every Challenge generation refuse; trainers are validated separately (tools/evildiff.sh with
     * DIFF_SINGLE_GEN=1, DIFF_RANDOMIZER=1 and DIFF_RULES=1) */
    if (!trainer && !player && run->run.mode == GAME_MODES_CHALLENGE) {
        const uint32_t validated = (1u << CHALLENGES_FRESH_START) | (1u << CHALLENGES_LIMITED_CATCH) | (1u << CHALLENGES_LIMITED_SUPPORT) | (1u << CHALLENGES_HARDCORE)
                                   | (1u << CHALLENGES_SINGLE_TYPE) | (1u << CHALLENGES_SINGLE_GENERATION) | (1u << CHALLENGES_MOVESET_RANDOMIZER)
                                   | (1u << CHALLENGES_INVERSE_BATTLE) | (1u << CHALLENGES_FLIP_STAT) | (1u << CHALLENGES_PASSIVES) | (1u << CHALLENGES_ABILITY_RANDOMIZER);
        if (run->run.has_challenges && (!run->run.challenge_flags || (run->run.challenge_flags & ~validated))) return false;
    }
    if (trainer && plain_grunt(run->trainer_type)
        && (run->trainer_variant < TRAINER_VARIANT_DEFAULT || run->trainer_variant > TRAINER_VARIANT_DOUBLE
            || run->double_battle != (run->trainer_variant == TRAINER_VARIANT_DOUBLE))) return false;
    /* Classic and Daily Run trainer pools: ordinary trainers, and the egg-enabled ones (gym leaders, Elite Four, champions, evil team admins and bosses:
     * setBoss / setEggMovesAllowed). A trainer's Pokemon is a boss in its constructor only when a mystery encounter's config says so (run->me_battle; Clowning Around's
     * Mr. Mime and Blacephalon: addEnemyPokemon(.., TRAINER, isBoss), checked in its differential), or after a postProcess's setBoss(true, n) (stats_of). Instant Tera (the caller checks the
     * party slot), challenges, fusions and post-moveset form callbacks need separate owners. */
    if (trainer && (!m->b.has_trainer || !m->trainer_slot
        || m->trainer_slot != m->b.trainer_slot || m->trainer_slot > TRAINER_SLOT_TRAINER_PARTNER
        || m->b.level < 1 || m->b.n_moves || run->battle_type != BATTLE_TYPE_TRAINER
        || (plain_egg_gym(run->trainer_type) && run->double_battle && run->trainer_type != TRAINER_TYPE_TATE
            && run->trainer_type != TRAINER_TYPE_LIZA)
        || (m->b.fusion_species && !run->fm.on) || (m->b.is_boss && !stats_of && !run->me_battle) || m->b.passive_flag || m->b.terastallized
        || m->b.n_tags || m->b.on_field || (!gc_is_classic_mode(run->run.mode) && run->run.mode != GAME_MODES_DAILY)
        || run->trainer_type <= 0 || run->trainer_type >= gc_mg_trainer_egg_count)) return false;
    const pr_species *sp = gc_species(m->b.species);
    /* A form change on learning a move (Keldeo's Secret Sword): upstream queues a QuietFormChangePhase after the generation, which this does not
     * run (a wild Keldeo's is, in gc_moveset.c); only the Elite Four's and Champions' scripted teams (Alder's Keldeo) have such a member, so their trainer types are let through
     * and every other trainer declines */
    if (!sp || (trainer && !(run->trainer_type >= TRAINER_TYPE_LORELEI && run->trainer_type <= TRAINER_TYPE_KIERAN) && (sp->form_change_triggers
        & (1u << PR_FCT_SpeciesFormChangeMoveLearnedTrigger)))) return false;
    if (m->b.fusion_species && (!gc_species(m->b.fusion_species)
        || (sp->form_change_triggers & (1u << PR_FCT_SpeciesFormChangeMoveLearnedTrigger))))
        return false;
    if (player && (m->b.fusion_species || m->b.n_moves)) return false;

    static mg_ctx c;   /* ~the stack of a 3DS thread is 32 KB: the pools are too big for it */
    if (!ctx_init(&c, run, m, stats_of)) return false;
    if (player) {
        c.trainer = true;
        c.single = true;
        c.eggs_allowed = false;
        c.will_tera = false;
    } else {
        c.eggs_allowed = trainer && gc_mg_trainer_egg[run->trainer_type];
        c.will_tera = trainer && will_tera;
        c.for_rival = trainer && !gc_int(run)->rival_sig_off && run->trainer_type >= TRAINER_TYPE_RIVAL && run->trainer_type <= TRAINER_TYPE_RIVAL_6;
    }
    if (m->b.fusion_species && (m->b.passive_flag || (!c.boss && c.passive)
        || c.boss != (m->b.boss_segments > 0))) return false;
    const pr_rng before = *rng;

    int pp_up[4] = {0, 0, 0, 0};
    /* the two fixed sets are EnemyPokemon's override; a player's Pokemon (a Weird Dream one) uses the base class's generator, Smeargle and Eternatus included */
    if (!player && m->b.species == SPECIES_ID_SMEARGLE) {
        /* Smeargle: four Sketches, nothing rolled */
        for (int i = 0; i < 4; i++) c.moves[i] = MOVE_ID_SKETCH;
        c.n_moves = 4;
    } else if (!player && m->b.species == SPECIES_ID_ETERNATUS) {
        /* Eternatus: the fixed sets (Earth Power instead of Flamethrower with Inverse Battle: EnemyPokemon.generateAndPopulateMoveset); the form's Recover has -4 PP ups */
        int fixed[4];
        pr_run_get_eternatus_moveset(m->b.form, run->run.has_challenges && (run->run.challenge_flags & (1u << CHALLENGES_INVERSE_BATTLE)), fixed);
        for (int i = 0; i < 4; i++) {
            c.moves[i] = (uint16_t)fixed[i];
            if (fixed[i] == MOVE_ID_RECOVER) pp_up[i] = -4;
        }
        c.n_moves = 4;
    } else {
        static mg_pool pool, base;
        pool.n = base.n = 0;
        /* 1. the level pool */
        static gc_learn_row rows[512];
        const int count = gc_level_moves(m, 1, true, true, c.trainer, rows, 512);
        if (count < 0) return false;
        for (int i = 0; i < count; i++) {
            const int learn_level = rows[i].level, id = rows[i].move;
            if (c.p.level < learn_level) break;
            if (pr_moves[id].unimplemented || pool_find(&pool, id) >= 0) continue;
            double weight = learn_level + gc_mg_const.base_level_weight_offset;
            if (learn_level == 0) weight = gc_mg_const.evolution_move_weight;
            else if (learn_level == 1 && pr_moves[id].power >= gc_mg_const.evo_move_bp_threshold) weight = gc_mg_const.relearn_move_weight;
            else if (learn_level == -1)
                weight = c.trainer && c.p.level >= gc_mg_const.relearn_level ? gc_mg_const.relearn_move_weight : 0;
            if (pool.n >= MG_POOL_MAX) return false;
            pool.e[pool.n].move = (uint16_t)id;
            pool.e[pool.n++].w = weight;
        }
        /* 2. a boss drops what a better move of its pool makes redundant, then filterMovePool; when that leaves nothing the
         * unfiltered pool is filtered again without the soft blocklists */
        if (c.boss || c.trainer) filter_superceded(&pool);
        if (c.trainer && !trainer_pools(&c, &pool)) return false;
        static mg_pool unfiltered;
        unfiltered = pool;
        filter_move_pool(&c, &pool, false);
        if (pool.n == 0 && unfiltered.n > 0) {
            pool = unfiltered;
            filter_move_pool(&c, &pool, true);
        }

        if (c.trainer) {
            for (int i = 0; i < pool.n; i++) {
                const int move = pool.e[i].move;
                if (mg_flag(move, GC_MGF_SACRIFICIAL)) pool.e[i].w *= .5;
                if (mg_flag(move, GC_MGF_TRAINER_BUFF)) pool.e[i].w *= 1.25;
                if (mg_flag(move, GC_MGF_CHARGING | GC_MGF_RECHARGE)) pool.e[i].w *= .7;
            }
        }
        /* 3. adjustDamageMoveWeights */
        double max_power = 40;
        for (int i = 0; i < pool.n; i++) {
            if (pr_moves[pool.e[i].move].category == MOVE_CATEGORY_STATUS) continue;
            max_power = fmax(max_power, effective_power(&c, pool.e[i].move));
            if (max_power >= gc_mg_const.move_power_ceiling) {
                max_power = gc_mg_const.move_power_ceiling;
                break;
            }
        }
        const double atk = c.p.stats[STAT_ATK], sp_atk = c.p.stats[STAT_SPATK];
        const double lower = fmin(atk, sp_atk), higher = fmax(atk, sp_atk);
        const int worse_category = atk > sp_atk ? MOVE_CATEGORY_SPECIAL : MOVE_CATEGORY_PHYSICAL;
        const double adjustment_ratio = fmin(js_pow(lower / higher, 3) * 2, 1);
        for (int i = 0; i < pool.n; i++) {
            const int move = pool.e[i].move;
            if (pr_moves[move].category == MOVE_CATEGORY_STATUS) continue;
            double w = pool.e[i].w;
            w *= fmax(0.25, fmin(1, effective_power(&c, move) / max_power));
            if (mg_flag(move, GC_MGF_DEF_ATK)) {
                const double def_ratio = c.p.stats[STAT_DEF] / higher;
                w *= fmin(js_pow(def_ratio, 3) * 1.3, 1.1);
            } else if (pr_moves[move].category == worse_category && !mg_flag(move, GC_MGF_PHOTON) && !mg_flag(move, GC_MGF_SHELL_SIDE)
                       && !(c.will_tera && (move == MOVE_ID_TERA_BLAST || move == MOVE_ID_TERA_STARSTORM))) {
                w *= adjustment_ratio;
            }
            pool.e[i].w = w;
        }
        /* 4. the base weights; a boss's weights count for more */
        double weight_multiplier = gc_mg_const.base_weight_multiplier;
        if (c.boss) weight_multiplier += gc_mg_const.boss_extra_weight_multiplier;
        for (int i = 0; i < pool.n; i++) {
            if (pool.e[i].w <= 0) continue;
            base.e[base.n].move = pool.e[i].move;
            base.e[base.n++].w = ceil(js_pow(pool.e[i].w, weight_multiplier) * 100);
        }

        /* 5. a signature move, then a STAB move unless the signature is one */
        const int signature = force_signature(&c, rng, &base);
        if (signature < 0 || pr_moves[signature].category == MOVE_CATEGORY_STATUS || !mg_has_type(&c, movegen_type(&c, signature)))
            force_stab(&c, rng, &base);

        /* 6. the rest */
        do {
            fill_remaining(&c, rng, &base);
        } while (base.n > 0 && filter_useless_moves(&c));   /* baseWeights.size > 0 (1.12.3.0; before: the pool the fill started from) */
    }

    /* An unsupported ability/stat operation must not publish a partial moveset
     * or consume the fallback caller's random stream. */
    if (c.bt.n_unported) { *rng = before; return false; }

    memset(m->b.moves, 0, sizeof m->b.moves);
    memset(m->b.pp_used, 0, sizeof m->b.pp_used);
    memset(m->b.pp_up, 0, sizeof m->b.pp_up);
    m->b.n_moves = 0;
    for (int i = 0; i < 4; i++) m->b.max_pp_override[i] = -1;
    for (int i = 0; i < c.n_moves; i++) {
        gc_mon_set_move(m, i, c.moves[i]);
        m->b.pp_up[i] = (int8_t)pp_up[i];
    }
    return true;
}

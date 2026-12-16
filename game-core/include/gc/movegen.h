/* The tables behind game-core's port of src/ai/ai-moveset-gen.ts (gen/out/gc_movegen_data.c, dumped by gen/dump-movegen.test.ts). */
#ifndef GC_MOVEGEN_H
#define GC_MOVEGEN_H
#include <stdbool.h>
#include <stdint.h>

/* src/data/balance/moves/moveset-generation.ts */
typedef struct {
    int base_level_weight_offset, evo_move_bp_threshold, evolution_move_weight, relearn_move_weight;
    double base_weight_multiplier;
    int move_power_ceiling, forced_signature_move_chance, level_based_denylist_threshold;
    double boss_extra_weight_multiplier;
    int common_tm_level, relearn_level;
    int priority_stab_level;   /* PRIORITY_STAB_LEVEL_CUTOFF: above it a priority move is not forced as the STAB move (1.12.3.0) */
} gc_mg_constants;
extern const gc_mg_constants gc_mg_const;

/* Trainer pools and caps, from the same pinned balance module and trainer configs. */
typedef struct {
    int tm_level[3], tm_weight[3], tm_cap_level[4];
    /* egg moves: the level they begin (all / the rare fourth), the weight cap, the share of the level pool's best weight, the caps' levels */
    int egg_level, rare_egg_level, egg_weight_max;
    double egg_to_level_weight;
    int egg_cap_level[4];
} gc_mg_trainer_constants;
extern const gc_mg_trainer_constants gc_mg_trainer_const;
extern const int gc_mg_tm_forbidden_count, gc_mg_trainer_egg_count;
extern const uint16_t gc_mg_tm_forbidden[];
extern const bool gc_mg_trainer_egg[];

/* gc_mg_move.flags */
enum {
    GC_MGF_CHARGING = 1 << 0, GC_MGF_RECHARGE = 1 << 1, GC_MGF_DELAYED = 1 << 2, GC_MGF_MULTIHIT_POWER_INC = 1 << 3,
    GC_MGF_MULTIHIT = 1 << 4, GC_MGF_DEF_ATK = 1 << 5, GC_MGF_PHOTON = 1 << 6, GC_MGF_SHELL_SIDE = 1 << 7,
    GC_MGF_FIXED_DAMAGE = 1 << 8, GC_MGF_TARGET_ATK_USER_ATK = 1 << 9, GC_MGF_SACRIFICIAL = 1 << 10,
    GC_MGF_SACRIFICIAL_ON_HIT = 1 << 11, GC_MGF_WEATHER_CHANGE = 1 << 12, GC_MGF_COND_TARGET_SLEEP = 1 << 13,
    GC_MGF_COND_USER_SLEEP = 1 << 14, GC_MGF_SELF_STATUS_SINGLE = 1 << 15, GC_MGF_THUNDER_ACC = 1 << 16,
    GC_MGF_STORM_ACC = 1 << 17, GC_MGF_ANTI_SUN = 1 << 18, GC_MGF_SLEEP_STATUS = 1 << 19, GC_MGF_SLEEP_SELF = 1 << 20,
    GC_MGF_POISON_ATTR = 1 << 21, GC_MGF_VARIABLE_TYPE = 1 << 22, GC_MGF_WEATHER_BALL_TYPE = 1 << 23,
    GC_MGF_TERA_CATEGORY = 1 << 24, GC_MGF_CALL_MOVE = 1 << 25, GC_MGF_HP_SPLIT = 1 << 26, GC_MGF_TERRAIN_CHANGE = 1 << 27,
    GC_MGF_TRAINER_BUFF = 1 << 28, GC_MGF_OHKO = 1 << 29,
};
/* gc_mg_move.vt_kind: the class of the move's last VariableMoveTypeAttr */
enum {
    GC_MGV_NONE, GC_MGV_FORM_CHANGE_ITEM, GC_MGV_TECHNO_BLAST, GC_MGV_AURA_WHEEL, GC_MGV_RAGING_BULL, GC_MGV_IVY_CUDGEL,
    GC_MGV_WEATHER_BALL, GC_MGV_HIDDEN_POWER, GC_MGV_TERA_BLAST, GC_MGV_TERA_STARSTORM, GC_MGV_MATCH_USER_TYPE,
    GC_MGV_TERRAIN_PULSE, GC_MGV_COMBINED_PLEDGE,
};
/* What the generator asks of a move beyond battle-core's pr_move: by MoveId */
typedef struct {
    uint32_t flags;
    uint8_t vt_kind;
    uint8_t boost_cat;          /* removeSelfStatBoost's category: 0 none, else MoveCategory + 1 */
    uint16_t weather_instant;   /* bit per WeatherType: isWeatherInstantCharge(move, weather) */
    uint8_t charge_sun;         /* an isChargingMove() whose WeatherInstantChargeAttr covers SUNNY */
} gc_mg_move;
extern const int gc_mg_move_count;
extern const gc_mg_move gc_mg_moves[];

/* gc_mg_ability.bits */
enum {
    GC_MGA_WEATHER_CHANGE = 1 << 0, GC_MGA_SUPPRESS_WEATHER = 1 << 1, GC_MGA_PREATTACK_WEATHER = 1 << 2,
    GC_MGA_IGNORE_CONTACT = 1 << 3, GC_MGA_DEF_POISON = 1 << 4, GC_MGA_ATK_POISON = 1 << 5, GC_MGA_ATK_TOXIC = 1 << 6,
    GC_MGA_ATK_TOXIC_NO_CONTACT = 1 << 7, GC_MGA_SUN_INSTANT = 1 << 8,
    GC_MGA_TERRAIN_SUMMON = 1 << 9, GC_MGA_GORILLA_TACTICS = 1 << 10,
};
typedef struct { uint16_t bits; int8_t summon_weather; } gc_mg_ability;   /* by AbilityId */
extern const int gc_mg_ability_count;
extern const gc_mg_ability gc_mg_abilities[];

/* FORCED_SIGNATURE_MOVES: a species' move (is_list 0) or list of moves (gc_mg_sig_moves[first .. first + n)) */
typedef struct { uint16_t species, first; uint8_t n, is_list; } gc_mg_signature;
extern const uint16_t gc_mg_sig_moves[];
extern const int gc_mg_sig_count;
extern const gc_mg_signature gc_mg_signatures[];
/* FORCED_RIVAL_SIGNATURE_MOVES: the rival's own list (forceSignatureMove tries it first for a Pokemon made by getRandomRivalPartyMemberFunc, then the common one) */
extern const uint16_t gc_mg_rival_sig_moves[];
extern const int gc_mg_rival_sig_count;
extern const gc_mg_signature gc_mg_rival_signatures[];
/* moves with a RequireTypeCondition (1.12.3.0: Burn Up, Double Shock): the type the user must have */
typedef struct { uint16_t move; uint8_t type; } gc_mg_require_type;
extern const int gc_mg_require_type_count;
extern const gc_mg_require_type gc_mg_require_types[];
extern const int gc_mg_stab_blacklist_count;
extern const uint16_t gc_mg_stab_blacklist[];

/* the boss and trainer blocklists: FORBIDDEN_SINGLES_MOVES, LEVEL_BASED_DENYLIST and EXCLUDED_MOVES_FOR_WORSE_OFFENSIVE_STAT (sorted
 * move ids), getSpeciesDeniedOffensiveStat (form -1 = every form; stat 0 denies physical moves, 1 special) and SUPERCEDED_MOVES
 * (a move and the moves, gc_mg_superceded_moves[first .. first + n), that make it redundant; sorted by move) */
typedef struct { uint16_t species; int8_t form; uint8_t stat; } gc_mg_offstat;
typedef struct { uint16_t move, first; uint8_t n; } gc_mg_superceded;
extern const int gc_mg_forbidden_singles_count, gc_mg_level_denylist_count, gc_mg_offstat_exempt_count, gc_mg_offstat_count, gc_mg_superceded_count;
extern const uint16_t gc_mg_forbidden_singles[], gc_mg_level_denylist[], gc_mg_offstat_exempt[], gc_mg_superceded_moves[];
extern const gc_mg_offstat gc_mg_offstats[];
extern const gc_mg_superceded gc_mg_supercededs[];

/* Move.effectivePowerAbilityCheck for an ability: the result a (ability, move) gets when nothing about the user matters
 * (dim 0), and where one of these does (dim 1 weather = WeatherType, 2 gender = Gender (move 0: every damaging move), 3 Flying, 4 the move's type =
 * PokemonType, including ability changes to ordinary moves): by (ability, move, dim, val) */
typedef struct { uint16_t ability, move; uint8_t dim, val; double power_mult, acc_mult; uint8_t instant, max_multi; } gc_mg_pow;
extern const int gc_mg_pow_count;
extern const gc_mg_pow gc_mg_pows[];
#endif

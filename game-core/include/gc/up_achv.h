/*
 * gc_up_achv: upstream's own achievements (src/system/achv.ts `achvs`, 76), the ones every PokeRogue profile has. The custom ones of gc/achv.h are
 * lorenzo's and have rewards; these have none (upstream's give a score and a toast, and TERASTALLIZE opens the Tera type in the starter select
 * and the summary). Each was validated upstream by a `validateAchv(achvs.X)` or `validateAchvs(SomeClass, args)` call at one place of play; here
 * each of those places makes the same call: gc_up_achv_unlock for a plain one whose event happened, gc_up_achv_money / _damage / _heal / _level for
 * the classes that compare an amount, gc_up_achv_challenge_win for ChallengeAchv at the win of a Challenge run. They set the flag of the achievement in
 * `gc_system.achievement_flags` (nothing else: no reward, no date) and return how many were new; an app that wants a toast compares the flags
 * before and after (gc_up_achv_slot).
 *
 * The table (gc_up_achv_defs) is dumped from the pinned upstream by gen/dump-achvs.test.ts. Their slots in achievement_flags are 192.. (gc/achv.h
 * GC_ACHV_UPSTREAM_FIRST): the seven that were ported first keep the slots they were given (GC_ACHV_CLASSIC_VICTORY.. in gc/system.h), the other 69
 * follow in table order from GC_ACHV_UPSTREAM_FIRST + 7, so a profile never sees one move.
 */
#ifndef GC_UP_ACHV_H
#define GC_UP_ACHV_H

#include <stdbool.h>
#include <stdint.h>

#include "gc/system.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The class of an achievement (upstream's Achv subclass) and, for the ones that compare an amount, the amount. */
enum {
    GC_UKIND_PLAIN,      /* Achv: no condition of its own, validated when its event happens */
    GC_UKIND_MONEY,      /* MoneyAchv: the wallet holds `amount` (the amount of money) */
    GC_UKIND_RIBBON,     /* RibbonAchv: gameStats.ribbonsOwned >= amount */
    GC_UKIND_DAMAGE,     /* DamageAchv: one hit of at least `amount` */
    GC_UKIND_HEAL,       /* HealAchv: one heal of at least `amount` */
    GC_UKIND_LEVEL,      /* LevelAchv: a Pokemon reaching level `amount` */
    GC_UKIND_MODIFIER,   /* ModifierAchv: a modifier added (the Mini Black Hole) */
    GC_UKIND_CHALLENGE,  /* ChallengeAchv: the challenges of a won Challenge run */
    GC_UKIND_MONOTYPE,   /* MonoTypeChallengeAchv: amount = the PokemonType (the challenge's value is that + 1) */
};

typedef struct {
    const char *id;     /* the key of `achvs`, also the id upstream's achvUnlocks keeps it by ("_10_RIBBONS") */
    const char *key;    /* localization key: achv:<key>.name / .description */
    const char *icon;   /* iconImage, a frame of the achievements atlas */
    uint16_t score;
    uint8_t secret;     /* setSecret: hidden in the list until unlocked (or until its parent is) */
    int8_t parent;      /* index of the achievement whose unlock reveals this secret one, -1 none */
    uint8_t kind;       /* GC_UKIND_* */
    uint32_t amount;
} gc_up_achv_def;

/* The table, in `achvs` order (dumped: gen/out/gc_achvs.c). */
extern const gc_up_achv_def gc_up_achv_defs[];
extern const int gc_up_achv_count;
#define GC_UACHV_COUNT 76

/* The index of each achievement in the table: GC_UACHV_<name of the key of `achvs`, without a leading underscore>. gc_up_achv_test checks the
 * names against the dump. */
#define GC_UACHV_LIST(X) \
    X(CLASSIC_VICTORY) X(10_RIBBONS) X(25_RIBBONS) X(50_RIBBONS) X(75_RIBBONS) X(100_RIBBONS) \
    X(10K_MONEY) X(100K_MONEY) X(1M_MONEY) X(10M_MONEY) \
    X(250_DMG) X(1000_DMG) X(2500_DMG) X(10000_DMG) \
    X(250_HEAL) X(1000_HEAL) X(2500_HEAL) X(10000_HEAL) \
    X(LV_100) X(LV_250) X(LV_1000) \
    X(TRANSFER_MAX_STAT_STAGE) X(MAX_FRIENDSHIP) X(MEGA_EVOLVE) X(GIGANTAMAX) X(TERASTALLIZE) X(STELLAR_TERASTALLIZE) X(SPLICE) X(MINI_BLACK_HOLE) \
    X(HIDDEN_ABILITY) X(PERFECT_IVS) X(SEE_SHINY) X(SHINY_PARTY) \
    X(CATCH_SUB_LEGENDARY) X(CATCH_MYTHICAL) X(CATCH_LEGENDARY) \
    X(HATCH_SUB_LEGENDARY) X(HATCH_MYTHICAL) X(HATCH_LEGENDARY) X(HATCH_SHINY) \
    X(DAILY_VICTORY) X(FRESH_START) X(NUZLOCKE) X(INVERSE_BATTLE) X(FLIP_STATS) \
    X(MONO_GEN_ONE_VICTORY) X(MONO_GEN_TWO_VICTORY) X(MONO_GEN_THREE_VICTORY) X(MONO_GEN_FOUR_VICTORY) X(MONO_GEN_FIVE_VICTORY) \
    X(MONO_GEN_SIX_VICTORY) X(MONO_GEN_SEVEN_VICTORY) X(MONO_GEN_EIGHT_VICTORY) X(MONO_GEN_NINE_VICTORY) \
    X(MONO_NORMAL) X(MONO_FIGHTING) X(MONO_FLYING) X(MONO_POISON) X(MONO_GROUND) X(MONO_ROCK) X(MONO_BUG) X(MONO_GHOST) X(MONO_STEEL) \
    X(MONO_FIRE) X(MONO_WATER) X(MONO_GRASS) X(MONO_ELECTRIC) X(MONO_PSYCHIC) X(MONO_ICE) X(MONO_DRAGON) X(MONO_DARK) X(MONO_FAIRY) \
    X(PASSIVES_CHALLENGE) X(UNEVOLVED_CLASSIC_VICTORY) X(FLIP_INVERSE) X(BREEDERS_IN_SPACE)
#define GC_UACHV_ENUM_(n) GC_UACHV_##n,
enum { GC_UACHV_LIST(GC_UACHV_ENUM_) GC_UACHV_END_ };
#undef GC_UACHV_ENUM_
typedef char gc_up_achv_count_matches[GC_UACHV_END_ == GC_UACHV_COUNT ? 1 : -1];

/* AchvTier (Achv.getTier): from the score. */
enum { GC_UACHV_TIER_COMMON, GC_UACHV_TIER_GREAT, GC_UACHV_TIER_ULTRA, GC_UACHV_TIER_ROGUE, GC_UACHV_TIER_MASTER };
int gc_up_achv_tier(int idx);

/* The slot of achievement `idx` in gc_system.achievement_flags (GC_ACHV_UPSTREAM_FIRST..GC_ACHV_UPSTREAM_FIRST + 75); -1 for an index outside the table. */
int gc_up_achv_slot(int idx);
bool gc_up_achv_unlocked(const gc_system *sys, int idx);
/* The achievement shown when this one is secret and locked: hidden = secret, not unlocked, and its parent (if any) not unlocked either (achvs-ui-handler). */
bool gc_up_achv_hidden(const gc_system *sys, int idx);

/* validateAchv(achvs.X) for an achievement whose condition holds: unlocks it once. True when it is new. */
bool gc_up_achv_unlock(gc_system *sys, int idx);

/* validateAchvs(MoneyAchv): the four wallet ones against `money` (addMoney). Returns how many are new. */
int gc_up_achv_money(gc_system *sys, double money);
/* validateAchvs(DamageAchv, finalDmg): one hit of a player's Pokemon (MoveEffectPhase). */
int gc_up_achv_damage(gc_system *sys, int32_t damage);
/* validateAchvs(HealAchv, healAmount): one heal of a player's Pokemon (PokemonHealPhase). */
int gc_up_achv_heal(gc_system *sys, int32_t amount);
/* validateAchvs(LevelAchv, level): a player's Pokemon levelling up to `level` (LevelUpPhase). */
int gc_up_achv_level(gc_system *sys, int level);

struct gc_run;
struct gc_mon;
/* A wild or obtained Pokemon joins the player (AttemptCapturePhase.catch, catchPokemon, addPokemonDataToDexAndValidateAchievements, Weird Dream): HIDDEN_ABILITY (its
 * hidden ability, the fusion half's if it is a fusion), CATCH_SUB_LEGENDARY / _LEGENDARY / _MYTHICAL (its own species). Returns how many are new. */
int gc_up_achv_caught(gc_system *sys, const struct gc_mon *m);
/* EggHatchPhase.doReveal / EggLapsePhase: HATCH_SUB_LEGENDARY / _LEGENDARY / _MYTHICAL / _SHINY (isShiny: its own shine, or the fusion half's). */
int gc_up_achv_hatched(gc_system *sys, const struct gc_mon *m);
/* A wild Pokemon on the field (EncounterPhase): SEE_SHINY when it is shiny. */
int gc_up_achv_saw(gc_system *sys, const struct gc_mon *m);
/* The party as it stands (a catch added to it, an encounter beginning): SHINY_PARTY when all six are shiny. */
int gc_up_achv_party(gc_system *sys, const struct gc_run *run);
/* A battle begins (EncounterPhase): a wild Pokemon in view that is shiny (SEE_SHINY: wild battles only), and a party of six shiny ones (SHINY_PARTY: any battle). Returns the count unlocked. */
int gc_up_achv_encounter(gc_system *sys, const struct gc_run *run);
/* TrainerVictoryPhase: BREEDERS_IN_SPACE for a Breeder or Expert Pokemon Breeder beaten in the Space biome (`biome` a BiomeId, `trainer_type` a TrainerType). */
int gc_up_achv_trainer_won(gc_system *sys, int biome, int trainer_type);

/* GameData.incrementRibbonCount: the ribbon achievements from the number of ribbons owned (>= 100, 75, 50, 25, 10), after a ribbon is counted. */
int gc_up_achv_ribbons(gc_system *sys, uint32_t ribbons_owned);

/* addModifier -> validateAchvs(ModifierAchv, modifier): `item_key` is the key of the modifier type added (the Mini Black Hole's "MINI_BLACK_HOLE"). */
int gc_up_achv_modifier(gc_system *sys, const char *item_key);

/* How many challenges a run keeps (gc_challenge_set: GC_CHALLENGE_COUNT of gc/run.h, checked in gc_up_achv.c). */
#define GC_UACHV_CHALLENGES 12
/* The ChallengeAchv a won Challenge run earns, as GameOverPhase asks them: for each challenge `c` of the mode, validateAchvs(ChallengeAchv, c). `value` is the
 * run's challenges (CHALLENGES_* order, gc_challenge_set). `met` (GC_UACHV_COUNT bytes, may be NULL) is set to 1 for each achievement of the kind GC_UKIND_CHALLENGE
 * and GC_UKIND_MONOTYPE that holds (whether or not it was unlocked before). Returns how many were new. */
int gc_up_achv_challenge_win(gc_system *sys, const uint8_t value[GC_UACHV_CHALLENGES], uint8_t met[GC_UACHV_COUNT]);

#ifdef __cplusplus
}
#endif

#endif

/* Upstream's own achievements (gc/up_achv.h): the table's slots, and the conditions of the classes that compare an amount or read the challenges.
 * The call sites (damage, heal, level, money, catches, hatches, Terastallization...) are where upstream calls validateAchv; see the header. */
#include "internal.h"
#include "gc/up_achv.h"

typedef char gc_up_achv_challenges_fit[GC_UACHV_CHALLENGES == GC_CHALLENGE_COUNT ? 1 : -1];

/* The seven that were ported first (gc_classic.c, gc/system.h) have slots of their own; the rest follow them in table order. */
static bool first_seven(int idx)
{
    return idx == GC_UACHV_CLASSIC_VICTORY || idx == GC_UACHV_UNEVOLVED_CLASSIC_VICTORY || (idx >= GC_UACHV_10_RIBBONS && idx <= GC_UACHV_100_RIBBONS);
}

int gc_up_achv_slot(int idx)
{
    if (idx < 0 || idx >= GC_UACHV_COUNT) return -1;
    if (idx == GC_UACHV_CLASSIC_VICTORY) return GC_ACHV_CLASSIC_VICTORY;
    if (idx == GC_UACHV_UNEVOLVED_CLASSIC_VICTORY) return GC_ACHV_UNEVOLVED_CLASSIC;
    if (idx >= GC_UACHV_10_RIBBONS && idx <= GC_UACHV_100_RIBBONS) return GC_ACHV_10_RIBBONS + (idx - GC_UACHV_10_RIBBONS);
    int n = 0;
    for (int i = 0; i < idx; i++)
        if (!first_seven(i)) n++;
    return GC_ACHV_100_RIBBONS + 1 + n;
}

int gc_up_achv_tier(int idx)
{
    if (idx < 0 || idx >= GC_UACHV_COUNT) return GC_UACHV_TIER_COMMON;
    const int score = gc_up_achv_defs[idx].score;
    return score >= 100 ? GC_UACHV_TIER_MASTER : score >= 75 ? GC_UACHV_TIER_ROGUE : score >= 50 ? GC_UACHV_TIER_ULTRA : score >= 25 ? GC_UACHV_TIER_GREAT : GC_UACHV_TIER_COMMON;
}

bool gc_up_achv_unlocked(const gc_system *sys, int idx)
{
    const int slot = gc_up_achv_slot(idx);
    return sys && slot >= 0 && sys->achievement_flags[slot] != 0;
}

bool gc_up_achv_hidden(const gc_system *sys, int idx)
{
    if (idx < 0 || idx >= GC_UACHV_COUNT || !gc_up_achv_defs[idx].secret || gc_up_achv_unlocked(sys, idx)) return false;
    const int parent = gc_up_achv_defs[idx].parent;
    return parent < 0 || !gc_up_achv_unlocked(sys, parent);
}

bool gc_up_achv_unlock(gc_system *sys, int idx)
{
    const int slot = gc_up_achv_slot(idx);
    if (!sys || slot < 0 || sys->achievement_flags[slot]) return false;
    sys->achievement_flags[slot] = 1;
    return true;
}

/* validateAchvs(<class>, value): every achievement of the kind, in table order, whose amount `met` says is reached */
static int amount_reached(gc_system *sys, int kind, double value)
{
    int n = 0;
    for (int i = 0; i < GC_UACHV_COUNT; i++)
        if (gc_up_achv_defs[i].kind == kind && value >= (double)gc_up_achv_defs[i].amount && gc_up_achv_unlock(sys, i)) n++;
    return n;
}

int gc_up_achv_money(gc_system *sys, double money) { return sys ? amount_reached(sys, GC_UKIND_MONEY, money) : 0; }
int gc_up_achv_damage(gc_system *sys, int32_t damage) { return sys ? amount_reached(sys, GC_UKIND_DAMAGE, damage) : 0; }
int gc_up_achv_heal(gc_system *sys, int32_t amount) { return sys ? amount_reached(sys, GC_UKIND_HEAL, amount) : 0; }
int gc_up_achv_level(gc_system *sys, int level) { return sys ? amount_reached(sys, GC_UKIND_LEVEL, level) : 0; }

int gc_up_achv_ribbons(gc_system *sys, uint32_t ribbons_owned) { return sys ? amount_reached(sys, GC_UKIND_RIBBON, (double)ribbons_owned) : 0; }

/* Pokemon.isShiny(): its own shine, or the fusion half's */
static bool is_shiny(const gc_mon *m) { return m->b.shiny || (m->b.fusion_species && m->fusion_shiny); }

static int rarity_achvs(gc_system *sys, const gc_mon *m, int sub, int legendary, int mythical)
{
    const pr_species *sp = gc_species(m->b.species);   /* `pokemon.species`: its own species, not a fusion half */
    const unsigned rarity = sp ? sp->rarity : 0;
    int n = 0;
    if ((rarity & 1) && gc_up_achv_unlock(sys, sub)) n++;
    if ((rarity & 2) && gc_up_achv_unlock(sys, legendary)) n++;
    if ((rarity & 4) && gc_up_achv_unlock(sys, mythical)) n++;
    return n;
}

int gc_up_achv_caught(gc_system *sys, const gc_mon *m)
{
    if (!sys || !m || !gc_species(m->b.species)) return 0;
    int n = 0;
    /* speciesForm.abilityHidden && abilityIndex === speciesForm.getAbilityCount() - 1 (3 abilities), on the fusion half when there is one */
    const bool fused = m->b.fusion_species != 0;
    const pr_form *form = fused ? gc_form(m->b.fusion_species, m->b.fusion_form) : gc_form(m->b.species, m->b.form);
    const int ability_index = fused ? m->b.fusion_ability_index : m->ability_index;
    if (form && form->ability_hidden && ability_index == 2 && gc_up_achv_unlock(sys, GC_UACHV_HIDDEN_ABILITY)) n++;
    return n + rarity_achvs(sys, m, GC_UACHV_CATCH_SUB_LEGENDARY, GC_UACHV_CATCH_LEGENDARY, GC_UACHV_CATCH_MYTHICAL);
}

int gc_up_achv_hatched(gc_system *sys, const gc_mon *m)
{
    if (!sys || !m || !gc_species(m->b.species)) return 0;
    int n = rarity_achvs(sys, m, GC_UACHV_HATCH_SUB_LEGENDARY, GC_UACHV_HATCH_LEGENDARY, GC_UACHV_HATCH_MYTHICAL);
    if (is_shiny(m) && gc_up_achv_unlock(sys, GC_UACHV_HATCH_SHINY)) n++;
    return n;
}

int gc_up_achv_saw(gc_system *sys, const gc_mon *m)
{
    return sys && m && is_shiny(m) && gc_up_achv_unlock(sys, GC_UACHV_SEE_SHINY) ? 1 : 0;
}

int gc_up_achv_party(gc_system *sys, const gc_run *run)
{
    if (!sys || !run || run->n_party != 6) return 0;   /* getPlayerParty().filter(isShiny).length === PLAYER_PARTY_MAX_SIZE */
    for (int i = 0; i < run->n_party; i++)
        if (!is_shiny(&run->party[i])) return 0;
    return gc_up_achv_unlock(sys, GC_UACHV_SHINY_PARTY) ? 1 : 0;
}

int gc_up_achv_encounter(gc_system *sys, const gc_run *run)
{
    if (!sys || !run) return 0;
    int n = 0;
    if (run->battle_type == BATTLE_TYPE_WILD)   /* doEncounterCommon: BattleType.WILD, each enemyField Pokemon isShiny() -> validateAchv(SEE_SHINY) */
        for (int i = 0; i < run->n_enemy && i < 6; i++) n += gc_up_achv_saw(sys, &run->enemy[i]);
    return n + gc_up_achv_party(sys, run);   /* doEncounter: getPlayerParty().filter(isShiny).length === PLAYER_PARTY_MAX_SIZE, whatever the battle */
}

int gc_up_achv_trainer_won(gc_system *sys, int biome, int trainer_type)
{
    if (biome != BIOME_ID_SPACE || (trainer_type != TRAINER_TYPE_BREEDER && trainer_type != TRAINER_TYPE_EXPERT_POKEMON_BREEDER)) return 0;
    return gc_up_achv_unlock(sys, GC_UACHV_BREEDERS_IN_SPACE) ? 1 : 0;
}

int gc_up_achv_modifier(gc_system *sys, const char *item_key)
{
    /* `modifier instanceof TurnHeldItemTransferModifier`: the Mini Black Hole is the only modifier type that makes one */
    if (!sys || !item_key || strcmp(item_key, "MINI_BLACK_HOLE")) return 0;
    return gc_up_achv_unlock(sys, GC_UACHV_MINI_BLACK_HOLE) ? 1 : 0;
}

/* achv.ts's block helpers over the run's challenges (a challenge with value 0 is off) */
static bool inverse_flip_block(const uint8_t *v) { return v[CHALLENGES_INVERSE_BATTLE] > 0 || v[CHALLENGES_FLIP_STAT] > 0; }
static bool passives_block(const uint8_t *v) { return v[CHALLENGES_PASSIVES] == 2; }
/* randomizerChallengesAchvBlock: the Moveset or the Ability Randomizer */
static bool moveset_block(const uint8_t *v) { return v[CHALLENGES_MOVESET_RANDOMIZER] > 0 || v[CHALLENGES_ABILITY_RANDOMIZER] > 0; }
/* isNuzlockeChallenge: Fresh Start, Limited Catch and Hardcore all on */
static bool nuzlocke(const uint8_t *v) { return v[CHALLENGES_FRESH_START] && v[CHALLENGES_LIMITED_CATCH] && v[CHALLENGES_HARDCORE]; }

/* The ChallengeAchv `idx`'s condition for the challenge `c` (its id; its value is v[c]) of the run's challenges v. */
static bool challenge_met(int idx, int c, const uint8_t *v)
{
    const int cv = v[c];
    const bool plain_blocks = !inverse_flip_block(v) && !passives_block(v) && !moveset_block(v);   /* a Fresh Start / mono generation / mono type win */
    switch (idx) {
    case GC_UACHV_FRESH_START: return c == CHALLENGES_FRESH_START && cv == 1 && plain_blocks;
    case GC_UACHV_NUZLOCKE: return nuzlocke(v) && !inverse_flip_block(v) && !passives_block(v);   /* ignores `c` and the moveset randomizer */
    case GC_UACHV_INVERSE_BATTLE: return c == CHALLENGES_INVERSE_BATTLE && cv > 0 && !moveset_block(v);
    case GC_UACHV_FLIP_STATS: return c == CHALLENGES_FLIP_STAT && cv > 0 && !moveset_block(v);
    case GC_UACHV_PASSIVES_CHALLENGE: return c == CHALLENGES_PASSIVES && cv > 0 && !inverse_flip_block(v) && !moveset_block(v);
    case GC_UACHV_FLIP_INVERSE: return c == CHALLENGES_FLIP_STAT && cv > 0 && v[CHALLENGES_INVERSE_BATTLE] > 0 && !moveset_block(v);
    default: break;
    }
    if (idx >= GC_UACHV_MONO_GEN_ONE_VICTORY && idx <= GC_UACHV_MONO_GEN_NINE_VICTORY)
        return c == CHALLENGES_SINGLE_GENERATION && cv == idx - GC_UACHV_MONO_GEN_ONE_VICTORY + 1 && plain_blocks;
    if (gc_up_achv_defs[idx].kind == GC_UKIND_MONOTYPE)
        return c == CHALLENGES_SINGLE_TYPE && cv == (int)gc_up_achv_defs[idx].amount + 1 && plain_blocks;
    return false;
}

int gc_up_achv_challenge_win(gc_system *sys, const uint8_t value[GC_UACHV_CHALLENGES], uint8_t met[GC_UACHV_COUNT])
{
    if (met) memset(met, 0, GC_UACHV_COUNT);
    if (!value) return 0;
    int n = 0;
    /* globalScene.gameMode.challenges.forEach(c => validateAchvs(ChallengeAchv, c)): every challenge of the mode, on or off */
    for (int c = 0; c < GC_UACHV_CHALLENGES; c++) {
        for (int i = 0; i < GC_UACHV_COUNT; i++) {
            const int kind = gc_up_achv_defs[i].kind;
            if ((kind != GC_UKIND_CHALLENGE && kind != GC_UKIND_MONOTYPE) || !challenge_met(i, c, value)) continue;
            if (met) met[i] = 1;
            if (sys && gc_up_achv_unlock(sys, i)) n++;
        }
    }
    return n;
}

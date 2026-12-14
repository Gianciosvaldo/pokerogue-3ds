#include "pr/ability_randomizer.h"
#include <string.h>

static struct { int value; pr_seedstr seed; bool cost_applies; } ctx;

void pr_ability_randomizer_set(int value, const pr_seedstr *seed)
{
    memset(&ctx.seed, 0, sizeof ctx.seed);
    if (seed) ctx.seed = *seed;
    ctx.value = value;
    ctx.cost_applies = value > 0;
}

void pr_ability_randomizer_set_cost_applies(bool applies) { ctx.cost_applies = ctx.value > 0 && applies; }

int pr_ability_randomizer_value(void) { return ctx.value; }

#define AB_FLAG_UNIMPLEMENTED (1u << 5)

static bool disallowed(int id)
{
    switch (id) {
    case ABILITY_ID_NONE: case ABILITY_ID_COMMANDER:
    /* the form-change abilities */
    case ABILITY_ID_DISGUISE: case ABILITY_ID_FORECAST: case ABILITY_ID_GULP_MISSILE: case ABILITY_ID_HUNGER_SWITCH:
    case ABILITY_ID_ICE_FACE: case ABILITY_ID_MULTITYPE: case ABILITY_ID_POWER_CONSTRUCT: case ABILITY_ID_RKS_SYSTEM:
    case ABILITY_ID_SCHOOLING: case ABILITY_ID_SHIELDS_DOWN: case ABILITY_ID_STANCE_CHANGE: case ABILITY_ID_TERA_SHIFT:
    case ABILITY_ID_ZEN_MODE: case ABILITY_ID_ZERO_TO_HERO:
    /* the negative ones (Emergency Exit by itself is fine, Wimp Out is left out so it is not doubled) */
    case ABILITY_ID_DEFEATIST: case ABILITY_ID_KLUTZ: case ABILITY_ID_NORMALIZE: case ABILITY_ID_SLOW_START:
    case ABILITY_ID_STALL: case ABILITY_ID_TRUANT: case ABILITY_ID_WIMP_OUT:
        return true;
    default:
        return false;
    }
}

const uint16_t *pr_ability_randomizer_ids(int *count)
{
    static uint16_t ids[PR_ABILITY_COUNT];
    static int n = -1;
    if (n < 0) {
        n = 0;
        for (int i = 0; i < PR_ABILITY_COUNT; i++) {
            const pr_ability *a = &pr_abilities[i];
            if ((i && !a->id) || disallowed(a->id) || (a->flags & AB_FLAG_UNIMPLEMENTED)) continue;
            ids[n++] = a->id;
        }
    }
    if (count) *count = n;
    return ids;
}

/* executeWithSeedOffset(() => randSeedItem(validAbilityIds), 500 * speciesId + abilityId) */
static uint16_t roll(int species, uint16_t ability)
{
    int n;
    const uint16_t *ids = pr_ability_randomizer_ids(&n);
    if (n == 1) return ids[0];
    pr_seedstr s;
    pr_rng r;
    pr_seed_shift(&s, &ctx.seed, 500 * species + ability);
    pr_rng_sow(&r, &s);
    return ids[pr_rng_integer_in_range(&r, 0, n - 1)];
}

uint16_t pr_species_ability(int species, uint16_t ability)
{
    if (!ctx.value) return ability;
    if (ctx.value > 2) {
        switch (ability) {
        case ABILITY_ID_SCHOOLING: case ABILITY_ID_POWER_CONSTRUCT: case ABILITY_ID_BATTLE_BOND: case ABILITY_ID_DISGUISE:
        case ABILITY_ID_ICE_FACE: case ABILITY_ID_ZERO_TO_HERO: case ABILITY_ID_TERA_SHIFT: case ABILITY_ID_TERA_SHELL:
        case ABILITY_ID_TERAFORM_ZERO:
            return ability;
        default:
            break;
        }
    }
    return roll(species, ability);
}

uint16_t pr_species_passive(int species, uint16_t passive)
{
    return ctx.value < 2 ? passive : roll(species, passive);
}

uint16_t pr_form_ability(const pr_form *f, int ability_index)
{
    const uint16_t id = ability_index == 0 ? f->ability1 : ability_index == 1 ? f->ability2 : f->ability_hidden;
    return pr_species_ability(f->species, id);
}

int pr_ability_randomizer_cost_delta(int species)
{
    if (!ctx.cost_applies) return 0;
    switch (species) {
    case SPECIES_ID_NINCADA: return -2;   /* 4 -> 2 */
    case SPECIES_ID_MEDITITE: return -1;  /* 3 -> 2 */
    case SPECIES_ID_AZURILL: return -1;   /* 4 -> 3 */
    case SPECIES_ID_DEWPIDER: return -1;  /* 3 -> 2 */
    case SPECIES_ID_ARCHEN: return 1;     /* 3 -> 4 */
    case SPECIES_ID_SLAKOTH: return 2;    /* 4 -> 6 */
    case SPECIES_ID_REGIGIGAS: return 1;  /* 7 -> 8 */
    default: return 0;
    }
}

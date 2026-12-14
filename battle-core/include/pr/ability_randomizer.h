/* AbilityRandomizerChallenge (src/data/challenge.ts at upstream 0b777a9, a7e8796f6): the species' innate abilities and passive replaced by a roll
 * on the run seed. PokemonSpeciesForm.getAbility and PokemonSpecies.getPassiveAbility run their result through applyChallenges
 * (SPECIES_ABILITY_MODIFY, PASSIVE_ABILITY_MODIFY); pr_form_ability / pr_species_passive are those two hooks. The Pokemon structs carry no run, so the
 * run's value and seed are kept here (one run at a time, as the Moveset Randomizer's are in game-core): game-core sets them at every challenge sync. */
#ifndef PR_ABILITY_RANDOMIZER_H
#define PR_ABILITY_RANDOMIZER_H
#include <stdbool.h>
#include <stdint.h>
#include "pr/rng.h"
#include "pr_data.h"

/* value 0 off, 1 abilities, 2 abilities and passives, 3 the same except the form-change abilities; the seed is globalScene.seed */
void pr_ability_randomizer_set(int value, const pr_seedstr *seed);
int pr_ability_randomizer_value(void);

/* the abilities a roll can pick, in upstream's order (every AbilityId but NONE, Commander, the form-change and the negative abilities, and the ones
 * upstream marks unimplemented; Special Order (id 320, upstream's 1.12.3.0 ability the port carries) is the last one) */
const uint16_t *pr_ability_randomizer_ids(int *count);

/* applySpeciesAbilityModify: what getAbility(index) returns for a species whose form holds `ability` in that slot (NONE included) */
uint16_t pr_species_ability(int species, uint16_t ability);
/* applyPassiveAbilityModify: likewise for the passive the registry holds */
uint16_t pr_species_passive(int species, uint16_t passive);

/* PokemonSpeciesForm.getAbility(abilityIndex) of the form of `species` (index 0 ability1, 1 ability2, else the hidden one) */
uint16_t pr_form_ability(const pr_form *form, int ability_index);

/* applyStarterCost: the cost change of the seven species the challenge re-prices (0 for the others), applied before the candy reductions.
 * applyChallenges stops at the first challenge that answers true and Fresh Start (listed before it) always does, so with Fresh Start on the change is
 * not applied: game-core says so with pr_ability_randomizer_set_cost_applies. */
int pr_ability_randomizer_cost_delta(int species);
void pr_ability_randomizer_set_cost_applies(bool applies);
#endif

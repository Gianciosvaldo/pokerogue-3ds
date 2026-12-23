/*
 * egsummary_feed: what the Egg Summary's model (egsummary_model.h) is given for a hatch, from the port's data: the hatch event, the profile, and
 * battle-core's / game-core's tables. Each lookup answers what upstream's own call answers for the same species (compared with upstream's real
 * handler in tests/egsummary_feed_test.c: the same fixture as the model's):
 *   esf_species_tier        speciesDataRegistry.getEggTier(species)
 *   esf_root_abilities      the root species' getAbility(0), (1), (2)
 *   esf_ability             Pokemon.getAbility(true) of the hatched Pokemon: the form's ability at its ability index, a NONE being ability 1
 *   esf_egg_moves           speciesEggMoves[species]
 *   esf_form_text           PokemonSpecies.getFormNameToDisplay(form), through the locale: "" when the species has no form text
 */
#ifndef GM_EGSUMMARY_FEED_H
#define GM_EGSUMMARY_FEED_H

#include <stdbool.h>

#include "egsummary_model.h"
#include "gc/run.h"
#include "gc/system.h"

#ifdef __cplusplus
extern "C" {
#endif

int esf_species_tier(int species);
void esf_root_abilities(int species, int out[3]);
int esf_ability(int species, int form, int ability_index);
void esf_egg_moves(int species, int out[4]); /* move ids, -1 each when the species has none */
/* The locale lookups the form text needs (the app's i18n; the test's fixture): exists(key) and text(key) for "pokemonForm:..." and "pokemonInfo:type..." keys */
typedef struct {
  bool (*exists)(void* ud, const char* key);
  const char* (*text)(void* ud, const char* key);
  void* ud;
} esf_i18n;
/* upstream's toPascalCase over ASCII text ("hero-of-many-battles" -> "HeroOfManyBattles") */
void esf_pascal(const char* in, char* out, int n);
/* PokemonSpecies.getFormNameToDisplay(form), without its "append the species name" mode: the locale text of the form's key: Arceus' type, the battle forms
 * (Mega, Primal, Gigantamax, Eternamax), "pokemonForm:<species><FormKey>" else the root species' key else the form key in Pascal case, the four custom names and the
 * regional forms' region ("Alolan Form"). Written into out; returns out. text(key) is what i18next.t gives, also for a key it lacks. */
const char* esf_form_text(int species, int form, const esf_i18n* i18n, char* out, int n);

/* The model's record for the hatch `e` (a GC_EV_EGG_HATCH event), with the candy and egg moves the profile holds now. */
void esf_hatch_of(const gc_event* e, const gc_system* sys, esm_hatch* out);

#ifdef __cplusplus
}
#endif
#endif

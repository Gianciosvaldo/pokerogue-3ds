/*
 * starter_data: what the starter select screen (menus/starter.c) gets from the game: the species the player can choose from,
 * what the panel shows for one, and the team handed to game-core when the player confirms.
 *
 * Everything comes from the system data (game-core's gc_system: the dex and the starter unlocks), through game-core's own
 * rules: gc_starter_cost / gc_starter_value for the cost, gc_starter_is_available for what may be picked and
 * gc_starter_budget for the limit. Nothing is decided here that game-core already decides.
 *
 * A species is picked with the defaults upstream chooses for one with no stored preference (getStarterDetailsFromPreferences at the
 * pinned commit, src/ui/utils/starter-select-ui-utils.ts): shiny when a shiny is caught (the highest variant caught), female only
 * for a species that is always female, form 0, the first ability unlocked, the lowest nature caught, the passive when it is
 * unlocked and on, the species' first type as the tera type, the IVs the dex holds, the default moveset and the nickname stored for the species. The cycle buttons that
 * change them are available through Customize (and L / ZL for the form and gender). Stored unlocked preferences override these defaults;
 * invalid or stale choices fall back safely.
 */
#ifndef GM_STARTER_DATA_H
#define GM_STARTER_DATA_H

#include <stdbool.h>
#include <stdint.h>

#include "gc/run.h"
#include "starter.h"

#ifdef __cplusplus
extern "C" {
#endif

/* An upper bound for ss_list (game-core has 572 starter species). */
#define SS_MAX_ENTRIES 640

/* Challenge Mode: the challenges the screen is for (NULL = none, the default). The list leaves out what no challenge allows (upstream's
 * filterStarters: isStarterValidForChallenge), ss_team applies them and the party rules, and the three below answer checkStarterValidForChallenge
 * for the screen. The caller keeps the set alive while it is set. The attribute side of Fresh Start (what the dex and the starter entries show)
 * is not here: the caller hands in a system whose entries have it applied (gc_challenge_starter_view). */
void ss_set_challenges(const gc_challenge_set* set);
void ss_set_no_cost_limit(bool on); /* Classic (Fusion)'s No Cost Limit: ss_team takes a team of any cost */
/* Fresh Start's getStarterData: a malloc'd copy of the system whose dex and starter entries are as a new save shows them (the caller frees it;
 * the player's own data is never changed). NULL when the copy cannot be allocated. */
gc_system* ss_fresh_view(const gc_system* sys, const gc_challenge_set* set);
bool ss_challenge_listed(uint16_t species);
/* the species picked with its defaults is valid (soft: or an evolution of it is); true with no challenges */
bool ss_challenge_pick_valid(const gc_system* sys, uint16_t species, bool soft);
/* at least one of the team is valid: isPartyValid (true with no challenges) */
bool ss_challenge_party_valid(const gc_system* sys, const uint16_t* species, int n);

/* The starters to list: upstream's default filter (the species whose dex entry says caught, a non-shiny or a shiny with a variant),
 * in species order, less the ones game-core would refuse with their defaults (gc_starter_is_available): `refused` (may be NULL)
 * gets how many those were. `sys` NULL lists nothing. Returns how many were written.
 *
 * Missing in game-core: a species that is caught but refused. Upstream's setPokemonSpeciesCaught gives a prevolution the evolved
 * Pokemon's form bit, masked by what the prevolution can unlock, so a Litleo reached through a female Pyroar (form 1) ends up
 * with no form bit at all (and a Kubfu reached through a Rapid Strike Urshifu with the bit of a form it does not have). Upstream's
 * starter select still lets it be picked (form 0, nothing checks); game-core's gc_starter_is_available answers lockedForm. Until
 * game-core decides which of the two is right, such a species is not listed. */
int ss_list(const gc_system* sys, sm_entry* out, int cap, int* refused);

/* The species has Pokerus now (three are picked every three hours). */
/* The Pokerus starters rotate every three hours of real time (gc_pokerus_starters). A host test sets this to a fixed time in milliseconds
 * (0 = the real clock) so that its runs do not depend on the hour it is run in. */
extern uint64_t ss_clock_override_ms;
bool ss_has_pokerus(uint16_t species);

/* The panel's data for `species`: how it would be picked. */
void ss_describe(const gc_system* sys, uint16_t species, starter_info* out);

/* The gc_starter for `species` with the defaults above (what gc_run_set_starters takes). False when the species is not a starter. */
bool ss_starter(const gc_system* sys, uint16_t species, gc_starter* out);

/* The form and gender cycle buttons (L and ZL on the 3DS), as upstream's starter select has them: updateCanCycle, then processCycleButtonsInput.
 * ss_can_cycle_form / ss_can_cycle_gender say whether the button does anything for `species` (two or more caught forms the way updateCanCycle
 * counts them; both sexes caught). ss_cycle_form steps to the next form that the starter select offers (PokemonForm.isStarterSelectable) and
 * that is caught, wrapping; ss_cycle_gender flips the gender. For the four species whose sexes are forms (Meowstic, Indeedee, Basculegion,
 * Oinkologne) each one moves the other, as setNewFormIndex and setNewGender do. The choice is stored in the system data as the starter's
 * preference (the caller saves it); a change game-core would refuse is not made. True when upstream reports the button as pressed
 * (a cycle). */
bool ss_can_cycle_form(const gc_system* sys, uint16_t species);
bool ss_can_cycle_gender(const gc_system* sys, uint16_t species);
bool ss_cycle_form(gc_system* sys, uint16_t species);
bool ss_cycle_gender(gc_system* sys, uint16_t species);
/* Pick a form / a gender directly (the Customize lists). ss_form_offered: the form is one the starter select offers and it is caught. */
bool ss_form_offered(const gc_system* sys, uint16_t species, int form);
bool ss_set_form(gc_system* sys, uint16_t species, int form);
bool ss_set_gender(gc_system* sys, uint16_t species, bool female);

/* A starter's nickname (the options menu's Rename): `text` "" or NULL clears it. It is kept in the system data per species (gc_system_set_starter_nickname) and
 * the caller saves it. ss_starter hands it on to the Pokemon the starter becomes and ss_describe shows it in the panel. Returns what
 * gc_system_set_starter_nickname returns (GC_STARTER_NICK_OK, _NOT_A_STARTER, _BAD_TEXT, _FULL); a species that is not caught (not in the grid) is
 * NOT_A_STARTER. Nothing changes unless it returns OK. */
int ss_set_nickname(gc_system* sys, uint16_t species, const char* text);

/* The team the player confirmed, as game-core takes it: each one through ss_starter and gc_starter_is_available, the cost against
 * gc_starter_budget(mode) (15 in Endless and Spliced Endless, 10 otherwise: the mode of the run being started, never assumed). False with `why` (a locale key such as "starterSelectUiHandler:cost" or game-core's own text) when game-core
 * would refuse it; nothing is then written to `out`. */
bool ss_team(const gc_system* sys, int mode, const uint16_t* species, int n, gc_starter* out, const char** why);

#ifdef __cplusplus
}
#endif
#endif

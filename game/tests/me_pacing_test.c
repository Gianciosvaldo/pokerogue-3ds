/* Which encounter lines wait for a press (include/me_pacing.h), and that a boss encounter's line said by battle-core reaches the battle
 * screen waiting (battle_events.c). The expected list is upstream's calls at 8555c08. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "battle_events.h"
#include "battle_setup.h"
#include "battle_view.h"
#include "me_pacing.h"
#include "pr/events.h"
#include "pr_enums.h"

const char* i18n_language(void) { return "en"; }
const char* i18n_species_name(int id) {
  static char name[32];
  snprintf(name, sizeof name, "Species_%d", id);
  return name;
}
/* one encounter file, so the converted line has a text */
char* pak_read(const char* key, size_t* len) {
  if (strcmp(key, "locales/en/mystery-encounters/fight-or-flight-dialogue.json")) {
    if (len) *len = 0;
    return NULL;
  }
  static const char JSON[] = "{\"option\":{\"1\":{\"statBoost\":\"Its latent strength boosted one of its stats!\"}}}";
  if (len) *len = sizeof JSON - 1;
  return strdup(JSON);
}
void bv_play(const bv_event* ev, int n, void (*on_done)(void*), void* arg) { (void)ev; (void)n; (void)on_done; (void)arg; }

static int checks;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "me pacing FAIL line %d: %s\n", __LINE__, #x); exit(1); } checks++; } while (0)

static bool converted_waits(const char* key, int id) {
  static bs_battle b;
  bs_begin(&b, BIOME_ID_PLAINS, 6, "me_pacing");
  pr_event e;
  memset(&e, 0, sizeof e);
  e.type = PR_EV_TEXT;
  e.battler = -1;
  e.target = -1;
  e.id = id;
  e.msg.key = key;
  be_view v;
  memset(&v, 0, sizeof v);
  bv_event out[8];
  const int n = be_convert_events(&b.bt, &e, 1, false, &v, out, 8);
  CHECK(n == 1 && out[0].type == BEV_MESSAGE && out[0].text[0]);
  return out[0].prompt;
}

int main(void) {
  /* showEncounterText / queueEncounterMessage by default: they wait */
  static const char* const WAITS[] = {
      "mysteryEncounters/partTimer:pokemonTired",          "mysteryEncounters/globalTradeSystem:tradeReceived",
      "mysteryEncounters/shadyVitaminDealer:noBadEffects", "mysteryEncounters/mysteriousChest:option.1.great",
      "mysteryEncounters/fightOrFlight:option.1.statBoost", "mysteryEncounters/clowningAround:option.1.applyAbilityMessage",
      "mysteryEncounters/safariZone:safari.remainingCount", "mysteryEncounters/funAndGames:turnRemaining2",
      "mysteryEncounterMessages:paidMoney",                "mysteryEncounterMessages:receiveMoney",
  };
  for (size_t i = 0; i < sizeof WAITS / sizeof *WAITS; i++) CHECK(me_line_waits(WAITS[i]));
  /* the calls with prompt false or null; lorenzo's own encounters; battle and reward lines (game-core marks the ones that wait) */
  static const char* const GOES[] = {
      "mysteryEncounters/clowningAround:option.1.abilityPrompt", "mysteryEncounters/safariZone:safari.watching",
      "mysteryEncounters/safariZone:safari.eating",              "mysteryEncounters/safariZone:safari.busyEating",
      "mysteryEncounters/safariZone:safari.angry",               "mysteryEncounters/safariZone:safari.besideItselfAngry",
      "mysteryEncounters/darby:line.1",                          "mysteryEncounters/jobin:walkAway",
      "mysteryEncounters/tonio:served",                          "battle:rewardGain",
      "battle:pokemonFled",                                      "battle:useMove",
  };
  for (size_t i = 0; i < sizeof GOES / sizeof *GOES; i++) CHECK(!me_line_waits(GOES[i]));
  CHECK(!me_line_waits(NULL));

  /* battle-core's boss line (id 0: upstream's default) */
  CHECK(converted_waits("mysteryEncounters/fightOrFlight:option.1.statBoost", 0));
  CHECK(converted_waits("mysteryEncounters/fightOrFlight:option.1.statBoost", 1));
  printf("me pacing: %d checks passed\n", checks);
  return 0;
}

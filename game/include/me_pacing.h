#ifndef ME_PACING_H
#define ME_PACING_H
/* Which of an encounter's lines wait for a press. Upstream says them with showEncounterText or queueEncounterMessage, which wait unless the
 * call says not to; the lines below are the calls that say so (8555c08), and they move on by themselves. The encounters of lorenzo's own
 * (D'Arby, Jobin, Tonio) have no upstream call: their lines keep what game-core set on each. */
#include <stdbool.h>
#include <string.h>

static inline bool me_line_waits(const char* key) {
  static const char* const OWN[] = {"mysteryEncounters/darby:", "mysteryEncounters/jobin:", "mysteryEncounters/tonio:"};
  static const char* const MOVES_ON[] = {
      "mysteryEncounters/clowningAround:option.1.abilityPrompt", /* the Yes / No opens after it */
      "mysteryEncounters/safariZone:safari.watching",
      "mysteryEncounters/safariZone:safari.eating",
      "mysteryEncounters/safariZone:safari.busyEating",
      "mysteryEncounters/safariZone:safari.angry",
      "mysteryEncounters/safariZone:safari.besideItselfAngry",
  };
  if (!key) return false;
  if (!strncmp(key, "mysteryEncounterMessages:", 25)) return true; /* updatePlayerMoney's "You paid" / "You received" */
  if (strncmp(key, "mysteryEncounters/", 18)) return false;        /* a battle's or a reward's line: game-core says which of those wait */
  for (size_t i = 0; i < sizeof OWN / sizeof *OWN; i++)
    if (!strncmp(key, OWN[i], strlen(OWN[i]))) return false;
  for (size_t i = 0; i < sizeof MOVES_ON / sizeof *MOVES_ON; i++)
    if (!strcmp(key, MOVES_ON[i])) return false;
  return true;
}
#endif

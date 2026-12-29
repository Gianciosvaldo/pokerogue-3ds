/* Texts the locale pack does not hold, compiled in and the same in every language (header-only, like custom_texts.h: i18n.c and the menus' mui.c both
 * ask it before the pack). Special Order is the ability of Mega Tatsugiri, lorenzo's departure from the pin's data (battle-core/gen/gen_tables.py);
 * upstream 1.12.3.0 added the same ability (id 320, key specialOrder), so the name and description are upstream's own en/ability.json texts
 * (the pinned locale pack, bbb74c7, predates them). */
#ifndef OWN_TEXTS_H
#define OWN_TEXTS_H

#include <string.h>

/* "ns:a.b.c" -> the compiled-in string, or NULL (the locale pack answers) */
static inline const char* own_text(const char* key) {
  if (!strcmp(key, "settings:typeIcons")) return "Type Icons"; /* the Settings row lorenzo asked for 2026-12-18: upstream always shows the icons, so it has no text */
  if (!strcmp(key, "settings:fusionSprites")) return "Fusion Sprites"; /* lorenzo 2026-12-23: Infinite Fusion's own fusion art on or off */
  if (!strcmp(key, "partyUiHandler:design")) return "Design"; /* the party menu's option for a fusion with several Infinite Fusion pictures (2026-12-23) */
  /* Classic (Fusion)'s own options there (2026-12-23) */
  if (!strcmp(key, "partyUiHandler:fuse")) return "Fuse";
  if (!strcmp(key, "partyUiHandler:unfuse")) return "Unfuse";
  if (!strcmp(key, "partyUiHandler:reverse")) return "Reverse";
  /* game-core refuses a shop pick or a reroll the player cannot pay (run_screen.c plays the error sound too). Upstream plays only the sound, with no text; the pack has no
   * such key, so the line showed as "notEnoughMoney" */
  if (!strcmp(key, "modifierSelectUiHandler:notEnoughMoney")) return "You can't afford that.";
  if (!strcmp(key, "ability:specialOrder.name")) return "Special Order";
  if (!strcmp(key, "ability:specialOrder.description")) return "When the Pokémon enters a battle, its Sp. Atk stat is boosted by 1 stage.";
  return NULL;
}

#endif

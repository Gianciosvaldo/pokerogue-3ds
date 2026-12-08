/* Texts the locale pack does not hold, compiled in and the same in every language (header-only, like custom_texts.h: i18n.c and the menus' mui.c both
 * ask it before the pack). Special Order is the ability of Mega Tatsugiri, lorenzo's departure from the pin's data (battle-core/gen/gen_tables.py);
 * the description follows the wording of Intrepid Sword's (en/ability.json), with Sp. Atk for Attack. */
#ifndef OWN_TEXTS_H
#define OWN_TEXTS_H

#include <string.h>

/* "ns:a.b.c" -> the compiled-in string, or NULL (the locale pack answers) */
static inline const char* own_text(const char* key) {
  if (!strcmp(key, "ability:specialOrder.name")) return "Special Order";
  if (!strcmp(key, "ability:specialOrder.description")) return "Boosts the Pokémon’s Sp. Atk stat when the Pokémon enters a battle.";
  return NULL;
}

#endif

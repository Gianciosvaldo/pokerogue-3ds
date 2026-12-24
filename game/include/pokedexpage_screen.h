/*
 * pokedexpage_screen: upstream's Pokedex species page (src/ui/handlers/pokedex-page-ui-handler.ts), opened with A on a cell of the Pokedex list.
 *
 * The top screen shows the species: its sprite (grey when only seen, black when never seen), number (gold for a shiny), category, name or "???",
 * gender, types, form, growth rate, luck, how many were caught and hatched (or "uncaught"), candies with the friendship shading and the shiny stars. The
 * bottom screen lists upstream's nine entries (base stats, abilities, level / egg / TM moves, biomes, natures, ribbons, evolutions), dimmed where upstream
 * dims them. A on an entry opens its panel or list in the menu's place (B closes it); in the evolution list, A on a species or a form opens its page and B
 * there comes back. D-pad moves the menu; R, L and ZL cycle shiny, form and gender where upstream allows it (each also a tap on its hint, so a 3DS without
 * ZL can use it); B goes back to the list, which is left as it was. What is shown is pokedexpage_model.h.
 *
 * Not ported yet (later tasks): what the Ribbons entry opens (A makes the error sound, and a lit entry says so), the stat toggle, buying passives, cost
 * reductions and eggs with candies, LEFT / RIGHT to the next species, the cry. The split over the two screens is this port's own: upstream has one. So is
 * one rule of the biome list: with more than 8 rows it scrolls (upstream's cannot reach the rows above the last 8, and Up crashes it).
 */
#ifndef GM_POKEDEXPAGE_SCREEN_H
#define GM_POKEDEXPAGE_SCREEN_H

#include <stdint.h>

#include "gc/system.h"
#include "pokedexpage_model.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  const gc_system* sys; /* the profile; read only */
  uint16_t species;
  const pdp_prefs* prefs; /* what pdp_open takes; NULL (the list): upstream's defaults */
  void (*on_exit)(void* arg); /* B: the caller pops the page */
  void* arg;
} pokedexpage_args;

/* Puts the page over the current screen (ui_push, with a fade). */
void pokedexpage_screen_open(const pokedexpage_args* a);

#ifdef __cplusplus
}
#endif
#endif

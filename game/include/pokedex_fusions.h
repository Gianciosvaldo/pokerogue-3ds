/*
 * pokedex_fusions: every fusion a species can be part of, opened from the "Fusions" row of its Pokedex page (lorenzo 2026-12-25: "under Evolutions (in
 * pokedex) there was a Fusions tab, which opens a tab similar to the orgininal pokedex, that displays all of the possible fusions involving the pokemon as
 * head, or as body, with the relative sprite if its there"). The app's own: upstream has nothing like it.
 *
 * The bottom screen is a grid like the Pokedex list's, one cell per partner, by number: the partner's icon, in full colour when the card's ifusion.pak has a
 * picture of that fusion, dim when it has not. L / R swap between the species as head (first) and as body (second); X keeps only the fusions with a picture.
 * The top screen shows the fusion under the cursor as the game would draw it (the Infinite Fusion picture, the design chosen for the pair, else PokeRogue's
 * blend), its blended name, the two species and whether it has a picture. It only looks: nothing is chosen or saved here.
 *
 * A sprite is read once the cursor has rested, as on the Pokedex list.
 */
#ifndef GM_POKEDEX_FUSIONS_H
#define GM_POKEDEX_FUSIONS_H

#include <stdint.h>

#include "gc/system.h"

/* Puts the screen over the current one (ui_push); B pops it. */
void pokedex_fusions_open(const gc_system* sys, uint16_t species);

#endif

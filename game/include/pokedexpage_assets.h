/*
 * pokedexpage_assets: the battle sprite the Pokedex species page (pokedexpage_screen.h) shows, from the menus layer, with its shiny variant.
 *
 * Its own file for the reason radar_assets.c is: menus.h and ui_text.h are not included together. One sprite at a time.
 */
#ifndef GM_POKEDEXPAGE_ASSETS_H
#define GM_POKEDEXPAGE_ASSETS_H

#include <stdbool.h>
#include <stdint.h>

#include "rr.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Loads the front sprite (the previous one is dropped). False: no sprite for it in the packs. */
bool ppa_sprite_load(int species, int form, bool female, bool shiny, int variant);
void ppa_sprite_free(void);
/* The loaded sprite's frame `ms` into its animation, centred on (x, y), shrunk to fit a box `max_h` px tall when it is taller, the colour multiplied in. */
bool ppa_sprite_draw(float x, float y, uint32_t ms, float max_h, rr_color tint);

#ifdef __cplusplus
}
#endif
#endif

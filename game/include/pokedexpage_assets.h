/*
 * pokedexpage_assets: the battle sprite the Pokedex species page (pokedexpage_screen.h) shows, from the menus layer, with its shiny variant.
 *
 * Its own file for the reason radar_assets.c is: menus.h and ui_text.h are not included together. One sprite at a time; the cry's key is the menus layer's too.
 */
#ifndef GM_POKEDEXPAGE_ASSETS_H
#define GM_POKEDEXPAGE_ASSETS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rr.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Loads the front sprite, or the back one (the previous one is dropped). False: no sprite for it in the packs. */
bool ppa_sprite_load(int species, int form, bool female, bool shiny, int variant, bool back);
void ppa_sprite_free(void);
/* The loaded sprite's frame `ms` into its animation, standing on (x, feet): the lowest row its animation draws is there (as in battle), at its own size,
 * shrunk to fit a box `max_h` px tall when it is taller, the colour multiplied in. */
bool ppa_sprite_draw(float x, float feet, uint32_t ms, float max_h, rr_color tint);

/* The sound key of the cry of a species in a form (PokemonSpecies.getCryKey): "cry/25", "cry/6-mega-x". */
void ppa_cry_key(int species, int form, char* out, size_t n);

#ifdef __cplusplus
}
#endif
#endif

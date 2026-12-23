/*
 * fusion_design: which of Infinite Fusion's pictures a fusion is drawn with (lorenzo 2026-12-23: "a screen similar to the one in infinite fusion that
 * lets you choose which design you want (some fusions carry more than 1 sprite). You should also be able to change the design afterwards").
 *
 * The choice belongs to the pair (first species, second species), not to one Pokemon: every fusion of that pair is drawn with it, a wild one too, in every
 * run, until it is changed. It is kept on the card in the file "designs" (save.h: CRC, backup) by the design's tag, so a pack made again from a newer
 * Infinite Fusion keeps it; a design that is no longer in the pack is the main art again. The main art is not written down.
 */
#ifndef GM_FUSION_DESIGN_H
#define GM_FUSION_DESIGN_H

#include <stdbool.h>
#include <stdint.h>

#include "menus.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The pairs remembered; the one chosen longest ago makes room */
#define FDES_MAX 512

/* The Pokemon is drawn with an Infinite Fusion picture: a fusion the pack has, neither half shiny or in another form, and Settings > Fusion Sprites On */
bool fdes_applies(const menu_mon* m);
/* ...and there is more than one to choose from */
bool fdes_has_choice(const menu_mon* m);
/* The design the pair is drawn with, 0 .. ifpak_designs - 1 */
int fdes_current(uint16_t head, uint16_t body);
/* Chooses one and writes the file when that changes something. False when the card refused (the choice holds until the app closes) or there is no such design */
bool fdes_choose(uint16_t head, uint16_t body, int design);
/* Forgets what is in memory: the file is read again at the next question (tests) */
void fdes_reset(void);

#ifdef __cplusplus
}
#endif
#endif

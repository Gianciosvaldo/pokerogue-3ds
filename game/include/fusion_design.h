/*
 * fusion_design: which of Infinite Fusion's pictures a fusion is drawn with (lorenzo 2026-12-23: "a screen similar to the one in infinite fusion that
 * lets you choose which design you want (some fusions carry more than 1 sprite). You should also be able to change the design afterwards").
 *
 * The choice belongs to the pair (first species, second species), not to one Pokemon: every fusion of that pair is drawn with it, a wild one too, in every
 * run, until it is changed. It is kept on the card in the file "designs" (save.h: CRC, backup) by the design's tag, so a pack made again from a newer
 * Infinite Fusion keeps it; a design that is no longer in the pack is the default again. The default is not written down.
 *
 * Mega, Primal and Gigantamax forms, which are permanent here (lorenzo 2026-12-23: "you mega evolve your charizard-pikachu fusion and the sprite changes to
 * the default pokerogue one, but you can still change the sprite to the infinite fusion custom one, same thing for gmax"): the pack knows the pair only, so
 * such a fusion starts with PokeRogue's own sprite (FDES_OWN) and every design of the pair can be chosen instead. Each form has a choice of its own: the
 * normal form's does not carry over, and Mega X's is not Mega Y's.
 *
 * A fusion with a shiny half is drawn with the design its pair has when it is not shiny, in Infinite Fusion's own shiny colours (menus/ifpak.h), and
 * PokeRogue's own shiny sprite, which shows the tier, can be chosen instead (lorenzo 2026-12-23: "please add it"). What is chosen for the shiny one is
 * the shiny one's only.
 *
 * A pair the pack has no picture of can borrow the ones of the reverse fusion (lorenzo 2026-12-25: "allow (if the fusion sprite is absent) the player to
 * select the reverse fusion sprite instead (if present)"). It is never taken without asking: such a fusion starts with PokeRogue's own sprite. The choice
 * is kept under the pair as it is, not under the reverse one; a picture of the pair's own that a later pack brings replaces what was borrowed.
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

/* The "design" that is PokeRogue's own sprite: a choice for every fusion (so a pair with one picture has a choice too), the default of a Mega, Primal or
 * Gigantamax one */
#define FDES_OWN (-1)

/* The pair whose pictures the Pokemon is offered: its own, else (the pack having none of it) the reverse fusion's, and then true */
bool fdes_pair(const menu_mon* m, uint16_t* head, uint16_t* body);
/* An Infinite Fusion picture can stand for the Pokemon: a fusion the pack has, either way round, neither half in another form than its normal, Mega, Primal or Gigantamax
 * one, shiny colours in the pack for a half that is shiny, and Settings > Fusion Sprites On */
bool fdes_applies(const menu_mon* m);
/* There is more than one to choose from: a picture of the pack and PokeRogue's own sprite */
bool fdes_has_choice(const menu_mon* m);
/* What such a Pokemon is drawn with: 0 .. ifpak_designs - 1, or FDES_OWN */
int fdes_current(const menu_mon* m); /* a design of fdes_pair's */
/* Chooses one and writes the file when that changes something. False when the card refused (the choice holds until the app closes) or there is no such design */
bool fdes_choose(const menu_mon* m, int design);
/* Forgets what is in memory: the file is read again at the next question (tests) */
void fdes_reset(void);

#ifdef __cplusplus
}
#endif
#endif

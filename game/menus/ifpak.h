/* The optional pack of Infinite Fusion's custom fusion sprites (sdmc:/3ds/pokerogue/ifusion.pak, made on the user's PC by
 * assets-pipeline/infinite-fusion/if_pack.py, whose header comment has the layout). A fused Pokemon whose pair has a sprite in it is drawn with that
 * instead of the first species' recoloured sprite (menus/sprite.c). The art is not in the repository and the pack is optional: without
 * it every call here says "none". Species are PokeRogue's ids; the pack carries the table that translates them to Infinite Fusion's
 * dex numbers. */
#ifndef IFPAK_H
#define IFPAK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Opens a pack; true when it is one this build reads. Keeps the file open and its lookup tables (about 90 KB) in memory. Replaces an
 * open pack. */
bool ifpak_open(const char* path);
/* Opens ifusion.pak from the app's RomFS or sdmc:/3ds/pokerogue/, once; true when one is open. A missing file is not retried. */
bool ifpak_open_default(void);
void ifpak_close(void);

/* Whether the pack has a sprite for the first species (Infinite Fusion's head) fused with the second (its body) */
bool ifpak_has(uint16_t head_species, uint16_t body_species);
/* How many designs the pair has (0 when it is not in the pack). Design 0 is Infinite Fusion's main art, the others its alternatives */
int ifpak_designs(uint16_t head_species, uint16_t body_species);
/* What names a design from one pack to the next (a new Infinite Fusion version may add designs and move the numbers): 0 for the main art, else the
 * alternative's letters. False when there is no such design */
bool ifpak_tag(uint16_t head_species, uint16_t body_species, int design, uint32_t* tag);
/* A design as an RRT texture (assets-pipeline/gfx.py): one frame, "0001.png", source size 96x96. malloc'd, NULL when there is none */
void* ifpak_read(uint16_t head_species, uint16_t body_species, int design, size_t* len);
/* How many fusions the pack holds, 0 when none is open */
int ifpak_count(void);
/* Infinite Fusion's own shiny colours for the species are in the pack */
bool ifpak_has_shiny(uint16_t species);
/* Turns a design just read (ifpak_read) into the shiny one, as Infinite Fusion does when it draws it: every colour moves as the nearest of the shiny
 * half's colours does. One set of colours, whatever PokeRogue's shiny tier. False when no shiny half has colours: the picture is as it was */
bool ifpak_shine(uint16_t head_species, uint16_t body_species, bool head_shiny, bool body_shiny, void* rrt, size_t len);

#endif

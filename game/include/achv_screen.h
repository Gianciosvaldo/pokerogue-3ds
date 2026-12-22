/*
 * achv_screen: the custom Achievements list (game-core's gc/achv.h; upstream's own achievements screen has a different set).
 *
 * The bottom screen lists the achievements by Part (game-core's gc_achv_order, a title row above each section), seven rows at a time, laid out as upstream's own
 * rows are: a picture in the slot left of the name (the sprite of the character an achievement is about, from the SD card, shrunk into the slot; for every other
 * one the icon of its reward at half size), the name, the reward under it and, on the right, "Done" or how far a counting one has got ("3/5"); a finished one is
 * dimmed. UP/DOWN move and go round at either end, LEFT/RIGHT page, a tap on a row points at it, B (or the hint) leaves. The top screen (all of its 400 x 240)
 * has the highlighted one in full in one window: its section, name, what it asks for, its reward and its state on the left, and on the right what it looks like:
 * for an achievement about a character (a "Defeat X", a "Flawless X", D'Arby's or Jobin's), his sprite from the SD card (images/trainer/custom/<id>), for the
 * Pillar Men set (gc_achv_members), its three members side by side, for a Part's set (Phantom Blood .. JoJolion), that Part's logo (images/achv/part<n>), else the
 * icon of its reward at double size. Whatever is not done yet is a black shape (lorenzo 2026-12-22, as upstream's locked icons are), in colour once it is. The
 * pictures are read once the selection has rested, the selected achievement's first and then the page's rows, one on each update. It only reads the profile. A opens upstream's second page of this menu, the Vouchers (vouchers_screen.h), on top of it; B comes back.
 *
 * After the custom ones, as one more section "PokeRogue", come upstream's own 76 (game-core's gc/up_achv.h; no reward, they have points): each row has the icon
 * (a frame of the "items" atlas at half size, a black shape while locked, "unknown" for a secret one whose parent is locked too), the name ("???" until it is
 * unlocked), its points ("250pt") and "Done". The top screen shows the icon at double size, the name, what it asks (empty for a secret one still hidden: upstream's
 * achvs-ui-handler) and its points.
 */
#ifndef GM_ACHV_SCREEN_H
#define GM_ACHV_SCREEN_H

#include "gc/achv.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  const gc_system* sys;          /* read on every frame, not copied */
  void (*on_exit)(void* arg);    /* B: back to where it came from */
  void* arg;
} achv_args;

/* Makes the list the screen (ui_set, with a fade). */
void achv_screen_open(const achv_args* a);

/* The Part (1..8) whose logo an achievement shows: the Part sets (Phantom Blood, Battle Tendency, ... JoJolion); 0 for every other one. */
int achv_set_part(int id);

#ifdef __cplusplus
}
#endif
#endif

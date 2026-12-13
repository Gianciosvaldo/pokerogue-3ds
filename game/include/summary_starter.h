/* The starter part of a Pokemon the Summary screen shows (src/ui/handlers/summary-ui-handler.ts, setup of show()): the candy row's three numbers and its two tints, all
 * of the Pokemon's root species (getRootSpeciesId()): the candy count, the friendship toward the next candy and the cap it is measured against
 * (getStarterValueFriendshipCap of the root's starter cost), and getStarterColors. The screen's own menu_mon has the fields (menus.h) but only the test of the menus
 * (menutest) filled them: the app's Summary showed a black candy with "x0". Called by each place that hands the Summary screen its Pokemon, as it is opened (not when
 * the party screen is: the colour file is read from the SD card for each Pokemon, and the Summary pages through the whole party). */
#ifndef GM_SUMMARY_STARTER_H
#define GM_SUMMARY_STARTER_H

#include "gc/system.h"
#include "menus.h"

/* Sets m->candy_colors (white and white for a species the colour file does not list), and from `sys` (NULL = no system data: left as they were, zero) m->candy_count
 * (at most 9999), m->starter_friendship and m->friendship_cap. A starter cost below 1 (a root that is no starter) gives the cap upstream's switch gives it, 600. */
void summary_fill_starter(menu_mon* m, const gc_system* sys);
/* the same for the first n of an array of Pokemon */
void summary_fill_starters(menu_mon* mons, int n, const gc_system* sys);

#endif

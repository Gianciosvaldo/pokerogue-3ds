/* What the Summary screen reads from the profile and the run besides the Pokemon's own fields (src/ui/handlers/summary-ui-handler.ts, show()).
 * The starter part: the candy row's three numbers and its two tints, all
 * of the Pokemon's root species (getRootSpeciesId()): the candy count, the friendship toward the next candy and the cap it is measured against
 * (getStarterValueFriendshipCap of the root's starter cost), and getStarterColors. The screen's own menu_mon has the fields (menus.h) but only the test of the menus
 * (menutest) filled them: the app's Summary showed a black candy with "x0". Called by each place that hands the Summary screen its Pokemon, as it is opened (not when
 * the party screen is: the colour file is read from the SD card for each Pokemon, and the Summary pages through the whole party). */
#ifndef GM_SUMMARY_STARTER_H
#define GM_SUMMARY_STARTER_H

#include "gc/run.h"
#include "gc/system.h"
#include "menus.h"

/* Sets m->candy_colors (white and white for a species the colour file does not list), and from `sys` (NULL = no system data: left as they were, zero) m->candy_count
 * (at most 9999), m->starter_friendship and m->friendship_cap. A starter cost below 1 (a root that is no starter) gives the cap upstream's switch gives it, 600. */
void summary_fill_starter(menu_mon* m, const gc_system* sys);
/* the same for the first n of an array of Pokemon */
void summary_fill_starters(menu_mon* mons, int n, const gc_system* sys);

/* The same call also sets, from `sys` (a NULL one leaves them as they were): m->champion, upstream's champion ribbon test (the classic win count of
 * the root species (getRootSpeciesId()) and of the root toward a starter (getRootSpeciesId(true): down the prevolutions, stopping at the first species that is a
 * starter) are both above 0; of the species only, a fusion's second half does not count), and m->show_tera (the Terastallize achievement is unlocked). */

/* The run's part of a party member (the Pokemon of the run `g`; `run` is the run it is in): m->pokeball (the ball it was caught in), m->luck (getLuck(): its luck plus
 * its fusion half's when it is fused, never below 0), m->exp (Pokemon.exp, at most 4294967295) and, while its level is below getMaxExpLevel() of the run's wave, the points
 * to the next level (m->next_lv_exp: getLevelTotalExp(level + 1) minus exp, 0 when exp is past it) and how far it is through the level (m->exp_ratio, 0..1: upstream's
 * ratio is not cut to 0..1 but the bar it draws is); at the level cap, or with no `run` (no cap known), both are 0. A NULL `g` changes nothing. */
void summary_fill_run_mon(menu_mon* m, const gc_mon* g, const gc_run* run);

#endif

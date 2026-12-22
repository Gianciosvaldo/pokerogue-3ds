/*
 * achv_art: the stand-in art of a custom achievement, one table for the bar (achv_toast_text.c) and the Achievements list (achv_screen.c): a frame of
 * the "items" atlas chosen by what the achievement gives, as upstream's own achievements each have an icon. A voucher is its own icon in its own tier
 * (as upstream's voucher bars are); an egg is the Lucky Egg, the Golden Egg from a Legendary one, in the tier above its own (a Common egg is a bar of
 * tier 1); an egg with a guaranteed shiny, and anything else, is the Golden Egg in the highest tier. Header-only so the tests that link either need
 * nothing more.
 */
#ifndef GM_ACHV_ART_H
#define GM_ACHV_ART_H

#include "gc/achv.h"

static inline const char* achv_reward_art(const gc_achv_def* d, int* tier) {
  static const char* const VOUCHER_ICON[4] = {"coupon", "pair_of_tickets", "mystic_ticket", "golden_mystic_ticket"};
  int t;
  const char* icon;
  switch (d->reward) {
    case GC_AREW_VOUCHER:
      t = d->arg < 4 ? d->arg : 0;
      icon = VOUCHER_ICON[t];
      break;
    case GC_AREW_EGG:
      t = d->arg < 4 ? d->arg + 1 : 1;
      icon = d->arg >= 3 ? "golden_egg" : "lucky_egg";
      break;
    default:
      t = 4;
      icon = "golden_egg";
      break;
  }
  if (tier) *tier = t;
  return icon;
}

#endif

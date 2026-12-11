/*
 * voucher_text: the words and art of upstream's vouchers (game-core's gc/vouchers.h table), as upstream's Voucher class gives them (src/system/voucher.ts):
 * the name is the voucher type's (`voucher:eggVoucher`, `eggVoucherPlus`, `eggVoucherPremium`, `eggVoucherGold`), the icon its frame of the "items" atlas
 * ("coupon", "pair_of_tickets", "mystic_ticket", "golden_mystic_ticket"), and the description of a boss's voucher is `voucher:defeatTrainer` with the trainer's
 * name, then a space and " (title)" (initVouchers: `${t("voucher:defeatTrainer", {trainerName})} ${title}`, so two spaces before the bracket: kept as upstream's), or
 * nothing after it for a trainer with no title; the Classic victory voucher's is the achievement's description.
 */
#ifndef GM_VOUCHER_TEXT_H
#define GM_VOUCHER_TEXT_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  char name[64];      /* "Egg Voucher Plus" */
  char desc[192];     /* "Defeat Brock  (Gym Leader)" */
  const char* icon;   /* frame of the "items" atlas */
} voucher_text;

/* The words of voucher `idx` of gc_voucher_defs. False for an index outside the table. */
bool voucher_text_of(int idx, voucher_text* out);

#ifdef __cplusplus
}
#endif
#endif

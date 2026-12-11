/* The words and art of upstream's vouchers (see voucher_text.h). */
#include "voucher_text.h"

#include <stdio.h>
#include <string.h>

#include "gc/vouchers.h"
#include "i18n.h"

static const char* const NAME_KEYS[4] = {"voucher:eggVoucher", "voucher:eggVoucherPlus", "voucher:eggVoucherPremium", "voucher:eggVoucherGold"};
static const char* const ICONS[4] = {"coupon", "pair_of_tickets", "mystic_ticket", "golden_mystic_ticket"};

bool voucher_text_of(int idx, voucher_text* o) {
  if (!o || idx < 0 || idx >= gc_voucher_def_count) return false;
  const gc_voucher_def* d = &gc_voucher_defs[idx];
  if (d->voucher_type < 0 || d->voucher_type > 3) return false;
  memset(o, 0, sizeof *o);
  i18n_t(o->name, sizeof o->name, NAME_KEYS[d->voucher_type], NULL);
  o->icon = ICONS[d->voucher_type];
  char name[96];
  i18n_resolve(name, sizeof name, d->name);
  if (d->trainer_type < 0) {   /* the Classic victory voucher: the achievement's own description */
    snprintf(o->desc, sizeof o->desc, "%s", name);
    return true;
  }
  char head[160], title[96];
  i18n_t(head, sizeof head, "voucher:defeatTrainer", "trainerName", name, NULL);
  i18n_resolve(title, sizeof title, d->title);
  if (title[0]) snprintf(o->desc, sizeof o->desc, "%s  (%s)", head, title);   /* "Defeat X" + " " + " (title)", as initVouchers builds it */
  else snprintf(o->desc, sizeof o->desc, "%s ", head);                       /* "Defeat X" + " " + "" */
  return true;
}

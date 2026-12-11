/*
 * vouchers: upstream's vouchers (src/system/voucher.ts `vouchers`, built by initVouchers()): the Classic victory one and one for each boss trainer that has
 * a voucher (a gym leader, an Elite Four member, a champion, an evil team's boss: isBoss, hasVoucher, not the rival). The table is gen/out/gc_vouchers.c,
 * dumped by gen/dump-vouchers.test.ts, in upstream's order. What the player earns by beating the trainer (the voucher count, the unlock) is
 * gc_phases.c's trainer victory (reward-core's pr_reward_trainer_victory_rewards); this is the list the Vouchers page shows and what is unlocked in it.
 */
#ifndef GC_VOUCHERS_H
#define GC_VOUCHERS_H

#include <stdbool.h>

#include "gc/system.h"

typedef struct {
    const char *id;         /* the key of upstream's `vouchers`: "CLASSIC_VICTORY", or the TrainerType's name */
    int trainer_type;       /* TrainerType; -1 for the Classic victory voucher */
    int voucher_type;       /* GC_VOUCHER_*: REGULAR, PLUS, PREMIUM, GOLDEN */
    /* Text templates, with $t(key) where upstream translates. A trainer's voucher: config.name and config.title ("" when it has none); the description is
     * voucher:defeatTrainer with `trainerName` = name, then " (title)". The Classic victory voucher: name is the achievement's description, title "". */
    const char *name;
    const char *title;
} gc_voucher_def;

extern const int gc_voucher_def_count;
extern const gc_voucher_def gc_voucher_defs[];

/* Whether the voucher is unlocked in `sys` (upstream's Object.hasOwn(voucherUnlocks, voucher.id)): the Classic victory one is classic_voucher_unlocked, a
 * trainer's is voucher_unlocks[trainer_type]. False for a NULL `sys` or `v`. */
bool gc_voucher_unlocked(const gc_system *sys, const gc_voucher_def *v);

#endif

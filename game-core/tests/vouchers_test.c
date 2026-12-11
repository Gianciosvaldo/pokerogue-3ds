/* vouchers_test: the vouchers list (gc/vouchers.h, gen/out/gc_vouchers.c dumped from upstream's initVouchers) against reward-core's independent dump of
 * the trainers (the voucher TrainerVictoryPhase validates, isBoss, moneyMultiplier) and what unlocks.
 *
 *   make vouchers-host-test
 *
 * Checks: 153 vouchers, the Classic victory one first (Golden); every other one is a distinct TrainerType below 512 with a name template, a title template
 * and a Plus or Premium voucher; reward-core agrees on every one (it has the trainer, it is a boss, the same voucher type, Plus below a money multiplier of
 * 10 and Premium from it) and has no other trainer with a voucher; a few entries as upstream has them (Brock, Misty, Penny / Cassiopeia, the two Lances, the
 * Premium champions); unlocking is per trainer and the Classic one has its own flag. Exit 1 on a failed check. */
#include <stdio.h>
#include <string.h>

#include "gc/system.h"
#include "gc/vouchers.h"
#include "pr/reward.h"

static int checks, failed;
#define CHECK(cond, ...)                               \
  do {                                                 \
    checks++;                                          \
    if (!(cond)) {                                     \
      failed++;                                        \
      if (failed < 40) {                               \
        printf("FAIL line %d: %s: ", __LINE__, #cond); \
        printf(__VA_ARGS__);                           \
        printf("\n");                                  \
      }                                                \
    }                                                  \
  } while (0)

static const gc_voucher_def *by_id(const char *id) {
  for (int i = 0; i < gc_voucher_def_count; i++)
    if (!strcmp(gc_voucher_defs[i].id, id)) return &gc_voucher_defs[i];
  return NULL;
}

static gc_system sys;

int main(void) {
  CHECK(gc_voucher_def_count == 153, "count %d", gc_voucher_def_count);
  const gc_voucher_def *c = &gc_voucher_defs[0];
  CHECK(!strcmp(c->id, "CLASSIC_VICTORY") && c->trainer_type == -1 && c->voucher_type == GC_VOUCHER_GOLDEN && !strcmp(c->name, "$t(achv:classicVictory.description)") && !c->title[0],
        "the Classic victory voucher: %s %d %d", c->id, c->trainer_type, c->voucher_type);

  /* every trainer voucher */
  static char seen[512];
  int boss_vouchers = 0, plus = 0, premium = 0;
  for (int i = 1; i < gc_voucher_def_count; i++) {
    const gc_voucher_def *v = &gc_voucher_defs[i];
    CHECK(v->id[0] && v->trainer_type >= 0 && v->trainer_type < 512, "%s: trainer type %d", v->id, v->trainer_type);
    if (v->trainer_type < 0 || v->trainer_type >= 512) continue;
    CHECK(!seen[v->trainer_type], "%s: trainer type %d listed twice", v->id, v->trainer_type);
    seen[v->trainer_type] = 1;
    CHECK(by_id(v->id) == v, "%s: the id is listed once", v->id);
    CHECK(!strncmp(v->name, "$t(trainerNames:", 16) && v->name[strlen(v->name) - 1] == ')', "%s: name %s", v->id, v->name);
    CHECK(!strncmp(v->title, "$t(titles:", 10) && v->title[strlen(v->title) - 1] == ')', "%s: title %s", v->id, v->title);
    CHECK(v->voucher_type == GC_VOUCHER_PLUS || v->voucher_type == GC_VOUCHER_PREMIUM, "%s: voucher type %d", v->id, v->voucher_type);
    plus += v->voucher_type == GC_VOUCHER_PLUS;
    premium += v->voucher_type == GC_VOUCHER_PREMIUM;
    /* reward-core's dump of the same trainer */
    CHECK(v->trainer_type < pr_reward_trainer_count, "%s: reward-core has no row %d", v->id, v->trainer_type);
    if (v->trainer_type >= pr_reward_trainer_count) continue;
    const pr_reward_trainer *t = &pr_reward_trainers[v->trainer_type];
    CHECK(t->has_config && t->is_boss, "%s: reward-core: config %d boss %d", v->id, t->has_config, t->is_boss);
    CHECK(t->voucher_type == v->voucher_type, "%s: reward-core's voucher %d, here %d", v->id, t->voucher_type, v->voucher_type);
    CHECK((t->money_multiplier < 10) == (v->voucher_type == GC_VOUCHER_PLUS), "%s: money multiplier %.1f and voucher %d", v->id, t->money_multiplier, v->voucher_type);
  }
  CHECK(plus == 136 && premium == 16, "%d Plus and %d Premium", plus, premium);
  /* and no trainer of reward-core's has a voucher that is not listed here */
  for (int t = 0; t < pr_reward_trainer_count && t < 512; t++) {
    if (pr_reward_trainers[t].has_config && pr_reward_trainers[t].voucher_type >= 0) {
      boss_vouchers++;
      CHECK(seen[t], "reward-core has a voucher for trainer %d that is not listed", t);
    }
  }
  CHECK(boss_vouchers == gc_voucher_def_count - 1, "reward-core has %d trainer vouchers, the list %d", boss_vouchers, gc_voucher_def_count - 1);

  /* a few as upstream's initVouchers made them */
  const gc_voucher_def *brock = by_id("BROCK"), *misty = by_id("MISTY"), *penny = by_id("PENNY"), *lance = by_id("LANCE"), *lance_c = by_id("LANCE_CHAMPION"), *red = by_id("RED");
  CHECK(brock && brock->trainer_type == 200 && brock->voucher_type == GC_VOUCHER_PLUS && !strcmp(brock->name, "$t(trainerNames:brock)") && !strcmp(brock->title, "$t(titles:gymLeader)"), "Brock");
  CHECK(misty && !strcmp(misty->title, "$t(titles:gymLeaderFemale)"), "Misty has the female title");
  CHECK(penny && penny->trainer_type == 118 && !strcmp(penny->name, "$t(trainerNames:cassiopeia)") && !strcmp(penny->title, "$t(titles:starBoss)"), "Penny is Cassiopeia, the Star boss");
  CHECK(lance && lance_c && lance->trainer_type == 303 && lance_c->trainer_type == 352 && !strcmp(lance->name, lance_c->name) && strcmp(lance->title, lance_c->title) &&
        lance->voucher_type == GC_VOUCHER_PLUS && lance_c->voucher_type == GC_VOUCHER_PREMIUM, "the two Lances: one name, an Elite Four's Plus and the champion's Premium");
  CHECK(red && red->trainer_type == 351 && red->voucher_type == GC_VOUCHER_PREMIUM && !strcmp(red->title, "$t(titles:champion)"), "Red");
  CHECK(by_id("ROCKET_BOSS_GIOVANNI_1") && by_id("GIOVANNI") && by_id("ROCKET_BOSS_GIOVANNI_1")->trainer_type != by_id("GIOVANNI")->trainer_type, "Giovanni's two kinds are two vouchers");
  CHECK(by_id("GEETA") && by_id("GEETA")->trainer_type == 363 && by_id("MAXIE_2") && by_id("MAXIE_2")->trainer_type == 103 && by_id("LT_SURGE") && by_id("LT_SURGE")->trainer_type == 202,
        "ids are the TrainerType's names");
  CHECK(!by_id("RIVAL") && !by_id("RIVAL_6") && !by_id("ARCHER") && !by_id("YOUNGSTER"), "no rival, no evil team admin, no ordinary trainer");

  /* unlocking */
  memset(&sys, 0, sizeof sys);
  for (int i = 0; i < gc_voucher_def_count; i++) CHECK(!gc_voucher_unlocked(&sys, &gc_voucher_defs[i]), "%s unlocked on a fresh profile", gc_voucher_defs[i].id);
  CHECK(!gc_voucher_unlocked(NULL, brock) && !gc_voucher_unlocked(NULL, c) && !gc_voucher_unlocked(&sys, NULL), "NULL is not unlocked");
  sys.classic_voucher_unlocked = true;
  CHECK(gc_voucher_unlocked(&sys, c) && !gc_voucher_unlocked(&sys, brock), "the Classic flag unlocks the Classic voucher only");
  sys.classic_voucher_unlocked = false;
  CHECK(gc_system_unlock_voucher(&sys, 200, GC_VOUCHER_PLUS), "Brock's voucher unlocks");
  for (int i = 0; i < gc_voucher_def_count; i++) CHECK(gc_voucher_unlocked(&sys, &gc_voucher_defs[i]) == (&gc_voucher_defs[i] == brock), "%s after Brock's unlock", gc_voucher_defs[i].id);
  CHECK(gc_system_unlock_voucher(&sys, 352, GC_VOUCHER_PREMIUM) && gc_voucher_unlocked(&sys, lance_c) && !gc_voucher_unlocked(&sys, lance), "the champion Lance's voucher is not the Elite Four Lance's");
  for (int i = 1; i < gc_voucher_def_count; i++) {
    memset(&sys, 0, sizeof sys);
    sys.voucher_unlocks[gc_voucher_defs[i].trainer_type] = 1;
    int n = 0;
    for (int k = 0; k < gc_voucher_def_count; k++) n += gc_voucher_unlocked(&sys, &gc_voucher_defs[k]);
    CHECK(n == 1 && gc_voucher_unlocked(&sys, &gc_voucher_defs[i]), "%s: one flag unlocks %d vouchers", gc_voucher_defs[i].id, n);
  }

  printf("vouchers_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

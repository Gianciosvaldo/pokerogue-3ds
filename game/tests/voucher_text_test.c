/* voucher_text_test: the words and art of upstream's vouchers (source/voucher_text.c) over game-core's real table (153), with a fake i18n: i18n_t writes the key
 * and the arguments it was given in one string ("key|name=value|..."), i18n_resolve writes each $t(key) as <key>, so what each text is made of can be told.
 *
 *   make voucher_text_test && build/voucher_text_test
 *
 * Checks: the name is the voucher type's key (Regular `eggVoucher`, Plus `eggVoucherPlus`, Premium `eggVoucherPremium`, Gold `eggVoucherGold`); the icon its
 * frame ("coupon", "pair_of_tickets", "mystic_ticket", "golden_mystic_ticket"); a boss's description is `voucher:defeatTrainer` with the trainer's name, then
 * a space and " (title)" (two spaces before the bracket, as upstream's initVouchers builds it); the Classic victory voucher's is the achievement's description;
 * an index outside the table is refused and writes nothing. Exit 1 on a failed check. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "gc/vouchers.h"
#include "voucher_text.h"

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

const char* i18n_t(char* out, int n, const char* key, ...) {
  int len = snprintf(out, (size_t)n, "%s", key);
  va_list ap;
  va_start(ap, key);
  for (const char* k = va_arg(ap, const char*); k; k = va_arg(ap, const char*)) {
    const char* v = va_arg(ap, const char*);
    if (len < n) len += snprintf(out + len, (size_t)(n - len), "|%s=%s", k, v);
  }
  va_end(ap);
  return out;
}
const char* i18n_resolve(char* out, int n, const char* text) {
  int o = 0;
  for (const char* p = text; *p && o < n - 1;) {
    if (!strncmp(p, "$t(", 3)) {
      const char* e = strchr(p, ')');
      if (!e) break;
      o += snprintf(out + o, (size_t)(n - o), "<%.*s>", (int)(e - (p + 3)), p + 3);
      p = e + 1;
    } else {
      out[o++] = *p++;
    }
  }
  out[o < n ? o : n - 1] = 0;
  return out;
}

static int index_of(const char* id) {
  for (int i = 0; i < gc_voucher_def_count; i++)
    if (!strcmp(gc_voucher_defs[i].id, id)) return i;
  return -1;
}

int main(void) {
  static const char* const NAMES[4] = {"voucher:eggVoucher", "voucher:eggVoucherPlus", "voucher:eggVoucherPremium", "voucher:eggVoucherGold"};
  static const char* const ICONS[4] = {"coupon", "pair_of_tickets", "mystic_ticket", "golden_mystic_ticket"};
  voucher_text t;

  /* every voucher: its type's name and icon, and a description that mentions what it is about */
  for (int i = 0; i < gc_voucher_def_count; i++) {
    const gc_voucher_def* d = &gc_voucher_defs[i];
    memset(&t, 0xAA, sizeof t);
    CHECK(voucher_text_of(i, &t), "%s: no text", d->id);
    CHECK(!strcmp(t.name, NAMES[d->voucher_type]), "%s: name %s", d->id, t.name);
    CHECK(t.icon && !strcmp(t.icon, ICONS[d->voucher_type]), "%s: icon %s", d->id, t.icon ? t.icon : "(null)");
    if (d->trainer_type >= 0) {
      char want_name[96], want_title[96];
      i18n_resolve(want_name, sizeof want_name, d->name);
      i18n_resolve(want_title, sizeof want_title, d->title);
      char want[200];
      snprintf(want, sizeof want, "voucher:defeatTrainer|trainerName=%s  (%s)", want_name, want_title);
      CHECK(!strcmp(t.desc, want), "%s: description '%s', wanted '%s'", d->id, t.desc, want);
    }
  }

  /* a few spelled out */
  CHECK(voucher_text_of(index_of("BROCK"), &t) && !strcmp(t.desc, "voucher:defeatTrainer|trainerName=<trainerNames:brock>  (<titles:gymLeader>)") &&
        !strcmp(t.name, "voucher:eggVoucherPlus") && !strcmp(t.icon, "pair_of_tickets"), "Brock: %s / %s / %s", t.desc, t.name, t.icon);
  CHECK(voucher_text_of(index_of("RED"), &t) && !strcmp(t.desc, "voucher:defeatTrainer|trainerName=<trainerNames:red>  (<titles:champion>)") &&
        !strcmp(t.name, "voucher:eggVoucherPremium") && !strcmp(t.icon, "mystic_ticket"), "Red: %s / %s / %s", t.desc, t.name, t.icon);
  CHECK(voucher_text_of(0, &t) && !strcmp(t.desc, "<achv:classicVictory.description>") && !strcmp(t.name, "voucher:eggVoucherGold") && !strcmp(t.icon, "golden_mystic_ticket"),
        "the Classic victory voucher: %s / %s / %s", t.desc, t.name, t.icon);
  CHECK(voucher_text_of(index_of("MAXIE"), &t) && !strcmp(t.desc, "voucher:defeatTrainer|trainerName=<trainerNames:maxie>  (<titles:magmaBoss>)"), "Maxie: %s", t.desc);

  /* every boss voucher of the pinned table has a title (a Gym Leader, a Boss ...), so the bracket is always there */
  {
    int none = 0;
    for (int i = 1; i < gc_voucher_def_count; i++) none += !gc_voucher_defs[i].title[0];
    CHECK(none == 0, "%d boss vouchers have no title", none);
  }

  /* outside the table */
  memset(&t, 0x55, sizeof t);
  const voucher_text before = t;
  CHECK(!voucher_text_of(-1, &t) && !voucher_text_of(gc_voucher_def_count, &t) && !voucher_text_of(100000, &t) && !voucher_text_of(0, NULL), "indices outside the table are refused");
  CHECK(!memcmp(&t, &before, sizeof t), "and nothing is written");

  printf("voucher_text_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

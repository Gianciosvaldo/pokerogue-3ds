/* up_achv_text_test: the words and art of upstream's own achievements (source/up_achv_text.c) over game-core's real table (76), with a fake i18n that writes the key and
 * the arguments it was given in one string ("key|name=value|..."), so what each text is made of can be told.
 *
 *   make up_achv_text_test && build/up_achv_text_test
 *
 * Checks: every achievement has its name key `achv:<key>.name`, a description from `achv:<key>.description` or, for the amount ones, the generic one with the amount in
 * it (thousands separators as toLocaleString("en-US")), the mono-type one with its type and the heal one with HP's abbreviation; the score reads "+250pt" (the bar's);
 * the icon is the table's; the tier follows the score; an index outside the table is refused and writes nothing; the thousands separators of any number. Exit 1 on a
 * failed check. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "gc/up_achv.h"
#include "up_achv_text.h"

static int checks, failed;
#define CHECK(cond, ...)                                  \
  do {                                                    \
    checks++;                                             \
    if (!(cond)) {                                        \
      failed++;                                           \
      if (failed < 40) {                                  \
        printf("FAIL line %d: %s: ", __LINE__, #cond);    \
        printf(__VA_ARGS__);                              \
        printf("\n");                                     \
      }                                                   \
    }                                                     \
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
const char* i18n_type_name(int type) {
  static char name[4][16];
  static int k;
  k = (k + 1) & 3;
  snprintf(name[k], sizeof name[k], "Type%d", type);
  return name[k];
}

int main(void) {
  char buf[40];
  CHECK(!strcmp(upachv_commas(buf, sizeof buf, 0), "0") && !strcmp(upachv_commas(buf, sizeof buf, 7), "7") && !strcmp(upachv_commas(buf, sizeof buf, 999), "999"), "small numbers have no separator");
  CHECK(!strcmp(upachv_commas(buf, sizeof buf, 1000), "1,000") && !strcmp(upachv_commas(buf, sizeof buf, 10000), "10,000") && !strcmp(upachv_commas(buf, sizeof buf, 100000), "100,000"),
        "thousands: 1,000 10,000 100,000");
  CHECK(!strcmp(upachv_commas(buf, sizeof buf, 1000000), "1,000,000") && !strcmp(upachv_commas(buf, sizeof buf, 10000000), "10,000,000") && !strcmp(upachv_commas(buf, sizeof buf, 1234567890123ull), "1,234,567,890,123"),
        "millions and more");
  upachv_commas(buf, 4, 1234567);
  CHECK(!strcmp(buf, "1,2"), "a short buffer is cut, not overrun (%s)", buf);

  upachv_text t;
  memset(&t, 0x5a, sizeof t);
  CHECK(!upachv_text_of(-1, &t) && !upachv_text_of(GC_UACHV_COUNT, &t) && !upachv_text_of(1000, &t) && !upachv_text_of(0, NULL), "an index outside the table, and no destination, are refused");
  CHECK(t.title[0] == 0x5a, "and nothing is written for them");

  int plain = 0, money = 0, ribbon = 0, damage = 0, heal = 0, level = 0, mono = 0;
  for (int i = 0; i < GC_UACHV_COUNT; i++) {
    const gc_up_achv_def* d = &gc_up_achv_defs[i];
    memset(&t, 0, sizeof t);
    CHECK(upachv_text_of(i, &t), "achievement %d has words", i);
    char want[200], key[96], n[40];
    snprintf(key, sizeof key, "achv:%s.name", d->key);
    CHECK(!strcmp(t.title, key), "achievement %d: name %s (%s)", i, key, t.title);
    switch (d->kind) {
      case GC_UKIND_MONEY:
        snprintf(want, sizeof want, "achv:moneyAchv.description|moneyAmount=%s", upachv_commas(n, sizeof n, d->amount));
        money++;
        break;
      case GC_UKIND_RIBBON:
        snprintf(want, sizeof want, "achv:ribbonAchv.description|ribbonAmount=%s", upachv_commas(n, sizeof n, d->amount));
        ribbon++;
        break;
      case GC_UKIND_DAMAGE:
        snprintf(want, sizeof want, "achv:damageAchv.description|damageAmount=%s", upachv_commas(n, sizeof n, d->amount));
        damage++;
        break;
      case GC_UKIND_HEAL:
        snprintf(want, sizeof want, "achv:healAchv.description|healAmount=%s|HP=pokemonInfo:stat.hpShortened", upachv_commas(n, sizeof n, d->amount));
        heal++;
        break;
      case GC_UKIND_LEVEL:
        snprintf(want, sizeof want, "achv:levelAchv.description|level=%u", (unsigned)d->amount);
        level++;
        break;
      case GC_UKIND_MONOTYPE:
        snprintf(want, sizeof want, "achv:monoType.description|type=Type%u", (unsigned)d->amount);
        mono++;
        break;
      default:
        snprintf(want, sizeof want, "achv:%s.description", d->key);
        plain++;
        break;
    }
    CHECK(!strcmp(t.desc, want), "achievement %d: description %s (%s)", i, want, t.desc);
    snprintf(want, sizeof want, "+%dpt", (int)d->score);
    CHECK(!strcmp(t.score, want), "achievement %d: score %s (%s)", i, want, t.score);
    CHECK(t.icon == d->icon && t.icon && t.icon[0], "achievement %d: the table's icon", i);
    CHECK(t.tier == gc_up_achv_tier(i) && t.tier >= 0 && t.tier <= 4, "achievement %d: tier %d", i, t.tier);
  }
  CHECK(money == 4 && ribbon == 5 && damage == 4 && heal == 4 && level == 3 && mono == 18 && plain == 38, "the kinds: %d money, %d ribbon, %d damage, %d heal, %d level, %d mono type, %d others", money, ribbon, damage, heal, level, mono, plain);

  /* spot checks against upstream's own wording */
  upachv_text_of(GC_UACHV_10K_MONEY, &t);
  CHECK(!strcmp(t.desc, "achv:moneyAchv.description|moneyAmount=10,000") && !strcmp(t.score, "+25pt") && !strcmp(t.icon, "nugget"), "10K money: 10,000, 25 points, the Nugget");
  upachv_text_of(GC_UACHV_10M_MONEY, &t);
  CHECK(!strcmp(t.desc, "achv:moneyAchv.description|moneyAmount=10,000,000"), "10M money: 10,000,000");
  upachv_text_of(GC_UACHV_CLASSIC_VICTORY, &t);
  CHECK(!strcmp(t.score, "+250pt") && t.tier == gc_up_achv_tier(GC_UACHV_CLASSIC_VICTORY) && t.tier == GC_UACHV_TIER_MASTER, "the Classic victory is worth 250: a Master bar (%d)", t.tier);
  upachv_text_of(GC_UACHV_MONO_FAIRY, &t);
  CHECK(!strcmp(t.desc, "achv:monoType.description|type=Type17"), "mono Fairy asks for type 17");
  upachv_text_of(GC_UACHV_250_HEAL, &t);
  CHECK(strstr(t.desc, "healAmount=250|HP="), "250 heal");
  upachv_text_of(GC_UACHV_LV_1000, &t);
  CHECK(strstr(t.desc, "level=1000") && !strchr(t.desc, ','), "level 1000 has no separator (upstream writes the level as is)");

  /* the tiers go with the points (Achv.getTier): from the table's score, never above the Master tier */
  int by_tier[5] = {0};
  for (int i = 0; i < GC_UACHV_COUNT; i++) {
    upachv_text_of(i, &t);
    by_tier[t.tier]++;
  }
  CHECK(by_tier[GC_UACHV_TIER_COMMON] + by_tier[GC_UACHV_TIER_GREAT] + by_tier[GC_UACHV_TIER_ULTRA] + by_tier[GC_UACHV_TIER_ROGUE] + by_tier[GC_UACHV_TIER_MASTER] == GC_UACHV_COUNT, "every achievement has a tier");

  printf("up_achv_text_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

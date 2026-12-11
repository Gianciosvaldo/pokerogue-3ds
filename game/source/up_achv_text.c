/* The words and art of upstream's own achievements (see up_achv_text.h). */
#include "up_achv_text.h"

#include <stdio.h>
#include <string.h>

#include "i18n.h"

const char* upachv_commas(char* out, int n, unsigned long long v) {
  char digits[32];
  snprintf(digits, sizeof digits, "%llu", v);
  const int len = (int)strlen(digits);
  int o = 0;
  for (int i = 0; i < len && o < n - 1; i++) {
    if (i > 0 && (len - i) % 3 == 0 && o < n - 1) out[o++] = ',';
    if (o < n - 1) out[o++] = digits[i];
  }
  out[o < n ? o : n - 1] = 0;
  return out;
}

bool upachv_text_of(int idx, upachv_text* o) {
  if (!o || idx < 0 || idx >= GC_UACHV_COUNT) return false;
  const gc_up_achv_def* d = &gc_up_achv_defs[idx];
  memset(o, 0, sizeof *o);
  char key[96], n[32];
  snprintf(key, sizeof key, "achv:%s.name", d->key);
  i18n_t(o->title, sizeof o->title, key, NULL);
  switch (d->kind) {
    case GC_UKIND_MONEY:
      i18n_t(o->desc, sizeof o->desc, "achv:moneyAchv.description", "moneyAmount", upachv_commas(n, sizeof n, d->amount), NULL);
      break;
    case GC_UKIND_RIBBON:
      i18n_t(o->desc, sizeof o->desc, "achv:ribbonAchv.description", "ribbonAmount", upachv_commas(n, sizeof n, d->amount), NULL);
      break;
    case GC_UKIND_DAMAGE:
      i18n_t(o->desc, sizeof o->desc, "achv:damageAchv.description", "damageAmount", upachv_commas(n, sizeof n, d->amount), NULL);
      break;
    case GC_UKIND_HEAL: {
      char hp[32];
      i18n_t(hp, sizeof hp, "pokemonInfo:stat.hpShortened", NULL);
      i18n_t(o->desc, sizeof o->desc, "achv:healAchv.description", "healAmount", upachv_commas(n, sizeof n, d->amount), "HP", hp, NULL);
      break;
    }
    case GC_UKIND_LEVEL:
      snprintf(n, sizeof n, "%u", (unsigned)d->amount);
      i18n_t(o->desc, sizeof o->desc, "achv:levelAchv.description", "level", n, NULL);
      break;
    case GC_UKIND_MONOTYPE:   /* amount = the PokemonType: monoType.description with the type's name */
      i18n_t(o->desc, sizeof o->desc, "achv:monoType.description", "type", i18n_type_name((int)d->amount), NULL);
      break;
    default:
      snprintf(key, sizeof key, "achv:%s.description", d->key);
      i18n_t(o->desc, sizeof o->desc, key, NULL);
      break;
  }
  snprintf(o->score, sizeof o->score, "+%dpt", (int)d->score);
  o->icon = d->icon;
  o->tier = gc_up_achv_tier(idx);
  return true;
}

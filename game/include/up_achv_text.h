/*
 * up_achv_text: the words and art of upstream's own achievements (game-core's gc/up_achv.h table, 76 of them), as upstream's Achv classes give them:
 * `achv:<key>.name`, and a description that is `achv:<key>.description` for most and has the amount in it for the Money / Ribbon / Damage / Heal / Level
 * ones (`achv:moneyAchv.description` with "10,000" ...) and the type for a mono-type challenge (`achv:monoType.description`). The score reads "+250pt" on a
 * bar (upstream's AchvBar) and "250pt" in the list (achvs-ui-handler's `${achv.score}pt`); the tier comes from the score (Achv.getTier).
 *
 * Two views of one achievement, as upstream's list has them: its name shows only once it is unlocked ("???" before), and the description of a secret one
 * stays empty until it or its parent is unlocked (gc_up_achv_hidden).
 */
#ifndef GM_UP_ACHV_TEXT_H
#define GM_UP_ACHV_TEXT_H

#include <stdbool.h>

#include "gc/up_achv.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  char title[96];
  char desc[192];
  char score[16];     /* "+250pt" */
  const char* icon;   /* frame of the "items" atlas (the table's own string) */
  int tier;           /* 0..4 */
} upachv_text;

/* The words of achievement `idx` of gc_up_achv_defs (the bar's: always the name and the description). False for an index outside the table. */
bool upachv_text_of(int idx, upachv_text* out);

/* An integer with thousands separators ("1,000"; toLocaleString("en-US")). Returns out. */
const char* upachv_commas(char* out, int n, unsigned long long v);

#ifdef __cplusplus
}
#endif
#endif

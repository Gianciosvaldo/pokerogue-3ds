/*
 * run_text: the words the slot list and the result screens use for a run's summary (run_saves.h): game mode, biome, money,
 * numbers. Locale strings are upstream's (data.pak); where upstream has none the text is English.
 */
#ifndef GM_RUN_TEXT_H
#define GM_RUN_TEXT_H

#include <stdbool.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* "Classic" (gameMode:classic...) */
const char* rt_mode_name(int mode, char* out, int n);
/* The same for a run that may be one of the port's two Classic variants, which have no upstream string. */
static inline const char* rt_run_mode_name(int mode, bool bizarre, bool fusion, char* out, int n) {
  if (!bizarre && !fusion) return rt_mode_name(mode, out, n);
  snprintf(out, (size_t)n, "Classic (%s)", bizarre ? "Bizarre" : "Fusion");
  return out;
}
/* "Grassy Field" (biome:grass) */
const char* rt_biome_name(int biome, char* out, int n);
/* 1234567 -> "1,234,567" (upstream's default money format) */
const char* rt_number(long v, char* out, int n);
/* "₽1,234" (battleScene:moneyOwned) */
const char* rt_money(double money, char* out, int n);

#ifdef __cplusplus
}
#endif
#endif

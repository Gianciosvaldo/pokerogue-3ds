/*
 * halloffame: the teams that won a run, kept for good on the SD card (lorenzo 2026-12-26: "currently there is no hall of fame tab, that lets you see the
 * teams you've won the game with (if a pokemon was a fusion with custom sprite it should display that fused pokemon with the sprite that was selected when
 * the game was over)"). Upstream PokeRogue has no Hall of Fame; the model is Infinite Fusion's (Essentials' "Hall of Fame" script by FL, read from lorenzo's
 * install: HALLLIMIT = 50, the oldest entry goes at the limit, the entries are numbered by when they were made and the numbers stay when old ones go).
 *
 * Why it is not the Run History: that one keeps the last 25 runs of any result and drops a win as soon as 25 later runs ended, and its Pokemon carry no
 * fusion half. An entry here is made only by a win, never changes, and keeps each Pokemon whole as it stood at the end: the Summary page's fields (run_history.h's
 * rh_mon, in the same bytes), the name it was shown under, its fusion half and which Infinite Fusion picture it was drawn with (`design`, fusion_design.h's
 * fdes_snapshot), so a later change of that choice, a new pack or the Settings never changes how the team was recorded.
 *
 * The file is `halloffame` (save.h: CRC, .bak, atomic replace), little-endian, with a magic and a version. Rules as for the run history: a file that does not
 * decode is UNREADABLE and never overwritten (the win that ends meanwhile is not added, the caller says so); only a missing file is an empty hall.
 * No UI, no clock: the caller gives the time.
 */
#ifndef GM_HALLOFFAME_H
#define GM_HALLOFFAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "run_history.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HOF_LIMIT 50       /* Infinite Fusion's HALLLIMIT */
#define HOF_PARTY RH_PARTY
#define HOF_NAME_BYTES 84  /* menus.h's MENU_NAME_BYTES (a nickname of 20 characters is up to 80 bytes of UTF-8), the screen checks it */

/* One Pokemon of a team */
typedef struct {
  rh_mon mon;                  /* the Summary page's fields, as the Run History keeps them */
  char name[HOF_NAME_BYTES];   /* getNameToRender(): its nickname, else its species' name (a fusion's two blended) */
  bool fused;                  /* DNA Splicers or Classic (Fusion): the fields below are the second half */
  uint16_t fusion_species;
  uint8_t fusion_form;
  int8_t fusion_gender;
  bool fusion_shiny;
  uint8_t fusion_variant;
  uint32_t design;             /* fdes_snapshot() when the run ended: a design's tag, or FDES_SNAP_OWN */
} hof_mon;

typedef struct {
  int64_t time;                /* seconds since 1970 when the run ended, 0 = not known */
  int mode;                    /* GameModes */
  bool bizarre, fusion;        /* ... played as Classic (Bizarre) or Classic (Fusion) */
  int wave, biome, score;
  int64_t money;
  uint8_t n_party;
  hof_mon party[HOF_PARTY];    /* in the player's order */
  char name[RSV_NAME_LEN];     /* the run's name (Rename Run), "" = none */
} hof_entry;

/* Bytes of the longest file the encoder writes (the decoder refuses a longer one) */
#define HOF_ENTRY_MAX 1280
#define HOF_FILE_MAX (16 + HOF_LIMIT * HOF_ENTRY_MAX)

typedef enum {
  HOF_OK,                      /* read (an empty hall if there was no file) */
  HOF_UNREADABLE,              /* there is a file and it does not decode (damaged, or made by a newer version) */
} hof_status;

/* Reads the hall from the SD card into the module's copy, replaced on every call that returns HOF_OK and emptied on HOF_UNREADABLE. */
hof_status hof_load(void);
int hof_count(void);
/* i = 0 is the newest. NULL outside 0..count-1. Valid until the next hof_load / hof_add. */
const hof_entry* hof_get(int i);
/* The "Hall of Fame No." of hof_get(i): the wins ever recorded minus i. It does not fall when an old entry is dropped at the limit. */
int hof_number(int i);
/* Adds the entry as the newest and writes the file; the hall is first read from the card. False: nothing was written and the copy is as it was (the file
 * is unreadable, or the SD card refused the write); `status` (may be NULL) says which. */
bool hof_add(const hof_entry* e, hof_status* status);

/* The byte format, for the tests: encodes `n` entries (oldest first, `total` = wins ever recorded, at least n) into `out` and returns the length, or 0 when
 * they do not fit; decodes `len` bytes into `out` (up to `cap`) and returns the count, or -1 when they do not decode. */
size_t hof_encode(const hof_entry* e, int n, uint32_t total, uint8_t* out, size_t cap);
int hof_decode(const uint8_t* buf, size_t len, hof_entry* out, int cap, uint32_t* total);

/* ---- building an entry from the run that was won (halloffame_record.c) ---- */
struct gc_run;
/* Fills `out` from the run as it ended: `now` (seconds, the caller's clock), `name` (the run's name, may be NULL). Each Pokemon's design is the one it is drawn
 * with at this moment (fusion_design.h). Never fails. */
void hof_record(const struct gc_run* run, int64_t now, const char* name, hof_entry* out);

#ifdef __cplusplus
}
#endif
#endif

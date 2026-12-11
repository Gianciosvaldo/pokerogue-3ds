/*
 * daily_clears: the Daily Runs the player has won, kept as the seeds on the SD card (the file "daily" next to the system data: save.h's CRC, backup and
 * atomic replace). Upstream keeps the same list in localStorage ("daily", GameData.offlineNewClear): a won Daily Run counts (dailyRunSessionsWon and the
 * Daily Victory achievement) only the first time its seed is won; the second win of the same day's seed is not a new clear.
 *
 * The list holds the newest DC_MAX seeds (a seed is a day's: about one a day). A file that cannot be read is an empty list (a win would count again,
 * which is the generous way to be wrong), and is never written over by a read.
 */
#ifndef GM_DAILY_CLEARS_H
#define GM_DAILY_CLEARS_H

#include <stdbool.h>
#include <stddef.h>

#include "gc/run.h"
#include "save.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DC_MAX 800
#define DC_SEED_MAX 24   /* a daily seed is 16 characters (btoa of the date); an event's 18-digit one is not played */

/* Whether `seed` (the run's seed as text) was won before. */
bool dc_cleared(const char* seed);
/* Adds `seed` to the list and writes it. True when it was not there before and is stored now. False when it was there, or the write failed (then the
 * list in memory is as before, so the next win tries again). */
bool dc_mark(const char* seed);

/* A run begins or is loaded: sets `run->daily_cleared_before` (game-core's gc_daily_finish counts a win only when it is false) from the list, for a Daily Run;
 * false for every other mode. */
void dc_begin(gc_run* run);
/* A Daily Run was won (the clear screen): its seed goes into the list. True when it was new. Nothing for another mode, or a seed that cannot be one. */
bool dc_won(const gc_run* run);

typedef struct {
  save_result (*read)(const char* name, char** out, size_t* len, bool* used_backup);
  save_result (*write)(const char* name, const void* data, size_t len);
} dc_io;
void dc_set_io(const dc_io* io);   /* NULL: save_read / save_write */
void dc_reset(void);               /* forget what was read (the next call reads the file again). For tests */

#ifdef __cplusplus
}
#endif
#endif

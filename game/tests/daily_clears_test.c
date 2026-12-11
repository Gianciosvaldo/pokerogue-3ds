/* daily_clears_test: the list of Daily Runs won (source/daily_clears.c): a seed counts as cleared once it is marked, the list survives a re-read of the file,
 * a seed is marked once, the oldest seeds go when it is full, a write the card refuses leaves the list as it was, and what is not a seed is not stored.
 *
 *   make daily_clears_test && build/daily_clears_test
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "daily_clears.h"
#include "gc/run.h"

static int checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "daily_clears_test line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static char* card;
static size_t card_len;
static int writes;
static bool allow = true;
static save_result io_read(const char* name, char** out, size_t* len, bool* used_backup) {
  CHECK(!strcmp(name, "daily"));
  if (used_backup) *used_backup = false;
  if (!card) return SAVE_NOT_FOUND;
  *out = malloc(card_len + 1);
  memcpy(*out, card, card_len);
  (*out)[card_len] = 0;
  *len = card_len;
  return SAVE_OK;
}
static save_result io_write(const char* name, const void* data, size_t len) {
  CHECK(!strcmp(name, "daily"));
  if (!allow) return SAVE_IO_ERROR;
  free(card);
  card = malloc(len + 1);
  memcpy(card, data, len);
  card[len] = 0;
  card_len = len;
  writes++;
  return SAVE_OK;
}

static void fresh(void) {
  free(card);
  card = NULL;
  card_len = 0;
  writes = 0;
  allow = true;
  const dc_io io = {io_read, io_write};
  dc_set_io(&io);
}

int main(void) {
  /* no file: nothing is cleared, and a read writes nothing */
  fresh();
  CHECK(!dc_cleared("Y2hhbGxlbmdl") && !dc_cleared("") && !dc_cleared(NULL) && writes == 0);

  /* a seed is marked once: the first call stores it, the second does not */
  CHECK(dc_mark("MjAyNi0xMi0xMA==") && writes == 1);
  CHECK(dc_cleared("MjAyNi0xMi0xMA==") && !dc_cleared("MjAyNi0xMi0xMQ==") && !dc_cleared("MjAyNi0xMi0x"));   /* the start of a seed is not a seed won */
  CHECK(!dc_mark("MjAyNi0xMi0xMA==") && writes == 1);
  CHECK(dc_mark("MjAyNi0xMi0xMQ==") && writes == 2 && dc_cleared("MjAyNi0xMi0xMQ=="));

  /* what is on the card is what comes back after a re-read, in the same order */
  dc_reset();
  CHECK(dc_cleared("MjAyNi0xMi0xMA==") && dc_cleared("MjAyNi0xMi0xMQ==") && !dc_cleared("MjAyNi0xMi0xMg=="));
  CHECK(!strcmp(card, "MjAyNi0xMi0xMA==\nMjAyNi0xMi0xMQ==\n"));

  /* a write the card refuses: the seed is not cleared, and the next win tries again */
  allow = false;
  CHECK(!dc_mark("MjAyNi0xMi0xMg==") && !dc_cleared("MjAyNi0xMi0xMg=="));
  allow = true;
  CHECK(dc_mark("MjAyNi0xMi0xMg==") && dc_cleared("MjAyNi0xMi0xMg=="));

  /* what is not a seed is not stored: empty, with a space or a line break, too long */
  fresh();
  CHECK(!dc_mark("") && !dc_mark(NULL) && !dc_mark("a b") && !dc_mark("a\nb") && !dc_mark("abcdefghijklmnopqrstuvwxyz") && writes == 0);
  CHECK(dc_mark("abcdefghijklmnopqrstuvwx") && dc_cleared("abcdefghijklmnopqrstuvwx"));   /* 24: the longest */

  /* a file with lines that are not seeds keeps the ones that are */
  fresh();
  const char* mixed = "good1\n\nbad seed\nthis-line-is-much-too-long-to-be-a-seed\ngood2\r\n";
  card = strdup(mixed);
  card_len = strlen(mixed);
  CHECK(dc_cleared("good1") && !dc_cleared("bad seed") && !dc_cleared("good2"));   /* "good2\r" has a control character: not a seed */
  CHECK(dc_mark("good3") && !strcmp(card, "good1\ngood3\n"));   /* and what is not a seed is not written back */

  /* the list is full: the oldest seed goes, the newest DC_MAX stay */
  fresh();
  char s[32];
  for (int i = 0; i < DC_MAX + 5; i++) {
    snprintf(s, sizeof s, "seed%05d", i);
    CHECK(dc_mark(s));
  }
  dc_reset();
  for (int i = 0; i < DC_MAX + 5; i++) {
    snprintf(s, sizeof s, "seed%05d", i);
    CHECK(dc_cleared(s) == (i >= 5));
  }
  int lines = 0;
  for (size_t i = 0; i < card_len; i++) lines += card[i] == '\n';
  CHECK(lines == DC_MAX);

  /* a run: the Daily Run's seed is the run's own text; another mode never reads or writes the list */
  fresh();
  static gc_run run;
  gc_run_new(&run, GAME_MODES_DAILY, "MjAyNi0xMi0xMA==", 1);
  run.daily_cleared_before = true;
  dc_begin(&run);
  CHECK(!run.daily_cleared_before && writes == 0);
  CHECK(dc_won(&run) && writes == 1 && dc_cleared("MjAyNi0xMi0xMA=="));
  CHECK(!dc_won(&run) && writes == 1);   /* the second win of the day's seed is not a new clear */
  dc_begin(&run);
  CHECK(run.daily_cleared_before);
  gc_run_new(&run, GAME_MODES_CLASSIC, "MjAyNi0xMi0xMA==", 1);
  run.daily_cleared_before = true;
  dc_begin(&run);
  CHECK(!run.daily_cleared_before && !dc_won(&run) && writes == 1);
  gc_run_new(&run, GAME_MODES_CLASSIC, "MjAyNi0xMi0xMw==", 1);   /* a seed not won before, in a run that is not a Daily one */
  CHECK(!dc_won(&run) && writes == 1 && !dc_cleared("MjAyNi0xMi0xMw=="));
  gc_run_new(&run, GAME_MODES_DAILY, "MjAyNi0xMi0xMQ==", 1);
  dc_begin(&run);
  CHECK(!run.daily_cleared_before && dc_won(&run) && writes == 2);   /* another day */

  free(card);
  printf("daily_clears_test: %d checks passed\n", checks);
  return 0;
}

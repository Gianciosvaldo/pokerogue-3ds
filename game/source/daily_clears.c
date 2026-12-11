/* The Daily Runs won, as seeds (see daily_clears.h). */
#include "daily_clears.h"

#include <stdlib.h>
#include <string.h>

#define FILE_NAME "daily"

static struct {
  bool loaded;
  char seed[DC_MAX][DC_SEED_MAX + 1];   /* oldest first */
  int n;
  dc_io io;
  bool have_io;
} D;

static save_result do_read(char** out, size_t* len, bool* used_backup) {
  return D.have_io ? D.io.read(FILE_NAME, out, len, used_backup) : save_read(FILE_NAME, out, len, used_backup);
}

static save_result do_write(const void* data, size_t len) {
  return D.have_io ? D.io.write(FILE_NAME, data, len) : save_write(FILE_NAME, data, len);
}

void dc_set_io(const dc_io* io) {
  D.have_io = io != NULL;
  if (io) D.io = *io;
  D.loaded = false;
}

void dc_reset(void) {
  D.loaded = false;
  D.n = 0;
}

/* a seed is plain text with no line break: a line of anything else is not one */
static bool valid(const char* s) {
  const size_t n = s ? strlen(s) : 0;
  if (n == 0 || n > DC_SEED_MAX) return false;
  for (size_t i = 0; i < n; i++)
    if ((unsigned char)s[i] < 33 || (unsigned char)s[i] > 126) return false;
  return true;
}

static void load(void) {
  if (D.loaded) return;
  D.loaded = true;
  D.n = 0;
  char* text = NULL;
  size_t len = 0;
  bool backup = false;
  if (do_read(&text, &len, &backup) != SAVE_OK || !text) return;
  size_t i = 0;
  while (i < len) {
    size_t e = i;
    while (e < len && text[e] != '\n') e++;
    char line[DC_SEED_MAX + 2];
    const size_t n = e - i;
    if (n > 0 && n <= DC_SEED_MAX) {
      memcpy(line, text + i, n);
      line[n] = 0;
      if (valid(line) && D.n < DC_MAX) {
        memcpy(D.seed[D.n++], line, n + 1);
      }
    }
    i = e + 1;
  }
  free(text);
}

bool dc_cleared(const char* seed) {
  if (!valid(seed)) return false;
  load();
  for (int i = 0; i < D.n; i++)
    if (!strcmp(D.seed[i], seed)) return true;
  return false;
}

bool dc_mark(const char* seed) {
  if (!valid(seed) || dc_cleared(seed)) return false;
  /* the new list: the newest DC_MAX seeds, the oldest dropped when it is full */
  const int drop = D.n >= DC_MAX ? 1 : 0;
  static char buf[(DC_MAX + 1) * (DC_SEED_MAX + 1)];
  size_t len = 0;
  for (int i = drop; i < D.n; i++) {
    const size_t n = strlen(D.seed[i]);
    memcpy(buf + len, D.seed[i], n);
    len += n;
    buf[len++] = '\n';
  }
  const size_t n = strlen(seed);
  memcpy(buf + len, seed, n);
  len += n;
  buf[len++] = '\n';
  if (do_write(buf, len) != SAVE_OK) return false;
  if (drop) {
    memmove(D.seed[0], D.seed[1], (size_t)(D.n - 1) * sizeof D.seed[0]);
    D.n--;
  }
  memcpy(D.seed[D.n++], seed, n + 1);
  return true;
}

/* the run's seed as text; false when it is not a plain one (a Daily Run's is the 16 characters of btoa of the date) */
static bool seed_text(const gc_run* run, char out[DC_SEED_MAX + 1]) {
  const size_t n = run->run.seed.len;
  if (n == 0 || n > DC_SEED_MAX) return false;
  for (size_t i = 0; i < n; i++) {
    const unsigned c = (unsigned)run->run.seed.u[i];
    if (c < 33 || c > 126) return false;
    out[i] = (char)c;
  }
  out[n] = 0;
  return true;
}

void dc_begin(gc_run* run) {
  char seed[DC_SEED_MAX + 1];
  run->daily_cleared_before = run->run.mode == GAME_MODES_DAILY && seed_text(run, seed) && dc_cleared(seed);
}

bool dc_won(const gc_run* run) {
  char seed[DC_SEED_MAX + 1];
  return run->run.mode == GAME_MODES_DAILY && seed_text(run, seed) && dc_mark(seed);
}

/* The Hall of Fame on the SD card (see halloffame.h). */
#include "halloffame.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "save.h"

#define FILE_NAME "halloffame"
#define MAGIC "HOF"
#define VERSION 1
#define MODE_BIZARRE 0x40u /* in the mode byte, as the Run History's */
#define MODE_FUSION 0x80u
#define RH_MON_MAX 128     /* bytes of one rh_mon as rhist_mon_put writes it (about 70) */

static hof_entry g_e[HOF_LIMIT + 1]; /* oldest first; the extra one is where an entry being added sits until the file is written */
static int g_n;
static uint32_t g_total;             /* wins ever recorded */

/* ------------------------------------------------------------------ the byte format */

typedef struct {
  uint8_t* p;
  size_t n, cap;
  bool bad;
} wbuf;

static void w8(wbuf* w, unsigned v) {
  if (w->n >= w->cap) {
    w->bad = true;
    return;
  }
  w->p[w->n++] = (uint8_t)v;
}
static void w16(wbuf* w, unsigned v) { w8(w, v & 0xff), w8(w, (v >> 8) & 0xff); }
static void w32(wbuf* w, uint32_t v) { w16(w, v & 0xffff), w16(w, v >> 16); }
static void w64(wbuf* w, uint64_t v) { w32(w, (uint32_t)v), w32(w, (uint32_t)(v >> 32)); }
static void wstr(wbuf* w, const char* s, size_t max) { /* a length byte, then the bytes (max includes the NUL) */
  const size_t len = strnlen(s, max);
  if (len >= max) {
    w->bad = true;
    return;
  }
  w8(w, (unsigned)len);
  for (size_t i = 0; i < len; i++) w8(w, (uint8_t)s[i]);
}

typedef struct {
  const uint8_t* p;
  size_t n, i;
  bool bad;
} rbuf;

static unsigned r8(rbuf* r) {
  if (r->i >= r->n) {
    r->bad = true;
    return 0;
  }
  return r->p[r->i++];
}
static unsigned r16(rbuf* r) {
  const unsigned lo = r8(r);
  return lo | (r8(r) << 8);
}
static uint32_t r32(rbuf* r) {
  const uint32_t lo = r16(r);
  return lo | ((uint32_t)r16(r) << 16);
}
static uint64_t r64(rbuf* r) {
  const uint64_t lo = r32(r);
  return lo | ((uint64_t)r32(r) << 32);
}
static void rstr(rbuf* r, char* out, size_t max) {
  const size_t len = r8(r);
  if (len >= max || r->i + len > r->n) {
    r->bad = true;
    out[0] = 0;
    return;
  }
  memcpy(out, r->p + r->i, len);
  out[len] = 0;
  r->i += len;
  for (size_t i = 0; i < len; i++) /* text for a screen: no control characters */
    if ((uint8_t)out[i] < 0x20 || out[i] == 0x7f) r->bad = true;
}

static void put_mon(wbuf* w, const hof_mon* m) {
  wstr(w, m->name, sizeof m->name);
  w8(w, (m->fused ? 1u : 0u) | (m->fusion_shiny ? 2u : 0u));
  w16(w, m->fusion_species);
  w8(w, m->fusion_form);
  w8(w, (uint8_t)m->fusion_gender);
  w8(w, m->fusion_variant);
  w32(w, m->design);
  uint8_t tmp[RH_MON_MAX];
  const size_t n = rhist_mon_put(&m->mon, tmp, sizeof tmp);
  if (!n) w->bad = true;
  w8(w, (unsigned)n);
  for (size_t i = 0; i < n; i++) w8(w, tmp[i]);
}

static void get_mon(rbuf* r, hof_mon* m) {
  memset(m, 0, sizeof *m);
  rstr(r, m->name, sizeof m->name);
  const unsigned flags = r8(r);
  if (flags > 3u) r->bad = true;
  m->fused = flags & 1u;
  m->fusion_shiny = flags & 2u;
  m->fusion_species = (uint16_t)r16(r);
  m->fusion_form = (uint8_t)r8(r);
  m->fusion_gender = (int8_t)r8(r);
  m->fusion_variant = (uint8_t)r8(r);
  m->design = r32(r);
  if (!m->fused && (m->fusion_species || m->fusion_shiny)) r->bad = true; /* a half with no fusion */
  const size_t n = r8(r);
  if (r->bad || n == 0 || r->i + n > r->n) {
    r->bad = true;
    return;
  }
  if (rhist_mon_get(r->p + r->i, n, &m->mon) != n) r->bad = true; /* exactly the bytes it announced */
  r->i += n;
}

static void put_entry(wbuf* w, const hof_entry* e) {
  w64(w, (uint64_t)e->time);
  w8(w, (unsigned)e->mode | (e->bizarre ? MODE_BIZARRE : 0u) | (e->fusion ? MODE_FUSION : 0u));
  w32(w, (uint32_t)e->wave);
  w16(w, (unsigned)e->biome);
  w32(w, (uint32_t)e->score);
  w64(w, (uint64_t)e->money);
  if (e->n_party > HOF_PARTY) w->bad = true;
  w8(w, e->n_party);
  for (int i = 0; i < e->n_party && i < HOF_PARTY; i++) put_mon(w, &e->party[i]);
  wstr(w, e->name, sizeof e->name);
}

static void get_entry(rbuf* r, hof_entry* e) {
  memset(e, 0, sizeof *e);
  e->time = (int64_t)r64(r);
  const unsigned m = r8(r);
  e->mode = (int)(m & ~(MODE_BIZARRE | MODE_FUSION));
  e->bizarre = m & MODE_BIZARRE;
  e->fusion = m & MODE_FUSION;
  e->wave = (int)r32(r);
  e->biome = (int16_t)r16(r);
  e->score = (int)r32(r);
  e->money = (int64_t)r64(r);
  e->n_party = (uint8_t)r8(r);
  if (e->n_party > HOF_PARTY) {
    r->bad = true;
    return;
  }
  for (int i = 0; i < e->n_party && !r->bad; i++) get_mon(r, &e->party[i]);
  rstr(r, e->name, sizeof e->name);
}

size_t hof_encode(const hof_entry* e, int n, uint32_t total, uint8_t* out, size_t cap) {
  if (n < 0 || n > HOF_LIMIT || total < (uint32_t)n) return 0;
  wbuf w = {out, 0, cap, false};
  for (const char* m = MAGIC; *m; m++) w8(&w, (uint8_t)*m);
  w8(&w, VERSION);
  w32(&w, total);
  w8(&w, (unsigned)n);
  w8(&w, 0); /* reserved */
  w16(&w, 0);
  for (int i = 0; i < n; i++) put_entry(&w, &e[i]);
  return w.bad ? 0 : w.n;
}

int hof_decode(const uint8_t* buf, size_t len, hof_entry* out, int cap, uint32_t* total) {
  rbuf r = {buf, len, 0, false};
  for (const char* m = MAGIC; *m; m++)
    if (r8(&r) != (uint8_t)*m) return -1;
  if (r8(&r) != VERSION) return -1;
  const uint32_t t = r32(&r);
  const int n = (int)r8(&r);
  const unsigned reserved = r8(&r);
  const unsigned reserved16 = r16(&r);
  if (reserved != 0 || reserved16 != 0 || n > HOF_LIMIT || n > cap || t < (uint32_t)n || t > 0x7fffffffu || r.bad) return -1;
  for (int i = 0; i < n; i++) {
    get_entry(&r, &out[i]);
    if (r.bad) return -1;
  }
  if (r.i != r.n) return -1; /* nothing after the last entry */
  if (total) *total = t;
  return n;
}

/* ------------------------------------------------------------------ the file */

hof_status hof_load(void) {
  char* data = NULL;
  size_t len = 0;
  bool backup = false;
  const save_result sr = save_read(FILE_NAME, &data, &len, &backup);
  g_n = 0;
  g_total = 0;
  if (sr == SAVE_NOT_FOUND) return HOF_OK;
  if (sr != SAVE_OK) return HOF_UNREADABLE;
  hof_status st = HOF_OK;
  uint32_t total = 0;
  const int n = len <= HOF_FILE_MAX ? hof_decode((const uint8_t*)data, len, g_e, HOF_LIMIT, &total) : -1;
  if (n < 0) {
    st = HOF_UNREADABLE;
  } else {
    g_n = n;
    g_total = total;
  }
  free(data);
  return st;
}

int hof_count(void) { return g_n; }

const hof_entry* hof_get(int i) { return i >= 0 && i < g_n ? &g_e[g_n - 1 - i] : NULL; }

int hof_number(int i) { return i >= 0 && i < g_n ? (int)g_total - i : 0; }

bool hof_add(const hof_entry* e, hof_status* status) {
  const hof_status st = hof_load();
  if (status) *status = st;
  if (st != HOF_OK) return false;
  /* the entry goes after the others; the oldest are left out of the file while it is at the limit, and the copy changes only once it is written */
  g_e[g_n] = *e;
  const int total_n = g_n + 1;
  const int skip = total_n > HOF_LIMIT ? total_n - HOF_LIMIT : 0;
  uint8_t* buf = (uint8_t*)malloc(HOF_FILE_MAX);
  if (!buf) return false;
  const size_t len = hof_encode(&g_e[skip], total_n - skip, g_total + 1, buf, HOF_FILE_MAX);
  bool ok = false;
  if (len > 0 && save_write(FILE_NAME, buf, len) == SAVE_OK) {
    if (skip) memmove(g_e, g_e + skip, sizeof(hof_entry) * (size_t)(total_n - skip));
    g_n = total_n - skip;
    g_total++;
    ok = true;
  }
  free(buf);
  return ok;
}

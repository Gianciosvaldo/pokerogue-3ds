/* halloffame_test: the Hall of Fame on the SD card (halloffame.c, halloffame_record.c) with the real save.c, on the host.
 *
 *   make halloffame_test && build/halloffame_test
 *
 * Works in a temporary folder (the SD card's "sdmc:/..." paths are relative here). Checks: an empty hall, entries written and read back field by field
 * (the fusion half and the design snapshot of every Pokemon included), newest first, the limit of 50 (the oldest goes) with the numbers staying where they
 * were, the byte format (every cut of a file and every flipped bit is refused or read without a crash; the longest entry fits HOF_ENTRY_MAX), a file that
 * does not decode is never overwritten and the win that ends meanwhile is not added, a failed write leaves the hall as it was, and the entry built from a
 * real game-core run: the party in the player's order, a fusion's half, the nickname or fused name, and the design asked of fdes_snapshot. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "fusion_design.h"
#include "gc/custom.h"
#include "gc/run.h"
#include "halloffame.h"
#include "menus.h"
#include "pr_data.h"
#include "pr_enums.h"
#include "save.h"

static int checks, failed;
#define CHECK(cond, ...)                                  \
  do {                                                    \
    checks++;                                             \
    if (!(cond)) {                                        \
      failed++;                                           \
      printf("FAIL line %d: %s: ", __LINE__, #cond);      \
      printf(__VA_ARGS__);                                \
      printf("\n");                                       \
    }                                                     \
  } while (0)

/* ---- the surroundings hof_record reads: the species' names, and fusion_design's snapshot (its own test is fusion_design_test) */
const char* i18n_species_name(int id) {
  static char b[4][24];
  static int i;
  i = (i + 1) % 4;
  snprintf(b[i], sizeof b[i], "Species%d", id);
  return b[i];
}
static menu_mon g_seen[HOF_PARTY];
static int n_seen;
uint32_t fdes_snapshot(const menu_mon* m) {
  if (n_seen < HOF_PARTY) g_seen[n_seen++] = *m;
  return m->fusion ? 0x61000000u + m->fusion_species : FDES_SNAP_OWN;
}

static rh_mon mon(int seed) {
  rh_mon m;
  memset(&m, 0, sizeof m);
  m.species = (uint16_t)(1 + seed * 7 % 900);
  m.form = (uint8_t)(seed % 3);
  m.gender = (int8_t)(seed % 3 - 1);
  m.shiny = seed % 5 == 0;
  m.variant = (uint8_t)(seed % 3);
  m.level = (uint32_t)(5 + seed * 13);
  m.hp = (uint32_t)(10 + seed);
  m.nature = (uint8_t)(seed % 25);
  m.ability = (uint16_t)(1 + seed % 200);
  m.passive = (uint16_t)(seed % 100);
  m.has_passive = seed % 2 == 0;
  m.n_moves = (uint8_t)(1 + seed % 4);
  for (int i = 0; i < m.n_moves; i++) {
    m.moves[i] = (uint16_t)(1 + (seed + i) % 700);
    m.pp_used[i] = (uint8_t)(i + seed % 3);
    m.pp_max[i] = (uint8_t)(10 + i * 5);
  }
  m.types[0] = (int8_t)(seed % 18);
  m.types[1] = seed % 2 ? (int8_t)((seed + 3) % 18) : -1;
  for (int i = 0; i < 6; i++) {
    m.stats[i] = (uint32_t)(20 + seed + i * 11);
    m.ivs[i] = (uint8_t)((seed + i) % 32);
  }
  m.friendship = (uint8_t)(seed % 256);
  m.tera_type = (int8_t)(seed % 19 - 1);
  m.luck = (uint8_t)(seed % 4);
  return m;
}

static hof_mon hmon(int seed) {
  hof_mon h;
  memset(&h, 0, sizeof h);
  h.mon = mon(seed);
  snprintf(h.name, sizeof h.name, "Mon %d", seed);
  h.fused = seed % 2 == 0;
  if (h.fused) {
    h.fusion_species = (uint16_t)(2 + seed * 11 % 900);
    h.fusion_form = (uint8_t)(seed % 4);
    h.fusion_gender = (int8_t)(seed % 3 - 1);
    h.fusion_shiny = seed % 3 == 0;
    h.fusion_variant = (uint8_t)(seed % 3);
  }
  h.design = seed % 4 == 1 ? FDES_SNAP_OWN : seed % 4 == 2 ? 0 : 0x61000000u + (uint32_t)seed; /* the main art, an alternative's letters, PokeRogue's own */
  return h;
}

static hof_entry entry(int seed) {
  hof_entry e;
  memset(&e, 0, sizeof e);
  e.time = 1760000000 + seed * 3600;
  e.mode = seed % 5;
  e.bizarre = seed % 4 == 1;
  e.fusion = seed % 4 == 2;
  e.wave = 1 + seed * 7;
  e.biome = seed % 40 - 1;
  e.score = seed * 1234;
  e.money = (int64_t)seed * 100003;
  e.n_party = (uint8_t)(1 + seed % 6);
  for (int i = 0; i < e.n_party; i++) e.party[i] = hmon(seed + i);
  if (seed % 3 == 0) snprintf(e.name, sizeof e.name, "Run %d", seed);
  return e;
}

static bool same_hmon(const hof_mon* a, const hof_mon* b) {
  return !memcmp(&a->mon, &b->mon, sizeof a->mon) && !strcmp(a->name, b->name) && a->fused == b->fused && a->fusion_species == b->fusion_species &&
         a->fusion_form == b->fusion_form && a->fusion_gender == b->fusion_gender && a->fusion_shiny == b->fusion_shiny && a->fusion_variant == b->fusion_variant &&
         a->design == b->design;
}

/* field by field, not memcmp: the structs have padding */
static bool same(const hof_entry* a, const hof_entry* b) {
  if (a->time != b->time || a->mode != b->mode || a->bizarre != b->bizarre || a->fusion != b->fusion || a->wave != b->wave || a->biome != b->biome ||
      a->score != b->score || a->money != b->money || a->n_party != b->n_party || strcmp(a->name, b->name))
    return false;
  for (int i = 0; i < a->n_party; i++)
    if (!same_hmon(&a->party[i], &b->party[i])) return false;
  return true;
}

static void write_raw(const char* path, const void* data, size_t n) {
  FILE* f = fopen(path, "wb");
  if (f) {
    fwrite(data, 1, n, f);
    fclose(f);
  }
}

static bool read_raw(const char* path, uint8_t** out, size_t* len) {
  FILE* f = fopen(path, "rb");
  if (!f) return false;
  fseek(f, 0, SEEK_END);
  *len = (size_t)ftell(f);
  fseek(f, 0, SEEK_SET);
  *out = malloc(*len + 1);
  const bool ok = fread(*out, 1, *len, f) == *len;
  fclose(f);
  return ok;
}

static hof_entry g_dec[HOF_LIMIT];
static hof_entry g_in[HOF_LIMIT];
static uint8_t g_buf[HOF_FILE_MAX];
static uint8_t g_cut[HOF_FILE_MAX];

int main(void) {
  char dir[64] = "/tmp/halloffame-test-XXXXXX";
  if (!mkdtemp(dir) || chdir(dir) != 0 || mkdir("sdmc:", 0777) != 0 || !save_init()) {
    printf("FAILED: no folder for the saves\n");
    return 1;
  }
  const char* path = SAVE_DIR "/halloffame.sav";

  /* ---- no file: an empty hall */
  CHECK(hof_load() == HOF_OK && hof_count() == 0, "an empty hall");
  CHECK(hof_get(0) == NULL && hof_get(-1) == NULL && hof_number(0) == 0, "no entry 0");

  /* ---- the byte format round-trips every field */
  for (int i = 0; i < 12; i++) g_in[i] = entry(i);
  uint32_t total = 0;
  size_t len = hof_encode(g_in, 12, 40, g_buf, sizeof g_buf);
  CHECK(len > 0 && len <= 16 + 12 * HOF_ENTRY_MAX, "encoded %zu bytes", len);
  CHECK(hof_decode(g_buf, len, g_dec, HOF_LIMIT, &total) == 12 && total == 40, "decode count and total");
  for (int i = 0; i < 12; i++) CHECK(same(&g_in[i], &g_dec[i]), "entry %d differs after the round trip", i);
  /* the longest entry: a full party with the longest names, stats and designs, the longest run name */
  hof_entry big = entry(5);
  big.n_party = HOF_PARTY;
  for (int i = 0; i < HOF_PARTY; i++) {
    big.party[i] = hmon(i * 2 + 2);
    big.party[i].mon.level = 0xffffffffu;
    for (int k = 0; k < 6; k++) big.party[i].mon.stats[k] = 0xffffffffu;
    big.party[i].mon.n_moves = 4;
    memset(big.party[i].name, 'n', sizeof big.party[i].name - 1);
    big.party[i].design = 0xfffffffeu;
  }
  memset(big.name, 'y', sizeof big.name - 1);
  big.time = INT64_MAX;
  big.money = INT64_MAX;
  big.wave = 0x7fffffff;
  big.score = -5;
  len = hof_encode(&big, 1, 1, g_buf, sizeof g_buf);
  CHECK(len > 0 && len <= 16 + HOF_ENTRY_MAX, "the longest entry is %zu bytes (limit %d)", len, 16 + HOF_ENTRY_MAX);
  CHECK(hof_decode(g_buf, len, g_dec, HOF_LIMIT, NULL) == 1 && same(&big, &g_dec[0]), "the longest entry round-trips");
  CHECK(16 + (size_t)HOF_LIMIT * HOF_ENTRY_MAX == HOF_FILE_MAX && HOF_FILE_MAX == 16 + 50 * 1280, "the file's limit is 50 entries of the longest size");
  /* an entry the format can't hold is refused, not cut */
  hof_entry bad = entry(1);
  bad.n_party = 7;
  CHECK(hof_encode(&bad, 1, 1, g_buf, sizeof g_buf) == 0, "7 party members");
  bad = entry(1);
  memset(bad.party[0].name, 'x', sizeof bad.party[0].name); /* no NUL */
  CHECK(hof_encode(&bad, 1, 1, g_buf, sizeof g_buf) == 0, "a name without its NUL");
  CHECK(hof_encode(g_in, 12, 11, g_buf, sizeof g_buf) == 0, "a total below the count");
  CHECK(hof_encode(g_in, 51, 60, g_buf, sizeof g_buf) == 0 && hof_encode(g_in, -1, 60, g_buf, sizeof g_buf) == 0, "more than the limit");
  CHECK(hof_encode(g_in, 12, 12, g_buf, 100) == 0, "a buffer that is too small");

  /* ---- every cut of a file, and every flipped bit, is refused or decodes to something valid (ASan/UBSan watch the rest) */
  len = hof_encode(g_in, 3, 3, g_buf, sizeof g_buf);
  int accepted_cuts = 0;
  for (size_t n = 0; n < len; n++) {
    memcpy(g_cut, g_buf, n);
    if (hof_decode(g_cut, n, g_dec, HOF_LIMIT, NULL) >= 0) accepted_cuts++;
  }
  CHECK(accepted_cuts == 0, "%d cut files were accepted", accepted_cuts);
  CHECK(hof_decode(g_buf, len + 1, g_dec, HOF_LIMIT, NULL) == -1, "a byte after the last entry");
  int flips = 0;
  for (size_t i = 0; i < len; i++)
    for (int b = 0; b < 8; b++) {
      memcpy(g_cut, g_buf, len);
      g_cut[i] ^= (uint8_t)(1u << b);
      const int n = hof_decode(g_cut, len, g_dec, HOF_LIMIT, NULL);
      if (n >= 0)
        for (int k = 0; k < n; k++) {
          CHECK(g_dec[k].n_party <= HOF_PARTY, "a flipped bit gave a bad entry");
          for (int p = 0; p < g_dec[k].n_party; p++) CHECK(g_dec[k].party[p].fused || (!g_dec[k].party[p].fusion_species && !g_dec[k].party[p].fusion_shiny), "a half without a fusion");
        }
      flips++;
    }
  CHECK(flips == (int)len * 8, "flips");
  memcpy(g_cut, g_buf, len);
  g_cut[0] = 'X';
  CHECK(hof_decode(g_cut, len, g_dec, HOF_LIMIT, NULL) == -1, "wrong magic");
  memcpy(g_cut, g_buf, len);
  g_cut[3] = 2;
  CHECK(hof_decode(g_cut, len, g_dec, HOF_LIMIT, NULL) == -1, "wrong version");
  memcpy(g_cut, g_buf, len);
  g_cut[8] = 51;
  CHECK(hof_decode(g_cut, len, g_dec, HOF_LIMIT, NULL) == -1, "51 entries");
  memcpy(g_cut, g_buf, len);
  g_cut[4] = 2; /* a total of 2 over 3 entries */
  CHECK(hof_decode(g_cut, len, g_dec, HOF_LIMIT, NULL) == -1, "a total below the count");
  memcpy(g_cut, g_buf, len);
  g_cut[7] = 0x80; /* a total past what an int holds */
  CHECK(hof_decode(g_cut, len, g_dec, HOF_LIMIT, NULL) == -1, "a huge total");
  memcpy(g_cut, g_buf, len);
  g_cut[9] = 1; /* the reserved byte */
  CHECK(hof_decode(g_cut, len, g_dec, HOF_LIMIT, NULL) == -1, "a reserved byte that is not 0");
  CHECK(hof_decode(g_buf, len, g_dec, 2, NULL) == -1, "a caller buffer smaller than the count");
  /* a Pokemon whose rh_mon bytes are cut or longer than announced is refused, whatever the CRC says */
  {
    hof_entry one = entry(2);
    one.n_party = 1;
    len = hof_encode(&one, 1, 1, g_buf, sizeof g_buf);
    CHECK(hof_decode(g_buf, len, g_dec, HOF_LIMIT, NULL) == 1, "one Pokemon decodes");
    /* its announced length is the byte after the 4 design bytes: find it by the name's length (1 + strlen) and the 9 fixed bytes after it */
    const size_t off = 12 + 8 + 1 + 4 + 2 + 4 + 8 + 1 /* header, entry's fixed part, n_party */ + 1 + strlen(one.party[0].name) + 1 + 2 + 1 + 1 + 1 + 4;
    CHECK(off < len && g_buf[off] > 40, "the announced length is at %zu: %u", off, (unsigned)g_buf[off]);
    memcpy(g_cut, g_buf, len);
    g_cut[off] = (uint8_t)(g_buf[off] - 1);
    CHECK(hof_decode(g_cut, len, g_dec, HOF_LIMIT, NULL) == -1, "a Pokemon one byte short");
    g_cut[off] = 0;
    CHECK(hof_decode(g_cut, len, g_dec, HOF_LIMIT, NULL) == -1, "a Pokemon of no bytes");
    /* one byte longer than the Pokemon's own bytes, with that byte there, so that everything after it still lines up: only the exact-length check refuses it */
    const size_t mon_end = off + 1 + g_buf[off];
    memcpy(g_cut, g_buf, mon_end);
    g_cut[off] = (uint8_t)(g_buf[off] + 1);
    g_cut[mon_end] = 0;
    memcpy(g_cut + mon_end + 1, g_buf + mon_end, len - mon_end);
    CHECK(hof_decode(g_cut, len + 1, g_dec, HOF_LIMIT, NULL) == -1, "a Pokemon one byte longer than it is");
    memcpy(g_cut, g_buf, len);
    CHECK(hof_decode(g_cut, len, g_dec, HOF_LIMIT, NULL) == 1, "(and the untouched copy decodes)");
    /* the flags byte (1 = a fusion, 2 = its half is shiny) takes no other bit */
    const size_t flags = off - 10;
    CHECK(g_buf[flags] == (one.party[0].fused ? 1 : 0) + (one.party[0].fusion_shiny ? 2 : 0), "the flags byte is at %zu: %u", flags, (unsigned)g_buf[flags]);
    for (unsigned bad = 4; bad < 256; bad <<= 1) {
      memcpy(g_cut, g_buf, len);
      g_cut[flags] = (uint8_t)(g_buf[flags] | bad);
      CHECK(hof_decode(g_cut, len, g_dec, HOF_LIMIT, NULL) == -1, "flag bit 0x%x", bad);
    }
  }

  /* ---- adding: newest first, persisted, numbered, 50 at most (the oldest goes) */
  hof_status st = HOF_UNREADABLE;
  hof_entry e;
  for (int i = 0; i < 4; i++) {
    e = entry(100 + i);
    CHECK(hof_add(&e, &st) && st == HOF_OK, "add %d", i);
    CHECK(hof_count() == i + 1, "count %d after add %d", hof_count(), i);
    CHECK(hof_get(0) && same(hof_get(0), &e), "the newest is the one just added");
    CHECK(hof_number(0) == i + 1 && hof_number(i) == 1, "numbers %d %d after add %d", hof_number(0), hof_number(i), i);
  }
  CHECK(hof_load() == HOF_OK && hof_count() == 4, "read back %d", hof_count());
  for (int i = 0; i < 4; i++) {
    const hof_entry want = entry(103 - i);
    CHECK(hof_get(i) && same(hof_get(i), &want), "entry %d from the newest", i);
    CHECK(hof_number(i) == 4 - i, "its number: %d", hof_number(i));
  }
  CHECK(hof_get(4) == NULL && hof_number(4) == 0, "no entry past the last");
  for (int i = 4; i < 60; i++) {
    e = entry(100 + i);
    CHECK(hof_add(&e, NULL), "add %d", i);
    CHECK(hof_count() == (i + 1 < HOF_LIMIT ? i + 1 : HOF_LIMIT), "after %d adds the hall holds %d", i + 1, hof_count()); /* it never drops below the limit once it is there */
  }
  CHECK(hof_count() == HOF_LIMIT, "the limit holds: %d", hof_count());
  CHECK(hof_load() == HOF_OK && hof_count() == HOF_LIMIT, "the limit holds on disk: %d", hof_count());
  {
    /* 60 were added in all: the newest 50 (110..159) stay, in order, and they keep the numbers 60 down to 11 */
    bool order = true, numbers = true;
    for (int i = 0; i < HOF_LIMIT; i++) {
      const hof_entry want = entry(100 + 59 - i);
      if (!hof_get(i) || !same(hof_get(i), &want)) order = false;
      if (hof_number(i) != 60 - i) numbers = false;
    }
    CHECK(order, "the newest 50 stay, newest first");
    CHECK(numbers, "and keep their numbers: %d .. %d", hof_number(0), hof_number(HOF_LIMIT - 1));
  }

  /* ---- a file that does not decode: never overwritten, the win is not added, the hall is empty on screen */
  uint8_t* before;
  size_t before_len;
  CHECK(read_raw(path, &before, &before_len) && before_len <= HOF_FILE_MAX, "read the file");
  uint8_t* junk = malloc(before_len);
  memcpy(junk, before, before_len);
  junk[10] ^= 0x55; /* the CRC no longer matches */
  write_raw(path, junk, before_len);
  unlink(SAVE_DIR "/halloffame.sav.bak"); /* and no backup to fall back to */
  CHECK(hof_load() == HOF_UNREADABLE && hof_count() == 0, "a damaged file is unreadable");
  e = entry(7);
  CHECK(!hof_add(&e, &st) && st == HOF_UNREADABLE, "no add to an unreadable hall");
  uint8_t* after;
  size_t after_len;
  CHECK(read_raw(path, &after, &after_len) && after_len == before_len && !memcmp(after, junk, before_len), "the unreadable file was not touched");
  CHECK(access(SAVE_DIR "/halloffame.sav.bak", F_OK) != 0, "no backup was made of it");
  free(after);
  CHECK(save_write("halloffame", "HOF\x09zzzzzzzzzzzz", 16) == SAVE_OK, "write a foreign file");
  CHECK(hof_load() == HOF_UNREADABLE, "a newer version's file is unreadable");
  CHECK(!hof_add(&e, &st) && st == HOF_UNREADABLE, "no add to it either");
  unlink(path);
  unlink(SAVE_DIR "/halloffame.sav.bak");
  CHECK(hof_load() == HOF_OK && hof_count() == 0, "no file again: empty");
  CHECK(hof_add(&e, &st) && st == HOF_OK && hof_count() == 1 && hof_number(0) == 1, "a new hall starts at No. 1");
  free(before);
  free(junk);

  /* ---- a failed write leaves the hall as it was: the temp file is blocked by a folder */
  CHECK(hof_load() == HOF_OK && hof_count() == 1, "one entry");
  {
    const hof_entry second = entry(8);
    CHECK(mkdir(SAVE_DIR "/halloffame.sav.tmp", 0777) == 0, "block the temp file with a folder");
    CHECK(!hof_add(&second, &st) && st == HOF_OK, "a refused write is reported");
    CHECK(hof_count() == 1 && hof_get(0) && same(hof_get(0), &e) && hof_number(0) == 1, "the hall is as it was after a refused write");
    CHECK(hof_load() == HOF_OK && hof_count() == 1 && same(hof_get(0), &e) && hof_number(0) == 1, "and on disk");
    rmdir(SAVE_DIR "/halloffame.sav.tmp");
    CHECK(hof_add(&second, &st) && hof_count() == 2 && hof_number(0) == 2, "it works again once the card does, with the next number");
  }
  /* a refused write at the limit keeps the oldest too */
  {
    unlink(path);
    unlink(SAVE_DIR "/halloffame.sav.bak");
    for (int i = 0; i < HOF_LIMIT; i++) {
      const hof_entry x = entry(300 + i);
      CHECK(hof_add(&x, NULL), "fill %d", i);
    }
    const hof_entry extra = entry(999);
    CHECK(mkdir(SAVE_DIR "/halloffame.sav.tmp", 0777) == 0, "block the temp file again");
    CHECK(!hof_add(&extra, NULL), "a refused write at the limit");
    const hof_entry oldest = entry(300), newest = entry(300 + HOF_LIMIT - 1);
    CHECK(hof_count() == HOF_LIMIT && same(hof_get(HOF_LIMIT - 1), &oldest) && same(hof_get(0), &newest) && hof_number(0) == HOF_LIMIT, "nothing was dropped by it");
    rmdir(SAVE_DIR "/halloffame.sav.tmp");
  }

  /* ---- an entry built from the end state of a real run */
  static gc_run run;
  gc_run_new(&run, GAME_MODES_CLASSIC, "halloffametest0000000000001", 4321);
  gc_starter team[3];
  memset(team, 0, sizeof team);
  int n = 0, budget = gc_starter_budget(GAME_MODES_CLASSIC);
  for (int i = 0; i < PR_SPECIES_COUNT && n < 3; i++) {
    const pr_species* sp = &pr_species_table[i];
    const int cost = gc_starter_cost(sp->id);
    if (cost <= 0 || cost > budget) continue;
    team[n].species = (uint16_t)sp->id;
    team[n].tera_type = -1;
    for (int k = 0; k < 6; k++) team[n].ivs[k] = 15;
    budget -= cost;
    n++;
  }
  const char* why = NULL;
  CHECK(n == 3 && gc_run_set_starters(&run, team, n, &why), "starters: %s", why ? why : "?");
  gc_event ev;
  while (gc_run_next_event(&run, &ev)) {
  }
  run.wave = 200;
  run.score = 4242;
  run.money = 1234.9;
  /* the player's order is not the storage order: the entry follows it */
  run.party_order[0] = 2, run.party_order[1] = 0, run.party_order[2] = 1;
  gc_mon* fused = &run.party[0]; /* second in the player's order */
  const uint16_t half = fused->b.species == SPECIES_ID_PIKACHU ? SPECIES_ID_EEVEE : SPECIES_ID_PIKACHU;
  fused->b.fusion_species = half;
  fused->b.fusion_form = 0;
  fused->b.fusion_gender = 1;
  fused->fusion_shiny = true;
  fused->fusion_variant = 2;
  snprintf(fused->b.nickname, sizeof fused->b.nickname, "Fuse Box");
  run.party[2].b.nickname[0] = 0;
  static hof_entry rec;
  n_seen = 0;
  hof_record(&run, 1760000123, "Winning run", &rec);
  CHECK(rec.time == 1760000123 && rec.wave == 200 && rec.score == 4242 && rec.money == 1234 && rec.mode == run.run.mode && rec.biome == run.biome, "record fields");
  CHECK(rec.n_party == 3 && !strcmp(rec.name, "Winning run") && !rec.fusion && !rec.bizarre, "record party and name");
  CHECK(n_seen == 3, "the snapshot was asked for each Pokemon once: %d", n_seen);
  for (int i = 0; i < 3; i++) {
    const gc_mon* g = &run.party[run.party_order[i]];
    const hof_mon* h = &rec.party[i];
    CHECK(h->mon.species == g->b.species && h->mon.level == (uint32_t)g->b.level && h->mon.nature == g->b.nature && h->mon.n_moves == g->b.n_moves &&
              h->mon.moves[0] == g->b.moves[0] && h->mon.stats[0] == (uint32_t)g->b.stats[0],
          "record party %d follows the player's order", i);
    CHECK(h->fused == (g->b.fusion_species != 0), "fused flag %d", i);
    CHECK(g_seen[i].species == g->b.species && g_seen[i].fusion == h->fused && g_seen[i].fusion_species == h->fusion_species && g_seen[i].shiny == g->b.shiny &&
              g_seen[i].variant == g->b.variant && g_seen[i].form == g->b.form && g_seen[i].gender == g->b.gender,
          "what fdes_snapshot was asked about Pokemon %d", i);
  }
  CHECK(rec.party[1].fused && rec.party[1].fusion_species == half && rec.party[1].fusion_gender == 1 && rec.party[1].fusion_shiny &&
            rec.party[1].fusion_variant == 2 && rec.party[1].fusion_form == 0,
        "the fusion half is kept");
  CHECK(g_seen[1].fusion_species == half && g_seen[1].fusion_shiny && g_seen[1].fusion_variant == 2 && g_seen[1].fusion_gender == 1,
        "the snapshot saw the half's shine and variant");
  CHECK(rec.party[1].design == 0x61000000u + half, "the design is what fdes_snapshot said: %08x", (unsigned)rec.party[1].design);
  CHECK(rec.party[0].design == FDES_SNAP_OWN && rec.party[2].design == FDES_SNAP_OWN && !rec.party[0].fused && !rec.party[0].fusion_species && !rec.party[0].fusion_shiny,
        "a Pokemon with no half is PokeRogue's own and has no half");
  CHECK(!strcmp(rec.party[1].name, "Fuse Box"), "a nickname is the name: %s", rec.party[1].name);
  CHECK(!strcmp(rec.party[0].name, i18n_species_name(run.party[run.party_order[0]].b.species)), "no nickname: the species' name: %s", rec.party[0].name);
  /* with no nickname a fusion is called by its two species blended, not by the first alone */
  fused->b.nickname[0] = 0;
  hof_record(&run, 1, NULL, &rec);
  CHECK(rec.party[1].name[0] && strcmp(rec.party[1].name, i18n_species_name(fused->b.species)), "a fusion's name is the blend: %s", rec.party[1].name);
  CHECK(!rec.name[0], "no run name");
  run.fm.on = true;
  hof_record(&run, 1, NULL, &rec);
  CHECK(rec.fusion, "a Classic (Fusion) run is recorded as one");
  run.fm.on = false;
  /* the record survives the file */
  hof_record(&run, 1760000123, "Winning run", &rec);
  unlink(path);
  unlink(SAVE_DIR "/halloffame.sav.bak");
  CHECK(hof_add(&rec, NULL) && hof_load() == HOF_OK && hof_count() == 1 && same(hof_get(0), &rec), "a recorded entry reads back whole");
  run.money = -5;
  hof_record(&run, 1, NULL, &rec);
  CHECK(rec.money == 0, "negative money is 0");
  run.money = 1e300;
  hof_record(&run, 1, NULL, &rec);
  CHECK(rec.money == (int64_t)9e15, "huge money is capped");
  run.money = 5;
  /* a corrupt order is the storage order, a party of 7 is cut to 6 */
  run.party_order[0] = 9;
  hof_record(&run, 1, NULL, &rec);
  CHECK(rec.party[0].mon.species == run.party[0].b.species, "an order that does not name a Pokemon falls back to the storage order");

  printf("halloffame_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

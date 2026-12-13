/* summary_starter_test: the starter part of a Pokemon the Summary screen shows (source/summary_starter.c), upstream's summary-ui-handler.ts (show): the candy row's
 * count, friendship and cap, and its two tints, all of the Pokemon's root species. Over game-core's real species and starter data and the real source/starter_colors.c
 * (a fake data.pak that holds a small colour file).
 *
 *   make summary_starter_test && build/summary_starter_test
 *
 * Checks: the data is the root species': Charmander's for Charmander, Charmeleon and Charizard, Pichu's for Pikachu and Raichu (not their own entries, which hold other
 * numbers); the count is the entry's, 9999 at most and 0 at least (9998, 9999, 10000, 12000 and -5 checked), the friendship is the entry's (599 passes through
 * whole); the cap is upstream's getStarterValueFriendshipCap of the root's starter cost, for every starter in the table that is a root (all ten costs seen), and 600 for a
 * root that is no starter (an id of the table's range with no cost); the tints are the colour file's for the root (Charizard gets Charmander's), white for a root the file does
 * not list or with no file; with no system data the count, friendship and cap are left as they were and the tints are still set; species 0 and a species past the
 * table take nothing from it (and the last id of the table, 9000, is read); nothing else of the Pokemon changes; the array version fills the first n and no more (n 0 touches nothing). */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gc/data.h"
#include "gc/run.h"
#include "gc/system.h"
#include "summary_starter.h"

static int checks, failed;
#define CHECK(cond, ...)                               \
  do {                                                 \
    checks++;                                          \
    if (!(cond)) {                                     \
      failed++;                                        \
      if (failed < 40) {                               \
        printf("FAIL line %d: %s: ", __LINE__, #cond); \
        printf(__VA_ARGS__);                           \
        printf("\n");                                  \
      }                                                \
    }                                                  \
  } while (0)

/* ------------------------------------------------------------------ the fake data.pak: Charmander and Pichu are listed, nothing else */
static const char* g_file = "{\"4\":[\"f8a038\",\"f8f8a0\"],\"172\":[\"102030\",\"405060\"]}";
void* pak_read(const char* key, size_t* len) {
  if (!g_file || strcmp(key, "starter-colors.json")) return NULL;
  const size_t n = strlen(g_file);
  char* p = malloc(n);
  memcpy(p, g_file, n);
  *len = n;
  return p;
}

static menu_mon mon(int species) {
  menu_mon m;
  memset(&m, 0, sizeof m);
  m.species = (uint16_t)species;
  return m;
}

int main(void) {
  gc_system* sys = calloc(1, sizeof *sys);
  assert(sys);
  /* distinct numbers for every entry we look at, so that a wrong entry shows */
  sys->starters[4] = (gc_starter_entry){.candy_count = 37, .friendship = 10};
  sys->starters[5] = (gc_starter_entry){.candy_count = 500, .friendship = 50};
  sys->starters[6] = (gc_starter_entry){.candy_count = 600, .friendship = 60};
  sys->starters[172] = (gc_starter_entry){.candy_count = 21, .friendship = 7};
  sys->starters[25] = (gc_starter_entry){.candy_count = 900, .friendship = 90};
  sys->starters[26] = (gc_starter_entry){.candy_count = 901, .friendship = 91};
  sys->starters[0] = (gc_starter_entry){.candy_count = 77, .friendship = 77};

  /* ---- the root species' data: Charmander 4, Charmeleon 5, Charizard 6 (Charmander's cost is 3: a cap of 75); Pichu 172, Pikachu 25, Raichu 26 (cost 4: 100) */
  const int chain[3] = {4, 5, 6};
  for (int i = 0; i < 3; i++) {
    menu_mon m = mon(chain[i]);
    summary_fill_starter(&m, sys);
    CHECK(m.candy_count == 37 && m.starter_friendship == 10 && m.friendship_cap == 75, "species %d: %u candy, friendship %u of %u", chain[i], (unsigned)m.candy_count, (unsigned)m.starter_friendship, (unsigned)m.friendship_cap);
    CHECK(m.candy_colors[0] == 0xf8a038 && m.candy_colors[1] == 0xf8f8a0, "species %d tints %06x %06x", chain[i], (unsigned)m.candy_colors[0], (unsigned)m.candy_colors[1]);
  }
  const int pichu_line[3] = {172, 25, 26};
  for (int i = 0; i < 3; i++) {
    menu_mon m = mon(pichu_line[i]);
    summary_fill_starter(&m, sys);
    CHECK(m.candy_count == 21 && m.starter_friendship == 7 && m.friendship_cap == 100, "species %d: %u candy, friendship %u of %u", pichu_line[i], (unsigned)m.candy_count, (unsigned)m.starter_friendship, (unsigned)m.friendship_cap);
    CHECK(m.candy_colors[0] == 0x102030 && m.candy_colors[1] == 0x405060, "species %d tints %06x %06x", pichu_line[i], (unsigned)m.candy_colors[0], (unsigned)m.candy_colors[1]);
  }

  /* ---- the count: 9999 at most, 0 at least, the friendship whole */
  const int32_t counts[7] = {0, 9998, 9999, 10000, 12000, -1, -5};
  const uint16_t wants[7] = {0, 9998, 9999, 9999, 9999, 0, 0};
  for (int i = 0; i < 7; i++) {
    sys->starters[4].candy_count = counts[i];
    menu_mon m = mon(4);
    summary_fill_starter(&m, sys);
    CHECK(m.candy_count == wants[i], "a count of %d shows %u, wanted %u", (int)counts[i], (unsigned)m.candy_count, (unsigned)wants[i]);
  }
  sys->starters[4].candy_count = 37;
  sys->starters[4].friendship = 599;
  {
    menu_mon m = mon(4);
    summary_fill_starter(&m, sys);
    CHECK(m.starter_friendship == 599, "friendship %u", (unsigned)m.starter_friendship);
  }
  sys->starters[4].friendship = 10;

  /* ---- the cap of every starter that is a root: upstream's getStarterValueFriendshipCap by starter cost */
  const uint16_t cap_of[11] = {0, 25, 50, 75, 100, 150, 200, 300, 450, 450, 600};
  int seen_cost[11] = {0};
  for (int i = 0; i < gc_starter_cost_count; i++) {
    const int id = gc_starter_costs[i].id, cost = gc_starter_costs[i].cost;
    if (gc_species_root_id((uint16_t)id) != id || cost < 1 || cost > 10) continue;
    menu_mon m = mon(id);
    summary_fill_starter(&m, sys);
    seen_cost[cost]++;
    CHECK(m.friendship_cap == cap_of[cost], "starter %d of cost %d has a cap of %u, wanted %u", id, cost, (unsigned)m.friendship_cap, (unsigned)cap_of[cost]);
  }
  for (int c = 1; c <= 10; c++) CHECK(seen_cost[c] > 0, "no starter of cost %d in the table", c);
  /* a root that is no starter (every root of the species of the first 1025 has a cost: these are ids further on): upstream's switch falls to 600 */
  int found = 0;
  for (int id = 1; id <= GC_MAX_SPECIES_ID && found < 5; id++) {
    if (gc_species_root_id((uint16_t)id) != id || gc_starter_cost(id) >= 1) continue;
    found++;
    menu_mon m = mon(id);
    summary_fill_starter(&m, sys);
    CHECK(m.friendship_cap == 600, "species %d (no starter cost) has a cap of %u", id, (unsigned)m.friendship_cap);
  }
  CHECK(found > 0, "no root without a starter cost found below GC_MAX_SPECIES_ID");

  /* ---- the last id of the table is in it (9000 is the last starters[] entry) */
  sys->starters[GC_MAX_SPECIES_ID] = (gc_starter_entry){.candy_count = 123, .friendship = 45};
  {
    menu_mon m = mon(GC_MAX_SPECIES_ID);
    summary_fill_starter(&m, sys);
    CHECK(gc_species_root_id(GC_MAX_SPECIES_ID) == GC_MAX_SPECIES_ID && m.candy_count == 123 && m.starter_friendship == 45, "the last species: %u %u", (unsigned)m.candy_count, (unsigned)m.starter_friendship);
  }

  /* ---- no file, a file that lacks the root: white and white */
  g_file = NULL;
  {
    menu_mon m = mon(6);
    summary_fill_starter(&m, sys);
    CHECK(m.candy_colors[0] == 0xFFFFFF && m.candy_colors[1] == 0xFFFFFF && m.candy_count == 37, "no file: %06x %06x, %u candy", (unsigned)m.candy_colors[0], (unsigned)m.candy_colors[1], (unsigned)m.candy_count);
  }
  g_file = "{\"172\":[\"102030\",\"405060\"]}";
  {
    menu_mon m = mon(5);
    summary_fill_starter(&m, sys);
    CHECK(m.candy_colors[0] == 0xFFFFFF && m.candy_colors[1] == 0xFFFFFF, "a root the file does not list: %06x %06x", (unsigned)m.candy_colors[0], (unsigned)m.candy_colors[1]);
  }
  g_file = "{\"4\":[\"f8a038\",\"f8f8a0\"],\"172\":[\"102030\",\"405060\"]}";

  /* ---- no system data: the three numbers stay as they were, the tints are set */
  {
    menu_mon m = mon(6);
    m.candy_count = 11, m.starter_friendship = 12, m.friendship_cap = 13;
    summary_fill_starter(&m, NULL);
    CHECK(m.candy_count == 11 && m.starter_friendship == 12 && m.friendship_cap == 13, "no system data: %u %u %u", (unsigned)m.candy_count, (unsigned)m.starter_friendship, (unsigned)m.friendship_cap);
    CHECK(m.candy_colors[0] == 0xf8a038 && m.candy_colors[1] == 0xf8f8a0, "no system data: the tints are still the root's");
  }
  /* ---- species 0, and one past the table, take nothing from it (entry 0 holds 77 and the one past the end is not there to read) */
  {
    menu_mon m = mon(0);
    summary_fill_starter(&m, sys);
    CHECK(m.candy_count == 0 && m.starter_friendship == 0 && m.friendship_cap == 0, "species 0: %u %u %u", (unsigned)m.candy_count, (unsigned)m.starter_friendship, (unsigned)m.friendship_cap);
    menu_mon far = mon(65535);
    summary_fill_starter(&far, sys);
    CHECK(far.candy_count == 0 && far.starter_friendship == 0 && far.friendship_cap == 0, "species 65535: %u %u %u", (unsigned)far.candy_count, (unsigned)far.starter_friendship, (unsigned)far.friendship_cap);
  }
  /* ---- nothing else of the Pokemon changes */
  {
    menu_mon m = mon(6);
    snprintf(m.name, sizeof m.name, "Zard");
    m.level = 42, m.friendship = 200, m.shiny = true, m.champion = true;
    menu_mon before = m;
    summary_fill_starter(&m, sys);
    before.candy_count = m.candy_count, before.starter_friendship = m.starter_friendship, before.friendship_cap = m.friendship_cap;
    before.candy_colors[0] = m.candy_colors[0], before.candy_colors[1] = m.candy_colors[1];
    CHECK(!memcmp(&m, &before, sizeof m), "something other than the candy row changed");
  }
  /* ---- the array: the first n, no more */
  {
    menu_mon list[3] = {mon(6), mon(172), mon(5)};
    summary_fill_starters(list, 2, sys);
    CHECK(list[0].candy_count == 37 && list[1].candy_count == 21, "the first two: %u %u", (unsigned)list[0].candy_count, (unsigned)list[1].candy_count);
    CHECK(list[2].candy_count == 0 && list[2].candy_colors[0] == 0 && list[2].friendship_cap == 0, "the third is left alone");
    summary_fill_starters(list, 0, sys);
    menu_mon none[1] = {mon(6)};
    summary_fill_starters(none, 0, sys);
    CHECK(none[0].candy_count == 0 && none[0].candy_colors[0] == 0, "n 0 touches nothing");
  }

  free(sys);
  printf("summary starter: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

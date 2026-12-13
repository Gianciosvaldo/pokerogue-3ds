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
 * table take nothing from it (and the last id of the table, 9000, is read); nothing else of the Pokemon changes; the array version fills the first n and no more (n 0 touches nothing).
 *
 * Also the champion ribbon (the classic win counts of the root species and of the root toward a starter, both above 0: all four combinations for the Pikachu line, whose two
 * roots differ, and Charmander's, whose are the same; a species past the table keeps what it had) and the Tera icon (only the Terastallize achievement turns it on), and
 * summary_fill_run_mon: the ball, the luck (a fusion's second half counts, an unfused Pokemon's stale fusion luck does not, never below 0, at most 254), Pokemon.exp (clamped to 32
 * bits), and below the level cap of the run's wave (10 at wave 1, 16 at wave 11, 38 at wave 50, 32 at wave 1 of a Daily Run: worked by hand from getMaxExpLevel) the points to the
 * next level and the way through the level (Pikachu, Medium Fast: level^3 points), 0 and 0 at the cap and with no run, a stale value is cleared, exp past the next level is 0 and 1,
 * exp below the level's start is its distance and 0, a NULL Pokemon changes nothing. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gc/data.h"
#include "gc/run.h"
#include "gc/system.h"
#include "gc/up_achv.h"
#include "pr_enums.h"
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
    m.level = 42, m.friendship = 200, m.shiny = true, m.champion = true, m.show_tera = true, m.luck = 3, m.exp = 99, m.pokeball = 2;
    menu_mon before = m;
    summary_fill_starter(&m, sys);
    CHECK(!m.champion && !m.show_tera, "no wins and no achievement turn the ribbon and the Tera icon off");
    before.candy_count = m.candy_count, before.starter_friendship = m.starter_friendship, before.friendship_cap = m.friendship_cap;
    before.candy_colors[0] = m.candy_colors[0], before.candy_colors[1] = m.candy_colors[1];
    before.champion = m.champion, before.show_tera = m.show_tera;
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

  /* ---- the champion ribbon: the root species' classic wins and the starter root's, both */
  {
    for (int a = 0; a < 2; a++)
      for (int b = 0; b < 2; b++) {
        sys->starters[172].classic_win_count = (uint16_t)(a ? 3 : 0);  /* Pichu: the root of the Pikachu line */
        sys->starters[25].classic_win_count = (uint16_t)(b ? 1 : 0);   /* Pikachu: the root toward a starter (Pikachu is a starter itself) */
        sys->starters[26].classic_win_count = 9;                       /* Raichu's own entry never counts */
        const int line[2] = {25, 26};
        for (int i = 0; i < 2; i++) {
          menu_mon m = mon(line[i]);
          summary_fill_starter(&m, sys);
          CHECK(m.champion == (a && b), "species %d, Pichu wins %d, Pikachu wins %d: ribbon %d", line[i], a, b, (int)m.champion);
        }
      }
    sys->starters[26].classic_win_count = 0;
    sys->starters[25].classic_win_count = 0;
    sys->starters[172].classic_win_count = 5;
    menu_mon pichu = mon(172);  /* a starter whose root is itself: its own wins decide */
    summary_fill_starter(&pichu, sys);
    CHECK(pichu.champion, "Pichu with wins");
    sys->starters[172].classic_win_count = 0;
    menu_mon pichu0 = mon(172);
    pichu0.champion = true;
    summary_fill_starter(&pichu0, sys);
    CHECK(!pichu0.champion, "Pichu without wins");

    const int zard[3] = {4, 5, 6};  /* Charmander's line: both roots are Charmander */
    for (int w = 0; w < 2; w++) {
      sys->starters[4].classic_win_count = (uint16_t)w;
      sys->starters[5].classic_win_count = 4;  /* Charmeleon's and Charizard's own entries never count */
      sys->starters[6].classic_win_count = 4;
      for (int i = 0; i < 3; i++) {
        menu_mon m = mon(zard[i]);
        summary_fill_starter(&m, sys);
        CHECK(m.champion == (w > 0), "species %d, Charmander wins %d: ribbon %d", zard[i], w, (int)m.champion);
      }
    }
    sys->starters[4].classic_win_count = 0, sys->starters[5].classic_win_count = 0, sys->starters[6].classic_win_count = 0;

    menu_mon none = mon(0);
    none.champion = true, none.show_tera = true;
    summary_fill_starter(&none, sys);
    CHECK(none.champion && none.show_tera, "species 0 keeps the ribbon and the icon it had");
    menu_mon far = mon(65535);
    far.champion = true;
    summary_fill_starter(&far, sys);
    CHECK(far.champion, "species 65535 keeps the ribbon it had");
    menu_mon last = mon(GC_MAX_SPECIES_ID);
    sys->starters[GC_MAX_SPECIES_ID].classic_win_count = 1;
    summary_fill_starter(&last, sys);
    CHECK(last.champion == (gc_species_root_for_starter(GC_MAX_SPECIES_ID) == GC_MAX_SPECIES_ID), "the last id of the table is read: %d", (int)last.champion);
    sys->starters[GC_MAX_SPECIES_ID].classic_win_count = 0;

    menu_mon keep = mon(4);
    keep.champion = true, keep.show_tera = true;
    summary_fill_starter(&keep, NULL);
    CHECK(keep.champion && keep.show_tera, "no system data leaves the ribbon and the icon as they were");
  }

  /* ---- the Tera icon: the Terastallize achievement, no other */
  {
    const int slot = gc_up_achv_slot(GC_UACHV_TERASTALLIZE);
    const int stellar = gc_up_achv_slot(GC_UACHV_STELLAR_TERASTALLIZE);
    CHECK(slot >= 0 && stellar >= 0 && slot != stellar, "the two Tera achievements have slots");
    menu_mon m = mon(6);
    summary_fill_starter(&m, sys);
    CHECK(!m.show_tera, "locked");
    sys->achievement_flags[stellar] = 1;
    summary_fill_starter(&m, sys);
    CHECK(!m.show_tera, "the Stellar one does not count");
    sys->achievement_flags[slot] = 1;
    summary_fill_starter(&m, sys);
    CHECK(m.show_tera, "unlocked");
    sys->achievement_flags[slot] = 0;
    sys->achievement_flags[stellar] = 0;
    summary_fill_starter(&m, sys);
    CHECK(!m.show_tera, "locked again");
  }

  /* ---- summary_fill_run_mon: the run's part of a party member */
  {
    gc_run* run = calloc(1, sizeof *run);
    assert(run);
    run->run.mode = GAME_MODES_CLASSIC;
    gc_mon g;
    memset(&g, 0, sizeof g);
    g.b.species = 25; /* Pikachu: Medium Fast, the points of level n are n^3 */

    /* ball and luck */
    {
      menu_mon m = mon(25);
      g.luck = 1;
      summary_fill_run_mon(&m, &g, run);
      CHECK(m.luck == 1, "luck 1 shows %u", (unsigned)m.luck);
      g.pokeball = 3, g.luck = 2, g.fusion_luck = 5;
      summary_fill_run_mon(&m, &g, run);
      CHECK(m.pokeball == 3 && m.luck == 2, "ball %u luck %u (an unfused Pokemon's fusion luck does not count)", (unsigned)m.pokeball, (unsigned)m.luck);
      g.b.fusion_species = 6;
      summary_fill_run_mon(&m, &g, run);
      CHECK(m.luck == 7, "a fused Pokemon's luck is both halves': %u", (unsigned)m.luck);
      g.luck = -3, g.fusion_luck = 1;
      summary_fill_run_mon(&m, &g, run);
      CHECK(m.luck == 0, "luck below 0 shows 0: %u", (unsigned)m.luck);
      g.luck = 127, g.fusion_luck = 127;
      summary_fill_run_mon(&m, &g, run);
      CHECK(m.luck == 254, "the most: %u", (unsigned)m.luck);
      g.luck = 0, g.fusion_luck = 0, g.b.fusion_species = 0, g.pokeball = 0;
    }

    /* exp, next level and the bar, below the cap of wave 1 (10) */
    const struct { int level; double exp; uint32_t next; double ratio; } cases[] = {
        {5, 150, 66, 25.0 / 91},        /* 125 .. 216 */
        {5, 125, 91, 0},                /* the first point of the level */
        {9, 800, 200, 71.0 / 271},      /* 729 .. 1000 */
        {5, 300, 0, 1},                 /* past the next level: the points are 0, the bar is full */
        {5, 100, 116, 0},               /* before the level's own start: its distance to the next, the bar is empty */
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
      menu_mon m = mon(25);
      m.next_lv_exp = 99, m.exp_ratio = 0.5f;
      g.b.level = cases[i].level, g.exp = cases[i].exp;
      run->wave = 1;
      summary_fill_run_mon(&m, &g, run);
      CHECK(m.exp == (uint32_t)cases[i].exp && m.next_lv_exp == cases[i].next && fabs(m.exp_ratio - cases[i].ratio) < 1e-6, "level %d exp %.0f: %u, next %u, ratio %f (wanted %u, %f)", cases[i].level, cases[i].exp, (unsigned)m.exp, (unsigned)m.next_lv_exp, (double)m.exp_ratio, (unsigned)cases[i].next, cases[i].ratio);
    }

    /* the cap: 10 at wave 1 and 10, 16 at wave 11, 38 at wave 50 */
    const struct { int mode, wave, level; double exp; uint32_t next; } caps[] = {
        {GAME_MODES_CLASSIC, 1, 10, 1000, 0},        /* at the cap */
        {GAME_MODES_CLASSIC, 10, 10, 1000, 0},
        {GAME_MODES_CLASSIC, 1, 11, 1500, 0},        /* above it */
        {GAME_MODES_CLASSIC, 11, 10, 1000, 331},     /* wave 11: cap 16 */
        {GAME_MODES_CLASSIC, 11, 16, 4096, 0},
        {GAME_MODES_CLASSIC, 50, 37, 50653, 4219},   /* 54872 - 50653 */
        {GAME_MODES_CLASSIC, 50, 38, 54872, 0},
        {GAME_MODES_CLASSIC, 0, 10, 1000, 0},        /* no wave counts as wave 1 */
        {GAME_MODES_DAILY, 1, 31, 29791, 32768 - 29791}, /* a Daily Run's difficulty curve: wave 1 is difficulty 42, cap 32 */
        {GAME_MODES_DAILY, 1, 32, 32768, 0},
    };
    for (size_t i = 0; i < sizeof caps / sizeof *caps; i++) {
      menu_mon m = mon(25);
      m.next_lv_exp = 99, m.exp_ratio = 0.5f;
      run->run.mode = caps[i].mode, run->wave = caps[i].wave;
      g.b.level = caps[i].level, g.exp = caps[i].exp;
      summary_fill_run_mon(&m, &g, run);
      CHECK(m.next_lv_exp == caps[i].next, "mode %d wave %d level %d: next %u, wanted %u", caps[i].mode, caps[i].wave, caps[i].level, (unsigned)m.next_lv_exp, (unsigned)caps[i].next);
      CHECK(caps[i].next == 0 ? m.exp_ratio == 0 : fabs(m.exp_ratio) < 1e-6, "mode %d wave %d level %d: ratio %f", caps[i].mode, caps[i].wave, caps[i].level, (double)m.exp_ratio);
    }
    run->run.mode = GAME_MODES_CLASSIC, run->wave = 1;

    /* exp past 32 bits and below 0 */
    {
      menu_mon m = mon(25);
      g.b.level = 5, g.exp = 1e10;
      summary_fill_run_mon(&m, &g, run);
      CHECK(m.exp == 4294967295u, "exp 1e10 shows %u", (unsigned)m.exp);
      g.exp = 4294967295.0;
      summary_fill_run_mon(&m, &g, run);
      CHECK(m.exp == 4294967295u, "exp 2^32-1 shows %u", (unsigned)m.exp);
      g.exp = 4294967294.0;
      summary_fill_run_mon(&m, &g, run);
      CHECK(m.exp == 4294967294u, "exp 2^32-2 shows %u", (unsigned)m.exp);
      g.exp = -5;
      summary_fill_run_mon(&m, &g, run);
      CHECK(m.exp == 0 && m.next_lv_exp == 221, "exp -5 shows %u, next %u", (unsigned)m.exp, (unsigned)m.next_lv_exp);
    }

    /* no run: the exp, no cap known so no next level and no bar */
    {
      menu_mon m = mon(25);
      m.next_lv_exp = 99, m.exp_ratio = 0.5f;
      g.b.level = 5, g.exp = 150;
      summary_fill_run_mon(&m, &g, NULL);
      CHECK(m.exp == 150 && m.next_lv_exp == 0 && m.exp_ratio == 0, "no run: %u %u %f", (unsigned)m.exp, (unsigned)m.next_lv_exp, (double)m.exp_ratio);
    }

    /* a species of another growth rate: the same numbers the battle's EXP bar has */
    {
      menu_mon m = mon(4);
      gc_mon c;
      memset(&c, 0, sizeof c);
      c.b.species = 4, c.b.level = 7, c.exp = 400;
      summary_fill_run_mon(&m, &c, run);
      CHECK(m.next_lv_exp == (uint32_t)gc_exp_to_next_level(&c) && m.next_lv_exp > 0 && fabs(m.exp_ratio - gc_exp_level_fraction(&c)) < 1e-6, "Charmander: next %u, ratio %f", (unsigned)m.next_lv_exp, (double)m.exp_ratio);
    }

    /* a NULL Pokemon, and nothing else of the Pokemon changes */
    {
      menu_mon m = mon(25);
      snprintf(m.name, sizeof m.name, "Pika");
      m.level = 9, m.shiny = true, m.friendship = 77, m.candy_count = 4, m.champion = true, m.show_tera = true, m.tera_type = 5;
      menu_mon before = m;
      summary_fill_run_mon(&m, NULL, run);
      CHECK(!memcmp(&m, &before, sizeof m), "a NULL Pokemon changes something");
      g.b.level = 5, g.exp = 150, g.pokeball = 4, g.luck = 1;
      summary_fill_run_mon(&m, &g, run);
      before.pokeball = m.pokeball, before.luck = m.luck, before.exp = m.exp, before.next_lv_exp = m.next_lv_exp, before.exp_ratio = m.exp_ratio;
      CHECK(!memcmp(&m, &before, sizeof m), "something other than the run's part changed");
    }
    free(run);
  }

  free(sys);
  printf("summary starter: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

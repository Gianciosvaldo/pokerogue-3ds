/* challenge_model_test: the challenge screen's model (source/challenge_model.c), button by button, over real game-core (which challenges
 * are played, their maxima). Exit 1 on a failed check. */
#include <stdio.h>
#include <string.h>

#include "challenge_select.h"
#include "pr_enums.h"

static int checks, failures;
#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
  /* the rows are the played challenges that have a maximum above 0: all ten of upstream's allChallenges */
  chm_model m;
  chm_init(&m, NULL);
  const uint32_t played = gc_challenge_played_mask();
  int expect = 0;
  for (int id = 0; id < GC_CHALLENGE_COUNT; id++)
    if ((played >> id) & 1u && gc_challenge_max(id) > 0) expect++;
  CHECK(m.n == expect && m.n >= 1, "a row for each played challenge with values (%d of %d)", m.n, expect);
  CHECK(m.rows[0] == CHALLENGES_FRESH_START || m.n > 1, "Fresh Start is a row");
  CHECK(!chm_any(&m) && !chm_can_start(&m), "nothing is chosen at first: A is an error (None Selected)");
  CHECK(chm_current(&m) == m.rows[0], "the cursor is on the first row");
  CHECK(!strcmp(chm_key(CHALLENGES_FRESH_START), "freshStart") && !strcmp(chm_key(CHALLENGES_MOVESET_RANDOMIZER), "movesetRandomizer") && !strcmp(chm_key(CHALLENGES_ABILITY_RANDOMIZER), "abilityRandomizer") &&
        !strcmp(chm_key(CHALLENGES_LOWER_MAX_STARTER_COST), ""), "locale keys: upstream's ids, none for the two that are not in allChallenges");

  /* Left / Right: one step, no wrap */
  const int fs = CHALLENGES_FRESH_START;
  while (chm_current(&m) != fs) chm_move(&m, 1);
  CHECK(!chm_change(&m, -1) && m.v.value[fs] == 0, "Left at 0 does nothing");
  CHECK(chm_change(&m, 1) && m.v.value[fs] == 1 && chm_any(&m) && chm_can_start(&m), "Right: Fresh Start on, A starts");
  const int max = gc_challenge_max(fs);
  for (int i = 0; i < 5; i++) chm_change(&m, 1);
  CHECK(m.v.value[fs] == max && !chm_change(&m, 1), "Right stops at the maximum (%d)", max);
  CHECK(chm_change(&m, -1) && m.v.value[fs] == max - 1, "Left steps back");

  /* a tap steps and wraps to 0 after the last */
  m.v.value[fs] = (uint8_t)max;
  chm_step(&m);
  CHECK(m.v.value[fs] == 0 && !chm_any(&m), "a tap after the last value is off again");
  chm_step(&m);
  CHECK(m.v.value[fs] == 1, "a tap turns it on");

  /* Up / Down wrap over the rows (from the first row: Fresh Start is no longer it once Mono Type is played) */
  while (m.cursor != 0) chm_move(&m, 1);
  const int first = chm_current(&m);
  for (int i = 0; i < m.n; i++) chm_move(&m, 1);
  CHECK(chm_current(&m) == first, "Down over every row is back where it was");
  chm_move(&m, -1);
  CHECK(chm_current(&m) == m.rows[m.n - 1], "Up from the first row is the last");

  /* the scroll (upstream's scrollCursor, MAX_ROWS_TO_DISPLAY 9): the played list has eleven rows, two more than the window (below); a longer one is made
   * here too (11 rows: the order repeated) to walk the scroll to a deeper end */
  chm_model big;
  memset(&big, 0, sizeof big);
  big.n = 11;
  for (int i = 0; i < big.n; i++) big.rows[i] = m.rows[i % m.n];
  CHECK(chm_visible(&m) == (m.n < CHM_VISIBLE ? m.n : CHM_VISIBLE) && chm_visible(&big) == CHM_VISIBLE, "at most nine rows are shown");
  for (int i = 0; i < 8; i++) chm_move(&big, 1);
  CHECK(big.cursor == 8 && big.scroll == 0, "Down inside the window moves the cursor only");
  chm_move(&big, 1);
  CHECK(big.cursor == 9 && big.scroll == 1, "Down at the window's bottom scrolls one row");
  chm_move(&big, 1);
  CHECK(big.cursor == 10 && big.scroll == 2, "and again, to the end");
  chm_move(&big, 1);
  CHECK(big.cursor == 0 && big.scroll == 0, "Down at the end goes back to the first row, scrolled to the top");
  chm_move(&big, -1);
  CHECK(big.cursor == 10 && big.scroll == 2, "Up at the start goes to the last row, scrolled to the end");
  for (int i = 0; i < 8; i++) chm_move(&big, -1);
  CHECK(big.cursor == 2 && big.scroll == 2, "Up inside the window moves the cursor only");
  chm_move(&big, -1);
  CHECK(big.cursor == 1 && big.scroll == 1, "Up at the window's top scrolls one row back");

  /* the real list: eleven rows (the Ability Randomizer's is the last, the Moveset Randomizer's before it), nine shown, so the window scrolls by two */
  chm_model real;
  chm_init(&real, NULL);
  CHECK(real.n == 11 && chm_visible(&real) == CHM_VISIBLE && real.rows[9] == CHALLENGES_MOVESET_RANDOMIZER && real.rows[10] == CHALLENGES_ABILITY_RANDOMIZER,
        "eleven played rows, the Ability Randomizer's last");
  for (int i = 0; i < 8; i++) chm_move(&real, 1);
  CHECK(real.cursor == 8 && real.scroll == 0, "the ninth row is the window's last");
  chm_move(&real, 1);
  CHECK(real.cursor == 9 && real.scroll == 1 && chm_current(&real) == CHALLENGES_MOVESET_RANDOMIZER, "Down scrolls to the Moveset Randomizer's row");
  chm_move(&real, 1);
  CHECK(real.cursor == 10 && real.scroll == 2 && chm_current(&real) == CHALLENGES_ABILITY_RANDOMIZER, "and to the Ability Randomizer's");
  chm_move(&real, 1);
  CHECK(real.cursor == 0 && real.scroll == 0, "Down at the end goes back to the first row");
  chm_move(&real, -1);
  CHECK(real.cursor == 10 && real.scroll == 2, "Up at the start goes to the Ability Randomizer's row");
  CHECK(chm_change(&real, 1) && real.v.value[CHALLENGES_ABILITY_RANDOMIZER] == 1 && chm_change(&real, 1) && real.v.value[CHALLENGES_ABILITY_RANDOMIZER] == 2
        && chm_change(&real, 1) && real.v.value[CHALLENGES_ABILITY_RANDOMIZER] == 3 && !chm_change(&real, 1) && chm_can_start(&real),
        "the Ability Randomizer's value steps 0, 1, 2, 3 and stops (the maximum is 3)");
  chm_move(&real, -1);
  CHECK(chm_current(&real) == CHALLENGES_MOVESET_RANDOMIZER && chm_change(&real, 1) && real.v.value[CHALLENGES_MOVESET_RANDOMIZER] == 1 && chm_change(&real, 1) &&
        real.v.value[CHALLENGES_MOVESET_RANDOMIZER] == 2 && !chm_change(&real, 1), "the Moveset Randomizer's value steps 0, 1, 2 and stops (the maximum is 2)");
  CHECK(gc_challenge_set_valid(&real.v, NULL), "and the set is valid");

  /* prefilled values: those game-core plays are kept, what it would refuse (above the max, a challenge not played) is reset */
  gc_challenge_set in = {{0}};
  in.value[fs] = 1;
  in.value[CHALLENGES_MOVESET_RANDOMIZER] = 1;
  in.value[CHALLENGES_SINGLE_TYPE] = 200;
  chm_init(&m, &in);
  CHECK(m.v.value[fs] == 1, "a prefilled Fresh Start is kept");
  for (int id = 0; id < GC_CHALLENGE_COUNT; id++)
    if (id != fs && !((played >> id) & 1u)) CHECK(m.v.value[id] == 0, "challenge %d, which is not played, is reset", id);
  in.value[fs] = 9;
  chm_init(&m, &in);
  CHECK(m.v.value[fs] == 0, "a value above the maximum is reset");
  CHECK(gc_challenge_set_valid(&m.v, NULL), "what the model hands out is a valid set");

  printf("%d checks, %d failed\n", checks, failures);
  if (failures) return 1;
  puts("OK");
  return 0;
}

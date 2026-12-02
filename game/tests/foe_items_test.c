/* foe_items_test: which of the enemy side's items the foe item bar shows, and whose icon goes beside them (source/run_foe_items.h). Upstream's
 * ModifierBar lists a held item only while its holder is on the field (isIconVisible), so a rival's benched team does not fill the bar; a token (no
 * holder) always shows. In a double battle each held item also names its holder.
 *
 *   make foe_items_test && build/foe_items_test */
#include <stdio.h>
#include <string.h>

#ifndef FI_HEADER
#define FI_HEADER "../source/run_foe_items.h"
#endif
#include FI_HEADER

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

static gc_run run;
static pr_pokemon foe[6], mine[2];
static gc_item item[8];   /* 0..5: held by foe[i]; 6 and 7: tokens */

static int shown(void) {
  int n = 0;
  for (int i = 0; i < 8; i++) n += rs_foe_item_shown(&run, &item[i]);
  return n;
}
static bool is(int i) { return rs_foe_item_shown(&run, &item[i]); }
static void field(pr_pokemon* a, pr_pokemon* b) {
  run.bt.field[2] = a; run.bt.field[3] = b;
  if (a) a->on_field = true;
  if (b) b->on_field = true;
}

int main(void) {
  memset(&run, 0, sizeof run);
  for (int i = 0; i < 6; i++) { memset(&foe[i], 0, sizeof foe[i]); foe[i].id = 1000 + 7 * i; }
  for (int i = 0; i < 2; i++) { memset(&mine[i], 0, sizeof mine[i]); mine[i].id = 500 + i; mine[i].on_field = true; }
  memset(item, 0, sizeof item);
  for (int i = 0; i < 6; i++) item[i].pokemon_id = foe[i].id;   /* a rival's six, one item each */
  item[6].pokemon_id = item[7].pokemon_id = 0;                  /* tokens */
  run.bt.field[0] = &mine[0]; run.bt.field[1] = &mine[1];

  /* nobody of theirs out yet (between waves): the tokens only */
  CHECK(shown() == 2 && is(6) && is(7), "no foe out: %d shown", shown());

  /* a singles rival: its lead's item and the tokens, not the other five */
  field(&foe[0], NULL);
  CHECK(shown() == 3 && is(0) && is(6) && is(7), "singles: %d shown", shown());
  for (int i = 1; i < 6; i++) CHECK(!is(i), "foe %d is on the bench but its item shows", i);

  /* the next one is sent out: the bar follows it */
  foe[0].on_field = false;
  field(&foe[3], NULL);
  CHECK(shown() == 3 && is(3) && !is(0), "after the switch: %d shown, lead's %d, new one's %d", shown(), is(0), is(3));

  /* doubles: both foes out (either place), the others still benched */
  field(&foe[1], &foe[4]);
  CHECK(shown() == 4 && is(1) && is(4) && is(6) && is(7) && !is(0) && !is(2) && !is(3) && !is(5), "doubles: %d shown", shown());
  field(&foe[5], &foe[2]);
  CHECK(shown() == 4 && is(5) && is(2), "doubles, the other way round: %d shown", shown());

  /* only the right-hand place is filled (the left one fainted and is gone) */
  field(NULL, &foe[1]);
  CHECK(is(1) && !is(5) && !is(2) && shown() == 3, "second place only: %d shown", shown());

  /* a Pokemon still pointed at by the field but withdrawn or fainted off it: not on the field, not on the bar */
  field(&foe[0], &foe[1]);
  foe[1].on_field = false;
  CHECK(is(0) && !is(1) && shown() == 3, "withdrawn foe: its item shows, %d shown", shown());

  /* the player's own Pokemon do not count: an enemy item is never matched against the player's places */
  foe[0].on_field = false; run.bt.field[2] = run.bt.field[3] = NULL;
  item[5].pokemon_id = mine[0].id;
  CHECK(!is(5) && shown() == 2, "an item whose holder is the player's Pokemon: %d shown", shown());
  item[5].pokemon_id = foe[5].id;

  /* the holder is found by its id, not by its place: with items traded between the two out, both still show, and the others still do not */
  field(&foe[2], &foe[4]);
  CHECK(is(2) && is(4) && !is(0) && !is(1) && !is(3) && !is(5), "own ids");
  item[2].pokemon_id = foe[4].id; item[4].pokemon_id = foe[2].id;     /* swapped between the two out: still both out */
  CHECK(is(2) && is(4), "items traded between the two foes out");
  item[3].pokemon_id = 999999;                                        /* a holder that is nowhere */
  CHECK(!is(3), "an item whose holder is nowhere");

  /* whose icon: nobody in a single battle, the holder in a double one, never for a token or a holder that is not out */
  memset(&run.bt.field[2], 0, 2 * sizeof run.bt.field[2]);
  for (int i = 0; i < 6; i++) { foe[i].on_field = false; item[i].pokemon_id = foe[i].id; }   /* the six as they began */
  field(&foe[1], &foe[4]);
  run.bt.double_battle = false;
  for (int i = 0; i < 8; i++) CHECK(!rs_foe_item_mark(&run, &item[i]), "single battle: item %d is marked", i);
  run.bt.double_battle = true;
  CHECK(rs_foe_item_mark(&run, &item[1]) == &foe[1], "the left foe's item names the left foe");
  CHECK(rs_foe_item_mark(&run, &item[4]) == &foe[4], "the right foe's item names the right foe");
  CHECK(!rs_foe_item_mark(&run, &item[6]) && !rs_foe_item_mark(&run, &item[7]), "a token has no holder");
  for (int i = 0; i < 6; i++) if (i != 1 && i != 4) CHECK(!rs_foe_item_mark(&run, &item[i]), "benched foe %d is marked", i);
  foe[4].on_field = false;
  CHECK(!rs_foe_item_mark(&run, &item[4]) && rs_foe_item_mark(&run, &item[1]) == &foe[1], "a foe that left: its mark goes, the other stays");
  foe[4].on_field = true;
  /* two foes with the same two items each: every item names its own holder, not the first one out */
  CHECK(rs_foe_item_mark(&run, &item[1]) != rs_foe_item_mark(&run, &item[4]), "both items name one holder");

  printf("foe_items_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

/* A TurnInitPhase that comes up in the middle of a turn keeps the phases still queued (PhaseManager.turnStart() does not touch the phase tree).
 * It happens whenever shiftPhase pops a DynamicPhaseMarker whose queue is empty: Commander removes its user's MovePhase and leaves the marker,
 * as tryRemovePhase does upstream. In a double battle where Tatsugiri commanded Dondozo, Dondozo fainting and Revenge then knocking out Tatsugiri
 * queued a SwitchPhase for the last Pokemon after the end-of-turn phases; the engine stopped at the TurnInitPhase and the next turn's reset threw
 * the SwitchPhase away, so the lone Pokemon was sent out by game-core without ToggleDoublePositionPhase (the screen never centred it).
 * Here the tree is filled by hand with that shape: [marker with nothing to pop, a message, ...] and pr_run_player_cleanup runs it.
 *   1  the engine stops at a TurnInitPhase with the message still queued: pr_has_pending_phases
 *   2  pr_continue_pending runs the message (its text event is emitted) and stops at the TurnInitPhase that ends the turn
 *   3  nothing is pending after that, and a second pr_continue_pending changes nothing
 *   4  a plain turn end (empty tree) has nothing pending
 * build/pending_phases_test */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "battle_setup.h"
#include "pr/events.h"
#include "pr_data.h"
#include "pr_enums.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static int texts(const bs_battle *b, const char *key) {
  int n = 0;
  for (int i = 0; i < b->eng.n_events; i++)
    if (b->eng.events[i].type == PR_EV_TEXT && b->eng.events[i].msg.key && !strcmp(b->eng.events[i].msg.key, key)) n++;
  return n;
}

static void fresh_engine(bs_battle *b) {
  memset(&b->eng, 0, sizeof b->eng);
  b->eng.n_levels = 1;
  b->eng.current = -1;
  b->bt.engine = &b->eng;
}

int main(void) {
  bs_battle *b = calloc(1, sizeof *b);
  bs_begin(b, BIOME_ID_GRASS, 5, "pending-phases");
  int mv[] = {MOVE_ID_TACKLE};
  bs_add(b, 0, SPECIES_ID_BLAZIKEN, 20, mv, 1);
  bs_add(b, 1, SPECIES_ID_GARCHOMP, 20, mv, 1);

  /* 4 */
  fresh_engine(b);
  pr_run_player_cleanup(&b->bt, &b->eng);
  CHECK(b->eng.stop == PH_TURN_INIT);
  CHECK(!pr_has_pending_phases(&b->eng));

  /* 1..3: [marker for MovePhase (no MovePhase queued), message], then the TurnInitPhase that pr_run_player_cleanup pushes */
  fresh_engine(b);
  int marker = pr_phase_new(&b->eng, PH_MARKER, -1);
  b->eng.pool[marker].marker_of = PH_MOVE;
  pr_phase_push(&b->bt, &b->eng, marker);
  int msg = pr_phase_new(&b->eng, PH_MESSAGE, -1);
  b->eng.pool[msg].msg = pr_msg0("battle:fainted");
  pr_phase_push(&b->bt, &b->eng, msg);
  pr_run_player_cleanup(&b->bt, &b->eng);
  CHECK(b->eng.stop == PH_TURN_INIT);
  CHECK(pr_has_pending_phases(&b->eng));
  CHECK(texts(b, "battle:fainted") == 0);

  pr_continue_pending(&b->bt, &b->eng);
  CHECK(texts(b, "battle:fainted") == 1);
  CHECK(b->eng.stop == PH_TURN_INIT);
  CHECK(!pr_has_pending_phases(&b->eng));
  pr_continue_pending(&b->bt, &b->eng);
  CHECK(!pr_has_pending_phases(&b->eng) && b->eng.stop == PH_TURN_INIT);

  printf(fails ? "pending_phases_test: %d FAILED\n" : "pending_phases_test: OK\n", fails);
  return fails != 0;
}

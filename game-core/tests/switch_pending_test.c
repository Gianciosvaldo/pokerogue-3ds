/* The party prompt after a faint (gc_battle_switch_screen) and a pick that has not run yet. In a double battle where both of the
 * player's Pokemon faint and one reserve is left, the first pick queues a SwitchSummonPhase; the dynamic queue runs the trainer's
 * switch-in and then the second SwitchPhase before it, so the prompt came up again with that reserve still offered, and a second pick
 * of it swapped the fainted Pokemon (now in the reserve's old slot) into the field. A queued summon makes its member unavailable for
 * the next prompt (with none left to offer a modal prompt can be left, as the screen has always allowed). build/runtest 6100 used to
 * report "run 6091 wave 15: summon of a fainted Pokemon" without it. */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "Switch pending line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static void settle(gc_run *r) { gc_event ev; while (gc_run_next_event(r, &ev)) {} }

/* the engine stopped at a modal SwitchPhase for field slot 0 */
static void stop_at_modal_switch(gc_run *r)
{
    memset(&r->eng.stop_phase, 0, sizeof r->eng.stop_phase);
    r->eng.stop = PH_SWITCH;
    r->eng.stop_phase.type = PH_SWITCH;
    r->eng.stop_phase.sw_modal = true;
    r->eng.stop_phase.sw_player = true;
    r->eng.stop_phase.sw_field_index = 0;
}

/* a player SwitchSummonPhase queued for the battle party's slot */
static int queue_summon(gc_run *r, int slot)
{
    int q = pr_phase_new(&r->eng, PH_SWITCH_SUMMON, -1);
    CHECK(q >= 0);
    pr_phase *p = &r->eng.pool[q];
    p->sw_type = SWITCH_TYPE_SWITCH;
    p->sw_field_index = 0;
    p->sw_slot = (int8_t)slot;
    p->sw_do_return = false;
    p->sw_player = true;
    return q;
}

int main(void)
{
    static gc_run run;
    const char *why = NULL;
    gc_run_new(&run, GAME_MODES_CLASSIC, "switch-pending", 779);
    gc_starter s[4] = {{.species = SPECIES_ID_CATERPIE, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                       {.species = SPECIES_ID_WEEDLE, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                       {.species = SPECIES_ID_RATTATA, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                       {.species = SPECIES_ID_PIDGEY, .tera_type = -1, .moves = {MOVE_ID_SPLASH}}};
    for (int i = 0; i < 4; i++) memset(s[i].ivs, 15, sizeof s[i].ivs);
    if (!gc_run_set_starters(&run, s, 4, &why)) fprintf(stderr, "starters refused: %s\n", why ? why : "?");
    CHECK(run.n_party == 4);
    settle(&run);
    CHECK(run.n_party == 4 && run.bt.n_party[0] == 4);

    /* the lead has fainted; the three others are on the bench (slots 1 to 3 of the battle party) */
    run.bt.field[0]->hp = 0;
    stop_at_modal_switch(&run);
    gc_battle_switch_screen(&run);
    CHECK(run.screen.kind == GC_SCREEN_SWITCH);
    int offered = 0;
    for (int i = 0; i < run.n_party; i++) offered += run.screen.pick_ok[i];
    CHECK(offered == 3);                                         /* the bench, never the fainted lead */
    CHECK(!run.screen.can_skip);                                 /* a modal prompt must be answered */

    /* a pick of the party's slot 1 is queued and has not run: that member is not offered again */
    const int q1 = queue_summon(&run, 1);
    gc_battle_switch_screen(&run);
    offered = 0;
    for (int i = 0; i < run.n_party; i++) offered += run.screen.pick_ok[i];
    CHECK(offered == 2);
    for (int i = 0; i < run.n_party; i++) CHECK(!(run.screen.pick_ok[i] && &run.party[i].b == run.bt.party[0][1]));
    CHECK(!run.screen.can_skip);

    /* every bench member queued: nothing is left to pick, and the prompt may be left */
    const int q2 = queue_summon(&run, 2), q3 = queue_summon(&run, 3);
    gc_battle_switch_screen(&run);
    offered = 0;
    for (int i = 0; i < run.n_party; i++) offered += run.screen.pick_ok[i];
    CHECK(offered == 0 && run.screen.can_skip);

    /* an enemy's queued summon (the trainer's next Pokemon) names its own party: it takes nobody from the player's bench */
    run.eng.pool[q2].sw_player = false;
    run.eng.pool[q3].sw_player = false;
    gc_battle_switch_screen(&run);
    offered = 0;
    for (int i = 0; i < run.n_party; i++) offered += run.screen.pick_ok[i];
    CHECK(offered == 2);

    /* a phase that has run is freed: what it left in the pool names nobody */
    run.eng.pool[q2].sw_player = true;
    run.eng.used[q2] = false;
    gc_battle_switch_screen(&run);
    offered = 0;
    for (int i = 0; i < run.n_party; i++) offered += run.screen.pick_ok[i];
    CHECK(offered == 2);

    (void)q1;
    printf("switch pending: %d checks, 0 failed\n", checks);
    return 0;
}

/* The party screen's Swap on Check Team between waves in game-core (upstream PartyUiHandler.swapPartyMembers and isSwappable). Needs no upstream checkout.
 *  - gc_run_swap_party: two slots change places in run->party_order and in the battle's party list; nothing else of the run moves;
 *  - the field: when either member is on it, every Pokemon on it goes back into its ball (one GC_EV_RECALL each, on_field cleared, the battle's field emptied);
 *    two members in the back swap with no event and the field stays;
 *  - refusals change nothing: equal or bad slots, a member on the field that is trapped (Shadow Tag), either side of the swap;
 *  - gc_party_swappable: a member off the field always may, one on it only if it can leave; bad slots may not;
 *  - the save keeps the new order. */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run, back;
static gc_system sys;
static uint8_t buf[GC_SAVE_MAX];
static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "party swap FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static int n_events;
static gc_event events[16];
static void drain(void)
{
    gc_event e;
    n_events = 0;
    while (gc_run_next_event(&run, &e)) if (e.kind == GC_EV_RECALL && n_events < 16) events[n_events++] = e;
}

/* a classic run (seed fixed) with three starters, up to the first command screen: the lead is on the field */
static void new_run(void)
{
    const char *why = NULL;
    gc_system_init_defaults(&sys);
    memset(&run, 0, sizeof run);
    gc_run_new(&run, GAME_MODES_CLASSIC, "partyswap", 11);
    gc_starter st[3];
    memset(st, 0, sizeof st);
    const int species[3] = {SPECIES_ID_BULBASAUR, SPECIES_ID_CHARMANDER, SPECIES_ID_SQUIRTLE};
    for (int i = 0; i < 3; i++) {
        st[i].species = (uint16_t)species[i];
        st[i].tera_type = -1;
        memset(st[i].ivs, 15, 6);
    }
    CHECK(gc_run_set_starters(&run, st, 3, &why));
    run.sys = &sys;
    for (int i = 0; i < 64 && !gc_run_can_save(&run); i++) {
        drain();
        if (gc_run_can_save(&run)) break;
        const gc_screen *s = gc_run_screen(&run);
        gc_choice ch;
        memset(&ch, 0, sizeof ch);
        if (s->kind == GC_SCREEN_COMMAND) break;
        ch.kind = GC_CH_CONFIRM;
        if (!gc_run_choose(&run, &ch, &why)) break;
    }
    CHECK(gc_run_can_save(&run));
    drain();
    CHECK(run.n_party == 3);
    CHECK(run.party[run.party_order[0]].b.on_field);
    CHECK(run.bt.n_party[0] == 3);
}

static void order_is(int a, int b, int c)
{
    CHECK(run.party_order[0] == a && run.party_order[1] == b && run.party_order[2] == c);
    CHECK(run.bt.party[0][0] == &run.party[a].b && run.bt.party[0][1] == &run.party[b].b && run.bt.party[0][2] == &run.party[c].b);
}

int main(void)
{
    /* two members in the back swap: no event, the lead stays on the field */
    new_run();
    const int o0 = run.party_order[0], o1 = run.party_order[1], o2 = run.party_order[2];
    for (int k = 1; k < 3; k++) CHECK(!run.party[run.party_order[k]].b.on_field);
    pr_battle *bt = &run.bt;
    pr_pokemon *lead_before = bt->field[0];
    CHECK(gc_party_swappable(&run, 0) && gc_party_swappable(&run, 1) && gc_party_swappable(&run, 2));
    CHECK(gc_run_swap_party(&run, 1, 2));
    drain();
    CHECK(n_events == 0);
    order_is(o0, o2, o1);
    CHECK(run.party[o0].b.on_field && bt->field[0] == lead_before);   /* the field is as it was */
    CHECK(gc_run_swap_party(&run, 2, 1));   /* and back, in either argument order */
    order_is(o0, o1, o2);

    /* the lead with a member in the back: the lead goes back into its ball */
    CHECK(gc_run_swap_party(&run, 2, 0));
    drain();
    CHECK(n_events == 1 && events[0].a == 0 && events[0].b == o0 && events[0].c == 0);
    CHECK(!run.party[o0].b.on_field && !bt->field[0]);
    order_is(o2, o1, o0);
    /* now nobody is on the field: more swaps change the order alone */
    CHECK(gc_run_swap_party(&run, 0, 1));
    drain();
    CHECK(n_events == 0);
    order_is(o1, o2, o0);

    /* a double battle: both are on the field; swapping the second with a member in the back recalls both, with their field slots */
    new_run();
    {
        const int l0 = run.party_order[0], l1 = run.party_order[1], l2 = run.party_order[2];
        run.party[l1].b.on_field = true;
        run.bt.field[1] = &run.party[l1].b;
        CHECK(gc_run_swap_party(&run, 1, 2));
        drain();
        CHECK(n_events == 2);
        CHECK(events[0].b == l0 && events[0].c == 0 && events[1].b == l1 && events[1].c == 1);
        CHECK(!run.party[l0].b.on_field && !run.party[l1].b.on_field && !run.bt.field[0] && !run.bt.field[1]);
        order_is(l0, l2, l1);
    }
    /* the two on the field swap places: both recalled too */
    new_run();
    {
        const int l0 = run.party_order[0], l1 = run.party_order[1], l2 = run.party_order[2];
        run.party[l1].b.on_field = true;
        run.bt.field[1] = &run.party[l1].b;
        CHECK(gc_run_swap_party(&run, 0, 1));
        drain();
        CHECK(n_events == 2 && !run.party[l0].b.on_field && !run.party[l1].b.on_field);
        order_is(l1, l0, l2);
    }
    /* the party order is not the storage order: the recalls name the storage index of each Pokemon, not its slot */
    new_run();
    {
        CHECK(gc_run_swap_party(&run, 1, 2));   /* order: o0 o2 o1 */
        const int l0 = run.party_order[0], l1 = run.party_order[1], l2 = run.party_order[2];
        CHECK(l1 != 1 && l2 != 2);
        run.party[l1].b.on_field = true;
        run.bt.field[1] = &run.party[l1].b;
        CHECK(gc_run_swap_party(&run, 1, 2));
        drain();
        CHECK(n_events == 2 && events[0].b == l0 && events[1].b == l1 && events[1].c == 1);
        order_is(l0, l2, l1);
    }
    /* the enemy's field slots are not touched */
    new_run();
    {
        run.n_enemy = 1;
        run.bt.field[2] = &run.enemy[0].b;
        CHECK(gc_run_swap_party(&run, 0, 2));
        CHECK(run.bt.field[2] == &run.enemy[0].b);
    }

    /* refusals change nothing */
    new_run();
    {
        const int8_t before[6] = {run.party_order[0], run.party_order[1], run.party_order[2], run.party_order[3], run.party_order[4], run.party_order[5]};
        CHECK(!gc_run_swap_party(&run, 1, 1) && !gc_run_swap_party(&run, 0, 0));
        CHECK(!gc_run_swap_party(&run, -1, 1) && !gc_run_swap_party(&run, 1, -1) && !gc_run_swap_party(&run, 0, 3) && !gc_run_swap_party(&run, 3, 0));
        CHECK(!gc_run_swap_party(&run, 0, 6) && !gc_run_swap_party(&run, 6, 0) && !gc_run_swap_party(NULL, 0, 1));
        CHECK(!gc_party_swappable(&run, -1) && !gc_party_swappable(&run, 3) && !gc_party_swappable(&run, 6) && !gc_party_swappable(NULL, 0));
        CHECK(!memcmp(before, run.party_order, sizeof before) && run.party[run.party_order[0]].b.on_field);
        drain();
        CHECK(n_events == 0);
    }

    /* a member on the field that cannot leave (the foe's Shadow Tag) does not swap, from either side; the others still do */
    new_run();
    {
        run.n_enemy = 1;
        run.enemy[0].b.on_field = true;
        run.enemy[0].b.hp = 50;
        run.enemy[0].b.ability = ABILITY_ID_SHADOW_TAG;
        run.bt.field[2] = &run.enemy[0].b;
        run.bt.party[1][0] = &run.enemy[0].b;
        run.bt.n_party[1] = 1;
        const int l0 = run.party_order[0], l1 = run.party_order[1], l2 = run.party_order[2];
        CHECK(!gc_party_swappable(&run, 0) && gc_party_swappable(&run, 1) && gc_party_swappable(&run, 2));
        CHECK(!gc_run_swap_party(&run, 0, 1) && !gc_run_swap_party(&run, 2, 0));
        order_is(l0, l1, l2);
        CHECK(run.party[l0].b.on_field);
        drain();
        CHECK(n_events == 0);
        CHECK(gc_run_swap_party(&run, 1, 2));
        order_is(l0, l2, l1);
        /* the trap gone, the lead may */
        run.enemy[0].b.on_field = false;
        run.bt.field[2] = NULL;
        CHECK(gc_party_swappable(&run, 0) && gc_run_swap_party(&run, 0, 1));
    }

    /* the save keeps the order */
    new_run();
    {
        const int l0 = run.party_order[0], l1 = run.party_order[1], l2 = run.party_order[2];
        CHECK(gc_run_swap_party(&run, 1, 2));
        const char *why = NULL;
        const size_t n = gc_run_save(&run, buf, GC_SAVE_MAX);
        CHECK(n > 0);
        memset(&back, 0xA5, sizeof back);
        CHECK(gc_run_load(&back, buf, n, &why));
        CHECK(back.party_order[0] == l0 && back.party_order[1] == l2 && back.party_order[2] == l1);
    }

    printf("party_swap_host_test: %u checks, 0 failed\n", checks);
    return 0;
}

/* The Summary's move page between waves in game-core (upstream SummaryUiHandler: a swap of two moves swaps `pokemon.moveset` entries, Forget Move splices
 * one out and is refused with one move left). Needs no upstream checkout.
 *  - gc_run_swap_moves: moves, PP used, PP ups and PP caps travel together; every pair of four moves; bad slots, equal or empty slots change nothing;
 *  - gc_run_forget_move: each of the four moves, the later ones move up with their PP, the last slot is emptied (move 0, PP 0, cap -1), n_moves shrinks;
 *    down to one move, then refused; bad slots change nothing; other party members are never touched;
 *  - the save keeps the new order and the shorter moveset (the save of the changed run loads back the same, and saving again changes nothing). */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run, back;
static gc_system sys;
static uint8_t buf[GC_SAVE_MAX], buf2[GC_SAVE_MAX];
static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "move edit FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static void drain(void)
{
    gc_event e;
    while (gc_run_next_event(&run, &e)) {}
}

/* a classic run (seed fixed) with three starters, up to the first command screen, where a run can be saved */
static void new_run(void)
{
    const char *why = NULL;
    gc_system_init_defaults(&sys);
    memset(&run, 0, sizeof run);
    gc_run_new(&run, GAME_MODES_CLASSIC, "moveedit", 11);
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
}

/* party[1] gets four moves with different PP data: move i is 100 + i, used 10 + i, PP up i % 4, cap 20 + i (or -1 for the second) */
static void set_moves(int idx)
{
    pr_pokemon *p = &run.party[idx].b;
    p->n_moves = 4;
    for (int i = 0; i < 4; i++) {
        p->moves[i] = (uint16_t)(100 + i);
        p->pp_used[i] = (uint8_t)(10 + i);
        p->pp_up[i] = (int8_t)(i % 4);
        p->max_pp_override[i] = i == 1 ? -1 : (int16_t)(20 + i);
    }
}

static void expect(int idx, const int order[4], int n)
{
    const pr_pokemon *p = &run.party[idx].b;
    CHECK(p->n_moves == n);
    for (int i = 0; i < 4; i++) {
        if (i < n) {
            const int o = order[i];
            CHECK(p->moves[i] == 100 + o && p->pp_used[i] == 10 + o && p->pp_up[i] == o % 4 && p->max_pp_override[i] == (o == 1 ? -1 : 20 + o));
        } else {
            CHECK(p->moves[i] == 0 && p->pp_used[i] == 0 && p->pp_up[i] == 0 && p->max_pp_override[i] == -1);
        }
    }
}

static size_t save_into(gc_run *r, uint8_t *to)
{
    const size_t n = gc_run_save(r, to, GC_SAVE_MAX);
    CHECK(n > 0);
    return n;
}

int main(void)
{
    new_run();
    CHECK(run.n_party == 3);
    const int ident[4] = {0, 1, 2, 3};

    /* every pair of the four moves swaps, moves and PP data together, and back again */
    for (int a = 0; a < 4; a++)
        for (int b = 0; b < 4; b++) {
            set_moves(1);
            if (a == b) { CHECK(!gc_run_swap_moves(&run, 1, a, b)); expect(1, ident, 4); continue; }
            CHECK(gc_run_swap_moves(&run, 1, a, b));
            int o[4] = {0, 1, 2, 3};
            o[a] = b; o[b] = a;
            expect(1, o, 4);
            CHECK(gc_run_swap_moves(&run, 1, b, a));
            expect(1, ident, 4);
        }
    /* what cannot be swapped changes nothing: bad slots, moves that are not there */
    set_moves(1);
    CHECK(!gc_run_swap_moves(&run, 1, -1, 2) && !gc_run_swap_moves(&run, 1, 0, 4) && !gc_run_swap_moves(&run, 1, 4, 0) && !gc_run_swap_moves(&run, 1, 2, -1));
    CHECK(!gc_run_swap_moves(&run, -1, 0, 1) && !gc_run_swap_moves(&run, 3, 0, 1) && !gc_run_swap_moves(&run, 6, 0, 1) && !gc_run_swap_moves(NULL, 1, 0, 1));
    expect(1, ident, 4);
    run.party[1].b.n_moves = 3;
    CHECK(!gc_run_swap_moves(&run, 1, 0, 3) && !gc_run_swap_moves(&run, 1, 3, 2) && gc_run_swap_moves(&run, 1, 0, 2));
    run.party[1].b.n_moves = 4;

    /* Forget Move: each of the four, the later moves move up with their PP and the last slot is emptied */
    for (int f = 0; f < 4; f++) {
        set_moves(1);
        CHECK(gc_run_forget_move(&run, 1, f));
        int o[4], k = 0;
        for (int i = 0; i < 4; i++) if (i != f) o[k++] = i;
        expect(1, o, 3);
    }
    /* down to one move, then refused */
    set_moves(1);
    CHECK(gc_run_forget_move(&run, 1, 1));   /* 0 2 3 */
    CHECK(gc_run_forget_move(&run, 1, 0));   /* 2 3 */
    { const int o[4] = {2, 3, 0, 0}; expect(1, o, 2); }
    CHECK(!gc_run_forget_move(&run, 1, 2) && !gc_run_forget_move(&run, 1, -1));
    CHECK(gc_run_forget_move(&run, 1, 1));   /* 2 */
    { const int o[4] = {2, 0, 0, 0}; expect(1, o, 1); }
    CHECK(!gc_run_forget_move(&run, 1, 0) && !gc_run_forget_move(&run, 1, 1));
    { const int o[4] = {2, 0, 0, 0}; expect(1, o, 1); }
    /* a swap needs two moves */
    CHECK(!gc_run_swap_moves(&run, 1, 0, 1));
    /* bad party slots, and a Pokemon with no moves */
    set_moves(1);
    CHECK(!gc_run_forget_move(&run, -1, 0) && !gc_run_forget_move(&run, 3, 0) && !gc_run_forget_move(&run, 6, 0) && !gc_run_forget_move(NULL, 1, 0));
    expect(1, ident, 4);
    run.party[2].b.n_moves = 0;
    CHECK(!gc_run_forget_move(&run, 2, 0));
    /* a slot past the party is refused even when it holds moves (a stale entry of a smaller party) */
    set_moves(3);
    CHECK(run.n_party == 3 && !gc_run_swap_moves(&run, 3, 0, 1) && !gc_run_forget_move(&run, 3, 0));
    CHECK(run.party[3].b.n_moves == 4 && run.party[3].b.moves[0] == 100 && run.party[3].b.moves[1] == 101);

    /* the others are not touched */
    new_run();
    static pr_pokemon before[3];
    for (int i = 0; i < 3; i++) before[i] = run.party[i].b;
    set_moves(1);
    before[1] = run.party[1].b;
    CHECK(gc_run_swap_moves(&run, 1, 0, 3));
    CHECK(gc_run_forget_move(&run, 1, 1));
    for (int i = 0; i < 3; i += 2) CHECK(!memcmp(&before[i], &run.party[i].b, sizeof before[i]));
    CHECK(run.n_party == 3);

    /* the save keeps the order and the shorter moveset */
    new_run();
    set_moves(1);
    CHECK(gc_run_swap_moves(&run, 1, 0, 3) && gc_run_forget_move(&run, 1, 2));   /* 3 1 0 after the swap 3 1 2 0, then the third (2) goes */
    { const int o[4] = {3, 1, 0, 0}; expect(1, o, 3); }
    const char *why = NULL;
    const size_t n = save_into(&run, buf);
    memset(&back, 0xA5, sizeof back);
    CHECK(gc_run_load(&back, buf, n, &why));
    { const pr_pokemon *p = &back.party[1].b; CHECK(p->n_moves == 3 && p->moves[0] == 103 && p->moves[1] == 101 && p->moves[2] == 100 && p->moves[3] == 0);
      CHECK(p->pp_used[0] == 13 && p->pp_used[1] == 11 && p->pp_used[2] == 10 && p->pp_up[0] == 3 && p->pp_up[1] == 1 && p->pp_up[2] == 0);
      CHECK(p->max_pp_override[0] == 23 && p->max_pp_override[1] == -1 && p->max_pp_override[2] == 20); }
    CHECK(save_into(&back, buf2) == n && !memcmp(buf, buf2, n));

    printf("move_edit_host_test: %u checks, 0 failed\n", checks);
    return 0;
}

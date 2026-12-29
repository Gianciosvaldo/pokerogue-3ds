/* Classic (Fusion) (src/gc_fusion_mode.c), this port's own mode: no upstream to compare with, so the rules lorenzo gave are checked by hand on small parties, and whole
 * runs are played with random fusions, unfusions, reversals and PC moves on every reward and PC screen, checking after each choice that no Pokemon or
 * item is lost, doubled or left without its holder, and at each save point that a save comes back byte for byte. */
#include "../src/internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run r, back;
static gc_system sys;
static unsigned checks;
static unsigned char buf[GC_SAVE_MAX], buf2[GC_SAVE_MAX];
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "fusion mode line %d (wave %d): %s\n", __LINE__, r.wave, #x); exit(1); } } while (0)

static void drain(void) { gc_event e; while (gc_run_next_event(&r, &e)) {} }
static const char *why;
static bool pick(int kind, int a, int b, int c)
{
    why = NULL;
    gc_choice ch = {(uint8_t)kind, (int16_t)a, (int16_t)b, (int16_t)c};
    const bool ok = gc_run_choose(&r, &ch, &why);
    drain();
    return ok;
}

static const int SPECIES[6] = {SPECIES_ID_BULBASAUR, SPECIES_ID_CHARMANDER, SPECIES_ID_MAGIKARP, SPECIES_ID_PIKACHU, SPECIES_ID_GASTLY, SPECIES_ID_LARVITAR};
static void start(int n, const char *seed)
{
    gc_system_init_defaults(&sys);
    gc_run_new(&r, GAME_MODES_CLASSIC, seed, 4242);
    gc_starter st[6];
    memset(st, 0, sizeof st);
    for (int i = 0; i < n; i++) {
        st[i].species = (uint16_t)SPECIES[i];
        st[i].tera_type = -1;
        st[i].nature = (uint8_t)(3 + i);
        st[i].passive = i == 1;
        memset(st[i].ivs, 10 + i, 6);
    }
    CHECK(gc_run_set_fusion_mode(&r, &why));
    CHECK(gc_run_set_starters(&r, st, n < 3 ? n : 3, &why));   /* the starter points are Classic's: the others join by hand */
    r.sys = &sys;
    drain();
    for (int i = 3; i < n; i++) { gc_mon_new_player(&r, &r.party[i], &st[i], 5); r.party_order[i] = (int8_t)i; r.bt.party[0][i] = &r.party[i].b; r.bt.n_party[0] = (uint8_t)++r.n_party; }
    CHECK(r.fm.on && r.n_party == n);
    /* four moves each: a fusion with a free place learns the second one's by itself, and keeps them */
    for (int i = 0; i < n; i++) {
        const int mv[4] = {MOVE_ID_TACKLE, MOVE_ID_GROWL, MOVE_ID_EMBER + i, MOVE_ID_REST};
        for (int k = 0; k < 4; k++) gc_mon_set_move(&r.party[i], k, mv[k]);
    }
}
static void wait_on(int phase, int screen)
{
    gc_rqueue *q = &gc_int(&r)->rq;
    gc_rq_reset(q);
    q->current = gc_rp(phase, 0, 0, 0);
    q->waiting = true;
    gc_rq_push(&r, gc_rp(RP_SELECT_MODIFIER, 0, 0, 0));
    memset(&r.screen, 0, sizeof r.screen);
    r.screen.kind = (uint8_t)screen;
    r.screen.n_options = 1;
    r.screen.options[0] = (gc_offer){.key = "POTION", .arg = -1, .target = GC_TARGET_POKEMON};
    r.screen.reroll_cost = 1234;
}
static void no_moves(void) { while (r.screen.kind == GC_SCREEN_LEARN_MOVE) CHECK(pick(GC_CH_FORGET, -1, 0, 0)); }
static int find(uint32_t id) { for (int i = 0; i < r.n_party; i++) if (r.party[i].b.id == id) return i; return -1; }

static bool same_mon(const gc_mon *a, const gc_mon *b)
{
    const pr_pokemon *p = &a->b, *q = &b->b;
    return p->id == q->id && p->species == q->species && p->form == q->form && !p->fusion_species && !q->fusion_species && p->level == q->level
        && !memcmp(p->ivs, q->ivs, 6) && p->nature == q->nature && p->ability == q->ability && p->passive == q->passive && p->passive_flag == q->passive_flag
        && a->ability_index == b->ability_index && p->gender == q->gender && p->shiny == q->shiny && a->variant == b->variant && a->luck == b->luck
        && !memcmp(p->stats, q->stats, sizeof p->stats) && p->n_moves == q->n_moves && !memcmp(p->moves, q->moves, sizeof p->moves)
        && !memcmp(p->pp_up, q->pp_up, 4) && a->exp == b->exp && p->friendship == q->friendship && p->tera_type == q->tera_type
        && a->met_level == b->met_level && a->pokeball == b->pokeball && a->n_used_tms == b->n_used_tms && !strcmp(p->nickname, q->nickname)
        && p->custom_ability == q->custom_ability && p->ability_index == q->ability_index && p->custom_passive == q->custom_passive;
}

static void by_hand(void)
{
    /* outside the mode every choice is refused */
    start(3, "fusion-mode-a");
    wait_on(RP_SELECT_MODIFIER, GC_SCREEN_REWARD);
    r.fm.on = false;
    CHECK(!pick(GC_CH_FUSE, 0, 1, 0) && !pick(GC_CH_REVERSE, 0, 0, 0) && !pick(GC_CH_SPLIT, 0, -1, 0) && r.n_party == 3);
    r.fm.on = true;

    /* fuse, with the reward screen back as it was after the moves; unfuse: both as before */
    r.party[1].b.shiny = true; r.party[1].variant = r.party[1].b.variant = 2; r.party[1].luck = 3; r.party[1].b.friendship = 99;
    strcpy(r.party[1].b.nickname, "Ember"); r.party[1].used_tms[0] = MOVE_ID_PROTECT; r.party[1].n_used_tms = 1;
    static gc_mon a, b;
    a = r.party[0]; b = r.party[1];
    CHECK(b.b.passive_flag && b.b.passive);
    gc_item_add(&r, "LEFTOVERS", -1, b.b.id, 1);
    CHECK(!pick(GC_CH_FUSE, 0, 0, 0));
    CHECK(pick(GC_CH_FUSE, 0, 1, 0)); no_moves();
    CHECK(r.screen.kind == GC_SCREEN_REWARD && r.screen.n_options == 1 && !strcmp(r.screen.options[0].key, "POTION") && r.screen.reroll_cost == 1234);
    CHECK(r.n_party == 2 && r.party[0].b.fusion_species == SPECIES_ID_CHARMANDER);
    CHECK(!pick(GC_CH_FUSE, 0, 1, 0));                       /* a fusion does not fuse again */
    CHECK(!pick(GC_CH_UNFUSE, 0, 0, 0) && r.party[0].b.fusion_species);   /* the reward screen's Unsplice would lose the second one */
    static gc_mon f1, f2;
    CHECK(gc_fusion_split_preview(&r, 0, &f1, &f2) && same_mon(&f1, &a) && same_mon(&f2, &b) && r.n_party == 2);
    CHECK(pick(GC_CH_SPLIT, 0, GC_SPLIT_NOBODY, 0) && r.n_party == 3);
    CHECK(same_mon(&r.party[0], &a) && same_mon(&r.party[2], &b) && r.party[2].used_tms[0] == MOVE_ID_PROTECT);
    CHECK(r.items[0].pokemon_id == a.b.id || r.n_items == 0 || gc_item_stack(&r, "LEFTOVERS") == 1);
    CHECK(!pick(GC_CH_SPLIT, 0, GC_SPLIT_NOBODY, 0));

    /* reverse: the halves change places, twice is nothing, and an unfuse after one gives the same two back */
    CHECK(pick(GC_CH_FUSE, 0, find(b.b.id), 0)); no_moves();
    static gc_mon before, pre;
    before = r.party[0];
    CHECK(gc_fusion_reverse_preview(&r, 0, &pre));
    CHECK(pick(GC_CH_REVERSE, 0, 0, 0));
    pr_pokemon *p = &r.party[0].b;
    CHECK(p->species == SPECIES_ID_CHARMANDER && p->fusion_species == SPECIES_ID_BULBASAUR && p->shiny && r.party[0].variant == 2 && !r.party[0].fusion_shiny);
    CHECK(p->passive_flag && p->passive && pre.b.species == p->species && pre.b.ability == p->ability && !memcmp(pre.b.stats, p->stats, sizeof p->stats));
    CHECK(p->ability == gc_form_ability(SPECIES_ID_BULBASAUR, gc_form(SPECIES_ID_BULBASAUR, 0), a.ability_index) && p->level == before.b.level);
    CHECK(gc_fusion_split_preview(&r, 0, &f1, &f2) && same_mon(&f1, &a) && same_mon(&f2, &b));
    CHECK(pick(GC_CH_REVERSE, 0, 0, 0) && p->species == before.b.species && p->fusion_species == before.b.fusion_species && p->ability == before.b.ability
          && !p->passive_flag && r.party[0].exp == before.exp && !memcmp(p->stats, before.b.stats, sizeof p->stats));
    CHECK(pick(GC_CH_REVERSE, 0, 0, 0));

    /* the share of HP and the status go to both; an evolved half comes back evolved; the levels gained are given, with their moves */
    p->hp = p->stats[STAT_HP] / 2; p->status = STATUS_EFFECT_BURN;
    p->species = SPECIES_ID_CHARMELEON;                     /* the second one leads now: it is the half that evolved */
    p->level += 20; r.party[0].exp = gc_level_total_exp(p->level, gc_species(p->species)->growth_rate); gc_mon_recalc(&r, &r.party[0]);
    const double share = (double)p->hp / p->stats[STAT_HP];
    CHECK(pick(GC_CH_SPLIT, 0, GC_SPLIT_NOBODY, 0));
    CHECK(r.screen.kind == GC_SCREEN_REWARD || r.screen.kind == GC_SCREEN_LEARN_MOVE);
    int offered = 0;
    while (r.screen.kind == GC_SCREEN_LEARN_MOVE) { offered++; CHECK(r.screen.party == 2 && pick(GC_CH_FORGET, -1, 0, 0)); }
    CHECK(offered && r.screen.reroll_cost == 1234);
    CHECK(r.party[0].b.species == SPECIES_ID_BULBASAUR && r.party[0].b.level == a.b.level + 20 && r.party[2].b.species == SPECIES_ID_CHARMELEON
          && r.party[2].b.level == b.b.level + 20 && r.party[2].b.id == b.b.id && !strcmp(r.party[2].b.nickname, "Ember"));
    for (int i = 0; i < 3; i += 2) {
        CHECK(r.party[i].b.status == STATUS_EFFECT_BURN && fabs((double)r.party[i].b.hp / r.party[i].b.stats[STAT_HP] - share) < 0.05);
        const int rate = gc_species(r.party[i].b.species)->growth_rate;
        CHECK(r.party[i].exp >= gc_level_total_exp(r.party[i].b.level, rate) && r.party[i].exp < gc_level_total_exp(r.party[i].b.level + 1, rate));
    }

    /* a second one that was higher than the fusion never goes above the level it had */
    r.party[1].b.level = 60;
    CHECK(pick(GC_CH_FUSE, 0, 1, 0)); no_moves();
    r.party[0].b.level += 3;
    CHECK(gc_fusion_split_preview(&r, 0, &f1, &f2) && f2.b.level == 60);

    /* a fusion met as one: made from what it shows, a Pokemon of its own, and reversing it first changes nothing about that */
    start(2, "fusion-mode-b");
    wait_on(RP_SELECT_MODIFIER, GC_SCREEN_REWARD);
    p = &r.party[1].b;
    p->level = 30; p->fusion_species = SPECIES_ID_GEODUDE; p->fusion_ability_index = 1; p->fusion_gender = 1; p->fusion_gender_known = true;
    gc_mon_recalc(&r, &r.party[1]);
    CHECK(pick(GC_CH_REVERSE, 1, 0, 0) && p->species == SPECIES_ID_GEODUDE && p->gender == 1);
    CHECK(pick(GC_CH_SPLIT, 1, GC_SPLIT_NOBODY, 0) && r.n_party == 3);
    CHECK(p->species == SPECIES_ID_CHARMANDER && !p->fusion_species && r.party[2].b.species == SPECIES_ID_GEODUDE && r.party[2].b.level == 30
          && r.party[2].b.gender == 1 && r.party[2].ability_index == 1 && r.party[2].b.n_moves == 4 && r.party[2].b.id && r.party[2].b.id != p->id);
    for (int i = 0; i < 4; i++) CHECK(r.party[2].b.moves[i]);
}

static void full_party(void)
{
    for (int leave = 0; leave < 2; leave++) for (int who = -2; who < 6; who++) {
        start(6, "fusion-mode-c");
        wait_on(RP_SELECT_MODIFIER, GC_SCREEN_REWARD);
        pr_pokemon *p = &r.party[2].b;
        p->fusion_species = SPECIES_ID_GEODUDE; p->fusion_ability_index = 0;
        gc_item_add(&r, "LEFTOVERS", -1, r.party[4].b.id, 1);
        gc_item_add(&r, "SHELL_BELL", -1, p->id, 1);
        gc_items_to_battle(&r);
        uint32_t id[6];
        for (int i = 0; i < 6; i++) id[i] = r.party[i].b.id;
        const bool ok = pick(GC_CH_SPLIT, 2, who, leave);
        if (who == GC_SPLIT_NOBODY) { CHECK(!ok && r.n_party == 6 && p->fusion_species && !gc_box_count(&r)); continue; }
        CHECK(ok && r.n_party == 6 && gc_box_count(&r) == leave);
        for (int i = 0; i < 6; i++) CHECK(r.party[i].b.id == id[i] ? i != who : i == who && r.party[i].b.species == SPECIES_ID_GEODUDE);
        if (leave) CHECK(r.fm.box[0].species == (who == -2 ? SPECIES_ID_GEODUDE : SPECIES[who]) && (who < 0 || r.fm.box[0].id == id[who]));
        const gc_item *held[4];
        CHECK(gc_item_stack(&r, "LEFTOVERS") == (who != 4) && gc_item_stack(&r, "SHELL_BELL") == (who != 2));
        CHECK(gc_box_held_items(&r, 0, held, 4) == (leave && (who == 4 || who == 2)));
    }
}

static void pc(void)
{
    start(3, "fusion-mode-d");
    wait_on(RP_SELECT_MODIFIER, GC_SCREEN_REWARD);
    CHECK(!pick(GC_CH_PC_DEPOSIT, 1, -1, 0));                /* the PC is not on the reward screen */
    wait_on(RP_PC, GC_SCREEN_PC);
    static gc_mon a, b, out;
    b = r.party[1];
    gc_item_add(&r, "LEFTOVERS", -1, b.b.id, 1);
    gc_items_to_battle(&r);
    r.party[1].b.hp = 1; r.party[1].b.pp_used[0] = 5; r.party[1].b.status = STATUS_EFFECT_POISON;
    CHECK(!pick(GC_CH_PC_DEPOSIT, 3, -1, 0) && !pick(GC_CH_PC_DEPOSIT, 0, 30, 0) && !pick(GC_CH_PC_WITHDRAW, 0, 0, 0));
    CHECK(pick(GC_CH_PC_DEPOSIT, 1, 7, 0) && r.n_party == 2 && gc_box_count(&r) == 1 && !gc_item_stack(&r, "LEFTOVERS"));
    CHECK(!pick(GC_CH_PC_DEPOSIT, 0, 7, 0));
    const gc_item *held[4];
    CHECK(gc_box_held_items(&r, 7, held, 4) == 1 && !strcmp(held[0]->key, "LEFTOVERS"));
    CHECK(gc_box_mon(&r, 7, &out) && same_mon(&out, &b));
    CHECK(pick(GC_CH_PC_MOVE, 7, 2, 0) && !r.fm.box[7].species && r.fm.box[2].id == b.b.id);
    CHECK(pick(GC_CH_PC_WITHDRAW, 2, 0, 0) && r.n_party == 3 && same_mon(&r.party[2], &b) && !r.party[2].b.status && !r.party[2].b.pp_used[0]
          && r.party[2].b.hp == r.party[2].b.stats[STAT_HP] && gc_item_stack(&r, "LEFTOVERS") == 1 && !gc_box_count(&r));
    /* a fusion goes in and out with its second half */
    a = r.party[0];
    CHECK(pick(GC_CH_FUSE, 0, 2, 0)); no_moves();
    CHECK(r.screen.kind == GC_SCREEN_PC);
    CHECK(pick(GC_CH_PC_DEPOSIT, 0, -1, 0) && r.n_party == 1);
    CHECK(!pick(GC_CH_PC_DEPOSIT, 0, -1, 0));                /* the last one stays */
    CHECK(pick(GC_CH_PC_SWAP, 0, 0, 0) && r.n_party == 1 && r.party[0].b.fusion_species == SPECIES_ID_CHARMANDER && r.fm.box[0].species == SPECIES_ID_MAGIKARP);
    CHECK(pick(GC_CH_SPLIT, 0, GC_SPLIT_NOBODY, 0) && r.n_party == 2 && same_mon(&r.party[1], &b) && r.party[0].b.id == a.b.id);
    CHECK(pick(GC_CH_PC_RELEASE, 0, 0, 0) && !gc_box_count(&r) && !pick(GC_CH_PC_RELEASE, 0, 0, 0));
    /* fainted ones do not count as someone who can fight */
    r.party[1].b.hp = 0;
    CHECK(!pick(GC_CH_PC_DEPOSIT, 0, -1, 0) && pick(GC_CH_PC_DEPOSIT, 1, -1, 0));
    CHECK(pick(GC_CH_SKIP, 0, 0, 0) && r.screen.kind != GC_SCREEN_PC);
}

static int halves(void) { int n = 0; for (int i = 0; i < GC_HALF_SLOTS; i++) n += r.fm.half[i].species != 0; return n; }

/* what tools/fusion-mode-guards.py found nobody looking at */
static bool has_tm(const gc_mon *m, int move)
{
    static uint16_t tms[PR_REWARD_MAX_TM_SET];
    const int n = gc_mon_compatible_tms(m, tms, PR_REWARD_MAX_TM_SET);
    for (int i = 0; i < n; i++) if (tms[i] == move) return true;
    return false;
}
static bool has_level_move(const gc_mon *m, int move)
{
    static gc_learn_row rows[768];
    const int n = gc_level_moves(m, 1, true, true, true, rows, 768);
    for (int i = 0; i < n; i++) if (rows[i].move == move) return true;
    return false;
}
static bool moves_are(const gc_mon *m, int a, int b, int c, int d)
{
    const int want[4] = {a, b, c, d};
    int n = 0;
    while (n < 4 && want[n]) n++;
    if (m->b.n_moves != n) return false;
    for (int i = 0; i < n; i++) if (m->b.moves[i] != want[i]) return false;
    return true;
}

/* lorenzo, 2026-12-25: unfused Pokemon must not carry over the other one's moves */
static void own_moves(void)
{
    static gc_mon a, f1, f2;
    start(2, "fusion-mode-m");
    wait_on(RP_SELECT_MODIFIER, GC_SCREEN_REWARD);
    a = r.party[0];
    /* what the case rests on: Bulbasaur cannot learn Flamethrower, and can learn these two */
    CHECK(!has_level_move(&a, MOVE_ID_FLAMETHROWER) && !has_tm(&a, MOVE_ID_FLAMETHROWER));
    CHECK(has_level_move(&a, MOVE_ID_VINE_WHIP) && has_tm(&a, MOVE_ID_PROTECT) && has_tm(&r.party[1], MOVE_ID_FLAMETHROWER));
    r.party[0].b.pp_used[2] = 3; r.party[0].b.pp_up[2] = 1;
    CHECK(pick(GC_CH_FUSE, 0, 1, 0));
    CHECK(r.screen.kind == GC_SCREEN_LEARN_MOVE && r.screen.move == MOVE_ID_FLAMETHROWER && pick(GC_CH_FORGET, 2, 0, 0));
    no_moves();
    CHECK(r.party[0].b.moves[2] == MOVE_ID_FLAMETHROWER);
    /* learned inside the fusion: one of its own level moves and one of its TMs, and a TM only the other one has */
    gc_mon_set_move(&r.party[0], 1, MOVE_ID_VINE_WHIP);
    gc_mon_set_move(&r.party[0], 3, MOVE_ID_PROTECT);
    r.party[0].used_tms[0] = MOVE_ID_FLAMETHROWER; r.party[0].used_tms[1] = MOVE_ID_PROTECT; r.party[0].n_used_tms = 2;

    /* Flamethrower goes, and Ember is back in its place with the PP it had; Vine Whip and Protect are its own */
    CHECK(gc_fusion_split_preview(&r, 0, &f1, &f2));
    CHECK(moves_are(&f1, MOVE_ID_TACKLE, MOVE_ID_VINE_WHIP, MOVE_ID_EMBER, MOVE_ID_PROTECT) && f1.b.pp_used[2] == 3 && f1.b.pp_up[2] == 1);
    CHECK(f1.n_used_tms == 1 && f1.used_tms[0] == MOVE_ID_PROTECT);
    CHECK(moves_are(&f2, MOVE_ID_TACKLE, MOVE_ID_GROWL, MOVE_ID_FLAMETHROWER, MOVE_ID_REST));
    /* a reversal in between changes nothing about it */
    CHECK(pick(GC_CH_REVERSE, 0, 0, 0));
    CHECK(pick(GC_CH_SPLIT, 0, GC_SPLIT_NOBODY, 0) && r.n_party == 2);
    no_moves();
    CHECK(moves_are(&r.party[0], MOVE_ID_TACKLE, MOVE_ID_VINE_WHIP, MOVE_ID_EMBER, MOVE_ID_PROTECT));
    CHECK(moves_are(&r.party[1], MOVE_ID_TACKLE, MOVE_ID_GROWL, MOVE_ID_FLAMETHROWER, MOVE_ID_REST));

    /* two moves and two learned at the fusion: back to two */
    start(2, "fusion-mode-n");
    wait_on(RP_SELECT_MODIFIER, GC_SCREEN_REWARD);
    r.party[0].b.n_moves = 2; r.party[0].b.moves[2] = r.party[0].b.moves[3] = 0;
    CHECK(pick(GC_CH_FUSE, 0, 1, 0)); no_moves();
    CHECK(r.party[0].b.n_moves == 4);
    CHECK(pick(GC_CH_SPLIT, 0, GC_SPLIT_NOBODY, 0)); no_moves();
    CHECK(r.party[0].b.n_moves == 3 && r.party[0].b.moves[0] == MOVE_ID_TACKLE && r.party[0].b.moves[1] == MOVE_ID_GROWL);
    CHECK(r.party[0].b.moves[2] == MOVE_ID_REST);   /* Rest, which Bulbasaur can learn by TM, stays; Flamethrower goes */

    /* no moves on record (a fusion met as one, or an older save): the newest of its own level moves fill the places */
    start(2, "fusion-mode-o");
    wait_on(RP_SELECT_MODIFIER, GC_SCREEN_REWARD);
    CHECK(pick(GC_CH_FUSE, 0, 1, 0)); no_moves();
    for (int i = 0; i < GC_HALF_SLOTS; i++) r.fm.half[i].host_n_moves = 0;
    gc_mon_set_move(&r.party[0], 2, MOVE_ID_FLAMETHROWER);
    CHECK(gc_fusion_split_preview(&r, 0, &f1, &f2));
    CHECK(f1.b.n_moves == 4 && f1.b.moves[0] == MOVE_ID_TACKLE && f1.b.moves[1] == MOVE_ID_GROWL && f1.b.moves[3] == MOVE_ID_REST
          && f1.b.moves[2] != MOVE_ID_FLAMETHROWER && has_level_move(&f1, f1.b.moves[2]));
    for (int i = 0; i < 2; i++) CHECK(f1.b.moves[2] != f1.b.moves[i]);
}

static bool knows(const gc_mon *m, int move)
{
    for (int i = 0; i < m->b.n_moves; i++) if (m->b.moves[i] == move) return true;
    return false;
}
/* a Frogadier at 1 and a Bulbasaur at 0, fused; then what happens to the fusion half inside it: it evolves and the fusion learns Water Shuriken,
 * Greninja's evolution move, in place of the Ember the Bulbasaur had */
static void shuriken_fusion(const char *seed)
{
    start(2, seed);
    wait_on(RP_SELECT_MODIFIER, GC_SCREEN_REWARD);
    pr_pokemon *q = &r.party[1].b;
    q->species = SPECIES_ID_FROGADIER; q->level = 36;
    r.party[1].exp = gc_level_total_exp(36, gc_species(SPECIES_ID_FROGADIER)->growth_rate);
    gc_mon_recalc(&r, &r.party[1]);
    const int mv[4] = {MOVE_ID_WATER_PULSE, MOVE_ID_SMOKESCREEN, MOVE_ID_QUICK_ATTACK, MOVE_ID_LICK};
    for (int k = 0; k < 4; k++) gc_mon_set_move(&r.party[1], k, mv[k]);
    r.party[0].b.level = 36;
    r.party[0].exp = gc_level_total_exp(36, gc_species(r.party[0].b.species)->growth_rate);
    gc_mon_recalc(&r, &r.party[0]);
    CHECK(pick(GC_CH_FUSE, 0, 1, 0)); no_moves();
    r.party[0].b.fusion_species = SPECIES_ID_GRENINJA;
    gc_mon_recalc(&r, &r.party[0]);
    gc_mon_set_move(&r.party[0], 2, MOVE_ID_WATER_SHURIKEN);
}

/* lorenzo, 2026-12-26: "I recently unfused a greninja who had water shuriken unlocked, and the unfused pokemon didn't have it" */
static void half_keeps_its_own(void)
{
    static gc_mon f1, f2;
    /* the second half: what it learned inside the fusion comes with it, the player choosing what it forgets */
    for (int old = 0; old < 2; old++) {
        shuriken_fusion(old ? "fusion-mode-s2" : "fusion-mode-s1");
        if (old) r.fm.half[0].host_n_moves = 0;   /* fused before the first one's moves were kept */
        CHECK(pick(GC_CH_SPLIT, 0, GC_SPLIT_NOBODY, 0) && r.n_party == 2);
        CHECK(r.screen.kind == GC_SCREEN_LEARN_MOVE && r.screen.party == 1 && r.screen.move == MOVE_ID_WATER_SHURIKEN);
        CHECK(pick(GC_CH_FORGET, 0, 0, 0));
        no_moves();
        CHECK(r.party[1].b.species == SPECIES_ID_GRENINJA && moves_are(&r.party[1], MOVE_ID_WATER_SHURIKEN, MOVE_ID_SMOKESCREEN, MOVE_ID_QUICK_ATTACK, MOVE_ID_LICK));
        CHECK(!knows(&r.party[0], MOVE_ID_WATER_SHURIKEN) && knows(&r.party[0], MOVE_ID_TACKLE) && knows(&r.party[0], MOVE_ID_GROWL));
    }
    /* sent to the PC there is nobody to ask: it takes the place of a move the fusion had let go */
    shuriken_fusion("fusion-mode-s3");
    CHECK(pick(GC_CH_SPLIT, 0, GC_SPLIT_SECOND, GC_LEAVE_PC) && r.n_party == 1);
    CHECK(gc_box_mon(&r, 0, &f2) && f2.b.species == SPECIES_ID_GRENINJA && knows(&f2, MOVE_ID_WATER_SHURIKEN) && f2.b.n_moves == 4);

    /* a TM only the second could learn, used inside the fusion: offered to it, and still one of its used ones when it says no */
    shuriken_fusion("fusion-mode-s7");
    CHECK(has_tm(&r.party[0], MOVE_ID_REST));
    gc_mon_set_move(&r.party[0], 3, MOVE_ID_SURF);
    r.party[0].used_tms[0] = MOVE_ID_SURF; r.party[0].n_used_tms = 1;
    CHECK(pick(GC_CH_SPLIT, 0, GC_SPLIT_NOBODY, 0));
    CHECK(r.screen.kind == GC_SCREEN_LEARN_MOVE && r.screen.move == MOVE_ID_WATER_SHURIKEN && pick(GC_CH_FORGET, -1, 0, 0));
    CHECK(r.screen.kind == GC_SCREEN_LEARN_MOVE && r.screen.move == MOVE_ID_SURF && pick(GC_CH_FORGET, -1, 0, 0));
    no_moves();
    CHECK(r.party[1].n_used_tms == 1 && r.party[1].used_tms[0] == MOVE_ID_SURF && !r.party[0].n_used_tms && !knows(&r.party[0], MOVE_ID_SURF)
          && knows(&r.party[0], MOVE_ID_REST));

    /* the first half: a Greninja keeps the Water Shuriken it had, or learned inside, with the moves on record or without them */
    for (int old = 0; old < 2; old++) {
        start(2, "fusion-mode-s4");
        wait_on(RP_SELECT_MODIFIER, GC_SCREEN_REWARD);
        r.party[0].b.species = SPECIES_ID_GRENINJA; r.party[0].b.level = 40;
        gc_mon_recalc(&r, &r.party[0]);
        if (!old) gc_mon_set_move(&r.party[0], 2, MOVE_ID_WATER_SHURIKEN);
        CHECK(pick(GC_CH_FUSE, 0, 1, 0)); no_moves();
        if (old) { r.fm.half[0].host_n_moves = 0; gc_mon_set_move(&r.party[0], 2, MOVE_ID_WATER_SHURIKEN); }
        CHECK(gc_fusion_split_preview(&r, 0, &f1, &f2) && knows(&f1, MOVE_ID_WATER_SHURIKEN) && !knows(&f2, MOVE_ID_WATER_SHURIKEN));
        CHECK(pick(GC_CH_SPLIT, 0, GC_SPLIT_NOBODY, 0)); no_moves();
        CHECK(knows(&r.party[0], MOVE_ID_WATER_SHURIKEN) && !knows(&r.party[1], MOVE_ID_WATER_SHURIKEN));
    }

    /* a fusion caught as one: the half made for it has what the fusion shows of its own */
    start(2, "fusion-mode-s5");
    wait_on(RP_SELECT_MODIFIER, GC_SCREEN_REWARD);
    pr_pokemon *q = &r.party[1].b;
    q->level = 40; q->fusion_species = SPECIES_ID_GRENINJA; q->fusion_ability_index = 0; q->fusion_gender = 0; q->fusion_gender_known = true;
    gc_mon_recalc(&r, &r.party[1]);
    gc_mon_set_move(&r.party[1], 2, MOVE_ID_WATER_SHURIKEN);
    CHECK(pick(GC_CH_SPLIT, 1, GC_SPLIT_NOBODY, 0) && r.n_party == 3); no_moves();
    CHECK(r.party[2].b.species == SPECIES_ID_GRENINJA && knows(&r.party[2], MOVE_ID_WATER_SHURIKEN) && r.party[2].b.n_moves == 4);
    CHECK(!knows(&r.party[1], MOVE_ID_WATER_SHURIKEN));

    /* what the first one had is not handed to the second, though the second could learn it too */
    start(2, "fusion-mode-s6");
    wait_on(RP_SELECT_MODIFIER, GC_SCREEN_REWARD);
    CHECK(has_tm(&r.party[1], MOVE_ID_PROTECT) && has_tm(&r.party[0], MOVE_ID_PROTECT));
    gc_mon_set_move(&r.party[0], 2, MOVE_ID_PROTECT);
    CHECK(pick(GC_CH_FUSE, 0, 1, 0)); no_moves();
    CHECK(pick(GC_CH_SPLIT, 0, GC_SPLIT_NOBODY, 0));
    CHECK(r.screen.kind == GC_SCREEN_REWARD && !knows(&r.party[1], MOVE_ID_PROTECT) && knows(&r.party[0], MOVE_ID_PROTECT));
}

static void own_moves_saved(void)
{
    /* a save keeps the moves to give back; a save from before has none, and loads with nothing dropped */
    start(2, "fusion-mode-p");
    CHECK(gc_run_can_save(&r));
    r.party[0].b.pp_used[2] = 3; r.party[0].b.pp_up[2] = 1;
    gc_fm_keep_half(&r, &r.party[0], &r.party[1]);
    const size_t n = gc_run_save(&r, buf, sizeof buf);
    CHECK(n && gc_run_load(&back, buf, n, &why) && !back.load_dropped && gc_run_save(&back, buf2, sizeof buf2) == n && !memcmp(buf, buf2, n));
    const gc_stored *h = &back.fm.half[0];
    CHECK(h->species && h->host == r.party[0].b.id && h->host_n_moves == 4 && !memcmp(h->host_moves, r.party[0].b.moves, sizeof h->host_moves)
          && h->host_pp_used[2] == 3 && h->host_pp_up[2] == 1 && h->host_max_pp_override[0] == r.party[0].b.max_pp_override[0]);
    r.fm.half[0].host_n_moves = 0;
    const size_t m = gc_run_save(&r, buf, sizeof buf);
    CHECK(m && m < n && gc_run_load(&back, buf, m, &why) && !back.load_dropped && !back.fm.half[0].host_n_moves && back.fm.half[0].species);
}

static void small_print(void)
{
    /* a lower Pokemon fused into a higher one comes back at its own level, a preview or a refusal moves no generator, and no record is left behind */
    static gc_mon f1, f2;
    start(3, "fusion-mode-e");
    wait_on(RP_SELECT_MODIFIER, GC_SCREEN_REWARD);
    r.party[0].b.level = 50;
    r.party[0].exp = gc_level_total_exp(50, gc_species(r.party[0].b.species)->growth_rate);
    gc_mon_recalc(&r, &r.party[0]);
    const int low = r.party[1].b.level;
    CHECK(pick(GC_CH_FUSE, 0, 1, 0)); no_moves();
    CHECK(halves() == 1 && gc_fusion_split_preview(&r, 0, &f1, &f2) && f1.b.level == 50 && f2.b.level == low);
    r.fm.on = false;
    CHECK(!gc_fusion_split_preview(&r, 0, &f1, &f2) && !gc_fusion_reverse_preview(&r, 0, &f1));
    r.fm.on = true;
    CHECK(pick(GC_CH_SPLIT, 0, GC_SPLIT_NOBODY, 0) && !halves());

    start(6, "fusion-mode-f");
    wait_on(RP_SELECT_MODIFIER, GC_SCREEN_REWARD);
    r.party[2].b.fusion_species = SPECIES_ID_GEODUDE;
    const uint32_t rng = gc_int(&r)->stub_rng;
    CHECK(gc_fusion_split_preview(&r, 2, &f1, &f2) && gc_int(&r)->stub_rng == rng);
    CHECK(gc_fusion_reverse_preview(&r, 2, &f1) && gc_int(&r)->stub_rng == rng);
    CHECK(!pick(GC_CH_SPLIT, 2, GC_SPLIT_NOBODY, 0) && gc_int(&r)->stub_rng == rng);

    /* the form and the ability of each half go with it */
    start(2, "fusion-mode-g");
    wait_on(RP_SELECT_MODIFIER, GC_SCREEN_REWARD);
    pr_pokemon *p = &r.party[0].b;
    p->species = SPECIES_ID_ROTOM; p->form = 2; p->fusion_species = SPECIES_ID_GASTRODON; p->fusion_form = 1;
    r.party[0].ability_index = 0; p->ability_index = 0; p->fusion_ability_index = 1;
    p->level = 60;
    gc_mon_recalc(&r, &r.party[0]);
    p->hp = p->stats[STAT_HP] / 3;
    CHECK(pick(GC_CH_REVERSE, 0, 0, 0) && p->species == SPECIES_ID_GASTRODON && p->form == 1 && p->fusion_species == SPECIES_ID_ROTOM && p->fusion_form == 2);
    CHECK(r.party[0].ability_index == 1 && p->ability_index == 1 && p->fusion_ability_index == 0);
    CHECK(fabs((double)p->hp / p->stats[STAT_HP] - 1.0 / 3) < 0.02);   /* and no HP is won by it */

    /* the box: a swap brings the items of the one that comes out, at the maximum HP they give it; a release forgets its second half */
    start(3, "fusion-mode-h");
    wait_on(RP_PC, GC_SCREEN_PC);
    const uint32_t id = r.party[1].b.id;
    gc_item_add(&r, "LEFTOVERS", -1, id, 1);
    gc_item_add(&r, "BASE_STAT_BOOSTER", STAT_HP, id, 5);
    gc_items_to_battle(&r);
    r.party[1].b.level = 50;
    r.party[1].exp = gc_level_total_exp(50, gc_species(r.party[1].b.species)->growth_rate);
    gc_mon_recalc(&r, &r.party[1]);
    const int most = r.party[1].b.stats[STAT_HP];
    for (int swap = 0; swap < 2; swap++) {
        CHECK(pick(GC_CH_PC_DEPOSIT, find(id), 0, 0) && !gc_item_stack(&r, "LEFTOVERS"));
        CHECK(swap ? pick(GC_CH_PC_SWAP, 0, 0, 0) : pick(GC_CH_PC_WITHDRAW, 0, 0, 0));
        const int at = find(id);
        CHECK(at >= 0 && gc_item_stack(&r, "LEFTOVERS") == 1 && r.party[at].b.stats[STAT_HP] == most && r.party[at].b.hp == most);
    }
    const int host = find(id), other = host ? 0 : 1;
    const uint32_t fused = r.party[host].b.id;
    CHECK(pick(GC_CH_FUSE, host, other, 0)); no_moves();
    CHECK(halves() == 1);
    if (r.n_party == 1) CHECK(pick(GC_CH_PC_WITHDRAW, 0, 0, 0));
    CHECK(pick(GC_CH_PC_DEPOSIT, find(fused), 9, 0) && halves() == 1 && pick(GC_CH_PC_RELEASE, 9, 0, 0) && !halves());

    /* only a Classic run can be one */
    gc_run_new(&r, GAME_MODES_ENDLESS, "fusion-mode-i", 4242);
    drain();
    CHECK(!gc_run_set_fusion_mode(&r, &why) && !r.fm.on);
}

/* ---- whole runs ---- */
static uint32_t seed_ = 1;
static int rnd(int n) { seed_ = seed_ * 1103515245u + 12345u; return (int)((seed_ >> 16) % (uint32_t)n); }
static struct { int waves, clears, fuse, split, reverse, pc, pc_ops, wild, wild_f, tr, tr_f, saves, stub[GC_STUB_COUNT_], bosses, bosses_f, maxbox, catch_pc; } T;

static void invariants(void)
{
    if (gc_int(&r)->rq.overflow) { const gc_rqueue *q = &gc_int(&r)->rq; fprintf(stderr, "queue full: phase %d, screen %d, %d levels, first level %d, last %d\n", q->current.type, r.screen.kind, q->n_levels, q->n[0], q->n[q->n_levels - 1]); }
    uint32_t id[40];
    int n = 0;
    CHECK(r.fm.on && r.n_party >= 1 && r.n_party <= 6 && !gc_int(&r)->rq.overflow);
    unsigned seen = 0;
    for (int i = 0; i < r.n_party; i++) { id[n++] = r.party[i].b.id; seen |= 1u << r.party_order[i]; }
    CHECK(seen == (1u << r.n_party) - 1);
    for (int i = 0; i < GC_BOX_SLOTS; i++) if (r.fm.box[i].species) id[n++] = r.fm.box[i].id;
    for (int i = 0; i < n; i++) for (int j = 0; j < i; j++) CHECK(id[i] != id[j]);
    for (int i = 0; i < r.fm.n_items; i++) {
        bool in = false;
        for (int k = 0; k < GC_BOX_SLOTS; k++) in |= r.fm.box[k].species && r.fm.box[k].id == r.fm.items[i].pokemon_id;
        CHECK(in);
    }
}

static void meddle(bool pc_on)
{
    for (int tries = rnd(4); tries > 0; tries--) {
        const int a = rnd(r.n_party), b = rnd(r.n_party);
        const int before = r.n_party + gc_box_count(&r);
        switch (rnd(pc_on ? 8 : 3)) {
        case 0: if (pick(GC_CH_FUSE, a, b, 0)) { T.fuse++; CHECK(r.n_party + gc_box_count(&r) == before - 1); } break;
        case 1: {
            const int who = r.n_party < 6 ? -1 : rnd(7) - 1 < 0 ? -2 : rnd(6), leave = rnd(4) != 0;
            if (pick(GC_CH_SPLIT, a, who, leave)) { T.split++; CHECK(r.n_party + gc_box_count(&r) == before + (who == -1 || leave)); }
            break;
        }
        case 2: T.reverse += pick(GC_CH_REVERSE, a, 0, 0); break;
        case 3: case 4: T.pc_ops += pick(GC_CH_PC_DEPOSIT, a, -1, 0); break;
        case 5: T.pc_ops += pick(GC_CH_PC_WITHDRAW, rnd(6), 0, 0); break;
        case 6: T.pc_ops += pick(GC_CH_PC_SWAP, a, rnd(6), 0); break;
        case 7: T.pc_ops += pick(rnd(4) ? GC_CH_PC_MOVE : GC_CH_PC_RELEASE, rnd(6), rnd(10), 0); break;
        }
        no_moves();
        if (r.screen.kind != (pc_on ? GC_SCREEN_PC : GC_SCREEN_REWARD)) break;
        invariants();
    }
    T.maxbox = gc_box_count(&r) > T.maxbox ? gc_box_count(&r) : T.maxbox;
}

/* ---- the modifiers (the Fusion Modifiers screen) ---- */
static bool art_third(int a, int af, int b, int bf) { (void)af; (void)bf; return (a + b) % 3 == 0; }   /* a stand-in for the picture pack: a third of pairs */
static bool art_none(int a, int af, int b, int bf) { (void)a; (void)af; (void)b; (void)bf; return false; }
static const uint8_t *play_mods;   /* NULL = every modifier off */
static struct { int wild, wild_f, tr, tr_f, shops, fainted; } M;

static bool revive_key(const char *k) { return k && (!strcmp(k, "REVIVE") || !strcmp(k, "MAX_REVIVE") || !strcmp(k, "SACRED_ASH")); }

/* a trainer's party from the same seed, levels and template */
static int trainer_party(const char *seed, const uint8_t *mods, int type, int *levels_out, int *species_out)
{
    static const int LEVELS[6] = {9, 10, 11, 20, 57, 100};
    start(3, seed);
    r.run.mode = GAME_MODES_CLASSIC;
    r.fm.on = true;
    memcpy(r.fm.mods, mods, sizeof r.fm.mods);
    r.wave = 25;
    r.trainer_type = type;
    r.trainer_variant = TRAINER_VARIANT_DEFAULT;
    r.battle_type = BATTLE_TYPE_TRAINER;
    r.double_battle = false;
    r.trainer_name = r.trainer_partner_name = -1;
    const pr_party_template *tpl = gc_party_template_of(&r, type, 0, r.wave);
    CHECK(tpl && tpl->size <= 6);
    CHECK(gc_gen_trainer_party(&r, tpl, type, TRAINER_VARIANT_DEFAULT, LEVELS, tpl->size));
    for (int i = 0; i < r.n_enemy; i++) {
        levels_out[i] = r.enemy[i].b.level;
        species_out[i] = r.enemy[i].b.species;
        CHECK(r.enemy[i].b.n_moves > 0 && r.enemy[i].b.hp == r.enemy[i].b.stats[STAT_HP]);
    }
    return r.n_enemy;
}

static void modifiers(void)
{
    static const uint8_t none[GC_FM_MOD_COUNT] = {0};
    uint8_t mods[GC_FM_MOD_COUNT] = {0};

    /* the retired pair (once the trainer randomizer): never set, and a save that has them goes on without them */
    gc_system_init_defaults(&sys);
    gc_run_new(&r, GAME_MODES_CLASSIC, "fusion-retired", 4242);
    CHECK(gc_run_set_fusion_mode(&r, &why));
    for (int i = GC_FM_RETIRED_1; i <= GC_FM_RETIRED_2; i++) {
        uint8_t one[GC_FM_MOD_COUNT] = {0};
        one[i] = 1;
        CHECK(!gc_fm_mod_max(i) && !gc_run_set_fusion_mods(&r, one, &why) && !r.fm.mods[i]);
    }
    start(3, "fusion-retired");
    r.fm.mods[GC_FM_HARD] = r.fm.mods[GC_FM_RETIRED_1] = 1;
    r.fm.mods[GC_FM_RETIRED_2] = 3;
    const size_t was = gc_run_save(&r, buf, sizeof buf);
    CHECK(was && gc_run_load(&back, buf, was, &why) && back.fm.mods[GC_FM_HARD] && !back.fm.mods[GC_FM_RETIRED_1] && !back.fm.mods[GC_FM_RETIRED_2] && !back.load_dropped);

    /* set on the starter screen of a Classic (Fusion) run only, to 0 or 1 */
    gc_system_init_defaults(&sys);
    gc_run_new(&r, GAME_MODES_CLASSIC, "fusion-mods", 4242);
    mods[GC_FM_FUSE_ALL] = 1;
    CHECK(!gc_run_set_fusion_mods(&r, mods, &why));
    mods[GC_FM_FUSE_ALL] = 0;
    CHECK(gc_run_set_fusion_mode(&r, &why));
    mods[GC_FM_HARD] = 2;
    CHECK(!gc_run_set_fusion_mods(&r, mods, &why) && !r.fm.mods[GC_FM_HARD]);
    mods[GC_FM_HARD] = 1;
    CHECK(gc_run_set_fusion_mods(&r, mods, &why) && r.fm.mods[GC_FM_HARD]);
    start(3, "fusion-mods");
    CHECK(!gc_run_set_fusion_mods(&r, mods, &why) && r.screen.kind == GC_SCREEN_COMMAND);   /* past the starter screen */

    /* a save keeps them (every modifier off writes nothing for them), and a value that is none is refused */
    const size_t n = gc_run_save(&r, buf, sizeof buf);
    CHECK(n && gc_run_load(&back, buf, n, &why) && !memcmp(back.fm.mods, none, sizeof none));
    for (int i = 0; i < GC_FM_MOD_COUNT; i++) r.fm.mods[i] = (uint8_t)gc_fm_mod_max(i);
    const size_t m = gc_run_save(&r, buf2, sizeof buf2);
    CHECK(m > n && gc_run_load(&back, buf2, m, &why) && back.fm.on && !memcmp(back.fm.mods, r.fm.mods, sizeof r.fm.mods));
    r.fm.mods[GC_FM_FUSE_ALL] = 2;
    const size_t bad = gc_run_save(&r, buf2, sizeof buf2);
    CHECK(bad && !gc_run_load(&back, buf2, bad, &why));
    for (int i = 0; i < GC_FM_MOD_COUNT; i++) r.fm.mods[i] = (uint8_t)gc_fm_mod_max(i);
    r.fm.mods[GC_FM_WILD_DEGREE] = 0;
    const size_t no_wild_degree = gc_run_save(&r, buf2, sizeof buf2);
    CHECK(no_wild_degree && !gc_run_load(&back, buf2, no_wild_degree, &why));

    /* Hard: the same trainer's party, the same species, 10% higher rounded up */
    static const int types[4] = {TRAINER_TYPE_ACE_TRAINER, TRAINER_TYPE_BROCK, TRAINER_TYPE_RIVAL, TRAINER_TYPE_YOUNGSTER};
    uint8_t hard[GC_FM_MOD_COUNT] = {0};
    hard[GC_FM_HARD] = 1;
    for (int t = 0; t < 4; t++) {
        int l0[6], s0[6], l1[6], s1[6];
        const int n0 = trainer_party("fusion-mods-hard", none, types[t], l0, s0);
        const int n1 = trainer_party("fusion-mods-hard", hard, types[t], l1, s1);
        CHECK(n0 > 0 && n1 == n0);
        for (int i = 0; i < n0; i++) CHECK(s1[i] == s0[i] && l1[i] == (l0[i] * 11 + 9) / 10);
    }
    CHECK(gc_fm_trainer_level(&r, 100) == 110 && gc_fm_trainer_level(&r, 9) == 10 && gc_fm_trainer_level(&r, 11) == 13);

    /* the CUSTOM modifiers: no pair without a picture; with no picture at all, nothing is fused */
    uint8_t art[GC_FM_MOD_COUNT] = {0};
    art[GC_FM_WILD_CUSTOM] = art[GC_FM_FUSE_ALL] = 1;
    for (int pass = 0; pass < 2; pass++) {
        gc_set_fusion_art(pass ? art_none : art_third);
        for (int i = 0; i < 40; i++) {
            char seed[40];
            snprintf(seed, sizeof seed, "fusion-mods-art-%d", i);
            start(3, seed);
            memcpy(r.fm.mods, art, sizeof r.fm.mods);
            r.wave = 14;
            r.battle_type = BATTLE_TYPE_WILD;
            r.trainer_type = -1;
            CHECK(gc_gen_wild(&r, 20));
            const pr_pokemon *p = &r.enemy[0].b;
            CHECK(pass ? !p->fusion_species : p->fusion_species && art_third(p->species, p->form, p->fusion_species, p->fusion_form));
            CHECK(p->n_moves > 0);
        }
    }
    gc_set_fusion_art(NULL);

    /* No Reviving: the fainted do not go to the PC or into a fusion, and Revival Blessing is off */
    start(3, "fusion-mods-revive");
    r.fm.mods[GC_FM_NO_REVIVING] = 1;
    CHECK(gc_run_no_revive(&r));
    wait_on(RP_SELECT_MODIFIER, GC_SCREEN_REWARD);
    r.party[1].b.hp = 0;
    CHECK(!pick(GC_CH_FUSE, 0, 1, 0) && !pick(GC_CH_FUSE, 1, 0, 0) && r.n_party == 3);
    wait_on(RP_PC, GC_SCREEN_PC);
    CHECK(!pick(GC_CH_PC_DEPOSIT, 1, -1, 0) && r.n_party == 3);
    CHECK(pick(GC_CH_PC_DEPOSIT, 2, 0, 0) && r.n_party == 2);
    CHECK(!pick(GC_CH_PC_SWAP, 1, 0, 0));
    CHECK(pick(GC_CH_PC_WITHDRAW, 0, 0, 0) && r.n_party == 3);
    gc_challenge_to_battle(&r, &r.bt);
    CHECK(r.bt.challenge_flags & (1u << CHALLENGES_HARDCORE));
    r.fm.mods[GC_FM_NO_REVIVING] = 0;
    gc_challenge_to_battle(&r, &r.bt);
    CHECK(!gc_run_no_revive(&r) && !(r.bt.challenge_flags & (1u << CHALLENGES_HARDCORE)));
}

static uint32_t fnv(const char *s)
{
    uint32_t h = 2166136261u;
    while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; }
    return h;
}
static uint32_t crc_of(const uint8_t *p, size_t n)
{
    uint32_t c = 0xffffffffu;
    while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = c >> 1 ^ (0xedb88320u & (0u - (c & 1u))); }
    return c ^ 0xffffffffu;
}
/* the save as an earlier build wrote it: its "fusion_mods" section has the first `keep` fields only (1: before the randomizers, 2: before
 * No PC and No Cost Limit). 0 = not of the expected shape.
 * (header: magic 8, format 2, api 2, body length 4, CRC 4; a section: name hash 4, length 4, then the block) */
static size_t with_fields(const uint8_t *in, size_t n, uint8_t *out, int keep)
{
    static const int SIZE[3] = {GC_FM_RANDOM_WILD, GC_FM_NO_PC - GC_FM_RANDOM_WILD, GC_FM_MOD_COUNT - GC_FM_NO_PC};
    const uint32_t name = fnv("fusion_mods");
    int kept = 0;
    for (int i = 0; i < keep; i++) kept += SIZE[i];
    for (size_t at = 20; at + 8 <= n;) {
        uint32_t h, len;
        memcpy(&h, in + at, 4);
        memcpy(&len, in + at + 4, 4);
        if (h != name) { at += 8 + len; continue; }
        if (len != 2 + 3 * 6 + 2 + GC_FM_MOD_COUNT || in[at + 8] != 3) return 0;
        const uint8_t *d = in + at + 8;
        uint8_t *o = out;
        memcpy(o, in, at + 8);
        o += at + 8;
        *o++ = (uint8_t)keep; *o++ = 0;                  /* the field count */
        memcpy(o, d + 2, 6 * (size_t)keep); o += 6 * keep;
        memcpy(o, d + 2 + 3 * 6, 2); o += 2;             /* one record */
        memcpy(o, d + 2 + 3 * 6 + 2, (size_t)kept); o += kept;
        memcpy(o, d + len, n - (at + 8 + len)); o += n - (at + 8 + len);
        const uint32_t shorter = len - 6u * (uint32_t)(3 - keep) - (uint32_t)(GC_FM_MOD_COUNT - kept), body = (uint32_t)(o - out) - 20;
        memcpy(out + at + 4, &shorter, 4);
        memcpy(out + 12, &body, 4);
        const uint32_t crc = crc_of(out + 20, body);
        memcpy(out + 16, &crc, 4);
        return (size_t)(o - out);
    }
    return 0;
}

/* one wild Pokemon under the modifiers, at a wave */
static const gc_mon *wild_at(const char *seed, const uint8_t *mods, int wave)
{
    start(3, seed);
    memcpy(r.fm.mods, mods, sizeof r.fm.mods);
    r.wave = wave;
    r.battle_type = BATTLE_TYPE_WILD;
    r.trainer_type = -1;
    CHECK(gc_gen_wild(&r, 20));
    return &r.enemy[0];
}

static int bst(int species) { return gc_form(species, 0)->base_total; }
static bool legend(int species) { const pr_species_gen *g = gc_species_gen(species); return g->sub_legendary || g->legendary || g->mythical; }

static void randomizers(void)
{
    static const uint8_t none[GC_FM_MOD_COUNT] = {0};
    uint8_t mods[GC_FM_MOD_COUNT] = {0};

    /* the values: a randomizer that is on needs a degree, one that is off keeps none */
    gc_system_init_defaults(&sys);
    gc_run_new(&r, GAME_MODES_CLASSIC, "fusion-random", 4242);
    CHECK(gc_run_set_fusion_mode(&r, &why));
    mods[GC_FM_RANDOM_WILD] = 1;
    CHECK(!gc_run_set_fusion_mods(&r, mods, &why));
    mods[GC_FM_WILD_DEGREE] = GC_FM_DEGREE_MAX + 1;
    CHECK(!gc_run_set_fusion_mods(&r, mods, &why));
    mods[GC_FM_WILD_DEGREE] = GC_FM_DEGREE_MAX;
    mods[GC_FM_WILD_LEGENDS] = 1;
    CHECK(gc_run_set_fusion_mods(&r, mods, &why) && r.fm.mods[GC_FM_WILD_DEGREE] == GC_FM_DEGREE_MAX && r.fm.mods[GC_FM_WILD_LEGENDS]);
    mods[GC_FM_RANDOM_WILD] = 0;
    CHECK(gc_run_set_fusion_mods(&r, mods, &why) && !memcmp(r.fm.mods, none, sizeof none));

    /* a save from before the randomizers, or before No PC, still loads, with nothing dropped */
    start(3, "fusion-random-save");
    r.fm.mods[GC_FM_HARD] = r.fm.mods[GC_FM_NO_PC] = 1;
    {
        const size_t n = gc_run_save(&r, buf, sizeof buf);
        CHECK(n && gc_run_load(&back, buf, n, &why) && !back.load_dropped && back.fm.mods[GC_FM_HARD] && back.fm.mods[GC_FM_NO_PC]);
        for (int keep = 1; keep <= 2; keep++) {
            const size_t old = with_fields(buf, n, buf2, keep);
            CHECK(old && old < n && gc_run_load(&back, buf2, old, &why) && !back.load_dropped && back.fm.mods[GC_FM_HARD]
                  && !back.fm.mods[GC_FM_RANDOM_WILD] && !back.fm.mods[GC_FM_NO_PC] && !back.fm.mods[GC_FM_NO_COST_LIMIT]);
        }
    }

    /* the pick: a catchable species whose base stat total is near, the same every time, legendary ones only for legendary ones unless allowed */
    static const int from[6] = {SPECIES_ID_BULBASAUR, SPECIES_ID_MAGIKARP, SPECIES_ID_SNORLAX, SPECIES_ID_MEWTWO, SPECIES_ID_ARTICUNO, SPECIES_ID_WOBBUFFET};
    int legends = 0, differ = 0, seeds = 0;
    for (int s = 0; s < 120; s++) {
        char seed[40];
        snprintf(seed, sizeof seed, "fusion-random-pick-%d", s);
        start(3, seed);
        const int degree = 1 + s % 3;
        r.fm.mods[GC_FM_WILD_DEGREE] = (uint8_t)degree;
        for (int i = 0; i < 6; i++) {
            r.fm.mods[GC_FM_WILD_LEGENDS] = 0;
            const int w = gc_fm_random_species(&r, from[i]);
            CHECK(w == gc_fm_random_species(&r, from[i]));
            CHECK(gc_species_gen(w)->catchable);
            CHECK(legend(w) == legend(from[i]));
            if (!legend(from[i])) {   /* every one of these has others within 25 points of it */
                CHECK(abs(bst(w) - bst(from[i])) < 25 * degree);
            }
            r.fm.mods[GC_FM_WILD_LEGENDS] = 1;
            const int any = gc_fm_random_species(&r, from[i]);
            CHECK(legend(from[i]) ? legend(any) : true);
            legends += !legend(from[i]) && legend(any);
            differ += w != from[i];
        }
        seeds += gc_fm_random_species(&r, SPECIES_ID_BULBASAUR) != gc_fm_random_species(&r, SPECIES_ID_IVYSAUR);
    }
    CHECK(differ > 600 && legends > 0 && seeds > 100);
    /* a wider degree reaches further */
    start(3, "fusion-random-wide");
    r.fm.mods[GC_FM_WILD_DEGREE] = GC_FM_DEGREE_MAX;
    int far = 0;
    for (int i = 0; i < 6; i++) far += abs(bst(gc_fm_random_species(&r, from[i])) - bst(from[i])) > 100;
    CHECK(far > 0);

    /* the wild: the species run-core rolls is met as the run's other one, at the same level, ready to fight */
    uint8_t wild[GC_FM_MOD_COUNT] = {0};
    wild[GC_FM_RANDOM_WILD] = 1;
    wild[GC_FM_WILD_DEGREE] = GC_FM_DEGREE_DEFAULT;
    int changed = 0;
    for (int i = 0; i < 60; i++) {
        char seed[40];
        snprintf(seed, sizeof seed, "fusion-random-wild-%d", i);
        const int wave = i % 5 == 0 ? 20 : 14;   /* every fifth a boss wave */
        const gc_mon *m = wild_at(seed, none, wave);
        const int was = m->b.species, level = m->b.level, segments = m->b.boss_segments;
        m = wild_at(seed, wild, wave);
        CHECK(m->b.species == gc_fm_random_species(&r, was));
        CHECK(m->b.level == level && m->b.n_moves > 0);
        CHECK((m->b.boss_segments > 1) == (segments > 1));
        changed += m->b.species != was;
    }
    CHECK(changed > 50);

    /* trainers' teams are never touched by it: the same species at the same levels as without */
    static const int types[5] = {TRAINER_TYPE_ACE_TRAINER, TRAINER_TYPE_BROCK, TRAINER_TYPE_RIVAL, TRAINER_TYPE_YOUNGSTER, TRAINER_TYPE_HIKER};
    for (int t = 0; t < 5; t++) {
        int l0[6], s0[6], l1[6], s1[6];
        const int n0 = trainer_party("fusion-random-team", none, types[t], l0, s0);
        const int n1 = trainer_party("fusion-random-team", wild, types[t], l1, s1);
        CHECK(n0 > 0 && n1 == n0 && !memcmp(s0, s1, sizeof s0[0] * (size_t)n0) && !memcmp(l0, l1, sizeof l0[0] * (size_t)n0));
    }

    /* Trainer Custom Sprites: with no picture at all, no member of a team is fused */
    {
        uint8_t art[GC_FM_MOD_COUNT] = {0};
        art[GC_FM_TRAINER_CUSTOM] = 1;
        int plain = 0, fused = 0;
        for (int i = 0; i < 40; i++) {
            char seed[40];
            int lv[6], sp[6];
            snprintf(seed, sizeof seed, "fusion-random-art-%d", i);
            for (int pass = 0; pass < 2; pass++) {
                gc_set_fusion_art(pass ? art_none : NULL);
                const int n = trainer_party(seed, art, types[i % 5], lv, sp);
                for (int e = 0; e < n; e++) *(pass ? &fused : &plain) += r.enemy[e].b.fusion_species != 0;
            }
        }
        gc_set_fusion_art(NULL);
        CHECK(plain > 5 && !fused);
    }

    /* the pick is the run's own: another seed, another pick */
    int first = 0, others = 0;
    for (int s = 0; s < 20; s++) {
        char seed[40];
        snprintf(seed, sizeof seed, "fusion-random-own-%d", s);
        start(3, seed);
        r.fm.mods[GC_FM_WILD_DEGREE] = GC_FM_DEGREE_DEFAULT;
        const int w = gc_fm_random_species(&r, SPECIES_ID_SNORLAX);
        if (!s) first = w;
        others += w != first;
    }
    CHECK(others > 10);
}

static void play(int k, int last)
{
    char seed[40];
    snprintf(seed, sizeof seed, "fusion-mode-run-%d", k);
    seed_ = 77u + (uint32_t)k;
    start(3, seed);
    if (play_mods) memcpy(r.fm.mods, play_mods, sizeof r.fm.mods);
    static uint32_t down[64];   /* No Reviving: members the test made faint; none may stand up again */
    int n_down = 0;
    int wave = 0;
    for (int step = 0; step < 60000 && !r.finished && r.wave <= last; step++) {
        const gc_screen *s = &r.screen;
        if (r.wave != wave && s->kind == GC_SCREEN_COMMAND) {
            wave = r.wave;
            T.waves++;
            const bool tr = r.battle_type == BATTLE_TYPE_TRAINER;
            for (int i = 0; i < r.n_enemy; i++) {
                const bool f = r.enemy[i].b.fusion_species != 0;
                if (tr) { T.tr++; T.tr_f += f; if (r.trainer_type >= TRAINER_TYPE_RIVAL || (r.trainer_type >= TRAINER_TYPE_BROCK && r.trainer_type < TRAINER_TYPE_RIVAL)) { T.bosses++; T.bosses_f += f; } }
                else if (!r.me_battle) { T.wild++; T.wild_f += f; }
                CHECK(r.enemy[i].b.n_moves > 0);
                if (play_mods) {
                    const pr_pokemon *e = &r.enemy[i].b;
                    if (tr) { M.tr++; M.tr_f += f; }
                    else if (!r.me_battle && r.battle_type == BATTLE_TYPE_WILD) { M.wild++; M.wild_f += f; }
                    if (f && !r.me_battle) CHECK(art_third(e->species, e->form, e->fusion_species, e->fusion_form));
                }
            }
            if (play_mods && n_down < 64 && rnd(3) == 0) {   /* one on the bench faints, while two others stand */
                int up = 0;
                for (int i = 0; i < r.n_party; i++) up += r.party[i].b.hp > 0;
                for (int i = r.n_party - 1; i >= 0 && up > 2; i--) if (r.party[i].b.hp > 0 && !r.party[i].b.on_field) { r.party[i].b.hp = 0; down[n_down++] = r.party[i].b.id; M.fainted++; break; }
            }
            if (wave == 200) CHECK(!r.enemy[0].b.fusion_species);
            if (gc_run_can_save(&r)) {
                const size_t n = gc_run_save(&r, buf, sizeof buf);
                CHECK(n && gc_run_load(&back, buf, n, &why) && !back.load_dropped);
                CHECK(back.fm.on && !memcmp(back.fm.box, r.fm.box, sizeof r.fm.box) && !memcmp(back.fm.half, r.fm.half, sizeof r.fm.half) && back.fm.n_items == r.fm.n_items);
                const size_t m = gc_run_save(&back, buf2, sizeof buf2);
                CHECK(m == n && !memcmp(buf, buf2, n));
                T.saves++;
            }
        }
        bool ok = false;
        switch (s->kind) {
        case GC_SCREEN_COMMAND:
            /* the player is meant to win: the test is about the party, not the fights */
            for (int i = 0; i < r.n_party; i++) if (r.party[i].b.hp > 0 && r.party[i].b.on_field) { r.party[i].b.hp = r.party[i].b.stats[0]; for (int k = 1; k < 6; k++) r.party[i].b.stats[k] = 9999; }
            for (int i = 0; i < r.n_enemy; i++) if (r.enemy[i].b.hp > 1) { r.enemy[i].b.hp = 1; if (r.wave < 200) r.enemy[i].b.boss_segment_index = 0; }
            if (r.battle_type == BATTLE_TYPE_WILD && r.wave < 200 && rnd(4) == 0 && s->can_ball) { r.pokeballs[4] = 5; ok = pick(GC_CH_BALL, POKEBALL_TYPE_MASTER_BALL, 0, 0); }
            for (int t = 0; t < 12 && !ok; t++) ok = pick(GC_CH_FIGHT, rnd(4), -1, 0);
            for (int t = 0; t < 4 && !ok; t++) ok = pick(GC_CH_FIGHT, t, -1, 0);
            break;
        case GC_SCREEN_TARGET: { int t = 2; while (t < 4 && !s->target_ok[t]) t++; if (t == 4) for (t = 0; t < 2 && !s->target_ok[t]; t++) {} ok = pick(GC_CH_TARGET, t, 0, 0); break; }
        case GC_SCREEN_SWITCH:
            if (r.battle_type == BATTLE_TYPE_WILD && r.n_party == 6 && s->can_skip && gc_int(&r)->rq.current.type == RP_CATCH) {
                /* a catch with a full party: into the PC, or a member there in its place, or that one released */
                const int box = gc_box_count(&r), way = rnd(3), a = way ? rnd(6) : GC_PICK_TO_PC;
                const uint32_t caught = r.enemy[s->party].b.id, member = way ? r.party[a].b.id : 0;
                const bool room = box < GC_BOX_SLOTS && !(play_mods && play_mods[GC_FM_NO_PC]);
                const bool refused = way == 1 && gc_run_no_revive(&r) && r.party[a].b.hp <= 0;   /* No Reviving: the fainted stay out of the PC */
                ok = pick(GC_CH_PICK, a, way == 1 ? GC_LEAVE_PC : 0, 0);
                CHECK((!refused || !ok) && (ok == (!refused && (room || way == 2)) || (!ok && r.fm.n_items > GC_BOX_ITEMS - 40)));
                if (ok) {
                    T.catch_pc += way < 2;
                    CHECK(r.n_party == 6 && gc_box_count(&r) == box + (way < 2) && (find(caught) >= 0) == (way != 0) && (!way || find(member) < 0));
                    if (way < 2) { bool in = false; for (int i = 0; i < GC_BOX_SLOTS; i++) in |= r.fm.box[i].species && r.fm.box[i].id == (way ? member : caught); CHECK(in); }
                    break;
                }
            }
            for (int i = 0; i < r.n_party && !ok; i++) if (s->pick_ok[i]) ok = pick(GC_CH_PICK, i, 0, 0);
            if (!ok) ok = pick(GC_CH_PICK, -1, 0, 0);
            break;
        case GC_SCREEN_LEARN_MOVE: ok = pick(GC_CH_FORGET, rnd(5) - 1, 0, 0) || pick(GC_CH_FORGET, -1, 0, 0); break;
        case GC_SCREEN_EVOLVE: ok = pick(GC_CH_EVOLVE, 0, 0, 0); break;
        case GC_SCREEN_REWARD:
            if (play_mods) {
                M.shops += s->n_shop > 0;
                for (int i = 0; i < s->n_shop; i++) CHECK(!revive_key(s->shop[i].key));
                for (int i = 0; i < s->n_options; i++) CHECK(!revive_key(s->options[i].key));
            }
            meddle(false);
            if (r.screen.kind != GC_SCREEN_REWARD) { ok = true; break; }
            /* one of the offers when it can be used on somebody, else on */
            for (int t = 0; t < 6 && !ok; t++) ok = pick(GC_CH_REWARD, rnd(r.screen.n_options + 1), rnd(r.n_party), rnd(4));
            if (!ok) ok = pick(GC_CH_SKIP, 0, 0, 0);
            break;
        case GC_SCREEN_PC: T.pc++; CHECK(r.wave % 10 == 0 || r.wave > 0); for (int t = 0; t < 3 && r.screen.kind == GC_SCREEN_PC; t++) meddle(true); ok = r.screen.kind != GC_SCREEN_PC || pick(GC_CH_SKIP, 0, 0, 0); break;
        case GC_SCREEN_BIOME: ok = pick(GC_CH_BIOME, rnd(s->n_biomes), 0, 0); break;
        case GC_SCREEN_CHECK_SWITCH: ok = pick(GC_CH_CONFIRM, 0, 0, 0); break;
        case GC_SCREEN_MYSTERY:
            for (int t = 0; t < 400 && !ok; t++) ok = pick(GC_CH_MYSTERY, rnd(s->n_options ? s->n_options : 4), rnd(r.n_party), rnd(5));
            break;
        default: break;
        }
        if (!ok) { fprintf(stderr, "fusion mode: run %d wave %d screen %d not answered (%s)\n", k, r.wave, r.screen.kind, why ? why : "?"); exit(1); }
        invariants();
        for (int i = 0; i < n_down; i++) {
            const int at = find(down[i]);
            if (at >= 0) CHECK(r.party[at].b.hp == 0);
        }
    }
    T.clears += r.finished && r.screen.kind == GC_SCREEN_CLEAR;
    for (int i = 0; i < GC_STUB_COUNT_; i++) T.stub[i] += (int)r.stubs[i];
}

/* Classic (Bizarre) (lorenzo 2026-12-28): a Classic run without the fusions has No Reviving, Hard and the wild randomizer, and nothing else */
static void without_fusions(void)
{
    static const uint8_t none[GC_FM_MOD_COUNT] = {0};
    uint8_t mods[GC_FM_MOD_COUNT] = {0};
    gc_system_init_defaults(&sys);
    gc_run_new(&r, GAME_MODES_ENDLESS, "shared-mods", 4242);
    CHECK(!gc_run_set_fusion_mods(&r, mods, &why));
    gc_run_new(&r, GAME_MODES_CLASSIC, "shared-mods", 4242);
    for (int i = 0; i < GC_FM_MOD_COUNT; i++) {
        uint8_t one[GC_FM_MOD_COUNT] = {0};
        one[i] = 1;
        if (i == GC_FM_RANDOM_WILD) one[GC_FM_WILD_DEGREE] = 1;
        const bool shared = i == GC_FM_NO_REVIVING || i == GC_FM_HARD || i == GC_FM_RANDOM_WILD || i == GC_FM_WILD_DEGREE || i == GC_FM_WILD_LEGENDS;
        CHECK(gc_fm_mod_shared(i) == shared && gc_run_set_fusion_mods(&r, one, &why) == shared && !r.fm.on);
        CHECK(gc_run_set_fusion_mods(&r, none, &why));
    }
    mods[GC_FM_NO_REVIVING] = mods[GC_FM_HARD] = mods[GC_FM_RANDOM_WILD] = mods[GC_FM_WILD_LEGENDS] = 1;
    mods[GC_FM_WILD_DEGREE] = GC_FM_DEGREE_DEFAULT;
    CHECK(gc_run_set_fusion_mods(&r, mods, &why) && !r.fm.on && !memcmp(r.fm.mods, mods, sizeof mods));
    CHECK(gc_run_no_revive(&r) && gc_fm_trainer_level(&r, 100) == 110);

    /* the run: its save keeps them, and one with a modifier of Classic (Fusion) but no fusions is refused */
    start(3, "shared-mods-run");
    r.fm.on = false;
    memcpy(r.fm.mods, mods, sizeof r.fm.mods);
    gc_challenge_to_battle(&r, &r.bt);
    CHECK(r.bt.challenge_flags & (1u << CHALLENGES_HARDCORE));
    const size_t n = gc_run_save(&r, buf, sizeof buf);
    CHECK(n && gc_run_load(&back, buf, n, &why) && !back.load_dropped && !back.fm.on && !memcmp(back.fm.mods, mods, sizeof mods));
    for (int i = 0; i < GC_FM_MOD_COUNT; i++) {
        memcpy(r.fm.mods, mods, sizeof r.fm.mods);
        r.fm.mods[i] = 1;
        const size_t m = gc_run_save(&r, buf2, sizeof buf2);
        CHECK(m && gc_run_load(&back, buf2, m, &why) == (gc_fm_mod_shared(i) || i == GC_FM_RETIRED_1 || i == GC_FM_RETIRED_2));
    }

    /* the wild: randomized as in Classic (Fusion), and never fused */
    memcpy(r.fm.mods, none, sizeof r.fm.mods);
    int changed = 0;
    for (int i = 0; i < 60; i++) {
        char seed[40];
        snprintf(seed, sizeof seed, "shared-mods-wild-%d", i);
        start(3, seed);
        r.fm.on = false;
        r.wave = 14;
        r.battle_type = BATTLE_TYPE_WILD;
        r.trainer_type = -1;
        CHECK(gc_gen_wild(&r, 20));
        const int was = r.enemy[0].b.species;
        start(3, seed);
        r.fm.on = false;
        memcpy(r.fm.mods, mods, sizeof r.fm.mods);
        r.wave = 14;
        r.battle_type = BATTLE_TYPE_WILD;
        r.trainer_type = -1;
        CHECK(gc_gen_wild(&r, 20));
        CHECK(r.enemy[0].b.species == gc_fm_random_species(&r, was) && !r.enemy[0].b.fusion_species && r.enemy[0].b.level == 20);
        changed += r.enemy[0].b.species != was;
    }
    CHECK(changed > 50);

    /* Hard and a custom team (a JoJo challenger takes the ordinary party's levels, so it is raised with it) */
    uint8_t hard[GC_FM_MOD_COUNT] = {0};
    hard[GC_FM_HARD] = 1;
    static gc_custom_team team;
    team = (gc_custom_team){.name = "Challenger", .passive = -1, .n = 3};
    for (int i = 0; i < team.n; i++) {
        team.member[i].species = (uint16_t)SPECIES[i];
        team.member[i].moves[0] = MOVE_ID_TACKLE;
    }
    int levels[2][6];
    for (int pass = 0; pass < 2; pass++) {
        int species[6];
        static const int LEVELS[6] = {19, 20, 57, 58, 90, 100};
        start(3, "shared-mods-team");
        r.fm.on = false;
        memcpy(r.fm.mods, pass ? hard : none, sizeof r.fm.mods);
        r.wave = 25;
        r.trainer_type = TRAINER_TYPE_ACE_TRAINER;
        r.trainer_variant = TRAINER_VARIANT_DEFAULT;
        r.battle_type = BATTLE_TYPE_TRAINER;
        r.double_battle = false;
        r.trainer_name = r.trainer_partner_name = -1;
        const pr_party_template *tpl = gc_party_template_of(&r, r.trainer_type, 0, r.wave);
        CHECK(tpl && tpl->size <= 6 && gc_gen_trainer_party(&r, tpl, r.trainer_type, r.trainer_variant, LEVELS, tpl->size));
        CHECK(gc_custom_build_trainer(&r, &team) && r.n_enemy == 3);
        for (int i = 0; i < 3; i++) { levels[pass][i] = r.enemy[i].b.level; species[i] = r.enemy[i].b.species; }
        CHECK(species[0] == SPECIES[0] && species[1] == SPECIES[1] && species[2] == SPECIES[2]);
    }
    for (int i = 0; i < 3; i++) CHECK(levels[1][i] == (levels[0][i] * 11 + 9) / 10);
}

/* No Reviving is Hardcore's flag in battle: Revival Blessing cannot be chosen (HardcoreChallenge.applyPokemonMove) */
static void no_revival_blessing(void)
{
    for (int on = 0; on < 2; on++) for (int only = 0; only < 2; only++) {
        start(3, "no-revival-blessing");
        r.fm.mods[GC_FM_NO_REVIVING] = (uint8_t)on;
        gc_challenge_to_battle(&r, &r.bt);
        for (int i = 0; i < r.n_party; i++)
            for (int k = 0; k < 4; k++)
                if (only || k == 1) gc_mon_set_move(&r.party[i], k, MOVE_ID_REVIVAL_BLESSING);
        gc_battle_command_screen(&r);
        CHECK(r.screen.kind == GC_SCREEN_COMMAND && r.screen.move_ok[1] == !on && r.screen.move_ok[0] == !(on && only));
        CHECK(r.screen.struggle == (on && only));
        if (on) CHECK(!strcmp(r.screen.move_why[1], "battle:moveCannotUseChallenge"));
        if (on && !only) CHECK(!pick(GC_CH_FIGHT, 1, -1, 0) && !strcmp(why, "battle:moveCannotUseChallenge"));
        else CHECK(pick(GC_CH_FIGHT, 1, -1, 0));   /* with nothing else to choose, the press is Struggle */
    }
}

/* No PC and No Cost Limit (lorenzo 2026-12-29: "deactivate the pc, no limit to the starting cost (automatically disabled on hard mode)") */
static void no_pc_no_limit(void)
{
    /* the cost limit: four 3-point starters are past 10. way 0: no modifier; 1: No Cost Limit; 2: chosen with Hard; 3: both bytes on anyway */
    static const uint16_t FOUR[4] = {SPECIES_ID_BULBASAUR, SPECIES_ID_CHARMANDER, SPECIES_ID_SQUIRTLE, SPECIES_ID_CHIKORITA};
    for (int way = 0; way < 4; way++) {
        gc_system_init_defaults(&sys);
        gc_run_new(&r, GAME_MODES_CLASSIC, "no-limit", 4242);
        CHECK(gc_run_set_fusion_mode(&r, &why));
        uint8_t mods[GC_FM_MOD_COUNT] = {0};
        mods[GC_FM_NO_COST_LIMIT] = way == 1 || way == 2;
        mods[GC_FM_HARD] = way == 2;
        CHECK(gc_run_set_fusion_mods(&r, mods, &why));
        CHECK(r.fm.mods[GC_FM_NO_COST_LIMIT] == (way == 1) && r.fm.mods[GC_FM_HARD] == (way == 2));
        if (way == 3) r.fm.mods[GC_FM_NO_COST_LIMIT] = r.fm.mods[GC_FM_HARD] = 1;
        CHECK(gc_run_no_cost_limit(&r) == (way == 1));
        gc_starter st[4];
        memset(st, 0, sizeof st);
        for (int i = 0; i < 4; i++) { st[i].species = FOUR[i]; st[i].tera_type = -1; memset(st[i].ivs, 15, 6); }
        CHECK(gc_run_set_starters(&r, st, 4, &why) == (way == 1));
        if (way == 1) CHECK(r.n_party == 4);
        else CHECK(!strcmp(why, "starterSelectUiHandler:cost") && r.screen.kind == GC_SCREEN_STARTERS);
    }

    /* without the PC: nothing is boxed, whichever way asks; a full party releases or swaps */
    start(6, "no-pc");
    CHECK(gc_run_has_pc(&r) && gc_fm_box_room(&r, 0, 0));
    r.fm.mods[GC_FM_NO_PC] = 1;
    CHECK(!gc_run_has_pc(&r) && !gc_fm_box_room(&r, 0, 0));
    wait_on(RP_SELECT_MODIFIER, GC_SCREEN_REWARD);
    r.party[2].b.fusion_species = SPECIES_ID_GEODUDE; r.party[2].b.fusion_ability_index = 0;
    CHECK(!pick(GC_CH_SPLIT, 2, GC_SPLIT_SECOND, GC_LEAVE_PC) && !pick(GC_CH_SPLIT, 2, 4, GC_LEAVE_PC) && !gc_box_count(&r) && r.party[2].b.fusion_species);
    CHECK(pick(GC_CH_SPLIT, 2, GC_SPLIT_SECOND, GC_LEAVE_RELEASE) && r.n_party == 6 && !gc_box_count(&r) && !r.party[2].b.fusion_species);
    r.fm.on = false;
    r.fm.mods[GC_FM_NO_PC] = 0;
    CHECK(!gc_run_has_pc(&r));   /* a run without the fusions never had one */
}

int main(int argc, char **argv)
{
    const int runs = argc > 1 ? atoi(argv[1]) : 12, last = argc > 2 ? atoi(argv[2]) : 200, from = argc > 3 ? atoi(argv[3]) : 0;   /* runs, last wave, first run */
    by_hand();
    full_party();
    pc();
    small_print();
    own_moves();
    own_moves_saved();
    half_keeps_its_own();
    modifiers();
    randomizers();
    without_fusions();
    no_revival_blessing();
    no_pc_no_limit();
    for (int k = from; k < from + runs; k++) play(k, last);
    printf("runs %d: %d waves, %d clears; %d fused, %d unfused, %d reversed; %d PC screens, %d PC moves, box up to %d, %d catches with a full party to the PC; %d saves back\n", runs, T.waves, T.clears, T.fuse, T.split,
           T.reverse, T.pc, T.pc_ops, T.maxbox, T.catch_pc, T.saves);
    printf("enemies: wild %d of %d fused, trainers' %d of %d (gyms, rivals, Elite Four, teams' heads: %d of %d)\n", T.wild_f, T.wild, T.tr_f, T.tr, T.bosses_f, T.bosses);
    for (int i = 0; i < GC_STUB_COUNT_; i++) if (T.stub[i]) printf("stand-in %s: %d\n", gc_stub_name[i], T.stub[i]);
    if (runs >= 12) CHECK(T.fuse > 100 && T.split > 100 && T.reverse > 100 && T.pc > 50 && T.pc_ops > 50 && T.catch_pc > 20 && T.wild_f * 5 > T.wild && T.wild_f * 10 < T.wild * 3 && T.tr_f * 5 > T.tr && T.tr_f * 10 < T.tr * 3 && T.bosses_f * 5 > T.bosses && T.bosses_f * 10 < T.bosses * 3);
    /* whole runs with every modifier on */
    static const uint8_t all[GC_FM_MOD_COUNT] = {1, 1, 1, 1, 1, 1, GC_FM_DEGREE_DEFAULT, 1};
    const int mod_runs = runs < 4 ? runs : 4;
    memset(&T, 0, sizeof T);
    play_mods = all;
    gc_set_fusion_art(art_third);
    for (int k = from; k < from + mod_runs; k++) play(k, last);
    printf("with the modifiers: %d runs, %d waves; wild %d of %d fused, trainers' %d of %d; %d shops without revives; %d made faint and never up again\n",
           mod_runs, T.waves, M.wild_f, M.wild, M.tr_f, M.tr, M.shops, M.fainted);
    if (runs >= 12) CHECK(M.wild > 100 && M.wild_f * 100 >= M.wild * 99 && M.tr_f > 20 && M.shops > 100 && M.fainted > 8);
    /* the same runs without the PC: no PC screen after any biome, nothing ever boxed */
    static uint8_t boxless[GC_FM_MOD_COUNT];
    memcpy(boxless, all, sizeof boxless);
    boxless[GC_FM_NO_PC] = 1;
    memset(&T, 0, sizeof T);
    play_mods = boxless;
    for (int k = from; k < from + mod_runs; k++) play(k, last);
    printf("without the PC: %d runs, %d waves, %d PC screens, box up to %d\n", mod_runs, T.waves, T.pc, T.maxbox);
    CHECK(!T.pc && !T.pc_ops && !T.maxbox && !T.catch_pc);
    if (runs >= 12) CHECK(T.waves > 100);
    printf("Classic (Fusion): %u checks passed\n", checks);
    return 0;
}

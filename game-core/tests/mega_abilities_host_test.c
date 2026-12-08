/* lorenzo's 2026-12-08 departure from the pin's data: the pin guessed the abilities of Mega Heatran (Flash Fire) and Mega Tatsugiri (Storm Drain).
 * Mega Heatran has Water Compaction (Defense +2 when a Water move hits it) and Mega Tatsugiri has Special Order: Sp. Atk +1 whenever it enters
 * battle and on Mega Evolving, as Intrepid Sword does for Attack (the pin's Intrepid Sword has no once-per-battle limit, so neither has this).
 * The tables are checked form by form, the effects in real runs. */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run;
static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "mega abilities FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static void settle(gc_run *r) { gc_event ev; while (gc_run_next_event(r, &ev)) {} }
static void choose(uint8_t kind, int a)
{
    const char *why = NULL;
    gc_choice c = {kind, (int16_t)a, -1, 0};
    bool ok = gc_run_choose(&run, &c, &why);
    if (!ok) fprintf(stderr, "choice %d/%d refused on screen %d: %s\n", kind, a, run.screen.kind, why ? why : "?");
    CHECK(ok);
    settle(&run);
}

/* the party array's index of a battler: switching reorders the party, so ask each time */
static int idx_of(const pr_pokemon *p)
{
    for (int k = 0; k < run.n_party; k++) if (&run.party[k].b == p) return k;
    CHECK(!"battler not in the party");
    return -1;
}

static const pr_form *form_of(int species, int form)
{
    const pr_species *sp = NULL;
    for (int i = 0; i < PR_SPECIES_COUNT; i++) if (pr_species_table[i].id == species) sp = &pr_species_table[i];
    CHECK(sp && form < sp->nforms);
    return &pr_forms[sp->form0 + form];
}

static void tables(void)
{
    /* Mega Heatran: Water Compaction in every slot; the other form keeps the pin's Flash Fire / Flame Body */
    const pr_form *mega = form_of(SPECIES_ID_HEATRAN, 1);
    CHECK(!strcmp(mega->form_key, "mega"));
    CHECK(mega->ability1 == ABILITY_ID_WATER_COMPACTION && mega->ability2 == ABILITY_ID_WATER_COMPACTION && mega->ability_hidden == ABILITY_ID_WATER_COMPACTION);
    const pr_form *base = form_of(SPECIES_ID_HEATRAN, 0);
    CHECK(base->ability1 == ABILITY_ID_FLASH_FIRE && base->ability_hidden == ABILITY_ID_FLAME_BODY);
    /* the three Mega Tatsugiri: Special Order; the three plain forms are the pin's */
    const char *keys[3] = {"mega-curly", "mega-droopy", "mega-stretchy"};
    for (int i = 0; i < 3; i++) {
        const pr_form *m = form_of(SPECIES_ID_TATSUGIRI, 3 + i);
        CHECK(!strcmp(m->form_key, keys[i]));
        CHECK(m->ability1 == ABILITY_ID_SPECIAL_ORDER && m->ability2 == ABILITY_ID_SPECIAL_ORDER && m->ability_hidden == ABILITY_ID_SPECIAL_ORDER);
        const pr_form *plain = form_of(SPECIES_ID_TATSUGIRI, i);
        CHECK(plain->ability1 != ABILITY_ID_SPECIAL_ORDER && plain->ability_hidden != ABILITY_ID_SPECIAL_ORDER);
    }
    /* the new ability: after the last upstream one, keyed for the locale, and nothing but one PostSummon stat change */
    CHECK(PR_ABILITY_COUNT == ABILITY_ID_SPECIAL_ORDER + 1 && !strcmp(pr_abilities[ABILITY_ID_SPECIAL_ORDER].key, "specialOrder"));
    CHECK(pr_abilities[ABILITY_ID_SPECIAL_ORDER].nattr == 1);
}

/* wave 1 of a fresh run: the bench member (party order 1) is `species` in `form`, and the foe has only `foe_move` */
static pr_pokemon *start(uint16_t species, int form, int foe_move, pr_pokemon **foe_out)
{
    const char *why = NULL;
    gc_run_new(&run, GAME_MODES_CLASSIC, "mega-abilities", 4242);
    gc_starter s[3] = {{.species = SPECIES_ID_BULBASAUR, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                       {.species = SPECIES_ID_SQUIRTLE, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                       {.species = SPECIES_ID_CHARMANDER, .tera_type = -1, .moves = {MOVE_ID_SPLASH}}};
    for (int i = 0; i < 3; i++) memset(s[i].ivs, 15, sizeof s[i].ivs);
    CHECK(gc_run_set_starters(&run, s, 3, &why)); settle(&run);

    gc_mon *m = &run.party[run.party_order[1]];
    gc_starter st = {.species = species, .tera_type = -1, .moves = {MOVE_ID_SPLASH}};
    memset(st.ivs, 15, sizeof st.ivs);
    gc_mon_new_player(&run, m, &st, 50);
    pr_pokemon *p = &m->b;
    p->form = (uint8_t)form;
    p->ability_index = 0; p->custom_ability = -1; p->ability_override = -1;
    pr_refresh_ability(p);
    pr_calculate_stats(&run.bt, p);
    p->hp = p->stats[STAT_HP];
    run.bt.party[0][1] = p;

    gc_mon *foe = &run.enemy[gc_enemy_active_index(&run)];
    pr_pokemon *f = &foe->b;
    f->moves[0] = (uint16_t)foe_move; f->n_moves = 1; f->pp_used[0] = 0;
    f->stats[STAT_HP] = 100000; f->hp = f->stats[STAT_HP];
    f->custom_ability = ABILITY_ID_BALL_FETCH; f->ability_override = -1; pr_refresh_ability(f);
    if (foe_out) *foe_out = f;
    return p;
}

int main(void)
{
    tables();
    pr_pokemon *foe, *p;

    /* Special Order on entering: the bench Mega Tatsugiri comes in and its Sp. Atk is +1, and only that; each entry does it again (no once-per-battle) */
    p = start(SPECIES_ID_TATSUGIRI, 3, MOVE_ID_SPLASH, &foe);
    const pr_pokemon *lead = &run.party[run.party_order[0]].b;
    CHECK(p->ability == ABILITY_ID_SPECIAL_ORDER);
    for (int s = 0; s < 6; s++) CHECK(p->stat_stages[s] == 0);
    choose(GC_CH_POKEMON, idx_of(p));
    CHECK(run.bt.field[0] == p);
    for (int s = 0; s < 6; s++) CHECK(p->stat_stages[s] == (s == STAT_SPATK - 1 ? 1 : 0));
    choose(GC_CH_POKEMON, idx_of(lead));                               /* out: the stages go */
    CHECK(run.bt.field[0] != p && p->stat_stages[STAT_SPATK - 1] == 0);
    choose(GC_CH_POKEMON, idx_of(p));                                  /* in again: +1 again, not +2 and not nothing */
    CHECK(p->stat_stages[STAT_SPATK - 1] == 1 && p->stat_stages[STAT_ATK - 1] == 0);

    /* ... and on Mega Evolving: a plain Tatsugiri on the field (not Special Order yet) becomes Mega and gets it */
    p = start(SPECIES_ID_TATSUGIRI, 0, MOVE_ID_SPLASH, &foe);
    CHECK(p->ability != ABILITY_ID_SPECIAL_ORDER);
    choose(GC_CH_POKEMON, idx_of(p));
    CHECK(run.bt.field[0] == p && p->stat_stages[STAT_SPATK - 1] == 0);
    /* the turn's own Mega step (TurnStart calls pr_mega_evolve with the engine running; the game-core menu has no Mega choice yet, so the
     * pre-turn command is supplied as form_lifecycle_host_test does) */
    p->queued_mega = true;
    run.bt.commands[0] = (struct pr_turn_command){.command = COMMAND_FIGHT, .move = MOVE_ID_SPLASH, .targets = {0}, .n_targets = 1};
    run.bt.commands[2] = (struct pr_turn_command){.command = COMMAND_FIGHT, .move = MOVE_ID_SPLASH, .targets = {2}, .n_targets = 1};
    run.bt.pre_commands[0] = (struct pr_turn_command){.command = COMMAND_MEGA};
    gc_battle_run(&run, -2);
    settle(&run);
    CHECK(p->form >= 3 && p->ability == ABILITY_ID_SPECIAL_ORDER);
    CHECK(p->stat_stages[STAT_SPATK - 1] == 1);

    /* Mega Heatran: Water Compaction, Defense +2 for a Water move that hits; the plain Heatran (Flash Fire) gets nothing */
    for (int mega = 1; mega >= 0; mega--) {
        p = start(SPECIES_ID_HEATRAN, mega, MOVE_ID_WATER_GUN, &foe);
        CHECK(p->ability == (mega ? ABILITY_ID_WATER_COMPACTION : ABILITY_ID_FLASH_FIRE));
        choose(GC_CH_POKEMON, idx_of(p));
        CHECK(run.bt.field[0] == p);
        const int before = p->stat_stages[STAT_DEF - 1];
        choose(GC_CH_FIGHT, 0);
        CHECK(p->stat_stages[STAT_DEF - 1] - before == (mega ? 2 : 0));
    }

    printf("Mega Heatran / Mega Tatsugiri abilities: %u checks passed\n", checks);
    return 0;
}

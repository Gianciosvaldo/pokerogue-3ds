/* PR_DEV_SHELL_SIDE_ARM_CONTACT, a departure from the source pin (lorenzo, 2026-12-08): Shell Side Arm makes contact while it is a physical
 * move, as in the games. The pin marks it partial ("Physical version of the move does not make contact"), so with the flag cleared nothing
 * here changes. A real run each time: the lead uses Shell Side Arm on a Shuckle (equal Defense and Special Defense), so the stronger side of
 * the lead decides the category; what contact changes is read from the rules that ask for it (Rough Skin, Tough Claws, Long Reach). */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run;
static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "shell side arm FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static void settle(gc_run *r) { gc_event ev; while (gc_run_next_event(r, &ev)) {} }

enum { BALL_FETCH_ID = ABILITY_ID_BALL_FETCH };

static void set_ability(pr_pokemon *p, int ability)
{
    p->base_ability = p->custom_ability = (int16_t)ability; p->ability_override = -1;
    pr_refresh_ability(p);
}

/* wave 1 of a fresh run: the lead is `species` with only Shell Side Arm, the foe a Shuckle with `foe_ability` and only `foe_move` */
static pr_pokemon *start_with(uint16_t species, int lead_ability, int foe_ability, int foe_move, unsigned deviations, pr_pokemon **foe_out)
{
    const char *why = NULL;
    gc_run_new(&run, GAME_MODES_CLASSIC, "shell-side-arm", 4242);
    gc_starter s[3] = {{.species = SPECIES_ID_BULBASAUR, .tera_type = -1, .moves = {MOVE_ID_TACKLE}},
                       {.species = SPECIES_ID_SQUIRTLE, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                       {.species = SPECIES_ID_CHARMANDER, .tera_type = -1, .moves = {MOVE_ID_SPLASH}}};
    for (int i = 0; i < 3; i++) memset(s[i].ivs, 15, sizeof s[i].ivs);
    CHECK(gc_run_set_starters(&run, s, 3, &why)); settle(&run);
    CHECK(run.bt.deviations & PR_DEV_SHELL_SIDE_ARM_CONTACT);         /* game-core's real runs have it on */
    run.bt.deviations = deviations;

    gc_mon *m = &run.party[run.party_order[0]];
    gc_starter st = {.species = species, .tera_type = -1, .moves = {MOVE_ID_SHELL_SIDE_ARM}};
    memset(st.ivs, 15, sizeof st.ivs);
    gc_mon_new_player(&run, m, &st, 50);
    pr_pokemon *p = &m->b;
    set_ability(p, lead_ability);
    pr_calculate_stats(&run.bt, p);
    p->hp = p->stats[STAT_HP];
    p->on_field = true; run.bt.field[0] = p; run.bt.party[0][0] = p;

    gc_mon *foe = &run.enemy[gc_enemy_active_index(&run)];
    pr_pokemon *f = &foe->b;
    CHECK(run.bt.field[2] == f);
    f->species = SPECIES_ID_SHUCKLE;
    f->form = 0; f->fusion_species = 0;
    gc_mon_recalc(&run, foe);
    set_ability(f, foe_ability);
    f->moves[0] = (uint16_t)foe_move; f->n_moves = 1; f->pp_used[0] = 0;
    f->stats[STAT_HP] = 100000; f->hp = f->stats[STAT_HP];            /* the foe survives what the lead throws at it */
    if (foe_out) *foe_out = f;
    return p;
}

static pr_pokemon *start(uint16_t species, int lead_ability, int foe_ability, unsigned deviations, pr_pokemon **foe_out)
{
    return start_with(species, lead_ability, foe_ability, MOVE_ID_SPLASH, deviations, foe_out);
}

static bool contact(pr_pokemon *user, pr_pokemon *foe)
{
    return pr_move_does_flag_effect_apply(&run.bt, MOVE_ID_SHELL_SIDE_ARM, MOVE_FLAGS_MAKES_CONTACT, user, foe);
}

/* the power Tough Claws would see: 1.3 x on contact */
static double power(pr_pokemon *user, pr_pokemon *foe) { return pr_calculate_battle_power(&run.bt, user, foe, MOVE_ID_SHELL_SIDE_ARM, true); }

static void fight(void)
{
    const char *why = NULL;
    gc_choice c = {GC_CH_FIGHT, 0, -1, 0};
    CHECK(gc_run_choose(&run, &c, &why));
    settle(&run);
}

int main(void)
{
    pr_pokemon *foe, *lead;

    /* the strong physical side: Machamp (Atk 130 / SpAtk 65) against equal defenses is a physical Shell Side Arm */
    lead = start(SPECIES_ID_MACHAMP, BALL_FETCH_ID, BALL_FETCH_ID, PR_DEV_SHELL_SIDE_ARM_CONTACT, &foe);
    CHECK(pr_apply_variable_move_category(&run.bt, lead, foe, MOVE_ID_SHELL_SIDE_ARM, MOVE_CATEGORY_SPECIAL) == MOVE_CATEGORY_PHYSICAL);
    CHECK(contact(lead, foe));                                         /* physical: contact */
    CHECK(pr_move_makes_contact_vs(&run.bt, MOVE_ID_SHELL_SIDE_ARM, lead, foe));   /* the target-less asks (Unseen Fist) agree */
    CHECK(pr_move_has_contact_flag(&run.bt, MOVE_ID_SHELL_SIDE_ARM, lead, foe));   /* and the hasFlag closures (Tough Claws, Gooey) */
    /* other moves are untouched: Tackle always makes contact, Thunderbolt never */
    CHECK(pr_move_does_flag_effect_apply(&run.bt, MOVE_ID_TACKLE, MOVE_FLAGS_MAKES_CONTACT, lead, foe));
    CHECK(!pr_move_does_flag_effect_apply(&run.bt, MOVE_ID_THUNDERBOLT, MOVE_FLAGS_MAKES_CONTACT, lead, foe));
    CHECK(!pr_move_has_contact_flag(&run.bt, MOVE_ID_THUNDERBOLT, lead, foe));

    /* with the flag cleared it is the pin: no contact even though it is physical */
    run.bt.deviations = 0;
    CHECK(pr_apply_variable_move_category(&run.bt, lead, foe, MOVE_ID_SHELL_SIDE_ARM, MOVE_CATEGORY_SPECIAL) == MOVE_CATEGORY_PHYSICAL);
    CHECK(!contact(lead, foe));
    CHECK(!pr_move_makes_contact_vs(&run.bt, MOVE_ID_SHELL_SIDE_ARM, lead, foe));
    CHECK(!pr_move_has_contact_flag(&run.bt, MOVE_ID_SHELL_SIDE_ARM, lead, foe));

    /* the special side: Alakazam (SpAtk 135 / Atk 50) stays special: no contact */
    lead = start(SPECIES_ID_ALAKAZAM, BALL_FETCH_ID, BALL_FETCH_ID, PR_DEV_SHELL_SIDE_ARM_CONTACT, &foe);
    CHECK(pr_apply_variable_move_category(&run.bt, lead, foe, MOVE_ID_SHELL_SIDE_ARM, MOVE_CATEGORY_SPECIAL) == MOVE_CATEGORY_SPECIAL);
    CHECK(!contact(lead, foe));
    CHECK(!pr_move_makes_contact_vs(&run.bt, MOVE_ID_SHELL_SIDE_ARM, lead, foe));
    CHECK(!pr_move_has_contact_flag(&run.bt, MOVE_ID_SHELL_SIDE_ARM, lead, foe));

    /* a stat stage can change the answer: Alakazam at +6 Atk and -6 SpAtk is a physical one */
    lead->stat_stages[STAT_ATK - 1] = 6; lead->stat_stages[STAT_SPATK - 1] = -6;
    CHECK(pr_apply_variable_move_category(&run.bt, lead, foe, MOVE_ID_SHELL_SIDE_ARM, MOVE_CATEGORY_SPECIAL) == MOVE_CATEGORY_PHYSICAL);
    CHECK(contact(lead, foe));
    lead->stat_stages[STAT_ATK - 1] = 0; lead->stat_stages[STAT_SPATK - 1] = 0;
    CHECK(!contact(lead, foe));

    /* Long Reach still stops it making contact (the ability check comes first) */
    lead = start(SPECIES_ID_MACHAMP, ABILITY_ID_LONG_REACH, BALL_FETCH_ID, PR_DEV_SHELL_SIDE_ARM_CONTACT, &foe);
    CHECK(pr_apply_variable_move_category(&run.bt, lead, foe, MOVE_ID_SHELL_SIDE_ARM, MOVE_CATEGORY_SPECIAL) == MOVE_CATEGORY_PHYSICAL);
    CHECK(!contact(lead, foe));

    /* Tough Claws: x1.3 power while physical, nothing while special, nothing with the flag cleared */
    lead = start(SPECIES_ID_MACHAMP, BALL_FETCH_ID, BALL_FETCH_ID, PR_DEV_SHELL_SIDE_ARM_CONTACT, &foe);
    const double plain = power(lead, foe);
    set_ability(lead, ABILITY_ID_TOUGH_CLAWS);
    CHECK(power(lead, foe) == plain * 1.3);
    run.bt.deviations = 0;
    CHECK(power(lead, foe) == plain);
    lead = start(SPECIES_ID_ALAKAZAM, BALL_FETCH_ID, BALL_FETCH_ID, PR_DEV_SHELL_SIDE_ARM_CONTACT, &foe);
    set_ability(lead, ABILITY_ID_TOUGH_CLAWS);
    CHECK(power(lead, foe) == plain);

    /* an exact tie between the two forecasts is the category's coin flip, and the contact follows the flip that was made; the forecasts' own
     * RNG stays the category's alone (the contact asks never draw) */
    lead = start(SPECIES_ID_MACHAMP, BALL_FETCH_ID, BALL_FETCH_ID, PR_DEV_SHELL_SIDE_ARM_CONTACT, &foe);
    lead->stats[STAT_ATK] = lead->stats[STAT_SPATK] = 100;
    foe->stats[STAT_DEF] = foe->stats[STAT_SPDEF] = 100;
    CHECK(!contact(lead, foe));                                        /* no flip made yet: not a contact */
    int physical = 0, special = 0;
    for (int i = 0; i < 40; i++) {
        const int cat = pr_apply_variable_move_category(&run.bt, lead, foe, MOVE_ID_SHELL_SIDE_ARM, MOVE_CATEGORY_SPECIAL);
        physical += cat == MOVE_CATEGORY_PHYSICAL; special += cat == MOVE_CATEGORY_SPECIAL;
        const pr_rng before = run.bt.battle_rng;
        CHECK(contact(lead, foe) == (cat == MOVE_CATEGORY_PHYSICAL));
        CHECK(pr_move_has_contact_flag(&run.bt, MOVE_ID_SHELL_SIDE_ARM, lead, foe) == (cat == MOVE_CATEGORY_PHYSICAL));
        CHECK(memcmp(&before, &run.bt.battle_rng, sizeof before) == 0);
    }
    CHECK(physical > 0 && special > 0);                                /* both flips happened */
    /* the flip belongs to one user and target: the same stats on another Pokemon have none yet, whatever the last flip was */
    while (pr_apply_variable_move_category(&run.bt, lead, foe, MOVE_ID_SHELL_SIDE_ARM, MOVE_CATEGORY_SPECIAL) != MOVE_CATEGORY_PHYSICAL) {}
    CHECK(contact(lead, foe));
    pr_pokemon twin = *foe;
    CHECK(!contact(lead, &twin));

    /* through a whole turn: Rough Skin hurts a physical Shell Side Arm's user, and only that one */
    for (int dev = 1; dev >= 0; dev--) {
        lead = start(SPECIES_ID_MACHAMP, BALL_FETCH_ID, ABILITY_ID_ROUGH_SKIN, dev ? PR_DEV_SHELL_SIDE_ARM_CONTACT : 0, &foe);
        const int32_t full = lead->hp;
        fight();
        CHECK(foe->hp < foe->stats[STAT_HP]);                          /* it hit */
        CHECK(dev ? lead->hp < full : lead->hp == full);               /* Rough Skin: contact only with the flag */
    }
    lead = start(SPECIES_ID_ALAKAZAM, BALL_FETCH_ID, ABILITY_ID_ROUGH_SKIN, PR_DEV_SHELL_SIDE_ARM_CONTACT, &foe);
    const int32_t full = lead->hp;
    fight();
    CHECK(foe->hp < foe->stats[STAT_HP]);
    CHECK(lead->hp == full);                                           /* a special Shell Side Arm is not touched by Rough Skin */

    /* Gooey is a hasFlag closure on the defending side: a physical hit lowers the user's Speed by one stage, a special one does not */
    for (int dev = 1; dev >= 0; dev--) {
        lead = start(SPECIES_ID_MACHAMP, BALL_FETCH_ID, ABILITY_ID_GOOEY, dev ? PR_DEV_SHELL_SIDE_ARM_CONTACT : 0, &foe);
        fight();
        CHECK(foe->hp < foe->stats[STAT_HP]);
        CHECK(lead->stat_stages[STAT_SPD - 1] == (dev ? -1 : 0));
    }
    lead = start(SPECIES_ID_ALAKAZAM, BALL_FETCH_ID, ABILITY_ID_GOOEY, PR_DEV_SHELL_SIDE_ARM_CONTACT, &foe);
    fight();
    CHECK(foe->hp < foe->stats[STAT_HP]);
    CHECK(lead->stat_stages[STAT_SPD - 1] == 0);

    /* Unseen Fist goes through Protect on contact: a physical Shell Side Arm does, a special one is blocked, and with the flag cleared (the pin)
     * neither gets through. The foe's Protect moves first (priority +4). */
    for (int who = 0; who < 2; who++) {
        for (int dev = 1; dev >= 0; dev--) {
            lead = start_with(who ? SPECIES_ID_ALAKAZAM : SPECIES_ID_MACHAMP, ABILITY_ID_UNSEEN_FIST, BALL_FETCH_ID, MOVE_ID_PROTECT,
                              dev ? PR_DEV_SHELL_SIDE_ARM_CONTACT : 0, &foe);
            fight();
            const bool got_through = foe->hp < foe->stats[STAT_HP];
            CHECK(got_through == (!who && dev));
        }
    }

    printf("Shell Side Arm contact deviation: %u checks passed\n", checks);
    return 0;
}

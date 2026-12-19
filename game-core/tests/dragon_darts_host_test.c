/* PR_DEV_DRAGON_DARTS, a departure from the source pin (lorenzo, 2026-12-18): Dragon Darts aims its two hits as in the games. Aimed at a foe
 * whose partner is on the field too, the first hit goes to the foe and the second to its partner; when either of them cannot be hit (Protect, a
 * miss, an immunity, the air) both hits go to the one that can. Aimed at the user's own partner, or in a single battle, both hits go to the one
 * target. The pin marks it partial ("smart targetting is unimplemented"): both hits at the aimed target whatever its partner is.
 * A real double battle each time (wave 1 of a run whose name gives one): the lead (a Machamp) has only Dragon Darts, its partner and the two foes
 * (Shuckles with a lot of HP) have one move each. The hits are counted from the turn's events (the damage and the move animation of each). */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run;
static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "dragon-darts FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

/* what a turn did, counted from its events: the damage each Pokemon (BattlerIndex) took in hits, and the order the move's animations played at */
static int dmg[4], anims[8], n_anims;
static int variant;                              /* the run's name, so the battle's random numbers */

static void settle(gc_run *r)
{
    gc_event ev;
    while (gc_run_next_event(r, &ev)) {
        if (ev.kind != GC_EV_BATTLE) continue;
        const pr_event *evs = gc_run_battle_event_data(r) + ev.a;
        for (int i = 0; i < ev.b; i++) {
            if (evs[i].type == PR_EV_DAMAGE && evs[i].battler >= 0 && evs[i].battler < 4) dmg[evs[i].battler]++;
            if (evs[i].type == PR_EV_MOVE_ANIM && evs[i].id == MOVE_ID_DRAGON_DARTS && n_anims < 8) anims[n_anims++] = evs[i].target;
        }
    }
}

static void set_ability(pr_pokemon *p, int ability)
{
    p->base_ability = p->custom_ability = (int16_t)ability; p->ability_override = -1;
    pr_refresh_ability(p);
}

static gc_mon *enemy_mon(const pr_pokemon *p)
{
    for (int k = 0; k < run.n_enemy; k++) if (&run.enemy[k].b == p) return &run.enemy[k];
    return NULL;
}

/* turn a foe into a Shuckle (or `species`) with one move and a lot of HP */
static void make_foe(int slot, int species, int move)
{
    pr_pokemon *f = run.bt.field[slot];
    gc_mon *m = enemy_mon(f);
    CHECK(f && m);
    f->species = (uint16_t)species;
    f->form = 0; f->fusion_species = 0;
    gc_mon_recalc(&run, m);
    set_ability(f, ABILITY_ID_BALL_FETCH);
    f->moves[0] = (uint16_t)move; f->n_moves = 1; f->pp_used[0] = 0;
    f->stats[STAT_HP] = 1000000; f->hp = f->stats[STAT_HP];
}

/* wave 1 of a double battle: the lead has only Dragon Darts (slot 0), its partner Splash (slot 1); the foes are Shuckles with one move each */
static pr_pokemon *start(unsigned deviations, int move_foe_a, int move_foe_b)
{
    const char *why = NULL;
    char name[48];
    int found = 0;
    for (int i = 0; i < 80 && !found; i++) {
        snprintf(name, sizeof name, "dragon-darts-%d-%d", variant, i);
        gc_run_new(&run, GAME_MODES_CLASSIC, name, 777);
        gc_starter s[3] = {{.species = SPECIES_ID_BULBASAUR, .tera_type = -1, .moves = {MOVE_ID_TACKLE}},
                           {.species = SPECIES_ID_SQUIRTLE, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                           {.species = SPECIES_ID_CHARMANDER, .tera_type = -1, .moves = {MOVE_ID_SPLASH}}};
        for (int k = 0; k < 3; k++) memset(s[k].ivs, 15, sizeof s[k].ivs);
        CHECK(gc_run_set_starters(&run, s, 3, &why)); settle(&run);
        found = run.bt.double_battle && run.bt.field[0] && run.bt.field[1] && run.bt.field[2] && run.bt.field[3];
    }
    CHECK(found);
    CHECK(run.bt.deviations & PR_DEV_DRAGON_DARTS);                   /* game-core's real runs have it on */
    run.bt.deviations = deviations;

    for (int k = 0; k < 2; k++) {
        gc_mon *m = &run.party[run.party_order[k]];
        gc_starter st = {.species = SPECIES_ID_MACHAMP, .tera_type = -1, .moves = {k == 0 ? MOVE_ID_DRAGON_DARTS : MOVE_ID_SPLASH}};
        memset(st.ivs, 15, sizeof st.ivs);
        gc_mon_new_player(&run, m, &st, 50);
        pr_pokemon *p = &m->b;
        set_ability(p, ABILITY_ID_BALL_FETCH);
        pr_calculate_stats(&run.bt, p);
        p->hp = p->stats[STAT_HP];
        p->on_field = true; run.bt.field[k] = p; run.bt.party[0][k] = p;
    }
    make_foe(2, SPECIES_ID_SHUCKLE, move_foe_a);
    make_foe(3, SPECIES_ID_SHUCKLE, move_foe_b);
    memset(dmg, 0, sizeof dmg); memset(anims, 0, sizeof anims); n_anims = 0;
    return run.bt.field[0];
}

/* the lead uses Dragon Darts on `target` (BattlerIndex); its partner Splashes */
static void turn(int target)
{
    const char *why = NULL;
    gc_choice c = {GC_CH_FIGHT, 0, -1, 0};
    CHECK(gc_run_choose(&run, &c, &why)); settle(&run);
    while (run.screen.kind == GC_SCREEN_TARGET || (run.screen.kind == GC_SCREEN_COMMAND && run.screen.slot == 1)) {
        c = (gc_choice){GC_CH_FIGHT, 0, -1, 0};
        if (run.screen.kind == GC_SCREEN_TARGET) {
            CHECK(run.screen.target_ok[target]);
            c = (gc_choice){GC_CH_TARGET, target, 0, 0};
        }
        CHECK(gc_run_choose(&run, &c, &why)); settle(&run);
    }
}

static int32_t lost(int slot) { return 1000000 - run.bt.field[slot]->hp; }

/* the message layer's text for a move name: a tiny stand-in for the locale files (battle:x is just the move) */
static const char *fake_locale(void *ctx, const char *file, int fallback, size_t *len)
{
    (void)ctx;
    static const char battle[] = "{\"x\":\"{{moveName}}\"}";
    static const char move[] = "{\"rollout\":{\"name\":\"Rollout\"},\"dragonDarts\":{\"name\":\"Dragon Darts\"},\"uproar\":{\"name\":\"Uproar\"}}";
    if (fallback) return NULL;
    if (!strcmp(file, "battle")) { *len = sizeof battle - 1; return battle; }
    if (!strcmp(file, "move")) { *len = sizeof move - 1; return move; }
    return NULL;
}

static const char *move_label(int move, unsigned deviations)
{
    static char out[128];
    pr_text_source src = {fake_locale, NULL, "en"};
    pr_msg m = pr_msg1("battle:x", pr_arg_move("moveName", move));
    pr_text_deviations = deviations;
    pr_msg_format(&m, &src, out, sizeof out);
    return out;
}

int main(void)
{
    const unsigned dev = PR_DEV_DRAGON_DARTS;

    /* both foes can be hit: one hit each, the aimed one first */
    for (int aim = 2; aim <= 3; aim++) {
        start(dev, MOVE_ID_SPLASH, MOVE_ID_SPLASH);
        turn(aim);
        CHECK(dmg[2] == 1 && dmg[3] == 1 && dmg[0] == 0 && dmg[1] == 0);
        CHECK(lost(2) > 0 && lost(3) > 0);
        CHECK(n_anims == 2 && anims[0] == aim && anims[1] == 5 - aim);      /* one animation per hit, each at its own target */
        CHECK(run.bt.field[0]->n_move_history == 1);
    }
    /* the pin: both hits at the aimed one, its partner untouched */
    for (int aim = 2; aim <= 3; aim++) {
        start(0, MOVE_ID_SPLASH, MOVE_ID_SPLASH);
        turn(aim);
        CHECK(dmg[aim] == 2 && dmg[5 - aim] == 0);
        CHECK(lost(aim) > 0 && lost(5 - aim) == 0);
        CHECK(n_anims == 2 && anims[0] == aim && anims[1] == aim);
    }
    /* another flag alone is the pin too */
    start(PR_DEV_UPROAR | PR_DEV_ROLLOUT, MOVE_ID_SPLASH, MOVE_ID_SPLASH);
    turn(2);
    CHECK(dmg[2] == 2 && dmg[3] == 0);

    /* the aimed foe protects itself (Protect goes first): both hits at its partner; the pin: nothing is hit */
    start(dev, MOVE_ID_PROTECT, MOVE_ID_SPLASH);
    turn(2);
    CHECK(dmg[3] == 2 && dmg[2] == 0);
    CHECK(lost(3) > 0 && lost(2) == 0);
    CHECK(n_anims == 2 && anims[0] == 3 && anims[1] == 3);
    start(0, MOVE_ID_PROTECT, MOVE_ID_SPLASH);
    turn(2);
    CHECK(dmg[2] == 0 && dmg[3] == 0);

    /* the partner protects itself: both hits at the aimed one */
    start(dev, MOVE_ID_SPLASH, MOVE_ID_PROTECT);
    turn(2);
    CHECK(dmg[2] == 2 && dmg[3] == 0);
    CHECK(lost(2) > 0 && lost(3) == 0);
    start(0, MOVE_ID_SPLASH, MOVE_ID_PROTECT);
    turn(2);
    CHECK(dmg[2] == 2 && dmg[3] == 0);                                  /* the pin hits it twice too */

    /* the partner is immune (a Fairy takes nothing from a Dragon move): both hits at the aimed one; the aimed one immune: both at its partner */
    start(dev, MOVE_ID_SPLASH, MOVE_ID_SPLASH);
    make_foe(3, SPECIES_ID_CLEFAIRY, MOVE_ID_SPLASH);
    turn(2);
    CHECK(dmg[2] == 2 && dmg[3] == 0);
    start(dev, MOVE_ID_SPLASH, MOVE_ID_SPLASH);
    make_foe(2, SPECIES_ID_CLEFAIRY, MOVE_ID_SPLASH);
    turn(2);
    CHECK(dmg[3] == 2 && dmg[2] == 0);

    /* the partner is out of reach in the air (a miss, not an immunity): both hits at the aimed one */
    {
        start(dev, MOVE_ID_SPLASH, MOVE_ID_SPLASH);
        pr_engine scratch = {0}; scratch.current = -1; scratch.n_levels = 1;
        pr_engine *old = run.bt.engine; run.bt.engine = &scratch;
        pr_add_tag(&run.bt, &scratch, run.bt.field[3], BATTLER_TAG_TYPE_FLYING, 1, MOVE_ID_FLY, (int64_t)run.bt.field[3]->id);
        run.bt.engine = old;
        turn(2);
        CHECK(dmg[2] == 2 && dmg[3] == 0);
    }

    /* the first hit knocks the aimed one out: the second still goes to its partner (the pin has no second hit) */
    start(dev, MOVE_ID_SPLASH, MOVE_ID_SPLASH);
    run.bt.field[2]->hp = 1;
    turn(2);
    CHECK(dmg[2] == 1 && dmg[3] == 1);
    CHECK(run.bt.field[2]->hp == 0 && lost(3) > 0);
    start(0, MOVE_ID_SPLASH, MOVE_ID_SPLASH);
    run.bt.field[2]->hp = 1;
    turn(2);
    CHECK(dmg[2] == 1 && dmg[3] == 0);

    /* both foes protect: nothing is hit, and the move fails, flag or no flag */
    for (int d = 0; d < 2; d++) {
        pr_pokemon *lead = start(d ? dev : 0, MOVE_ID_PROTECT, MOVE_ID_PROTECT);
        turn(2);
        CHECK(dmg[2] == 0 && dmg[3] == 0);
        const pr_turn_move *h = pr_last_move(&run.bt, lead, 0);
        CHECK(h && h->move == MOVE_ID_DRAGON_DARTS && h->result != MOVE_RESULT_SUCCESS);
        CHECK(lost(2) == 0 && lost(3) == 0);
    }

    /* other moves are not aimed: a Tackle at one foe is the same turn with the flag as without it (the same damage to the same foe, so the same random numbers) */
    {
        int32_t lost_pin = 0;
        for (int d = 0; d < 2; d++) {
            pr_pokemon *lead = start(d ? dev : 0, MOVE_ID_SPLASH, MOVE_ID_SPLASH);
            lead->moves[0] = MOVE_ID_TACKLE;
            turn(2);
            CHECK(dmg[2] == 1 && dmg[3] == 0 && lost(3) == 0);
            if (!d) lost_pin = lost(2); else CHECK(lost(2) == lost_pin);
        }
    }

    /* a plain miss of the aimed one (its evasion up) ends the aiming just as a Protect does: both hits at its partner, or
     * the aimed one is hit and the hits split; the pin's hit that misses ends the move, and the second hit never misses once the first has hit */
    {
        int missed = 0, hit = 0;
        for (variant = 0; variant < 24; variant++) {
            pr_pokemon *lead = start(dev, MOVE_ID_SPLASH, MOVE_ID_SPLASH);
            (void)lead; run.bt.field[2]->stat_stages[STAT_EVA - 1] = 6;
            turn(2);
            if (dmg[2] == 0) { missed++; CHECK(dmg[3] == 2); }
            else { hit++; CHECK(dmg[2] == 1 && dmg[3] == 1); }
        }
        CHECK(missed >= 1 && hit >= 1);                                  /* both ways happened in these 24 battles */
        variant = 0;
    }

    /* aimed at the user's own partner: both hits at it (its partner is the user) */
    {
        pr_pokemon *lead = start(dev, MOVE_ID_SPLASH, MOVE_ID_SPLASH);
        pr_pokemon *mate = run.bt.field[1];
        mate->stats[STAT_HP] = 1000000; mate->hp = mate->stats[STAT_HP];
        turn(1);
        CHECK(dmg[1] == 2 && dmg[0] == 0 && dmg[2] == 0 && dmg[3] == 0);
        CHECK(lead->hp == lead->stats[STAT_HP]);
    }

    /* the partner knocked out already: a lone target takes both hits (the foe's own side is down to one) */
    {
        start(dev, MOVE_ID_SPLASH, MOVE_ID_SPLASH);
        pr_pokemon *gone = run.bt.field[3];
        gone->hp = 0; gone->on_field = false;
        turn(2);
        CHECK(dmg[2] == 2 && dmg[3] == 0);
    }

    /* a single battle is the same with or without the flag: both hits at the one foe */
    for (int d = 0; d < 2; d++) {
        const char *why = NULL;
        gc_run_new(&run, GAME_MODES_CLASSIC, "shell-side-arm", 4242);
        gc_starter s[3] = {{.species = SPECIES_ID_BULBASAUR, .tera_type = -1, .moves = {MOVE_ID_TACKLE}},
                           {.species = SPECIES_ID_SQUIRTLE, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                           {.species = SPECIES_ID_CHARMANDER, .tera_type = -1, .moves = {MOVE_ID_SPLASH}}};
        for (int k = 0; k < 3; k++) memset(s[k].ivs, 15, sizeof s[k].ivs);
        CHECK(gc_run_set_starters(&run, s, 3, &why)); settle(&run);
        CHECK(!run.bt.double_battle);
        run.bt.deviations = d ? dev : 0;
        gc_mon *m = &run.party[run.party_order[0]];
        gc_starter st = {.species = SPECIES_ID_MACHAMP, .tera_type = -1, .moves = {MOVE_ID_DRAGON_DARTS}};
        memset(st.ivs, 15, sizeof st.ivs);
        gc_mon_new_player(&run, m, &st, 50);
        pr_pokemon *p = &m->b;
        set_ability(p, ABILITY_ID_BALL_FETCH);
        pr_calculate_stats(&run.bt, p);
        p->hp = p->stats[STAT_HP];
        p->on_field = true; run.bt.field[0] = p; run.bt.party[0][0] = p;
        gc_mon *foe = &run.enemy[gc_enemy_active_index(&run)];
        foe->b.species = SPECIES_ID_SHUCKLE; foe->b.form = 0; foe->b.fusion_species = 0;
        gc_mon_recalc(&run, foe);
        set_ability(&foe->b, ABILITY_ID_BALL_FETCH);
        foe->b.moves[0] = MOVE_ID_SPLASH; foe->b.n_moves = 1; foe->b.pp_used[0] = 0;
        foe->b.stats[STAT_HP] = 1000000; foe->b.hp = foe->b.stats[STAT_HP];
        memset(dmg, 0, sizeof dmg); n_anims = 0;
        gc_choice c = {GC_CH_FIGHT, 0, -1, 0};
        CHECK(gc_run_choose(&run, &c, &why)); settle(&run);
        CHECK(dmg[2] == 2 && n_anims == 2 && anims[0] == 2 && anims[1] == 2);
    }

    /* the (P) the pin puts after the name goes with the departure, and only then */
    const unsigned saved = pr_text_deviations;
    CHECK(!strcmp(move_label(MOVE_ID_DRAGON_DARTS, 0), "Dragon Darts (P)"));
    CHECK(!strcmp(move_label(MOVE_ID_DRAGON_DARTS, PR_DEV_DRAGON_DARTS), "Dragon Darts"));
    CHECK(!strcmp(move_label(MOVE_ID_DRAGON_DARTS, PR_DEV_UPROAR | PR_DEV_ROLLOUT), "Dragon Darts (P)"));
    CHECK(!strcmp(move_label(MOVE_ID_UPROAR, PR_DEV_DRAGON_DARTS), "Uproar (P)"));
    gc_run_new(&run, GAME_MODES_CLASSIC, "shell-side-arm", 4242);
    {
        const char *why = NULL;
        gc_starter s[3] = {{.species = SPECIES_ID_BULBASAUR, .tera_type = -1, .moves = {MOVE_ID_TACKLE}},
                           {.species = SPECIES_ID_SQUIRTLE, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                           {.species = SPECIES_ID_CHARMANDER, .tera_type = -1, .moves = {MOVE_ID_SPLASH}}};
        for (int k = 0; k < 3; k++) memset(s[k].ivs, 15, sizeof s[k].ivs);
        pr_text_deviations = 0;
        CHECK(gc_run_set_starters(&run, s, 3, &why)); settle(&run);
        CHECK(pr_text_deviations & PR_DEV_DRAGON_DARTS);                  /* a real run tells the text layer */
    }
    pr_text_deviations = saved;

    printf("Dragon Darts deviation: %u checks passed\n", checks);
    return 0;
}

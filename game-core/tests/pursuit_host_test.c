/* PR_DEV_PURSUIT, a departure from the source pin (lorenzo, 2026-12-18): Pursuit works as in the games. A foe that switches out by command is hit by it
 * before it goes, with double power and without missing; the Pursuit user's turn is that hit (its PP spent once, no second move), and a Pokemon it
 * knocks out does not switch: the faint takes its place. The pin marks it partial ("No effect implemented"): a plain 40 power Dark move, used in its
 * turn on whichever Pokemon is then on the field, the replacement included.
 * A real run each time: the lead (a Machamp, Splash) leaves for the second party member while the foe, a Shuckle with a lot of HP, uses Pursuit. */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run;
static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "pursuit FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static int anim_users[8], n_anim_users;                         /* who played Pursuit's animation (BattlerIndex), in order */
static void settle(gc_run *r)
{
    gc_event ev;
    while (gc_run_next_event(r, &ev)) {
        if (ev.kind != GC_EV_BATTLE) continue;
        const pr_event *evs = gc_run_battle_event_data(r) + ev.a;
        for (int i = 0; i < ev.b; i++)
            if (evs[i].type == PR_EV_MOVE_ANIM && evs[i].id == MOVE_ID_PURSUIT && n_anim_users < 8) anim_users[n_anim_users++] = evs[i].battler;
    }
}
static int variant;

static void set_ability(pr_pokemon *p, int ability)
{
    p->base_ability = p->custom_ability = (int16_t)ability; p->ability_override = -1;
    pr_refresh_ability(p);
}

/* wave 1 of a fresh run: the lead is a Machamp with only Splash, the foe a Shuckle with only `foe_move`; `repl` is the party member that comes in */
static pr_pokemon *start(unsigned deviations, int foe_move, pr_pokemon **foe_out, pr_pokemon **repl_out)
{
    const char *why = NULL;
    gc_run_new(&run, GAME_MODES_CLASSIC, "shell-side-arm", 4242 + (unsigned)variant);
    gc_starter s[3] = {{.species = SPECIES_ID_BULBASAUR, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                       {.species = SPECIES_ID_SQUIRTLE, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                       {.species = SPECIES_ID_CHARMANDER, .tera_type = -1, .moves = {MOVE_ID_SPLASH}}};
    for (int i = 0; i < 3; i++) memset(s[i].ivs, 15, sizeof s[i].ivs);
    CHECK(gc_run_set_starters(&run, s, 3, &why)); settle(&run);
    CHECK(!run.bt.double_battle);
    CHECK(run.bt.deviations & PR_DEV_PURSUIT);                        /* game-core's real runs have it on */
    run.bt.deviations = deviations;

    gc_mon *m = &run.party[run.party_order[0]];
    gc_starter st = {.species = SPECIES_ID_MACHAMP, .tera_type = -1, .moves = {MOVE_ID_SPLASH}};
    memset(st.ivs, 15, sizeof st.ivs);
    gc_mon_new_player(&run, m, &st, 50);
    pr_pokemon *p = &m->b;
    set_ability(p, ABILITY_ID_BALL_FETCH);
    pr_calculate_stats(&run.bt, p);
    p->hp = p->stats[STAT_HP];
    p->on_field = true; run.bt.field[0] = p; run.bt.party[0][0] = p;
    pr_pokemon *r = &run.party[run.party_order[1]].b;
    r->hp = r->stats[STAT_HP];
    if (repl_out) *repl_out = r;

    gc_mon *foe = &run.enemy[gc_enemy_active_index(&run)];
    pr_pokemon *f = &foe->b;
    CHECK(run.bt.field[2] == f);
    f->species = SPECIES_ID_SHUCKLE;
    f->form = 0; f->fusion_species = 0;
    gc_mon_recalc(&run, foe);
    set_ability(f, ABILITY_ID_BALL_FETCH);
    f->moves[0] = (uint16_t)foe_move; f->n_moves = 1; f->pp_used[0] = 0;
    f->stats[STAT_HP] = 1000000; f->hp = f->stats[STAT_HP];           /* the foe survives everything */
    if (foe_out) *foe_out = f;
    return p;
}

/* wave 1 of a double battle (the run's name gives one): the leads are Machamps with Splash (slot 0 leaves, slot 1 stays), the foes Shuckles (slot 2) and
 * `fast` (slot 3), each with one move and a lot of HP */
static pr_pokemon *start_doubles(unsigned deviations, int move_a, int move_b, int fast, pr_pokemon **foe_a, pr_pokemon **foe_b, pr_pokemon **repl_out)
{
    const char *why = NULL;
    char name[48];
    int found = 0;
    for (int i = 0; i < 80 && !found; i++) {
        snprintf(name, sizeof name, "pursuit-d-%d-%d", variant, i);
        gc_run_new(&run, GAME_MODES_CLASSIC, name, 777);
        gc_starter s[3] = {{.species = SPECIES_ID_BULBASAUR, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                           {.species = SPECIES_ID_SQUIRTLE, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                           {.species = SPECIES_ID_CHARMANDER, .tera_type = -1, .moves = {MOVE_ID_SPLASH}}};
        for (int k = 0; k < 3; k++) memset(s[k].ivs, 15, sizeof s[k].ivs);
        CHECK(gc_run_set_starters(&run, s, 3, &why)); settle(&run);
        found = run.bt.double_battle && run.bt.field[0] && run.bt.field[1] && run.bt.field[2] && run.bt.field[3];
    }
    CHECK(found);
    CHECK(run.bt.deviations & PR_DEV_PURSUIT);
    run.bt.deviations = deviations;
    for (int k = 0; k < 2; k++) {
        gc_mon *m = &run.party[run.party_order[k]];
        gc_starter st = {.species = SPECIES_ID_MACHAMP, .tera_type = -1, .moves = {MOVE_ID_SPLASH}};
        memset(st.ivs, 15, sizeof st.ivs);
        gc_mon_new_player(&run, m, &st, 50);
        pr_pokemon *p = &m->b;
        set_ability(p, ABILITY_ID_BALL_FETCH);
        pr_calculate_stats(&run.bt, p);
        p->hp = p->stats[STAT_HP];
        p->on_field = true; run.bt.field[k] = p; run.bt.party[0][k] = p;
    }
    pr_pokemon *r = &run.party[run.party_order[2]].b;
    r->hp = r->stats[STAT_HP];
    if (repl_out) *repl_out = r;
    for (int k = 0; k < 2; k++) {
        pr_pokemon *f = run.bt.field[2 + k];
        gc_mon *m = NULL;
        for (int j = 0; j < run.n_enemy; j++) if (&run.enemy[j].b == f) m = &run.enemy[j];
        CHECK(f && m);
        f->species = (uint16_t)(k ? fast : SPECIES_ID_SHUCKLE);
        f->form = 0; f->fusion_species = 0;
        gc_mon_recalc(&run, m);
        set_ability(f, ABILITY_ID_BALL_FETCH);
        f->moves[0] = (uint16_t)(k ? move_b : move_a); f->n_moves = 1; f->pp_used[0] = 0;
        f->stats[STAT_HP] = 1000000; f->hp = f->stats[STAT_HP];
    }
    if (foe_a) *foe_a = run.bt.field[2];
    if (foe_b) *foe_b = run.bt.field[3];
    n_anim_users = 0;
    return run.bt.field[0];
}

/* the lead in slot 0 switches for the reserve, its partner Splashes */
static void leave_doubles(void)
{
    const char *why = NULL;
    gc_choice c = {GC_CH_POKEMON, (int16_t)run.party_order[2], -1, 0};
    CHECK(gc_run_choose(&run, &c, &why)); settle(&run);
    while (run.screen.kind == GC_SCREEN_COMMAND && run.screen.slot == 1) {
        c = (gc_choice){GC_CH_FIGHT, 0, -1, 0};
        CHECK(gc_run_choose(&run, &c, &why)); settle(&run);
    }
}

static void choose(gc_choice c)
{
    const char *why = NULL;
    CHECK(gc_run_choose(&run, &c, &why));
    settle(&run);
}
static void splash(void) { choose((gc_choice){GC_CH_FIGHT, 0, -1, 0}); }
static void leave(void) { choose((gc_choice){GC_CH_POKEMON, 1, -1, 0}); }

static int32_t lost(const pr_pokemon *p) { return p->stats[STAT_HP] - p->hp; }

/* the message layer's text for a move name: a tiny stand-in for the locale files (battle:x is just the move) */
static const char *fake_locale(void *ctx, const char *file, int fallback, size_t *len)
{
    (void)ctx;
    static const char battle[] = "{\"x\":\"{{moveName}}\"}";
    static const char move[] = "{\"pursuit\":{\"name\":\"Pursuit\"},\"uproar\":{\"name\":\"Uproar\"},\"outrage\":{\"name\":\"Outrage\"}}";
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
    const unsigned dev = PR_DEV_PURSUIT;

    /* power and accuracy: 40 and the move's own 100; against a foe that is leaving, 80 and never missing (the flag set only) */
    {
        pr_pokemon *foe, *repl;
        pr_pokemon *lead = start(dev, MOVE_ID_PURSUIT, &foe, &repl);
        CHECK(pr_calculate_battle_power(&run.bt, foe, lead, MOVE_ID_PURSUIT, true) == 40);
        CHECK(pr_calculate_battle_accuracy(&run.bt, foe, lead, MOVE_ID_PURSUIT) == 100);
        lead->ambushed = true;
        CHECK(pr_calculate_battle_power(&run.bt, foe, lead, MOVE_ID_PURSUIT, true) == 80);
        CHECK(pr_calculate_battle_accuracy(&run.bt, foe, lead, MOVE_ID_PURSUIT) == -1);
        CHECK(pr_calculate_battle_power(&run.bt, foe, repl, MOVE_ID_PURSUIT, true) == 40);      /* only the one that is leaving */
        CHECK(pr_calculate_battle_power(&run.bt, foe, lead, MOVE_ID_TACKLE, true) == 40);       /* only Pursuit (Tackle is 40 too: it must not double) */
        CHECK(pr_calculate_battle_power(&run.bt, lead, foe, MOVE_ID_PURSUIT, true) == 40);      /* the target is what is marked, whichever side it is on ... */
        foe->ambushed = true;
        CHECK(pr_calculate_battle_power(&run.bt, lead, foe, MOVE_ID_PURSUIT, true) == 80);
        foe->ambushed = false;
        run.bt.deviations = 0;                                                                   /* the pin: no mark counts */
        CHECK(pr_calculate_battle_power(&run.bt, foe, lead, MOVE_ID_PURSUIT, true) == 40);
        CHECK(pr_calculate_battle_accuracy(&run.bt, foe, lead, MOVE_ID_PURSUIT) == 100);
    }

    /* no switch: Pursuit is the plain move it was, once, at the lead (the mark is never put on a Pokemon that stays) */
    {
        pr_pokemon *foe, *repl;
        pr_pokemon *lead = start(dev, MOVE_ID_PURSUIT, &foe, &repl);
        splash();
        CHECK(foe->n_move_history == 1 && foe->pp_used[0] == 1);
        CHECK(lost(lead) > 0 && !lead->ambushed);
        CHECK(run.bt.field[0] == lead);
    }

    /* the lead leaves while the foe uses Pursuit: the hit lands on it first, then the switch; the foe used its move once and the replacement is untouched */
    {
        pr_pokemon *foe, *repl;
        pr_pokemon *lead = start(dev, MOVE_ID_PURSUIT, &foe, &repl);
        const int32_t hp = lead->hp;
        leave();
        CHECK(run.bt.field[0] == repl);                                  /* the switch happened */
        CHECK(lead->hp < hp && lost(lead) > 0);                          /* the leaver was hit ... */
        CHECK(repl->hp == repl->stats[STAT_HP]);                         /* ... and the replacement was not */
        CHECK(foe->n_move_history == 1 && foe->pp_used[0] == 1);         /* one use of Pursuit, one PP */
        const pr_turn_move *h = pr_last_move(&run.bt, foe, 0);
        CHECK(h && h->move == MOVE_ID_PURSUIT && h->result == MOVE_RESULT_SUCCESS);
        CHECK(!lead->ambushed);
        CHECK(gc_run_screen(&run)->kind == GC_SCREEN_COMMAND);
    }
    /* the pin: the switch comes first and the replacement takes the hit */
    {
        pr_pokemon *foe, *repl;
        pr_pokemon *lead = start(0, MOVE_ID_PURSUIT, &foe, &repl);
        leave();
        CHECK(run.bt.field[0] == repl);
        CHECK(lead->hp == lead->stats[STAT_HP]);
        CHECK(lost(repl) > 0);
        CHECK(foe->n_move_history == 1 && foe->pp_used[0] == 1);
    }
    /* another flag alone is the pin too */
    {
        pr_pokemon *foe, *repl;
        pr_pokemon *lead = start(PR_DEV_UPROAR | PR_DEV_DRAGON_DARTS, MOVE_ID_PURSUIT, &foe, &repl);
        leave();
        CHECK(lead->hp == lead->stats[STAT_HP] && lost(repl) > 0);
    }

    /* it is twice the hit: the same Pursuit on a lead that stays and on one that leaves, on a foe with the same rolls */
    {
        int32_t stays[8], goes[8];
        for (variant = 0; variant < 8; variant++) {
            pr_pokemon *foe, *repl;
            pr_pokemon *lead = start(dev, MOVE_ID_PURSUIT, &foe, &repl);
            splash();
            stays[variant] = lost(lead);
            lead = start(dev, MOVE_ID_PURSUIT, &foe, &repl);
            leave();
            goes[variant] = lost(lead);
            CHECK(stays[variant] > 0 && goes[variant] >= stays[variant]);
            CHECK(goes[variant] <= 2 * (stays[variant] + 1) + 3 && 2 * goes[variant] >= 2 * stays[variant]);
        }
        variant = 0;
        int more = 0;
        for (int i = 0; i < 8; i++) more += goes[i] >= stays[i] * 3 / 2;
        CHECK(more >= 6);                                                /* nearly always well above the plain hit (the rolls and a critical differ) */
    }

    /* never missing: against a lead with its evasion all the way up and a foe with its accuracy all the way down, the pin's Pursuit misses most of the
     * time and an ambush never does */
    {
        int pin_hits = 0;
        for (variant = 0; variant < 12; variant++) {
            pr_pokemon *foe, *repl;
            pr_pokemon *lead = start(dev, MOVE_ID_PURSUIT, &foe, &repl);
            lead->stat_stages[STAT_EVA - 1] = 6; foe->stat_stages[STAT_ACC - 1] = -6;
            leave();
            CHECK(lost(lead) > 0);
            lead = start(0, MOVE_ID_PURSUIT, &foe, &repl);
            repl->stat_stages[STAT_EVA - 1] = 6; foe->stat_stages[STAT_ACC - 1] = -6;
            leave();
            pin_hits += lost(repl) > 0;
        }
        variant = 0;
        CHECK(pin_hits < 12);                                            /* so the evasion does count in these battles */
    }

    /* the hit knocks the leaver out: it does not switch, and the faint's own replacement is asked for */
    {
        pr_pokemon *foe, *repl;
        pr_pokemon *lead = start(dev, MOVE_ID_PURSUIT, &foe, &repl);
        lead->hp = 1;
        leave();
        CHECK(lead->hp == 0);
        CHECK(repl->hp == repl->stats[STAT_HP]);
        CHECK(gc_run_screen(&run)->kind == GC_SCREEN_SWITCH);             /* the player picks who comes in, not the switch already chosen */
        pr_pokemon *third = &run.party[run.party_order[2]].b;            /* not the one the lead was leaving for */
        choose((gc_choice){GC_CH_PICK, (int16_t)run.party_order[2], -1, 0});
        CHECK(run.bt.field[0] == third && third != repl);
    }

    /* a foe that knows another move too: Pursuit is used from its own slot (the first move's PP is all spent, so it is the one the foe picks), and
     * the PP that goes is Pursuit's */
    {
        pr_pokemon *foe, *repl;
        pr_pokemon *lead = start(dev, MOVE_ID_TACKLE, &foe, &repl);
        foe->moves[1] = MOVE_ID_PURSUIT; foe->n_moves = 2; foe->pp_used[0] = 99; foe->pp_used[1] = 0;
        leave();
        CHECK(lost(lead) > 0 && lead->hp > 0 && lost(repl) == 0);
        CHECK(foe->pp_used[0] == 99 && foe->pp_used[1] == 1);
        CHECK(foe->n_move_history == 1 && pr_last_move(&run.bt, foe, 0)->move == MOVE_ID_PURSUIT);
    }

    /* a foe that has Pursuit but picks something else: nothing is aimed at the leaver (Earthquake, so its pick is the foe's own choice: the runs where it
     * does pick it are the ones looked at; the replacement takes it) */
    {
        int quake = 0;
        for (variant = 0; variant < 24; variant++) {
            pr_pokemon *foe, *repl;
            pr_pokemon *lead = start(dev, MOVE_ID_EARTHQUAKE, &foe, &repl);
            foe->moves[1] = MOVE_ID_PURSUIT; foe->n_moves = 2; foe->pp_used[0] = foe->pp_used[1] = 0;
            leave();
            CHECK(foe->n_move_history == 1);
            if (pr_last_move(&run.bt, foe, 0)->move != MOVE_ID_EARTHQUAKE) continue;
            quake++;
            CHECK(lost(lead) == 0 && lost(repl) > 0);
            CHECK(foe->pp_used[0] == 1 && foe->pp_used[1] == 0);
        }
        variant = 0;
        CHECK(quake > 0);
    }

    /* double battle: both foes chose Pursuit and the lead in slot 0 leaves: the faster hunter strikes first, each uses its move once, the leaver takes
     * both hits, its partner and the reserve none */
    {
        pr_pokemon *fa, *fb, *repl;
        pr_pokemon *lead = start_doubles(dev, MOVE_ID_PURSUIT, MOVE_ID_PURSUIT, SPECIES_ID_ELECTRODE, &fa, &fb, &repl);
        pr_pokemon *partner = run.bt.field[1];
        leave_doubles();
        CHECK(fa->n_move_history == 1 && fb->n_move_history == 1 && fa->pp_used[0] == 1 && fb->pp_used[0] == 1);
        CHECK(lost(lead) > 0 && lead->hp > 0);
        CHECK(lost(repl) == 0 && lost(partner) == 0);
        CHECK(run.bt.field[0] == repl && run.bt.field[1] == partner);
        CHECK(n_anim_users == 2 && anim_users[0] == 3 && anim_users[1] == 2);  /* Electrode (slot 3) first, then the Shuckle */
        CHECK(fa->hp == fa->stats[STAT_HP] && fb->hp == fb->stats[STAT_HP]);
    }

    /* double battle, one foe on Pursuit and the other on Splash: one hit on the leaver */
    {
        pr_pokemon *fa, *fb, *repl;
        pr_pokemon *lead = start_doubles(dev, MOVE_ID_SPLASH, MOVE_ID_PURSUIT, SPECIES_ID_SHUCKLE, &fa, &fb, &repl);
        leave_doubles();
        CHECK(n_anim_users == 1 && anim_users[0] == 3);
        CHECK(lost(lead) > 0 && lost(repl) == 0 && fb->pp_used[0] == 1 && fb->n_move_history == 1);
        pr_pokemon *l2 = start_doubles(0, MOVE_ID_SPLASH, MOVE_ID_PURSUIT, SPECIES_ID_SHUCKLE, &fa, &fb, &repl);   /* the pin: no ambush, the foe's turn is its own */
        leave_doubles();
        CHECK(lost(l2) == 0 && n_anim_users == 1 && fb->pp_used[0] == 1);   /* (who it then hits is the foe's own pick between the two slots) */
    }

    /* a foe that does not use Pursuit changes nothing: the lead leaves, the replacement faces a Tackle's worth, flag set or not */
    for (int d = 0; d < 2; d++) {
        pr_pokemon *foe, *repl;
        pr_pokemon *lead = start(d ? dev : 0, MOVE_ID_TACKLE, &foe, &repl);
        leave();
        CHECK(lead->hp == lead->stats[STAT_HP] && lost(repl) > 0);
        CHECK(foe->n_move_history == 1);
    }

    /* the (P) the pin puts after the name goes with the departure, and only then */
    const unsigned saved = pr_text_deviations;
    CHECK(!strcmp(move_label(MOVE_ID_PURSUIT, 0), "Pursuit (P)"));
    CHECK(!strcmp(move_label(MOVE_ID_PURSUIT, PR_DEV_PURSUIT), "Pursuit"));
    CHECK(!strcmp(move_label(MOVE_ID_PURSUIT, PR_DEV_UPROAR | PR_DEV_DRAGON_DARTS), "Pursuit (P)"));
    CHECK(!strcmp(move_label(MOVE_ID_UPROAR, PR_DEV_PURSUIT), "Uproar (P)"));
    CHECK(!strcmp(move_label(MOVE_ID_OUTRAGE, 0), "Outrage"));
    pr_text_deviations = 0;
    {
        const char *why = NULL;
        gc_run_new(&run, GAME_MODES_CLASSIC, "shell-side-arm", 4242);
        gc_starter s[3] = {{.species = SPECIES_ID_BULBASAUR, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                           {.species = SPECIES_ID_SQUIRTLE, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                           {.species = SPECIES_ID_CHARMANDER, .tera_type = -1, .moves = {MOVE_ID_SPLASH}}};
        for (int i = 0; i < 3; i++) memset(s[i].ivs, 15, sizeof s[i].ivs);
        CHECK(gc_run_set_starters(&run, s, 3, &why)); settle(&run);
        CHECK(pr_text_deviations & PR_DEV_PURSUIT);                      /* a real run tells the text layer */
    }
    pr_text_deviations = saved;

    printf("Pursuit deviation: %u checks passed\n", checks);
    return 0;
}

/* PR_DEV_SKY_DROP, a departure from the source pin (lorenzo, 2026-12-18): Sky Drop carries its target for the two turns, as in the games. The target is
 * lifted on the first turn (it loses its move, cannot switch and cannot be hit by anyone else, as if it had flown up) and dropped on the second, where
 * the hit does nothing to a Flying type; a target of 200 kg or more, an ally, one in the air or underground or one that protects is not lifted at all.
 * The pin marks it partial ("Should immobilize and give target semi-invulnerability, Flying types should take no damage, should fail on targets above a
 * certain weight threshold"): the user flies up alone, the target acts as usual and takes the hit on the second turn whatever it is.
 * Real battles each time: the lead is a Machamp with Sky Drop, the foe a Shuckle (or `foe_species`) with one move and a lot of HP; a foe that uses
 * Swords Dance shows whether it was allowed to move (+2 Attack a use). */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run;
static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "sky-drop FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static bool visible[4];                                          /* what the last event of the last turn showed on the field, by BattlerIndex */
static void settle(gc_run *r)
{
    gc_event ev;
    while (gc_run_next_event(r, &ev)) {
        if (ev.kind != GC_EV_BATTLE || ev.b <= 0) continue;
        const pr_event *last = gc_run_battle_event_data(r) + ev.a + ev.b - 1;
        for (int b = 0; b < 4; b++) visible[b] = last->field[b].visible;
    }
}
static int variant;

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

/* a foe turned into `species` with one move and a lot of HP */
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

static pr_pokemon *make_player(int k, int species, int move)
{
    gc_mon *m = &run.party[run.party_order[k]];
    gc_starter st = {.species = species, .tera_type = -1, .moves = {move}};
    memset(st.ivs, 15, sizeof st.ivs);
    gc_mon_new_player(&run, m, &st, 50);
    pr_pokemon *p = &m->b;
    set_ability(p, ABILITY_ID_BALL_FETCH);
    pr_calculate_stats(&run.bt, p);
    p->hp = p->stats[STAT_HP];
    p->on_field = true; run.bt.field[k] = p; run.bt.party[0][k] = p;
    return p;
}

/* wave 1 of a single battle: the lead has only Sky Drop; the foe is `foe_species` with `foe_move` */
static pr_pokemon *start(unsigned deviations, int foe_species, int foe_move, pr_pokemon **foe_out)
{
    const char *why = NULL;
    gc_run_new(&run, GAME_MODES_CLASSIC, "shell-side-arm", 4242 + (unsigned)variant);
    gc_starter s[3] = {{.species = SPECIES_ID_BULBASAUR, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                       {.species = SPECIES_ID_SQUIRTLE, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                       {.species = SPECIES_ID_CHARMANDER, .tera_type = -1, .moves = {MOVE_ID_SPLASH}}};
    for (int i = 0; i < 3; i++) memset(s[i].ivs, 15, sizeof s[i].ivs);
    CHECK(gc_run_set_starters(&run, s, 3, &why)); settle(&run);
    CHECK(!run.bt.double_battle);
    CHECK(run.bt.deviations & PR_DEV_SKY_DROP);                       /* game-core's real runs have it on */
    run.bt.deviations = deviations;
    pr_pokemon *p = make_player(0, SPECIES_ID_MACHAMP, MOVE_ID_SKY_DROP);
    CHECK(run.bt.field[2] == &run.enemy[gc_enemy_active_index(&run)].b);
    make_foe(2, foe_species, foe_move);
    if (foe_out) *foe_out = run.bt.field[2];
    return p;
}

static void answer(void)
{
    const char *why = NULL;
    gc_choice c = {GC_CH_FIGHT, 0, -1, 0};
    CHECK(gc_run_choose(&run, &c, &why)); settle(&run);
}
static int32_t lost(const pr_pokemon *p) { return p->stats[STAT_HP] - p->hp; }
static int atk(const pr_pokemon *p) { return p->stat_stages[STAT_ATK - 1]; }
static bool flying(const pr_pokemon *p) { return pr_get_battler_tag(p, BATTLER_TAG_TYPE_FLYING) != NULL; }
static bool trapped(const pr_pokemon *p) { return pr_is_trapped(&run.bt, p, NULL); }

/* wave 1 of a double battle (the run's name gives one): the lead (slot 0) has Sky Drop, its partner `partner_move` (a Shuckle), the foes (slots 2, 3)
 * are Shuckles with `foe_move` and `other_move` */
static pr_pokemon *start_doubles(unsigned deviations, int partner_move, int foe_move, int other_move)
{
    const char *why = NULL;
    char name[48];
    int found = 0;
    for (int i = 0; i < 80 && !found; i++) {
        snprintf(name, sizeof name, "sky-drop-d-%d-%d", variant, i);
        gc_run_new(&run, GAME_MODES_CLASSIC, name, 777);
        gc_starter s[3] = {{.species = SPECIES_ID_BULBASAUR, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                           {.species = SPECIES_ID_SQUIRTLE, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                           {.species = SPECIES_ID_CHARMANDER, .tera_type = -1, .moves = {MOVE_ID_SPLASH}}};
        for (int k = 0; k < 3; k++) memset(s[k].ivs, 15, sizeof s[k].ivs);
        CHECK(gc_run_set_starters(&run, s, 3, &why)); settle(&run);
        found = run.bt.double_battle && run.bt.field[0] && run.bt.field[1] && run.bt.field[2] && run.bt.field[3];
    }
    CHECK(found);
    CHECK(run.bt.deviations & PR_DEV_SKY_DROP);
    run.bt.deviations = deviations;
    pr_pokemon *lead = make_player(0, SPECIES_ID_MACHAMP, MOVE_ID_SKY_DROP);
    make_player(1, SPECIES_ID_SHUCKLE, partner_move);
    make_foe(2, SPECIES_ID_SHUCKLE, foe_move);
    make_foe(3, SPECIES_ID_SHUCKLE, other_move);
    return lead;
}

/* the player's slot `slot` uses its move on `target` (a BattlerIndex) */
static void command(int slot, int target)
{
    const char *why = NULL;
    CHECK(run.screen.kind == GC_SCREEN_COMMAND && run.screen.slot == slot);
    gc_choice c = {GC_CH_FIGHT, 0, -1, 0};
    CHECK(gc_run_choose(&run, &c, &why)); settle(&run);
    if (run.screen.kind == GC_SCREEN_TARGET) {
        CHECK(run.screen.target_ok[target]);
        c = (gc_choice){GC_CH_TARGET, (int16_t)target, 0, 0};
        CHECK(gc_run_choose(&run, &c, &why)); settle(&run);
    }
}

static const char *fake_locale(void *ctx, const char *file, int fallback, size_t *len)
{
    (void)ctx;
    static const char battle[] = "{\"x\":\"{{moveName}}\"}";
    static const char move[] = "{\"skyDrop\":{\"name\":\"Sky Drop\"},\"pursuit\":{\"name\":\"Pursuit\"},\"uproar\":{\"name\":\"Uproar\"}}";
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
    const unsigned dev = PR_DEV_SKY_DROP;
    pr_pokemon *foe, *lead;

    /* one turn's answer plays the lift and the drop (the second turn asks nothing): the foe's Swords Dance is lost on the lift turn and works after the
     * drop, the hit lands, the foe is free and the lead stays on the field with no tag left */
    for (variant = 0; variant < 6; variant++) {
        lead = start(dev, SPECIES_ID_SHUCKLE, MOVE_ID_SWORDS_DANCE, &foe);
        answer();
        CHECK(atk(foe) == 2 && foe->pp_used[0] == 1);                    /* one use of its two turns */
        CHECK(lost(foe) > 0 && lead->pp_used[0] == 1);
        CHECK(!flying(lead) && !lead->sky_drop && !trapped(foe) && !pr_sky_drop_carrier(&run.bt, foe));
        CHECK(run.bt.field[0] == lead && lead->hp == lead->stats[STAT_HP]);
        CHECK(run.screen.kind == GC_SCREEN_COMMAND);
        answer();                                                        /* the same again: a second lift */
        CHECK(atk(foe) == 4 && foe->pp_used[0] == 2 && lead->pp_used[0] == 2);
    }
    variant = 0;

    /* a Flying type is lifted all the same and takes nothing on the drop; its move is still lost on the lift turn */
    {
        lead = start(dev, SPECIES_ID_PIDGEOT, MOVE_ID_SWORDS_DANCE, &foe);
        answer();
        CHECK(atk(foe) == 2 && foe->pp_used[0] == 1 && lost(foe) == 0);
        CHECK(!flying(lead) && !trapped(foe) && lead->pp_used[0] == 1);
    }

    /* a foe of 130 kg is lifted (the Machamp), one of 210 kg (an Onix) is not: the move fails on the lift turn, the foe moves as usual, and the lead asks
     * for its next command */
    {
        lead = start(dev, SPECIES_ID_MACHAMP, MOVE_ID_SWORDS_DANCE, &foe);
        answer();
        CHECK(atk(foe) == 2 && lost(foe) > 0);
        lead = start(dev, SPECIES_ID_ONIX, MOVE_ID_SWORDS_DANCE, &foe);
        answer();
        CHECK(atk(foe) == 2 && foe->pp_used[0] == 1 && lost(foe) == 0);
        CHECK(!flying(lead) && !lead->sky_drop && !pr_get_battler_tag(lead, BATTLER_TAG_TYPE_CHARGING) && lead->n_move_queue == 0);
        CHECK(lead->pp_used[0] == 1 && !trapped(foe));
        CHECK(run.screen.kind == GC_SCREEN_COMMAND && run.screen.slot == 0);
    }

    /* only Sky Drop has the lift's conditions: Fly goes up and hits a 210 kg foe all the same */
    {
        lead = start(dev, SPECIES_ID_ONIX, MOVE_ID_SPLASH, &foe);
        lead->moves[0] = MOVE_ID_FLY;
        answer();
        CHECK(lost(foe) > 0 && !lead->sky_drop && !pr_sky_drop_carrier(&run.bt, foe));
    }

    /* the pin (no bit) and another bit alone: the foe moves on both turns, Flying types and heavy ones take the hit */
    for (int d = 0; d < 2; d++) {
        const unsigned off = d ? PR_DEV_PURSUIT | PR_DEV_UPROAR : 0;
        lead = start(off, SPECIES_ID_SHUCKLE, MOVE_ID_SWORDS_DANCE, &foe);
        answer();
        CHECK(atk(foe) == 4 && foe->pp_used[0] == 2 && lost(foe) > 0);
        lead = start(off, SPECIES_ID_PIDGEOT, MOVE_ID_SWORDS_DANCE, &foe);
        answer();
        CHECK(atk(foe) == 4 && lost(foe) > 0);
        lead = start(off, SPECIES_ID_ONIX, MOVE_ID_SWORDS_DANCE, &foe);
        answer();
        CHECK(atk(foe) == 4 && lost(foe) > 0 && !pr_sky_drop_carrier(&run.bt, foe));
    }

    /* the carrier faints at the end of the lift turn (poisoned, 1 HP): the foe is let go, its move is lost only on that turn */
    {
        lead = start(dev, SPECIES_ID_SHUCKLE, MOVE_ID_SWORDS_DANCE, &foe);
        lead->hp = 1; lead->status = STATUS_EFFECT_POISON;
        answer();
        CHECK(lead->hp == 0 && atk(foe) == 0 && lost(foe) == 0);
        CHECK(run.screen.kind == GC_SCREEN_SWITCH);
        CHECK(!pr_sky_drop_carrier(&run.bt, foe) && !trapped(foe));
        const char *why = NULL;
        gc_choice c = {GC_CH_PICK, (int16_t)run.party_order[1], -1, 0};
        CHECK(gc_run_choose(&run, &c, &why)); settle(&run);
        CHECK(run.screen.kind == GC_SCREEN_COMMAND);
        answer();                                                        /* the replacement splashes, the foe is free */
        CHECK(atk(foe) == 2);
    }

    /* a double battle, the lift turn and then the drop turn (the second turn asks only for the partner): at the prompt in between the foe is held */
    {
        pr_pokemon *x, *y;
        lead = start_doubles(dev, MOVE_ID_TACKLE, MOVE_ID_SWORDS_DANCE, MOVE_ID_SWORDS_DANCE);
        pr_pokemon *partner = run.bt.field[1];
        x = run.bt.field[2]; y = run.bt.field[3];
        command(0, 2);
        command(1, 2);                                                   /* the partner's Tackle at the foe the lead is lifting, after it */
        CHECK(run.screen.kind == GC_SCREEN_COMMAND && run.screen.slot == 1);   /* the lead's second turn is its queued move */
        CHECK(flying(lead) && lead->sky_drop && pr_sky_drop_carrier(&run.bt, x) == lead);
        CHECK(trapped(x) && !trapped(y) && !pr_sky_drop_carrier(&run.bt, y));
        CHECK(pr_ai_is_trapped(&run.bt, NULL, x) && !pr_ai_is_trapped(&run.bt, NULL, y));   /* the foe's own side knows it cannot switch */
        CHECK(!visible[0] && !visible[2] && visible[3]);                 /* the carrier and the held foe are out of sight, the other foe is not */
        CHECK(atk(x) == 0 && atk(y) == 2);                               /* the held foe lost its move, the other did not */
        CHECK(lost(x) == 0);                                             /* and the Tackle at it missed */
        CHECK(lost(partner) == 0);
        command(1, 2);
        CHECK(!flying(lead) && !lead->sky_drop && !trapped(x));
        CHECK(lost(x) > 0 && atk(x) == 2);
        CHECK(visible[0] && visible[2]);
    }

    /* a foe that protects (it goes first) is not lifted: the move fails and the lead asks for its command again */
    {
        lead = start_doubles(dev, MOVE_ID_SPLASH, MOVE_ID_PROTECT, MOVE_ID_SPLASH);
        pr_pokemon *x = run.bt.field[2];
        command(0, 2);
        command(1, 2);
        CHECK(!lead->sky_drop && !flying(lead) && !pr_sky_drop_carrier(&run.bt, x) && !trapped(x));
        CHECK(run.screen.kind == GC_SCREEN_COMMAND && run.screen.slot == 0);
    }

    /* a carrier that cannot make its second move (Truant: it loafs the turn after a move) lets go: the foe acts on the drop turn and nothing hit it */
    {
        start(dev, SPECIES_ID_SHUCKLE, MOVE_ID_SWORDS_DANCE, &foe);
        lead = make_player(0, SPECIES_ID_SLAKING, MOVE_ID_SKY_DROP);
        set_ability(lead, ABILITY_ID_TRUANT);
        {
            pr_engine scratch = {0};
            scratch.current = -1; scratch.n_levels = 1;
            pr_engine *old = run.bt.engine;
            run.bt.engine = &scratch;
            CHECK(pr_add_tag(&run.bt, &scratch, lead, BATTLER_TAG_TYPE_TRUANT, 1, 0, -1));
            run.bt.engine = old;
        }
        answer();
        CHECK(atk(foe) == 2 && lost(foe) == 0);
        CHECK(!lead->sky_drop && !flying(lead) && !trapped(foe));
    }

    /* Gust still hits a foe in the air, as it does one that flew up */
    {
        lead = start_doubles(dev, MOVE_ID_GUST, MOVE_ID_SWORDS_DANCE, MOVE_ID_SPLASH);
        pr_pokemon *x = run.bt.field[2];
        command(0, 2);
        command(1, 2);
        CHECK(pr_sky_drop_carrier(&run.bt, x) == lead);
        CHECK(lost(x) > 0);
    }

    /* the pin: the same turn, the Tackle hits the foe and the foe moves */
    {
        lead = start_doubles(0, MOVE_ID_TACKLE, MOVE_ID_SWORDS_DANCE, MOVE_ID_SWORDS_DANCE);
        pr_pokemon *x = run.bt.field[2];
        command(0, 2);
        command(1, 2);
        CHECK(lost(x) > 0 && atk(x) == 2 && !trapped(x));
    }

    /* the ally is not lifted: the move fails, nothing is carried */
    {
        lead = start_doubles(dev, MOVE_ID_SPLASH, MOVE_ID_SPLASH, MOVE_ID_SPLASH);
        pr_pokemon *partner = run.bt.field[1];
        command(0, 1);
        command(1, 1);
        CHECK(!lead->sky_drop && !flying(lead) && !pr_sky_drop_carrier(&run.bt, partner) && !trapped(partner));
        CHECK(lead->pp_used[0] == 1);
    }

    /* the label: the " (P)" goes with the bit, only this move's */
    const unsigned saved = pr_text_deviations;
    CHECK(!strcmp(move_label(MOVE_ID_SKY_DROP, 0), "Sky Drop (P)"));
    CHECK(!strcmp(move_label(MOVE_ID_SKY_DROP, PR_DEV_SKY_DROP), "Sky Drop"));
    CHECK(!strcmp(move_label(MOVE_ID_SKY_DROP, PR_DEV_PURSUIT | PR_DEV_UPROAR), "Sky Drop (P)"));
    CHECK(!strcmp(move_label(MOVE_ID_PURSUIT, PR_DEV_SKY_DROP), "Pursuit (P)"));
    pr_text_deviations = 0;
    start(dev, SPECIES_ID_SHUCKLE, MOVE_ID_SPLASH, &foe);                 /* a real run tells the text layer */
    CHECK(pr_text_deviations & PR_DEV_SKY_DROP);
    pr_text_deviations = saved;

    printf("Sky Drop deviation: %u checks passed\n", checks);
    return 0;
}

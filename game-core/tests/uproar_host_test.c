/* PR_DEV_UPROAR, a departure from the source pin (lorenzo, 2026-12-18): Uproar works as in the games. The user is locked into it for three uses
 * in a row (Outrage's lock, without the confusion at the end), every use wakes every sleeping Pokemon on the field, and while the uproar goes on
 * (the three uses, to the end of the third turn) nothing on the field falls asleep. The pin marks it partial ("Does not lock the user, does not
 * stop Pokemon from sleeping"): one use, no wake, no block.
 * A real run each time: the lead (a Machamp) has only the move under test, the foe is a Shuckle with a lot of HP and one move. */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run;
static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "uproar FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static void settle(gc_run *r) { gc_event ev; while (gc_run_next_event(r, &ev)) {} }

static void set_ability(pr_pokemon *p, int ability)
{
    p->base_ability = p->custom_ability = (int16_t)ability; p->ability_override = -1;
    pr_refresh_ability(p);
}

/* wave 1 of a fresh run: the lead is a Machamp with only `move` (slot 0), the foe a Shuckle with only `foe_move` */
static pr_pokemon *start(int move, int foe_move, unsigned deviations, pr_pokemon **foe_out)
{
    const char *why = NULL;
    gc_run_new(&run, GAME_MODES_CLASSIC, "shell-side-arm", 4242);
    gc_starter s[3] = {{.species = SPECIES_ID_BULBASAUR, .tera_type = -1, .moves = {MOVE_ID_TACKLE}},
                       {.species = SPECIES_ID_SQUIRTLE, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                       {.species = SPECIES_ID_CHARMANDER, .tera_type = -1, .moves = {MOVE_ID_SPLASH}}};
    for (int i = 0; i < 3; i++) memset(s[i].ivs, 15, sizeof s[i].ivs);
    CHECK(gc_run_set_starters(&run, s, 3, &why)); settle(&run);
    CHECK(run.bt.deviations & PR_DEV_UPROAR);                         /* game-core's real runs have it on */
    run.bt.deviations = deviations;

    gc_mon *m = &run.party[run.party_order[0]];
    gc_starter st = {.species = SPECIES_ID_MACHAMP, .tera_type = -1, .moves = {(uint16_t)move}};
    memset(st.ivs, 15, sizeof st.ivs);
    gc_mon_new_player(&run, m, &st, 50);
    pr_pokemon *p = &m->b;
    set_ability(p, ABILITY_ID_BALL_FETCH);
    pr_calculate_stats(&run.bt, p);
    p->hp = p->stats[STAT_HP];
    p->on_field = true; run.bt.field[0] = p; run.bt.party[0][0] = p;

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

static void fight(void)
{
    const char *why = NULL;
    gc_choice c = {GC_CH_FIGHT, 0, -1, 0};
    CHECK(gc_run_choose(&run, &c, &why));
    settle(&run);
}

static void push(pr_pokemon *p, int move, int result)
{
    pr_turn_move tm = {.move = (uint16_t)move, .use_mode = MOVE_USE_MODE_NORMAL, .result = (uint8_t)result};
    pr_push_move_history(p, tm);
}

/* the message layer's text for a move name: a tiny stand-in for the locale files (battle:x is just the move) */
static const char *fake_locale(void *ctx, const char *file, int fallback, size_t *len)
{
    (void)ctx;
    static const char battle[] = "{\"x\":\"{{moveName}}\"}";
    static const char move[] = "{\"rollout\":{\"name\":\"Rollout\"},\"outrage\":{\"name\":\"Outrage\"},\"uproar\":{\"name\":\"Uproar\"}}";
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
    const unsigned dev = PR_DEV_UPROAR;

    /* the lock, through a real turn: one choice, three uses in a row, the PP of one use, no confusion afterwards */
    {
        pr_pokemon *foe;
        pr_pokemon *lead = start(MOVE_ID_UPROAR, MOVE_ID_SPLASH, dev, &foe);
        const int32_t hp = foe->hp;
        fight();
        CHECK(lead->n_move_history == 3);
        for (int i = 0; i < 3; i++) {
            const pr_turn_move *h = pr_last_move(&run.bt, lead, i);
            CHECK(h && h->move == MOVE_ID_UPROAR && h->result == MOVE_RESULT_SUCCESS);
        }
        CHECK(lead->pp_used[0] == 1);
        CHECK(!pr_get_battler_tag(lead, BATTLER_TAG_TYPE_FRENZY));        /* the lock is gone ... */
        CHECK(!pr_get_battler_tag(lead, BATTLER_TAG_TYPE_CONFUSED));      /* ... and it did not confuse, as Outrage does */
        CHECK(foe->hp < hp);
        CHECK(gc_run_screen(&run)->kind == GC_SCREEN_COMMAND);            /* the fourth turn is the player's again */
    }
    /* the flag cleared is the pin: one use, no lock */
    {
        pr_pokemon *foe;
        pr_pokemon *lead = start(MOVE_ID_UPROAR, MOVE_ID_SPLASH, 0, &foe);
        fight();
        CHECK(lead->n_move_history == 1);
        CHECK(!pr_get_battler_tag(lead, BATTLER_TAG_TYPE_FRENZY));
    }
    /* another flag alone is the pin too */
    {
        pr_pokemon *foe;
        pr_pokemon *lead = start(MOVE_ID_UPROAR, MOVE_ID_SPLASH, PR_DEV_ROLLOUT | PR_DEV_CONVERSION_2, &foe);
        fight();
        CHECK(lead->n_move_history == 1);
    }
    /* a use that does not hit does not lock: the foe's Protect (+4) stops the first one */
    {
        pr_pokemon *foe;
        pr_pokemon *lead = start(MOVE_ID_UPROAR, MOVE_ID_PROTECT, dev, &foe);
        fight();
        CHECK(lead->n_move_history == 1);
        CHECK(!pr_get_battler_tag(lead, BATTLER_TAG_TYPE_FRENZY));
    }
    /* a Ghost takes nothing from a Normal move: no hit, no lock */
    {
        pr_pokemon *foe;
        pr_pokemon *lead = start(MOVE_ID_UPROAR, MOVE_ID_SPLASH, dev, &foe);
        foe->species = SPECIES_ID_GASTLY;
        gc_mon_recalc(&run, &run.enemy[gc_enemy_active_index(&run)]);
        set_ability(foe, ABILITY_ID_BALL_FETCH);
        foe->stats[STAT_HP] = 1000000; foe->hp = foe->stats[STAT_HP];
        fight();
        CHECK(lead->n_move_history == 1);
        CHECK(!pr_get_battler_tag(lead, BATTLER_TAG_TYPE_FRENZY));
    }
    /* the lock a user gets is its own, sourced from the move, for three uses; a repeat leaves the count alone; other moves never lock */
    {
        pr_pokemon *foe;
        pr_pokemon *lead = start(MOVE_ID_UPROAR, MOVE_ID_SPLASH, dev, &foe);
        pr_engine scratch = {0}; scratch.current = -1; scratch.n_levels = 1;
        pr_engine *old = run.bt.engine; run.bt.engine = &scratch;
        pr_apply_move_lock(&run.bt, &scratch, lead, MOVE_ID_UPROAR);
        const pr_battler_tag *t = pr_get_battler_tag(lead, BATTLER_TAG_TYPE_FRENZY);
        CHECK(t && t->source_move == MOVE_ID_UPROAR && t->turn_count == 3);
        pr_apply_move_lock(&run.bt, &scratch, lead, MOVE_ID_UPROAR);
        t = pr_get_battler_tag(lead, BATTLER_TAG_TYPE_FRENZY);
        CHECK(t && t->turn_count == 3);
        pr_remove_tag(&run.bt, &scratch, lead, BATTLER_TAG_TYPE_FRENZY);
        pr_apply_move_lock(&run.bt, &scratch, lead, MOVE_ID_TACKLE);
        CHECK(!pr_get_battler_tag(lead, BATTLER_TAG_TYPE_FRENZY));
        run.bt.deviations = 0;                                            /* the flag cleared: no lock, whatever the move */
        pr_apply_move_lock(&run.bt, &scratch, lead, MOVE_ID_UPROAR);
        CHECK(!pr_get_battler_tag(lead, BATTLER_TAG_TYPE_FRENZY));
        run.bt.engine = old;
    }

    /* nothing falls asleep during the uproar: the foe (slower) puts Spore on the lead every turn, and the lead stays up through all three uses,
     * the last one's turn included; the pin: the first Spore puts it to sleep */
    {
        pr_pokemon *foe;
        pr_pokemon *lead = start(MOVE_ID_UPROAR, MOVE_ID_SPORE, dev, &foe);
        CHECK(lead->stats[STAT_SPD] > foe->stats[STAT_SPD]);              /* Uproar comes first, so the lock is there when the Spore lands */
        fight();
        CHECK(lead->n_move_history == 3);
        CHECK(lead->status == STATUS_EFFECT_NONE);
        CHECK(foe->pp_used[0] == 3);                                      /* it tried every turn, the third one after Uproar's last use too */
        CHECK(gc_run_screen(&run)->kind == GC_SCREEN_COMMAND);
    }
    {
        pr_pokemon *foe;
        pr_pokemon *lead = start(MOVE_ID_UPROAR, MOVE_ID_SPORE, 0, &foe);
        fight();
        CHECK(lead->status == STATUS_EFFECT_SLEEP);
    }

    /* every use wakes a sleeper: the foe was asleep when Uproar came (the pin leaves it so) */
    {
        pr_pokemon *foe;
        pr_pokemon *lead = start(MOVE_ID_UPROAR, MOVE_ID_SPLASH, dev, &foe);
        foe->status = STATUS_EFFECT_SLEEP; foe->status_sleep_turns = 5;
        fight();
        CHECK(foe->status == STATUS_EFFECT_NONE);
        CHECK(lead->n_move_history == 3);
    }
    {
        pr_pokemon *foe;
        start(MOVE_ID_UPROAR, MOVE_ID_SPLASH, 0, &foe);
        foe->status = STATUS_EFFECT_SLEEP; foe->status_sleep_turns = 5;
        fight();
        CHECK(foe->status == STATUS_EFFECT_SLEEP);
    }
    /* ... Uproar's use only: a Tackle leaves the sleeper be */
    {
        pr_pokemon *foe;
        start(MOVE_ID_TACKLE, MOVE_ID_SPLASH, dev, &foe);
        foe->status = STATUS_EFFECT_SLEEP; foe->status_sleep_turns = 5;
        fight();
        CHECK(foe->status == STATUS_EFFECT_SLEEP);
    }
    /* ... and only a sleeper: another status is not cured */
    {
        pr_pokemon *foe;
        start(MOVE_ID_UPROAR, MOVE_ID_SPLASH, dev, &foe);
        foe->status = STATUS_EFFECT_BURN;
        fight();
        CHECK(foe->status == STATUS_EFFECT_BURN);
    }

    /* the wake itself, all four slots (a scratch engine: the cure only queues its message) */
    {
        pr_pokemon *foe;
        pr_pokemon *lead = start(MOVE_ID_UPROAR, MOVE_ID_SPLASH, dev, &foe);
        static pr_pokemon extra[2];
        memcpy(&extra[0], lead, sizeof extra[0]);
        memcpy(&extra[1], foe, sizeof extra[1]);
        pr_pokemon *slots[4] = {lead, &extra[0], foe, &extra[1]};
        pr_engine scratch = {0}; scratch.current = -1; scratch.n_levels = 1;
        pr_engine *old = run.bt.engine; run.bt.engine = &scratch;
        for (int i = 0; i < 4; i++) {
            run.bt.field[i] = slots[i];
            slots[i]->hp = slots[i]->stats[STAT_HP];
            slots[i]->status = STATUS_EFFECT_SLEEP; slots[i]->status_sleep_turns = 4;
        }
        slots[3]->status = STATUS_EFFECT_PARALYSIS;                       /* not asleep: left alone */
        pr_uproar_wake(&run.bt, &scratch);
        CHECK(slots[0]->status == STATUS_EFFECT_NONE);
        CHECK(slots[1]->status == STATUS_EFFECT_NONE);
        CHECK(slots[2]->status == STATUS_EFFECT_NONE);
        CHECK(slots[3]->status == STATUS_EFFECT_PARALYSIS);
        slots[1]->status = STATUS_EFFECT_SLEEP; slots[1]->hp = 0;         /* a fainted one is not woken */
        pr_uproar_wake(&run.bt, &scratch);
        CHECK(slots[1]->status == STATUS_EFFECT_SLEEP);
        run.bt.engine = old;
    }

    /* when the uproar is on: the lock, or a successful use this turn (the third use takes the lock with it), a living user, the flag set */
    {
        pr_pokemon *foe;
        pr_pokemon *lead = start(MOVE_ID_UPROAR, MOVE_ID_SPLASH, dev, &foe);
        pr_engine scratch = {0}; scratch.current = -1; scratch.n_levels = 1;
        pr_engine *old = run.bt.engine; run.bt.engine = &scratch;
        CHECK(!pr_uproar_active(&run.bt));
        CHECK(pr_can_set_status(&run.bt, &scratch, foe, STATUS_EFFECT_SLEEP, true, false, lead, false));

        pr_add_tag(&run.bt, &scratch, lead, BATTLER_TAG_TYPE_FRENZY, 3, MOVE_ID_OUTRAGE, (int64_t)lead->id);
        CHECK(!pr_uproar_active(&run.bt));                                /* Outrage's lock is no uproar */
        pr_remove_tag(&run.bt, &scratch, lead, BATTLER_TAG_TYPE_FRENZY);

        pr_add_tag(&run.bt, &scratch, foe, BATTLER_TAG_TYPE_FRENZY, 3, MOVE_ID_UPROAR, (int64_t)foe->id);   /* the foe's, not the lead's */
        CHECK(pr_uproar_active(&run.bt));
        CHECK(!pr_can_set_status(&run.bt, &scratch, lead, STATUS_EFFECT_SLEEP, true, false, foe, false));
        CHECK(!pr_can_set_status(&run.bt, &scratch, foe, STATUS_EFFECT_SLEEP, true, false, lead, false));   /* the user itself too */
        CHECK(!pr_can_set_status(&run.bt, &scratch, lead, STATUS_EFFECT_SLEEP, true, true, NULL, false));   /* Rest (override) and self-inflicted */
        CHECK(pr_can_set_status(&run.bt, &scratch, lead, STATUS_EFFECT_BURN, true, false, foe, false));     /* only sleep */
        CHECK(pr_can_set_status(&run.bt, &scratch, lead, STATUS_EFFECT_PARALYSIS, true, false, foe, false));
        run.bt.deviations = 0;
        CHECK(!pr_uproar_active(&run.bt));                                /* the pin has none */
        CHECK(pr_can_set_status(&run.bt, &scratch, lead, STATUS_EFFECT_SLEEP, true, false, foe, false));
        run.bt.deviations = dev;
        foe->hp = 0;
        CHECK(!pr_uproar_active(&run.bt));                                /* a fainted user ends it */
        foe->hp = foe->stats[STAT_HP];
        pr_remove_tag(&run.bt, &scratch, foe, BATTLER_TAG_TYPE_FRENZY);
        CHECK(!pr_uproar_active(&run.bt));

        /* no lock any more, but the Uproar went off this turn */
        push(lead, MOVE_ID_UPROAR, MOVE_RESULT_SUCCESS);
        lead->acted = false;
        CHECK(!pr_uproar_active(&run.bt));                                /* last turn's use does not count */
        lead->acted = true;
        CHECK(pr_uproar_active(&run.bt));
        CHECK(!pr_can_set_status(&run.bt, &scratch, foe, STATUS_EFFECT_SLEEP, true, false, lead, false));
        push(lead, MOVE_ID_UPROAR, MOVE_RESULT_MISS);
        CHECK(!pr_uproar_active(&run.bt));                                /* a use that missed is not one */
        push(lead, MOVE_ID_TACKLE, MOVE_RESULT_SUCCESS);
        CHECK(!pr_uproar_active(&run.bt));
        run.bt.engine = old;
    }

    /* Outrage's own lock is untouched: it still confuses when it runs its course */
    {
        pr_pokemon *foe;
        pr_pokemon *lead = start(MOVE_ID_OUTRAGE, MOVE_ID_SPLASH, PR_DEV_UPROAR, &foe);
        fight();
        CHECK(lead->n_move_history >= 2 && lead->n_move_history <= 3);
        CHECK(pr_get_battler_tag(lead, BATTLER_TAG_TYPE_CONFUSED));
    }

    /* the (P) the pin puts after the name goes with the departure, and only then */
    const unsigned saved = pr_text_deviations;
    CHECK(!strcmp(move_label(MOVE_ID_UPROAR, 0), "Uproar (P)"));
    CHECK(!strcmp(move_label(MOVE_ID_UPROAR, PR_DEV_UPROAR), "Uproar"));
    CHECK(!strcmp(move_label(MOVE_ID_UPROAR, PR_DEV_ROLLOUT | PR_DEV_CONVERSION_2 | PR_DEV_TERA_MOVE_CATEGORY), "Uproar (P)"));
    CHECK(!strcmp(move_label(MOVE_ID_ROLLOUT, PR_DEV_UPROAR), "Rollout (P)"));    /* Rollout has its own */
    CHECK(!strcmp(move_label(MOVE_ID_OUTRAGE, 0), "Outrage"));
    pr_text_deviations = 0;
    start(MOVE_ID_UPROAR, MOVE_ID_SPLASH, 0, NULL);
    CHECK(pr_text_deviations & PR_DEV_UPROAR);                        /* a real run tells the text layer */
    pr_text_deviations = saved;

    printf("Uproar deviation: %u checks passed\n", checks);
    return 0;
}

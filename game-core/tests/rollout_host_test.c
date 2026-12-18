/* PR_DEV_ROLLOUT, a departure from the source pin (lorenzo, 2026-12-18): Rollout and Ice Ball lock the user into the move for five uses in a
 * row, and their power is 30 doubled for every use of the chain with Defense Curl a flat x2 as long as the user has used it since it came in,
 * as in the games. The pin marks both partial ("Does not lock the user, also does not increase damage properly"): nothing locks them, and a
 * Defense Curl counts as a step of the chain, so a Defense Curl before five Rollouts sends the fifth back to 30.
 * A real run each time: the lead (a Machamp) has only the move and Defense Curl, the foe is a Shuckle with a lot of HP. */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run;
static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "rollout FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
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
    CHECK(run.bt.deviations & PR_DEV_ROLLOUT);                        /* game-core's real runs have it on */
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

static double power(pr_pokemon *user, pr_pokemon *foe, int move) { return pr_calculate_battle_power(&run.bt, user, foe, move, true); }

/* the move's power when `before` earlier uses (all successes) precede the one being used, optionally after a Defense Curl, and `between` other moves
 * in between the two (a Tackle each) */
static double chain_power(int move, int before, bool curl, int between, unsigned deviations)
{
    pr_pokemon *foe;
    pr_pokemon *lead = start(move, MOVE_ID_SPLASH, deviations, &foe);
    if (curl) push(lead, MOVE_ID_DEFENSE_CURL, MOVE_RESULT_SUCCESS);
    for (int i = 0; i < between; i++) push(lead, MOVE_ID_TACKLE, MOVE_RESULT_SUCCESS);
    for (int i = 0; i < before + 1; i++) push(lead, move, MOVE_RESULT_SUCCESS);   /* the last one is the use being made */
    return power(lead, foe, move);
}

/* the message layer's text for a move name: a tiny stand-in for the locale files (battle:x is just the move) */
static const char *fake_locale(void *ctx, const char *file, int fallback, size_t *len)
{
    (void)ctx;
    static const char battle[] = "{\"x\":\"{{moveName}}\"}";
    static const char move[] = "{\"rollout\":{\"name\":\"Rollout\"},\"iceBall\":{\"name\":\"Ice Ball\"},\"outrage\":{\"name\":\"Outrage\"},\"uproar\":{\"name\":\"Uproar\"}}";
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
    const int moves[2] = {MOVE_ID_ROLLOUT, MOVE_ID_ICE_BALL};
    for (int mi = 0; mi < 2; mi++) {
        const int mv = moves[mi];
        const unsigned dev = PR_DEV_ROLLOUT;

        /* the power chain: 30, 60, 120, 240, 480, then back to 30 */
        for (int before = 0; before <= 6; before++) {
            const double expect = before >= 5 ? 30 : 30 * (double)(1 << before);
            CHECK(chain_power(mv, before, false, 0, dev) == expect);
            CHECK(chain_power(mv, before, false, 0, 0) == expect);        /* with no Defense Curl the pin is the same */
        }
        /* a Tackle in the middle ends the chain */
        {
            pr_pokemon *foe;
            pr_pokemon *lead = start(mv, MOVE_ID_SPLASH, dev, &foe);
            push(lead, mv, MOVE_RESULT_SUCCESS); push(lead, mv, MOVE_RESULT_SUCCESS); push(lead, MOVE_ID_TACKLE, MOVE_RESULT_SUCCESS);
            push(lead, mv, MOVE_RESULT_SUCCESS);
            CHECK(power(lead, foe, mv) == 30);
        }

        /* Defense Curl: a flat x2 for the whole chain, the fifth use included (the pin sends it back to 30), and it outlasts other moves */
        for (int before = 0; before <= 4; before++)
            CHECK(chain_power(mv, before, true, 0, dev) == 2 * 30 * (double)(1 << before));
        CHECK(chain_power(mv, 5, true, 0, dev) == 30 * 2);                /* a sixth use after a Defense Curl is the new chain, still doubled */
        CHECK(chain_power(mv, 0, true, 3, dev) == 60);                    /* Defense Curl, three Tackles, then Rollout: the Curl still counts */
        CHECK(chain_power(mv, 2, true, 1, dev) == 2 * 30 * 4);
        CHECK(chain_power(mv, 3, true, 0, 0) == 30 * 16);                 /* the pin: the Curl is one more step of the chain, so 480 comes one use early ... */
        CHECK(chain_power(mv, 4, true, 0, 0) == 30);                      /* ... and the fifth use after a Curl is back to 30 (the bug) */
        CHECK(chain_power(mv, 0, true, 3, 0) == 30);                      /* ... and a Tackle in between loses the Curl altogether */
        CHECK(chain_power(mv, 0, true, 0, 0) == 60);

        /* a use that missed or failed ends the chain too */
        {
            pr_pokemon *foe;
            pr_pokemon *lead = start(mv, MOVE_ID_SPLASH, dev, &foe);
            push(lead, mv, MOVE_RESULT_SUCCESS); push(lead, mv, MOVE_RESULT_MISS); push(lead, mv, MOVE_RESULT_SUCCESS);
            CHECK(power(lead, foe, mv) == 30);
        }

        /* the lock itself, through a real turn: one choice, five uses in a row, the PP of one use, no confusion afterwards */
        {
            pr_pokemon *foe;
            pr_pokemon *lead = start(mv, MOVE_ID_SPLASH, dev, &foe);
            const int32_t hp = foe->hp;
            fight();
            CHECK(lead->n_move_history == 5);
            for (int i = 0; i < 5; i++) {
                const pr_turn_move *h = pr_last_move(&run.bt, lead, i);
                CHECK(h && h->move == mv && h->result == MOVE_RESULT_SUCCESS);
            }
            CHECK(lead->pp_used[0] == 1);
            CHECK(!pr_get_battler_tag(lead, BATTLER_TAG_TYPE_FRENZY));    /* the lock is gone ... */
            CHECK(!pr_get_battler_tag(lead, BATTLER_TAG_TYPE_CONFUSED));  /* ... and it did not confuse, as Outrage does */
            CHECK(foe->hp < hp);
            CHECK(gc_run_screen(&run)->kind == GC_SCREEN_COMMAND);        /* the sixth turn is the player's again */
        }
        /* the flag cleared is the pin: one use, no lock */
        {
            pr_pokemon *foe;
            pr_pokemon *lead = start(mv, MOVE_ID_SPLASH, 0, &foe);
            fight();
            CHECK(lead->n_move_history == 1);
            CHECK(!pr_get_battler_tag(lead, BATTLER_TAG_TYPE_FRENZY));
        }
        /* a use that does not hit does not lock: the foe's Protect (+4) stops the first one */
        {
            pr_pokemon *foe;
            pr_pokemon *lead = start(mv, MOVE_ID_PROTECT, dev, &foe);
            fight();
            CHECK(lead->n_move_history == 1);
            CHECK(!pr_get_battler_tag(lead, BATTLER_TAG_TYPE_FRENZY));
        }
        /* the lock a user gets is its own, sourced from the move, for five uses; asleep it gets none (Sleep Talk calling it) */
        {
            pr_pokemon *foe;
            pr_pokemon *lead = start(mv, MOVE_ID_SPLASH, dev, &foe);
            pr_engine scratch = {0}; scratch.current = -1; scratch.n_levels = 1;
            pr_engine *old = run.bt.engine; run.bt.engine = &scratch;
            lead->status = STATUS_EFFECT_SLEEP;
            pr_apply_move_lock(&run.bt, &scratch, lead, mv);
            CHECK(!pr_get_battler_tag(lead, BATTLER_TAG_TYPE_FRENZY));
            lead->status = STATUS_EFFECT_NONE;
            pr_apply_move_lock(&run.bt, &scratch, lead, mv);
            const pr_battler_tag *t = pr_get_battler_tag(lead, BATTLER_TAG_TYPE_FRENZY);
            CHECK(t && t->source_move == mv && t->turn_count == 5);
            pr_apply_move_lock(&run.bt, &scratch, lead, mv);              /* a repeat use leaves the count alone */
            t = pr_get_battler_tag(lead, BATTLER_TAG_TYPE_FRENZY);
            CHECK(t && t->turn_count == 5);
            pr_apply_move_lock(&run.bt, &scratch, lead, MOVE_ID_TACKLE);  /* other moves never lock */
            run.bt.engine = old;
        }
    }

    /* Outrage's own lock is untouched: it still confuses when it runs its course */
    {
        pr_pokemon *foe;
        pr_pokemon *lead = start(MOVE_ID_OUTRAGE, MOVE_ID_SPLASH, PR_DEV_ROLLOUT, &foe);
        fight();
        CHECK(lead->n_move_history >= 2 && lead->n_move_history <= 3);
        CHECK(pr_get_battler_tag(lead, BATTLER_TAG_TYPE_CONFUSED));
    }

    /* the (P) the pin puts after the names goes with the departure, and only then */
    const unsigned saved = pr_text_deviations;
    CHECK(!strcmp(move_label(MOVE_ID_ROLLOUT, 0), "Rollout (P)"));
    CHECK(!strcmp(move_label(MOVE_ID_ROLLOUT, PR_DEV_ROLLOUT), "Rollout"));
    CHECK(!strcmp(move_label(MOVE_ID_ICE_BALL, 0), "Ice Ball (P)"));
    CHECK(!strcmp(move_label(MOVE_ID_ICE_BALL, PR_DEV_ROLLOUT), "Ice Ball"));
    CHECK(!strcmp(move_label(MOVE_ID_ICE_BALL, PR_DEV_CONVERSION_2 | PR_DEV_TERA_MOVE_CATEGORY), "Ice Ball (P)"));
    CHECK(!strcmp(move_label(MOVE_ID_UPROAR, PR_DEV_ROLLOUT), "Uproar (P)"));      /* Uproar has its own */
    CHECK(!strcmp(move_label(MOVE_ID_OUTRAGE, 0), "Outrage"));
    pr_text_deviations = 0;
    start(MOVE_ID_ROLLOUT, MOVE_ID_SPLASH, 0, NULL);
    CHECK(pr_text_deviations & PR_DEV_ROLLOUT);                       /* a real run tells the text layer */
    pr_text_deviations = saved;

    printf("Rollout and Ice Ball deviation: %u checks passed\n", checks);
    return 0;
}

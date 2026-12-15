/* Rules fixes of upstream 1.12.3.0 that the doubles differential reaches rarely or not at all: hand-worked expectations from the upstream
 * source (the tools/rules-fixes-overlay-1.12.3.0.patch commits named at each case). The differential (tools/doublesdiff.sh) covers the rest. */
#include "pr/engine.h"
#include <stdio.h>
#include <string.h>

static pr_battle bt;
static pr_engine e;
static pr_pokemon mons[4];              /* 0 player, 1 player ally, 2 enemy, 3 enemy ally */
static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; fprintf(stderr, "line %d: %s\n", __LINE__, #c); } } while (0)

static void setup(void)
{
    memset(&bt, 0, sizeof bt); memset(&e, 0, sizeof e); memset(mons, 0, sizeof mons);
    bt.engine = &e; e.current = -1; e.n_levels = 1; bt.wave_index = 1; bt.game_mode = GAME_MODES_CLASSIC; bt.ignoring_effect_source = -1;
    bt.rng_live = bt.battle_rng_live = true; bt.double_battle = true;
    for (int k = 0; k < 4; k++) {
        pr_pokemon *p = &mons[k];
        p->id = (uint32_t)(k + 1); p->species = SPECIES_ID_BULBASAUR; p->level = 50; p->hp = p->stats[STAT_HP] = 100;
        for (int s = 1; s < 6; s++) p->stats[s] = 100;
        p->is_player = k < 2; p->on_field = true; p->ability_override = -1; p->added_type = -1; p->tera_type = -1;
        p->ability = p->base_ability = ABILITY_ID_BALL_FETCH; p->custom_ability = p->ability; p->custom_passive = -1;
        bt.field[k] = p; bt.party[k / 2][k % 2] = p; bt.n_party[k / 2] = (k % 2) + 1;
    }
}

static void say(pr_pokemon *p, int move, int result)
{
    pr_push_move_history(p, (pr_turn_move){.move = move, .result = result, .use_mode = MOVE_USE_MODE_NORMAL});
}

static int stage_at_observer = 99, tags_at_observer = 99;
static void observe(const pr_battle *b, const pr_faint_note *note, void *ctx)
{
    (void)b; (void)ctx;
    stage_at_observer = note->fainted->stat_stages[STAT_ATK - 1];
    tags_at_observer = note->fainted->n_tags;
}
static int messages_with(const char *key)
{
    int found = 0;
    for (int k = 0; k < PR_MAX_PHASES; k++)
        if (e.used[k] && e.pool[k].type == PH_MESSAGE && e.pool[k].msg.key && !strcmp(e.pool[k].msg.key, key)) found++;
    return found;
}

int main(void)
{
    pr_closures_init();
    bool unknown;

    /* Sketch (f7e8c9a15): fails while the user is transformed */
    setup();
    mons[0].moves[0] = MOVE_ID_SKETCH; mons[0].n_moves = 1;
    say(&mons[2], MOVE_ID_TACKLE, MOVE_RESULT_SUCCESS);
    CHECK(pr_move_apply_conditions(&bt, MOVE_ID_SKETCH, &mons[0], &mons[2], 0));
    mons[0].transformed = true;
    CHECK(!pr_move_apply_conditions(&bt, MOVE_ID_SKETCH, &mons[0], &mons[2], 0));

    /* No Retreat (9aa2eddce): fails once it has succeeded since the Pokemon came in, however old that is; a failed use does not count */
    setup();
    CHECK(pr_move_apply_conditions(&bt, MOVE_ID_NO_RETREAT, &mons[0], &mons[0], 2));
    say(&mons[0], MOVE_ID_NO_RETREAT, MOVE_RESULT_FAIL);
    CHECK(pr_move_apply_conditions(&bt, MOVE_ID_NO_RETREAT, &mons[0], &mons[0], 2));
    say(&mons[0], MOVE_ID_NO_RETREAT, MOVE_RESULT_SUCCESS);
    CHECK(!pr_move_apply_conditions(&bt, MOVE_ID_NO_RETREAT, &mons[0], &mons[0], 2));
    for (int i = 0; i < 12; i++) say(&mons[0], MOVE_ID_TACKLE, MOVE_RESULT_SUCCESS);       /* older than the kept entries */
    bt.n_unported = 0;
    CHECK(!pr_move_apply_conditions(&bt, MOVE_ID_NO_RETREAT, &mons[0], &mons[0], 2) && !bt.n_unported);
    CHECK(pr_history_no_retreat_success(&bt, &mons[0], &unknown) && !unknown);
    pr_reset_summon_data(&mons[0]);                                                             /* a new summon starts over */
    CHECK(pr_move_apply_conditions(&bt, MOVE_ID_NO_RETREAT, &mons[0], &mons[0], 2));
    /* a long history from an older save has no summary of its past: reported, not guessed */
    memset(&mons[1], 0, sizeof mons[1]); mons[1].n_move_history = 12; mons[1].history_all_known = 3;
    bt.n_unported = 0;
    CHECK(!pr_history_no_retreat_success(&bt, &mons[1], &unknown) && unknown && bt.n_unported);
    mons[1].history_all_known = 7;
    bt.n_unported = 0; mons[1].history_serial = 12;
    CHECK(!pr_history_no_retreat_success(&bt, &mons[1], &unknown) && !unknown && !bt.n_unported);

    /* Captivate (7f817af57): the move fails only when no opponent on the field is of the opposite gender */
    setup();
    mons[0].gender = 0; mons[2].gender = 0; mons[3].gender = -1;
    CHECK(!pr_move_apply_conditions(&bt, MOVE_ID_CAPTIVATE, &mons[0], &mons[2], 0));
    mons[3].gender = 1;
    CHECK(pr_move_apply_conditions(&bt, MOVE_ID_CAPTIVATE, &mons[0], &mons[2], 0));
    mons[3].hp = 0;                                                                              /* a fainted opponent is not an opponent */
    CHECK(!pr_move_apply_conditions(&bt, MOVE_ID_CAPTIVATE, &mons[0], &mons[2], 0));
    mons[3].hp = 100; mons[0].gender = -1;
    CHECK(!pr_move_apply_conditions(&bt, MOVE_ID_CAPTIVATE, &mons[0], &mons[2], 0));

    /* Gorilla Tactics (c499aebc7): the Attack x1.5 is the ability's, so it counts before any move and leaves with the ability, not the summon stats */
    setup();
    mons[0].ability = mons[0].base_ability = ABILITY_ID_GORILLA_TACTICS;
    CHECK(pr_get_effective_stat(&bt, &mons[0], STAT_ATK, NULL, -1, false, false) == 150);
    say(&mons[0], MOVE_ID_TACKLE, MOVE_RESULT_SUCCESS);
    CHECK(pr_add_tag(&bt, &e, &mons[0], BATTLER_TAG_TYPE_GORILLA_TACTICS, 0, 0, -1));
    CHECK(pr_get_battler_tag(&mons[0], BATTLER_TAG_TYPE_GORILLA_TACTICS) && mons[0].summon_stats[STAT_ATK] == 0);
    CHECK(pr_get_effective_stat(&bt, &mons[0], STAT_ATK, NULL, -1, false, false) == 150);       /* not 225 */
    pr_set_temp_ability(&bt, &mons[0], ABILITY_ID_INSOMNIA);                                       /* losing the ability removes the lock */
    CHECK(!pr_get_battler_tag(&mons[0], BATTLER_TAG_TYPE_GORILLA_TACTICS));
    CHECK(pr_get_effective_stat(&bt, &mons[0], STAT_ATK, NULL, -1, false, false) == 100);

    /* Protosynthesis / Quark Drive (13f2d8b98): the boost does not count when the stat is read without abilities */
    setup();
    mons[0].n_tags = 1; mons[0].tags[0].type = BATTLER_TAG_TYPE_PROTOSYNTHESIS; mons[0].tags[0].stat = STAT_ATK; mons[0].tags[0].multiplier = 1.3;
    CHECK(pr_get_effective_stat(&bt, &mons[0], STAT_ATK, NULL, -1, false, false) == 130);
    pr_stat_params sp = {.move = -1, .ignore_ability = true, .simulated = true};
    CHECK(pr_get_effective_stat_p(&bt, &mons[0], STAT_ATK, &sp) == 100);

    /* a Pokemon that leaves the field ends Fusion Flare's and Bolt's search of the last turn (fef147ee7): the doubled power needs the partner on the field */
    setup();
    say(&mons[1], MOVE_ID_FUSION_BOLT, MOVE_RESULT_SUCCESS);
    pr_record_turn_order(&bt, mons[1].id); pr_record_turn_order(&bt, mons[0].id);
    {
        double power = 1; pr_apply_variable_power(&bt, &mons[0], &mons[2], MOVE_ID_FUSION_FLARE, &power);
        CHECK(power == 2);
        mons[1].on_field = false; power = 1; pr_apply_variable_power(&bt, &mons[0], &mons[2], MOVE_ID_FUSION_FLARE, &power);
        CHECK(power == 1);
    }

    /* post-faint abilities (74b3c9f36): the summon data (stat stages here, a Skill Swap's ability) is still there when the knock-out abilities run,
     * and when the faint is announced; it is reset after them */
    setup();
    mons[2].ability = mons[2].base_ability = ABILITY_ID_BALL_FETCH;
    mons[3].ability = mons[3].base_ability = ABILITY_ID_RECEIVER;
    mons[2].stat_stages[STAT_ATK - 1] = 3;
    pr_set_temp_ability(&bt, &mons[2], ABILITY_ID_PRESSURE);                                       /* what a Skill Swap leaves */
    mons[2].hp = 0;
    mons[2].n_tags = 1; mons[2].tags[0].type = BATTLER_TAG_TYPE_TAUNT;                              /* its removal would be told if the tag were still there */
    bt.faint_observer = observe; stage_at_observer = tags_at_observer = 99;
    {
        int ph = pr_phase_new(&e, PH_FAINT, 2);
        e.pool[ph].prevent_instant_revive = true; e.pool[ph].source = -1; e.current = ph;
        pr_phase_run(&bt, &e, ph);
    }
    CHECK(stage_at_observer == 3 && tags_at_observer == 1);
    CHECK(messages_with("battlerTags:tauntOnRemove") == 0 && mons[2].n_tags == 0);
    CHECK(mons[3].ability == ABILITY_ID_PRESSURE);                                                  /* Receiver took what it was, not the natural one */
    CHECK(mons[2].stat_stages[STAT_ATK - 1] == 0 && mons[2].ability == ABILITY_ID_BALL_FETCH);     /* the reset came after */

    printf("Rules fixes host: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

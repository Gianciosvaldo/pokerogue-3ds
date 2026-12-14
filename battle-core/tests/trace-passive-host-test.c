/* Trace as a passive without upstream: what the differential leaves out (it avoids the cases upstream copies without end) and the summon data reset.
 * Hand-worked expectations from upstream 1.12.3.0 (a47918151): Pokemon.getPassiveAbility reads summonData.passiveAbility first and only when truthy;
 * PostSummonCopyAbilityAbAttr copies the target's passive when it is itself the passive and the target has one, else the target's ability. */
#include "pr/engine.h"
#include <stdio.h>
#include <string.h>

static pr_battle bt;
static pr_engine e;
static pr_pokemon user, foe;
static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; fprintf(stderr, "line %d: %s\n", __LINE__, #c); } } while (0)

static void setup(uint16_t ability, uint16_t passive, bool passive_on, uint16_t foe_ability, uint16_t foe_passive, bool foe_passive_on)
{
    memset(&bt, 0, sizeof bt); memset(&e, 0, sizeof e); memset(&user, 0, sizeof user); memset(&foe, 0, sizeof foe);
    bt.engine = &e; e.current = -1; e.n_levels = 1; bt.wave_index = 1; bt.game_mode = GAME_MODES_CLASSIC; bt.ignoring_effect_source = -1;
    bt.rng_live = bt.battle_rng_live = true;
    pr_pokemon *m[2] = {&user, &foe};
    for (int k = 0; k < 2; k++) {
        pr_pokemon *p = m[k];
        p->id = (uint32_t)(k + 1); p->species = SPECIES_ID_BULBASAUR; p->level = 50; p->hp = p->stats[STAT_HP] = 100;
        p->is_player = k == 0; p->on_field = true; p->ability_override = -1; p->added_type = -1; p->tera_type = -1;
        p->ability = p->base_ability = k ? foe_ability : ability;
        p->custom_ability = p->ability;
        p->custom_passive = (int16_t)(k ? foe_passive : passive);
        p->passive_flag = k ? foe_passive_on : passive_on;
        p->passive = p->passive_flag ? (uint16_t)p->custom_passive : 0;
        bt.party[k][0] = bt.field[k * 2] = p; bt.n_party[k] = 1;
    }
}
static void summon(void)
{
    pr_ab_params pp = {.pokemon = &user, .move = -1};
    pr_apply_ab_attrs(&bt, PR_AC_PostSummonAbAttr, &pp);
}

int main(void)
{
    pr_closures_init();

    /* Trace as the passive copies the foe's passive, and the ability stays */
    setup(ABILITY_ID_BALL_FETCH, ABILITY_ID_TRACE, true, ABILITY_ID_PRESSURE, ABILITY_ID_MOLD_BREAKER, true);
    summon();
    CHECK(user.passive == ABILITY_ID_MOLD_BREAKER && user.passive_override == ABILITY_ID_MOLD_BREAKER);
    CHECK(pr_get_passive_ability(&user) == ABILITY_ID_MOLD_BREAKER && user.ability == ABILITY_ID_BALL_FETCH);
    CHECK(user.custom_passive == ABILITY_ID_TRACE);                       /* customPokemonData is not touched */
    CHECK(foe.passive == ABILITY_ID_MOLD_BREAKER && foe.ability == ABILITY_ID_PRESSURE);

    /* the ability bar names the passive as it is when the phase is made */
    {
        pr_battle b2 = bt; pr_engine e2; memset(&e2, 0, sizeof e2); e2.current = -1; e2.n_levels = 1; b2.engine = &e2;
        pr_queue_ability_display(&b2, &e2, &user, true, true);
        int found = -1;
        for (int k = 0; k < PR_MAX_PHASES; k++) if (e2.used[k] && e2.pool[k].type == PH_SHOW_ABILITY) found = e2.pool[k].anim;
        CHECK(found == ABILITY_ID_MOLD_BREAKER);
    }

    /* the summon data reset gives the natural passive back, and clears the field that held the copy */
    pr_reset_summon_data(&user);
    CHECK(user.passive_override == 0 && user.passive == ABILITY_ID_TRACE && pr_get_passive_ability(&user) == ABILITY_ID_TRACE);

    /* the foe's passive is not enabled: its ability is copied */
    setup(ABILITY_ID_BALL_FETCH, ABILITY_ID_TRACE, true, ABILITY_ID_PRESSURE, ABILITY_ID_MOLD_BREAKER, false);
    summon();
    CHECK(user.passive == ABILITY_ID_PRESSURE && pr_get_passive_ability(&user) == ABILITY_ID_PRESSURE && user.ability == ABILITY_ID_BALL_FETCH);

    /* Trace as the ability copies the foe's ability, not its passive */
    setup(ABILITY_ID_TRACE, ABILITY_ID_BALL_FETCH, false, ABILITY_ID_PRESSURE, ABILITY_ID_MOLD_BREAKER, true);
    summon();
    CHECK(user.ability == ABILITY_ID_PRESSURE && user.passive_override == 0 && user.passive == 0);

    /* the passive is not enabled: it does not trace at all */
    setup(ABILITY_ID_BALL_FETCH, ABILITY_ID_TRACE, false, ABILITY_ID_PRESSURE, ABILITY_ID_MOLD_BREAKER, true);
    summon();
    CHECK(user.passive == 0 && user.passive_override == 0 && user.ability == ABILITY_ID_BALL_FETCH);

    /* upstream copies without end when the copy is NONE (summonData.passiveAbility 0 changes nothing) or Trace itself: this port stops, nothing changes */
    setup(ABILITY_ID_BALL_FETCH, ABILITY_ID_TRACE, true, ABILITY_ID_PRESSURE, ABILITY_ID_NONE, true);
    summon();
    CHECK(user.passive == ABILITY_ID_TRACE && user.passive_override == 0 && user.ability == ABILITY_ID_BALL_FETCH);
    setup(ABILITY_ID_BALL_FETCH, ABILITY_ID_TRACE, true, ABILITY_ID_PRESSURE, ABILITY_ID_TRACE, true);
    summon();
    CHECK(user.passive == ABILITY_ID_TRACE && user.passive_override == 0 && user.ability == ABILITY_ID_BALL_FETCH);

    /* setTempAbility(NONE, passive): summonData.passiveAbility is falsy, the natural passive shows again (the foe's Trace is not copiable, so the
     * Trace that is gained again finds nothing to copy) */
    setup(ABILITY_ID_BALL_FETCH, ABILITY_ID_TRACE, true, ABILITY_ID_TRACE, ABILITY_ID_MOLD_BREAKER, true);
    pr_set_temp_ability_as(&bt, &user, ABILITY_ID_INSOMNIA, true);
    CHECK(user.passive == ABILITY_ID_INSOMNIA && pr_get_passive_ability(&user) == ABILITY_ID_INSOMNIA);
    pr_set_temp_ability_as(&bt, &user, ABILITY_ID_NONE, true);
    CHECK(user.passive == ABILITY_ID_TRACE && user.passive_override == 0 && pr_get_passive_ability(&user) == ABILITY_ID_TRACE);

    /* setTempAbility(ability) leaves the passive alone, setTempAbility(ability, true) the ability */
    setup(ABILITY_ID_BALL_FETCH, ABILITY_ID_TRACE, true, ABILITY_ID_PRESSURE, ABILITY_ID_MOLD_BREAKER, true);
    pr_set_temp_ability(&bt, &user, ABILITY_ID_INSOMNIA);
    CHECK(user.ability == ABILITY_ID_INSOMNIA && user.passive == ABILITY_ID_TRACE && user.passive_override == 0);
    pr_set_temp_ability_as(&bt, &user, ABILITY_ID_STATIC, true);
    CHECK(user.ability == ABILITY_ID_INSOMNIA && user.passive == ABILITY_ID_STATIC);

    /* what is lost is the one that is replaced: Primordial Sea as the passive ends its rain when the passive is replaced, not when the ability is */
    setup(ABILITY_ID_BALL_FETCH, ABILITY_ID_PRIMORDIAL_SEA, true, ABILITY_ID_TRACE, ABILITY_ID_BALL_FETCH, false);
    bt.weather = WEATHER_TYPE_HEAVY_RAIN;
    pr_set_temp_ability(&bt, &user, ABILITY_ID_INSOMNIA);
    CHECK(bt.weather == WEATHER_TYPE_HEAVY_RAIN);
    pr_set_temp_ability_as(&bt, &user, ABILITY_ID_INSOMNIA, true);
    CHECK(bt.weather == WEATHER_TYPE_NONE);
    setup(ABILITY_ID_PRIMORDIAL_SEA, ABILITY_ID_BALL_FETCH, true, ABILITY_ID_TRACE, ABILITY_ID_BALL_FETCH, false);
    bt.weather = WEATHER_TYPE_HEAVY_RAIN;
    pr_set_temp_ability_as(&bt, &user, ABILITY_ID_INSOMNIA, true);
    CHECK(bt.weather == WEATHER_TYPE_HEAVY_RAIN);
    pr_set_temp_ability(&bt, &user, ABILITY_ID_INSOMNIA);
    CHECK(bt.weather == WEATHER_TYPE_NONE);

    printf("Trace passive host: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

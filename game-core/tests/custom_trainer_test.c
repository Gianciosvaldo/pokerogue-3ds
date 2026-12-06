/* A custom team in place of an ordinary trainer's party (gc/custom.h, the trainer() hook), checked on seeded runs.
 *  - off is identical: with the hook installed but answering no, a seeded run is the one with no hooks, bit for bit;
 *  - the hook is asked only on an ordinary random single trainer wave (never a double, a boss, the final wave, Classic's wave 20);
 *  - a team replaces the party at the ordinary levels, with its moves, ability slot, shiny tier, passive and held items, the wave-scaled items
 *    are not given to it, and the ordinary trainer's money and AI stay;
 *  - the run's random numbers are the same as with the ordinary party once the battle starts (the team draws nothing);
 *  - the trainer's name is plain text in every message of the battle, and it comes back after a save and a load once the app sets it;
 *  - a team game-core cannot build leaves the ordinary party; gc_custom_team_check's refusals.
 * Each fixture fails on a game-core without the hook (this file would not link). */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run, ctl, back;
static gc_system sys, ctl_sys, back_sys;
static int checks;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "custom trainer FAIL line %d: %s\n", __LINE__, #x); exit(1); } checks++; } while (0)

static uint64_t H;
static void mix(uint64_t v) { H ^= v + 0x9E3779B97F4A7C15ull + (H << 6) + (H >> 2); H *= 1099511628211ull; }
static void mix_str(const char *s) { if (s) while (*s) mix((uint8_t)*s++); else mix(0xFF); }
static void hash_event(const gc_event *e)
{
    mix(e->kind); mix((uint64_t)(uint32_t)e->a); mix((uint64_t)(uint32_t)e->b); mix((uint64_t)(uint32_t)e->c);
    mix_str(e->msg.key);
    for (int i = 0; i < e->msg.n_args; i++) { mix_str(e->msg.args[i].name); mix(e->msg.args[i].kind); mix_str(e->msg.args[i].s); }
}
static void mix_rng(const pr_rng *g)
{
    uint64_t v;
    const double d[5] = {g->c, g->s0, g->s1, g->s2, g->n};
    for (int i = 0; i < 5; i++) { memcpy(&v, &d[i], sizeof v); mix(v); }
}
static uint64_t rng_hash(const gc_run *r) { H = 1469598103934665603ull; mix_rng(&r->run.rng); return H; }

static void new_run_in(gc_run *r, gc_system *s, const char *seed, const gc_custom_hooks *hooks)
{
    memset(r, 0, sizeof *r);
    /* the session-wide state of the move objects (AI attribute state, healed statuses, called moves) outlives a run, as upstream's move objects do: a fresh process starts
     * clean, so two plays of one seed in this process must too (the enemies of the evil teams now use those moves) */
    pr_status_healed_clear(); pr_called_selected_reset(); pr_ai_session_reset();
    gc_system_init_defaults(s);
    gc_run_new(r, GAME_MODES_CLASSIC, seed, 7);
    if (hooks) gc_run_set_custom(r, hooks);
    gc_starter team[3];
    memset(team, 0, sizeof team);
    const int species[3] = {SPECIES_ID_BULBASAUR, SPECIES_ID_CHARMANDER, SPECIES_ID_SQUIRTLE};
    for (int i = 0; i < 3; i++) {
        team[i].species = (uint16_t)species[i];
        team[i].tera_type = -1;
        for (int k = 0; k < 6; k++) team[i].ivs[k] = 15;
    }
    const char *why;
    CHECK(gc_run_set_starters(r, team, 3, &why));
    r->sys = s;
    for (int i = 0; i < r->n_party; i++) { r->party[i].b.level = 100; gc_mon_recalc(r, &r->party[i]); r->party[i].b.hp = r->party[i].b.stats[0]; }
}

static void heal_party_in(gc_run *r)
{
    for (int i = 0; i < r->n_party; i++) r->party[i].b.hp = r->party[i].b.stats[0];
}

/* One answer of the plain bot, the same as custom_hooks_test's. `fn` sees every event. */
static void (*on_event)(const gc_event *e);
static int bot_move = -1;   /* the move slot the bot picks when it can, -1 = the first usable */
static bool bot_step(gc_run *r, bool hashing)
{
    gc_event e;
    while (gc_run_next_event(r, &e)) { if (hashing) hash_event(&e); if (on_event) on_event(&e); }
    const gc_screen *s = gc_run_screen(r);
    gc_choice c;
    memset(&c, 0, sizeof c);
    const char *why;
    switch (s->kind) {
    case GC_SCREEN_COMMAND:
        heal_party_in(r);
        c.kind = GC_CH_FIGHT;
        c.b = -1;
        for (int i = 0; i < 4; i++) if (s->move_ok[i]) { c.a = (int16_t)i; break; }
        if (bot_move >= 0 && bot_move < 4 && s->move_ok[bot_move]) c.a = (int16_t)bot_move;
        break;
    case GC_SCREEN_TARGET: c.kind = GC_CH_TARGET; c.a = -1; for (int k = 2; k < 4; k++) if (s->target_ok[k]) { c.a = k; break; } if (c.a < 0) for (int k = 0; k < 2; k++) if (s->target_ok[k]) { c.a = k; break; } break;
    case GC_SCREEN_SWITCH:
        c.kind = GC_CH_PICK;
        c.a = -1;
        for (int i = 0; i < r->n_party; i++) if (s->pick_ok[i]) { c.a = (int16_t)i; break; }
        break;
    case GC_SCREEN_LEARN_MOVE: c.kind = GC_CH_FORGET; c.a = -1; break;
    case GC_SCREEN_EVOLVE: c.kind = GC_CH_CANCEL; c.a = 1; break;
    case GC_SCREEN_REWARD: c.kind = GC_CH_SKIP; break;
    case GC_SCREEN_BIOME: c.kind = GC_CH_BIOME; break;
    case GC_SCREEN_MYSTERY: c.kind = GC_CH_MYSTERY; c.b = 0; break;
    case GC_SCREEN_CHECK_SWITCH: c.kind = GC_CH_CONFIRM; c.a = 0; break;
    case GC_SCREEN_CUSTOM_OFFER: c.kind = GC_CH_CONFIRM; c.a = 0; break;
    default: return false;
    }
    return gc_run_choose(r, &c, &why);
}

/* ---------------------------------------------------------------- the hook */
static int calls, accepted_calls;
static bool answer_yes;
static int bad_calls;
static int last_wave;
static gc_custom_team the_team;
static int ordinary_n, ordinary_level0, ordinary_level_last;
static uint16_t ordinary_species0;
static uint32_t ordinary_id0;

static bool h_trainer(void *user, const gc_run *r, const gc_custom_encounter *enc, gc_custom_team *team)
{
    (void)user;
    calls++;
    last_wave = enc->wave;
    if (r->battle_type != BATTLE_TYPE_TRAINER || r->double_battle || enc->kind != GC_ENC_TRAINER) bad_calls++;
    if (enc->wave == 20 || pr_run_is_wave_final(r->run.mode, enc->wave)) bad_calls++;
    for (int i = 0; i < r->n_enemy; i++) if (r->enemy[i].b.is_boss) bad_calls++;
    /* a gym leader's wave, the Elite Four and the Champion are real trainer fights of their own (isBoss trainers): never offered to a team */
    if (pr_run_is_trainer_boss(&r->run, enc->wave, r->biome, r->run.offset_gym) || pr_run_is_fixed_battle((pr_run *)&r->run, enc->wave)) bad_calls++;
    { const gc_trainer_config *tc = gc_trainer_config_of(r->trainer_type); if (!tc || tc->is_boss) bad_calls++; }
    if (enc->wave != r->wave || enc->level != r->enemy[0].b.level || enc->species != r->enemy[0].b.species) bad_calls++;
    ordinary_n = r->n_enemy;
    ordinary_level0 = r->enemy[0].b.level;
    ordinary_level_last = r->enemy[r->n_enemy - 1].b.level;
    ordinary_species0 = r->enemy[0].b.species;
    ordinary_id0 = r->enemy[0].b.id;
    if (!answer_yes) return false;
    accepted_calls++;
    *team = the_team;
    return true;
}
static const gc_custom_hooks hooks_no = {NULL, NULL, NULL, NULL, NULL, h_trainer};

/* a team of three: Gyro's first members' shape (a shiny with a tier, a passive for all, held items) */
static void make_team(void)
{
    memset(&the_team, 0, sizeof the_team);
    the_team.name = "Gyro Zeppeli";
    the_team.passive = ABILITY_ID_SPEED_BOOST;
    the_team.n = 3;
    gc_custom_team_member *a = &the_team.member[0], *b = &the_team.member[1], *c = &the_team.member[2];
    a->species = SPECIES_ID_PIKACHU;
    a->moves[0] = MOVE_ID_THUNDERBOLT; a->moves[1] = MOVE_ID_QUICK_ATTACK;
    a->shiny = true; a->variant = 1;
    a->n_items = 2;
    a->items[0] = (gc_custom_team_item){"LEFTOVERS", -1, 1};
    a->items[1] = (gc_custom_team_item){"LEFTOVERS", -1, 1};   /* equal items stack */
    b->species = SPECIES_ID_ONIX;
    b->ability_slot = 2;
    b->moves[0] = MOVE_ID_EARTHQUAKE; b->moves[2] = MOVE_ID_ROCK_SLIDE;
    c->species = SPECIES_ID_SNORLAX;
    c->moves[0] = MOVE_ID_BODY_SLAM;
    c->n_items = 1;
    c->items[0] = (gc_custom_team_item){"ATTACK_TYPE_BOOSTER", 0, 1};
}

/* Made in Heaven (Pucci, lorenzo 2026-11-16): no passive at first; his first faint shows the C-Moon stage (no effect), his second wakes Made
 * in Heaven; then, at the start of every turn, his Pokemon on the field gets its box and Speed +1. Played through the battle-core events. */
static int mih_stage1, mih_stage2, mih_shows, mih_shows_early, mih_speed, mih_bad;
static bool mih_last_show;
static void mih_events(const gc_event *e)
{
    if (e->kind != GC_EV_BATTLE) return;
    for (int j = e->a; j < e->a + e->b; j++) {
        const pr_event *v = &run.battle_events[j];
        if (v->type == PR_EV_MADE_IN_HEAVEN) {
            if (v->battler < 2) mih_bad++;
            if (v->value == 1) { if (mih_stage2) mih_bad++; mih_stage1++; }
            else if (v->value == 2) { if (!mih_stage1) mih_bad++; mih_stage2++; }
            else mih_bad++;
        }
        if (v->type == PR_EV_ABILITY_SHOW && v->id == PR_ABILITY_SHOW_MADE_IN_HEAVEN) {
            if (v->battler < 2) mih_bad++;
            if (!mih_stage2) mih_shows_early++;
            mih_shows++;
        }
        if (v->type == PR_EV_ABILITY_SHOW && v->id == ABILITY_ID_SPEED_BOOST && v->battler >= 2) mih_bad++;   /* the old stand-in */
        if (v->type == PR_EV_STAT_STAGES && mih_last_show && v->battler >= 2 && (v->value & (1 << STAT_SPD)) && v->id == 1
            && v->stat_stages_applied[STAT_SPD - 1] == 1) mih_speed++;
        if (v->type == PR_EV_ABILITY_SHOW) mih_last_show = v->id == PR_ABILITY_SHOW_MADE_IN_HEAVEN;
        else if (v->type != PR_EV_STAT_STAGES) mih_last_show = false;
    }
}
static void test_made_in_heaven(void)
{
    make_team();
    the_team.name = "Enrico Pucci";
    the_team.passive = GC_CUSTOM_PASSIVE_MADE_IN_HEAVEN;
    answer_yes = true;
    calls = accepted_calls = 0;
    on_event = NULL;
    new_run_in(&run, &sys, "trainer-team-1", &(gc_custom_hooks){NULL, NULL, NULL, NULL, NULL, h_trainer});
    int steps = 0;
    while (!accepted_calls && steps++ < 4000) CHECK(bot_step(&run, false));
    CHECK(accepted_calls == 1 && run.n_enemy == 3);
    const int wave = run.wave;
    for (int i = 0; i < 3; i++) {
        CHECK(run.enemy[i].b.custom_passive == PR_CUSTOM_PASSIVE_MADE_IN_HEAVEN);
        CHECK(!run.enemy[i].b.passive_flag && run.enemy[i].b.passive == 0);
    }
    mih_stage1 = mih_stage2 = mih_shows = mih_shows_early = mih_speed = mih_bad = 0;
    mih_last_show = false;
    on_event = mih_events;
    for (int i = 0; i < 200 && run.wave == wave && !(run.screen.kind == GC_SCREEN_REWARD); i++) if (!bot_step(&run, false)) break;
    gc_event e;
    while (gc_run_next_event(&run, &e)) mih_events(&e);
    on_event = NULL;
    for (int i = 0; i < 3; i++) CHECK(run.enemy[i].b.hp <= 0);   /* the battle was won: all three fainted */
    CHECK(mih_bad == 0);
    CHECK(mih_stage1 == 1 && mih_stage2 == 1);   /* one C-Moon, one Made in Heaven; the last faint (nobody left) shows neither */
    CHECK(mih_shows_early == 0);                 /* nothing before the second faint */
    CHECK(mih_shows >= 1 && mih_speed == mih_shows);   /* each box comes with Speed +1 */
}

/* The World (DIO, lorenzo 2026-11-16): on one or two turns a battle in which the player picked a move, time stops: his Pokemon act, the
 * player's skip their move. Played through the battle-core events over several seeds. */
static int tw_open, tw_close, tw_frozen, tw_frozen_out, tw_foe_moves_in, tw_player_moves_in, tw_player_moves_out, tw_bad;
static bool tw_in;
static void tw_events(const gc_event *e)
{
    if (e->kind != GC_EV_BATTLE) return;
    for (int j = e->a; j < e->a + e->b; j++) {
        const pr_event *v = &run.battle_events[j];
        if (v->type == PR_EV_THE_WORLD) {
            if (v->value == 1) { if (tw_in || v->battler < 2) tw_bad++; tw_in = true; tw_open++; }
            else if (v->value == 0) { if (!tw_in || v->battler != -1) tw_bad++; tw_in = false; tw_close++; }
            else if (v->value == 2) { if (v->battler < 0 || v->battler > 1) tw_bad++; if (tw_in) tw_frozen++; else tw_frozen_out++; }
            else tw_bad++;
        }
        if (v->type == PR_EV_MOVE_ANIM || v->type == PR_EV_CHARGE_ANIM) {
            if (v->battler < 2) { if (tw_in) tw_player_moves_in++; else tw_player_moves_out++; }
            else if (tw_in) tw_foe_moves_in++;
        }
    }
}
static void test_the_world(void)
{
    enum { TW_SEEDS = 24 };
    int total_open = 0, twice = 0, foe_moves = 0;
    for (int s = 0; s < TW_SEEDS; s++) {
        char seed[32];
        snprintf(seed, sizeof seed, "the-world-%d", s);
        make_team();
        the_team.name = "DIO";
        the_team.passive = GC_CUSTOM_PASSIVE_THE_WORLD;
        answer_yes = true;
        calls = accepted_calls = 0;
        on_event = NULL;
        new_run_in(&run, &sys, seed, &(gc_custom_hooks){NULL, NULL, NULL, NULL, NULL, h_trainer});
        int steps = 0;
        while (!accepted_calls && steps++ < 4000) CHECK(bot_step(&run, false));
        CHECK(accepted_calls == 1 && run.n_enemy == 3);
        const int wave = run.wave;
        for (int i = 0; i < 3; i++) {
            CHECK(run.enemy[i].b.custom_passive == PR_CUSTOM_PASSIVE_THE_WORLD);
            CHECK(!run.enemy[i].b.passive_flag && run.enemy[i].b.passive == 0);
        }
        tw_open = tw_close = tw_frozen = tw_frozen_out = tw_foe_moves_in = tw_player_moves_in = tw_player_moves_out = tw_bad = 0;
        tw_in = false;
        on_event = tw_events;
        for (int i = 0; i < 300 && run.wave == wave && !(run.screen.kind == GC_SCREEN_REWARD); i++) if (!bot_step(&run, false)) break;
        gc_event e;
        while (gc_run_next_event(&run, &e)) tw_events(&e);
        on_event = NULL;
        for (int i = 0; i < 3; i++) CHECK(run.enemy[i].b.hp <= 0);   /* the battle was won */
        CHECK(tw_bad == 0);
        CHECK(tw_open >= 1 && tw_open <= PR_THE_WORLD_MAX);   /* at least once, at most twice */
        CHECK(tw_close == tw_open && !tw_in);                 /* every stop ends after its turn */
        CHECK(tw_frozen >= tw_open && tw_frozen_out == 0);    /* the player's Pokemon could not move, only while time stood still */
        CHECK(tw_player_moves_in == 0);                       /* ... and no move of the player's played */
        CHECK(tw_player_moves_out > 0);                       /* while the player's moves play on the other turns */
        total_open += tw_open;
        foe_moves += tw_foe_moves_in;
        if (tw_open == 2) twice++;
    }
    CHECK(foe_moves > 0);                                     /* his Pokemon moved while time stood still */
    CHECK(total_open >= TW_SEEDS && twice > 0);
    printf("the world: %d stops over %d battles, %d battles with two\n", total_open, TW_SEEDS, twice);
}

/* Perfect Being (Kars, lorenzo 2026-11-16): once his last Pokemon is the only one with HP (after the fifth faint of his six; here the second
 * of three), it takes nothing from physical moves (no hit, its own line) and half from special ones (its own line after the hit). The bot
 * picks Tackle (physical) and Water Gun (special) in turn. Played through the battle-core events, and the halving checked on the
 * simulated damage of the battle as it stands. */
static int pb_wake, pb_wake_battler_bad, pb_block, pb_soft, pb_early, pb_bad, pb_dmg_after_block, pb_phys_hits_after, pb_spec_hits_after;
static int pb_last_move, pb_multi_spec_hits;           /* the player's move the last animation played, 0 = none since a block */
static bool pb_awake, pb_blocked_now;
static void pb_events(const gc_event *e)
{
    if (e->kind != GC_EV_BATTLE) return;
    for (int j = e->a; j < e->a + e->b; j++) {
        const pr_event *v = &run.battle_events[j];
        if (v->type == PR_EV_PERFECT_BEING) {
            if (v->battler < 2) pb_bad++;
            if (v->value == 1) { if (pb_awake) pb_bad++; pb_awake = true; pb_wake++; if (!v->field[v->battler].fainted && v->field[v->battler].hp > 0) pb_wake_battler_bad++; }
            else if (v->value == 2) { if (!pb_awake) pb_early++; pb_block++; pb_blocked_now = true; }
            else if (v->value == 3) { if (!pb_awake) pb_early++; pb_soft++; if (pb_last_move != MOVE_ID_WATER_GUN && pb_last_move != MOVE_ID_WATER_SHURIKEN) pb_bad++; }
            else pb_bad++;
        }
        if (v->type == PR_EV_MOVE_ANIM && v->battler < 2) {
            pb_blocked_now = false;
            pb_last_move = v->id;
            if (pb_awake && v->target >= 2) {
                if (v->id == MOVE_ID_TACKLE || v->id == MOVE_ID_BULLET_SEED) pb_phys_hits_after++;
                if (v->id == MOVE_ID_WATER_SHURIKEN) pb_multi_spec_hits++;
                if (v->id == MOVE_ID_WATER_GUN || v->id == MOVE_ID_WATER_SHURIKEN) pb_spec_hits_after++;
            }
        }
        if (v->type == PR_EV_MOVE_ANIM && v->battler >= 2) pb_blocked_now = false;
        if (v->type == PR_EV_DAMAGE && v->battler >= 2 && pb_blocked_now) pb_dmg_after_block++;
    }
}
static int pb_total_block, pb_total_soft, pb_total_sim, pb_total_multi;
static void perfect_being_once(const char *seed)
{
    make_team();
    the_team.name = "Kars";
    the_team.passive = GC_CUSTOM_PASSIVE_PERFECT_BEING;
    for (int i = 0; i < 3; i++) {   /* no move of theirs hurts themselves or heals */
        gc_custom_team_member *m = &the_team.member[i];
        memset(m->moves, 0, sizeof m->moves);
        m->moves[0] = MOVE_ID_GROWL;
        m->n_items = 0;
    }
    the_team.member[2].species = SPECIES_ID_SNORLAX;
    answer_yes = true;
    calls = accepted_calls = 0;
    on_event = NULL;
    new_run_in(&run, &sys, seed, &(gc_custom_hooks){NULL, NULL, NULL, NULL, NULL, h_trainer});
    int steps = 0;
    while (!accepted_calls && steps++ < 4000) CHECK(bot_step(&run, false));
    CHECK(accepted_calls == 1 && run.n_enemy == 3);
    const int wave = run.wave;
    for (int i = 0; i < 3; i++) {
        CHECK(run.enemy[i].b.custom_passive == PR_CUSTOM_PASSIVE_PERFECT_BEING);
        CHECK(!run.enemy[i].b.passive_flag && run.enemy[i].b.passive == 0);
    }
    /* the player's side: Tackle and Water Gun only, weak enough (level 20) for the last one to take several hits */
    for (int i = 0; i < run.n_party; i++) {
        gc_mon *m = &run.party[i];
        m->b.level = 20;
        gc_mon_recalc(&run, m);
        m->b.hp = m->b.stats[0];
        for (int k = 0; k < 4; k++) m->b.moves[k] = 0;
        m->b.n_moves = 0;
        gc_mon_set_move(m, 0, MOVE_ID_TACKLE);
        gc_mon_set_move(m, 1, MOVE_ID_WATER_GUN);
        gc_mon_set_move(m, 2, MOVE_ID_BULLET_SEED);      /* physical, 2-5 hits: stopped on the first */
        gc_mon_set_move(m, 3, MOVE_ID_WATER_SHURIKEN);   /* special, 2-5 hits: each one halved */
    }
    pb_wake = pb_wake_battler_bad = pb_block = pb_soft = pb_early = pb_bad = pb_dmg_after_block = pb_phys_hits_after = pb_spec_hits_after = 0;
    pb_last_move = 0;
    pb_multi_spec_hits = 0;
    bot_move = 3;
    pb_awake = pb_blocked_now = false;
    on_event = pb_events;
    int halved_checked = 0, halved_bad = 0, phys_sim_bad = 0, lone_checked = 0;
    for (int i = 0; i < 600 && run.wave == wave && !(run.screen.kind == GC_SCREEN_REWARD); i++) {
        gc_event ev;
        while (gc_run_next_event(&run, &ev)) pb_events(&ev);
        if (run.screen.kind == GC_SCREEN_COMMAND) {
            pr_pokemon *foe = run.bt.field[2], *me = run.bt.field[0];
            /* the simulated damage with Perfect Being and without it, on the battle as it stands */
            if (foe && me && foe->hp > 0 && me->hp > 0) {
                const bool awake = pr_perfect_being_awake(&run.bt, foe);
                if (!awake && foe == run.bt.party[1][0]) {   /* a team of one never wakes: it needs a fainted member */
                    const int keep_n = run.bt.n_party[1];
                    run.bt.n_party[1] = 1;
                    if (pr_perfect_being_awake(&run.bt, foe)) pb_bad++;
                    run.bt.n_party[1] = keep_n;
                    lone_checked++;
                }
                if (awake != pb_awake) pb_bad++;
                const pr_rng keep = run.bt.rng;
                const pr_damage_result with = pr_get_attack_damage(&run.bt, foe, me, MOVE_ID_WATER_GUN, false, true);
                const pr_damage_result phys = pr_get_attack_damage(&run.bt, foe, me, MOVE_ID_TACKLE, false, true);
                foe->custom_passive = -1;
                const pr_damage_result without = pr_get_attack_damage(&run.bt, foe, me, MOVE_ID_WATER_GUN, false, true);
                foe->custom_passive = PR_CUSTOM_PASSIVE_PERFECT_BEING;
                run.bt.rng = keep;
                if (awake) {
                    halved_checked++;
                    const double want = floor(without.damage / 2) > 1 ? floor(without.damage / 2) : 1;
                    if (with.damage != want || !with.softened) halved_bad++;
                    if (phys.damage != 0 || phys.result != HIT_RESULT_NO_EFFECT) phys_sim_bad++;
                } else {
                    if (with.damage != without.damage || with.softened) halved_bad++;
                    if (phys.damage <= 0) phys_sim_bad++;
                }
            }
            bot_move = (bot_move + 1) % 4;   /* Tackle, Water Gun, Bullet Seed, Water Shuriken in turn */
        }
        if (!bot_step(&run, false)) break;
    }
    gc_event e;
    while (gc_run_next_event(&run, &e)) pb_events(&e);
    on_event = NULL;
    bot_move = -1;
    for (int i = 0; i < 3; i++) CHECK(run.enemy[i].b.hp <= 0);   /* the battle was won with Water Gun */
    CHECK(pb_bad == 0 && pb_early == 0 && pb_wake_battler_bad == 0);
    CHECK(pb_wake == 1);                         /* the second faint of three wakes it, the last shows nothing */
    CHECK(pb_block >= 1 && pb_soft >= 1);        /* both lines came */
    CHECK(pb_dmg_after_block == 0);              /* a blocked Tackle did no damage */
    CHECK(pb_phys_hits_after == 0);              /* ... and never hit once it was awake */
    CHECK(pb_spec_hits_after == pb_soft);        /* every Water Gun hit after it was softened */
    CHECK(halved_checked >= 1 && halved_bad == 0 && phys_sim_bad == 0 && lone_checked >= 1);
    pb_total_multi += pb_multi_spec_hits;
    pb_total_block += pb_block;
    pb_total_soft += pb_soft;
    pb_total_sim += halved_checked;
}
static void test_perfect_being(void)
{
    enum { PB_SEEDS = 8 };
    pb_total_block = pb_total_soft = pb_total_sim = pb_total_multi = 0;
    for (int s = 0; s < PB_SEEDS; s++) {
        char seed[32];
        snprintf(seed, sizeof seed, "perfect-being-%d", s);
        perfect_being_once(seed);
    }
    CHECK(pb_total_multi > 0);   /* a special multi-hit move hit after it woke, each hit softened (pb_spec_hits_after == pb_soft) */
    printf("perfect being: %d blocked, %d softened, %d simulated checks over %d battles\n", pb_total_block, pb_total_soft, pb_total_sim, PB_SEEDS);
}

/* Over Heaven (DIO Over Heaven, lorenzo 2026-11-30): his team fights single, the second faint turns the battle double with his line (one
 * PR_EV_OVER_HEAVEN), his members come in party order (Dialga, Necrozma, then Yveltal and Xerneas together, then Giratina, then Arceus) and
 * never switch by choice, the shielded ones are bosses, and the player's party is fully restored after the win. */
static void dio_heaven_team(gc_custom_team *t)
{
    memset(t, 0, sizeof *t);
    t->name = "DIO Over Heaven";
    t->passive = GC_CUSTOM_PASSIVE_OVER_HEAVEN;
    t->n = 6;
    const struct { int sp, form, shiny, nature, shields; int mv[4]; int n_items; gc_custom_team_item it[2]; } m[6] = {
        {SPECIES_ID_DIALGA, 1, 0, 0, 0, {MOVE_ID_ROAR_OF_TIME, MOVE_ID_FLASH_CANNON, MOVE_ID_EARTH_POWER, MOVE_ID_THUNDER_WAVE}, 1, {{"FORM_CHANGE_ITEM", FORM_CHANGE_ITEM_ADAMANT_CRYSTAL, 1}}},
        {SPECIES_ID_NECROZMA, 3, 0, 0, 3, {MOVE_ID_PHOTON_GEYSER, MOVE_ID_SUNSTEEL_STRIKE, MOVE_ID_DRAGON_PULSE, MOVE_ID_EARTH_POWER}, 0, {{0}}},
        {SPECIES_ID_YVELTAL, 0, 1, NATURE_NAIVE + 1, 0, {MOVE_ID_OBLIVION_WING, MOVE_ID_DARK_PULSE, MOVE_ID_SUCKER_PUNCH, MOVE_ID_HEAT_WAVE}, 1, {{"GRIP_CLAW", -1, 1}}},
        {SPECIES_ID_XERNEAS, 0, 1, NATURE_TIMID + 1, 0, {MOVE_ID_MOONBLAST, MOVE_ID_THUNDERBOLT, MOVE_ID_FOCUS_BLAST, MOVE_ID_PSYSHOCK}, 1, {{"LEFTOVERS", -1, 1}}},
        {SPECIES_ID_GIRATINA, 1, 0, 0, 2, {MOVE_ID_SHADOW_FORCE, MOVE_ID_DRACO_METEOR, MOVE_ID_AURA_SPHERE, MOVE_ID_SHADOW_SNEAK}, 2, {{"FORM_CHANGE_ITEM", FORM_CHANGE_ITEM_GRISEOUS_CORE, 1}, {"MINI_BLACK_HOLE", -1, 1}}},
        {SPECIES_ID_ARCEUS, 0, 0, 0, 4, {MOVE_ID_JUDGMENT, MOVE_ID_EXTREME_SPEED, MOVE_ID_EARTH_POWER, MOVE_ID_SHADOW_BALL}, 1, {{"LUCKY_EGG", -1, 1}}},
    };
    for (int i = 0; i < 6; i++) {
        gc_custom_team_member *x = &t->member[i];
        x->species = (uint16_t)m[i].sp;
        x->form = (uint8_t)m[i].form;
        x->shiny = m[i].shiny != 0;
        x->nature = (uint8_t)m[i].nature;
        x->shields = (uint8_t)m[i].shields;
        for (int k = 0; k < 4; k++) x->moves[k] = (uint16_t)m[i].mv[k];
        x->n_items = (uint8_t)m[i].n_items;
        for (int k = 0; k < m[i].n_items; k++) x->items[k] = m[i].it[k];
    }
}

static int oh_events, oh_bad, oh_double_before, oh_switch_out_choice;
static uint16_t oh_order[8];
static int oh_order_step[8], oh_step;
static int oh_n_order;
static void oh_events_fn(const gc_event *e)
{
    if (e->kind != GC_EV_BATTLE) return;
    for (int j = e->a; j < e->a + e->b; j++) {
        const pr_event *v = &run.battle_events[j];
        if (v->type == PR_EV_OVER_HEAVEN) {
            if (v->value != 1 || v->battler < 2) oh_bad++;
            oh_events++;
        }
        if (v->type == PR_EV_SWITCH_OUT && v->battler >= 2) oh_switch_out_choice++;   /* a foe withdrawn alive: a switch by choice */
    }
}
static void oh_note_field(void)
{
    for (int b = 2; b < 4; b++) {
        const pr_pokemon *p = run.bt.field[b];
        if (!p || !p->on_field || p->hp <= 0) continue;
        bool seen = false;
        for (int k = 0; k < oh_n_order; k++) if (oh_order[k] == p->species) seen = true;
        if (!seen && oh_n_order < 8) { oh_order_step[oh_n_order] = oh_step; oh_order[oh_n_order++] = p->species; }
    }
}
static int oh_order_ok, oh_heal_ok, oh_runs, oh_won, oh_double_runs, oh_cmds_double, oh_cmds_two;
static void over_heaven_once(const char *seed)
{
    dio_heaven_team(&the_team);
    answer_yes = true;
    calls = accepted_calls = 0;
    on_event = NULL;
    new_run_in(&run, &sys, seed, &(gc_custom_hooks){NULL, NULL, NULL, NULL, NULL, h_trainer});
    int steps = 0;
    while (!accepted_calls && steps++ < 4000) CHECK(bot_step(&run, false));
    CHECK(accepted_calls == 1 && run.n_enemy == 6);
    if (run.n_enemy != 6) return;
    oh_runs++;
    const int wave = run.wave;
    static const int shields[6] = {0, 3, 0, 0, 2, 4};
    for (int i = 0; i < 6; i++) {
        const pr_pokemon *p = &run.enemy[i].b;
        CHECK(p->custom_passive == PR_CUSTOM_PASSIVE_OVER_HEAVEN && !p->passive_flag);   /* no passive of its own on (the species' one stays off) */
        CHECK(p->is_boss == (shields[i] > 0) && p->boss_segments == (shields[i] ? shields[i] + 1 : 0) && p->boss_segment_index == shields[i]);
        CHECK(p->species == the_team.member[i].species && p->form == the_team.member[i].form);
    }
    CHECK(run.enemy[2].b.shiny && run.enemy[3].b.shiny && run.enemy[2].b.nature == NATURE_NAIVE && run.enemy[3].b.nature == NATURE_TIMID);
    CHECK(!run.double_battle);
    oh_events = oh_bad = oh_double_before = oh_switch_out_choice = 0;
    oh_n_order = oh_step = 0;
    on_event = oh_events_fn;
    oh_note_field();   /* the first one, on the field before the first turn (it may fall in that turn) */
    if (!oh_n_order) { oh_order[0] = run.enemy[0].b.species; oh_n_order = 1; }   /* not summoned yet at the trainer's wave start: the lead */
    bool double_seen = false;
    int faint_at_double = -1;
    for (int i = 0; i < 400 && run.wave == wave && run.screen.kind != GC_SCREEN_REWARD; i++) {
        if (!bot_step(&run, false)) break;
        oh_step++;
        oh_note_field();
        if (run.bt.double_battle && !double_seen) {
            double_seen = true;
            int fainted = 0;
            for (int k = 0; k < 6; k++) if (run.enemy[k].b.hp <= 0) fainted++;
            faint_at_double = fainted;
        }
        /* once double, the player has two on the field at every command (the bot heals: all three can fight) */
        if (double_seen && run.screen.kind == GC_SCREEN_COMMAND) {
            oh_cmds_double++;
            if (run.bt.field[0] && run.bt.field[0]->on_field && run.bt.field[1] && run.bt.field[1]->on_field) oh_cmds_two++;
        }
        /* the shapes forms keep while they fight: Origin Dialga and Giratina, Ultra Necrozma */
        for (int b = 2; b < 4; b++) {
            const pr_pokemon *p = run.bt.field[b];
            if (!p || !p->on_field || p->hp <= 0) continue;
            if ((p->species == SPECIES_ID_DIALGA || p->species == SPECIES_ID_GIRATINA) && p->form != 1) oh_bad++;
            if (p->species == SPECIES_ID_NECROZMA && p->form != 3) oh_bad++;
        }
    }
    gc_event e;
    while (gc_run_next_event(&run, &e)) oh_events_fn(&e);
    on_event = NULL;
    bool all = true;
    for (int i = 0; i < 6; i++) all = all && run.enemy[i].b.hp <= 0;
    if (!all) return;   /* the bot lost or ran out of steps: the order of a whole fight is not checked on this seed */
    oh_won++;
    CHECK(oh_bad == 0);
    CHECK(oh_events == 1);
    CHECK(double_seen && faint_at_double == 2);
    oh_double_runs += double_seen;
    CHECK(oh_switch_out_choice == 0);
    static const uint16_t want[6] = {SPECIES_ID_DIALGA, SPECIES_ID_NECROZMA, SPECIES_ID_YVELTAL, SPECIES_ID_XERNEAS, SPECIES_ID_GIRATINA, SPECIES_ID_ARCEUS};
    bool order = oh_n_order == 6;
    for (int k = 0; k < 6 && order; k++) order = oh_order[k] == want[k];
    /* Yveltal and Xerneas fainting in the same turn send Giratina and Arceus out in that turn: Giratina to the first one's slot, and the
     * field is read slot 2 then 3 here, so their order on the field is either */
    if (!order && oh_n_order == 6 && oh_order_step[4] == oh_order_step[5] && oh_order[4] == SPECIES_ID_ARCEUS && oh_order[5] == SPECIES_ID_GIRATINA) {
        order = true;
        for (int k = 0; k < 4 && order; k++) order = oh_order[k] == want[k];
    }
    if (!order) { fprintf(stderr, "over heaven order (%s):", seed); for (int k = 0; k < oh_n_order; k++) fprintf(stderr, " %d", oh_order[k]); fprintf(stderr, "\n"); }
    CHECK(order);
    oh_order_ok += order;
}
static void test_over_heaven(void)
{
    oh_runs = oh_won = oh_order_ok = oh_double_runs = oh_heal_ok = oh_cmds_double = oh_cmds_two = 0;
    char seed[32];
    for (int s = 0; s < 6; s++) {
        snprintf(seed, sizeof seed, "over-heaven-%d", s);
        over_heaven_once(seed);
    }
    CHECK(oh_runs == 6 && oh_won >= 4 && oh_order_ok == oh_won && oh_double_runs == oh_won);
    CHECK(oh_cmds_double > 0 && oh_cmds_two == oh_cmds_double);
    /* the full restore after the win: a party with damage, a status and spent PP going into the fight is whole at the reward screen. Also for a
     * battle reloaded at its start: a load has no built team (custom_team is not saved), only the enemies with their passive */
    for (int reload = 0; reload < 2; reload++) {
    dio_heaven_team(&the_team);
    answer_yes = true;
    calls = accepted_calls = 0;
    new_run_in(&run, &sys, "over-heaven-heal", &(gc_custom_hooks){NULL, NULL, NULL, NULL, NULL, h_trainer});
    int steps = 0;
    while (!accepted_calls && steps++ < 4000) CHECK(bot_step(&run, false));
    if (reload) {
        gc_int(&run)->custom_team_on = false;
        memset(&gc_int(&run)->custom_team, 0, sizeof gc_int(&run)->custom_team);
    }
    const int wave = run.wave;
    for (int i = 0; i < 400 && run.wave == wave && run.screen.kind != GC_SCREEN_REWARD; i++) if (!bot_step(&run, false)) break;
    bool won = true;
    for (int i = 0; i < run.n_enemy; i++) won = won && run.enemy[i].b.hp <= 0;
    CHECK(won && run.screen.kind == GC_SCREEN_REWARD);
    bool whole = true;
    for (int i = 0; i < run.n_party; i++) {
        const pr_pokemon *b = &run.party[i].b;
        whole = whole && b->hp == b->stats[0] && b->status == STATUS_EFFECT_NONE;
        for (int k = 0; k < 4; k++) whole = whole && PR_PP_USED(b)[k] == 0;
    }
    CHECK(whole);
    }
    printf("over heaven: %d of %d fights won, each double after the second faint, in party order\n", oh_won, oh_runs);
}

static uint64_t play_hash(const char *seed, const gc_custom_hooks *hooks, int steps, int *waves)
{
    new_run_in(&run, &sys, seed, hooks);
    H = 1469598103934665603ull;
    on_event = NULL;
    int i = 0;
    for (; i < steps; i++) if (!bot_step(&run, true)) break;
    mix(i);
    mix((uint64_t)run.wave); mix((uint64_t)(int64_t)run.money); mix_rng(&run.run.rng);
    for (int k = 0; k < run.n_enemy; k++) { mix(run.enemy[k].b.species); mix(run.enemy[k].b.id); }
    *waves = run.wave;
    return H;
}

static void test_identical(void)
{
    const char *seeds[] = {"trainer-1", "trainer-2", "trainer-3", "trainer-4", "trainer-5", "trainer-6"};
    int asked = 0;
    for (int s = 0; s < 6; s++) {
        int w0, w1;
        calls = 0; answer_yes = false;
        const uint64_t a = play_hash(seeds[s], NULL, 1800, &w0);
        const uint64_t b = play_hash(seeds[s], &hooks_no, 1800, &w1);
        CHECK(a == b);
        CHECK(w0 == w1 && w0 >= 8);
        asked += calls;
    }
    CHECK(asked > 5);
    CHECK(bad_calls == 0);
}

/* the team becomes the party */
static const gc_item *item_of(const gc_run *r, uint32_t id, const char *key, int arg)
{
    for (int i = 0; i < r->n_enemy_items; i++)
        if (r->enemy_items[i].pokemon_id == id && !strcmp(r->enemy_items[i].key, key) && r->enemy_items[i].arg == arg) return &r->enemy_items[i];
    return NULL;
}

static bool saw_appeared_with_name, saw_send_out_with_name, saw_trainer_event;
static void watch_events(const gc_event *e)
{
    if (e->kind == GC_EV_TRAINER) saw_trainer_event = true;
    if (e->kind != GC_EV_MESSAGE || !e->msg.key) return;
    if (!strcmp(e->msg.key, "battle:trainerAppeared") && e->msg.n_args == 1 && e->msg.args[0].kind == PR_ARG_STR && !strcmp(e->msg.args[0].s, "Gyro Zeppeli")) saw_appeared_with_name = true;
    if (!strcmp(e->msg.key, "battle:trainerSendOut") && e->msg.n_args >= 1 && e->msg.args[0].kind == PR_ARG_STR && !strcmp(e->msg.args[0].s, "Gyro Zeppeli")) saw_send_out_with_name = true;
}

static void test_team_replaces_party(void)
{
    make_team();
    answer_yes = true;
    calls = accepted_calls = 0;
    on_event = NULL;
    /* the first eligible wave, a team there; the control run with no hook reaches the same wave */
    new_run_in(&run, &sys, "trainer-team-1", &(gc_custom_hooks){NULL, NULL, NULL, NULL, NULL, h_trainer});
    saw_appeared_with_name = saw_send_out_with_name = saw_trainer_event = false;
    on_event = watch_events;
    int steps = 0;
    while (!accepted_calls && steps++ < 4000) CHECK(bot_step(&run, false));
    CHECK(accepted_calls == 1);
    const int wave = last_wave;
    CHECK(bad_calls == 0);
    /* the hook ran inside the step that created the wave: look at the run as that step left it */
    CHECK(run.battle_type == BATTLE_TYPE_TRAINER && run.wave == wave);
    CHECK(run.n_enemy == 3);
    CHECK(run.enemy[0].b.species == SPECIES_ID_PIKACHU && run.enemy[1].b.species == SPECIES_ID_ONIX && run.enemy[2].b.species == SPECIES_ID_SNORLAX);
    CHECK(ordinary_n >= 1);
    /* levels: the ordinary party's */
    const int top = ordinary_level_last;
    CHECK(run.enemy[2].b.level == (ordinary_n >= 3 ? top : top));
    CHECK(run.enemy[0].b.level <= run.enemy[2].b.level);
    for (int i = 0; i < 3; i++) {
        CHECK(run.enemy[i].b.has_trainer && run.enemy[i].b.trainer_slot == TRAINER_SLOT_TRAINER);
        CHECK(!run.enemy[i].b.is_boss);
        CHECK(run.enemy[i].b.hp > 0);
    }
    CHECK(run.enemy[0].b.n_moves == 2 && run.enemy[0].b.moves[0] == MOVE_ID_THUNDERBOLT && run.enemy[0].b.moves[1] == MOVE_ID_QUICK_ATTACK);
    CHECK(run.enemy[1].b.n_moves == 2 && run.enemy[1].b.moves[0] == MOVE_ID_EARTHQUAKE && run.enemy[1].b.moves[1] == MOVE_ID_ROCK_SLIDE);
    CHECK(run.enemy[0].b.shiny && run.enemy[0].variant == 1 && !run.enemy[1].b.shiny);
    CHECK(run.enemy[1].ability_index == 2 && run.enemy[0].luck == 2 && run.enemy[1].luck == 0);
    for (int i = 0; i < 3; i++) {
        CHECK(run.enemy[i].b.custom_passive == ABILITY_ID_SPEED_BOOST);
        CHECK(run.enemy[i].b.passive == ABILITY_ID_SPEED_BOOST);
    }
    for (int i = 0; i < 3; i++) for (int j = i + 1; j < 3; j++) CHECK(run.enemy[i].b.id != run.enemy[j].b.id);
    CHECK(run.enemy[0].b.id == ordinary_id0);
    /* items: the team's, stacked; nobody else holds the wave's generated ones */
    const gc_item *lo = item_of(&run, run.enemy[0].b.id, "LEFTOVERS", -1);
    CHECK(lo && lo->stack == 2);
    CHECK(item_of(&run, run.enemy[2].b.id, "ATTACK_TYPE_BOOSTER", 0));
    for (int i = 0; i < run.n_enemy_items; i++) {
        const gc_item *it = &run.enemy_items[i];
        if (!it->pokemon_id) continue;
        CHECK(it->pokemon_id == run.enemy[0].b.id || it->pokemon_id == run.enemy[2].b.id);
    }
    /* the name, plain, in every message of the battle */
    for (int k = 0; k < GC_TNAME_COUNT_; k++) CHECK(run.trainer_names[k] && !strcmp(run.trainer_names[k], "Gyro Zeppeli"));
    CHECK(run.trainer_type >= 0);   /* the ordinary trainer type stays: money and AI keep working */
    /* finish the step's events: the intro names him */
    gc_event e;
    while (gc_run_next_event(&run, &e)) watch_events(&e);
    CHECK(saw_trainer_event && saw_appeared_with_name);
    CHECK(run.screen.kind == GC_SCREEN_COMMAND || run.screen.kind == GC_SCREEN_CHECK_SWITCH);
    for (int i = 0; i < 40 && !saw_send_out_with_name; i++) { if (!bot_step(&run, false)) break; }
    CHECK(saw_send_out_with_name);

    /* the same seed with the hook answering no: the same wave, and the run's random numbers are the same at the save point */
    answer_yes = false;
    calls = accepted_calls = 0;
    new_run_in(&ctl, &ctl_sys, "trainer-team-1", &(gc_custom_hooks){NULL, NULL, NULL, NULL, NULL, h_trainer});
    on_event = NULL;
    for (int i = 0; i < 4000 && ctl.wave < wave; i++) CHECK(bot_step(&ctl, false));
    CHECK(ctl.wave == wave && ctl.battle_type == BATTLE_TYPE_TRAINER);
    answer_yes = true;
    calls = accepted_calls = 0;
    new_run_in(&run, &sys, "trainer-team-1", &(gc_custom_hooks){NULL, NULL, NULL, NULL, NULL, h_trainer});
    for (int i = 0; i < 4000 && run.wave < wave; i++) CHECK(bot_step(&run, false));
    CHECK(run.wave == wave && accepted_calls == 1);
    CHECK(rng_hash(&run) == rng_hash(&ctl));
    CHECK(run.money == ctl.money);
    CHECK(run.trainer_type == ctl.trainer_type && run.trainer_variant == ctl.trainer_variant);
}

/* the eligibility rule on synthetic states */
static void test_wave_rule(void)
{
    new_run_in(&run, &sys, "trainer-rule", NULL);
    run.battle_type = BATTLE_TYPE_TRAINER;
    run.double_battle = false;
    run.n_enemy = 2;
    run.enemy[0].b.is_boss = run.enemy[1].b.is_boss = false;
    CHECK(gc_custom_trainer_wave(&run, 13));
    CHECK(!gc_custom_trainer_wave(&run, 20));   /* Classic's wave 20 */
    CHECK(!gc_custom_trainer_wave(&run, 200));  /* the final wave */
    CHECK(!gc_custom_trainer_wave(&run, 8));    /* a fixed rival battle */
    CHECK(!gc_custom_trainer_wave(&run, 182));  /* a fixed Elite Four battle */
    run.double_battle = true;
    CHECK(!gc_custom_trainer_wave(&run, 13));
    run.double_battle = false;
    run.enemy[1].b.is_boss = true;
    CHECK(!gc_custom_trainer_wave(&run, 13));
    run.enemy[1].b.is_boss = false;
    run.n_enemy = 0;
    CHECK(!gc_custom_trainer_wave(&run, 13));
    run.n_enemy = 2;
    run.battle_type = BATTLE_TYPE_WILD;
    CHECK(!gc_custom_trainer_wave(&run, 13));
}

/* enemy_items for a team's battle: the generated items of its members go, the tokens stay */
static void test_items_replaced(void)
{
    make_team();
    answer_yes = true;
    calls = accepted_calls = 0;
    new_run_in(&run, &sys, "trainer-team-1", &(gc_custom_hooks){NULL, NULL, NULL, NULL, NULL, h_trainer});
    on_event = NULL;
    for (int i = 0; i < 4000 && !accepted_calls; i++) CHECK(bot_step(&run, false));
    CHECK(accepted_calls == 1);
    gc_item *fake = &run.enemy_items[run.n_enemy_items++];
    memset(fake, 0, sizeof *fake);
    fake->key = pr_item_names[0];
    fake->arg = -1;
    fake->stack = 3;
    fake->pokemon_id = run.enemy[1].b.id;            /* a generated item of the Onix, who holds nothing in the team */
    gc_item *token = &run.enemy_items[run.n_enemy_items++];
    memset(token, 0, sizeof *token);
    token->key = pr_item_names[1];
    token->arg = -1;
    token->stack = 1;
    token->pokemon_id = 0;                            /* a token: no holder */
    gc_custom_team_items(&run);
    for (int i = 0; i < run.n_enemy_items; i++) CHECK(run.enemy_items[i].pokemon_id != run.enemy[1].b.id);
    bool kept = false;
    for (int i = 0; i < run.n_enemy_items; i++) kept |= run.enemy_items[i].pokemon_id == 0 && run.enemy_items[i].key == pr_item_names[1];
    CHECK(kept);
    CHECK(item_of(&run, run.enemy[0].b.id, "LEFTOVERS", -1)->stack == 2);   /* the team's items are not doubled by a second call */
}

/* the name belongs to its battle: the next trainer battle with no team is an ordinary trainer's */
static void test_name_does_not_leak(void)
{
    make_team();
    answer_yes = true;
    calls = accepted_calls = 0;
    new_run_in(&run, &sys, "trainer-team-1", &(gc_custom_hooks){NULL, NULL, NULL, NULL, NULL, h_trainer});
    on_event = NULL;
    for (int i = 0; i < 4000 && !accepted_calls; i++) CHECK(bot_step(&run, false));
    CHECK(accepted_calls == 1);
    const int wave = run.wave;
    answer_yes = false;
    bool found = false;
    for (int i = 0; i < 12000 && !found; i++) {
        if (!bot_step(&run, false)) break;
        if (run.wave > wave && run.battle_type == BATTLE_TYPE_TRAINER) found = true;
    }
    CHECK(found);
    CHECK(run.trainer_names[0] && strcmp(run.trainer_names[0], "Gyro Zeppeli") != 0);
    CHECK(run.enemy[0].b.custom_passive == -1 && !run.enemy[0].b.passive_flag);
}

static uint64_t items_hash(const gc_run *r)
{
    H = 1469598103934665603ull;
    mix((uint64_t)r->n_enemy_items);
    for (int i = 0; i < r->n_enemy_items; i++) { mix_str(r->enemy_items[i].key); mix((uint64_t)(int64_t)r->enemy_items[i].arg); mix((uint64_t)r->enemy_items[i].stack); mix(r->enemy_items[i].pokemon_id ? 1 : 0); }
    return H;
}

/* the team's items belong to its battle too: the next trainer's items are the ones it would have had with no team before */
static void test_items_do_not_leak(void)
{
    make_team();
    uint64_t with_team = 0, without = 0;
    int wave_found[2] = {0, 0};
    for (int pass = 0; pass < 2; pass++) {
        answer_yes = pass == 0;
        calls = accepted_calls = 0;
        new_run_in(&run, &sys, "trainer-team-1", &(gc_custom_hooks){NULL, NULL, NULL, NULL, NULL, h_trainer});
        on_event = NULL;
        int first = 0;
        for (int i = 0; i < 4000 && !first; i++) { CHECK(bot_step(&run, false)); if (calls) first = run.wave; }
        answer_yes = false;
        bool found = false;
        for (int i = 0; i < 12000 && !found; i++) {
            if (!bot_step(&run, false)) break;
            if (run.wave > first && run.battle_type == BATTLE_TYPE_TRAINER) found = true;
        }
        CHECK(found);
        wave_found[pass] = run.wave;
        if (pass) without = items_hash(&run); else with_team = items_hash(&run);
    }
    CHECK(wave_found[0] == wave_found[1]);
    CHECK(with_team == without);
}

/* levels, ids and IVs of a team over an ordinary party of four at 10, 20, 30, 40 */
static void test_levels(void)
{
    answer_yes = false;
    calls = 0;
    new_run_in(&run, &sys, "trainer-team-1", &(gc_custom_hooks){NULL, NULL, NULL, NULL, NULL, h_trainer});
    on_event = NULL;
    for (int i = 0; i < 4000 && !calls; i++) CHECK(bot_step(&run, false));
    CHECK(calls == 1 && run.battle_type == BATTLE_TYPE_TRAINER);
    static gc_run snap;
    for (int size = 1; size <= 6; size++) {
        memcpy(&snap, &run, sizeof snap);
        snap.n_enemy = 4;
        for (int i = 0; i < 4; i++) {
            snap.enemy[i] = run.enemy[0];
            snap.enemy[i].b.level = 10 * (i + 1);
            snap.enemy[i].b.id = 1000u + (uint32_t)i;
            snap.enemy[i].b.nature = (uint8_t)i;
            for (int k = 0; k < 6; k++) snap.enemy[i].b.ivs[k] = (uint8_t)(i * 5 + k);
        }
        make_team();
        the_team.n = (uint8_t)size;
        for (int e = 3; e < size; e++) the_team.member[e] = the_team.member[2];
        CHECK(gc_custom_build_trainer(&snap, &the_team));
        CHECK(snap.n_enemy == size);
        for (int e = 0; e < size; e++) {
            const int want = size < 4 ? 10 * (4 - size + e + 1) : 10 * (e < 4 ? e + 1 : 4);
            CHECK(snap.enemy[e].b.level == want);
            CHECK(snap.enemy[e].b.nature == (e < 4 ? e : 3));
            CHECK(snap.enemy[e].b.ivs[2] == (e < 4 ? e * 5 + 2 : 3 * 5 + 2));
            if (e < 4) CHECK(snap.enemy[e].b.id == 1000u + (uint32_t)e);
            for (int f = 0; f < e; f++) CHECK(snap.enemy[e].b.id != snap.enemy[f].b.id);
        }
    }
    /* a member's own nature (lorenzo 2026-11-29: Speedwagon's Obstagoon is Adamant): it replaces the ordinary member's, the stats follow it
     * (Adamant raises Attack and lowers Sp. Atk against neutral Hardy), the other members keep theirs */
    static gc_run hardy, adamant;
    memcpy(&hardy, &snap, sizeof hardy);
    memcpy(&adamant, &snap, sizeof adamant);
    make_team();
    the_team.n = 3;
    the_team.member[1].nature = 1;   /* Hardy (0) */
    CHECK(gc_custom_build_trainer(&hardy, &the_team));
    the_team.member[1].nature = 4;   /* Adamant (3) */
    CHECK(gc_custom_build_trainer(&adamant, &the_team));
    CHECK(hardy.enemy[1].b.nature == 0 && adamant.enemy[1].b.nature == 3);
    pr_calculate_stats(&hardy.bt, &hardy.enemy[1].b);   /* the stats are made when the battle starts; here, by hand, from the built member */
    pr_calculate_stats(&adamant.bt, &adamant.enemy[1].b);
    CHECK(adamant.enemy[1].b.stats[1] > hardy.enemy[1].b.stats[1] && adamant.enemy[1].b.stats[3] < hardy.enemy[1].b.stats[3]);
    CHECK(adamant.enemy[1].b.stats[2] == hardy.enemy[1].b.stats[2] && adamant.enemy[1].b.stats[0] == hardy.enemy[1].b.stats[0]);
    CHECK(adamant.enemy[0].b.nature == hardy.enemy[0].b.nature && adamant.enemy[2].b.nature == hardy.enemy[2].b.nature);
}

static void test_save_load(void)
{
    make_team();
    answer_yes = true;
    calls = accepted_calls = 0;
    new_run_in(&run, &sys, "trainer-team-2", &(gc_custom_hooks){NULL, NULL, NULL, NULL, NULL, h_trainer});
    on_event = NULL;
    for (int i = 0; i < 4000 && !accepted_calls; i++) CHECK(bot_step(&run, false));
    CHECK(accepted_calls == 1);
    gc_event e;
    while (gc_run_next_event(&run, &e)) {}
    CHECK(gc_run_can_save(&run));
    static uint8_t buf[GC_SAVE_MAX];
    const size_t n = gc_run_save(&run, buf, sizeof buf);
    CHECK(n > 0);
    gc_system_init_defaults(&back_sys);
    memset(&back, 0, sizeof back);
    const char *why = "";
    gc_run_new(&back, GAME_MODES_CLASSIC, "other", 1);
    back.sys = &back_sys;
    CHECK(gc_run_load(&back, buf, n, &why));
    CHECK(back.n_enemy == 3 && back.battle_type == BATTLE_TYPE_TRAINER);
    for (int i = 0; i < 3; i++) {
        CHECK(back.enemy[i].b.species == run.enemy[i].b.species && back.enemy[i].b.id == run.enemy[i].b.id);
        CHECK(back.enemy[i].b.custom_passive == ABILITY_ID_SPEED_BOOST && back.enemy[i].b.passive == ABILITY_ID_SPEED_BOOST);
        CHECK(back.enemy[i].b.n_moves == run.enemy[i].b.n_moves);
    }
    CHECK(back.n_enemy_items == run.n_enemy_items);
    const gc_item *lo = item_of(&back, back.enemy[0].b.id, "LEFTOVERS", -1);
    CHECK(lo && lo->stack == 2);
    /* the name is the app's to set again: an ordinary trainer's text until then, the team's after */
    CHECK(strcmp(back.trainer_names[0] ? back.trainer_names[0] : "", "Gyro Zeppeli") != 0);
    gc_custom_set_trainer_name(&back, "Gyro Zeppeli");
    for (int k = 0; k < GC_TNAME_COUNT_; k++) CHECK(back.trainer_names[k] && !strcmp(back.trainer_names[k], "Gyro Zeppeli"));
    gc_custom_set_trainer_name(&back, NULL);
    CHECK(strcmp(back.trainer_names[0] ? back.trainer_names[0] : "", "Gyro Zeppeli") != 0);
}

/* a team game-core cannot build leaves the ordinary party and the ordinary name */
static void test_refused(void)
{
    make_team();
    the_team.member[1].moves[0] = 0;
    the_team.member[1].moves[2] = 0;   /* no move */
    answer_yes = true;
    calls = accepted_calls = 0;
    new_run_in(&run, &sys, "trainer-team-1", &(gc_custom_hooks){NULL, NULL, NULL, NULL, NULL, h_trainer});
    on_event = NULL;
    for (int i = 0; i < 4000 && !accepted_calls; i++) CHECK(bot_step(&run, false));
    CHECK(accepted_calls == 1 && run.battle_type == BATTLE_TYPE_TRAINER);
    CHECK(run.n_enemy == ordinary_n && run.enemy[0].b.species == ordinary_species0);
    CHECK(strcmp(run.trainer_names[0] ? run.trainer_names[0] : "", "Gyro Zeppeli") != 0);
}

/* A member's own passive (lorenzo 2026-12-02: Ringo's Celebi has Psychic Surge, Johngalli A.'s Inteleon Super Luck, Pet Shop's Articuno Snow
 * Warning): that member has it as its passive in place of the team's; the others keep the team's (here none, then Speed Boost). */
static void test_member_passive(void)
{
    for (int pass = 0; pass < 2; pass++) {
        make_team();
        the_team.passive = pass ? ABILITY_ID_SPEED_BOOST : -1;
        the_team.member[1].passive = ABILITY_ID_PSYCHIC_SURGE;
        answer_yes = true;
        calls = accepted_calls = 0;
        on_event = NULL;
        new_run_in(&run, &sys, "trainer-team-1", &(gc_custom_hooks){NULL, NULL, NULL, NULL, NULL, h_trainer});
        int steps = 0;
        while (!accepted_calls && steps++ < 4000) CHECK(bot_step(&run, false));
        CHECK(accepted_calls == 1);
        CHECK(run.n_enemy == 3);
        CHECK(run.enemy[1].b.custom_passive == ABILITY_ID_PSYCHIC_SURGE && run.enemy[1].b.passive_flag && run.enemy[1].b.passive == ABILITY_ID_PSYCHIC_SURGE);
        for (int i = 0; i < 3; i += 2) {
            if (pass) CHECK(run.enemy[i].b.custom_passive == ABILITY_ID_SPEED_BOOST && run.enemy[i].b.passive_flag);
            else CHECK(run.enemy[i].b.custom_passive == -1 && !run.enemy[i].b.passive_flag);
        }
    }
    make_team();
}

static void test_check(void)
{
    const char *why;
    make_team();
    CHECK(gc_custom_team_check(&the_team, &why));
    CHECK(!gc_custom_team_check(NULL, &why));
    gc_custom_team t = the_team;
    t.n = 0; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.n = 7; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.name = ""; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.name = NULL; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.name = "012345678901234567890123456789012345678901234567"; CHECK(!gc_custom_team_check(&t, &why));   /* 48 characters */
    t = the_team; t.name = "01234567890123456789012345678901234567890123456"; CHECK(gc_custom_team_check(&t, &why));     /* 47 characters */
    t = the_team; t.passive = PR_ABILITY_COUNT; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.passive = -6; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.passive = GC_CUSTOM_PASSIVE_OVER_HEAVEN; CHECK(gc_custom_team_check(&t, &why));   /* DIO Over Heaven (2026-11-30) */
    t = the_team; t.member[0].shields = GC_CUSTOM_MAX_SHIELDS; CHECK(gc_custom_team_check(&t, &why));
    t = the_team; t.member[0].shields = GC_CUSTOM_MAX_SHIELDS + 1; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.member[0].passive = ABILITY_ID_PSYCHIC_SURGE; CHECK(gc_custom_team_check(&t, &why));   /* a member's own passive (2026-12-02) */
    t = the_team; t.member[0].passive = PR_ABILITY_COUNT; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.member[0].passive = -1; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.member[0].passive = ABILITY_ID_PSYCHIC_SURGE; t.passive = GC_CUSTOM_PASSIVE_THE_WORLD; CHECK(!gc_custom_team_check(&t, &why));
    { gc_custom_team d; dio_heaven_team(&d); CHECK(gc_custom_team_check(&d, &why)); }   /* the whole team as specified, its items included */
    t = the_team; t.passive = GC_CUSTOM_PASSIVE_PERFECT_BEING; CHECK(gc_custom_team_check(&t, &why));   /* Kars's Perfect Being */
    t = the_team; t.passive = GC_CUSTOM_PASSIVE_THE_WORLD; CHECK(gc_custom_team_check(&t, &why));   /* DIO's The World */
    t = the_team; t.passive = GC_CUSTOM_PASSIVE_MADE_IN_HEAVEN; CHECK(gc_custom_team_check(&t, &why));   /* Pucci's (2026-11-16) */
    t = the_team; t.member[0].species = 0; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.member[0].form = 40; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.member[0].ability_slot = 3; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.member[0].variant = 3; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.member[1].variant = 1; CHECK(!gc_custom_team_check(&t, &why));   /* a tier without shiny */
    t = the_team; t.member[0].nature = 26; CHECK(!gc_custom_team_check(&t, &why));   /* Nature 25 does not exist */
    t = the_team; t.member[0].nature = 25; CHECK(gc_custom_team_check(&t, &why));    /* Quirky (24) */
    t = the_team; t.member[0].moves[0] = t.member[0].moves[1]; CHECK(!gc_custom_team_check(&t, &why));   /* repeated */
    t = the_team; t.member[0].moves[3] = PR_MOVE_COUNT; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.member[0].n_items = 6; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.member[0].items[0].key = "NOT_AN_ITEM"; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.member[0].items[0].key = NULL; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.member[0].items[0].stack = 0; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.member[0].items[0].stack = 100; CHECK(!gc_custom_team_check(&t, &why));
    t = the_team; t.passive = -1; CHECK(gc_custom_team_check(&t, &why));
}

/* A double battle (Prosciutto & Pesci, lorenzo 2026-11-22): an ordinary single trainer wave becomes the trainer's double variant; the members
 * alternate between the trainer's and the partner's slots, two come out, the battle is played to its end, and the double survives a save. */
static void test_doubles(void)
{
    make_team();
    the_team.name = "Prosciutto & Pesci";
    the_team.passive = -1;
    the_team.n = 4;
    the_team.member[3] = the_team.member[1];
    the_team.member[3].species = SPECIES_ID_GENGAR;
    the_team.member[3].ability_slot = 0;
    the_team.member[3].moves[0] = MOVE_ID_SHADOW_BALL; the_team.member[3].moves[2] = 0;
    the_team.doubles = true;
    answer_yes = true;
    calls = accepted_calls = bad_calls = 0;
    on_event = NULL;
    new_run_in(&run, &sys, "trainer-team-1", &(gc_custom_hooks){NULL, NULL, NULL, NULL, NULL, h_trainer});
    int steps = 0;
    while (!accepted_calls && steps++ < 4000) CHECK(bot_step(&run, false));
    CHECK(accepted_calls == 1 && bad_calls == 0);   /* the hook saw a single wave */
    const int wave = run.wave;
    CHECK(run.double_battle && run.trainer_variant == TRAINER_VARIANT_DOUBLE && run.n_enemy == 4);
    for (int i = 0; i < 4; i++) CHECK(run.enemy[i].b.trainer_slot == (i % 2 ? TRAINER_SLOT_TRAINER_PARTNER : TRAINER_SLOT_TRAINER));
    for (int k = 0; k < GC_TNAME_COUNT_; k++) CHECK(run.trainer_names[k] && !strcmp(run.trainer_names[k], "Prosciutto & Pesci"));
    gc_event e;
    while (gc_run_next_event(&run, &e)) {}
    /* the save point keeps the double */
    CHECK(gc_run_can_save(&run));
    static uint8_t buf[GC_SAVE_MAX];
    const size_t n = gc_run_save(&run, buf, sizeof buf);
    CHECK(n > 0);
    gc_system_init_defaults(&back_sys);
    memset(&back, 0, sizeof back);
    const char *why = "";
    gc_run_new(&back, GAME_MODES_CLASSIC, "other", 1);
    back.sys = &back_sys;
    CHECK(gc_run_load(&back, buf, n, &why));
    CHECK(back.double_battle && back.trainer_variant == TRAINER_VARIANT_DOUBLE && back.n_enemy == 4);
    /* two on the field, then the battle is played out: every member faints and the run moves on */
    CHECK(run.bt.double_battle);
    int seen_partner_field = 0;
    for (int i = 0; i < 600 && run.wave == wave && run.screen.kind != GC_SCREEN_REWARD; i++) {
        if (run.bt.field[2] && run.bt.field[3]) seen_partner_field++;   /* two of theirs on the field */
        if (!bot_step(&run, false)) break;
    }
    CHECK(seen_partner_field > 0);
    for (int i = 0; i < 4; i++) CHECK(run.enemy[i].b.hp <= 0);
    /* the next trainer wave is offered as an ordinary single one again */
    the_team.doubles = false;
    answer_yes = false;
    for (int i = 0; i < 4000 && calls < 2; i++) if (!bot_step(&run, false)) break;
    CHECK(calls >= 2 && bad_calls == 0);
    gc_custom_team t = the_team;
    t.doubles = true; t.n = 1;
    CHECK(!gc_custom_team_check(&t, &why));   /* a double needs two members */
    t.n = 2;
    CHECK(gc_custom_team_check(&t, &why));
}

/* A team's weather for its fight (Howler's fog, lorenzo 2026-11-30: "right before the fight the weather condition for the fight is set to
 * fog", for the whole fight, the weather before it put back after): the arena has the fog with no turn limit from the start of the wave, with
 * its start message; the weather before it is the one the same seed has with no team; a save at the wave's save point keeps both; at the next
 * wave's arena the weather before it is back (or the new biome's), and nothing is pending any more. */
static bool saw_fog_start;
static void fog_events(const gc_event *e) { if (e->msg.key && !strcmp(e->msg.key, pr_weather_key(WEATHER_TYPE_FOG, PR_WEATHER_START))) saw_fog_start = true; }
static void test_fight_weather(void)
{
    /* the arena's weather at the wave with no team */
    make_team();
    answer_yes = false;
    calls = accepted_calls = bad_calls = 0;
    on_event = NULL;
    new_run_in(&ctl, &ctl_sys, "trainer-team-2", &(gc_custom_hooks){NULL, NULL, NULL, NULL, NULL, h_trainer});
    for (int i = 0; i < 4000 && !calls; i++) CHECK(bot_step(&ctl, false));
    CHECK(calls == 1);
    const int before = ctl.bt.weather, before_turns = ctl.bt.weather_turns_left;
    CHECK(before != WEATHER_TYPE_FOG);
    CHECK(!gc_int(&ctl)->fight_weather.pending);

    make_team();
    the_team.weather = WEATHER_TYPE_FOG;
    answer_yes = true;
    calls = accepted_calls = 0;
    saw_fog_start = false;
    on_event = fog_events;
    new_run_in(&run, &sys, "trainer-team-2", &(gc_custom_hooks){NULL, NULL, NULL, NULL, NULL, h_trainer});
    for (int i = 0; i < 4000 && !accepted_calls; i++) CHECK(bot_step(&run, false));
    CHECK(accepted_calls == 1 && run.wave == ctl.wave && run.biome == ctl.biome);
    gc_event e;
    while (gc_run_next_event(&run, &e)) fog_events(&e);
    CHECK(saw_fog_start);
    CHECK(run.bt.weather == WEATHER_TYPE_FOG && run.bt.weather_turns_left == 0 && run.bt.weather_max_duration == 0);
    const gc_internal *in = gc_int(&run);
    CHECK(in->fight_weather.pending && in->fight_weather.weather == before && in->fight_weather.turns_left == before_turns);
    CHECK(rng_hash(&run) == rng_hash(&ctl));   /* the fog draws nothing */

    /* the save point keeps the fog and the weather to put back */
    CHECK(gc_run_can_save(&run));
    static uint8_t buf[GC_SAVE_MAX];
    const size_t n = gc_run_save(&run, buf, sizeof buf);
    CHECK(n > 0);
    gc_system_init_defaults(&back_sys);
    memset(&back, 0, sizeof back);
    const char *why = "";
    gc_run_new(&back, GAME_MODES_CLASSIC, "other", 1);
    back.sys = &back_sys;
    CHECK(gc_run_load(&back, buf, n, &why));
    CHECK(back.bt.weather == WEATHER_TYPE_FOG && back.bt.weather_turns_left == 0);
    CHECK(gc_int(&back)->fight_weather.pending && gc_int(&back)->fight_weather.weather == before);

    /* the fight: fog all through it (the bot's moves and the team's set no weather) */
    const int wave = run.wave, biome = run.biome;
    answer_yes = false;
    on_event = NULL;
    int fog_turns = 0;
    for (int i = 0; i < 4000 && run.wave == wave; i++) {
        if (run.in_battle && run.screen.kind == GC_SCREEN_COMMAND) { CHECK(run.bt.weather == WEATHER_TYPE_FOG); fog_turns++; }
        if (!bot_step(&run, false)) break;
    }
    CHECK(fog_turns > 0 && run.wave == wave + 1);
    /* the next wave's arena: the weather before the fight is back (a new biome rolls its own), nothing pending */
    CHECK(!gc_int(&run)->fight_weather.pending);
    if (run.biome == biome) CHECK(run.bt.weather == before && run.bt.weather_turns_left == before_turns);
    else CHECK(run.bt.weather != WEATHER_TYPE_FOG || before == WEATHER_TYPE_FOG);

    /* game-core refuses a weather that is not a WeatherType */
    gc_custom_team t = the_team;
    t.weather = WEATHER_TYPE_STRONG_WINDS + 1;
    CHECK(!gc_custom_team_check(&t, &why));
    t.weather = WEATHER_TYPE_FOG;
    CHECK(gc_custom_team_check(&t, &why));
}

int main(void)
{
    test_check();
    test_identical();
    test_team_replaces_party();
    test_member_passive();
    test_wave_rule();
    test_items_replaced();
    test_name_does_not_leak();
    test_items_do_not_leak();
    test_levels();
    test_save_load();
    test_refused();
    test_doubles();
    test_fight_weather();
    test_made_in_heaven();
    test_the_world();
    test_perfect_being();
    test_over_heaven();
    printf("custom_trainer_test: %d checks, 0 failed\n", checks);
    return 0;
}

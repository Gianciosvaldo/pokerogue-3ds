/* Upstream's own achievements (gc/up_achv.h) at the places the game calls them: each hook, driven where it sits (a real battle for a hit, a heal, a level and a
 * catch; the functions themselves for a friendship, the dex IVs, an item, the wallet, an egg), and what must NOT unlock. A hook that is taken out of game-core
 * or battle-core makes one of these fail (tools/upachvhookplant.sh plants each). Spec reading: upstream's validateAchv call sites, quoted at each hook. */
#include "../src/internal.h"
#include "gc/up_achv.h"
#include "pr_item_forms.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run;
static gc_system sys;
static int checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "up_achv events FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static void settle(void) { gc_event ev; while (gc_run_next_event(&run, &ev)) {} }
static int count_unlocked(void)
{
    int n = 0;
    for (int i = 0; i < GC_UACHV_COUNT; i++) n += gc_up_achv_unlocked(&sys, i);
    return n;
}
/* exactly these achievements are unlocked (-1: none), no other */
static bool only(int a, int b, int c)
{
    const int list[3] = {a, b, c};
    for (int i = 0; i < GC_UACHV_COUNT; i++) {
        bool in = false;
        for (int k = 0; k < 3; k++) in |= list[k] == i;
        if (gc_up_achv_unlocked(&sys, i) != in) return false;
    }
    return true;
}

/* wave 1 of a fresh Classic run, a Bulbasaur and its foe with only Splash */
static pr_pokemon *start(int move, pr_pokemon **foe, const char *seed)
{
    const char *why = NULL;
    memset(&run, 0, sizeof run);
    gc_system_init_defaults(&sys);
    gc_run_new(&run, GAME_MODES_CLASSIC, seed, 777);
    run.sys = &sys;
    sys.dex[SPECIES_ID_BULBASAUR].caught_attr = 1u | 4u | 128u;
    sys.starters[SPECIES_ID_BULBASAUR].ability_attr = 7;
    sys.dex[SPECIES_ID_BULBASAUR].nature_attr = 0xFFFFFFFFu;
    gc_starter s = {.species = SPECIES_ID_BULBASAUR, .tera_type = -1, .moves = {(uint16_t)move}};
    memset(s.ivs, 15, sizeof s.ivs);
    CHECK(gc_run_set_starters(&run, &s, 1, &why));
    settle();
    CHECK(run.screen.kind == GC_SCREEN_COMMAND);
    pr_pokemon *p = run.bt.field[0], *f = run.bt.field[2];
    CHECK(p && f);
    p->moves[0] = (uint16_t)move; p->n_moves = 1; p->pp_used[0] = 0;
    f->moves[0] = MOVE_ID_SPLASH; f->n_moves = 1; f->pp_used[0] = 0;
    *foe = f;
    return p;
}
static void fight(void)
{
    const char *why = NULL;
    gc_choice c = {GC_CH_FIGHT, 0, -1, 0};
    run.n_battle_events = 0;
    CHECK(gc_run_choose(&run, &c, &why));
    settle();
}

/* ---- a hit, a heal and a level in a real battle ---- */
static void battle_amounts(void)
{
    pr_pokemon *foe;
    /* a Tackle for 250 or more (not 1000): the foe has 1 Defense and 100000 HP, the attacker 100 Attack */
    pr_pokemon *p = start(MOVE_ID_TACKLE, &foe, "up-achv-hit");
    CHECK(count_unlocked() == 0);
    p->stats[STAT_ATK] = 100;
    foe->stats[STAT_DEF] = 1; foe->stats[STAT_HP] = 100000; foe->hp = 100000;
    fight();
    CHECK(sys.stats.highest_damage >= 250 && sys.stats.highest_damage < 1000);
    CHECK(only(GC_UACHV_250_DMG, -1, -1));
    /* a hit of 2500 or more: all three below 10000 */
    p = start(MOVE_ID_TACKLE, &foe, "up-achv-hit-big");
    p->stats[STAT_ATK] = 1000;
    foe->stats[STAT_DEF] = 1; foe->stats[STAT_HP] = 1000000; foe->hp = 1000000;
    fight();
    CHECK(sys.stats.highest_damage >= 2500 && sys.stats.highest_damage < 10000);
    CHECK(only(GC_UACHV_250_DMG, GC_UACHV_1000_DMG, GC_UACHV_2500_DMG));
    /* a foe's hit on the player never counts */
    p = start(MOVE_ID_SPLASH, &foe, "up-achv-foe-hit");
    foe->moves[0] = MOVE_ID_TACKLE; foe->stats[STAT_ATK] = 5000; foe->stats[STAT_HP] = 1000000; foe->hp = 1000000;
    p->stats[STAT_HP] = 100000; p->hp = 100000; p->stats[STAT_DEF] = 1;
    fight();
    CHECK(p->hp < 100000 && count_unlocked() == 0);

    /* a heal of 1000 or more: Recover from a quarter of 6000 HP (3000) */
    p = start(MOVE_ID_RECOVER, &foe, "up-achv-heal");
    p->stats[STAT_HP] = 6000; p->hp = 1500;
    fight();
    CHECK(sys.gstats.highest_heal >= 1000 && sys.gstats.highest_heal < 10000);
    CHECK(gc_up_achv_unlocked(&sys, GC_UACHV_250_HEAL) && gc_up_achv_unlocked(&sys, GC_UACHV_1000_HEAL) && !gc_up_achv_unlocked(&sys, GC_UACHV_10000_HEAL));

    /* a level: a Rare Candy on a Pokemon of level 99 (it ignores the wave's level cap) -> LevelUpPhase 99 -> 100 */
    p = start(MOVE_ID_TACKLE, &foe, "up-achv-level");
    run.party[0].b.level = 99;
    run.party[0].exp = 12345;
    gc_mon_recalc(&run, &run.party[0]);
    gc_offer o;
    memset(&o, 0, sizeof o);
    o.key = "RARE_CANDY";
    o.arg = -1;
    o.target = gc_reward_target(o.key);
    const char *why = NULL;
    CHECK(gc_port_apply_reward(&run, &o, 0, -1, &why));
    fight();   /* the LevelUpPhase it queued runs before the turn */
    CHECK(run.party[0].b.level == 100 && sys.gstats.highest_level >= 100);
    CHECK(only(GC_UACHV_LV_100, -1, -1));
}

/* ---- callbacks battle-core makes: Terastallization, Baton Pass ---- */
static void battle_callbacks(void)
{
    pr_pokemon *foe;
    pr_pokemon *p = start(MOVE_ID_SPLASH, &foe, "up-achv-callbacks");
    CHECK(run.bt.achievement_check);
    /* TeraPhase.end of the player's Pokemon: Terastallize; a Stellar one adds the secret one */
    p->tera_type = POKEMON_TYPE_FIRE;
    run.bt.player_teras_used_known = true;
    pr_tera_end(&run.bt, p);
    CHECK(only(GC_UACHV_TERASTALLIZE, -1, -1));
    p->tera_type = POKEMON_TYPE_STELLAR;
    pr_tera_end(&run.bt, p);
    CHECK(only(GC_UACHV_TERASTALLIZE, GC_UACHV_STELLAR_TERASTALLIZE, -1));
    /* a foe's Terastallization counts for nothing */
    p = start(MOVE_ID_SPLASH, &foe, "up-achv-foe-tera");
    foe->tera_type = POKEMON_TYPE_STELLAR;
    pr_tera_end(&run.bt, foe);
    CHECK(count_unlocked() == 0);

    /* Baton Pass: a stat at +6 handed to the player's Pokemon (not +5, and not to a foe) */
    p = start(MOVE_ID_SPLASH, &foe, "up-achv-baton");
    pr_pokemon from = *p;
    memset(from.stat_stages, 0, sizeof from.stat_stages);
    from.stat_stages[STAT_SPD] = 5;
    pr_transfer_summon(&run.bt, p, &from);
    CHECK(count_unlocked() == 0);
    from.stat_stages[STAT_SPD] = 6;
    pr_transfer_summon(&run.bt, foe, &from);
    CHECK(count_unlocked() == 0);
    pr_transfer_summon(&run.bt, p, &from);
    CHECK(only(GC_UACHV_TRANSFER_MAX_STAT_STAGE, -1, -1));
}

/* ---- the profile's own functions: friendship, the dex's IVs, an item, the wallet ---- */
static void profile_functions(void)
{
    gc_mon m;
    memset(&m, 0, sizeof m);
    m.b.species = SPECIES_ID_BULBASAUR;
    m.b.friendship = 250;
    gc_system_init_defaults(&sys);
    gc_system_add_friendship(&sys, NULL, &m, 4, false);
    CHECK(m.b.friendship == 254 && count_unlocked() == 0);
    gc_system_add_friendship(&sys, NULL, &m, -10, false);
    CHECK(m.b.friendship == 244 && count_unlocked() == 0);
    gc_system_add_friendship(&sys, NULL, &m, 100, true);   /* capped at 200 (the Rare Candy cap): never gets there */
    CHECK(m.b.friendship < 255 && count_unlocked() == 0);
    m.b.friendship = 250;
    gc_system_add_friendship(&sys, NULL, &m, 5, false);
    CHECK(m.b.friendship == 255 && only(GC_UACHV_MAX_FRIENDSHIP, -1, -1));
    gc_system_init_defaults(&sys);
    m.b.friendship = 254;
    gc_system_add_friendship(NULL, NULL, &m, 1, false);   /* no profile (football): no achievement, no crash */
    CHECK(m.b.friendship == 255 && count_unlocked() == 0);

    /* PERFECT_IVS: every IV of one dex entry at 31 (the best of everything the player has seen of the line), for each species of the line */
    gc_system_init_defaults(&sys);
    const uint8_t some[6] = {31, 31, 31, 0, 0, 0}, rest[6] = {0, 0, 0, 31, 31, 30}, last[6] = {1, 2, 3, 4, 5, 31}, nearly[6] = {31, 31, 31, 31, 31, 30};
    gc_system_update_species_dex_ivs(&sys, SPECIES_ID_IVYSAUR, nearly);
    CHECK(count_unlocked() == 0);
    gc_system_update_species_dex_ivs(&sys, SPECIES_ID_IVYSAUR, some);
    gc_system_update_species_dex_ivs(&sys, SPECIES_ID_IVYSAUR, rest);
    CHECK(count_unlocked() == 0);   /* the best of each stat so far: 31 31 31 31 31 30 */
    gc_system_update_species_dex_ivs(&sys, SPECIES_ID_IVYSAUR, last);   /* the last stat's 31 completes it */
    CHECK(only(GC_UACHV_PERFECT_IVS, -1, -1));
    gc_system_init_defaults(&sys);
    const uint8_t perfect[6] = {31, 31, 31, 31, 31, 31};
    gc_system_update_species_dex_ivs(&sys, SPECIES_ID_VENUSAUR, perfect);   /* the line: its own entry and the prevolutions' */
    CHECK(only(GC_UACHV_PERFECT_IVS, -1, -1) && sys.dex[SPECIES_ID_BULBASAUR].ivs[0] == 31);
    gc_system_init_defaults(&sys);
    gc_system_update_species_dex_ivs(NULL, SPECIES_ID_VENUSAUR, perfect);

    /* an item added: the Mini Black Hole, and nothing else of the held items */
    memset(&run, 0, sizeof run);
    gc_system_init_defaults(&sys);
    run.sys = &sys;
    gc_item_add(&run, "LEFTOVERS", -1, 5, 1);
    gc_item_add(&run, "TURN_HELD_ITEM_TRANSFER_NOT_IT", -1, 5, 1);
    CHECK(count_unlocked() == 0);
    gc_item_add(&run, "MINI_BLACK_HOLE", -1, 5, 1);
    CHECK(only(GC_UACHV_MINI_BLACK_HOLE, -1, -1));

    /* the wallet: addMoney raises it (gc_ev_money with a gain), spending never unlocks, the Golden Punch's money (battle-core's copy) does */
    memset(&run, 0, sizeof run);
    gc_system_init_defaults(&sys);
    run.sys = &sys;
    run.money = 9999;
    gc_ev_money(&run, 1);
    CHECK(count_unlocked() == 0);   /* 9999 is what the wallet held: nothing was added to it for 10K to see */
    run.money = 10000;
    gc_ev_money(&run, 1);
    CHECK(only(GC_UACHV_10K_MONEY, -1, -1));
    run.money = 5000000;
    gc_ev_money(&run, -50);
    CHECK(only(GC_UACHV_10K_MONEY, -1, -1));   /* a spend (negative change) validates nothing */
    gc_ev_money(&run, 50);
    CHECK(count_unlocked() == 3 && gc_up_achv_unlocked(&sys, GC_UACHV_1M_MONEY) && !gc_up_achv_unlocked(&sys, GC_UACHV_10M_MONEY));
    gc_system_init_defaults(&sys);
    run.money = 50;
    run.bt.money = 120000;
    gc_wallet_from_battle(&run);
    CHECK(run.money == 120000 && only(GC_UACHV_10K_MONEY, GC_UACHV_100K_MONEY, -1));
}

/* ---- eggs ---- */
static int species_with(unsigned rarity_bits)
{
    for (int id = 1; id <= 1025; id++) {
        const pr_species *sp = gc_species(id);
        if (sp && sp->rarity == rarity_bits) return id;
    }
    return 0;
}

static void eggs(void)
{
    const int kinds[3][2] = {{1, GC_UACHV_HATCH_SUB_LEGENDARY}, {2, GC_UACHV_HATCH_LEGENDARY}, {4, GC_UACHV_HATCH_MYTHICAL}};
    for (int k = 0; k < 4; k++) {
        pr_pokemon *foe;
        pr_pokemon *p = start(MOVE_ID_SPLASH, &foe, "up-achv-egg");
        (void)p;
        const int species = k < 3 ? species_with((unsigned)kinds[k][0]) : SPECIES_ID_BULBASAUR;
        CHECK(species > 0);
        sys.n_eggs = 1;
        sys.eggs[0] = (gc_egg){.id = 900u + (unsigned)k, .hatch_waves = 0, .species = (uint16_t)species, .tier = 0, .is_shiny = k == 3};
        CHECK(gc_system_hatch_ready_eggs(&run) == 1);
        if (k < 3) CHECK(only(kinds[k][1], -1, -1) || only(kinds[k][1], GC_UACHV_HATCH_SHINY, -1));   /* a lucky shiny roll is allowed */
        else CHECK(only(GC_UACHV_HATCH_SHINY, -1, -1));
        if (k < 3) CHECK(gc_up_achv_unlocked(&sys, kinds[k][1]));
    }
    /* a plain egg of an ordinary species unlocks none of the rarity ones */
    pr_pokemon *foe;
    start(MOVE_ID_SPLASH, &foe, "up-achv-egg-plain");
    sys.n_eggs = 1;
    sys.eggs[0] = (gc_egg){.id = 950u, .hatch_waves = 0, .species = SPECIES_ID_BULBASAUR, .tier = 0};
    CHECK(gc_system_hatch_ready_eggs(&run) == 1);
    CHECK(!gc_up_achv_unlocked(&sys, GC_UACHV_HATCH_SUB_LEGENDARY) && !gc_up_achv_unlocked(&sys, GC_UACHV_HATCH_LEGENDARY) && !gc_up_achv_unlocked(&sys, GC_UACHV_HATCH_MYTHICAL));
}

/* ---- a catch: the ball is thrown at a foe made into each kind of Pokemon ---- */
static bool throw_master(void)
{
    const char *why = NULL;
    run.pokeballs[POKEBALL_TYPE_MASTER_BALL] = 2;
    gc_choice c = {GC_CH_BALL, (int16_t)POKEBALL_TYPE_MASTER_BALL, 0, 0};
    const bool ok = gc_run_choose(&run, &c, &why);
    for (int step = 0; ok && step < 200; step++) {
        settle();
        gc_choice a;
        memset(&a, 0, sizeof a);
        const gc_screen *s = gc_run_screen(&run);
        if (s->kind == GC_SCREEN_LEARN_MOVE) { a.kind = GC_CH_FORGET; a.a = -1; }
        else if (s->kind == GC_SCREEN_EVOLVE) { a.kind = GC_CH_CANCEL; a.a = 1; }
        else if (s->kind == GC_SCREEN_CHECK_SWITCH) a.kind = GC_CH_CONFIRM;
        else break;
        CHECK(gc_run_choose(&run, &a, &why));
    }
    return ok;
}

static int species_hidden_ability(void)
{
    for (int id = 1; id <= 1025; id++) {
        const pr_species *sp = gc_species(id);
        if (sp && sp->rarity == 0 && pr_forms[sp->form0].ability_hidden) return id;
    }
    return 0;
}

static void catches(void)
{
    const int sub = species_with(1), leg = species_with(2), myth = species_with(4), hidden = species_hidden_ability();
    CHECK(sub && leg && myth && hidden);
    const struct { int species, ability_index, want; } t[] = {
        {sub, 0, GC_UACHV_CATCH_SUB_LEGENDARY}, {leg, 0, GC_UACHV_CATCH_LEGENDARY}, {myth, 0, GC_UACHV_CATCH_MYTHICAL},
        {hidden, 2, GC_UACHV_HIDDEN_ABILITY}, {hidden, 1, -1}, {hidden, 0, -1},
    };
    for (unsigned i = 0; i < sizeof t / sizeof *t; i++) {
        pr_pokemon *foe;
        start(MOVE_ID_SPLASH, &foe, "up-achv-catch");
        gc_mon *e = &run.enemy[0];
        e->b.species = (uint16_t)t[i].species;
        e->b.form = 0;
        e->b.fusion_species = 0;
        e->ability_index = (uint8_t)t[i].ability_index;
        e->b.ability_index = (int8_t)t[i].ability_index;
        e->b.shiny = false;
        CHECK(throw_master());
        CHECK(run.n_party == 2);   /* it joined */
        if (t[i].want >= 0) CHECK(only(t[i].want, -1, -1));
        else CHECK(count_unlocked() == 0);
    }
    /* a fused catch: the hidden ability is the fusion half's; the catch counts the first species' rarity only */
    {
        pr_pokemon *foe;
        start(MOVE_ID_SPLASH, &foe, "up-achv-catch-fused");
        gc_mon *e = &run.enemy[0];
        e->b.species = SPECIES_ID_CATERPIE;
        e->b.form = 0;
        e->ability_index = 0; e->b.ability_index = 0;
        e->b.fusion_species = (uint16_t)hidden;
        e->b.fusion_form = 0;
        e->b.fusion_ability_index = 2;
        CHECK(throw_master());
        CHECK(only(GC_UACHV_HIDDEN_ABILITY, -1, -1));
    }
    /* the sixth shiny member: five shiny already in the party, a shiny catch makes six */
    {
        pr_pokemon *foe;
        start(MOVE_ID_SPLASH, &foe, "up-achv-catch-party");
        while (run.n_party < 5) {
            const int k = run.n_party++;
            run.party[k] = run.party[0];
            run.party[k].b.id = run.party[0].b.id + 1000u * (uint32_t)k;
            run.party[k].b.on_field = false;
            run.party_order[k] = (int8_t)k;
            run.bt.n_party[0] = (uint8_t)run.n_party;
            run.bt.party[0][k] = &run.party[k].b;
        }
        for (int k = 0; k < 5; k++) run.party[k].b.shiny = true;
        run.enemy[0].b.species = SPECIES_ID_CATERPIE;
        run.enemy[0].b.fusion_species = 0;
        run.enemy[0].b.shiny = false;
        CHECK(throw_master());
        CHECK(run.n_party == 6 && count_unlocked() == 0);   /* six, one of them not shiny */
        start(MOVE_ID_SPLASH, &foe, "up-achv-catch-party");
        while (run.n_party < 5) {
            const int k = run.n_party++;
            run.party[k] = run.party[0];
            run.party[k].b.id = run.party[0].b.id + 1000u * (uint32_t)k;
            run.party[k].b.on_field = false;
            run.party_order[k] = (int8_t)k;
            run.bt.n_party[0] = (uint8_t)run.n_party;
            run.bt.party[0][k] = &run.party[k].b;
        }
        for (int k = 0; k < 5; k++) run.party[k].b.shiny = true;
        run.enemy[0].b.species = SPECIES_ID_CATERPIE;
        run.enemy[0].b.fusion_species = 0;
        run.enemy[0].b.shiny = true;
        CHECK(throw_master());
        CHECK(run.n_party == 6 && only(GC_UACHV_SHINY_PARTY, -1, -1));
    }
}

/* ---- the wild encounter itself: a shiny foe in view, a party of six shiny, a Breeder in Space (the functions the encounter and the victory call) ---- */
static void functions(void)
{
    gc_mon m;
    memset(&m, 0, sizeof m);
    m.b.species = SPECIES_ID_BULBASAUR;
    gc_system_init_defaults(&sys);
    CHECK(gc_up_achv_saw(&sys, &m) == 0 && count_unlocked() == 0);
    m.b.shiny = true;
    CHECK(gc_up_achv_saw(&sys, &m) == 1 && only(GC_UACHV_SEE_SHINY, -1, -1) && gc_up_achv_saw(&sys, &m) == 0);
    gc_system_init_defaults(&sys);
    m.b.shiny = false; m.b.fusion_species = SPECIES_ID_CATERPIE; m.fusion_shiny = true;
    CHECK(gc_up_achv_saw(&sys, &m) == 1);   /* isShiny(): the fusion half's shine counts */
    gc_system_init_defaults(&sys);
    CHECK(gc_up_achv_trainer_won(&sys, BIOME_ID_FOREST, TRAINER_TYPE_BREEDER) == 0 && gc_up_achv_trainer_won(&sys, BIOME_ID_SPACE, TRAINER_TYPE_YOUNGSTER) == 0);
    CHECK(count_unlocked() == 0);
    CHECK(gc_up_achv_trainer_won(&sys, BIOME_ID_SPACE, TRAINER_TYPE_EXPERT_POKEMON_BREEDER) == 1 && only(GC_UACHV_BREEDERS_IN_SPACE, -1, -1));
    gc_system_init_defaults(&sys);
    CHECK(gc_up_achv_trainer_won(&sys, BIOME_ID_SPACE, TRAINER_TYPE_BREEDER) == 1);
}


/* ---- the end of a run: a Daily win (once per seed), a Challenge win (its challenge achievements), a Classic win (CLASSIC_VICTORY, no challenge one) ---- */
static void finish(bool victory)
{
    gc_rphase phase = gc_rp(RP_GAME_OVER, victory, 0, 0);
    CHECK(!gc_phase_start(&run, &phase));
}

static void run_ends(void)
{
    const char *why = NULL;
    /* Daily: the first clear of the seed counts and unlocks; a repeat or a defeat does not; another mode does not */
    for (int k = 0; k < 4; k++) {
        gc_system_init_defaults(&sys);
        memset(&run, 0, sizeof run);
        gc_run_new(&run, GAME_MODES_DAILY, "up-achv-daily", 777);
        CHECK(gc_run_start_daily(&run, &why));
        run.sys = &sys;
        if (k == 1) run.daily_cleared_before = true;
        if (k == 3) run.run.mode = GAME_MODES_CLASSIC;
        const uint32_t before = sys.gstats.daily_run_sessions_won;
        gc_int(&run)->rq.waiting = false;
        gc_rq_unshift(&run, gc_rp(RP_GAME_OVER, k == 2 ? 0 : 1, 0, 0));
        gc_run_until_screen(&run);
        if (k == 0) CHECK(sys.gstats.daily_run_sessions_won == before + 1 && only(GC_UACHV_DAILY_VICTORY, -1, -1) && run.screen.kind == GC_SCREEN_CLEAR);
        else CHECK(sys.gstats.daily_run_sessions_won == before && !gc_up_achv_unlocked(&sys, GC_UACHV_DAILY_VICTORY));
    }
    /* Challenge: Single Type Grass with a Bulbasaur: MONO_GRASS, alongside the Classic victory ones; the same win in a Classic run has no MONO_GRASS */
    for (int challenge = 0; challenge < 2; challenge++) {
        gc_system_init_defaults(&sys);
        memset(&run, 0, sizeof run);
        gc_run_new(&run, challenge ? GAME_MODES_CHALLENGE : GAME_MODES_CLASSIC, "up-achv-challenge", 777);
        if (challenge) {
            gc_challenge_set cs;
            memset(&cs, 0, sizeof cs);
            cs.value[CHALLENGES_SINGLE_TYPE] = 12;
            CHECK(gc_run_set_challenges(&run, &cs, &why));
        }
        gc_starter st = {.species = SPECIES_ID_BULBASAUR, .tera_type = -1};
        memset(st.ivs, 15, 6);
        CHECK(gc_run_set_starters(&run, &st, 1, &why));
        run.sys = &sys;
        run.wave = 200;
        if (!challenge) sys.stats.ribbons_owned = 9;   /* the win's ribbon is the tenth */
        finish(true);
        CHECK(run.terminal_result == 2 && sys.stats.classic_wins == 1);
        if (challenge) CHECK(only(GC_UACHV_CLASSIC_VICTORY, GC_UACHV_UNEVOLVED_CLASSIC_VICTORY, GC_UACHV_MONO_GRASS));
        else CHECK(sys.stats.ribbons_owned == 10 && only(GC_UACHV_CLASSIC_VICTORY, GC_UACHV_UNEVOLVED_CLASSIC_VICTORY, GC_UACHV_10_RIBBONS));
    }
    /* a defeat in a Challenge run wins no challenge achievement */
    gc_system_init_defaults(&sys);
    memset(&run, 0, sizeof run);
    gc_run_new(&run, GAME_MODES_CHALLENGE, "up-achv-challenge-loss", 777);
    gc_challenge_set cs;
    memset(&cs, 0, sizeof cs);
    cs.value[CHALLENGES_SINGLE_TYPE] = 12;
    CHECK(gc_run_set_challenges(&run, &cs, &why));
    gc_starter st = {.species = SPECIES_ID_BULBASAUR, .tera_type = -1};
    memset(st.ivs, 15, 6);
    CHECK(gc_run_set_starters(&run, &st, 1, &why));
    run.sys = &sys;
    run.wave = 20;
    finish(false);
    CHECK(count_unlocked() == 0);
}

/* ---- encounter and victory sites: a shiny wild foe in view (found by seed), a Breeder beaten in Space ---- */
static void sites(void)
{
    /* EncounterPhase: a wild Pokemon on the field that is shiny -> SEE_SHINY. Wild shininess is a draw of the run's seed, so look for a seed that has one */
    bool found = false;
    for (int i = 0; i < 40000 && !found; i++) {
        char seed[32];
        snprintf(seed, sizeof seed, "up-achv-shiny-%d", i);
        pr_pokemon *foe;
        start(MOVE_ID_SPLASH, &foe, seed);
        if (run.n_enemy >= 1 && run.battle_type == BATTLE_TYPE_WILD && run.enemy[0].b.shiny) {
            found = true;
            CHECK(only(GC_UACHV_SEE_SHINY, -1, -1));
        } else CHECK(!gc_up_achv_unlocked(&sys, GC_UACHV_SEE_SHINY));
    }
    CHECK(found);

    /* TrainerVictoryPhase: a Breeder or Expert Pokemon Breeder beaten in Space; not in another biome, not another trainer, and not a custom team on a Breeder's wave */
    const struct { int biome, trainer; bool want; } t[] = {
        {BIOME_ID_SPACE, TRAINER_TYPE_BREEDER, true}, {BIOME_ID_SPACE, TRAINER_TYPE_EXPERT_POKEMON_BREEDER, true},
        {BIOME_ID_FOREST, TRAINER_TYPE_BREEDER, false}, {BIOME_ID_SPACE, TRAINER_TYPE_YOUNGSTER, false},
    };
    for (unsigned i = 0; i < sizeof t / sizeof *t; i++) {
        pr_pokemon *foe;
        start(MOVE_ID_SPLASH, &foe, "up-achv-breeder");
        run.biome = t[i].biome;
        run.trainer_type = t[i].trainer;
        gc_rphase ph = gc_rp(RP_TRAINER_VICTORY, 0, 0, 0);
        CHECK(gc_phase_start(&run, &ph));
        if (t[i].want) CHECK(only(GC_UACHV_BREEDERS_IN_SPACE, -1, -1));
        else CHECK(count_unlocked() == 0);
    }
    /* ... and not when the team is a custom one (a JoJo character's) on a Breeder's wave */
    {
        pr_pokemon *foe;
        start(MOVE_ID_SPLASH, &foe, "up-achv-breeder");
        run.biome = BIOME_ID_SPACE;
        run.trainer_type = TRAINER_TYPE_BREEDER;
        run.battle_type = BATTLE_TYPE_TRAINER;
        snprintf(gc_int(&run)->custom_trainer_name, sizeof gc_int(&run)->custom_trainer_name, "%s", "Jotaro");
        CHECK(gc_custom_trainer_named(&run));
        gc_rphase ph = gc_rp(RP_TRAINER_VICTORY, 0, 0, 0);
        CHECK(gc_phase_start(&run, &ph));
        CHECK(count_unlocked() == 0);
    }
}

/* ---- EncounterPhase: SEE_SHINY needs a WILD battle, SHINY_PARTY (six shiny) any battle; and the party is looked at when the first battle of a run begins ---- */
static void encounter(void)
{
    pr_pokemon *foe;
    start(MOVE_ID_SPLASH, &foe, "up-achv-encounter");
    run.n_enemy = 1;
    run.enemy[0].b.shiny = true;
    for (int type = 0; type < 3; type++) {
        gc_system_init_defaults(&sys);
        run.battle_type = type == 0 ? BATTLE_TYPE_WILD : type == 1 ? BATTLE_TYPE_TRAINER : BATTLE_TYPE_MYSTERY_ENCOUNTER;
        CHECK(gc_up_achv_encounter(&sys, &run) == (type == 0));
        if (type == 0) CHECK(only(GC_UACHV_SEE_SHINY, -1, -1));
        else CHECK(count_unlocked() == 0);
    }
    /* six shiny Pokemon in the party: in any battle */
    for (int type = 0; type < 3; type++) {
        gc_system_init_defaults(&sys);
        run.battle_type = type == 0 ? BATTLE_TYPE_WILD : type == 1 ? BATTLE_TYPE_TRAINER : BATTLE_TYPE_MYSTERY_ENCOUNTER;
        run.enemy[0].b.shiny = false;
        run.n_party = 6;
        for (int i = 0; i < 6; i++) { run.party[i].b.species = SPECIES_ID_RATTATA; run.party[i].b.shiny = true; }
        CHECK(gc_up_achv_encounter(&sys, &run) == 1 && only(GC_UACHV_SHINY_PARTY, -1, -1));
        run.party[5].b.shiny = false;
        gc_system_init_defaults(&sys);
        CHECK(gc_up_achv_encounter(&sys, &run) == 0 && count_unlocked() == 0);
        run.n_party = 5;
        run.party[5].b.shiny = true;
        CHECK(gc_up_achv_encounter(&sys, &run) == 0 && count_unlocked() == 0);
    }

    /* the run's first battle, six shiny starters: the party is looked at as the encounter is made */
    const char *why = NULL;
    memset(&run, 0, sizeof run);
    gc_system_init_defaults(&sys);
    gc_run_new(&run, GAME_MODES_CLASSIC, "up-achv-six-shiny", 777);
    run.sys = &sys;
    static const int species[6] = {SPECIES_ID_RATTATA, SPECIES_ID_PIDGEY, SPECIES_ID_CATERPIE, SPECIES_ID_WEEDLE, SPECIES_ID_SENTRET, SPECIES_ID_WURMPLE};
    int total = 0;
    for (int i = 0; i < 6; i++) total += gc_starter_cost(species[i]);
    CHECK(total <= gc_starter_budget(GAME_MODES_CLASSIC));   /* six of them fit the budget */
    gc_starter st[6];
    memset(st, 0, sizeof st);
    for (int i = 0; i < 6; i++) {
        st[i].species = (uint16_t)species[i];
        st[i].tera_type = -1;
        st[i].shiny = true;
        memset(st[i].ivs, 15, 6);
        sys.starters[species[i]].ability_attr = 7;
        sys.dex[species[i]].nature_attr = 0xFFFFFFFFu;
        sys.dex[species[i]].caught_attr = 1u | 2u | 4u | 16u | 128u;   /* DexAttr: non-shiny, shiny, male, default variant, default form */
    }
    const bool started = gc_run_set_starters(&run, st, 6, &why);
    if (!started) fprintf(stderr, "six shiny starters refused: %s\n", why ? why : "?");
    CHECK(started);
    settle();
    int shiny = 0;
    for (int i = 0; i < run.n_party; i++) shiny += run.party[i].b.shiny;
    CHECK(run.n_party == 6 && shiny == 6);
    CHECK(gc_up_achv_unlocked(&sys, GC_UACHV_SHINY_PARTY));
}

/* ---- a form change by the reward screen's toggle of a held item (a Mega stone, a G-Max or an Eternamax item; battle-core's FormChangePhase is not reached by one in a battle) ---- */
/* the first rule of the form items (one that applies while the item is active) whose target form's key has `key` in it (NULL: none of the three keys), with no other condition */
static int form_rule(const char *key)
{
    for (int i = 0; i < PR_ITEM_FORM_RULE_COUNT; i++) {
        const pr_item_form_rule *r = &pr_item_form_rules[i];
        if (!(r->flags & 1) || (r->flags & 2) || r->caught_species || r->default_form != 255 || r->ability) continue;
        const pr_species *sp = NULL;
        for (int j = 0; j < PR_SPECIES_COUNT; j++) if (pr_species_table[j].id == r->species) sp = &pr_species_table[j];
        const char *k = sp ? pr_forms[sp->form0 + r->to].form_key : NULL;
        if (!k) continue;
        if (key ? strstr(k, key) != NULL : !strstr(k, "mega") && !strstr(k, "gigantamax") && !strstr(k, "eternamax")) return i;
    }
    return -1;
}

static void form_changes(void)
{
    const char *const keys[4] = {"mega", "gigantamax", "eternamax", NULL};
    const int want[4] = {GC_UACHV_MEGA_EVOLVE, GC_UACHV_GIGANTAMAX, GC_UACHV_GIGANTAMAX, -1};
    for (int k = 0; k < 4; k++) {
        const int rule = form_rule(keys[k]);
        CHECK(rule >= 0);
        const pr_item_form_rule *r = &pr_item_form_rules[rule];
        pr_pokemon *foe;
        start(MOVE_ID_SPLASH, &foe, "up-achv-form");
        const int pi = run.party_order[0];
        gc_starter st = {.species = r->species, .form = r->from, .tera_type = -1, .moves = {MOVE_ID_SPLASH}};
        memset(st.ivs, 15, sizeof st.ivs);
        gc_mon_new_player(&run, &run.party[pi], &st, 50);
        CHECK(count_unlocked() == 0 && run.party[pi].b.form == r->from);
        gc_reward_change_form(&run, pi, r->to, 0);
        settle();
        CHECK(run.party[pi].b.form == r->to);
        if (want[k] >= 0) CHECK(only(want[k], -1, -1));
        else CHECK(count_unlocked() == 0);   /* another form item (a plate, a memory ...) is no achievement */
    }
}

/* ---- money from a Nugget, the profile's flag table, the DNA Splicers ---- */
static void other_sites(void)
{
    const char *why = NULL;
    pr_pokemon *foe;
    /* MoneyRewardModifier: a Nugget carries the wallet past 10,000 */
    start(MOVE_ID_SPLASH, &foe, "up-achv-nugget");
    run.money = 9999;
    gc_offer o;
    memset(&o, 0, sizeof o);
    o.key = "NUGGET"; o.arg = 0; o.target = GC_TARGET_NONE;
    CHECK(gc_port_apply_reward(&run, &o, 0, -1, &why));
    CHECK(run.money > 10000 && only(GC_UACHV_10K_MONEY, -1, -1));

    /* the profile's achievement flags: 512 of them (upstream's own at 192..271, ours from id 192 at 272.. up to 320), none past the table */
    gc_system_init_defaults(&sys);
    for (int id = 250; id <= 511; id += 261) CHECK(!gc_system_has_achievement(&sys, id) && gc_system_unlock_achievement(&sys, id) && gc_system_has_achievement(&sys, id));
    CHECK(gc_system_has_achievement(&sys, 250) && gc_system_unlock_achievement(&sys, 300) && !gc_system_unlock_achievement(&sys, 300));
    CHECK(!gc_system_unlock_achievement(&sys, 512) && !gc_system_has_achievement(&sys, 512) && !gc_system_unlock_achievement(&sys, -1));

    /* PlayerPokemon.fuse: validateAchv(SPLICE) when two Pokemon are fused */
    memset(&run, 0, sizeof run);
    gc_system_init_defaults(&sys);
    gc_run_new(&run, GAME_MODES_CLASSIC, "up-achv-splice", 777);
    gc_starter st[2] = {{.species = SPECIES_ID_BULBASAUR, .tera_type = -1, .moves = {MOVE_ID_TACKLE}}, {.species = SPECIES_ID_SQUIRTLE, .tera_type = -1, .moves = {MOVE_ID_WATER_GUN}}};
    for (int i = 0; i < 2; i++) memset(st[i].ivs, 15, sizeof st[i].ivs);
    CHECK(gc_run_set_starters(&run, st, 2, &why));
    run.sys = &sys;
    settle();
    run.money = 1000;
    gc_rqueue *q = &gc_int(&run)->rq;
    gc_rq_reset(q);
    q->current = gc_rp(RP_SELECT_MODIFIER, 0, 0, 0);
    q->waiting = true;
    gc_rq_push(&run, gc_rp(RP_COMMAND, 0, 0, 0));
    memset(&run.screen, 0, sizeof run.screen);
    run.screen.kind = GC_SCREEN_REWARD;
    run.screen.n_options = 1;
    run.screen.options[0] = (gc_offer){.key = "DNA_SPLICERS", .arg = 0, .cost = 0, .target = GC_TARGET_FUSE};
    CHECK(count_unlocked() == 0);
    gc_choice c = {GC_CH_REWARD, 0, 0, 1};
    CHECK(gc_run_choose(&run, &c, &why));
    settle();
    CHECK(run.n_party == 1 && only(GC_UACHV_SPLICE, -1, -1));
}

/* ---- a Pokemon received other than by a catch: the GTS trade and the Weird Dream. Wild shiny luck and abilities come from the seed: look through seeds for one that earns
 * something, and hold each run to what gc_up_achv_caught gives for the Pokemon it ended with (taken from a profile of its own, so nothing here is the hook's own state) ---- */
static void me_start(int type, const char *seed, int wave, int n)
{
    static const int species[6] = {SPECIES_ID_SNORLAX, SPECIES_ID_PIKACHU, SPECIES_ID_GENGAR, SPECIES_ID_EEVEE, SPECIES_ID_MAGIKARP, SPECIES_ID_RATTATA};
    memset(&run, 0, sizeof run);
    gc_system_init_defaults(&sys);
    gc_run_new(&run, GAME_MODES_CLASSIC, seed, 7);
    run.sys = &sys;
    run.wave = wave;
    run.biome = BIOME_ID_PLAINS;
    run.money = 1000;
    run.n_party = n;
    for (int i = 0; i < n; i++) {
        gc_starter s;
        memset(&s, 0, sizeof s);
        s.species = (uint16_t)species[i];
        s.tera_type = -1;
        for (int k = 0; k < 6; k++) s.ivs[k] = 15;
        s.moves[0] = MOVE_ID_TACKLE;
        gc_mon_new_player(&run, &run.party[i], &s, 400);
        run.party[i].pause_evolutions = true;
        run.party_order[i] = (int8_t)i;
    }
    gc_items_to_battle(&run);
    run.battle_type = BATTLE_TYPE_WILD;
    gc_rq_reset(&gc_int(&run)->rq);
    gc_weird_reset_ranges();
    run.mystery_type = type;
    gc_rq_unshift(&run, gc_rp(RP_MYSTERY, type, type == GC_ME_WEIRD_DREAM ? GC_ME_ROGUE : GC_ME_COMMON, 0));
    gc_run_until_screen(&run);
    CHECK(run.screen.kind == GC_SCREEN_MYSTERY);
}
/* the achievements gc_up_achv_caught gives the Pokemon `m` alone, as a bit set over the table (the table is 76 long) */
static void caught_set(const gc_mon *m, bool out[GC_UACHV_COUNT])
{
    gc_system fresh;
    gc_system_init_defaults(&fresh);
    gc_up_achv_caught(&fresh, m);
    for (int i = 0; i < GC_UACHV_COUNT; i++) out[i] = gc_up_achv_unlocked(&fresh, i);
}
static bool same_as(const bool want[GC_UACHV_COUNT])
{
    for (int i = 0; i < GC_UACHV_COUNT; i++) if (gc_up_achv_unlocked(&sys, i) != want[i]) return false;
    return true;
}

static void received(void)
{
    const char *why = NULL;
    bool ok = false;
    /* GTS, the wonder trade: the Pokemon that comes in is "caught" (hidden ability, sub-legendary, legendary, mythical) */
    int earned = 0;
    for (int i = 0; i < 400; i++) {
        char seed[32];
        snprintf(seed, sizeof seed, "up-achv-gts-%d", i);
        me_start(GC_ME_GLOBAL_TRADE_SYSTEM, seed, 45, 3);
        CHECK(count_unlocked() == 0);
        ok = false;
        CHECK(gc_mystery_execute(&run, 1, 1, 0, &why, &ok) && ok);
        bool want[GC_UACHV_COUNT];
        caught_set(&run.party[run.party_order[run.n_party - 1]], want);
        CHECK(same_as(want));
        earned += count_unlocked() > 0;
    }
    CHECK(earned > 0);

    /* Weird Dream: each Pokemon of the party becomes another one; those at or below 570 base stat total, or shiny, count as caught, the others do not */
    earned = 0;
    int skipped = 0;
    for (int i = 0; i < 300; i++) {
        char seed[32];
        snprintf(seed, sizeof seed, "up-achv-dream-%d", i);
        me_start(GC_ME_WEIRD_DREAM, seed, 90, 6);
        CHECK(count_unlocked() == 0);
        gc_choice ch = {GC_CH_MYSTERY, 0, 0, 0};
        CHECK(gc_run_choose(&run, &ch, &why));
        settle();
        bool want[GC_UACHV_COUNT] = {0};
        for (int k = 0; k < run.n_party; k++) {
            const gc_mon *m = &run.party[run.party_order[k]];
            bool one[GC_UACHV_COUNT];
            if (gc_form(m->b.species, m->b.form)->base_total > 570 && !m->b.shiny) {   /* the dream does not catch it */
                caught_set(m, one);
                for (int a = 0; a < GC_UACHV_COUNT; a++) skipped += one[a];
                continue;
            }
            caught_set(m, one);
            for (int a = 0; a < GC_UACHV_COUNT; a++) want[a] |= one[a];
        }
        CHECK(same_as(want));
        earned += count_unlocked() > 0;
    }
    CHECK(earned > 0 && skipped > 0);   /* both sides of the rule were met in the seeds looked through */
}

int main(int argc, char **argv)
{
    const char *only_one = argc > 1 ? argv[1] : NULL;
    if (!only_one || !strcmp(only_one, "profile")) profile_functions();
    if (!only_one || !strcmp(only_one, "functions")) functions();
    if (!only_one || !strcmp(only_one, "battle")) battle_amounts();
    if (!only_one || !strcmp(only_one, "callbacks")) battle_callbacks();
    if (!only_one || !strcmp(only_one, "eggs")) eggs();
    if (!only_one || !strcmp(only_one, "catch")) catches();
    if (!only_one || !strcmp(only_one, "ends")) run_ends();
    if (!only_one || !strcmp(only_one, "sites")) sites();
    if (!only_one || !strcmp(only_one, "encounter")) encounter();
    if (!only_one || !strcmp(only_one, "forms")) form_changes();
    if (!only_one || !strcmp(only_one, "other")) other_sites();
    if (!only_one || !strcmp(only_one, "received")) received();
    printf("up_achv_events_test: %d checks\n", checks);
    return 0;
}

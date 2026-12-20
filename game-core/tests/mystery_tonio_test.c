/* Tonio's Trattoria (src/gc_tonio.c) against lorenzo's spec (2026-12-20), written here as plain words apart from the code:
 *   "you pay a small fee for each pokemon of yours you want to eat Tonio's meal, then those pokemon drop to 1hp for one round (his answer: 1 wave), and if they
 *    survive the round, their hp goes back to full and they gain 2 levels"
 *   fee = a multiple of the wave's money amount; fainted Pokemon cannot eat; no minimum party size, no maximum count; no refund; the boosts come after the wave
 *   (a Pokemon that never fights keeps its 1 HP until then); the level cap holds; Common, from wave 20; no extra sprite. */
#include "../src/internal.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static gc_run run;
static gc_system sys;
static bool offer = true;

static bool pillar(void *user, const struct gc_run *r, int which, gc_custom_team *team)
{
    (void)user; (void)r; (void)team;
    return which < 0 && offer;
}
static const gc_custom_hooks hooks = {.pillar = pillar};

static const int TEAM[6] = {SPECIES_ID_VENUSAUR, SPECIES_ID_CHARIZARD, SPECIES_ID_BLASTOISE, SPECIES_ID_PIKACHU, SPECIES_ID_LAPRAS, SPECIES_ID_SNORLAX};

static void make_run(const char *seed, bool with_hook, int n_party, int wave)
{
    memset(&run, 0, sizeof run);
    gc_run_new(&run, GAME_MODES_CLASSIC, seed, 7);
    if (with_hook) gc_run_set_custom(&run, &hooks);
    gc_system_init_defaults(&sys);
    run.sys = &sys;
    run.wave = wave;
    run.biome = BIOME_ID_PLAINS;
    run.n_items = 0;
    run.n_party = n_party;
    for (int i = 0; i < n_party; i++) {
        gc_starter st;
        memset(&st, 0, sizeof st);
        st.species = (uint16_t)TEAM[i];
        st.tera_type = -1;
        for (int k = 0; k < 6; k++) st.ivs[k] = 15;
        st.moves[0] = MOVE_ID_TACKLE;
        gc_mon_new_player(&run, &run.party[i], &st, 28 + i);   /* below the level cap of the next wave (38 at wave 46) */
        run.party_order[i] = (int8_t)i;
    }
    run.money = 100000;
    run.battle_type = BATTLE_TYPE_WILD;
    gc_items_to_battle(&run);
}

static void start(const char *seed, int n_party, int wave)
{
    make_run(seed, true, n_party, wave);
    gc_rq_reset(&gc_int(&run)->rq);
    run.mystery_type = GC_ME_TONIO;
    gc_rq_unshift(&run, gc_rp(RP_MYSTERY, GC_ME_TONIO, GC_ME_COMMON, 0));
    gc_run_until_screen(&run);
    assert(run.screen.kind == GC_SCREEN_MYSTERY && run.screen.mystery_type == GC_ME_TONIO && run.screen.n_options == 2 && run.screen.me_stage == GC_ME_STAGE_FIRST);
}

static bool choose(int a, int b)
{
    gc_choice c = {GC_CH_MYSTERY, (int16_t)a, (int16_t)b, 0};
    const char *why = NULL;
    return gc_run_choose(&run, &c, &why);
}

static int arg_of(const char *name)
{
    for (int a = 0; a < run.screen.n_me_args; a++) if (!strcmp(run.screen.me_args[a].name, name)) return (int)run.screen.me_args[a].v;
    return -1;
}
static double money_arg(const char *name)   /* PR_ARG_MONEY_EN_US keeps the double's bits in v (low) and fusion_v (high) */
{
    for (int a = 0; a < run.screen.n_me_args; a++)
        if (!strcmp(run.screen.me_args[a].name, name)) {
            assert(run.screen.me_args[a].kind == PR_ARG_MONEY_EN_US);
            const uint64_t bits = (uint64_t)run.screen.me_args[a].v | ((uint64_t)run.screen.me_args[a].fusion_v << 32);
            double d;
            memcpy(&d, &bits, sizeof d);
            return d;
        }
    return -1;
}
static bool has_arg(const char *name)
{
    for (int a = 0; a < run.screen.n_me_args; a++) if (!strcmp(run.screen.me_args[a].name, name)) return true;
    return false;
}

/* every message key since the last drain, '|'-joined; the HP and level-up events counted */
static int hp_events, level_events, money_events;
static int hp_ev_idx[16], hp_ev_val[16];   /* the HP events in order: whose bar (party storage index) and its HP after */
static void drain(char *out, size_t n)
{
    out[0] = 0;
    hp_events = level_events = money_events = 0;
    gc_event e;
    while (gc_run_next_event(&run, &e)) {
        if (e.kind == GC_EV_HP) { if (hp_events < 16) { hp_ev_idx[hp_events] = e.b; hp_ev_val[hp_events] = e.c; } hp_events++; }
        if (e.kind == GC_EV_LEVEL_UP) level_events++;
        if (e.kind == GC_EV_MONEY) money_events++;
        if (e.kind == GC_EV_MESSAGE && e.msg.key && strlen(out) + strlen(e.msg.key) + 2 < n) { strcat(out, e.msg.key); strcat(out, "|"); }
    }
}

static int count_of(const char *hay, const char *needle)
{
    int n = 0;
    for (const char *p = hay; (p = strstr(p, needle)); p += strlen(needle)) n++;
    return n;
}

/* the oracle's price: the wave's money amount times a whole number >= 1 ("a multiple of the wave's money amount") */
static double wave_money(int wave) { return pr_run_get_wave_money_amount(wave, 1.0); }

static void test_offer(void)
{
    int bizarre = 0, plain = 0, early = 0, late = 0, poor = 0;
    for (int i = 0; i < 600; i++) {
        char seed[16];
        int t, tier;
        snprintf(seed, sizeof seed, "to-%d", i);
        make_run(seed, true, 4, 20 + i % 161);
        pr_run_reset_seed(&run.run, run.wave);
        assert(gc_mystery_select(&run, &t, &tier));
        bizarre += t == GC_ME_TONIO;
        if (t == GC_ME_TONIO) assert(tier == GC_ME_COMMON);
        make_run(seed, false, 4, 20 + i % 161);
        pr_run_reset_seed(&run.run, run.wave);
        assert(gc_mystery_select(&run, &t, &tier));
        plain += t == GC_ME_TONIO;
        make_run(seed, true, 4, 10 + i % 10);
        pr_run_reset_seed(&run.run, run.wave);
        assert(gc_mystery_select(&run, &t, &tier));
        early += t == GC_ME_TONIO;
        make_run(seed, true, 4, 20 + i % 161);
        run.money = 0;   /* not even one meal: never offered */
        pr_run_reset_seed(&run.run, run.wave);
        assert(gc_mystery_select(&run, &t, &tier));
        poor += t == GC_ME_TONIO;
    }
    (void)late;
    assert(bizarre > 0 && plain == 0 && early == 0 && poor == 0);
    int tier, minw, maxw, seen, party, ch, mask;
    double money;
    assert(gc_mystery_rule(GC_ME_TONIO, &tier, &minw, &maxw, &seen, &party, &ch, &money, &mask));
    assert(tier == GC_ME_COMMON && minw == 20 && seen == 1 && party == 0 && money >= 1.0 && money == floor(money) && maxw >= 20);   /* a whole multiple of the wave's money amount */
    for (int b = 0; b <= BIOME_ID_END; b++) assert(gc_mystery_in_biome(b, GC_ME_TONIO));
    assert(GC_ME_TONIO >= GC_ME_UPSTREAM_COUNT);
    printf("ok offer (Bizarre only, Common, from wave 20, any biome, once, needs one meal's money: drawn %d of 600; never plain, before 20 or without money)\n", bizarre);
}

static void test_first_screen(void)
{
    char keys[4096];
    /* leaving costs nothing and changes nothing */
    start("tl", 4, 45);
    drain(keys, sizeof keys);
    const double money = run.money;
    assert(run.screen.option_pick[0] == GC_PICK_MEMBER && run.screen.option_ok[0] && run.screen.option_ok[1] && has_arg("price"));
    assert(choose(1, 0));
    drain(keys, sizeof keys);
    assert(strstr(keys, "mysteryEncounters/tonio:outro") && run.money == money && !gc_int(&run)->tonio.n);
    for (int i = 0; i < 4; i++) assert(run.party[i].b.hp == run.party[i].b.stats[STAT_HP]);

    /* the fee: a whole multiple (>= 1) of the wave's money amount, on the screen and from the wallet */
    start("tf", 4, 45);
    drain(keys, sizeof keys);
    const double price = money_arg("price");
    const double base = wave_money(45);
    assert(price >= base && fmod(price, base) == 0.0);
    assert(price == gc_tonio_price(&run));
    assert(!choose(0, 9) && !choose(0, -1) && !choose(2, 0));   /* no such Pokemon, no such option */
    const int lv = run.party[2].b.level, max_hp = run.party[2].b.stats[STAT_HP];
    assert(max_hp > 1 && choose(0, 2));
    drain(keys, sizeof keys);
    assert(run.money == money - price && money_events == 1 && strstr(keys, "mysteryEncounterMessages:paidMoney") && strstr(keys, "mysteryEncounters/tonio:meal"));
    assert(run.party[2].b.hp == 1 && run.party[2].b.level == lv && hp_events == 1 && hp_ev_idx[0] == 2 && hp_ev_val[0] == 1);   /* 1 HP now (its bar says so), nothing else yet */
    for (int i = 0; i < 4; i++) if (i != 2) assert(run.party[i].b.hp == run.party[i].b.stats[STAT_HP]);
    assert(gc_int(&run)->tonio.n == 1 && gc_int(&run)->tonio.wave == 45 && gc_int(&run)->tonio.id[0] == run.party[2].b.id);
    /* the menu comes back: another meal (asks for a Pokemon) or leave; the one that ate cannot eat again */
    assert(run.screen.kind == GC_SCREEN_MYSTERY && run.screen.mystery_type == GC_ME_TONIO && run.screen.me_stage == GC_ME_STAGE_TONIO_MENU && run.screen.n_options == 2);
    assert(run.screen.option_pick[0] == GC_PICK_MEMBER && run.screen.option_ok[0] && run.screen.option_ok[1] && arg_of("fed") == 1 && money_arg("price") == price);
    assert(!gc_tonio_pick_ok(&run, 0, 2) && gc_tonio_pick_ok(&run, 0, 0) && gc_tonio_pick_ok(&run, 0, 1) && gc_tonio_pick_ok(&run, 0, 3) && !gc_tonio_pick_ok(&run, 1, 0));
    assert(!choose(0, 2));   /* no second plate for the same Pokemon */
    assert(choose(0, 0));
    drain(keys, sizeof keys);
    assert(run.money == money - 2 * price && run.party[0].b.hp == 1 && gc_int(&run)->tonio.n == 2);
    /* leaving: no refund, the effect stays pending for the wave after */
    assert(run.screen.me_stage == GC_ME_STAGE_TONIO_MENU && choose(1, 0));
    drain(keys, sizeof keys);
    assert(strstr(keys, "mysteryEncounters/tonio:outro") && run.money == money - 2 * price && run.party[2].b.hp == 1 && run.party[0].b.hp == 1 && gc_int(&run)->tonio.n == 2);
    puts("ok first screen and menu (leaving free; the fee a whole multiple of the wave's money amount; 1 HP at once; no second plate; no refund)");
}

static void test_who_can_eat(void)
{
    char keys[4096];
    /* no minimum party size: one Pokemon alone can eat, then there is nobody left and the encounter ends by itself */
    start("tw1", 1, 44);
    drain(keys, sizeof keys);
    assert(run.screen.option_ok[0] && choose(0, 0));
    drain(keys, sizeof keys);
    assert(run.party[0].b.hp == 1);
    assert(run.screen.kind != GC_SCREEN_MYSTERY || run.screen.me_stage != GC_ME_STAGE_TONIO_MENU);   /* nobody can eat any more */
    assert(strstr(keys, "mysteryEncounters/tonio:outro"));
    assert(gc_int(&run)->tonio.n == 1);

    /* no maximum count: all six eat, one after the other, and the encounter ends after the sixth */
    start("tw6", 6, 84);
    drain(keys, sizeof keys);
    for (int i = 0; i < 6; i++) {
        assert(run.screen.kind == GC_SCREEN_MYSTERY && run.screen.mystery_type == GC_ME_TONIO);
        assert(choose(0, 5 - i));
        drain(keys, sizeof keys);
    }
    assert(gc_int(&run)->tonio.n == 6);
    for (int i = 0; i < 6; i++) assert(run.party[i].b.hp == 1);
    assert(run.screen.kind != GC_SCREEN_MYSTERY);

    /* fainted Pokemon cannot eat (they are shown but not selectable) */
    start("twf", 4, 45);
    run.party[1].b.hp = 0;
    run.party[3].b.hp = 0;
    assert(!gc_tonio_pick_ok(&run, 0, 1) && !gc_tonio_pick_ok(&run, 0, 3) && gc_tonio_pick_ok(&run, 0, 0) && gc_tonio_pick_ok(&run, 0, 2));
    assert(!choose(0, 1) && !choose(0, 3));
    assert(choose(0, 2));
    drain(keys, sizeof keys);
    assert(!choose(0, 1) && !choose(0, 3));   /* still not on the menu */
    assert(run.party[1].b.hp == 0 && run.party[3].b.hp == 0);

    /* too poor for a meal: the option is greyed out and cannot be forced; the other option works */
    start("twp", 4, 45);
    run.money = gc_tonio_price(&run) - 1;
    gc_rq_reset(&gc_int(&run)->rq);
    gc_rq_unshift(&run, gc_rp(RP_MYSTERY, GC_ME_TONIO, GC_ME_COMMON, 0));
    run.mystery_type = GC_ME_TONIO;
    gc_run_until_screen(&run);
    assert(run.screen.mystery_type == GC_ME_TONIO && !run.screen.option_ok[0] && run.screen.option_ok[1]);
    assert(!choose(0, 0));
    assert(choose(1, 0));

    /* the money for exactly two meals: the third plate is not offered, the encounter ends after the second */
    start("twm", 4, 45);
    run.money = 2 * gc_tonio_price(&run);
    assert(choose(0, 0));
    drain(keys, sizeof keys);
    assert(run.screen.me_stage == GC_ME_STAGE_TONIO_MENU && run.screen.option_ok[0]);
    assert(choose(0, 1));
    drain(keys, sizeof keys);
    assert(run.money == 0 && run.screen.kind != GC_SCREEN_MYSTERY);
    assert(gc_int(&run)->tonio.n == 2);
    puts("ok who can eat (a party of one; all six; fainted never; money for exactly two; greyed out when poor)");
}

/* the wave after the meals ends: the phase the app's fight reaches (BattleEndPhase), and the settle by hand */
static void end_wave_of_battle(void)
{
    assert(run.wave == 46);   /* leaving Tonio's at wave 45 starts wave 46: its battle is the one that ends */
    gc_rq_reset(&gc_int(&run)->rq);
    gc_rq_unshift(&run, gc_rp(RP_BATTLE_END, 1, 0, 0));
    gc_run_until_screen(&run);
}

typedef struct { int level, hp, max_hp; double exp; } snap;
static snap snap_of(int i) { return (snap){run.party[i].b.level, run.party[i].b.hp, run.party[i].b.stats[STAT_HP], run.party[i].exp}; }

static void test_boosts(void)
{
    char keys[8192];
    start("tb", 5, 45);
    drain(keys, sizeof keys);
    snap before[5];
    for (int i = 0; i < 5; i++) before[i] = snap_of(i);
    assert(choose(0, 0)); drain(keys, sizeof keys);
    assert(choose(0, 1)); drain(keys, sizeof keys);
    assert(choose(0, 2)); drain(keys, sizeof keys);
    assert(choose(1, 0)); drain(keys, sizeof keys);
    /* in the wave: Pokemon 1 faints, Pokemon 2 never fights (it keeps its 1 HP), Pokemon 0 fights and is hurt (it stays alive) */
    run.party[1].b.hp = 0;
    run.party[3].b.hp = 5;   /* did not eat */
    assert(run.party[2].b.hp == 1);
    const double cap = pr_run_get_max_exp_level(&run.run, 46, false);
    assert(cap >= before[0].level + 2);   /* this team is below the cap */
    end_wave_of_battle();
    drain(keys, sizeof keys);
    /* the survivors: full HP at the new level, exactly 2 levels up, the experience of that level */
    for (int i = 0; i < 3; i += 2) {
        const snap now = snap_of(i);
        assert(now.level == before[i].level + 2);
        assert(now.hp == now.max_hp && now.max_hp > before[i].max_hp);
        const pr_species *sp = gc_species(run.party[i].b.species);
        assert(now.exp >= gc_level_total_exp(now.level, sp->growth_rate) && now.exp < gc_level_total_exp(now.level + 1, sp->growth_rate));
    }
    assert(count_of(keys, "mysteryEncounters/tonio:fed.survived") == 2 && count_of(keys, "mysteryEncounters/tonio:fed.fainted") == 1 && level_events == 2);
    /* each survivor's bar goes to full (its new maximum), in the order they ate; nothing is shown for the one that fainted */
    assert(hp_events == 2 && hp_ev_idx[0] == 0 && hp_ev_val[0] == run.party[0].b.stats[STAT_HP] && hp_ev_idx[1] == 2 && hp_ev_val[1] == run.party[2].b.stats[STAT_HP]);
    /* the one that fainted: nothing (still fainted, same level); the ones that did not eat: nothing */
    assert(run.party[1].b.hp == 0 && run.party[1].b.level == before[1].level);
    assert(run.party[3].b.hp == 5 && run.party[3].b.level == before[3].level && run.party[4].b.hp == before[4].hp && run.party[4].b.level == before[4].level);
    assert(gc_int(&run)->tonio.n == 0);
    /* it happens once: a second wave end changes nothing */
    const snap again = snap_of(0);
    run.wave++;
    gc_rq_reset(&gc_int(&run)->rq);
    gc_rq_unshift(&run, gc_rp(RP_BATTLE_END, 1, 0, 0));
    gc_run_until_screen(&run);
    assert(snap_of(0).level == again.level && snap_of(0).hp == again.hp);
    puts("ok boosts (survivors: full HP and exactly +2 levels with their experience; the fainted one nothing; the others nothing; once)");
}

static void test_timing(void)
{
    char keys[8192];
    /* the encounter's own wave does not settle it: leaving Tonio's goes to the next wave with the 1 HP still there */
    start("tt", 3, 45);
    assert(choose(0, 0));
    drain(keys, sizeof keys);
    assert(choose(1, 0));
    drain(keys, sizeof keys);
    assert(run.party[0].b.hp == 1 && gc_int(&run)->tonio.n == 1 && run.wave == 46);   /* wave 46 is up, with the 1 HP */
    /* a battle end that is still the encounter's own wave (45) settles nothing */
    run.wave = 45;
    gc_rq_reset(&gc_int(&run)->rq);
    gc_rq_unshift(&run, gc_rp(RP_BATTLE_END, 1, 0, 0));
    gc_run_until_screen(&run);
    assert(run.party[0].b.hp == 1 && gc_int(&run)->tonio.n == 1);
    run.wave = 46;

    /* a level cap below +2: the cap holds (a Pokemon at the cap gains nothing, healing still happens) */
    start("tc", 3, 45);
    assert(choose(0, 0));
    drain(keys, sizeof keys);
    assert(choose(1, 0));
    drain(keys, sizeof keys);
    const int cap = (int)pr_run_get_max_exp_level(&run.run, 46, false);
    run.party[0].b.level = cap - 1;
    gc_mon_recalc(&run, &run.party[0]);
    run.party[0].b.hp = 1;
    run.party[0].exp = gc_level_total_exp(cap - 1, gc_species(run.party[0].b.species)->growth_rate);
    end_wave_of_battle();
    drain(keys, sizeof keys);
    assert(run.party[0].b.level == cap && run.party[0].b.hp == run.party[0].b.stats[STAT_HP] && level_events == 1);
    start("tc2", 3, 45);
    assert(choose(0, 0));
    drain(keys, sizeof keys);
    assert(choose(1, 0));
    drain(keys, sizeof keys);
    run.party[0].b.level = cap;
    gc_mon_recalc(&run, &run.party[0]);
    run.party[0].b.hp = 1;
    run.party[0].exp = gc_level_total_exp(cap, gc_species(run.party[0].b.species)->growth_rate);
    end_wave_of_battle();
    drain(keys, sizeof keys);
    assert(run.party[0].b.level == cap && run.party[0].b.hp == run.party[0].b.stats[STAT_HP] && level_events == 0 && strstr(keys, "tonio:fed.survived"));

    /* a wave without a battle (an encounter with no fight): the next wave's start settles it, before that wave is made */
    start("tn", 3, 45);
    assert(choose(0, 0));
    drain(keys, sizeof keys);
    assert(choose(1, 0));
    drain(keys, sizeof keys);
    const int lv = run.party[0].b.level;
    run.wave = 46;   /* the wave after, which had no battle to end */
    gc_rq_reset(&gc_int(&run)->rq);
    gc_rq_unshift(&run, gc_rp(RP_NEW_BATTLE, 0, 0, 0));
    gc_run_until_screen(&run);
    drain(keys, sizeof keys);
    assert(run.party[0].b.level == lv + 2 && run.party[0].b.hp == run.party[0].b.stats[STAT_HP] && gc_int(&run)->tonio.n == 0);
    puts("ok timing (not in its own wave; the level cap holds; a wave with no battle settles when the next one starts)");
}

static void test_run_over(void)
{
    char keys[4096];
    /* everybody fainted in the wave (the run is over): nothing is given and nothing is said */
    start("to", 3, 45);
    assert(choose(0, 0));
    drain(keys, sizeof keys);
    assert(choose(0, 1));
    drain(keys, sizeof keys);
    assert(choose(1, 0));
    drain(keys, sizeof keys);
    const int lv0 = run.party[0].b.level, lv1 = run.party[1].b.level;
    for (int i = 0; i < 3; i++) run.party[i].b.hp = 0;
    gc_tonio_resolve(&run);
    drain(keys, sizeof keys);
    assert(!strstr(keys, "tonio:fed") && level_events == 0 && hp_events == 0 && run.party[0].b.level == lv0 && run.party[1].b.level == lv1);
    puts("ok run over (nobody is left standing: nothing given, nothing said)");
}

static void test_released(void)
{
    char keys[4096];
    /* a Pokemon released (or replaced) before the wave ends: the id is gone, nothing is given to whoever took its slot */
    start("tr", 3, 45);
    assert(choose(0, 1));
    drain(keys, sizeof keys);
    assert(choose(1, 0));
    drain(keys, sizeof keys);
    run.party[1].b.id += 7777;   /* a different Pokemon in that slot now */
    const int lv = run.party[1].b.level;
    end_wave_of_battle();
    drain(keys, sizeof keys);
    assert(run.party[1].b.level == lv && !strstr(keys, "tonio:fed"));
    puts("ok released (the effect belongs to the Pokemon, not the slot)");
}

static void test_save(void)
{
    static gc_run live, back;
    static uint8_t buf[GC_SAVE_MAX];
    const char *why = NULL;
    gc_run_new(&live, GAME_MODES_CLASSIC, "tonio-save", 7);
    gc_starter st[3] = {{.species = SPECIES_ID_BULBASAUR, .tera_type = -1, .moves = {MOVE_ID_TACKLE}}, {.species = SPECIES_ID_CHARMANDER, .tera_type = -1, .moves = {MOVE_ID_TACKLE}},
                        {.species = SPECIES_ID_SQUIRTLE, .tera_type = -1, .moves = {MOVE_ID_TACKLE}}};
    for (int k = 0; k < 3; k++) memset(st[k].ivs, 15, sizeof st[k].ivs);
    assert(gc_run_set_starters(&live, st, 3, &why));
    gc_event ev;
    while (gc_run_next_event(&live, &ev)) {}
    gc_internal *li = gc_int(&live);
    assert(li->tonio.n == 0);
    const size_t none = gc_run_save(&live, buf, sizeof buf);
    assert(none > 0);
    /* two fed Pokemon, at 1 HP, waiting for the wave to end */
    li->tonio.n = 2;
    li->tonio.wave = 1;
    li->tonio.id[0] = live.party[2].b.id;
    li->tonio.id[1] = live.party[0].b.id;
    live.party[2].b.hp = 1;
    live.party[0].b.hp = 1;
    assert(gc_run_can_save(&live));
    const size_t n = gc_run_save(&live, buf, sizeof buf);
    assert(n > none);
    memset(&back, 0, sizeof back);
    assert(gc_run_load(&back, buf, n, &why) && !back.load_dropped);
    const gc_internal *bi = gc_int(&back);
    assert(bi->tonio.n == 2 && bi->tonio.wave == 1 && bi->tonio.id[0] == live.party[2].b.id && bi->tonio.id[1] == live.party[0].b.id);
    assert(back.party[2].b.hp == 1 && back.party[0].b.hp == 1 && back.party[1].b.hp == back.party[1].b.stats[STAT_HP]);
    /* none pending: no section, none loaded (and an older save has none) */
    li->tonio.n = 0;
    const size_t n0 = gc_run_save(&live, buf, sizeof buf);
    assert(n0 == none);
    memset(&back, 0, sizeof back);
    assert(gc_run_load(&back, buf, n0, &why) && gc_int(&back)->tonio.n == 0);
    /* a damaged section is refused, not guessed at: a duplicate id, a zero id */
    li->tonio.n = 2; li->tonio.wave = 1; li->tonio.id[0] = li->tonio.id[1] = live.party[0].b.id;
    size_t nb = gc_run_save(&live, buf, sizeof buf);
    assert(nb > 0 && !gc_run_load(&back, buf, nb, &why));
    li->tonio.id[1] = 0;
    nb = gc_run_save(&live, buf, sizeof buf);
    assert(nb > 0 && !gc_run_load(&back, buf, nb, &why));
    li->tonio.n = 1; li->tonio.wave = 0; li->tonio.id[0] = live.party[0].b.id;
    nb = gc_run_save(&live, buf, sizeof buf);
    assert(nb > 0 && !gc_run_load(&back, buf, nb, &why));
    li->tonio.n = 0;
    puts("ok save (two fed Pokemon and their wave survive a save and load; none pending writes nothing; damaged sections are refused)");
}

int main(void)
{
    test_offer();
    test_first_screen();
    test_who_can_eat();
    test_boosts();
    test_timing();
    test_run_over();
    test_released();
    test_save();
    puts("tonio: all passed");
    return 0;
}

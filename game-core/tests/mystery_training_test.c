/* Training Session on the host: the parts the upstream differential (mystery_training_diff_test) cannot compare, because its oracle
 * does not play the battle: the picked Pokemon's clone really fights the rest of the party (and cannot be fled from), its items are the
 * party's clones that cannot be transferred, a win brings the Pokemon back at the END of the party with its items and the training's
 * effect (IVs, nature or ability) before the rewards, and with nobody else able to fight the run is over. Classic (Fusion) trains fusions: the
 * fused Pokemon is the clone, comes back fused with the training's effect, its ability option lists and sets the FUSION half's, and a save and an unfuse
 * after it still give the trained second Pokemon. */
#include "../src/internal.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static gc_run run;
static gc_system sys;

static void start(const char *seed, int level, int n_party)
{
    memset(&run, 0, sizeof run);
    gc_run_new(&run, GAME_MODES_CLASSIC, seed, 7);
    gc_system_init_defaults(&sys);
    run.sys = &sys;
    run.wave = 45;
    run.biome = BIOME_ID_PLAINS;
    gc_items_to_battle(&run);
    run.n_party = n_party;
    static const int species[3] = {SPECIES_ID_PIKACHU, SPECIES_ID_LAPRAS, SPECIES_ID_EEVEE};
    for (int i = 0; i < n_party; i++) {
        gc_starter s;
        memset(&s, 0, sizeof s);
        s.species = species[i];
        s.tera_type = -1;
        for (int k = 0; k < 6; k++) s.ivs[k] = 15;
        s.moves[0] = MOVE_ID_TACKLE;
        gc_mon_new_player(&run, &run.party[i], &s, level);
        run.party[i].pause_evolutions = true;
        run.party_order[i] = (int8_t)i;
    }
    /* the first Pokemon holds a Leftovers */
    gc_item *it = &run.items[run.n_items++];
    memset(it, 0, sizeof *it);
    it->key = pr_item_keys[gc_reward_item_index("LEFTOVERS")];
    it->pokemon_id = run.party[0].b.id;
    it->stack = 1;
    gc_items_to_battle(&run);
    run.battle_type = BATTLE_TYPE_WILD;
    gc_rq_reset(&gc_int(&run)->rq);
    run.mystery_type = GC_ME_TRAINING_SESSION;
    gc_rq_unshift(&run, gc_rp(RP_MYSTERY, GC_ME_TRAINING_SESSION, GC_ME_COMMON, 0));
    gc_run_until_screen(&run);
    assert(run.screen.kind == GC_SCREEN_MYSTERY);
}

static int held(uint32_t id, const char *key)
{
    int n = 0;
    for (int i = 0; i < run.n_items; i++) if (run.items[i].pokemon_id == id && !strcmp(run.items[i].key, key)) n += run.items[i].stack;
    return n;
}

static void win_the_fight(void)
{
    const char *why;
    assert(run.screen.kind == GC_SCREEN_COMMAND);
    run.enemy[0].b.hp = 1;
    gc_choice fight = {GC_CH_FIGHT, 0, -1, 0};
    for (int guard = 0; guard < 12 && run.screen.kind == GC_SCREEN_COMMAND; guard++) assert(gc_run_choose(&run, &fight, &why));
}

static void test_light_training_returns_the_pokemon(void)
{
    puts("test_training_light_returns_the_pokemon...");
    start("trn-light", 60, 3);
    const uint32_t id = run.party[0].b.id;
    int before = 0;
    for (int k = 0; k < 6; k++) before += run.party[0].b.ivs[k];
    const char *why;
    gc_choice ch = {GC_CH_MYSTERY, 0, 0, 0};
    assert(gc_run_choose(&run, &ch, &why));
    assert(run.screen.kind == GC_SCREEN_COMMAND);
    /* the clone fights the other two, with a new id, as a boss that carries a copy of the Leftovers nobody can take */
    assert(run.n_party == 2 && run.n_enemy == 1);
    assert(run.enemy[0].b.species == SPECIES_ID_PIKACHU && run.enemy[0].b.is_boss && run.enemy[0].b.id != id);
    assert(run.enemy[0].b.boss_segments == 2);
    assert(run.n_enemy_items == 1 && !strcmp(run.enemy_items[0].key, "LEFTOVERS") && run.enemy_items[0].non_transferable);
    assert(held(id, "LEFTOVERS") == 0);
    assert(!run.screen.can_run);
    gc_choice run_away = {GC_CH_RUN, 0, 0, 0};
    assert(!gc_run_choose(&run, &run_away, &why));
    assert(run.sys->dex[SPECIES_ID_PIKACHU].seen_attr == 0 || run.enemy[0].b.species == SPECIES_ID_PIKACHU);
    win_the_fight();
    assert(run.screen.kind == GC_SCREEN_REWARD);
    /* back at the end of the party, with its Leftovers and two IVs improved */
    assert(run.n_party == 3 && run.party[run.party_order[2]].b.id == id);
    assert(held(id, "LEFTOVERS") == 1);
    /* the battle's own view of the party has it again (the reward shop's level-ups read it) */
    assert(run.bt.n_party[0] == 3 && run.bt.party[0][2] == &run.party[run.party_order[2]].b);
    int after = 0;
    for (int k = 0; k < 6; k++) after += run.party[run.party_order[2]].b.ivs[k];
    assert(after >= before + 6 && after <= before + 20);
    puts("ok");
}

static void test_moderate_and_heavy_training(void)
{
    puts("test_training_moderate_and_heavy...");
    start("trn-nature", 60, 3);
    const char *why;
    gc_choice ch = {GC_CH_MYSTERY, 1, 1, NATURE_TIMID};
    assert(gc_run_choose(&run, &ch, &why));
    assert(run.n_party == 2 && run.enemy[0].b.species == SPECIES_ID_LAPRAS && run.enemy[0].b.boss_segments == 3);
    win_the_fight();
    assert(run.screen.kind == GC_SCREEN_REWARD && run.n_party == 3);
    const gc_mon *lapras = &run.party[run.party_order[2]];
    assert(lapras->b.species == SPECIES_ID_LAPRAS && lapras->has_custom_nature && lapras->b.nature == NATURE_TIMID);

    start("trn-ability", 60, 3);
    ch = (gc_choice){GC_CH_MYSTERY, 2, 2, 1};
    assert(gc_run_choose(&run, &ch, &why));
    assert(run.enemy[0].b.species == SPECIES_ID_EEVEE && run.enemy[0].b.boss_segments == 3);
    win_the_fight();
    assert(run.screen.kind == GC_SCREEN_REWARD && run.n_party == 3);
    const gc_mon *eevee = &run.party[run.party_order[2]];
    assert(eevee->b.species == SPECIES_ID_EEVEE && eevee->ability_index == 1);
    puts("ok");
}

/* upstream's battle stays a MYSTERY_ENCOUNTER one, so the clone cannot leave: a Teleport or a Wimp Out that took it away would end the
 * fight with no rewards phase, and the trained Pokemon would never come back */
static void test_the_clone_cannot_flee(void)
{
    puts("test_training_the_clone_cannot_flee...");
    for (int wimp = 0; wimp < 2; wimp++) {
        start("trn-flee", 60, 3);
        const uint32_t id = run.party[0].b.id;
        if (!wimp) { run.party[0].b.moves[0] = MOVE_ID_TELEPORT; run.party[0].b.n_moves = 1; }
        const char *why;
        gc_choice ch = {GC_CH_MYSTERY, 0, 0, 0};
        assert(gc_run_choose(&run, &ch, &why));
        assert(run.screen.kind == GC_SCREEN_COMMAND);
        if (wimp) {
            /* Wimp Out on the clone, one hit above half; without the boss bar, whose segments would cap that hit. Training forbids fleeing
             * outright, so that is lifted too: an encounter that allows the player to run still cannot lose its only foe this way */
            run.bt.me_no_flee = false;
            run.enemy[0].b.ability = run.enemy[0].b.base_ability = ABILITY_ID_WIMP_OUT;
            run.enemy[0].b.is_boss = false;
            run.enemy[0].b.hp = run.enemy[0].b.stats[STAT_HP] / 2 + 1;
        }
        gc_choice fight = {GC_CH_FIGHT, 0, -1, 0};
        assert(gc_run_choose(&run, &fight, &why));
        /* still the same fight */
        assert(run.screen.kind == GC_SCREEN_COMMAND && run.in_battle && run.n_party == 2);
        assert(run.enemy[0].b.on_field && run.enemy[0].b.hp > 0);
        if (wimp) assert(run.enemy[0].b.hp < run.enemy[0].b.stats[STAT_HP] / 2);
        win_the_fight();
        assert(run.screen.kind == GC_SCREEN_REWARD && run.n_party == 3 && run.party[run.party_order[2]].b.id == id);
    }
    puts("ok");
}

static void test_nobody_left_to_fight(void)
{
    puts("test_training_nobody_left_to_fight...");
    start("trn-alone", 60, 2);
    run.party[1].b.hp = 0;
    const char *why;
    gc_choice ch = {GC_CH_MYSTERY, 0, 0, 0};
    assert(gc_run_choose(&run, &ch, &why));
    assert(run.screen.kind == GC_SCREEN_GAME_OVER);
    puts("ok");
}

static void test_fusions_are_not_trained(void)
{
    puts("test_training_fusions_are_not_trained...");
    /* upstream 1.12.3.0 (8473de9f9): a fused Pokemon cannot be picked, and the encounter needs one Pokemon in the party that is not fused */
    start("trn-fusion", 60, 3);
    assert(gc_training_pick_ok(&run, 0) && gc_training_pick_ok(&run, 1) && gc_training_pick_ok(&run, 2));
    run.party[1].b.fusion_species = SPECIES_ID_EEVEE;
    assert(gc_training_pick_ok(&run, 0) && !gc_training_pick_ok(&run, 1) && gc_training_pick_ok(&run, 2));
    gc_debug_force_mystery(GC_ME_TRAINING_SESSION, 1);
    run.n_mystery_history = 0;
    assert(gc_debug_mystery_pending(&run, 45));   /* two Pokemon that are not fused are left */
    run.party[0].b.fusion_species = SPECIES_ID_LAPRAS;
    assert(gc_debug_mystery_pending(&run, 45));   /* one is enough */
    run.party[2].b.hp = 0;                         /* a fainted one counts (the requirement reads the whole party) */
    assert(gc_debug_mystery_pending(&run, 45));
    run.party[2].b.fusion_species = SPECIES_ID_PIKACHU;
    assert(!gc_debug_mystery_pending(&run, 45));  /* every Pokemon is fused: not offered */
    gc_debug_force_mystery(-1, 1);
    puts("ok");
}


/* ---- Classic (Fusion): a fused Pokemon trains (the pin's encounter; upstream 1.12.3.0's refusal is for every other mode) ---- */
static gc_run back;
static unsigned char save_a[GC_SAVE_MAX], save_b[GC_SAVE_MAX];
static void drain(void) { gc_event e; while (gc_run_next_event(&run, &e)) {} }

/* the ME's screen with two of the party fused (host the first, donor the second half), in the mode that allows it; returns the fused member's party index */
static int start_fused_pair(const char *seed, int level, int host, int donor)
{
    start(seed, level, 3);
    run.fm.on = true;
    gc_rqueue *q = &gc_int(&run)->rq;
    gc_rq_reset(q);
    q->current = gc_rp(RP_SELECT_MODIFIER, 0, 0, 0);
    q->waiting = true;
    memset(&run.screen, 0, sizeof run.screen);
    run.screen.kind = GC_SCREEN_REWARD;
    run.screen.n_options = 1;
    run.screen.options[0] = (gc_offer){.key = "POTION", .arg = -1, .target = GC_TARGET_POKEMON};
    const char *why = NULL;
    gc_choice fuse = {GC_CH_FUSE, (int16_t)host, (int16_t)donor, 0};
    assert(gc_run_choose(&run, &fuse, &why));
    drain();
    gc_choice forget = {GC_CH_FORGET, -1, 0, 0};
    while (run.screen.kind == GC_SCREEN_LEARN_MOVE) { assert(gc_run_choose(&run, &forget, &why)); drain(); }
    assert(run.n_party == 2);
    int fused = -1;
    for (int k = 0; k < run.n_party; k++) if (run.party[k].b.fusion_species) fused = k;
    assert(fused >= 0);
    /* back to the encounter */
    run.wave = 45;
    gc_rq_reset(&gc_int(&run)->rq);
    run.mystery_type = GC_ME_TRAINING_SESSION;
    gc_debug_force_mystery(-1, 1);
    gc_rq_unshift(&run, gc_rp(RP_MYSTERY, GC_ME_TRAINING_SESSION, GC_ME_COMMON, 0));
    gc_run_until_screen(&run);
    assert(run.screen.kind == GC_SCREEN_MYSTERY);
    return fused;
}

/* the ME's screen with Lapras and Eevee fused (Lapras the first, Eevee the second half) */
static int start_fused(const char *seed, int level)
{
    const int fused = start_fused_pair(seed, level, 1, 2);
    assert(fused == 1 && run.party[1].b.species == SPECIES_ID_LAPRAS && run.party[1].b.fusion_species == SPECIES_ID_EEVEE);
    return fused;
}

/* play on from the rewards to the next wave's first save point (its first command, or an encounter's first question), where a save is allowed */
static void to_the_next_save_point(void)
{
    const char *why = NULL;
    for (int guard = 0; guard < 40 && run.screen.kind != GC_SCREEN_COMMAND && run.screen.kind != GC_SCREEN_MYSTERY; guard++) {
        gc_choice ch = {GC_CH_SKIP, 0, 0, 0};
        if (run.screen.kind == GC_SCREEN_LEARN_MOVE) ch = (gc_choice){GC_CH_FORGET, -1, 0, 0};
        else if (run.screen.kind == GC_SCREEN_BIOME) ch = (gc_choice){GC_CH_BIOME, 0, 0, 0};
        else if (run.screen.kind != GC_SCREEN_REWARD) { fprintf(stderr, "screen %d on the way to the next wave\n", run.screen.kind); assert(0); }
        assert(gc_run_choose(&run, &ch, &why));
        drain();
    }
    assert(run.screen.kind == GC_SCREEN_COMMAND || run.screen.kind == GC_SCREEN_MYSTERY);
}

/* a save at that point comes back byte for byte in another run */
static void check_round_trip(void)
{
    to_the_next_save_point();
    const size_t n = gc_run_save(&run, save_a, sizeof save_a);
    const char *why = NULL;
    if (!n || !gc_run_load(&back, save_a, n, &why)) fprintf(stderr, "save of %zu bytes: %s\n", n, n ? why : "not allowed now");
    assert(n > 0 && gc_run_load(&back, save_a, n, &why));
    assert(gc_run_save(&back, save_b, sizeof save_b) == n && !memcmp(save_a, save_b, n));
}

static void test_fusions_train_in_classic_fusion(void)
{
    puts("test_training_fusions_train_in_classic_fusion...");
    /* outside the mode, the same fused Pokemon cannot be picked */
    start_fused("trn-fm-off", 60);
    const int fused = 1;
    assert(gc_training_pick_ok(&run, fused) && gc_training_pick_ok(&run, 0));
    run.fm.on = false;
    assert(!gc_training_pick_ok(&run, fused) && gc_training_pick_ok(&run, 0));
    run.fm.on = true;

    /* the encounter is offered to a party that is all fused, and every option is on */
    run.party[0].b.fusion_species = SPECIES_ID_PIKACHU;
    gc_debug_force_mystery(GC_ME_TRAINING_SESSION, 1);
    run.n_mystery_history = 0;
    assert(gc_training_party_ok(&run) && gc_debug_mystery_pending(&run, 45));
    run.fm.on = false;
    assert(!gc_training_party_ok(&run) && !gc_debug_mystery_pending(&run, 45));
    gc_debug_force_mystery(-1, 1);

    /* light training: the fused one is the clone (fusion kept, a new id), fights, and returns fused at the end of the party with two IVs improved */
    start_fused("trn-fm-light", 60);
    uint32_t id = run.party[1].b.id;
    int before = 0;
    for (int k = 0; k < 6; k++) before += run.party[1].b.ivs[k];
    const char *why;
    gc_choice ch = {GC_CH_MYSTERY, 0, 1, 0};
    assert(gc_run_choose(&run, &ch, &why));
    assert(run.screen.kind == GC_SCREEN_COMMAND && run.n_party == 1 && run.n_enemy == 1);
    assert(run.enemy[0].b.species == SPECIES_ID_LAPRAS && run.enemy[0].b.fusion_species == SPECIES_ID_EEVEE && run.enemy[0].b.is_boss && run.enemy[0].b.id != id);
    win_the_fight();
    assert(run.screen.kind == GC_SCREEN_REWARD && run.n_party == 2 && run.party[run.party_order[1]].b.id == id);
    {
        const gc_mon *m = &run.party[run.party_order[1]];
        int after = 0;
        for (int k = 0; k < 6; k++) after += m->b.ivs[k];
        assert(m->b.fusion_species == SPECIES_ID_EEVEE && after >= before + 6 && after <= before + 20);
    }
    check_round_trip();

    /* moderate training: the nature */
    start_fused("trn-fm-nature", 60);
    ch = (gc_choice){GC_CH_MYSTERY, 1, 1, NATURE_TIMID};
    assert(gc_run_choose(&run, &ch, &why));
    assert(run.enemy[0].b.fusion_species == SPECIES_ID_EEVEE && run.enemy[0].b.boss_segments == 3);
    win_the_fight();
    assert(run.screen.kind == GC_SCREEN_REWARD && run.n_party == 2);
    {
        const gc_mon *m = &run.party[run.party_order[1]];
        assert(m->b.species == SPECIES_ID_LAPRAS && m->b.fusion_species == SPECIES_ID_EEVEE && m->has_custom_nature && m->b.nature == NATURE_TIMID);
    }

    /* heavy training: the ability options are the FUSION half's (Eevee's), marked against the first species' starter. The ability is also written where the
     * ability lookup is not known (an old save's Pokemon), where nothing recomputes it */
    for (int variant = 0; variant < 4; variant++) {
        const int caught = variant & 1, known = variant >> 1;
        start_fused(caught ? "trn-fm-ability-caught" : "trn-fm-ability", 60);
        run.party[1].b.ability_lookup_known = known;
        sys.dex[SPECIES_ID_EEVEE].caught_attr = caught ? 1 : 0;
        sys.starters[SPECIES_ID_EEVEE].ability_attr = 1;
        sys.starters[SPECIES_ID_LAPRAS].ability_attr = 2;   /* the first species' own: Lapras's second ability is open, the third (Eevee's hidden one) is not */
        int slots[3];
        bool fresh[3];
        assert(gc_training_abilities(&run, 1, slots, fresh) == 3);
        assert(gc_ability_of_slot(&run, 1, 0) == ABILITY_ID_RUN_AWAY && gc_ability_of_slot(&run, 1, 1) == ABILITY_ID_ADAPTABILITY
               && gc_ability_of_slot(&run, 1, 2) == ABILITY_ID_ANTICIPATION);
        assert(fresh[0] && !fresh[1] && fresh[2]);
        id = run.party[1].b.id;
        ch = (gc_choice){GC_CH_MYSTERY, 2, 1, 2};
        assert(gc_run_choose(&run, &ch, &why));
        assert(run.enemy[0].b.fusion_species == SPECIES_ID_EEVEE && run.enemy[0].b.boss_segments == 3);
        win_the_fight();
        assert(run.screen.kind == GC_SCREEN_REWARD && run.n_party == 2);
        const gc_mon *m = &run.party[run.party_order[1]];
        assert(m->b.id == id && m->b.species == SPECIES_ID_LAPRAS && m->b.fusion_species == SPECIES_ID_EEVEE);
        assert(m->b.fusion_ability_index == 2 && m->b.base_ability == ABILITY_ID_ANTICIPATION && m->b.ability == ABILITY_ID_ANTICIPATION);
        assert(m->ability_index == 0);   /* the first species' own ability index stays */
        /* the half's root's starter opens that ability when the dex has caught it (and only then) */
        assert(sys.starters[SPECIES_ID_EEVEE].ability_attr == (caught ? 5u : 1u));
        assert(sys.starters[SPECIES_ID_LAPRAS].ability_attr == 2u);
        /* a save keeps it, and so does an unfuse: the second Pokemon is Eevee with the trained ability */
        if (!known) continue;   /* (the lookup is made known by the battle that follows, so a save only says the same) */
        check_round_trip();
        static gc_mon first, second;
        assert(gc_fusion_split_preview(&run, run.party_order[1], &first, &second));
        assert(first.b.species == SPECIES_ID_LAPRAS && first.ability_index == 0 && second.b.species == SPECIES_ID_EEVEE
               && second.ability_index == 2 && second.b.ability == ABILITY_ID_ANTICIPATION);
        assert(gc_fusion_split_preview(&back, back.party_order[1], &first, &second) && second.ability_index == 2);
    }

    /* the half's root is the family's first species, not the starter the half itself is (Pikachu's is Pichu's): Eevee fused with a Pikachu */
    for (int which = 0; which < 2; which++) {
        const int member = start_fused_pair("trn-fm-pichu", 60, 2, 0);
        assert(run.party[member].b.species == SPECIES_ID_EEVEE && run.party[member].b.fusion_species == SPECIES_ID_PIKACHU);
        sys.dex[SPECIES_ID_PICHU].caught_attr = which ? 1 : 0;
        sys.dex[SPECIES_ID_PIKACHU].caught_attr = which ? 0 : 1;
        sys.starters[SPECIES_ID_PICHU].ability_attr = sys.starters[SPECIES_ID_PIKACHU].ability_attr = 0;
        int slots[3];
        bool fresh[3];
        const int n = gc_training_abilities(&run, member, slots, fresh);
        assert(n >= 2 && slots[n - 1] == 2 && gc_ability_of_slot(&run, member, 2) == ABILITY_ID_LIGHTNING_ROD);   /* Pikachu's hidden ability */
        ch = (gc_choice){GC_CH_MYSTERY, 2, member, 2};
        assert(gc_run_choose(&run, &ch, &why));
        win_the_fight();
        assert(run.screen.kind == GC_SCREEN_REWARD);
        assert(sys.starters[SPECIES_ID_PICHU].ability_attr == (which ? 4u : 0u) && sys.starters[SPECIES_ID_PIKACHU].ability_attr == 0u);
    }
    puts("ok");
}

int main(void)
{
    test_light_training_returns_the_pokemon();
    test_moderate_and_heavy_training();
    test_the_clone_cannot_flee();
    test_nobody_left_to_fight();
    test_fusions_are_not_trained();
    test_fusions_train_in_classic_fusion();
    puts("all training host tests passed");
    return 0;
}

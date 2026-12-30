/* The summon sparkle of a fused Pokemon (lorenzo 2026-12-30: "sparkles don't appear if a shiny is fused with a non shiny pokemon").
 * Upstream queues ShinySparklePhase when pokemon.isShiny(true) in SummonPhase.onEnd (the player's lead, a switch-in) and in
 * EncounterPhase.end (the enemy), and isShiny() = shiny base || (has a fusion half && that half is shiny). battle-core read only the base
 * flag, so a non-shiny base fused with a shiny half never sparkled. Here the real battle start (gc_battle_setup_field) runs for every
 * combination of base shine, fusion half and its shine, for the player's lead and for a wild enemy, and the sparkle events it emits are
 * counted, and so is the switch-in of a reserve member (the player's command, as the game gives it).
 * Run: make -C game-core build/fusion_sparkle_host_test && game-core/build/fusion_sparkle_host_test */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run r;
static gc_system sys;
static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "fusion sparkle line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static const int SPECIES[2] = {SPECIES_ID_BULBASAUR, SPECIES_ID_CHARMANDER};

static void setup(void)
{
    const char *why;
    gc_system_init_defaults(&sys);
    gc_run_new(&r, GAME_MODES_CLASSIC, "fusion-sparkle", 4242);
    gc_starter st[2];
    memset(st, 0, sizeof st);
    for (int i = 0; i < 2; i++) {
        st[i].species = (uint16_t)SPECIES[i];
        st[i].tera_type = -1;
        memset(st[i].ivs, 15, 6);
        st[i].moves[0] = MOVE_ID_TACKLE;
    }
    CHECK(gc_run_set_starters(&r, st, 2, &why));
    r.sys = &sys;
    gc_event e;
    while (gc_run_next_event(&r, &e)) {}
    CHECK(r.n_party == 2 && r.n_enemy >= 1 && r.battle_type != BATTLE_TYPE_TRAINER);
}

/* the sparkle events of everything queued since the last call, per battler (0 player lead, 2 the wild enemy) */
static void sparkles(int count[4])
{
    memset(count, 0, 4 * sizeof *count);
    gc_event e;
    while (gc_run_next_event(&r, &e))
        if (e.kind == GC_EV_BATTLE)
            for (int i = 0; i < e.b; i++) {
                const pr_event *be = &r.battle_events[e.a + i];
                if (be->type == PR_EV_SHINY_SPARKLE && be->battler >= 0 && be->battler < 4) count[be->battler]++;
            }
}

static void set_look(gc_mon *m, bool base_shiny, bool fused, bool fusion_shiny)
{
    m->b.shiny = base_shiny;
    m->b.fusion_species = fused ? SPECIES_ID_SQUIRTLE : 0;
    m->b.fusion_form = 0;
    m->fusion_shiny = fusion_shiny;
}

int main(void)
{
    pr_closures_init();
    int n = 0;
    /* the lead of the player's party and the wild enemy of the first wave, over base shine x fused x fusion half's shine */
    for (int mask = 0; mask < 8; mask++) {
        const bool base_shiny = mask & 1, fused = mask & 2, fusion_shiny = mask & 4;
        const bool shiny = base_shiny || (fused && fusion_shiny);   /* Pokemon.isShiny() */
        for (int side = 0; side < 2; side++) {
            setup();
            /* nothing else shines, so the only sparkle there can be is the one under test */
            for (int i = 0; i < r.n_party; i++) set_look(&r.party[i], false, false, false);
            for (int i = 0; i < r.n_enemy; i++) set_look(&r.enemy[i], false, false, false);
            set_look(side == 0 ? &r.party[r.party_order[0]] : &r.enemy[0], base_shiny, fused, fusion_shiny);
            int c[4];
            gc_battle_setup_field(&r, true);
            sparkles(c);
            CHECK(c[1] == 0 && c[3] == 0);
            CHECK(c[0] == (side == 0 && shiny ? 1 : 0));
            CHECK(c[2] == (side == 1 && shiny ? 1 : 0));
            n++;
        }
    }
    /* a switch-in (SwitchSummonPhase.onEnd) of a reserve member, the same combinations */
    for (int mask = 0; mask < 8; mask++) {
        const bool base_shiny = mask & 1, fused = mask & 2, fusion_shiny = mask & 4;
        setup();
        for (int i = 0; i < r.n_party; i++) set_look(&r.party[i], false, false, false);
        for (int i = 0; i < r.n_enemy; i++) set_look(&r.enemy[i], false, false, false);
        const int reserve = r.party_order[1];
        set_look(&r.party[reserve], base_shiny, fused, fusion_shiny);
        gc_battle_setup_field(&r, true);   /* the battle starts: the lead is out, nobody sparkles */
        int c[4];
        sparkles(c);
        CHECK(c[0] == 0 && c[1] == 0 && c[2] == 0 && c[3] == 0);
        if (r.screen.kind != GC_SCREEN_COMMAND) gc_battle_command_screen(&r);
        const char *why = NULL;
        const gc_choice sw = {GC_CH_POKEMON, 1, -1, 0};
        CHECK(gc_run_choose(&r, &sw, &why));
        CHECK(r.bt.field[0] == &r.party[reserve].b);   /* the reserve member is the one on the field now */
        sparkles(c);
        CHECK(c[0] == (base_shiny || (fused && fusion_shiny) ? 1 : 0) && c[1] == 0 && c[3] == 0);
        n++;
    }

    /* a stale mirror is rebuilt from the Pokemon's own record at every battle start: unfusing between two battles ends the sparkle */
    setup();
    for (int i = 0; i < r.n_party; i++) set_look(&r.party[i], false, false, false);
    for (int i = 0; i < r.n_enemy; i++) set_look(&r.enemy[i], false, false, false);
    gc_mon *lead = &r.party[r.party_order[0]];
    set_look(lead, false, true, true);
    int c[4];
    gc_battle_setup_field(&r, true);
    sparkles(c);
    CHECK(c[0] == 1 && lead->b.fusion_shiny_seen);
    set_look(lead, false, false, false);   /* what an unfuse leaves: no fusion half, fusion_shiny cleared */
    gc_battle_setup_field(&r, true);
    sparkles(c);
    CHECK(c[0] == 0 && !lead->b.fusion_shiny_seen);
    set_look(lead, false, true, false);    /* a fusion with a non-shiny half stays plain */
    gc_battle_setup_field(&r, true);
    sparkles(c);
    CHECK(c[0] == 0 && !lead->b.fusion_shiny_seen);

    /* the helper itself, with the half's flag set but no fusion half: isFusionShiny() is false without a fusion */
    pr_pokemon p;
    memset(&p, 0, sizeof p);
    p.fusion_shiny_seen = true;
    CHECK(!pr_is_shiny(&p));
    p.fusion_species = SPECIES_ID_SQUIRTLE;
    CHECK(pr_is_shiny(&p));
    p.fusion_shiny_seen = false;
    CHECK(!pr_is_shiny(&p));
    p.shiny = true;
    CHECK(pr_is_shiny(&p));
    printf("Fusion sparkle: %u checks passed (%d battles: base x fusion x half, a start for the player and the enemy, a switch-in)\n", checks, n + 3);
    return 0;
}

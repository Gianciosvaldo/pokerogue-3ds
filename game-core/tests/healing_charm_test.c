/* The Healing Charm in battle (HealingBoosterModifier in PokemonHealPhase.getHealAmount): each stack adds a tenth to what a heal gives, rounded down, up to
 * the maximum HP; only the player's side has it. battle-core's heal phase reads the stacks game-core puts on the battle.
 * With a file argument (tools/healdiff.sh) it replays upstream's answers instead: "H player stacks hp preventFullHeal maxHp expected" lines. */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run;
static int checks;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "healing charm FAIL line %d: %s\n", __LINE__, #x); exit(1); } checks++; } while (0)

static double amount(bool player, int stacks, double hp, bool prevent_full, double max_hp)
{
    static pr_battle bt;
    memset(&bt, 0, sizeof bt);
    bt.healing_charm_stacks = (uint8_t)stacks;
    return pr_heal_amount(&bt, player, hp, prevent_full, max_hp);
}

static void formula(void)
{
    CHECK(amount(true, 0, 10, false, 100) == 10);
    CHECK(amount(true, 1, 10, false, 100) == 11);
    CHECK(amount(true, 5, 10, false, 100) == 15);
    CHECK(amount(true, 3, 7, false, 100) == 9);      /* 9.1 rounded down */
    CHECK(amount(false, 5, 10, false, 100) == 10);   /* the enemy's heals are not the player's charms' */
    CHECK(amount(true, 5, 100, false, 120) == 120);  /* capped at the maximum HP */
    CHECK(amount(true, 5, 100, true, 120) == 119);
    CHECK(amount(true, 3, -7, false, 100) == -10);   /* Liquid Ooze's damage grows too: -9.1 rounded down */
}

/* one turn of a run whose lead holds Leftovers, with `stacks` Healing Charms: the lead's HP after it */
static int after_a_turn(int stacks)
{
    static const int party[3] = {SPECIES_ID_BULBASAUR, SPECIES_ID_CHARMANDER, SPECIES_ID_SQUIRTLE};
    gc_starter team[3];
    memset(team, 0, sizeof team);
    for (int i = 0; i < 3; i++) {
        team[i].species = (uint16_t)party[i];
        team[i].tera_type = -1;
        for (int k = 0; k < 6; k++) team[i].ivs[k] = 15;
    }
    memset(&run, 0, sizeof run);
    gc_run_new(&run, GAME_MODES_CLASSIC, "healing-charm", 7);
    const char *why = NULL;
    CHECK(gc_run_set_starters(&run, team, 3, &why));
    CHECK(run.screen.kind == GC_SCREEN_COMMAND);
    gc_event ev;
    while (gc_run_next_event(&run, &ev)) {}
    gc_mon *lead = &run.party[run.party_order[0]];
    lead->b.stats[STAT_HP] = 160;   /* a sixteenth is 10 */
    lead->b.hp = 80;
    gc_item_add(&run, "LEFTOVERS", -1, lead->b.id, 1);
    if (stacks) gc_item_add(&run, "HEALING_CHARM", -1, 0, stacks);
    gc_items_to_battle(&run);
    CHECK(run.bt.healing_charm_stacks == stacks);
    const gc_choice fight = {GC_CH_FIGHT, 0, -1, 0};
    CHECK(gc_run_choose(&run, &fight, &why));
    while (gc_run_next_event(&run, &ev)) {}
    CHECK(run.screen.kind == GC_SCREEN_COMMAND);
    return lead->b.hp;
}

/* the same turn (the charm draws nothing) heals 10, 11 and 15 */
static void in_a_run(void)
{
    const int plain = after_a_turn(0);
    CHECK(plain > 0 && plain < 140);
    CHECK(after_a_turn(1) == plain + 1);
    CHECK(after_a_turn(5) == plain + 5);
}

static int replay(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); return 2; }
    int cases = 0, bad = 0, player, stacks, prevent;
    double hp, max_hp, expected;
    while (fscanf(f, " H %d %d %lf %d %lf %lf", &player, &stacks, &hp, &prevent, &max_hp, &expected) == 6) {
        const double got = amount(player != 0, stacks, hp, prevent != 0, max_hp);
        cases++;
        if (got != expected && bad++ < 10) printf("MISMATCH player %d stacks %d hp %g prevent %d max %g: %g, upstream %g\n", player, stacks, hp, prevent, max_hp, got, expected);
    }
    fclose(f);
    printf("TOTAL %d cases, %d mismatches\n", cases, bad);
    return bad || !cases;
}

int main(int argc, char **argv)
{
    if (argc > 1) return replay(argv[1]);
    formula();
    in_a_run();
    printf("healing charm: %d checks passed\n", checks);
    return 0;
}

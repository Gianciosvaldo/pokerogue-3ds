/* Evolution item weights in the reward shop (upstream 1.12.3.0 init-modifier-pools.ts):
 *   EVOLUTION_ITEM (GREAT pool)       weight Phaser.Math.Clamp(Math.ceil(waveIndex / 10 - 1) * 2, 0, 10), maxWeight 10
 *   RARE_EVOLUTION_ITEM (ULTRA pool)  weight Phaser.Math.Clamp(Math.ceil(waveIndex / 10 - 1) * 4, 0, 40), maxWeight 40
 * (the 8555c08 pin had min(ceil(wave / 15), 8) and min(ceil(wave / 15) * 4, 32)). The expected numbers below were computed with that JavaScript
 * expression, not with this port's function. Usage: evo_weight_host_test */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "evo weight FAIL line %d: %s\n", __LINE__, #x); exit(1); } checks++; } while (0)
#define CHECK_EQ(a, b) do { long long va_ = (long long)(a), vb_ = (long long)(b); if (va_ != vb_) { \
    fprintf(stderr, "evo weight FAIL line %d: %s == %s (%lld vs %lld)\n", __LINE__, #a, #b, va_, vb_); exit(1); } checks++; } while (0)

extern int pr_reward_weight(pr_reward_ctx *ctx, int item, int tier, int reroll_count);

static gc_run run;

static void setup(int mode)
{
    static const char seed[] = "evo-weight";
    memset(&run, 0, sizeof run);
    gc_run_new(&run, mode, seed, 7);
    gc_starter team[1];
    memset(team, 0, sizeof team);
    team[0].species = SPECIES_ID_BULBASAUR;
    team[0].tera_type = -1;
    for (int k = 0; k < 6; k++) team[0].ivs[k] = 15;
    const char *why = "";
    CHECK(gc_run_set_starters(&run, team, 1, &why));
}

static int weight_at(int item, int tier, int wave)
{
    pr_reward_ctx *ctx = gc_reward_ctx(&run);
    ctx->wave = wave;
    return pr_reward_weight(ctx, item, tier, 0);
}

/* wave, EVOLUTION_ITEM, RARE_EVOLUTION_ITEM */
static const int expected[][3] = {
    {0, 0, 0}, {1, 0, 0}, {9, 0, 0}, {10, 0, 0}, {11, 2, 4}, {20, 2, 4}, {21, 4, 8}, {30, 4, 8}, {31, 6, 12}, {40, 6, 12},
    {41, 8, 16}, {50, 8, 16}, {51, 10, 20}, {60, 10, 20}, {61, 10, 24}, {100, 10, 36}, {101, 10, 40}, {150, 10, 40},
    {151, 10, 40}, {200, 10, 40}, {1000, 10, 40}, {10000, 10, 40},
};

static void pool_max_weight(int tier, int item, int max_weight)
{
    int found = 0;
    for (int i = 0; i < pr_player_pool[tier].n; i++) {
        const pr_pool_entry_p *e = &pr_player_pool_entries[pr_player_pool[tier].start + i];
        if (e->item != item) continue;
        found++;
        CHECK_EQ(e->weight, -1);               /* a weight function (src/pools.c) */
        CHECK_EQ(e->max_weight, max_weight);   /* upstream's third constructor argument */
    }
    CHECK_EQ(found, 1);
}

int main(void)
{
    const int modes[] = {GAME_MODES_CLASSIC, GAME_MODES_ENDLESS};
    for (int m = 0; m < 2; m++) {
        setup(modes[m]);
        for (unsigned i = 0; i < sizeof expected / sizeof expected[0]; i++) {
            CHECK_EQ(weight_at(PR_ITEM_EVOLUTION_ITEM, MODIFIER_TIER_GREAT, expected[i][0]), expected[i][1]);
            CHECK_EQ(weight_at(PR_ITEM_RARE_EVOLUTION_ITEM, MODIFIER_TIER_ULTRA, expected[i][0]), expected[i][2]);
        }
        /* every wave up to 2000 against the same expression, written the long way: ceil((wave - 10) / 10), clamped */
        for (int w = 0; w <= 2000; w++) {
            const int steps = w <= 10 ? 0 : (w - 10 + 9) / 10;
            const int a = steps * 2 > 10 ? 10 : steps * 2;
            const int b = steps * 4 > 40 ? 40 : steps * 4;
            CHECK_EQ(weight_at(PR_ITEM_EVOLUTION_ITEM, MODIFIER_TIER_GREAT, w), a);
            CHECK_EQ(weight_at(PR_ITEM_RARE_EVOLUTION_ITEM, MODIFIER_TIER_ULTRA, w), b);
        }
    }
    pool_max_weight(MODIFIER_TIER_GREAT, PR_ITEM_EVOLUTION_ITEM, 10);
    pool_max_weight(MODIFIER_TIER_ULTRA, PR_ITEM_RARE_EVOLUTION_ITEM, 40);
    printf("evo weight: %d checks, 0 failures\n", checks);
    return 0;
}

/* Same-species egg pity (upstream 1.12.3.0): what tests/species_egg_test.c (4576 constructors against upstream's own) cannot say alone: the migration of
 * a profile saved before the counters, their save, the limits, and the guarantees worked out by hand.
 *  - gc_system_migrate_starter_pity: 3 pity points per price discount the starter had earned, only while a variant is missing;
 *  - gc_system_load: a save without the "starter_pity" section is migrated, one with it (even an empty one) is not; the counters survive a save;
 *  - gc_system_buy_species_egg: a counter at its limit still works, 21 eggs without a shiny make the next one shiny, 11 shiny ones with a variant
 *    missing make the next one that variant. */
#include "../src/internal.h"
#include "gc/gacha.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static unsigned checks;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"egg pity FAIL line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static gc_system sys, other;
static uint8_t save[1024 * 1024], cut[1024 * 1024];

/* the hash and checksum of the save format (gc_save.c), to take a section out of a save the way an older game never wrote it */
static uint32_t fnv(const char *s) { uint32_t h = 2166136261u; while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; } return h; }
static uint32_t crc(const uint8_t *p, size_t n)
{
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1))); }
    return ~c;
}
static size_t without_section(const uint8_t *in, size_t n, const char *name, uint8_t *out)
{
    uint32_t body_len; memcpy(&body_len, in + 12, 4);
    memcpy(out, in, 20);
    size_t at = 20, o = 20; const size_t end = 20 + body_len; bool found = false;
    while (at + 8 <= end) {
        uint32_t h, len; memcpy(&h, in + at, 4); memcpy(&len, in + at + 4, 4);
        if (h == fnv(name)) found = true;
        else { memcpy(out + o, in + at, 8 + len); o += 8 + len; }
        at += 8 + len;
    }
    CHECK(found && at == end && n == end);
    const uint32_t nl = (uint32_t)(o - 20), c = crc(out + 20, nl);
    memcpy(out + 12, &nl, 4); memcpy(out + 16, &c, 4);
    return o;
}
static void buy(int id, int k)
{
    gc_gacha_ctx ctx;
    const char *why = NULL;
    memset(&ctx, 0, sizeof ctx);
    ctx.entropy = (pr_rng){(double)(1 + 7 * k), 0.013 * k + 0.1, 0.5 - 0.01 * k, 0.25 + 0.02 * k, 0};
    ctx.timestamp_ms = 1792627200000ULL;
    CHECK(gc_system_buy_species_egg(&sys, id, &ctx, &why));
}
static int first_species_of_cost(int cost) { for (int i = 0; i < gc_starter_cost_count; i++) if (gc_starter_costs[i].cost == cost) return gc_starter_costs[i].id; return 0; }

int main(void)
{
    /* the thresholds by price, typed here from upstream's v1_12_2_0.ts (eggCostReductionThresholds) */
    static const int thr[10][3] = {{20,40,80},{20,40,80},{20,40,80},{15,30,60},{15,30,60},{15,30,60},{10,20,40},{10,20,40},{10,20,40},{8,16,32}};
    static const int price[10] = {20,20,15,12,10,8,7,6,6,5};   /* eggCost by point cost, upstream starters.ts */
    const char *why = NULL;

    /* flat price whatever was hatched */
    for (int c = 1; c <= 10; c++) {
        const int id = first_species_of_cost(c);
        CHECK(id > 0);
        gc_system_init_defaults(&sys);
        sys.dex[id].hatched_count = 0; CHECK(gc_system_species_egg_cost(&sys, id) == price[c - 1]);
        sys.dex[id].hatched_count = 1000; CHECK(gc_system_species_egg_cost(&sys, id) == price[c - 1]);
    }

    /* the migration: 3 per discount earned, by the price's thresholds, only while a variant (32 or 64) is missing */
    for (int c = 1; c <= 10; c++) {
        const int id = first_species_of_cost(c);
        const int hatched_list[] = {0, thr[c-1][0] - 1, thr[c-1][0], thr[c-1][1] - 1, thr[c-1][1], thr[c-1][2] - 1, thr[c-1][2], thr[c-1][2] + 50};
        for (unsigned t = 0; t < sizeof hatched_list / sizeof *hatched_list; t++) {
            int reached = 0;
            for (int k = 0; k < 3; k++) if (hatched_list[t] >= thr[c-1][k]) reached++;
            for (int v = 0; v < 4; v++) {
                gc_system_init_defaults(&sys);
                sys.dex[id].hatched_count = (uint32_t)hatched_list[t];
                sys.dex[id].caught_attr = 157u | (v & 1 ? 32u : 0) | (v & 2 ? 64u : 0);
                gc_system_migrate_starter_pity(&sys);
                CHECK(gc_system_starter_pity(&sys, id)[0] == 0);
                CHECK(gc_system_starter_pity(&sys, id)[1] == (v == 3 ? 0 : 3 * reached));
            }
        }
    }
    {   /* every starter is migrated by its own count (80 hatched earns all three discounts at every price); a species that is not a starter, never */
        gc_system_init_defaults(&sys);
        for (int i = 0; i < gc_starter_cost_count; i++) sys.dex[gc_starter_costs[i].id].hatched_count = 80;
        for (int s = 1; s <= GC_MAX_SPECIES_ID; s++) sys.dex[s].hatched_count = 80;
        gc_system_migrate_starter_pity(&sys);
        CHECK(gc_starter_cost_count <= GC_STARTER_PITY_SLOTS);
        for (int i = 0; i < gc_starter_cost_count; i++) CHECK(sys.starter_pity[i][0] == 0 && sys.starter_pity[i][1] == 9 && gc_system_starter_pity(&sys, gc_starter_costs[i].id) == sys.starter_pity[i]);
        for (int i = gc_starter_cost_count; i < GC_STARTER_PITY_SLOTS; i++) CHECK(sys.starter_pity[i][0] == 0 && sys.starter_pity[i][1] == 0);
        for (int s = 0; s <= GC_MAX_SPECIES_ID; s++) CHECK((gc_starter_cost(s) > 0) == (gc_system_starter_pity(&sys, (uint16_t)s) != NULL));
        CHECK(gc_system_starter_pity(NULL, (uint16_t)gc_starter_costs[0].id) == NULL);
        gc_system_migrate_starter_pity(NULL);
    }

    /* save: the counters survive, an empty profile writes the section too, and a save without it is migrated while one with it is not */
    gc_system_init_defaults(&sys);
    const int a = first_species_of_cost(3), b = first_species_of_cost(8);
    sys.dex[a].hatched_count = 40; sys.dex[a].caught_attr = 157; sys.dex[b].hatched_count = 40; sys.dex[b].caught_attr = 157;
    gc_system_starter_pity(&sys, a)[0] = 14; gc_system_starter_pity(&sys, a)[1] = 10;
    gc_system_starter_pity(&sys, b)[0] = 0; gc_system_starter_pity(&sys, b)[1] = 0;
    size_t n = gc_system_save(&sys, save, sizeof save);
    CHECK(n && gc_system_load(&other, save, n, &why));
    CHECK(gc_system_starter_pity(&other, a)[0] == 14 && gc_system_starter_pity(&other, a)[1] == 10);
    CHECK(gc_system_starter_pity(&other, b)[0] == 0 && gc_system_starter_pity(&other, b)[1] == 0);   /* saved as zero, so not migrated although it would be */
    CHECK(!memcmp(&sys, &other, sizeof sys));
    {
        const size_t m = without_section(save, n, "starter_pity", cut);
        CHECK(gc_system_load(&other, cut, m, &why));
        int thresholds_a = 0, thresholds_b = 0;
        for (int k = 0; k < 3; k++) { thresholds_a += 40 >= thr[2][k]; thresholds_b += 40 >= thr[7][k]; }
        CHECK(gc_system_starter_pity(&other, a)[0] == 0 && gc_system_starter_pity(&other, a)[1] == 3 * thresholds_a);   /* from before the counters: its pity is the migration's */
        CHECK(gc_system_starter_pity(&other, b)[1] == 3 * thresholds_b && thresholds_a == 2 && thresholds_b == 3);
    }
    {   /* a record for a species that is not a starter (a save from a game with other data) is skipped, the rest still loads */
        gc_system_init_defaults(&sys);
        gc_system_starter_pity(&sys, a)[0] = 7; gc_system_starter_pity(&sys, a)[1] = 5;
        n = gc_system_save(&sys, save, sizeof save);
        uint32_t body_len; memcpy(&body_len, save + 12, 4);
        size_t at = 20; bool found = false;
        while (at + 8 <= 20 + body_len) {
            uint32_t h, len; memcpy(&h, save + at, 4); memcpy(&len, save + at + 4, 4);
            if (h == fnv("starter_pity")) { found = true; CHECK(len == 16 + 4); const uint16_t none = 0; memcpy(save + at + 8 + 16, &none, 2); }
            at += 8 + len;
        }
        CHECK(found);
        const uint32_t c = crc(save + 20, body_len); memcpy(save + 16, &c, 4);
        CHECK(gc_system_load(&other, save, n, &why));
        for (int k = 0; k < GC_STARTER_PITY_SLOTS; k++) CHECK(!other.starter_pity[k][0] && !other.starter_pity[k][1]);
    }
    {   /* a profile with nothing to count writes the section (empty) */
        gc_system_init_defaults(&sys);
        n = gc_system_save(&sys, save, sizeof save);
        CHECK(n && without_section(save, n, "starter_pity", cut) < n);
        sys.dex[a].hatched_count = 80; sys.dex[a].caught_attr = 157;
        n = gc_system_save(&sys, save, sizeof save);
        CHECK(n && gc_system_load(&other, save, n, &why) && gc_system_starter_pity(&other, a)[1] == 0);
    }

    /* buying: the limits and the guarantees. A species with variants, one egg per entropy */
    int vid = 0;
    for (int i = 0; i < gc_egg_pool_count && !vid; i++) if (gc_egg_pool[i].variants && gc_starter_cost(gc_egg_pool[i].species) > 0) vid = gc_egg_pool[i].species;
    CHECK(vid > 0);
    for (int k = 0; k < 24; k++) {
        const int id = first_species_of_cost(5);
        /* the 21st egg without a shiny is shiny whatever the roll, and the counter starts again; so is a counter at its limit (it must not wrap round) */
        for (int start = 20; start <= 255; start += 235) {
            gc_system_init_defaults(&sys);
            sys.dex[id].caught_attr = 157; sys.starters[id].candy_count = 999; gc_system_starter_pity(&sys, id)[0] = (uint8_t)start;
            buy(id, k);
            CHECK(sys.eggs[sys.n_eggs - 1].is_shiny && gc_system_starter_pity(&sys, id)[0] == 0);
        }
        /* 11 shiny eggs while a variant is missing: the 11th is that variant. EPIC (64) missing only */
        for (int start = 10; start <= 255; start += 245) {
            gc_system_init_defaults(&sys);
            sys.dex[vid].caught_attr = 157 | 32; sys.starters[vid].candy_count = 999; gc_system_starter_pity(&sys, vid)[0] = 20; gc_system_starter_pity(&sys, vid)[1] = (uint8_t)start;
            buy(vid, k);
            CHECK(sys.eggs[sys.n_eggs - 1].is_shiny && sys.eggs[sys.n_eggs - 1].variant_tier == 2 && gc_system_starter_pity(&sys, vid)[1] == 0);
        }
        /* RARE (32) missing only */
        gc_system_init_defaults(&sys);
        sys.dex[vid].caught_attr = 157 | 64; sys.starters[vid].candy_count = 999; gc_system_starter_pity(&sys, vid)[0] = 20; gc_system_starter_pity(&sys, vid)[1] = 10;
        buy(vid, k);
        CHECK(sys.eggs[sys.n_eggs - 1].variant_tier == 1 && gc_system_starter_pity(&sys, vid)[1] == 0);
        /* both missing: one of the two, 3 in 4 RARE (the spread is the fixture's; here only that it is a variant) */
        gc_system_init_defaults(&sys);
        sys.dex[vid].caught_attr = 157; sys.starters[vid].candy_count = 999; gc_system_starter_pity(&sys, vid)[0] = 20; gc_system_starter_pity(&sys, vid)[1] = 10;
        buy(vid, k);
        CHECK((sys.eggs[sys.n_eggs - 1].variant_tier == 1 || sys.eggs[sys.n_eggs - 1].variant_tier == 2) && gc_system_starter_pity(&sys, vid)[1] == 0);
        /* an egg of another species holding that variant does not count */
        gc_system_init_defaults(&sys);
        sys.dex[vid].caught_attr = 157 | 32; sys.starters[vid].candy_count = 999; gc_system_starter_pity(&sys, vid)[0] = 20; gc_system_starter_pity(&sys, vid)[1] = 10;
        sys.n_eggs = 1; sys.eggs[0] = (gc_egg){.id = 3, .species = (uint16_t)(vid + 1), .variant_tier = 2};
        buy(vid, k);
        CHECK(sys.eggs[sys.n_eggs - 1].variant_tier == 2 && gc_system_starter_pity(&sys, vid)[1] == 0);
        /* one egg short of the guarantee: the counter counts, and goes back to 0 only when the roll itself brought the missing variant */
        gc_system_init_defaults(&sys);
        sys.dex[vid].caught_attr = 157 | 32; sys.starters[vid].candy_count = 999; gc_system_starter_pity(&sys, vid)[0] = 20; gc_system_starter_pity(&sys, vid)[1] = 9;
        buy(vid, k);
        CHECK(gc_system_starter_pity(&sys, vid)[1] == (sys.eggs[sys.n_eggs - 1].variant_tier == 2 ? 0 : 10));
        /* nothing missing (both caught, or the missing one already waits in an egg): the counter stays where it is */
        gc_system_init_defaults(&sys);
        sys.dex[vid].caught_attr = 157 | 96; sys.starters[vid].candy_count = 999; gc_system_starter_pity(&sys, vid)[0] = 20; gc_system_starter_pity(&sys, vid)[1] = 10;
        buy(vid, k);
        CHECK(gc_system_starter_pity(&sys, vid)[1] == 10);
        gc_system_init_defaults(&sys);
        sys.dex[vid].caught_attr = 157 | 32; sys.starters[vid].candy_count = 999; gc_system_starter_pity(&sys, vid)[0] = 20; gc_system_starter_pity(&sys, vid)[1] = 10;
        sys.n_eggs = 1; sys.eggs[0] = (gc_egg){.id = 3, .species = (uint16_t)vid, .variant_tier = 2};
        buy(vid, k);
        CHECK(gc_system_starter_pity(&sys, vid)[1] == 10);
    }

    /* The Egg Machine's rare egg move rates (1.12.3.0: common 36, rare 24, epic 12, legendary 6; boosted by the Move Up machine 12, 8, 6, 4): many pulls
     * with fixed seeds, the share of eggs that got the rare move is within 4 standard deviations of 1/rate (tiers with 400+ eggs; upstream's exact
     * eggs are compared by tools/egggachadiff.sh, which CI does not run) */
    {
        static const int normal[4] = {36, 24, 12, 6}, boosted[4] = {12, 8, 6, 4};
        for (int machine = 0; machine < 3; machine++) {
            long eggs[4] = {0}, rare[4] = {0};
            for (int i = 0; i < 2400 + 1500; i++) {
                const bool legendary_pass = i >= 2400;   /* one egg per pull with the legendary pity one short: a legendary one unless the roll was already better */
                gc_gacha_ctx c; gc_gacha_result out; char seed[40]; pr_seedstr sd;
                snprintf(seed, sizeof seed, "egg-pity-rates-%d-%d", machine, i);
                pr_seed_from_ascii(&sd, seed);
                memset(&c, 0, sizeof c); c.machine = machine; c.cursor = legendary_pass ? 0 : 4; c.timestamp_ms = 1791504000000ULL;
                pr_rng_sow(&c.entropy, &sd); pr_rng_sow(&c.scene_rng, &sd);
                gc_system_init_defaults(&sys);
                for (int v = 0; v < 4; v++) sys.voucher_counts[v] = 20;
                if (legendary_pass) sys.egg_pity[3] = 411;
                CHECK(gc_system_gacha_pull(&sys, &c, &out, &why));
                for (int e = 0; e < sys.n_eggs; e++) {
                    const gc_egg *g = &sys.eggs[e];
                    const int t = g->species == SPECIES_ID_MANAPHY || g->species == SPECIES_ID_PHIONE ? 2 : g->tier;
                    eggs[t]++; rare[t] += g->egg_move_index == 3;
                }
            }
            for (int t = 0; t < 4; t++) {
                if (eggs[t] < 400) continue;
                const double p = 1.0 / (machine == 0 ? boosted[t] : normal[t]), mean = p * (double)eggs[t], sd4 = 4 * sqrt((double)eggs[t] * p * (1 - p));
                if (getenv("EGG_PITY_RATES")) fprintf(stderr, "machine %d tier %d: %ld eggs, %ld rare, expected %.1f +- %.1f\n", machine, t, eggs[t], rare[t], mean, sd4);
                CHECK(fabs((double)rare[t] - mean) <= sd4);
            }
        }
    }

    printf("Egg pity: %u checks passed\n", checks);
    return 0;
}

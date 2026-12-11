/* Upstream's own achievements (gc/up_achv.h): the table against the dump, the slots, the amounts and the Challenge ones. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "gc/achv.h"
#include "gc/run.h"
#include "gc/system.h"
#include "gc/up_achv.h"
#include "pr_enums.h"

static gc_system S;
static int checks;
#define CHECK(c) do { checks++; if (!(c)) { fprintf(stderr, "up_achv_test: FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static int flags_set(void)
{
    int n = 0;
    for (int i = 0; i < 512; i++) n += S.achievement_flags[i] != 0;
    return n;
}

static int first_unlocked(void)
{
    for (int i = 0; i < GC_UACHV_COUNT; i++)
        if (gc_up_achv_unlocked(&S, i)) return i;
    return -1;
}

int main(void)
{
    /* the table: 76 rows, and each GC_UACHV_X names the row of the key X (a leading underscore of upstream's key left out) */
    CHECK(gc_up_achv_count == 76 && GC_UACHV_COUNT == 76);
    {
        static const char *const names[] = {
#define NAME_(n) #n,
            GC_UACHV_LIST(NAME_)
#undef NAME_
        };
        CHECK((int)(sizeof names / sizeof names[0]) == gc_up_achv_count);
        for (int i = 0; i < gc_up_achv_count; i++) {
            const char *id = gc_up_achv_defs[i].id;
            CHECK(!strcmp(id[0] == '_' ? id + 1 : id, names[i]));
            CHECK(gc_up_achv_defs[i].score > 0 && gc_up_achv_defs[i].key[0] && gc_up_achv_defs[i].icon[0]);
        }
        CHECK(GC_UACHV_CLASSIC_VICTORY == 0 && GC_UACHV_10K_MONEY == 6 && GC_UACHV_TERASTALLIZE == 25 && GC_UACHV_DAILY_VICTORY == 40 && GC_UACHV_BREEDERS_IN_SPACE == 75);
    }

    /* slots: the first seven keep GC_ACHV_CLASSIC_VICTORY.., the other 69 follow in table order, all inside upstream's 80, none twice */
    {
        CHECK(gc_up_achv_slot(GC_UACHV_CLASSIC_VICTORY) == GC_ACHV_CLASSIC_VICTORY && gc_up_achv_slot(GC_UACHV_UNEVOLVED_CLASSIC_VICTORY) == GC_ACHV_UNEVOLVED_CLASSIC);
        for (int i = 0; i < 5; i++) CHECK(gc_up_achv_slot(GC_UACHV_10_RIBBONS + i) == GC_ACHV_10_RIBBONS + i);
        CHECK(gc_up_achv_slot(-1) == -1 && gc_up_achv_slot(GC_UACHV_COUNT) == -1);
        unsigned char seen[512] = {0};
        int next = GC_ACHV_100_RIBBONS + 1;
        for (int i = 0; i < GC_UACHV_COUNT; i++) {
            const int s = gc_up_achv_slot(i);
            CHECK(s >= GC_ACHV_UPSTREAM_FIRST && s < GC_ACHV_UPSTREAM_FIRST + GC_ACHV_UPSTREAM_SLOTS && !seen[s]);
            seen[s] = 1;
            const bool seven = i == GC_UACHV_CLASSIC_VICTORY || i == GC_UACHV_UNEVOLVED_CLASSIC_VICTORY || (i >= GC_UACHV_10_RIBBONS && i <= GC_UACHV_100_RIBBONS);
            if (!seven) CHECK(s == next++);
        }
        CHECK(next == GC_ACHV_100_RIBBONS + 1 + 69 && next <= GC_ACHV_UPSTREAM_FIRST + GC_ACHV_UPSTREAM_SLOTS);
        /* none of our own achievements (gc/achv.h) is kept in one of them */
        for (int id = 0; id < GC_ACHV_COUNT; id++) CHECK(!seen[gc_achv_slot(id)]);
    }

    /* tiers (Achv.getTier): the score */
    CHECK(gc_up_achv_tier(GC_UACHV_CLASSIC_VICTORY) == GC_UACHV_TIER_MASTER && gc_up_achv_tier(GC_UACHV_10_RIBBONS) == GC_UACHV_TIER_ULTRA &&
          gc_up_achv_tier(GC_UACHV_25_RIBBONS) == GC_UACHV_TIER_ROGUE && gc_up_achv_tier(GC_UACHV_10K_MONEY) == GC_UACHV_TIER_GREAT &&
          gc_up_achv_tier(GC_UACHV_1M_MONEY) == GC_UACHV_TIER_ULTRA && gc_up_achv_tier(GC_UACHV_FRESH_START) == GC_UACHV_TIER_MASTER);

    /* unlock: once, only its slot, nothing else touched */
    gc_system_init_defaults(&S);
    CHECK(first_unlocked() < 0);
    {
        const int before = flags_set();
        CHECK(gc_up_achv_unlock(&S, GC_UACHV_TERASTALLIZE) && gc_up_achv_unlocked(&S, GC_UACHV_TERASTALLIZE));
        CHECK(!gc_up_achv_unlock(&S, GC_UACHV_TERASTALLIZE));
        CHECK(flags_set() == before + 1 && S.achievement_flags[gc_up_achv_slot(GC_UACHV_TERASTALLIZE)] == 1);
        CHECK(!gc_up_achv_unlock(&S, -1) && !gc_up_achv_unlock(&S, GC_UACHV_COUNT) && !gc_up_achv_unlock(NULL, 0));
        CHECK(!gc_up_achv_unlocked(NULL, 0) && !gc_up_achv_unlocked(&S, GC_UACHV_COUNT));
    }

    /* secret ones: hidden until unlocked, or until the parent is (achvs-ui-handler) */
    gc_system_init_defaults(&S);
    CHECK(gc_up_achv_hidden(&S, GC_UACHV_100K_MONEY) && gc_up_achv_hidden(&S, GC_UACHV_STELLAR_TERASTALLIZE) && gc_up_achv_hidden(&S, GC_UACHV_LV_100));
    CHECK(!gc_up_achv_hidden(&S, GC_UACHV_10K_MONEY) && !gc_up_achv_hidden(&S, GC_UACHV_TERASTALLIZE));   /* not secret */
    gc_up_achv_unlock(&S, GC_UACHV_10K_MONEY);
    CHECK(!gc_up_achv_hidden(&S, GC_UACHV_100K_MONEY) && gc_up_achv_hidden(&S, GC_UACHV_1M_MONEY));
    gc_up_achv_unlock(&S, GC_UACHV_1M_MONEY);
    CHECK(!gc_up_achv_hidden(&S, GC_UACHV_1M_MONEY));   /* unlocked, so shown without its parent */

    /* amounts: >= the amount, the four of the class, once each */
    gc_system_init_defaults(&S);
    CHECK(gc_up_achv_money(&S, 9999) == 0 && gc_up_achv_money(&S, 10000) == 1 && gc_up_achv_unlocked(&S, GC_UACHV_10K_MONEY) && !gc_up_achv_unlocked(&S, GC_UACHV_100K_MONEY));
    CHECK(gc_up_achv_money(&S, 10000) == 0);
    CHECK(gc_up_achv_money(&S, 10000000) == 3 && gc_up_achv_unlocked(&S, GC_UACHV_10M_MONEY) && gc_up_achv_money(&S, 5) == 0);
    CHECK(gc_up_achv_damage(&S, 249) == 0 && gc_up_achv_damage(&S, 250) == 1 && gc_up_achv_unlocked(&S, GC_UACHV_250_DMG) && !gc_up_achv_unlocked(&S, GC_UACHV_1000_DMG));
    CHECK(gc_up_achv_damage(&S, 99999) == 3 && gc_up_achv_unlocked(&S, GC_UACHV_10000_DMG));
    CHECK(gc_up_achv_heal(&S, 249) == 0 && gc_up_achv_heal(&S, 250) == 1 && gc_up_achv_heal(&S, 2500) == 2 && gc_up_achv_unlocked(&S, GC_UACHV_2500_HEAL) && !gc_up_achv_unlocked(&S, GC_UACHV_10000_HEAL));
    CHECK(gc_up_achv_level(&S, 99) == 0 && gc_up_achv_level(&S, 100) == 1 && gc_up_achv_level(&S, 250) == 1 && gc_up_achv_level(&S, 1000) == 1 && gc_up_achv_unlocked(&S, GC_UACHV_LV_1000));
    CHECK(gc_up_achv_money(NULL, 1e9) == 0 && gc_up_achv_damage(NULL, 1000) == 0);
    /* a different class's amount never unlocks another class's achievement */
    gc_system_init_defaults(&S);
    gc_up_achv_damage(&S, 1000000);
    for (int i = 0; i < GC_UACHV_COUNT; i++) CHECK(gc_up_achv_unlocked(&S, i) == (gc_up_achv_defs[i].kind == GC_UKIND_DAMAGE));

    /* the Mini Black Hole: that item and no other */
    gc_system_init_defaults(&S);
    CHECK(gc_up_achv_modifier(&S, "SOUL_DEW") == 0 && gc_up_achv_modifier(&S, "MINI_BLACK_HOLE") == 1 && gc_up_achv_unlocked(&S, GC_UACHV_MINI_BLACK_HOLE) && gc_up_achv_modifier(&S, "MINI_BLACK_HOLE") == 0);

    /* Challenge wins: each challenge alone, then the blocks (achv.ts: inverse/flip, passives on all, moveset randomizer) */
    {
        uint8_t v[GC_UACHV_CHALLENGES], met[GC_UACHV_COUNT];
        gc_system_init_defaults(&S);
        memset(v, 0, sizeof v);
        CHECK(gc_up_achv_challenge_win(&S, v, met) == 0 && flags_set() == 0);   /* a Challenge run with nothing on wins nothing */
        v[CHALLENGES_SINGLE_GENERATION] = 3;
        CHECK(gc_up_achv_challenge_win(&S, v, met) == 1 && met[GC_UACHV_MONO_GEN_THREE_VICTORY] && gc_up_achv_unlocked(&S, GC_UACHV_MONO_GEN_THREE_VICTORY));
        v[CHALLENGES_SINGLE_TYPE] = 18;
        CHECK(gc_up_achv_challenge_win(&S, v, met) == 1 && met[GC_UACHV_MONO_FAIRY] && met[GC_UACHV_MONO_GEN_THREE_VICTORY]);   /* the first stays met, is no longer new */
        for (int t = 1; t <= 18; t++) {
            memset(v, 0, sizeof v);
            gc_system_init_defaults(&S);
            v[CHALLENGES_SINGLE_TYPE] = (uint8_t)t;
            CHECK(gc_up_achv_challenge_win(&S, v, met) == 1 && met[GC_UACHV_MONO_NORMAL + t - 1] && gc_up_achv_defs[GC_UACHV_MONO_NORMAL + t - 1].amount == (unsigned)t - 1);
        }
        /* inverse blocks a mono type; the Inverse Battle's own achievement stays */
        memset(v, 0, sizeof v);
        gc_system_init_defaults(&S);
        v[CHALLENGES_SINGLE_TYPE] = 9;
        v[CHALLENGES_INVERSE_BATTLE] = 1;
        CHECK(gc_up_achv_challenge_win(&S, v, met) == 1 && met[GC_UACHV_INVERSE_BATTLE] && !met[GC_UACHV_MONO_STEEL]);
        /* flip + inverse: both, and the secret one */
        v[CHALLENGES_FLIP_STAT] = 1;
        CHECK(gc_up_achv_challenge_win(&S, v, met) == 2 && met[GC_UACHV_FLIP_STATS] && met[GC_UACHV_FLIP_INVERSE] && met[GC_UACHV_INVERSE_BATTLE]);
        /* the moveset randomizer blocks them all but the Nuzlocke (which asks for no randomizer block) */
        v[CHALLENGES_MOVESET_RANDOMIZER] = 1;
        CHECK(gc_up_achv_challenge_win(&S, v, met) == 0 && !met[GC_UACHV_FLIP_STATS] && !met[GC_UACHV_INVERSE_BATTLE] && !met[GC_UACHV_FLIP_INVERSE]);
        /* Nuzlocke: Fresh Start + Limited Catch + Hardcore; Fresh Start alone is its own achievement, not blocked by the Nuzlocke trio */
        memset(v, 0, sizeof v);
        gc_system_init_defaults(&S);
        v[CHALLENGES_FRESH_START] = 1;
        CHECK(gc_up_achv_challenge_win(&S, v, met) == 1 && met[GC_UACHV_FRESH_START] && !met[GC_UACHV_NUZLOCKE]);
        v[CHALLENGES_LIMITED_CATCH] = 1;
        v[CHALLENGES_HARDCORE] = 1;
        CHECK(gc_up_achv_challenge_win(&S, v, met) == 1 && met[GC_UACHV_FRESH_START] && met[GC_UACHV_NUZLOCKE]);
        v[CHALLENGES_MOVESET_RANDOMIZER] = 2;
        CHECK(gc_up_achv_challenge_win(&S, v, met) == 0 && !met[GC_UACHV_FRESH_START] && met[GC_UACHV_NUZLOCKE]);   /* Nuzlocke ignores the randomizer */
        /* Fresh Start's value 2 (not 1) is not the achievement */
        memset(v, 0, sizeof v);
        v[CHALLENGES_FRESH_START] = 2;
        CHECK(gc_up_achv_challenge_win(NULL, v, met) == 0 && !met[GC_UACHV_FRESH_START]);
        /* passives: any value; blocked by inverse/flip and by the randomizer; value 2 also blocks the mono ones */
        memset(v, 0, sizeof v);
        gc_system_init_defaults(&S);
        v[CHALLENGES_PASSIVES] = 1;
        v[CHALLENGES_SINGLE_GENERATION] = 1;
        CHECK(gc_up_achv_challenge_win(&S, v, met) == 2 && met[GC_UACHV_PASSIVES_CHALLENGE] && met[GC_UACHV_MONO_GEN_ONE_VICTORY]);
        v[CHALLENGES_PASSIVES] = 2;
        CHECK(gc_up_achv_challenge_win(&S, v, met) == 0 && met[GC_UACHV_PASSIVES_CHALLENGE] && !met[GC_UACHV_MONO_GEN_ONE_VICTORY]);
        v[CHALLENGES_FLIP_STAT] = 1;
        CHECK(gc_up_achv_challenge_win(&S, v, met) == 1 && !met[GC_UACHV_PASSIVES_CHALLENGE] && met[GC_UACHV_FLIP_STATS]);
        CHECK(gc_up_achv_challenge_win(NULL, NULL, met) == 0);
    }

    printf("up_achv_test: %d checks\n", checks);
    return 0;
}

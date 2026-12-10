/* Upstream's own achievements against upstream at 8555c08: replays tests/up-achv.producer.test.ts's trace (src/system/achv.ts's validate()) through gc_up_achv.
 *   C: every combination of the ten challenges' values (328,320): the ChallengeAchv a won Challenge run finds met == gc_up_achv_challenge_win's `met`, and
 *      exactly those become unlocked in a fresh profile (nothing else does)
 *   A: MoneyAchv / DamageAchv / HealAchv / LevelAchv / RibbonAchv at each amount's neighbours == what gc_up_achv_money/_damage/_heal/_level/_ribbons unlock
 *   T: Achv.getTier() == gc_up_achv_tier
 * Usage: up_achv_diff_test <trace>; exit 0 only with 0 mismatches and every kind of line present in full. */
#include "../src/internal.h"
#include "gc/up_achv.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *f;
static long long integer(void) { long long v; if (fscanf(f, "%lld", &v) != 1) { fputs("malformed input\n", stderr); exit(2); } return v; }
static int bad, shown, cases_c, cases_a, cases_t;
#define SHOWN_MAX 12

static void complain(const char *what, long long line)
{
    bad++;
    if (shown < SHOWN_MAX) { shown++; fprintf(stderr, "line %lld: %s\n", line, what); }
}

int main(int argc, char **argv)
{
    if (argc < 2 || !(f = fopen(argv[1], "r"))) { fputs("usage: up_achv_diff_test <trace>\n", stderr); return 2; }
    char tag[4];
    static gc_system sys;
    /* the producer's challenge order -> CHALLENGES_*: gen, type, fresh start, inverse, flip, limited catch, limited support, hardcore, passives, randomizer */
    static const int cid[10] = {CHALLENGES_SINGLE_GENERATION, CHALLENGES_SINGLE_TYPE, CHALLENGES_FRESH_START, CHALLENGES_INVERSE_BATTLE, CHALLENGES_FLIP_STAT,
                                CHALLENGES_LIMITED_CATCH, CHALLENGES_LIMITED_SUPPORT, CHALLENGES_HARDCORE, CHALLENGES_PASSIVES, CHALLENGES_MOVESET_RANDOMIZER};
    long long line = 0;
    while (fscanf(f, "%3s", tag) == 1) {
        line++;
        if (!strcmp(tag, "V")) { if (integer() != 1) { fputs("wrong trace version\n", stderr); return 2; } continue; }
        if (!strcmp(tag, "C")) {
            uint8_t v[GC_UACHV_CHALLENGES] = {0}, met[GC_UACHV_COUNT];
            for (int i = 0; i < 10; i++) v[cid[i]] = (uint8_t)integer();
            const int n = (int)integer();
            uint8_t want[GC_UACHV_COUNT] = {0};
            for (int i = 0; i < n; i++) { const long long k = integer(); if (k < 0 || k >= GC_UACHV_COUNT) { fputs("bad index\n", stderr); return 2; } want[k] = 1; }
            gc_system_init_defaults(&sys);
            const int fresh = gc_up_achv_challenge_win(&sys, v, met);
            bool same = true;
            int expected_new = 0;
            for (int i = 0; i < GC_UACHV_COUNT; i++) {
                if (met[i] != want[i]) same = false;
                if (gc_up_achv_unlocked(&sys, i) != (bool)want[i]) same = false;
                expected_new += want[i];
            }
            if (!same || fresh != expected_new) complain("challenge win's achievements differ", line);
            cases_c++;
            continue;
        }
        if (!strcmp(tag, "A")) {
            char kind[4];
            if (fscanf(f, "%3s", kind) != 1) return 2;
            const long long value = integer();
            const int n = (int)integer();
            uint8_t want[GC_UACHV_COUNT] = {0};
            for (int i = 0; i < n; i++) want[integer()] = 1;
            gc_system_init_defaults(&sys);
            switch (kind[0]) {
            case 'M': gc_up_achv_money(&sys, (double)value); break;
            case 'D': gc_up_achv_damage(&sys, (int32_t)(value > INT32_MAX ? INT32_MAX : value)); break;
            case 'H': gc_up_achv_heal(&sys, (int32_t)(value > INT32_MAX ? INT32_MAX : value)); break;
            case 'L': gc_up_achv_level(&sys, (int)value); break;
            case 'R': gc_up_achv_ribbons(&sys, (uint32_t)value); break;
            default: fputs("bad kind\n", stderr); return 2;
            }
            const int want_kind = kind[0] == 'M' ? GC_UKIND_MONEY : kind[0] == 'D' ? GC_UKIND_DAMAGE : kind[0] == 'H' ? GC_UKIND_HEAL : kind[0] == 'L' ? GC_UKIND_LEVEL : GC_UKIND_RIBBON;
            bool same = true;
            for (int i = 0; i < GC_UACHV_COUNT; i++) {
                /* the class's members are unlocked as upstream says; no other achievement is touched */
                const bool member = gc_up_achv_defs[i].kind == want_kind;
                if (gc_up_achv_unlocked(&sys, i) != (member && want[i])) same = false;
                if (!member && want[i]) same = false;
            }
            if (!same) complain("amount achievements differ", line);
            cases_a++;
            continue;
        }
        if (!strcmp(tag, "T")) {
            const long long i = integer(), tier = integer();
            if (i < 0 || i >= GC_UACHV_COUNT || gc_up_achv_tier((int)i) != tier) complain("tier differs", line);
            cases_t++;
            continue;
        }
        fprintf(stderr, "unknown record %s\n", tag);
        return 2;
    }
    printf("up_achv_diff_test: %d challenge cases, %d amount cases, %d tiers, %d mismatches\n", cases_c, cases_a, cases_t, bad);
    if (cases_c != 328320 || cases_a < 30 || cases_t != GC_UACHV_COUNT) { fputs("trace incomplete\n", stderr); return 1; }
    return bad ? 1 : 0;
}

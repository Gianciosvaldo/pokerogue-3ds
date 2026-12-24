/* gc_dex_level_moves (the Pokedex species page's level moves): the same rows as gc_level_moves for a level-100 Pokemon of that species and form with the
 * evolution, prevolution and relearner moves, and never the Moveset Randomizer's, which it leaves as it was. The port of getLevelMoves itself is compared
 * with upstream elsewhere (the reward screen's learnsets). */
#include <stdio.h>
#include <string.h>

#include "../src/internal.h"

#define CAP 768

static int failed;
#define CHECK(c, ...) do { if (!(c)) { failed++; if (failed < 20) { printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)

static bool same(const gc_learn_row *a, const gc_learn_row *b, int n)
{
    for (int i = 0; i < n; i++)
        if (a[i].level != b[i].level || a[i].move != b[i].move || a[i].source != b[i].source) return false;
    return true;
}

int main(void)
{
    static gc_learn_row plain[CAP], got[CAP], rnd[CAP];
    static gc_mon m;
    pr_seedstr seed;
    memset(&seed, 0, sizeof seed);
    seed.len = 3;
    seed.u[0] = 'a', seed.u[1] = 'b', seed.u[2] = 'c';
    int lists = 0, rows = 0, longest = 0, moved = 0;
    for (int s = 0; s < PR_SPECIES_COUNT; s++) {
        const pr_species *sp = &pr_species_table[s];
        for (int form = 0; form < (sp->nforms > 0 ? sp->nforms : 1); form++) {
            memset(&m, 0, sizeof m);
            m.b.species = sp->id;
            m.b.form = form;
            m.b.level = 100;
            gc_moveset_randomizer_set(0, NULL);
            const int n = gc_level_moves(&m, 1, true, true, true, plain, CAP);
            const int k = gc_dex_level_moves(sp->id, form, got, CAP);
            CHECK(n >= 0 && n == k && same(plain, got, n), "species %d form %d: %d rows, %d", sp->id, form, n, k);
            if (n <= 0) continue;
            lists++, rows += n;
            if (n > longest) longest = n;
            CHECK(gc_dex_level_moves(sp->id, form, got, n - 1) == -1, "species %d form %d: a short buffer", sp->id, form);
            CHECK(gc_dex_level_moves(sp->id, form, got, n) == n, "species %d form %d: an exact buffer", sp->id, form);
            if (s % 7) continue;
            gc_moveset_randomizer_set(1, &seed);
            const int r = gc_level_moves(&m, 1, true, true, true, rnd, CAP);
            moved += r != n || !same(plain, rnd, n);
            const int k2 = gc_dex_level_moves(sp->id, form, got, CAP);
            CHECK(n == k2 && same(plain, got, n), "species %d form %d: the randomizer reached the dex list", sp->id, form);
            CHECK(gc_moveset_randomizer_value() == 1, "species %d form %d: the randomizer was left off", sp->id, form);
            const int r2 = gc_level_moves(&m, 1, true, true, true, got, CAP);
            CHECK(r == r2 && same(rnd, got, r), "species %d form %d: the randomizer's rolls changed", sp->id, form);
        }
    }
    CHECK(lists > 1000 && moved > 100, "nothing compared: %d lists, %d randomized", lists, moved);
    printf("dex_level_moves_test: %d lists, %d rows, longest %d, %d randomized lists, %d failed\n", lists, rows, longest, moved, failed);
    return failed != 0;
}

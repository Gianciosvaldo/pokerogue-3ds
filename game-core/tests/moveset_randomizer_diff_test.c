#define _POSIX_C_SOURCE 200809L
/* The Moveset Randomizer's learnsets and starters against upstream at 8555c08: replays tests/moveset-randomizer.producer.test.ts's trace through
 * game-core:
 *  - validMoveIds (K) is gc_moveset_randomizer_moves;
 *  - Species.getLevelMoves(form) (Q) is gc_species_level_moves on the run seed: every [level, move] row, in order;
 *  - the party gc_starters_build_party makes from the same starters on the same Phaser RNG state matches upstream's after STARTER_MODIFY (the
 *    randomizer's moves and STAB fallback; Fresh Start's rules when it is on too): species, form, level, stats, IVs, the four moves, and the RNG
 *    state afterwards;
 *  - Pokemon.getLevelMoves (G) of each member at a random level is gc_level_moves in the same four situations (level, move and source).
 * Usage: moveset_randomizer_diff_test <trace> */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run;
static gc_system sys;
static long checks, failures, cases, rows_checked, members, lists, attackless, changed;
static int value_v, fresh_v;

#define FAIL(...) do { if (failures < 40) { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } failures++; } while (0)
#define CHECK(c, ...) do { checks++; if (!(c)) FAIL(__VA_ARGS__); } while (0)

static char *tok(char **save)
{
    char *t = strtok_r(NULL, " \n", save);
    if (!t) { fprintf(stderr, "short line\n"); exit(2); }
    return t;
}
static double num(char **save) { return strtod(tok(save), NULL); }
static long inum(char **save) { return strtol(tok(save), NULL, 10); }
static pr_rng read_rng(char **save)
{
    pr_rng r = {0};
    r.c = num(save); r.s0 = num(save); r.s1 = num(save); r.s2 = num(save);
    return r;
}
static bool same_rng(const pr_rng *a, const pr_rng *b) { return a->c == b->c && a->s0 == b->s0 && a->s1 == b->s1 && a->s2 == b->s2; }

/* "lvl:move" or "lvl:move:source" pairs the rest of the line holds, compared with `got` */
static void compare_rows(const char *what, const char *where, char **save, long n, const gc_learn_row *got, int got_n, bool source)
{
    CHECK(n == got_n, "%s %s: %d rows, upstream %ld", where, what, got_n, n);
    for (long i = 0; i < n; i++) {
        char *t = tok(save);
        long l, m, s = 0;
        if (source) sscanf(t, "%ld:%ld:%ld", &l, &m, &s); else sscanf(t, "%ld:%ld", &l, &m);
        if (i >= got_n) continue;
        CHECK(l == got[i].level && m == got[i].move && (!source || s == got[i].source), "%s %s row %ld: %d:%d:%d, upstream %ld:%ld:%ld", where, what, i,
              got[i].level, got[i].move, got[i].source, l, m, s);
        rows_checked++;
    }
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: %s trace\n", argv[0]); return 2; }
    FILE *f = fopen(argv[1], "r");
    if (!f) { perror(argv[1]); return 2; }
    char *line = NULL;
    size_t cap = 0;
    long n_cases = 0;
    bool saw_end = false;
    static gc_starter team[6];
    int n = 0, got_s = 0, got_m = 0;
    pr_rng before = {0}, after = {0};
    static char exp[6][500];
    char where[96] = "";
    bool have_run = false;
    while (getline(&line, &cap, f) >= 0) {
        char *save = NULL;
        char *kind = strtok_r(line, " \n", &save);
        if (!kind) continue;
        if (!strcmp(kind, "V")) { inum(&save); inum(&save); n_cases = inum(&save); }
        else if (!strcmp(kind, "K")) {
            const long want_n = inum(&save);
            int count;
            const uint16_t *ids = gc_moveset_randomizer_moves(&count);
            CHECK(want_n == count, "validMoveIds has %d moves, upstream %ld", count, want_n);
            for (long i = 0; i < want_n; i++) {
                const long id = inum(&save);
                CHECK(i < count && ids[i] == id, "validMoveIds[%ld] is %d, upstream %ld", i, i < count ? ids[i] : -1, id);
            }
        } else if (!strcmp(kind, "C")) {
            const long idx = inum(&save);
            const char *seed = tok(&save);
            value_v = (int)inum(&save);
            fresh_v = (int)inum(&save);
            memset(&run, 0, sizeof run);
            gc_system_init_defaults(&sys);
            gc_run_new(&run, GAME_MODES_CHALLENGE, seed, 7);
            run.sys = &sys;
            /* the randomizer is not played until part 4c-2: its rules are read from the values set directly */
            memset(&run.challenges, 0, sizeof run.challenges);
            run.challenges.value[CHALLENGES_MOVESET_RANDOMIZER] = (uint8_t)value_v;
            run.challenges.value[CHALLENGES_FRESH_START] = (uint8_t)fresh_v;
            gc_challenge_sync(&run);
            have_run = true;
            cases++;
            snprintf(where, sizeof where, "case %ld (value %d, Fresh Start %d)", idx, value_v, fresh_v);
        } else if (!strcmp(kind, "Q")) {
            const int species = (int)inum(&save), form = (int)inum(&save);
            const long want_n = inum(&save);
            static gc_learn_row rows[768];
            const int got = gc_species_level_moves(species, form, rows, 768);
            char what[48];
            snprintf(what, sizeof what, "species %d form %d", species, form);
            compare_rows(what, where, &save, want_n, rows, got < 0 ? 0 : got, false);
            lists++;
        } else if (!strcmp(kind, "B")) {
            n = (int)inum(&save);
            before = read_rng(&save);
            tok(&save);
            after = read_rng(&save);
            memset(team, 0, sizeof team);
            got_s = got_m = 0;
        } else if (!strcmp(kind, "D")) {
            const int root = (int)inum(&save);
            sys.starters[root].egg_moves = (uint8_t)inum(&save);
        } else if (!strcmp(kind, "S")) {
            gc_starter *s = &team[got_s++];
            s->species = (uint16_t)inum(&save);
            s->form = (uint8_t)inum(&save);
            s->shiny = inum(&save) != 0;
            s->variant = (uint8_t)inum(&save);
            s->female = inum(&save) != 0;
            s->ability_index = (uint8_t)inum(&save);
            s->nature = (uint8_t)inum(&save);
            s->passive = inum(&save) != 0;
            s->tera_type = (int8_t)inum(&save);
            for (int i = 0; i < 6; i++) s->ivs[i] = (uint8_t)inum(&save);
            for (int i = 0; i < 4; i++) s->moves[i] = (uint16_t)inum(&save);
        } else if (!strcmp(kind, "M")) {
            snprintf(exp[got_m], sizeof exp[0], "%s", save);
            if (got_m == 0) {
                /* the whole party is made when its first line is read: the S lines are all before the M ones */
            }
            got_m++;
            if (got_m == n) {
                run.run.rng = before;
                gc_starters_build_party(&run, team, n);
                CHECK(run.n_party == n, "%s: %d members, expected %d", where, run.n_party, n);
                CHECK(same_rng(&run.run.rng, &after), "%s: the RNG after the party differs from upstream's", where);
                for (int k = 0; k < n && k < run.n_party; k++) {
                    const gc_mon *m = &run.party[run.party_order[k]];
                    const pr_pokemon *p = &m->b;
                    char copy[500];
                    snprintf(copy, sizeof copy, "%s", exp[k]);
                    char *es = NULL;
                    const long id = strtol(strtok_r(copy, " \n", &es), NULL, 10), species = inum(&es), form = inum(&es), level = inum(&es);
                    inum(&es); inum(&es); inum(&es); inum(&es); inum(&es); inum(&es); inum(&es);   /* nature, ability index, ability, passive, gender, luck, tera */
                    const long hp = inum(&es);
                    members++;
                    CHECK((uint32_t)id == p->id && species == p->species && form == p->form && level == p->level, "%s member %d: %u/%d/%d/%d, upstream %ld/%ld/%ld/%ld", where, k,
                          p->id, p->species, p->form, p->level, id, species, form, level);
                    CHECK(hp == p->hp, "%s member %d (%ld): hp %d, upstream %ld", where, k, species, p->hp, hp);
                    for (int s = 0; s < 6; s++) { const long w = inum(&es); CHECK(w == p->stats[s], "%s member %d (%ld): stat %d is %d, upstream %ld", where, k, species, s, p->stats[s], w); }
                    for (int s = 0; s < 6; s++) { const long w = inum(&es); CHECK(w == p->ivs[s], "%s member %d (%ld): iv %d is %d, upstream %ld", where, k, species, s, p->ivs[s], w); }
                    for (int s = 0; s < 4; s++) {
                        const long w = inum(&es), got = s < p->n_moves ? p->moves[s] : 0;
                        CHECK(w == got, "%s member %d (%ld, level moves %s): move %d is %ld, upstream %ld", where, k, species, "randomized", s, got, w);
                    }
                    bool attack = false;
                    for (int s = 0; s < p->n_moves; s++) attack |= pr_move_is_attack(p->moves[s]);
                    if (value_v && !fresh_v && !attack) attackless++;
                    if (value_v && !fresh_v && p->n_moves == 4 && p->moves[0] != 0) changed++;
                }
            }
        } else if (!strcmp(kind, "G")) {
            const int k = (int)inum(&save), combo = (int)inum(&save), level = (int)inum(&save);
            const long want_n = inum(&save);
            gc_mon m = run.party[run.party_order[k]];
            m.b.level = level;
            static gc_learn_row rows[512];
            int got;
            switch (combo) {
            case 0: got = gc_level_moves(&m, 1, false, false, false, rows, 512); break;
            case 1: got = gc_level_moves(&m, level, false, false, false, rows, 512); break;
            case 2: got = gc_level_moves(&m, 1, true, true, true, rows, 512); break;
            default: got = gc_level_moves(&m, level, true, false, true, rows, 512); break;
            }
            char what[64];
            snprintf(what, sizeof what, "member %d (%d) list %d level %d", k, m.b.species, combo, level);
            compare_rows(what, where, &save, want_n, rows, got < 0 ? 0 : got, true);
            lists++;
        } else if (!strcmp(kind, "Z")) saw_end = true;
    }
    free(line);
    fclose(f);
    (void)have_run;
    if (!saw_end || cases != n_cases) { fprintf(stderr, "incomplete trace: %ld of %ld cases, end marker %d\n", cases, n_cases, saw_end); return 2; }
    printf("MOVESET-RANDOMIZER cases=%ld lists=%ld rows=%ld members=%ld attackless=%ld checks=%ld\n", cases, lists, rows_checked, members, attackless, checks);
    printf("TOTAL mismatches=%ld\n", failures);
    return failures ? 1 : 0;
}

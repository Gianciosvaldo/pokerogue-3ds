#define _POSIX_C_SOURCE 200809L
/* C half of run-core's trainer party species test: replays the cases written by
 * trainerspecies.producer.test.ts and compares genNewPartyMemberSpecies and the RNG state it leaves. */
#include "pr/run.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int pass, fail, uncovered;

/* What an L line says: the filter's moves and which species learn one of them by level in this run (the real randomized getLevelMoves()). The callback
 * answers from it, and counts a question about other moves than the recorded ones (the dump's moves and the producer's would disagree). */
#define MAX_L_MOVES 8
static struct {
    int n_moves;
    uint16_t moves[MAX_L_MOVES];
    uint8_t has[16384];
} lm;
static int lm_calls, lm_wrong, bare_refused, bare_fail;
static bool level_moves_have(void *user, int species, const uint16_t *moves, int n)
{
    (void)user;
    lm_calls++;
    if (n != lm.n_moves || memcmp(moves, lm.moves, (size_t)n * sizeof moves[0])) { lm_wrong++; return false; }
    return species >= 0 && species < (int)sizeof lm.has && lm.has[species];
}
static char *tok(char **save)
{
    char *t = strtok_r(NULL, " \n", save);
    if (!t) { fprintf(stderr, "short line\n"); exit(2); }
    return t;
}
static double num(char **save) { return strtod(tok(save), NULL); }
static void read_state(char **save, pr_rng *r)
{
    memset(r, 0, sizeof *r);
    r->c = num(save); r->s0 = num(save); r->s1 = num(save); r->s2 = num(save);
}

int main(int argc, char **argv)
{
    FILE *f = fopen(argc > 1 ? argv[1] : "trainerspecies-cases.txt", "r");
    if (!f) { perror("cases"); return 2; }
    static char line[4096];
    int line_no = 0, cases = 0, pools = 0, threw = 0, randomized = 0, move_cases = 0;
    int pend_rv = 0, pend_type = -1;   /* the R / L line before a T line */
    bool pend_l = false;
    while (fgets(line, sizeof line, f)) {
        line_no++;
        char *save;
        char *t = strtok_r(line, " \n", &save);
        if (!t || t[0] == '#') continue;
        if (!strcmp(t, "X")) { threw++; continue; }
        if (!strcmp(t, "R")) { pend_rv = (int)num(&save); pend_l = false; continue; }
        if (!strcmp(t, "L")) {
            pend_rv = (int)num(&save);
            pend_type = (int)num(&save);
            lm.n_moves = (int)num(&save);
            if (lm.n_moves < 1 || lm.n_moves > MAX_L_MOVES) { fprintf(stderr, "line %d: %d moves\n", line_no, lm.n_moves); return 2; }
            for (int i = 0; i < lm.n_moves; i++) lm.moves[i] = (uint16_t)num(&save);
            memset(lm.has, 0, sizeof lm.has);
            int nids = (int)num(&save);
            for (int i = 0; i < nids; i++) {
                int id = (int)num(&save);
                if (id < 0 || id >= (int)sizeof lm.has) { fprintf(stderr, "line %d: species %d\n", line_no, id); return 2; }
                lm.has[id] = 1;
            }
            pend_l = true;
            continue;
        }
        if (strcmp(t, "T")) continue;
        cases++;
        pr_run run;
        pr_party_species_ctx ctx;
        memset(&run, 0, sizeof run);
        memset(&ctx, 0, sizeof ctx);
        run.mode = (int)num(&save);
        ctx.trainer_type = (int)num(&save);
        if (pend_rv) {
            run.challenge_moveset_randomizer = (uint8_t)pend_rv;
            randomized++;
            if (pend_l) {
                if (pend_type != ctx.trainer_type) { fprintf(stderr, "line %d: L line for trainer %d, T line for %d\n", line_no, pend_type, ctx.trainer_type); return 2; }
                ctx.level_moves_have = level_moves_have;
                move_cases++;
            }
        }
        pend_rv = 0; pend_l = false; pend_type = -1;
        ctx.level = (int)num(&save);
        ctx.wave = (int)num(&save);
        ctx.evo_kind = (int)num(&save);
        ctx.balanced = num(&save) != 0;
        ctx.classic_wave20_trainer = num(&save) != 0;
        ctx.n_represented = (int)num(&save);
        for (int i = 0; i < ctx.n_represented; i++) ctx.represented[i] = (uint16_t)num(&save);
        ctx.n_party_types = (int)num(&save);
        for (int i = 0; i < ctx.n_party_types; i++) ctx.party_types[i] = (int8_t)num(&save);
        pools += num(&save) != 0;
        read_state(&save, &run.rng);
        int up = (int)num(&save);
        pr_rng after;
        read_state(&save, &after);
        static pr_run run0;
        run0 = run;   /* for the same case without the callback */
        const int calls0 = lm_calls;
        /* the battle's trainer, whose specialty type determineEnemySpecies reads */
        pr_run_set_trainer_specialty(ctx.trainer_type >= 0 && ctx.trainer_type < pr_trainer_specialty_count ? pr_trainer_specialty[ctx.trainer_type] : -1);
        int mine = pr_run_gen_new_party_member_species(&run, &ctx);
        if (ctx.level_moves_have && lm_calls > calls0) {
            /* the filter was evaluated: with no callback to read the randomized level moves the species is not drawn from the generated rows, it is refused */
            pr_party_species_ctx bare = ctx;
            bare.level_moves_have = NULL;
            const int refused = pr_run_gen_new_party_member_species(&run0, &bare);
            if (refused != -1 || !(run0.unported & PR_RUN_UNPORTED_TRAINER)) { if (++bare_fail <= 10) printf("MISMATCH line %d: no callback, species %d, not refused\n", line_no, refused); }
            else bare_refused++;
        }
        pr_run_set_trainer_specialty(-1);
        if (run.unported) { uncovered++; continue; }
        bool ok = mine == up && run.rng.c == after.c && run.rng.s0 == after.s0 && run.rng.s1 == after.s1
                  && run.rng.s2 == after.s2;
        if (ok) pass++;
        else if (++fail <= 10) printf("MISMATCH line %d: species %d, upstream %d\n", line_no, mine, up);
    }
    printf("cases %d (%d from species pools; %d Moveset Randomizer, %d of them with a level-move filter; upstream threw: %d)\n", cases, pools, randomized,
           move_cases, threw);
    printf("  level-move questions %d, asked about other moves than the filter's %d; the same cases with no callback: refused %d, not refused %d\n", lm_calls, lm_wrong,
           bare_refused, bare_fail);
    printf("  %-36s pass %6d  fail %d  not covered %d\n", "genNewPartyMemberSpecies (+ RNG)", pass, fail, uncovered);
    return fail || lm_wrong || bare_fail ? 1 : 0;
}

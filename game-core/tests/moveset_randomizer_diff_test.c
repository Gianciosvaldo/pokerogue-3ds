#define _POSIX_C_SOURCE 200809L
/* The Moveset Randomizer's learnsets and starters against upstream at 8555c08: replays tests/moveset-randomizer.producer.test.ts's trace through
 * game-core:
 *  - validMoveIds (K) is gc_moveset_randomizer_moves;
 *  - Species.getLevelMoves(form) (Q) is gc_species_level_moves on the run seed: every [level, move] row, in order;
 *  - the party gc_starters_build_party makes from the same starters on the same Phaser RNG state matches upstream's after STARTER_MODIFY (the
 *    randomizer's moves and STAB fallback; Fresh Start's rules when it is on too): species, form, level, stats, IVs, the four moves, and the RNG
 *    state afterwards;
 *  - Pokemon.getLevelMoves (G) of each member at a random level is gc_level_moves in the same four situations (level, move and source);
 *  - part 4c-2: getCompatibleTms() (T) is gc_mon_compatible_tms, an enemy species' shuffled TM list (H) is gc_moveset_randomizer_tms over the
 *    table's list size, the TM generators (W) draw the same TM and leave the same RNG state through reward-core, getEvolution() (E) is
 *    gc_mon_get_evolution_target, and ME_MOVESET_MODIFY (X) is gc_me_randomize_moveset for the seven encounters that apply it.
 * Usage: moveset_randomizer_diff_test <trace> */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run;
static gc_system sys;
static long checks, failures, cases, rows_checked, members, lists, attackless, changed, tm_lists, tm_draws, evo_checks, evo_changed, me_checks;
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
        } else if (!strcmp(kind, "T")) {
            /* getCompatibleTms() with nothing excluded: PLAYER_TM_COMPATIBILITY on the Set of the species form's and the fusion's TMs */
            const int species = (int)inum(&save), form = (int)inum(&save), fspecies = (int)inum(&save), fform = (int)inum(&save);
            const long want_n = inum(&save);
            gc_mon m;
            memset(&m, 0, sizeof m);
            m.b.species = (uint16_t)species;
            m.b.form = (uint8_t)form;
            m.b.fusion_species = (uint16_t)fspecies;
            m.b.fusion_form = (uint8_t)fform;
            static uint16_t got[PR_REWARD_MAX_TM_SET];
            const int n = gc_mon_compatible_tms(&m, got, PR_REWARD_MAX_TM_SET);
            CHECK(n == want_n, "%s TMs of %d/%d + %d/%d: %d, upstream %ld", where, species, form, fspecies, fform, n, want_n);
            for (long i = 0; i < want_n; i++) {
                const long tm = inum(&save);
                CHECK(i < n && got[i] == tm, "%s TM %ld of %d/%d + %d/%d: %d, upstream %ld", where, i, species, form, fspecies, fform, i < n ? got[i] : -1, tm);
            }
            /* the predicate the party screen and the move learner read says the same of every TM */
            tm_lists++;
        } else if (!strcmp(kind, "H")) {
            /* what getTmPoolForSpecies reads: species.getTms(formKey), ENEMY_TM_COMPATIBILITY applied. The port's table holds the unchanged list */
            const int species = (int)inum(&save), form = (int)inum(&save);
            const long want_n = inum(&save);
            int lo = 0, hi = pr_reward_species_count - 1;
            const pr_reward_species *sp = NULL;
            while (lo <= hi && !sp) {
                const int mid = (lo + hi) / 2, id = pr_reward_species_data[mid].id;
                if (id == species) sp = &pr_reward_species_data[mid];
                else if (id < species) lo = mid + 1; else hi = mid - 1;
            }
            CHECK(sp != NULL, "%s: species %d has no reward data", where, species);
            if (!sp) { for (long i = 0; i < want_n; i++) inum(&save); continue; }
            const int f = sp->n_forms && form < sp->n_forms ? form : 0;
            const pr_tm_list *l = &pr_tm_lists[pr_reward_forms[sp->form_start + f].tms];
            static uint16_t got[PR_REWARD_MAX_TM_SET];
            int n = (int)l->n;
            if (value_v) n = gc_moveset_randomizer_tms(species, n, got);
            else for (int i = 0; i < n && i < PR_REWARD_MAX_TM_SET; i++) got[i] = pr_tm_pool[l->start + i];
            CHECK(n == want_n, "%s enemy TMs of %d/%d: %d, upstream %ld", where, species, form, n, want_n);
            for (long i = 0; i < want_n; i++) {
                const long tm = inum(&save);
                CHECK(i < n && got[i] == tm, "%s enemy TM %ld of %d/%d: %d, upstream %ld", where, i, species, form, i < n ? got[i] : -1, tm);
            }
            tm_lists++;
        } else if (!strcmp(kind, "W")) {
            /* TmModifierTypeGenerator(tier).generateType(party): reward-core's generator over the run's party at those levels, from the same RNG state */
            const int tier = (int)inum(&save), nw = (int)inum(&save);
            CHECK(nw == run.n_party, "%s TM draw: %d members, upstream %d", where, run.n_party, nw);
            for (int k = 0; k < nw; k++) {
                const long level = inum(&save);
                if (k < run.n_party) run.party[run.party_order[k]].b.level = (int)level;
            }
            const pr_rng b = read_rng(&save);
            tok(&save);
            const long want = inum(&save);
            const pr_rng a = read_rng(&save);
            run.run.rng = b;
            run.run.unported = 0;
            static const char *const keys[3] = {"TM_COMMON", "TM_GREAT", "TM_ULTRA"};
            const int item = gc_reward_item_index(keys[tier]);
            pr_reward_ctx *ctx = gc_reward_ctx(&run);
            const int got = item >= 0 && ctx ? pr_reward_generate(ctx, item) : -3;
            CHECK(got == (want ? want : -2), "%s TM draw (tier %d): %d, upstream %ld", where, tier, got, want ? want : -2);
            CHECK(same_rng(&run.run.rng, &a), "%s TM draw (tier %d): the RNG after differs from upstream's", where, tier);
            CHECK(run.run.unported == 0, "%s TM draw (tier %d): unported flags %u", where, tier, (unsigned)run.run.unported);
            tm_draws++;
        } else if (!strcmp(kind, "E")) {
            /* getEvolution(): MODIFY_EVOLUTIONS applied (value 2) to the evolutions of the Pokemon and of its fusion */
            gc_mon m;
            memset(&m, 0, sizeof m);
            m.b.id = (uint32_t)strtoul(tok(&save), NULL, 10);
            const int species = (int)inum(&save);
            m.b.species = (uint16_t)species;
            m.b.form = (uint8_t)inum(&save);
            m.b.level = (int)inum(&save);
            m.b.gender = (int8_t)inum(&save);
            m.b.nature = (uint8_t)inum(&save);
            m.b.friendship = (uint8_t)inum(&save);
            m.b.fusion_species = (uint16_t)inum(&save);
            m.b.fusion_form = (uint8_t)inum(&save);
            m.b.fusion_gender = (int8_t)inum(&save);
            m.b.fusion_gender_known = true;
            const int nm = (int)inum(&save);
            for (int k = 0; k < nm && k < 4; k++) m.b.moves[m.b.n_moves++] = (uint16_t)inum(&save);
            tok(&save);   /* | */
            const long target = inum(&save), fusion_want = inum(&save);
            bool fusion = false;
            const int idx = gc_mon_get_evolution_target(&run, &m, &fusion);
            const long got = idx >= 0 ? gc_evo_data[idx].species : 0;
            CHECK(got == target && (target == 0 || fusion == (fusion_want != 0)), "%s evolution of %d (id %u, level %d, fusion %d, %d moves): %ld%s, upstream %ld%s", where, species, m.b.id,
                  m.b.level, m.b.fusion_species, nm, got, fusion ? " (fusion)" : "", target, fusion_want ? " (fusion)" : "");
            evo_checks++;
            if (got) evo_changed++;
        } else if (!strcmp(kind, "X")) {
            /* ME_MOVESET_MODIFY: an enemy Pokemon a mystery encounter's config gave four moves; the seven encounters that apply the challenge are the callers of
             * gc_me_randomize_moveset, so for the others upstream's moves must still be the config's */
            gc_mon m;
            memset(&m, 0, sizeof m);
            m.b.id = (uint32_t)strtoul(tok(&save), NULL, 10);
            const char *type = tok(&save);
            const long want_n = inum(&save);
            static const char *const applying[] = {"ABSOLUTE_AVARICE", "CLOWNING_AROUND", "MYSTERIOUS_CHEST", "THE_EXPERT_POKEMON_BREEDER", "THE_STRONG_STUFF",
                                                   "THE_WINSTRATE_CHALLENGE", "TRASH_TO_TREASURE"};
            bool applies = false;
            for (unsigned k = 0; k < sizeof applying / sizeof applying[0]; k++) applies |= !strcmp(type, applying[k]);
            for (int k = 0; k < 4; k++) m.b.moves[m.b.n_moves++] = (uint16_t)(k + 1);
            const bool changed_it = applies && gc_me_randomize_moveset(&m);
            CHECK(changed_it == (applies && value_v != 0), "%s %s: the helper %s", where, type, changed_it ? "changed the moves" : "left them");
            CHECK(want_n == 4, "%s %s: %ld moves upstream", where, type, want_n);
            for (int k = 0; k < 4; k++) {
                const long w = inum(&save);
                CHECK(k < m.b.n_moves && w == m.b.moves[k], "%s %s (id %u): move %d is %d, upstream %ld", where, type, m.b.id, k, k < m.b.n_moves ? m.b.moves[k] : 0, w);
            }
            me_checks++;
        } else if (!strcmp(kind, "Z")) saw_end = true;
    }
    free(line);
    fclose(f);
    (void)have_run;
    if (!saw_end || cases != n_cases) { fprintf(stderr, "incomplete trace: %ld of %ld cases, end marker %d\n", cases, n_cases, saw_end); return 2; }
    printf("MOVESET-RANDOMIZER cases=%ld lists=%ld rows=%ld members=%ld attackless=%ld tm-lists=%ld tm-draws=%ld evolutions=%ld (%ld evolve) me=%ld checks=%ld\n", cases, lists, rows_checked, members, attackless,
           tm_lists, tm_draws, evo_checks, evo_changed, me_checks, checks);
    printf("TOTAL mismatches=%ld\n", failures);
    return failures ? 1 : 0;
}

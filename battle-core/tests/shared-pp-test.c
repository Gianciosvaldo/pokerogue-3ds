/* Strict replay of tests/shared-pp.producer.test.ts: PokemonMove objects that fill more than one slot (EnemyPokemon.moveset = new Array(4).fill(new PokemonMove(...)),
 * the Moveset Randomizer's wave 200 Eternatus) share ppUsed and ppUp, whichever slot an operation writes through. Each case loads upstream's state (which slots hold the same
 * object, which of a summon moveset's slots are the permanent moves' objects), does one operation with battle-core's own function (usePp, setMove, a slot learning a move, Spite,
 * Grudge, Leppa Berry, the heal phase's PP restore) and compares every slot's state with what the real classes left. */
#include "pr/engine.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

enum { WIDTH = 41, KINDS = 7 };
static FILE *input;
static int lineno;
static char line[8192];
static void bad(void) { fprintf(stderr, "invalid shared PP fixture at line %d\n", lineno); exit(2); }
static void read_vector(const char *key, double *v, int n)
{
    if (!fgets(line, sizeof line, input)) bad();
    lineno++;
    if (strncmp(line, key, strlen(key))) bad();
    char *p = line + strlen(key), *end;
    for (int i = 0; i < n; i++) {
        v[i] = strtod(p, &end);
        if (end == p || !isfinite(v[i])) bad();
        p = end;
    }
    while (isspace((unsigned char)*p)) p++;
    if (*p) bad();
}
static int integer(double v, double low, double high)
{
    if (v < low || v > high || v != floor(v)) bad();
    return (int)v;
}
static void load(pr_pokemon *p, const double *v)
{
    memset(p, 0, sizeof *p);
    p->species = integer(v[0], 1, 65535);
    p->form = integer(v[1], 0, 255);
    if (!pr_pokemon_species(p) || p->form >= pr_pokemon_species(p)->nforms) bad();
    p->transformed = integer(v[2], 0, 1);
    p->summon_moves_active = integer(v[3], 0, 1);
    p->summon_moves_alias_mask = integer(v[4], 0, 15);
    p->pp_shared_mask = integer(v[5], 0, 15);
    p->n_moves = integer(v[6], 0, 4);
    p->transform_species = p->transformed ? SPECIES_ID_MAGIKARP : 0;
    p->hp = integer(v[40], 0, INT_MAX);
    p->stats[STAT_HP] = (int)p->hp;   /* the producer's hp is its max hp */
    p->is_player = true;
    p->id = 1;
    p->on_field = true;
    for (int i = 0; i < 4; i++) {
        p->moves[i] = integer(v[7 + i], 0, PR_MOVE_COUNT - 1);
        p->pp_used[i] = integer(v[11 + i], 0, 255);
        p->pp_up[i] = integer(v[15 + i], 0, 3);
        p->max_pp_override[i] = integer(v[19 + i], -1, 32767);
    }
    p->transform_n_moves = integer(v[23], 0, 4);
    for (int i = 0; i < 4; i++) {
        p->transform_moves[i] = integer(v[24 + i], 0, PR_MOVE_COUNT - 1);
        p->transform_pp_used[i] = integer(v[28 + i], 0, 255);
        p->transform_pp_up[i] = integer(v[32 + i], 0, 3);
        p->transform_max_pp_override[i] = integer(v[36 + i], -1, 32767);
    }
}
/* the shared mask as upstream's state shows it: a slot is shared when another slot holds its object, so one slot left alone no longer is */
static int shared_slots(const pr_pokemon *p)
{
    int n = 0;
    for (int i = 0; i < 4; i++) n += p->pp_shared_mask >> i & 1;
    return n >= 2 ? p->pp_shared_mask : 0;
}
static void snapshot(const pr_pokemon *p, double *v)
{
    v[0] = p->species; v[1] = p->form; v[2] = p->transformed; v[3] = PR_HAS_SUMMON_MOVES(p); v[4] = p->summon_moves_alias_mask; v[5] = shared_slots(p);
    v[6] = p->n_moves; v[23] = PR_N_MOVES(p); v[40] = p->hp;
    for (int i = 0; i < 4; i++) {
        v[7 + i] = i < p->n_moves ? p->moves[i] : 0;
        v[11 + i] = i < p->n_moves ? p->pp_used[i] : 0;
        v[15 + i] = i < p->n_moves ? p->pp_up[i] : 0;
        v[19 + i] = i < p->n_moves ? p->max_pp_override[i] : -1;
        v[24 + i] = i < PR_N_MOVES(p) ? PR_MOVES(p)[i] : 0;
        v[28 + i] = i < PR_N_MOVES(p) ? PR_PP_USED(p)[i] : 0;
        v[32 + i] = i < PR_N_MOVES(p) ? PR_PP_UP(p)[i] : 0;
        v[36 + i] = i < PR_N_MOVES(p) ? PR_MAX_PP(p)[i] : -1;
    }
}
static bool check(const pr_pokemon *p, const char *key, int c, int kind)
{
    double want[WIDTH], got[WIDTH];
    read_vector(key, want, WIDTH);
    snapshot(p, got);
    bool ok = true;
    for (int i = 0; i < WIDTH; i++)
        if (want[i] != got[i]) {
            if (c < 200) fprintf(stderr, "case%d kind%d %sfield%d C:%g JS:%g\n", c, kind, key, i, got[i], want[i]);
            ok = false;
        }
    return ok;
}
static int ppmax(int move, int up, int override)
{
    int step = pr_moves[move].pp / 5;
    if (step < 1) step = 1;
    return override > 0 ? override : pr_moves[move].pp + up * step;
}
int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    input = fopen(argv[1], "r");
    if (!input) return 2;
    pr_closures_init();
    double h[3];
    read_vector("SHARED ", h, 3);
    if (h[0] != 1) bad();
    const int n = integer(h[1], 280, 1000000);
    int fails = 0, ran[KINDS] = {0}, shared_cases = 0, wrote_shared = 0;
    for (int c = 0; c < n; c++) {
        static pr_battle bt;
        static pr_engine e;
        static pr_pokemon p, t;
        memset(&bt, 0, sizeof bt);
        memset(&e, 0, sizeof e);
        memset(&t, 0, sizeof t);
        bt.engine = &e;
        e.n_levels = 1;
        e.current = -1;
        bt.ignoring_effect_source = -1;
        double row[6];
        read_vector("C ", row, 6);
        if (row[0] != c) bad();
        const int kind = integer(row[1], 0, KINDS - 1), slot = integer(row[2], 0, 3), amount = integer(row[3], 1, 8);
        integer(row[4], 0, 3);
        const bool permanent = integer(row[5], 0, 1);
        double in[WIDTH];
        read_vector("I ", in, WIDTH);
        load(&p, in);
        bt.field[0] = bt.party[0][0] = &p;
        bt.field[2] = bt.party[1][0] = &t;
        bt.n_party[0] = bt.n_party[1] = 1;
        t.id = 2;
        t.hp = 1000;
        t.species = SPECIES_ID_MAGIKARP;
        t.on_field = true;
        double hv[3];
        read_vector("H ", hv, 3);
        pr_turn_move tm = {0};
        tm.move = integer(hv[0], 0, PR_MOVE_COUNT - 1);
        tm.use_mode = integer(hv[1], MOVE_USE_MODE_NORMAL, MOVE_USE_MODE_DELAYED_ATTACK);
        tm.result = integer(hv[2], MOVE_RESULT_PENDING, MOVE_RESULT_OTHER);
        pr_push_move_history(&p, tm);
        bool ok = true, condition = true, applied = true;
        ran[kind]++;
        shared_cases += shared_slots(&p) != 0;
        if (shared_slots(&p) && (kind == 0 || kind >= 3)) wrote_shared++;
        switch (kind) {
        case 0: {
            if (permanent) {
                if (ppmax(p.moves[slot], p.pp_up[slot], p.max_pp_override[slot]) != -1) pr_use_moveset_pp(&p, slot, false, amount);
            } else if (ppmax(PR_MOVES(&p)[slot], PR_PP_UP(&p)[slot], PR_MAX_PP(&p)[slot]) != -1) pr_use_moveset_pp(&p, slot, PR_HAS_SUMMON_MOVES(&p), amount);
            break;
        }
        case 1: pr_set_move(&bt, &e, &p, slot, MOVE_ID_TAIL_WHIP); break;
        case 2: pr_set_original_move(&p, slot, MOVE_ID_LEER); break;
        case 3: {   /* Spite, used by t on p */
            condition = pr_move_apply_conditions(&bt, MOVE_ID_SPITE, &t, &p, 4);
            applied = false;
            if (condition) {
                const int ph = pr_phase_new(&e, PH_MOVE, 2);
                if (ph < 0) bad();
                e.pool[ph].move_id = MOVE_ID_SPITE;
                e.pool[ph].pokemon = &t;
                const pr_move *mv = &pr_moves[MOVE_ID_SPITE];
                for (int i = 0; i < mv->nattr; i++)
                    if (pr_attrs[mv->attr0 + i].cls == PR_AC_ReducePpMoveAttr) { pr_apply_move_effect(&bt, &e, ph, mv->attr0 + i, &t, &p); applied = true; }
            }
            break;
        }
        case 4: pr_grudge_lapse(&bt, &e, &t, &p); break;   /* t fainted with the tag, p knocked it out */
        case 5: pr_berry_effect(&bt, &e, &p, BERRY_TYPE_LEPPA, NULL, NULL, NULL); break;
        default: {
            const int ph = pr_phase_new(&e, PH_POKEMON_HEAL, 0);
            if (ph < 0) bad();
            e.pool[ph].heal_hp = 0;
            e.pool[ph].heal_flags = PR_HEAL_RESTORE_PP | PR_HEAL_SKIP_ANIM;
            pr_phase_run(&bt, &e, ph);
            break;
        }
        }
        double a[2];
        read_vector("A ", a, 2);
        integer(a[0], 0, 1);
        integer(a[1], 0, 1);
        if (kind == 3 && (a[0] != condition || a[1] != applied)) {
            if (c < 200) fprintf(stderr, "case%d Spite condition/apply C:%d/%d JS:%g/%g\n", c, condition, applied, a[0], a[1]);
            ok = false;
        }
        ok &= check(&p, "O ", c, kind);
        if (!fgets(line, sizeof line, input) || strcmp(line, "E\n")) bad();
        lineno++;
        if (bt.n_unported || bt.n_deferred || e.overflow) {
            if (c < 200) fprintf(stderr, "case%d kind%d unported %d deferred %d overflow %d\n", c, kind, bt.n_unported, bt.n_deferred, e.overflow);
            ok = false;
        }
        if (!ok) fails++;
    }
    double end[1];
    read_vector("SHARED_PP_COMPLETE ", end, 1);
    if (end[0] != n || fgetc(input) != EOF) bad();
    for (int k = 0; k < KINDS; k++) if (!ran[k]) bad();
    printf("shared PP: %d complete (usePp %d, setMove %d, learn %d, Spite %d, Grudge %d, Leppa %d, heal %d; %d with shared slots, %d of them written through), %d exact, %d failures\n",
           n, ran[0], ran[1], ran[2], ran[3], ran[4], ran[5], ran[6], shared_cases, wrote_shared, n - fails, fails);
    return fails ? 1 : 0;
}

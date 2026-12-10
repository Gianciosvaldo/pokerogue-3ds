/* The start of a Daily Run against upstream at 8555c08: replays tests/daily-start.producer.test.ts's trace (the real TitlePhase.initDailyRun for each seed)
 * through game-core's gc_run_new(GAME_MODES_DAILY) + gc_run_start_daily.
 *
 * Per case, compared with what upstream did: the starting biome, the money and the RNG after the biome roll; each of the three party members (species, form,
 * level, ability index and ability, nature, gender, shininess, variant, luck, tera type, id, HP, all stats, IVs, the moveset in order and each move's PP); every item
 * the party and the player ended with (as a multiset of owner, key, argument and stack: how many of each); the session count; and that the run then stands
 * at the first wave's screen in that biome with nothing summoned wrongly. Also: the date seed gc_daily_seed makes, for the dates the producer used.
 * Usage: daily_start_diff_test <trace>; exit 0 only with 0 mismatches. */
#include "../src/internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *f;
static long long integer(void) { long long v; if (fscanf(f, "%lld", &v) != 1) { fputs("malformed input\n", stderr); exit(2); } return v; }
static double real(void) { double v; if (fscanf(f, "%lf", &v) != 1) { fputs("malformed input\n", stderr); exit(2); } return v; }
static void word(char *out, size_t cap)
{
    char fmt[16];
    snprintf(fmt, sizeof fmt, "%%%zus", cap - 1);
    if (fscanf(f, fmt, out) != 1) { fputs("malformed input\n", stderr); exit(2); }
}
static void tag(char want)
{
    char c = '?';
    if (fscanf(f, " %c", &c) != 1 || c != want) { fprintf(stderr, "wrong record: wanted %c, got %c\n", want, c); exit(2); }
}

static int bad, shown, case_no, fields_checked;
#define CHECK(cond, ...) do { if (!(cond)) { bad++; if (shown < (getenv("GC_SHOW") ? atoi(getenv("GC_SHOW")) : 14)) { shown++; fprintf(stderr, "case %d: ", case_no); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } } while (0)
#define EQ(name, c_val, up_val) do { fields_checked++; CHECK((long long)(c_val) == (long long)(up_val), "%s is %lld, upstream %lld", name, (long long)(c_val), (long long)(up_val)); } while (0)

typedef struct { char key[48]; int arg, owner, stack, tier; } item_row;
static int cmp_items(const void *a, const void *b)
{
    const item_row *x = a, *y = b;
    int c = strcmp(x->key, y->key);
    if (c) return c;
    if (x->owner != y->owner) return x->owner < y->owner ? -1 : 1;
    if (x->arg != y->arg) return x->arg < y->arg ? -1 : 1;
    return x->stack - y->stack;
}

/* the date a trace seed was made from, when it is one (btoa("YYYY-MM-DD") is 16 characters ending "=="): decoded here with an independent routine */
static bool decode_date(const char *seed, int *y, int *m, int *d)
{
    static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    if (strlen(seed) != 16 || strcmp(seed + 14, "==")) return false;
    char out[13];
    int o = 0;
    for (int i = 0; i < 16; i += 4) {
        int v[4];
        for (int k = 0; k < 4; k++) {
            const char *p = seed[i + k] == '=' ? NULL : strchr(B64, seed[i + k]);
            v[k] = p ? (int)(p - B64) : 0;
        }
        out[o++] = (char)(v[0] << 2 | v[1] >> 4);
        out[o++] = (char)((v[1] & 15) << 4 | v[2] >> 2);
        out[o++] = (char)((v[2] & 3) << 6 | v[3]);
    }
    out[10] = 0;
    return sscanf(out, "%d-%d-%d", y, m, d) == 3 && out[4] == '-' && out[7] == '-';
}

int main(int argc, char **argv)
{
    if (argc != 2 || !(f = fopen(argv[1], "r"))) { fputs("usage: daily_start_diff_test <trace>\n", stderr); return 2; }
    tag('V');
    integer();
    integer();
    integer();
    static gc_run run;
    static gc_system sys;
    int cases = 0, seeds_checked = 0, items_checked = 0, held_checked = 0, moves_checked = 0, biomes_seen[40] = {0}, n_biomes = 0, shiny_seen = 0, dual_seen = 0, stacks_seen = 0;
    char c;
    while (fscanf(f, " %c", &c) == 1) {
        if (c != 'D') { fprintf(stderr, "wrong record %c\n", c); return 2; }
        char seed[64];
        case_no = (int)integer();
        word(seed, sizeof seed);
        const int up_trainer_id = (int)integer(), up_secret_id = (int)integer();
        tag('B');
        const int up_biome = (int)integer(), up_money = (int)integer();
        pr_rng up_rng = {0};
        up_rng.c = real(); up_rng.s0 = real(); up_rng.s1 = real(); up_rng.s2 = real();
        struct { int species, form, level, ability_index, ability, nature, gender, shiny, variant, luck, tera; unsigned id; int hp, stats[6], ivs[6], moves[4], pp[4]; } up[3];
        for (int k = 0; k < 3; k++) {
            tag('P');
            EQ("party index", integer(), k);
            up[k].species = (int)integer(); up[k].form = (int)integer(); up[k].level = (int)integer(); up[k].ability_index = (int)integer();
            up[k].ability = (int)integer(); up[k].nature = (int)integer(); up[k].gender = (int)integer(); up[k].shiny = (int)integer();
            up[k].variant = (int)integer(); up[k].luck = (int)integer(); up[k].tera = (int)integer(); up[k].id = (unsigned)integer(); up[k].hp = (int)integer();
            for (int j = 0; j < 6; j++) up[k].stats[j] = (int)integer();
            for (int j = 0; j < 6; j++) up[k].ivs[j] = (int)integer();
            for (int j = 0; j < 4; j++) up[k].moves[j] = (int)integer();
            for (int j = 0; j < 4; j++) up[k].pp[j] = (int)integer();
        }
        static item_row up_items[200], c_items[200];
        int n_up = 0;
        while (fscanf(f, " %c", &c) == 1 && c == 'I') {
            if (n_up >= 200) { fputs("too many items\n", stderr); return 2; }
            item_row *r = &up_items[n_up++];
            r->owner = (int)integer();
            word(r->key, sizeof r->key);
            r->arg = (int)integer();
            r->stack = (int)integer();
            r->tier = (int)integer();
        }
        if (c != 'K') { fprintf(stderr, "wrong record %c\n", c); return 2; }
        int up_balls[5];
        for (int j = 0; j < 5; j++) up_balls[j] = (int)integer();
        tag('S');
        const int up_sessions = (int)integer();
        cases++;

        /* the date seed, independently decoded */
        int y, m, d;
        if (decode_date(seed, &y, &m, &d)) {
            char made[17];
            gc_daily_seed(y, m, d, made);
            seeds_checked++;
            CHECK(!strcmp(made, seed), "gc_daily_seed(%d, %d, %d) is %s, upstream %s", y, m, d, made, seed);
        }

        memset(&sys, 0, sizeof sys);
        gc_system_init_defaults(&sys);
        gc_run_new(&run, GAME_MODES_DAILY, seed, 42 + (uint32_t)case_no);
        run.sys = &sys;
        run.trainer_id = up_trainer_id;
        run.secret_id = up_secret_id;
        const char *why = "";
        const bool ok = gc_daily_make(&run, &why);
        CHECK(ok, "gc_daily_make failed: %s", why);
        if (!ok) continue;
        const pr_rng after_biome = run.run.rng;

        /* the RNG as the biome roll left it (wave 1's newBattle reset the seed after that) */
        {
            const pr_rng *got = &after_biome;
            fields_checked++;
            CHECK(got->c == up_rng.c && got->s0 == up_rng.s0 && got->s1 == up_rng.s1 && got->s2 == up_rng.s2,
                  "the RNG after the biome roll is %.17g %.17g %.17g %.17g, upstream %.17g %.17g %.17g %.17g", got->c, got->s0, got->s1, got->s2,
                  up_rng.c, up_rng.s0, up_rng.s1, up_rng.s2);
        }

        for (int k = 0; k < 3 && k < run.n_party; k++) {
            const gc_mon *mon = &run.party[run.party_order[k]];
            const pr_pokemon *p = &mon->b;
            char name[48];
#define F(label, a, b) do { snprintf(name, sizeof name, "member %d %s", k, label); EQ(name, a, b); } while (0)
            F("species", p->species, up[k].species);
            F("form", p->form, up[k].form);
            F("level", p->level, up[k].level);
            F("ability index", mon->ability_index, up[k].ability_index);
            F("ability", p->ability, up[k].ability);
            F("nature", p->nature, up[k].nature);
            F("gender", p->gender, up[k].gender);
            F("shiny", p->shiny, up[k].shiny);
            F("variant", mon->variant, up[k].variant);
            F("luck", mon->luck, up[k].luck);
            F("tera type", p->tera_type, up[k].tera);
            F("id", p->id, up[k].id);
            F("hp", p->hp, up[k].hp);
            for (int j = 0; j < 6; j++) { snprintf(name, sizeof name, "member %d stat %d", k, j); EQ(name, p->stats[j], up[k].stats[j]); }
            for (int j = 0; j < 6; j++) { snprintf(name, sizeof name, "member %d iv %d", k, j); EQ(name, p->ivs[j], up[k].ivs[j]); }
            for (int j = 0; j < 4; j++) {
                snprintf(name, sizeof name, "member %d move %d", k, j);
                EQ(name, j < p->n_moves ? p->moves[j] : 0, up[k].moves[j]);
                snprintf(name, sizeof name, "member %d pp %d", k, j);
                if (j < p->n_moves) EQ(name, gc_move_max_pp(p, j) - p->pp_used[j], up[k].pp[j]);
                moves_checked += j < p->n_moves;
            }
#undef F
            if (getenv("GC_DUMP")) {
                printf("C %d P %d %d %d %d %d %d %d %d %d %d %d %u %d |", case_no, k, p->species, p->form, p->level, mon->ability_index, p->ability, p->nature, p->gender, p->shiny, mon->luck, p->tera_type, p->id, p->hp);
                for (int j = 0; j < 6; j++) printf(" %d", p->stats[j]);
                printf(" |");
                for (int j = 0; j < 6; j++) printf(" %d", p->ivs[j]);
                printf(" |");
                for (int j = 0; j < p->n_moves; j++) printf(" %d", p->moves[j]);
                printf("\n");
            }
            if (p->shiny) shiny_seen++;
            const pr_species_gen *sg = gc_species_gen(p->species);
            if (sg) dual_seen += pr_run_species_type(p->species, 2) >= 0;
        }

        /* the public entry makes the same run */
        {
            static gc_run twin;
            static gc_system twin_sys;
            memset(&twin_sys, 0, sizeof twin_sys);
            gc_system_init_defaults(&twin_sys);
            gc_run_new(&twin, GAME_MODES_DAILY, seed, 42 + (uint32_t)case_no);
            twin.sys = &twin_sys;
            twin.trainer_id = up_trainer_id;
            twin.secret_id = up_secret_id;
            const char *twhy = "";
            fields_checked++;
            CHECK(gc_run_start_daily(&twin, &twhy), "gc_run_start_daily failed: %s", twhy);
            for (int k = 0; k < 3; k++) { fields_checked++; CHECK(twin.party[k].b.id == run.party[k].b.id && twin.biome == run.biome, "the two entries differ"); }
        }

        /* the items, as multisets: owner = the party index of the holder, -1 the player's */
        int n_c = 0;
        for (int i = 0; i < run.n_items && n_c < 200; i++) {
            const gc_item *it = &run.items[i];
            item_row *r = &c_items[n_c++];
            snprintf(r->key, sizeof r->key, "%s", it->key);
            r->arg = it->arg;
            r->stack = it->stack;
            r->owner = -1;
            for (int k = 0; k < run.n_party; k++) if (it->pokemon_id && run.party[run.party_order[k]].b.id == it->pokemon_id) r->owner = k;
            if (!it->pokemon_id) r->arg = -1;
        }
        EQ("number of item entries", n_c, n_up);
        qsort(up_items, (size_t)n_up, sizeof *up_items, cmp_items);
        qsort(c_items, (size_t)n_c, sizeof *c_items, cmp_items);
        for (int i = 0; i < n_up && i < n_c; i++) {
            fields_checked++;
            CHECK(!strcmp(c_items[i].key, up_items[i].key) && c_items[i].arg == up_items[i].arg && c_items[i].owner == up_items[i].owner && c_items[i].stack == up_items[i].stack,
                  "item %d is %s/%d owner %d x%d, upstream %s/%d owner %d x%d", i, c_items[i].key, c_items[i].arg, c_items[i].owner, c_items[i].stack,
                  up_items[i].key, up_items[i].arg, up_items[i].owner, up_items[i].stack);
            items_checked++;
            held_checked += up_items[i].owner >= 0;
            stacks_seen += up_items[i].stack > 1 && up_items[i].owner >= 0;
        }

        /* the Poke Balls: the start's five, and what a stack that was full gave instead */
        for (int j = 0; j < 5; j++) { char nm[32]; snprintf(nm, sizeof nm, "poke balls of type %d", j); EQ(nm, run.pokeballs[j], up_balls[j]); }

        /* the first battle: gc_daily_begin counts the session and leaves the run at wave 1 (the party is compared above, before the lead is sent out: a Trace
         * lead copies an ability there) */
        gc_daily_begin(&run);
        EQ("money", run.money, up_money);
        EQ("biome", run.biome, up_biome);
        EQ("daily sessions played", sys.gstats.daily_run_sessions_played, up_sessions);
        EQ("party size", run.n_party, 3);
        EQ("wave", run.wave, 1);
        fields_checked++;
        CHECK(run.screen.kind == GC_SCREEN_COMMAND || run.screen.kind == GC_SCREEN_CHECK_SWITCH, "the run waits on screen %d", run.screen.kind);
        if (!n_biomes || !biomes_seen[up_biome]) { if (up_biome < 40) biomes_seen[up_biome] = 1; n_biomes++; }
    }
    printf("daily_start_diff: %d cases, %d fields, %d mismatches; items %d (held %d, stacked %d), moves %d, date seeds %d, shiny %d, dual-type %d, biomes %d\n",
           cases, fields_checked, bad, items_checked, held_checked, stacks_seen, moves_checked, seeds_checked, shiny_seen, dual_seen, n_biomes);
    if (cases < 1) { fputs("no cases\n", stderr); return 1; }
    return bad ? 1 : 0;
}

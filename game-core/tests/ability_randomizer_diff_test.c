#define _POSIX_C_SOURCE 200809L
/* The Ability Randomizer against upstream (8555c08 + battle-core/tools/ability-randomizer-overlay-1.12.3.0.patch): replays
 * tests/ability-randomizer.producer.test.ts's trace through game-core and battle-core:
 *  - the abilities a roll can pick (K) are pr_ability_randomizer_ids, in order;
 *  - PokemonSpeciesForm.getAbility(index) (A) is pr_form_ability and PokemonSpecies.getPassiveAbility(form) (P) is pr_species_passive, on the run seed,
 *    with each value (1 abilities, 2 and passives, 3 and the form-change abilities kept);
 *  - Pokemon.getAbility() / getAbility(true) / getPassiveAbility() (H) of a Pokemon of any species, form and ability index, fused or not, are
 *    battle-core's pr_get_ability and pr_get_passive_ability (the NONE fallback comes after the roll);
 *  - GameData.getSpeciesStarterValue (Q) is gc_starter_value (the seven re-priced species, then the candy reductions; with Fresh Start gc_challenge_starter_cost: the base cost plus the change);
 *  - the party gc_starters_build_party makes from the same starters on the same Phaser RNG state: species, form, ability, passive, HP and stats
 *    (a Wonder Guard Pokemon has 1 HP), and the RNG state afterwards.
 * Usage: ability_randomizer_diff_test <trace> */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run;
static gc_system sys;
static long checks, failures, cases, abilities_checked, passives_checked, pokemon_checked, costs_checked, members, rolled, form_kept, wonder_guard;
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

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: %s trace\n", argv[0]); return 2; }
    FILE *f = fopen(argv[1], "r");
    if (!f) { perror(argv[1]); return 2; }
    char *line = NULL;
    size_t cap = 0;
    bool saw_end = false;
    static gc_starter team[6];
    int n = 0, got_s = 0, got_m = 0;
    pr_rng before = {0}, after = {0};
    static char exp[6][500];
    char where[96] = "";
    while (getline(&line, &cap, f) >= 0) {
        char *save = NULL;
        char *kind = strtok_r(line, " \n", &save);
        if (!kind) continue;
        if (!strcmp(kind, "V")) { inum(&save); inum(&save); inum(&save); }
        else if (!strcmp(kind, "K")) {
            const long want_n = inum(&save);
            int count;
            const uint16_t *ids = pr_ability_randomizer_ids(&count);
            CHECK(want_n == count, "the roll list has %d abilities, upstream %ld", count, want_n);
            for (long i = 0; i < want_n; i++) {
                const long id = inum(&save);
                CHECK(i < count && ids[i] == id, "ids[%ld] is %d, upstream %ld", i, i < count ? ids[i] : -1, id);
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
            memset(&run.challenges, 0, sizeof run.challenges);
            run.challenges.value[CHALLENGES_ABILITY_RANDOMIZER] = (uint8_t)value_v;
            run.challenges.value[CHALLENGES_FRESH_START] = (uint8_t)fresh_v;
            gc_challenge_sync(&run);
            cases++;
            snprintf(where, sizeof where, "case %ld (value %d, Fresh Start %d)", idx, value_v, fresh_v);
        } else if (!strcmp(kind, "A")) {
            const int species = (int)inum(&save), form = (int)inum(&save), idx = (int)inum(&save);
            const long want = inum(&save);
            const pr_form *fm = gc_form(species, form);
            const int got = pr_form_ability(fm, idx);
            CHECK(got == want, "%s species %d form %d slot %d: ability %d, upstream %ld", where, species, form, idx, got, want);
            abilities_checked++;
            if (value_v && got != (idx == 0 ? fm->ability1 : idx == 1 ? fm->ability2 : fm->ability_hidden)) rolled++;
            else if (value_v) form_kept++;
        } else if (!strcmp(kind, "P")) {
            const int species = (int)inum(&save), form = (int)inum(&save);
            const long want = inum(&save);
            const int got = pr_species_passive(species, gc_form(species, form)->passive);
            CHECK(got == want, "%s species %d form %d: passive %d, upstream %ld", where, species, form, got, want);
            passives_checked++;
        } else if (!strcmp(kind, "Q")) {
            const int species = (int)inum(&save), reduction = (int)inum(&save);
            const double want = num(&save);
            gc_system_init_defaults(&sys);
            sys.starters[species].value_reduction = (uint8_t)reduction;
            const double got = fresh_v ? gc_challenge_starter_cost(&sys, &run.challenges, species) : gc_starter_value(&sys, species);
            CHECK(got == want, "%s species %d reduction %d: cost %g, upstream %g", where, species, reduction, got, want);
            costs_checked++;
        } else if (!strcmp(kind, "B")) {
            n = (int)inum(&save);
            before = read_rng(&save);
            tok(&save);
            after = read_rng(&save);
            memset(team, 0, sizeof team);
            got_s = got_m = 0;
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
                    inum(&es); inum(&es);   /* nature, ability index */
                    const long ability = inum(&es), passive = inum(&es), hp = inum(&es);
                    members++;
                    CHECK((uint32_t)id == p->id && species == p->species && form == p->form && level == p->level, "%s member %d: %u/%d/%d/%d, upstream %ld/%ld/%ld/%ld", where, k,
                          p->id, p->species, p->form, p->level, id, species, form, level);
                    CHECK(ability == pr_get_ability(p, true) && ability == p->base_ability, "%s member %d (%ld): ability %d/%d, upstream %ld", where, k, species,
                          pr_get_ability(p, true), p->base_ability, ability);
                    CHECK(passive == pr_get_passive_ability(p), "%s member %d (%ld): passive %d, upstream %ld", where, k, species, pr_get_passive_ability(p), passive);
                    CHECK(hp == p->hp, "%s member %d (%ld): hp %d, upstream %ld", where, k, species, p->hp, hp);
                    for (int s = 0; s < 6; s++) { const long w = inum(&es); CHECK(w == p->stats[s], "%s member %d (%ld): stat %d is %d, upstream %ld", where, k, species, s, p->stats[s], w); }
                    if (ability == ABILITY_ID_WONDER_GUARD) wonder_guard++;
                }
            }
        } else if (!strcmp(kind, "H")) {
            const int species = (int)inum(&save), form = (int)inum(&save), aidx = (int)inum(&save);
            const int fspecies = (int)inum(&save), fform = (int)inum(&save), faidx = (int)inum(&save);
            const long ability = inum(&save), base = inum(&save), passive = inum(&save);
            pr_pokemon p;
            memset(&p, 0, sizeof p);
            p.species = (uint16_t)species;
            p.form = (uint8_t)form;
            p.ability_index = (int8_t)aidx;
            p.fusion_species = (uint16_t)fspecies;
            p.fusion_form = (uint8_t)fform;
            p.fusion_ability_index = fspecies ? (int8_t)faidx : -1;
            p.ability_lookup_known = true;
            p.custom_ability = p.fusion_custom_ability = p.lookup_ability_override = p.daily_boss_ability = p.ability_override = -1;
            p.custom_passive = -1;
            CHECK(pr_get_ability(&p, false) == ability, "%s species %d/%d idx %d fusion %d/%d idx %d: getAbility %d, upstream %ld", where, species, form, aidx, fspecies, fform, faidx,
                  pr_get_ability(&p, false), ability);
            CHECK(pr_get_ability(&p, true) == base, "%s species %d/%d idx %d fusion %d/%d idx %d: getAbility(true) %d, upstream %ld", where, species, form, aidx, fspecies, fform, faidx,
                  pr_get_ability(&p, true), base);
            CHECK(pr_get_passive_ability(&p) == passive, "%s species %d/%d: getPassiveAbility %d, upstream %ld", where, species, form, pr_get_passive_ability(&p), passive);
            pokemon_checked++;
        } else if (!strcmp(kind, "Z")) saw_end = true;
    }
    free(line);
    fclose(f);
    if (!saw_end) { fprintf(stderr, "trace has no end line\n"); return 2; }
    printf("Ability Randomizer vs upstream: %ld cases, %ld species abilities (%ld rolled, %ld kept), %ld passives, %ld Pokemon, %ld costs, %ld party members (%ld Wonder Guard), %ld checks, TOTAL mismatches=%ld\n",
           cases, abilities_checked, rolled, form_kept, passives_checked, pokemon_checked, costs_checked, members, wonder_guard, checks, failures);
    return failures ? 1 : 0;
}

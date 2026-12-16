/* The Ability Randomizer, the part with no upstream function to replay (the rolls themselves are checked against upstream by
 * tools/abrdiff.sh): what is admitted, the list of abilities a roll can pick, what each value leaves alone, the save section and an old save, the
 * ribbons and achievements it blocks, the encounter it forbids, the seven re-priced starters, and the run state it sets and clears. */
#include "../src/internal.h"
#include "gc/up_achv.h"
#include <stdio.h>
#include <stdlib.h>

static gc_run run, loaded;
static gc_system sys;
static unsigned char saved[GC_SAVE_MAX], mutated[GC_SAVE_MAX];
static int checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "Ability Randomizer host line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static uint32_t hashname(const char *s) { uint32_t v = 2166136261u; for (; *s; s++) v = (v ^ (unsigned char)*s) * 16777619u; return v; }
static uint32_t u32(const unsigned char *p) { uint32_t n; memcpy(&n, p, 4); return n; }
static void p32(unsigned char *p, uint32_t n) { memcpy(p, &n, 4); }
static uint32_t crc(const unsigned char *p, size_t n)
{
    uint32_t c = ~0u;
    for (size_t i = 0; i < n; i++) { c ^= p[i]; for (int b = 0; b < 8; b++) c = c >> 1 ^ ((c & 1) ? 0xedb88320u : 0); }
    return ~c;
}
static size_t section_at(const unsigned char *buf, size_t n, const char *name)
{
    for (size_t at = 20; at + 8 <= n;) {
        const uint32_t len = u32(buf + at + 4);
        CHECK(len <= n - at - 8);
        if (u32(buf + at) == hashname(name)) return at;
        at += 8 + len;
    }
    return 0;
}
static void reseal(size_t n) { p32(mutated + 12, (uint32_t)(n - 20)); p32(mutated + 16, crc(mutated + 20, n - 20)); }

static void new_run(int mode, const char *seed)
{
    gc_system_init_defaults(&sys);
    gc_run_new(&run, mode, seed, 777);
    run.sys = &sys;
    sys.dex[SPECIES_ID_BULBASAUR].nature_attr = 0x3FFFFFEu;   /* every nature of Bulbasaur unlocked: the starter's own is the only thing that can refuse it */
}
static gc_challenge_set only(int id, int v) { gc_challenge_set s; memset(&s, 0, sizeof s); s.value[id] = (uint8_t)v; return s; }
static gc_starter bulbasaur(void)
{
    gc_starter st = {.species = SPECIES_ID_BULBASAUR, .tera_type = -1};
    memset(st.ivs, 31, 6);
    return st;
}
static bool in_list(int id)
{
    int n;
    const uint16_t *ids = pr_ability_randomizer_ids(&n);
    for (int i = 0; i < n; i++) if (ids[i] == id) return true;
    return false;
}

static void list(void)
{
    int n;
    const uint16_t *ids = pr_ability_randomizer_ids(&n);
    CHECK(n > 250 && ids[0] == ABILITY_ID_STENCH && ids[n - 1] == ABILITY_ID_SPECIAL_ORDER);
    for (int i = 1; i < n; i++) CHECK(ids[i] > ids[i - 1]);   /* ascending, once each */
    const int out[] = {ABILITY_ID_NONE, ABILITY_ID_COMMANDER, ABILITY_ID_DISGUISE, ABILITY_ID_FORECAST, ABILITY_ID_GULP_MISSILE, ABILITY_ID_HUNGER_SWITCH,
        ABILITY_ID_ICE_FACE, ABILITY_ID_MULTITYPE, ABILITY_ID_POWER_CONSTRUCT, ABILITY_ID_RKS_SYSTEM, ABILITY_ID_SCHOOLING, ABILITY_ID_SHIELDS_DOWN,
        ABILITY_ID_STANCE_CHANGE, ABILITY_ID_TERA_SHIFT, ABILITY_ID_ZEN_MODE, ABILITY_ID_ZERO_TO_HERO, ABILITY_ID_DEFEATIST, ABILITY_ID_KLUTZ,
        ABILITY_ID_NORMALIZE, ABILITY_ID_SLOW_START, ABILITY_ID_STALL, ABILITY_ID_TRUANT, ABILITY_ID_WIMP_OUT};
    for (size_t i = 0; i < sizeof out / sizeof out[0]; i++) CHECK(!in_list(out[i]));
    /* Emergency Exit by itself is fine; Battle Bond and the Tera abilities stay in the list (they are only kept on their own species at value 3) */
    CHECK(in_list(ABILITY_ID_EMERGENCY_EXIT) && in_list(ABILITY_ID_BATTLE_BOND) && in_list(ABILITY_ID_TERA_SHELL) && in_list(ABILITY_ID_TERAFORM_ZERO));
    /* an ability upstream marks unimplemented is not there */
    int unimplemented = 0;
    for (int i = 0; i < PR_ABILITY_COUNT; i++)
        if ((pr_abilities[i].flags & (1u << 5)) && pr_abilities[i].id) { unimplemented++; CHECK(!in_list(pr_abilities[i].id)); }
    CHECK(unimplemented > 0);
}

static void values(void)
{
    const char *why = NULL;
    new_run(GAME_MODES_CHALLENGE, "abr-values");
    CHECK(gc_challenge_max(CHALLENGES_ABILITY_RANDOMIZER) == 3 && (gc_challenge_played_mask() >> CHALLENGES_ABILITY_RANDOMIZER & 1u));
    for (int v = 0; v <= 3; v++) {
        gc_challenge_set s = only(CHALLENGES_ABILITY_RANDOMIZER, v);
        CHECK(gc_run_set_challenges(&run, &s, &why) && pr_ability_randomizer_value() == v);
        CHECK(run.run.has_challenges == (v > 0) && (run.run.challenge_flags & (1u << CHALLENGES_ABILITY_RANDOMIZER)) == (v ? 1u << CHALLENGES_ABILITY_RANDOMIZER : 0));
    }
    gc_challenge_set s4 = only(CHALLENGES_ABILITY_RANDOMIZER, 4);
    CHECK(!gc_run_set_challenges(&run, &s4, &why));
    CHECK(pr_ability_randomizer_value() == 3);   /* the refusal left the run as it was */
    /* the value is the challenge's alone: a Classic run takes none, and a new run clears it */
    new_run(GAME_MODES_CLASSIC, "abr-classic");
    gc_challenge_set s1 = only(CHALLENGES_ABILITY_RANDOMIZER, 1);
    CHECK(!gc_run_set_challenges(&run, &s1, &why) && pr_ability_randomizer_value() == 0);
    new_run(GAME_MODES_CHALLENGE, "abr-again");
    CHECK(gc_run_set_challenges(&run, &s1, &why) && pr_ability_randomizer_value() == 1);
    new_run(GAME_MODES_CHALLENGE, "abr-cleared");
    CHECK(pr_ability_randomizer_value() == 0);
}

/* what each value changes, by hand: value 1 the abilities only, 2 and 3 the passives too, 3 keeps the form-change abilities of their own species */
static void rules(void)
{
    const char *why = NULL;
    new_run(GAME_MODES_CHALLENGE, "abr-rules");
    int n;
    pr_ability_randomizer_ids(&n);
    /* off: nothing moves */
    CHECK(pr_species_ability(SPECIES_ID_BULBASAUR, ABILITY_ID_OVERGROW) == ABILITY_ID_OVERGROW && pr_species_passive(SPECIES_ID_BULBASAUR, ABILITY_ID_STURDY) == ABILITY_ID_STURDY);
    gc_challenge_set s1 = only(CHALLENGES_ABILITY_RANDOMIZER, 1);
    CHECK(gc_run_set_challenges(&run, &s1, &why));
    int rolled = 0, passive_moved = 0;
    uint16_t at1[1100];
    for (int sp = 1; sp < 1100; sp++) {
        if (!gc_species(sp)) continue;
        const uint16_t a = pr_species_ability(sp, ABILITY_ID_OVERGROW);
        CHECK(in_list(a));   /* a roll is always one of the list, whatever it replaces (NONE too) */
        CHECK(in_list(pr_species_ability(sp, ABILITY_ID_NONE)));
        at1[sp] = a;
        rolled += a != ABILITY_ID_OVERGROW;
        passive_moved += pr_species_passive(sp, ABILITY_ID_STURDY) != ABILITY_ID_STURDY;
    }
    CHECK(rolled > 500 && passive_moved == 0);   /* value 1: the passives stay */
    /* the same species and ability roll the same again; another ability of the species, or another species, rolls on its own */
    CHECK(pr_species_ability(SPECIES_ID_BULBASAUR, ABILITY_ID_OVERGROW) == pr_species_ability(SPECIES_ID_BULBASAUR, ABILITY_ID_OVERGROW));
    int differ_slot = 0, differ_species = 0;
    for (int sp = 1; sp < 1100; sp++) {
        if (!gc_species(sp)) continue;
        differ_slot += pr_species_ability(sp, ABILITY_ID_OVERGROW) != pr_species_ability(sp, ABILITY_ID_BLAZE);
        differ_species += at1[sp] != at1[SPECIES_ID_BULBASAUR];
    }
    CHECK(differ_slot > 500 && differ_species > 500);
    /* value 2: the passives roll too, and a roll does not depend on the value */
    gc_challenge_set s2 = only(CHALLENGES_ABILITY_RANDOMIZER, 2);
    CHECK(gc_run_set_challenges(&run, &s2, &why));
    passive_moved = 0;
    for (int sp = 1; sp < 1100; sp++) {
        if (!gc_species(sp)) continue;
        CHECK(pr_species_ability(sp, ABILITY_ID_OVERGROW) == at1[sp]);
        const uint16_t p = pr_species_passive(sp, ABILITY_ID_STURDY);
        CHECK(in_list(p));
        passive_moved += p != ABILITY_ID_STURDY;
    }
    CHECK(passive_moved > 500);
    CHECK(in_list(pr_species_ability(SPECIES_ID_WISHIWASHI, ABILITY_ID_SCHOOLING)) && pr_species_ability(SPECIES_ID_WISHIWASHI, ABILITY_ID_SCHOOLING) != ABILITY_ID_SCHOOLING);
    /* value 3: the nine form-change abilities stay as they are, every other rolls as before */
    gc_challenge_set s3 = only(CHALLENGES_ABILITY_RANDOMIZER, 3);
    CHECK(gc_run_set_challenges(&run, &s3, &why));
    const int kept[] = {ABILITY_ID_SCHOOLING, ABILITY_ID_POWER_CONSTRUCT, ABILITY_ID_BATTLE_BOND, ABILITY_ID_DISGUISE, ABILITY_ID_ICE_FACE,
        ABILITY_ID_ZERO_TO_HERO, ABILITY_ID_TERA_SHIFT, ABILITY_ID_TERA_SHELL, ABILITY_ID_TERAFORM_ZERO};
    for (size_t i = 0; i < sizeof kept / sizeof kept[0]; i++) CHECK(pr_species_ability(SPECIES_ID_BULBASAUR, kept[i]) == kept[i]);
    CHECK(pr_species_ability(SPECIES_ID_BULBASAUR, ABILITY_ID_FORECAST) != ABILITY_ID_FORECAST);   /* not one of the nine: rolled like any other */
    CHECK(pr_species_ability(SPECIES_ID_BULBASAUR, ABILITY_ID_OVERGROW) == at1[SPECIES_ID_BULBASAUR]);
    CHECK(pr_species_passive(SPECIES_ID_BULBASAUR, ABILITY_ID_SCHOOLING) != ABILITY_ID_SCHOOLING);   /* the passive is rolled whatever it holds */
    /* another run seed gives other rolls */
    int moved = 0;
    new_run(GAME_MODES_CHALLENGE, "abr-other-seed");
    CHECK(gc_run_set_challenges(&run, &s1, &why));
    for (int sp = 1; sp < 1100; sp++) if (gc_species(sp) && pr_species_ability(sp, ABILITY_ID_OVERGROW) != at1[sp]) moved++;
    CHECK(moved > 500);
}

static void starter_costs(void)
{
    const char *why = NULL;
    new_run(GAME_MODES_CHALLENGE, "abr-costs");
    const struct { int species, base, now; } row[] = {
        {SPECIES_ID_NINCADA, 4, 2}, {SPECIES_ID_MEDITITE, 3, 2}, {SPECIES_ID_AZURILL, 4, 3}, {SPECIES_ID_DEWPIDER, 3, 2},
        {SPECIES_ID_ARCHEN, 3, 4}, {SPECIES_ID_SLAKOTH, 4, 6}, {SPECIES_ID_REGIGIGAS, 7, 8}};
    for (size_t i = 0; i < sizeof row / sizeof row[0]; i++) CHECK(gc_starter_value(&sys, row[i].species) == row[i].base);
    gc_challenge_set s = only(CHALLENGES_ABILITY_RANDOMIZER, 1);
    CHECK(gc_run_set_challenges(&run, &s, &why));
    for (size_t i = 0; i < sizeof row / sizeof row[0]; i++) {
        CHECK(gc_starter_value(&sys, row[i].species) == row[i].now);
        /* the candy reductions come after the change: Nincada 2, then 1, then half */
        sys.starters[row[i].species].value_reduction = 1;
        CHECK(gc_starter_value(&sys, row[i].species) == row[i].now - 1);
        sys.starters[row[i].species].value_reduction = 0;
    }
    sys.starters[SPECIES_ID_NINCADA].value_reduction = 2;
    CHECK(gc_starter_value(&sys, SPECIES_ID_NINCADA) == 0.5);   /* 2 -> 1 (2 > 1) -> 0.5 (1 is not > 1) */
    sys.starters[SPECIES_ID_NINCADA].value_reduction = 0;
    CHECK(gc_starter_value(&sys, SPECIES_ID_BULBASAUR) == gc_starter_cost(SPECIES_ID_BULBASAUR));   /* every other species keeps its cost */
    /* Fresh Start (1e55f5b74) adds the stored reduction back, so the candy reductions cancel and the Ability Randomizer's change still applies */
    gc_challenge_set fs = only(CHALLENGES_FRESH_START, 1);
    fs.value[CHALLENGES_ABILITY_RANDOMIZER] = 1;
    CHECK(gc_run_set_challenges(&run, &fs, &why));
    CHECK(gc_challenge_starter_cost(&sys, &fs, SPECIES_ID_NINCADA) == 2 && gc_challenge_starter_cost(&sys, &fs, SPECIES_ID_SLAKOTH) == 6
          && gc_challenge_starter_cost(&sys, &fs, SPECIES_ID_BULBASAUR) == gc_starter_cost(SPECIES_ID_BULBASAUR) && pr_ability_randomizer_value() == 1);
    sys.starters[SPECIES_ID_NINCADA].value_reduction = 2;   /* the profile's reductions do not count with Fresh Start */
    CHECK(gc_challenge_starter_cost(&sys, &fs, SPECIES_ID_NINCADA) == 2);
    sys.starters[SPECIES_ID_NINCADA].value_reduction = 0;
    CHECK(gc_run_set_challenges(&run, &s, &why) && gc_starter_value(&sys, SPECIES_ID_NINCADA) == 2);   /* Fresh Start off again */
}

static void save(void)
{
    const char *why = NULL;
    gc_challenge_set s2 = only(CHALLENGES_ABILITY_RANDOMIZER, 2);
    s2.value[CHALLENGES_PASSIVES] = 1;
    new_run(GAME_MODES_CHALLENGE, "abr-save");
    CHECK(gc_run_set_challenges(&run, &s2, &why));
    gc_starter st = bulbasaur();
    sys.dex[SPECIES_ID_BULBASAUR].nature_attr = 0x3FFFFFEu;
    CHECK(gc_run_set_starters(&run, &st, 1, &why));
    run.wave = 5;
    size_t n = gc_run_save(&run, saved, sizeof saved);
    CHECK(n > 0 && section_at(saved, n, "ability_randomizer") != 0);
    pr_ability_randomizer_set(0, NULL);
    CHECK(gc_run_load(&loaded, saved, n, &why) && loaded.challenges.value[CHALLENGES_ABILITY_RANDOMIZER] == 2 && loaded.challenges.value[CHALLENGES_PASSIVES] == 1);
    CHECK(pr_ability_randomizer_value() == 2 && loaded.load_dropped == 0);
    /* the loaded run rolls on its seed: the same rolls as the saved one */
    CHECK(pr_species_ability(SPECIES_ID_PIKACHU, ABILITY_ID_STATIC) == pr_species_ability(SPECIES_ID_PIKACHU, ABILITY_ID_STATIC));
    {
        const uint16_t was = pr_species_ability(SPECIES_ID_PIKACHU, ABILITY_ID_STATIC);
        pr_ability_randomizer_set(0, NULL);
        CHECK(gc_run_load(&loaded, saved, n, &why) && pr_species_ability(SPECIES_ID_PIKACHU, ABILITY_ID_STATIC) == was);
    }
    /* a value above its maximum, or a section that holds 0 (it is written only when on), is refused */
    const size_t at = section_at(saved, n, "ability_randomizer");
    memcpy(mutated, saved, n); mutated[at + 18] = 4; reseal(n);
    CHECK(!gc_run_load(&loaded, mutated, n, &why));
    memcpy(mutated, saved, n); mutated[at + 18] = 0; reseal(n);
    CHECK(!gc_run_load(&loaded, mutated, n, &why));
    memcpy(mutated, saved, n); mutated[at + 18] = 3; reseal(n);
    CHECK(gc_run_load(&loaded, mutated, n, &why) && pr_ability_randomizer_value() == 3);
    /* the same section in a save with no challenges is not a Challenge Mode save: refused */
    new_run(GAME_MODES_CLASSIC, "abr-classic-save");
    CHECK(gc_run_set_starters(&run, &st, 1, &why));
    run.wave = 5;
    size_t cn = gc_run_save(&run, saved, sizeof saved);
    CHECK(cn > 0 && section_at(saved, cn, "ability_randomizer") == 0 && cn + 32 < sizeof mutated);
    memcpy(mutated, saved, cn);
    {   /* append the section after the others: name, length, the block (one field, one record, one byte) */
        unsigned char *p = mutated + cn;
        const unsigned char blk[] = {1, 0, 0, 0, 0, 0, 1, 0, 1, 0, 1};   /* one field (hash patched below, 1 byte), one record, the value 1 */
        memcpy(p + 8, blk, sizeof blk);
        const uint32_t h = hashname("value");
        memcpy(p + 10, &h, 4);   /* the field's name hash */
        p32(p, hashname("ability_randomizer")); p32(p + 4, (uint32_t)sizeof blk);
        reseal(cn + 8 + sizeof blk);
        CHECK(!gc_run_load(&loaded, mutated, cn + 8 + sizeof blk, &why) && strstr(why, "challenges"));
        /* the same bytes in a Challenge Mode save are a valid section: it is the mode, not the bytes, that is refused above */
    }
    /* a Challenge Mode save with no such section (every save made before this challenge, and every one with it off) loads with the challenge off and nothing dropped */
    gc_challenge_set f1 = only(CHALLENGES_FRESH_START, 1);
    new_run(GAME_MODES_CHALLENGE, "abr-old-save");
    CHECK(gc_run_set_challenges(&run, &f1, &why) && gc_run_set_starters(&run, &st, 1, &why));
    run.wave = 5;
    n = gc_run_save(&run, saved, sizeof saved);
    CHECK(n > 0 && section_at(saved, n, "ability_randomizer") == 0 && section_at(saved, n, "challenges") != 0);
    pr_ability_randomizer_set(2, &run.run.seed);   /* what an earlier run left: a load starts from none */
    CHECK(gc_run_load(&loaded, saved, n, &why) && loaded.load_dropped == 0 && loaded.challenges.value[CHALLENGES_ABILITY_RANDOMIZER] == 0 && pr_ability_randomizer_value() == 0);
    /* the challenges section keeps its first format (twelve one-byte values): an old reader's field table matches it */
    const size_t cat = section_at(saved, n, "challenges");
    CHECK(u32(saved + cat + 4) == 2 + 6 + 2 + 12 && saved[cat + 8] == 1 && saved[cat + 9] == 0);   /* one field */
    CHECK(saved[cat + 8 + 2 + 4] == 12 && saved[cat + 8 + 2 + 5] == 0);   /* 12 bytes */
    /* a Classic save does no sync of its own: the load itself must clear what an earlier Challenge run left */
    new_run(GAME_MODES_CLASSIC, "abr-classic-clear");
    CHECK(gc_run_set_starters(&run, &st, 1, &why));
    run.wave = 5;
    const size_t kn = gc_run_save(&run, saved, sizeof saved);
    CHECK(kn > 0);
    pr_ability_randomizer_set(2, &run.run.seed);
    CHECK(gc_run_load(&loaded, saved, kn, &why) && pr_ability_randomizer_value() == 0);
}

static void blocks(void)
{
    const char *why = NULL;
    /* the ribbons: a win with the challenge on gives none, whatever else is on */
    new_run(GAME_MODES_CHALLENGE, "abr-ribbons");
    gc_challenge_set s = only(CHALLENGES_ABILITY_RANDOMIZER, 1);
    s.value[CHALLENGES_FRESH_START] = 1;
    CHECK(gc_run_set_challenges(&run, &s, &why) && gc_challenge_ribbon_flags(&run) == 0);
    s.value[CHALLENGES_ABILITY_RANDOMIZER] = 0;
    CHECK(gc_run_set_challenges(&run, &s, &why) && gc_challenge_ribbon_flags(&run) == (GC_RIBBON_CLASSIC | GC_RIBBON_FRESH_START));
    /* the achievements: randomizerChallengesAchvBlock stops the Fresh Start, mono generation and mono type wins and the Inverse, Flip, Passives ones */
    uint8_t v[GC_UACHV_CHALLENGES] = {0}, met[GC_UACHV_COUNT];
    v[CHALLENGES_FRESH_START] = 1;
    gc_up_achv_challenge_win(NULL, v, met);
    CHECK(met[GC_UACHV_FRESH_START]);
    v[CHALLENGES_ABILITY_RANDOMIZER] = 1;
    gc_up_achv_challenge_win(NULL, v, met);
    CHECK(!met[GC_UACHV_FRESH_START]);
    memset(v, 0, sizeof v);
    v[CHALLENGES_INVERSE_BATTLE] = 1;
    gc_up_achv_challenge_win(NULL, v, met);
    CHECK(met[GC_UACHV_INVERSE_BATTLE]);
    v[CHALLENGES_ABILITY_RANDOMIZER] = 3;
    gc_up_achv_challenge_win(NULL, v, met);
    CHECK(!met[GC_UACHV_INVERSE_BATTLE]);
    memset(v, 0, sizeof v);
    v[CHALLENGES_FLIP_STAT] = 1; v[CHALLENGES_ABILITY_RANDOMIZER] = 2;
    gc_up_achv_challenge_win(NULL, v, met);
    CHECK(!met[GC_UACHV_FLIP_STATS] && !met[GC_UACHV_FLIP_INVERSE]);
    memset(v, 0, sizeof v);
    v[CHALLENGES_PASSIVES] = 1;
    gc_up_achv_challenge_win(NULL, v, met);
    CHECK(met[GC_UACHV_PASSIVES_CHALLENGE]);
    v[CHALLENGES_ABILITY_RANDOMIZER] = 1;
    gc_up_achv_challenge_win(NULL, v, met);
    CHECK(!met[GC_UACHV_PASSIVES_CHALLENGE]);
    /* the Training Session is not offered while it is on (withDisallowedChallenges), and the other encounters' rules are as they were */
    int tier, minw, maxw, seen, party, ch, mod;
    double money;
    CHECK(gc_mystery_rule(GC_ME_TRAINING_SESSION, &tier, &minw, &maxw, &seen, &party, &ch, &money, &mod) && ch == (1 << CHALLENGES_ABILITY_RANDOMIZER));
    CHECK(gc_mystery_rule(GC_ME_SLUMBERING_SNORLAX, &tier, &minw, &maxw, &seen, &party, &ch, &money, &mod) && ch == (1 << CHALLENGES_MOVESET_RANDOMIZER));
}

/* a Pokemon made under the challenge has the rolled ability and passive in the fields the battle reads, and a Wonder Guard roll gives 1 HP */
static void pokemon(void)
{
    const char *why = NULL;
    new_run(GAME_MODES_CHALLENGE, "abr-pokemon");
    sys.dex[SPECIES_ID_BULBASAUR].nature_attr = 0x3FFFFFEu;
    gc_challenge_set s = only(CHALLENGES_ABILITY_RANDOMIZER, 2);
    CHECK(gc_run_set_challenges(&run, &s, &why));
    gc_starter st = bulbasaur();
    CHECK(gc_run_set_starters(&run, &st, 1, &why));
    const pr_pokemon *p = &run.party[run.party_order[0]].b;
    const uint16_t ability = pr_species_ability(SPECIES_ID_BULBASAUR, ABILITY_ID_OVERGROW);
    CHECK(p->base_ability == ability && p->ability == ability && pr_get_ability(p, false) == ability);
    CHECK(pr_get_passive_ability(p) == pr_species_passive(SPECIES_ID_BULBASAUR, gc_form(SPECIES_ID_BULBASAUR, 0)->passive));
    /* a run with the challenge off is untouched */
    new_run(GAME_MODES_CHALLENGE, "abr-pokemon");
    sys.dex[SPECIES_ID_BULBASAUR].nature_attr = 0x3FFFFFEu;
    CHECK(gc_run_set_starters(&run, &st, 1, &why));
    p = &run.party[run.party_order[0]].b;
    CHECK(p->base_ability == ABILITY_ID_OVERGROW && pr_get_passive_ability(p) == gc_form(SPECIES_ID_BULBASAUR, 0)->passive);
}

int main(void)
{
    list();
    values();
    rules();
    starter_costs();
    save();
    blocks();
    pokemon();
    printf("Ability Randomizer host: %d checks passed\n", checks);
    return 0;
}

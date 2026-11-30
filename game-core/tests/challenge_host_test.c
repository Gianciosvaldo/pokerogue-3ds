/* Challenge Mode: the values' admission, the save section, and the win's ribbons (game-core/CHALLENGE-VALIDATION.md).
 * The starter rules (cost, select view, starter Pokemon) are checked against upstream by tools/challengestartersdiff.sh; this is the part
 * with no upstream function to replay: what game-core accepts and refuses. */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>

static gc_run run, loaded;
static gc_system sys, before;
static unsigned char saved[GC_SAVE_MAX], mutated[GC_SAVE_MAX];
static int checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "Challenge host line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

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

static void new_run(int mode)
{
    gc_system_init_defaults(&sys);
    gc_run_new(&run, mode, "challenge-host", 777);
    run.sys = &sys;
}
static gc_starter bulbasaur(void)
{
    gc_starter st = {.species = SPECIES_ID_BULBASAUR, .tera_type = -1};
    memset(st.ivs, 31, 6);
    return st;
}
/* a profile with every nature of Bulbasaur unlocked, so the starter's own nature is the only thing that can refuse it */
static void unlock_natures(void) { sys.dex[SPECIES_ID_BULBASAUR].nature_attr = 0x3FFFFFEu; }
static gc_challenge_set only(int id, int v) { gc_challenge_set s; memset(&s, 0, sizeof s); s.value[id] = (uint8_t)v; return s; }
static gc_challenge_set fresh(int v) { gc_challenge_set s; memset(&s, 0, sizeof s); s.value[CHALLENGES_FRESH_START] = (uint8_t)v; return s; }
static void finish(bool victory) { gc_rphase phase = gc_rp(RP_GAME_OVER, victory, 0, 0); CHECK(!gc_phase_start(&run, &phase)); }

static void admission(void)
{
    const char *why = NULL;
    /* a run that is not Challenge Mode takes no values */
    new_run(GAME_MODES_CLASSIC);
    gc_challenge_set f1 = fresh(1);
    CHECK(!gc_run_set_challenges(&run, &f1, &why) && !run.run.has_challenges);
    /* the values are checked against their maxima, and only the challenges played so far are accepted */
    new_run(GAME_MODES_CHALLENGE);
    unlock_natures();
    CHECK(!run.run.has_challenges && gc_challenge_max(CHALLENGES_FRESH_START) == 2 && gc_challenge_max(CHALLENGES_SINGLE_TYPE) == 18);
    gc_challenge_set bad = fresh(3);
    CHECK(!gc_run_set_challenges(&run, &bad, &why) && !run.run.has_challenges);
    /* every challenge of allChallenges is played (the two that are not in it have no values at all) */
    for (int id = 0; id < GC_CHALLENGE_COUNT; id++) CHECK(gc_challenge_max(id) == 0 || ((gc_challenge_played_mask() >> id) & 1u));
    gc_challenge_set unlisted = fresh(0);
    unlisted.value[CHALLENGES_LOWER_STARTER_POINTS] = 1;   /* not in allChallenges: no run carries a value for it */
    CHECK(!gc_challenge_set_valid(&unlisted, NULL) && !gc_run_set_challenges(&run, &unlisted, &why) && !run.run.has_challenges);
    gc_challenge_set randomizer_on = fresh(0);
    randomizer_on.value[CHALLENGES_MOVESET_RANDOMIZER] = 2;
    CHECK(gc_challenge_set_valid(&randomizer_on, NULL) && gc_run_set_challenges(&run, &randomizer_on, &why) && run.run.has_challenges && !gc_challenges_unplayed(&run));
    CHECK(run.run.challenge_moveset_randomizer == 2 && gc_moveset_randomizer_value() == 2);
    new_run(GAME_MODES_CHALLENGE);
    unlock_natures();
    /* the battle rules are played: Inverse Battle, Flip Stat and Passives reach run-core's flags and the run's battle (run->bt computes the
     * stats and passives of Pokemon made outside a battle) */
    gc_challenge_set rules = fresh(0);
    rules.value[CHALLENGES_INVERSE_BATTLE] = 1;
    rules.value[CHALLENGES_FLIP_STAT] = 1;
    rules.value[CHALLENGES_PASSIVES] = 2;
    CHECK(gc_run_set_challenges(&run, &rules, &why) && !gc_challenges_unplayed(&run));
    const uint32_t rule_bits = (1u << CHALLENGES_INVERSE_BATTLE) | (1u << CHALLENGES_FLIP_STAT) | (1u << CHALLENGES_PASSIVES);
    CHECK(run.run.challenge_flags == rule_bits && run.run.challenge_passives == 2);
    CHECK(run.bt.challenge_flags == rule_bits && run.bt.challenge_flags_known && run.bt.challenge_passives == 2);
    rules.value[CHALLENGES_PASSIVES] = 1;
    CHECK(gc_run_set_challenges(&run, &rules, &why) && run.run.challenge_passives == 1 && run.bt.challenge_passives == 1);
    gc_challenge_set off = fresh(0);
    CHECK(gc_run_set_challenges(&run, &off, &why) && run.bt.challenge_flags == 0 && run.bt.challenge_passives == 0);
    gc_challenge_set lower = fresh(0);
    lower.value[CHALLENGES_LOWER_STARTER_POINTS] = 1;   /* not in upstream's allChallenges: no value */
    CHECK(!gc_challenge_set_valid(&lower, NULL));
    CHECK(!gc_run_set_challenges(&run, NULL, &why));
    /* Fresh Start 1 and 2 are taken and read by run-core's flags; 0 clears them */
    gc_challenge_set f2 = fresh(2);
    CHECK(gc_run_set_challenges(&run, &f2, &why));
    CHECK(run.run.has_challenges && run.run.challenge_flags == (1u << CHALLENGES_FRESH_START) && run.run.challenge_fresh_start == 2);
    CHECK(!gc_challenges_unplayed(&run));
    gc_challenge_set none = fresh(0);
    CHECK(gc_run_set_challenges(&run, &none, &why) && !run.run.has_challenges && run.run.challenge_flags == 0 && !gc_challenges_unplayed(&run));
    /* Challenge Mode with a set nobody told game-core about stays refused (the callers from before the values) */
    run.run.has_challenges = true;
    CHECK(gc_challenges_unplayed(&run));
    run.run.has_challenges = false;
    /* never after the starters */
    CHECK(gc_run_set_challenges(&run, &f1, &why));
    gc_starter st = bulbasaur();
    CHECK(gc_run_set_starters(&run, &st, 1, &why));
    CHECK(!gc_run_set_challenges(&run, &f2, &why) && run.challenges.value[CHALLENGES_FRESH_START] == 1);
}

static void starters(void)
{
    const char *why = NULL;
    new_run(GAME_MODES_CHALLENGE);
    unlock_natures();
    gc_challenge_set f1 = fresh(1);
    CHECK(gc_run_set_challenges(&run, &f1, &why));
    gc_starter st = bulbasaur();
    /* Fresh Start keeps the neutral natures (Hardy, Docile, Serious, Bashful, Quirky) and no other */
    for (int nat = 0; nat < 25; nat++) {
        new_run(GAME_MODES_CHALLENGE);
        unlock_natures();
        CHECK(gc_run_set_challenges(&run, &f1, &why));
        gc_starter n = bulbasaur();
        n.nature = (uint8_t)nat;
        CHECK(gc_run_set_starters(&run, &n, 1, &why) == (nat % 6 == 0));
        if (nat % 6 != 0) CHECK(!strcmp(why, "starterSelectUiHandler:lockedNature"));
    }
    new_run(GAME_MODES_CHALLENGE);
    unlock_natures();
    CHECK(gc_run_set_challenges(&run, &f1, &why));
    /* the hidden ability is not unlocked under Fresh Start, and no more is a passive */
    gc_starter hidden = bulbasaur();
    hidden.ability_index = 2;
    CHECK(!gc_run_set_starters(&run, &hidden, 1, &why));
    CHECK(gc_run_set_starters(&run, &st, 1, &why));
    const gc_mon *m = &run.party[0];
    CHECK(run.n_party == 1 && m->luck == 0 && !m->b.passive_flag && m->b.ivs[0] == 15 && m->b.ivs[5] == 15);
    CHECK(m->b.tera_type == gc_form(SPECIES_ID_BULBASAUR, 0)->type1);
    CHECK(m->b.n_moves >= 1 && m->b.n_moves <= 4);
    /* a Classic run and a Challenge run without Fresh Start leave the starter as it came */
    new_run(GAME_MODES_CHALLENGE);
    unlock_natures();
    gc_challenge_set zero = fresh(0);
    CHECK(gc_run_set_challenges(&run, &zero, &why));
    CHECK(gc_run_set_starters(&run, &st, 1, &why) && run.party[0].b.ivs[0] == 31);
    new_run(GAME_MODES_CLASSIC);
    unlock_natures();
    CHECK(gc_run_set_starters(&run, &st, 1, &why) && run.party[0].b.ivs[0] == 31);
}

static void party_rule(void)
{
    const char *why = NULL;
    gc_challenge_set f1 = fresh(1), off = fresh(0);
    gc_starter bulb = bulbasaur(), mewtwo = bulbasaur();
    mewtwo.species = SPECIES_ID_MEWTWO;
    CHECK(gc_challenge_starter_valid(&f1, SPECIES_ID_BULBASAUR, 0, false) && !gc_challenge_starter_valid(&f1, SPECIES_ID_MEWTWO, 0, false));
    CHECK(!gc_challenge_starter_valid(&f1, SPECIES_ID_MEWTWO, 0, true));   /* no evolution to rescue it (the soft step proper comes with Single Type) */
    CHECK(gc_challenge_party_ok(&f1, &bulb, 1, &why));
    CHECK(!gc_challenge_party_ok(&f1, &mewtwo, 1, &why));
    gc_starter pair[2] = {bulb, mewtwo};
    CHECK(!gc_challenge_party_ok(&f1, pair, 2, &why) && !strcmp(why, "a starter this challenge does not allow"));
    CHECK(gc_challenge_party_ok(&off, pair, 2, &why));   /* no Fresh Start: every starter is valid */
}

static void ribbons(void)
{
    typedef struct { const char *what; uint8_t v[GC_CHALLENGE_COUNT]; uint64_t want; } rc;
#define V(...) { __VA_ARGS__ }
    static const rc table[] = {
        {"no challenge", V(0), GC_RIBBON_CLASSIC},
        {"Moveset Randomizer: none", V([CHALLENGES_MOVESET_RANDOMIZER] = 1, [CHALLENGES_FRESH_START] = 1), 0},
        {"Fresh Start", V([CHALLENGES_FRESH_START] = 1), GC_RIBBON_CLASSIC | GC_RIBBON_FRESH_START},
        {"Nuzlocke", V([CHALLENGES_FRESH_START] = 2, [CHALLENGES_LIMITED_CATCH] = 1, [CHALLENGES_HARDCORE] = 1),
         GC_RIBBON_CLASSIC | GC_RIBBON_FRESH_START | GC_RIBBON_LIMITED_CATCH | GC_RIBBON_HARDCORE | GC_RIBBON_NUZLOCKE},
        {"Fresh Start and Limited Catch, no Hardcore: no Nuzlocke", V([CHALLENGES_FRESH_START] = 1, [CHALLENGES_LIMITED_CATCH] = 1),
         GC_RIBBON_CLASSIC | GC_RIBBON_FRESH_START | GC_RIBBON_LIMITED_CATCH},
        {"Fresh Start and Hardcore, no Limited Catch: no Nuzlocke", V([CHALLENGES_FRESH_START] = 1, [CHALLENGES_HARDCORE] = 1),
         GC_RIBBON_CLASSIC | GC_RIBBON_FRESH_START | GC_RIBBON_HARDCORE},
        {"Limited Catch and Hardcore, no Fresh Start", V([CHALLENGES_LIMITED_CATCH] = 1, [CHALLENGES_HARDCORE] = 1),
         GC_RIBBON_CLASSIC | GC_RIBBON_LIMITED_CATCH | GC_RIBBON_HARDCORE},
        {"Flip Stat keeps only its own", V([CHALLENGES_FLIP_STAT] = 1, [CHALLENGES_FRESH_START] = 1), GC_RIBBON_FLIP_STATS},
        {"Inverse Battle keeps only its own", V([CHALLENGES_INVERSE_BATTLE] = 1, [CHALLENGES_HARDCORE] = 1), GC_RIBBON_INVERSE},
        {"Passives on all", V([CHALLENGES_PASSIVES] = 2, [CHALLENGES_HARDCORE] = 1), GC_RIBBON_PASSIVE},
        {"Passives on starters", V([CHALLENGES_PASSIVES] = 1), GC_RIBBON_CLASSIC | GC_RIBBON_PASSIVE},
        {"Single Generation 3", V([CHALLENGES_SINGLE_GENERATION] = 3), GC_RIBBON_CLASSIC | (GC_RIBBON_MONO_GEN_1 << 2)},
        {"Single Type 5", V([CHALLENGES_SINGLE_TYPE] = 5), GC_RIBBON_CLASSIC | (GC_RIBBON_MONO_NORMAL << 4)},
        {"Limited Support 3", V([CHALLENGES_LIMITED_SUPPORT] = 3), GC_RIBBON_CLASSIC | GC_RIBBON_NO_HEAL | GC_RIBBON_NO_SHOP | GC_RIBBON_NO_SUPPORT},
    };
    new_run(GAME_MODES_CHALLENGE);
    for (size_t i = 0; i < sizeof table / sizeof table[0]; i++) {
        memcpy(run.challenges.value, table[i].v, GC_CHALLENGE_COUNT);
        if (gc_challenge_ribbon_flags(&run) != table[i].want) { fprintf(stderr, "ribbons: %s: %llx, expected %llx\n", table[i].what, (unsigned long long)gc_challenge_ribbon_flags(&run), (unsigned long long)table[i].want); exit(1); }
        checks++;
    }
    new_run(GAME_MODES_CLASSIC);
    CHECK(gc_challenge_ribbon_flags(&run) == GC_RIBBON_CLASSIC);
}

static void setup_win(const gc_challenge_set *set)
{
    new_run(set ? GAME_MODES_CHALLENGE : GAME_MODES_CLASSIC);
    unlock_natures();
    const char *why;
    if (set) CHECK(gc_run_set_challenges(&run, set, &why));
    gc_starter st = bulbasaur();
    CHECK(gc_run_set_starters(&run, &st, 1, &why));
    run.sys = &sys;
    run.wave = 200;
}

static void win(void)
{
    /* a Classic win, as before */
    setup_win(NULL);
    finish(true);
    CHECK(sys.stats.classic_wins == 1 && sys.dex[1].ribbon_flags == GC_RIBBON_CLASSIC);
    /* a Challenge win counts as a Classic one and gives the challenge's ribbons */
    gc_challenge_set f1 = fresh(1);
    setup_win(&f1);
    finish(true);
    CHECK(sys.stats.classic_wins == 1 && run.terminal_result == 2);
    CHECK(sys.dex[1].ribbon_flags == (GC_RIBBON_CLASSIC | GC_RIBBON_FRESH_START));
    /* a Moveset Randomizer win gives no ribbon and counts as a Classic win, as upstream's awardRibbons (the table below checks the flags) */
    gc_challenge_set mr = only(CHALLENGES_MOVESET_RANDOMIZER, 1);
    setup_win(&mr);
    finish(true);
    CHECK(sys.stats.classic_wins == 1 && run.terminal_result == 2 && sys.dex[1].ribbon_flags == 0);
    /* a win with a challenge flag that no build plays is refused, and never saved */
    setup_win(&f1);
    run.run.challenge_flags |= 1u << CHALLENGES_LOWER_STARTER_POINTS;
    before = sys;
    finish(true);
    CHECK(!memcmp(&sys, &before, sizeof sys) && run.terminal_result == 0 && !gc_run_can_save(&run));
}

static void save(void)
{
    const char *why = NULL;
    gc_challenge_set f2 = fresh(2);
    setup_win(&f2);
    run.wave = 5;
    CHECK(gc_run_can_save(&run));
    size_t n = gc_run_save(&run, saved, sizeof saved);
    CHECK(n > 0 && gc_run_load(&loaded, saved, n, &why));
    CHECK(loaded.run.mode == GAME_MODES_CHALLENGE && loaded.challenges.value[CHALLENGES_FRESH_START] == 2);
    CHECK(loaded.run.has_challenges && loaded.run.challenge_flags == (1u << CHALLENGES_FRESH_START) && loaded.run.challenge_fresh_start == 2);
    CHECK(loaded.load_dropped == 0);
    {
        gc_challenge_set r = fresh(1);
        r.value[CHALLENGES_INVERSE_BATTLE] = 1;
        r.value[CHALLENGES_FLIP_STAT] = 1;
        r.value[CHALLENGES_PASSIVES] = 2;
        setup_win(&r);
        run.wave = 5;
        size_t rn = gc_run_save(&run, mutated, sizeof mutated);
        CHECK(rn > 0 && gc_run_load(&loaded, mutated, rn, &why));
        CHECK(loaded.challenges.value[CHALLENGES_INVERSE_BATTLE] == 1 && loaded.challenges.value[CHALLENGES_FLIP_STAT] == 1 &&
              loaded.challenges.value[CHALLENGES_PASSIVES] == 2 && loaded.run.challenge_passives == 2);
        CHECK(loaded.bt.challenge_flags == loaded.run.challenge_flags && loaded.bt.challenge_passives == 2);
        setup_win(&f2);
        run.wave = 5;
        n = gc_run_save(&run, saved, sizeof saved);
    }
    /* the section is the Challenge Mode's alone: a Classic save has none, a Challenge one must have it */
    size_t at = section_at(saved, n, "challenges");
    CHECK(at != 0);
    /* a value above its maximum, a challenge this build does not play, and a section that lost its row are all refused */
    memcpy(mutated, saved, n); mutated[at + 18 + CHALLENGES_FRESH_START] = 3; reseal(n);
    CHECK(!gc_run_load(&loaded, mutated, n, &why));
    /* the Moveset Randomizer is a played challenge: the section loads, and the run's randomizer reads the loaded value on the loaded seed */
    memcpy(mutated, saved, n); mutated[at + 18 + CHALLENGES_MOVESET_RANDOMIZER] = 2; reseal(n);
    CHECK(gc_run_load(&loaded, mutated, n, &why) && loaded.challenges.value[CHALLENGES_MOVESET_RANDOMIZER] == 2 && gc_moveset_randomizer_value() == 2
          && loaded.run.challenge_moveset_randomizer == 2);
    memcpy(mutated, saved, n); mutated[at + 18 + CHALLENGES_MOVESET_RANDOMIZER] = 3; reseal(n);
    CHECK(!gc_run_load(&loaded, mutated, n, &why));
    memcpy(mutated, saved, n); mutated[at + 18 + CHALLENGES_LOWER_STARTER_POINTS] = 1; reseal(n);
    CHECK(!gc_run_load(&loaded, mutated, n, &why));
    memcpy(mutated, saved, n); p32(mutated + at, hashname("not-challenges")); reseal(n);
    CHECK(!gc_run_load(&loaded, mutated, n, &why));
    /* a Classic save: no section, and the same bytes with a Challenge Mode flag are not a Challenge run */
    setup_win(NULL);
    run.wave = 5;
    n = gc_run_save(&run, saved, sizeof saved);
    CHECK(n > 0 && section_at(saved, n, "challenges") == 0 && gc_run_load(&loaded, saved, n, &why) && loaded.run.mode == GAME_MODES_CLASSIC && !loaded.run.has_challenges);
}

/* ---- the run rules of Limited Support, Hardcore and Limited Catch (game-core/CHALLENGE-VALIDATION.md, "PR 3") ---- */
static void two_starters(const gc_challenge_set *set)
{
    new_run(GAME_MODES_CHALLENGE);
    unlock_natures();
    const char *why;
    CHECK(gc_run_set_challenges(&run, set, &why));
    gc_starter st[2] = {bulbasaur(), bulbasaur()};
    st[1].species = SPECIES_ID_CHARMANDER;
    sys.dex[SPECIES_ID_CHARMANDER].nature_attr = 0x3FFFFFEu;
    if (!gc_run_set_starters(&run, st, 2, &why)) fprintf(stderr, "starters: %s\n", why);
    CHECK(run.n_party == 2);
    run.sys = &sys;
    gc_rq_clear(&run);
}
static int next_phase(void) { gc_rphase p; return gc_rq_next(&gc_int(&run)->rq, &p) ? p.type : -1; }
static int shop_size(int wave)
{
    run.wave = wave;
    gc_rphase p = gc_rp(RP_SELECT_MODIFIER, 0, 0, 0);
    CHECK(!gc_phase_start(&run, &p) && run.screen.kind == GC_SCREEN_REWARD && run.screen.n_options > 0);
    return run.screen.n_shop;
}
static bool has_shop_item(const pr_shop_option *o, int n, int item) { for (int i = 0; i < n; i++) if (o[i].item == item) return true; return false; }

static void run_rules(void)
{
    /* Limited Support: 1 no heal (the shop stays), 2 no shop (the heal stays), 3 neither. Without the heal, the biome's last wave queues a
     * plain reward screen where the PartyHealPhase was; the X0 wave has no shop */
    for (int v = 0; v <= 3; v++) {
        gc_challenge_set set = only(CHALLENGES_LIMITED_SUPPORT, v);
        two_starters(&set);
        const bool heal = v == 0 || v == 2, shop = v <= 1;
        CHECK(run.run.challenge_limited_support == v);
        CHECK(pr_run_get_party_heal_status(&run.run) == heal && pr_run_get_shop_status(&run.run) == shop);
        CHECK((shop_size(12) > 0) == shop);
        run.wave = 10;
        run.party[0].b.hp = 1;
        gc_rq_clear(&run);
        gc_rphase p = gc_rp(RP_SELECT_BIOME, 0, 0, 0);
        CHECK(gc_phase_start(&run, &p));
        /* unshiftNew keeps the order of the calls: the heal (or the screen), then SwitchBiomePhase */
        CHECK(next_phase() == (heal ? RP_PARTY_HEAL : RP_SELECT_MODIFIER));
        CHECK(next_phase() == RP_SWITCH_BIOME);
        CHECK(next_phase() == -1);
        if (!heal) {
            CHECK(shop_size(10) == 0);
            CHECK(run.party[0].b.hp == 1);
        }
        /* a wave that is not a biome's last neither heals nor adds a screen */
        run.wave = 12;
        gc_rq_clear(&run);
        p = gc_rp(RP_SELECT_BIOME, 0, 0, 0);
        if (gc_phase_start(&run, &p)) {
            CHECK(next_phase() == RP_SWITCH_BIOME);
            CHECK(next_phase() == -1);
        }
    }

    /* Hardcore: no revive group in the shop, the party heal leaves a fainted Pokemon fainted (and heals the rest), Revival Blessing is not
     * usable by the player's Pokemon nor callable by any (CallMoveAttrWithBanlist.isMoveAllowed) */
    for (int hardcore = 0; hardcore < 2; hardcore++) {
        gc_challenge_set set = only(CHALLENGES_HARDCORE, hardcore);
        two_starters(&set);
        CHECK(pr_run_prevent_revive(&run.run) == (bool)hardcore);
        pr_shop_option o[PR_SHOP_ITEM_COUNT_];
        const int n = pr_run_get_player_shop_options(&run.run, 199, 1000, o);
        CHECK(n > 0 && !run.run.unported);
        CHECK(has_shop_item(o, n, PR_SHOP_REVIVE) == !hardcore && has_shop_item(o, n, PR_SHOP_MAX_REVIVE) == !hardcore
              && has_shop_item(o, n, PR_SHOP_SACRED_ASH) == !hardcore && has_shop_item(o, n, PR_SHOP_POTION));
        pr_pokemon *a = &run.party[0].b, *b = &run.party[1].b;
        a->hp = 0;
        a->status = STATUS_EFFECT_FAINT;
        b->hp = 1;
        b->status = STATUS_EFFECT_POISON;
        PR_PP_USED(a)[0] = PR_PP_USED(b)[0] = 3;
        pr_sync_moveset_aliases(a);
        pr_sync_moveset_aliases(b);
        gc_rphase heal = gc_rp(RP_PARTY_HEAL, 0, 0, 0);
        run.bt.player_teras_used = 1;
        CHECK(gc_phase_start(&run, &heal));
        CHECK(run.bt.player_teras_used == 0);   /* playerTerasUsed resets either way */
        CHECK(b->hp == b->stats[0] && b->status == STATUS_EFFECT_NONE && PR_PP_USED(b)[0] == 0);
        if (hardcore) CHECK(a->hp == 0 && a->status == STATUS_EFFECT_FAINT && PR_PP_USED(a)[0] == 3);
        else CHECK(a->hp == a->stats[0] && a->status == STATUS_EFFECT_NONE && PR_PP_USED(a)[0] == 0);

        CHECK(pr_challenge_move_allowed(&run.bt, MOVE_ID_REVIVAL_BLESSING) == !hardcore && pr_challenge_move_allowed(&run.bt, MOVE_ID_TACKLE));
        PR_MOVES(b)[0] = MOVE_ID_REVIVAL_BLESSING;
        pr_sync_moveset_aliases(b);
        pr_msg why = {0};
        CHECK(pr_move_usable(&run.bt, b, 0, false, true, &why) == !hardcore);
        if (hardcore) CHECK(why.key && !strcmp(why.key, "battle:moveCannotUseChallenge"));
        b->is_player = false;   /* the enemy's Pokemon: PokemonMove.isUsable asks the challenge only for the player's */
        CHECK(pr_move_usable(&run.bt, b, 0, false, true, &why));
        b->is_player = true;
        /* Copycat: the last move, unless the challenge bars it */
        const pr_move *cc = &pr_moves[MOVE_ID_COPYCAT];
        const pr_attr *copy = NULL;
        for (unsigned i = 0; i < cc->nattr; i++) if (pr_attrs[cc->attr0 + i].cls == PR_AC_CopyMoveAttr) copy = &pr_attrs[cc->attr0 + i];
        CHECK(copy);
        run.bt.last_move = MOVE_ID_REVIVAL_BLESSING;
        CHECK(pr_call_move_get(&run.bt, NULL, MOVE_ID_COPYCAT, copy, b, NULL) == (hardcore ? MOVE_ID_NONE : MOVE_ID_REVIVAL_BLESSING));
    }
}

/* ---- Single Type (game-core/CHALLENGE-VALIDATION.md, "PR 4a"): the admission, the party rule's soft step, isAllowedInChallenge in battle,
 * TurnInitPhase's switch of an illegal Pokemon, the party screen's refusal and the win's ribbons ---- */
/* the text of the events drained since the last clear: game-core's own messages and battle-core's */
static const char *seen[512];
static int n_seen;
static void drain_all(void)
{
    gc_event e;
    while (gc_run_next_event(&run, &e)) {
        if (e.kind == GC_EV_MESSAGE && e.msg.key && n_seen < 512) seen[n_seen++] = e.msg.key;
        if (e.kind == GC_EV_BATTLE)
            for (int i = 0; i < e.b; i++) {
                const pr_event *be = &run.battle_events[e.a + i];
                if (be->type == PR_EV_TEXT && be->msg.key && n_seen < 512) seen[n_seen++] = be->msg.key;
            }
    }
}
static int texts(const char *key) { int n = 0; for (int i = 0; i < n_seen; i++) n += !strcmp(seen[i], key); return n; }
static bool try_choose(uint8_t kind, int a, const char **why)
{
    gc_choice c = {kind, (int16_t)a, -1, 0};
    const bool ok = gc_run_choose(&run, &c, why);
    drain_all();
    return ok;
}
static void set_only_move(pr_pokemon *p, int move) { p->moves[0] = (uint16_t)move; p->n_moves = 1; p->pp_used[0] = 0; pr_sync_moveset_aliases(p); }

/* wave 1 of a Single Type Fire run with Charmander, Cyndaquil and Torchic, a single wild battle; the foe only Splashes and does not faint */
static void fire_run(void)
{
    const char *why = NULL;
    gc_challenge_set fire = only(CHALLENGES_SINGLE_TYPE, POKEMON_TYPE_FIRE + 1);
    for (int attempt = 0;; attempt++) {
        CHECK(attempt < 64);
        char seed[48];
        snprintf(seed, sizeof seed, "single-type-%d", attempt);
        gc_system_init_defaults(&sys);
        gc_run_new(&run, GAME_MODES_CHALLENGE, seed, 777);
        run.sys = &sys;
        sys.dex[SPECIES_ID_CHARMANDER].nature_attr = sys.dex[SPECIES_ID_CYNDAQUIL].nature_attr = sys.dex[SPECIES_ID_TORCHIC].nature_attr = 0x3FFFFFEu;
        CHECK(gc_run_set_challenges(&run, &fire, &why));
        gc_starter st[3] = {bulbasaur(), bulbasaur(), bulbasaur()};
        st[0].species = SPECIES_ID_CHARMANDER;
        st[1].species = SPECIES_ID_CYNDAQUIL;
        st[2].species = SPECIES_ID_TORCHIC;
        if (!gc_run_set_starters(&run, st, 3, &why)) { fprintf(stderr, "starters: %s\n", why); exit(1); }
        drain_all();
        if (run.battle_type == BATTLE_TYPE_WILD && run.n_enemy == 1 && !run.bt.double_battle && run.screen.kind == GC_SCREEN_COMMAND) break;
    }
    pr_pokemon *foe = run.bt.field[2];
    set_only_move(foe, MOVE_ID_SPLASH);
    foe->stats[STAT_HP] = 100000; foe->hp = foe->stats[STAT_HP];
    foe->custom_ability = ABILITY_ID_BALL_FETCH; foe->ability_override = -1; pr_refresh_ability(foe);
    for (int i = 0; i < run.n_party; i++) set_only_move(&run.party[i].b, MOVE_ID_SPLASH);
}
static int party_index(const pr_pokemon *p) { for (int i = 0; i < run.n_party; i++) if (&run.party[i].b == p) return i; return -1; }

static void single_type(void)
{
    const char *why = NULL;
    /* the admission: Single Type is played; the values reach the battle */
    new_run(GAME_MODES_CHALLENGE);
    gc_challenge_set fire = only(CHALLENGES_SINGLE_TYPE, POKEMON_TYPE_FIRE + 1);
    CHECK(gc_run_set_challenges(&run, &fire, &why) && !gc_challenges_unplayed(&run));
    CHECK(run.bt.challenge_type == POKEMON_TYPE_FIRE + 1 && (run.bt.challenge_flags & (1u << CHALLENGES_SINGLE_TYPE)) && run.bt.challenge_generation == 0);

    /* the party rule (checkStarterValidForChallenge): Flying. Pidgey is valid, Charmander only through Charizard (soft), Bulbasaur not at all.
     * A party of soft-valid members alone is invalidParty */
    gc_challenge_set fly = only(CHALLENGES_SINGLE_TYPE, POKEMON_TYPE_FLYING + 1), dragon = only(CHALLENGES_SINGLE_TYPE, POKEMON_TYPE_DRAGON + 1);
    gc_starter pidgey = bulbasaur(), charm = bulbasaur(), bulb = bulbasaur();
    pidgey.species = SPECIES_ID_PIDGEY;
    charm.species = SPECIES_ID_CHARMANDER;
    CHECK(gc_challenge_starter_valid(&fly, SPECIES_ID_PIDGEY, 0, false));
    CHECK(!gc_challenge_starter_valid(&fly, SPECIES_ID_CHARMANDER, 0, false) && gc_challenge_starter_valid(&fly, SPECIES_ID_CHARMANDER, 0, true));
    CHECK(!gc_challenge_starter_valid(&fly, SPECIES_ID_BULBASAUR, 0, true));
    /* Dragon: only Mega Charizard X (an item form change of Charizard) is of it */
    CHECK(!gc_challenge_starter_valid(&dragon, SPECIES_ID_CHARIZARD, 0, false) && gc_challenge_starter_valid(&dragon, SPECIES_ID_CHARMANDER, 0, true));
    CHECK(!gc_challenge_party_ok(&fly, &charm, 1, &why) && !strcmp(why, "starterSelectUiHandler:invalidParty"));
    gc_starter pc[2] = {charm, pidgey};
    CHECK(gc_challenge_party_ok(&fly, pc, 2, &why));
    CHECK(!gc_challenge_party_ok(&fly, &bulb, 1, &why) && !strcmp(why, "a starter this challenge does not allow"));

    /* isAllowedInChallenge: the player's Pokemon only, its types without the tera type, Castform as Normal */
    fire_run();
    pr_pokemon *lead = run.bt.field[0], *foe = run.bt.field[2];
    pr_pokemon *cynda = &run.party[1].b;
    CHECK(lead && lead->species == SPECIES_ID_CHARMANDER && cynda->species == SPECIES_ID_CYNDAQUIL);
    CHECK(pr_challenge_allowed(&run.bt, lead) && pr_allowed_in_battle(&run.bt, lead));
    foe->species = SPECIES_ID_SQUIRTLE;
    CHECK(pr_challenge_allowed(&run.bt, foe));
    lead->tera_type = POKEMON_TYPE_WATER; lead->terastallized = true;
    CHECK(pr_challenge_allowed(&run.bt, lead));
    lead->terastallized = false;
    static pr_battle normal;
    normal = run.bt;
    normal.challenge_type = POKEMON_TYPE_NORMAL + 1;
    pr_pokemon castform = *cynda;
    castform.species = SPECIES_ID_CASTFORM; castform.form = 1;   /* the sunny form: Fire */
    CHECK(pr_challenge_allowed(&normal, &castform) && pr_challenge_allowed(&run.bt, &castform) && !pr_challenge_allowed(&normal, cynda));
    cynda->hp = 0;
    CHECK(pr_challenge_allowed(&run.bt, cynda) && !pr_allowed_in_battle(&run.bt, cynda));
    cynda->hp = cynda->stats[STAT_HP];

    /* TurnInitPhase: the lead is now a Water Pokemon. The turn ends, the next one starts with challenges:illegalEvolution, the lead leaves the
     * field and the party screen asks for Cyndaquil (allowed 1 >= the battler count 1); the illegal lead itself is refused (cantBeUsed) */
    lead->species = SPECIES_ID_SQUIRTLE;
    run.party[2].b.species = SPECIES_ID_SQUIRTLE;   /* a barred member on the bench too: the switch screen does not offer it */
    CHECK(!pr_challenge_allowed(&run.bt, lead));
    n_seen = 0;
    CHECK(try_choose(GC_CH_FIGHT, 0, &why));
    CHECK(texts("challenges:illegalEvolution") == 1);
    CHECK(run.screen.kind == GC_SCREEN_SWITCH && !lead->on_field);
    CHECK(!try_choose(GC_CH_PICK, party_index(lead), &why) && !strcmp(why, "partyUiHandler:cantBeUsed"));
    CHECK(!run.screen.pick_ok[2] && run.screen.pick_ok[1]);
    CHECK(!try_choose(GC_CH_PICK, 2, &why) && !strcmp(why, "partyUiHandler:cantBeUsed"));
    CHECK(try_choose(GC_CH_PICK, 1, &why));
    CHECK(run.bt.field[0] == cynda && cynda->on_field && run.screen.kind == GC_SCREEN_COMMAND);
    /* the command screen's switch refuses it as well */
    CHECK(!try_choose(GC_CH_POKEMON, party_index(lead), &why) && !strcmp(why, "partyUiHandler:cantBeUsed"));
    n_seen = 0;
    const bool fought = try_choose(GC_CH_FIGHT, 0, &why);
    if (!fought || run.screen.kind != GC_SCREEN_COMMAND) fprintf(stderr, "next turn: %d %s screen %d\n", fought, fought ? "" : why, run.screen.kind);
    CHECK(fought && run.screen.kind == GC_SCREEN_COMMAND && texts("challenges:illegalEvolution") == 0 && run.bt.field[0] == cynda);

    /* no Pokemon left that the challenge allows: clearPhaseQueue, then GameOverPhase. The clear drops the illegalEvolution message queued just
     * before it (the pinned upstream's headless run shows TurnInitPhase then GameOverPhase, no MessagePhase) */
    fire_run();
    for (int i = 0; i < 3; i++) run.party[i].b.species = SPECIES_ID_SQUIRTLE;
    n_seen = 0;
    CHECK(try_choose(GC_CH_FIGHT, 0, &why));
    CHECK(texts("challenges:illegalEvolution") == 0);
    CHECK(run.screen.kind == GC_SCREEN_GAME_OVER);

    /* the win's ribbons: only the members the challenge allows (POKEMON_IN_BATTLE), so not one that became Water */
    fire_run();
    run.party[1].b.species = SPECIES_ID_SQUIRTLE;
    run.wave = 200;
    finish(true);
    CHECK(run.terminal_result == 2);
    CHECK(sys.dex[SPECIES_ID_CHARMANDER].ribbon_flags == (GC_RIBBON_CLASSIC | (GC_RIBBON_MONO_NORMAL << POKEMON_TYPE_FIRE)));
    CHECK(sys.dex[SPECIES_ID_SQUIRTLE].ribbon_flags == 0 && sys.dex[SPECIES_ID_CYNDAQUIL].ribbon_flags == 0);
    CHECK(sys.dex[SPECIES_ID_TORCHIC].ribbon_flags == (GC_RIBBON_CLASSIC | (GC_RIBBON_MONO_NORMAL << POKEMON_TYPE_FIRE)));
}

/* ---------------------------------------------------------------- Single Generation (PR 4b) */
/* a run of `set` (Classic when NULL) that gc_new_battle takes to `wave`, the evil team's rolls pinned (gender roll 1: not female, no double) */
static void sg_wave(const gc_challenge_set *set, int wave, int gender_roll)
{
    const char *why = NULL;
    new_run(set ? GAME_MODES_CHALLENGE : GAME_MODES_CLASSIC);
    if (set) CHECK(gc_run_set_challenges(&run, set, &why));
    gc_starter st = bulbasaur();
    st.moves[0] = MOVE_ID_TACKLE;
    gc_mon_new_player(&run, &run.party[0], &st, 100);
    run.party_order[0] = 0;
    run.n_party = 1;
    run.n_items = 0;
    run.biome = BIOME_ID_TOWN;
    run.battle_type = BATTLE_TYPE_WILD;
    gc_items_to_battle(&run);
    gc_rq_reset(&gc_int(&run)->rq);
    run.wave = wave - 1;
    run.in_battle = true;
    gc_int(&run)->evil_roll_pinned = true;
    gc_int(&run)->evil_roll[0] = (uint8_t)gender_roll;
    gc_int(&run)->evil_roll[1] = 1;
    gc_new_battle(&run);
    CHECK(run.wave == wave && run.battle_type == BATTLE_TYPE_TRAINER);
}
static gc_challenge_set gen_set(int g) { return only(CHALLENGES_SINGLE_GENERATION, g); }
static bool sg_is(int g, int wave, int a, int b) { gc_challenge_set s = gen_set(g); sg_wave(&s, wave, 1); return run.trainer_type == a || run.trainer_type == b; }

/* `n` draws of randSeedItem over two (Phaser RND.pick) on a copy of r */
static pr_rng picks(pr_rng r, int n) { for (int i = 0; i < n; i++) pr_rng_integer_in_range(&r, 0, 1); return r; }
static bool same_rng(const pr_rng *a, const pr_rng *b) { return !memcmp(a, b, sizeof *a); }

static void single_gen(void)
{
    const char *why = NULL;
    /* admitted: the value reaches run-core and the battle, and the run counts as played */
    new_run(GAME_MODES_CHALLENGE);
    gc_challenge_set g1 = gen_set(1);
    CHECK(gc_run_set_challenges(&run, &g1, &why) && !gc_challenges_unplayed(&run));
    CHECK(run.run.challenge_generation == 1 && run.bt.challenge_generation == 1 && (run.bt.challenge_flags & (1u << CHALLENGES_SINGLE_GENERATION)));

    /* applyFixedBattle: the generation's evil team (every fight of a run is the same team) */
    CHECK(sg_is(1, 35, TRAINER_TYPE_ROCKET_GRUNT, -1) && sg_is(1, 62, TRAINER_TYPE_ROCKET_GRUNT, -1) && sg_is(1, 112, TRAINER_TYPE_ROCKET_GRUNT, -1));
    CHECK(sg_is(1, 66, TRAINER_TYPE_PETREL, -1) && sg_is(1, 114, TRAINER_TYPE_PROTON, -1));
    CHECK(sg_is(1, 164, TRAINER_TYPE_ARCHER, TRAINER_TYPE_ARIANA));
    CHECK(sg_is(1, 115, TRAINER_TYPE_ROCKET_BOSS_GIOVANNI_1, -1) && sg_is(2, 165, TRAINER_TYPE_ROCKET_BOSS_GIOVANNI_2, -1));
    CHECK(sg_is(3, 35, TRAINER_TYPE_MAGMA_GRUNT, TRAINER_TYPE_AQUA_GRUNT) && sg_is(3, 115, TRAINER_TYPE_MAXIE, TRAINER_TYPE_ARCHIE));
    CHECK(sg_is(4, 66, TRAINER_TYPE_JUPITER, TRAINER_TYPE_MARS) || sg_is(4, 66, TRAINER_TYPE_SATURN, -1));
    CHECK(sg_is(5, 114, TRAINER_TYPE_ZINZOLIN, -1) && sg_is(6, 164, TRAINER_TYPE_XEROSIC, -1) && sg_is(7, 165, TRAINER_TYPE_LUSAMINE_2, TRAINER_TYPE_GUZMA_2));
    CHECK(sg_is(8, 115, TRAINER_TYPE_ROSE, -1) && sg_is(9, 35, TRAINER_TYPE_STAR_GRUNT, -1) && sg_is(9, 165, TRAINER_TYPE_PENNY_2, -1));
    /* the Elite Four and the Champion of the generation */
    CHECK(sg_is(4, 182, TRAINER_TYPE_AARON, -1) && sg_is(4, 184, TRAINER_TYPE_BERTHA, -1) && sg_is(4, 186, TRAINER_TYPE_FLINT, -1));
    CHECK(sg_is(4, 188, TRAINER_TYPE_LUCIAN, -1) && sg_is(4, 190, TRAINER_TYPE_CYNTHIA, -1) && sg_is(1, 184, TRAINER_TYPE_BRUNO, -1));
    CHECK(sg_is(7, 182, TRAINER_TYPE_HALA, TRAINER_TYPE_MOLAYNE) && sg_is(8, 186, TRAINER_TYPE_BEA_ELITE, TRAINER_TYPE_ALLISTER_ELITE));
    CHECK(sg_is(9, 190, TRAINER_TYPE_GEETA, TRAINER_TYPE_NEMONA) && sg_is(9, 188, TRAINER_TYPE_HASSEL, -1));
    /* a boss rolls a gender under Single Generation (getRandomTrainerFunc(list, true)), never in Classic */
    gc_challenge_set g8 = gen_set(8);
    sg_wave(&g8, 115, 0);
    CHECK(run.trainer_type == TRAINER_TYPE_ROSE && run.trainer_variant == TRAINER_VARIANT_FEMALE);
    sg_wave(&g8, 115, 1);
    CHECK(run.trainer_type == TRAINER_TYPE_ROSE && run.trainer_variant == TRAINER_VARIANT_DEFAULT);   /* the roll is the caller's, 1 = not female */
    sg_wave(NULL, 115, 0);
    CHECK(run.trainer_variant == TRAINER_VARIANT_DEFAULT);
    /* value 0 (Challenge Mode without it) and Classic keep the Classic trainers: the same run seed gives the same one */
    gc_challenge_set g0 = gen_set(0);
    sg_wave(NULL, 182, 1);
    const int classic_e4 = run.trainer_type;
    sg_wave(&g0, 182, 1);
    CHECK(run.trainer_type == classic_e4);

    /* newBattle's getFixedBattle: the Champion list's six randSeedItem draws on the scene's RNG, before anything else of the battle (a fixed
     * trainer battle draws nothing more on it in run-core), at 182 two, at 184 none; Classic none */
    const int waves[3] = {190, 182, 184}, draws[3] = {6, 2, 0};
    for (int k = 0; k < 3; k++) {
        for (int g = 0; g <= 9; g += 9) {
            gc_challenge_set s = gen_set(g ? g : 1);
            sg_wave(g ? &s : NULL, waves[k], 1);
            pr_run copy = run.run;
            pr_run_reset_seed(&copy, waves[k]);
            const pr_rng expect = picks(copy.rng, g ? draws[k] : 0);
            pr_new_battle_ctx ctx;
            memset(&ctx, 0, sizeof ctx);
            ctx.enable_fixed_rivals = ctx.enable_gym_e4 = ctx.enable_evil_grunts = ctx.enable_evil_bosses = true;
            pr_new_battle nb;
            CHECK(pr_run_new_battle(&copy, waves[k], &ctx, &nb) == 0 && same_rng(&copy.rng, &expect));
        }
    }

    /* VictoryPhase at the last Pokemon of the Elite Four: getFixedBattle again (182 two draws, 186 one, 184 none), once per battle, on the battle's RNG */
    const int vwaves[4] = {182, 186, 184, 190}, vdraws[4] = {2, 1, 0, 0};   /* 190: its wave ends in 0, no SelectModifierPhase there */
    for (int k = 0; k < 4; k++) {
        gc_challenge_set s = gen_set(3);
        sg_wave(&s, vwaves[k], 1);
        for (int i = 0; i < run.n_enemy; i++) run.enemy[i].b.hp = 0;
        pr_rng_integer_in_range(&run.bt.rng, 0, 1);   /* the battle's RNG has moved on from the run's copy */
        const pr_rng before = run.bt.rng;
        gc_rphase v = gc_rp(RP_VICTORY, -1, 0, 0);
        CHECK(gc_phase_start(&run, &v));
        pr_rng expect = picks(before, vdraws[k]);
        CHECK(same_rng(&run.bt.rng, &expect));
        CHECK(gc_phase_start(&run, &v) && same_rng(&run.bt.rng, &expect));   /* the double KO's second VictoryPhase */
    }
    /* not before the last one is down, and not in Classic */
    sg_wave(NULL, 182, 1);
    for (int i = 0; i < run.n_enemy; i++) run.enemy[i].b.hp = 0;
    pr_rng before = run.bt.rng;
    gc_rphase v = gc_rp(RP_VICTORY, -1, 0, 0);
    CHECK(gc_phase_start(&run, &v) && same_rng(&run.bt.rng, &before));
    gc_challenge_set s7 = gen_set(7);
    sg_wave(&s7, 182, 1);
    before = run.bt.rng;
    CHECK(gc_phase_start(&run, &v) && same_rng(&run.bt.rng, &before));

    /* SelectBiomePhase after the Champion without the party heal (Limited Support 1): getFixedBattle(190), six draws; with the heal none */
    for (int ls = 1; ls <= 2; ls++) {
        gc_challenge_set s = gen_set(2);
        s.value[CHALLENGES_LIMITED_SUPPORT] = (uint8_t)ls;
        sg_wave(&s, 190, 1);
        run.in_battle = false;
        gc_rq_reset(&gc_int(&run)->rq);
        run.screen.kind = GC_SCREEN_BIOME;
        run.screen.n_biomes = 1;
        run.screen.biomes[0] = BIOME_ID_PLAINS;
        before = run.run.rng;
        gc_rphase b = gc_rp(RP_SELECT_BIOME, 0, 0, 0);
        gc_choice c;
        memset(&c, 0, sizeof c);
        c.kind = GC_CH_BIOME;
        bool ok = false;
        CHECK(gc_phase_choose(&run, &b, &c, &why, &ok) && ok);
        pr_rng expect = picks(before, ls == 1 ? 6 : 0);
        CHECK(same_rng(&run.run.rng, &expect));
    }
}

/* ---- the Moveset Randomizer's rules (tests/moveset_randomizer_diff_test.c replays upstream's; this is the part it does not see) ---- */
static void randomizer_run(const char *seed, int value, int fresh_start)
{
    gc_system_init_defaults(&sys);
    gc_run_new(&run, GAME_MODES_CHALLENGE, seed, 777);
    run.sys = &sys;
    gc_challenge_set set;
    memset(&set, 0, sizeof set);
    set.value[CHALLENGES_MOVESET_RANDOMIZER] = (uint8_t)value;
    set.value[CHALLENGES_FRESH_START] = (uint8_t)fresh_start;
    const char *why = NULL;
    if (value || fresh_start) CHECK(gc_run_set_challenges(&run, &set, &why));   /* the real admission (it is played now) */
}
/* a one-starter party made as SelectStarterPhase.initBattle makes it, with the handed moves left empty */
static const gc_mon *one_starter(int species)
{
    gc_starter st = {.species = (uint16_t)species, .tera_type = -1};
    memset(st.ivs, 31, 6);
    gc_starters_build_party(&run, &st, 1);
    return &run.party[run.party_order[0]];
}
static bool has_attack(const pr_pokemon *p) { for (int i = 0; i < p->n_moves; i++) if (pr_move_is_attack(p->moves[i])) return true; return false; }

static void moveset_randomizer(void)
{
    static gc_learn_row a[768], b[768];
    /* validMoveIds: ascending, without NONE, SPLASH, HOLD_HANDS, STRUGGLE and the unimplemented */
    int count;
    const uint16_t *ids = gc_moveset_randomizer_moves(&count);
    CHECK(count > 800 && count < PR_MOVE_COUNT);
    for (int i = 0; i < count; i++) {
        CHECK(i == 0 || ids[i] > ids[i - 1]);
        CHECK(ids[i] != MOVE_ID_NONE && ids[i] != MOVE_ID_SPLASH && ids[i] != MOVE_ID_HOLD_HANDS && ids[i] != MOVE_ID_STRUGGLE && !pr_moves[ids[i]].unimplemented);
    }

    /* off: the species' own learnset, and a new run clears what the last one set */
    randomizer_run("randomizer-a", 0, 0);
    const int plain = gc_species_level_moves(SPECIES_ID_BULBASAUR, 0, a, 768);
    const pr_species *bulb = gc_species(SPECIES_ID_BULBASAUR);
    CHECK(plain == bulb->level_moves.n && gc_moveset_randomizer_value() == 0);
    for (int i = 0; i < plain; i++) CHECK(a[i].move == bulb->level_moves.v[i].move && a[i].level == bulb->level_moves.v[i].level);

    /* on: the levels stay, every move is a valid one and most are different; a value of 2 changes nothing here (it is the evolutions'), and the same
     * seed gives the same learnset */
    randomizer_run("randomizer-a", 1, 0);
    CHECK(gc_moveset_randomizer_value() == 1 && run.run.challenge_moveset_randomizer == 1);
    CHECK(gc_species_level_moves(SPECIES_ID_BULBASAUR, 0, a, 768) == plain);
    int same = 0;
    for (int i = 0; i < plain; i++) {
        CHECK(a[i].level == bulb->level_moves.v[i].level);
        bool valid = false;
        for (int k = 0; k < count; k++) valid |= ids[k] == a[i].move;
        CHECK(valid);
        same += a[i].move == bulb->level_moves.v[i].move;
    }
    CHECK(same < plain / 2);
    randomizer_run("randomizer-a", 2, 0);
    CHECK(gc_species_level_moves(SPECIES_ID_BULBASAUR, 0, b, 768) == plain && !memcmp(a, b, sizeof(gc_learn_row) * (size_t)plain));
    randomizer_run("randomizer-b", 1, 0);
    CHECK(gc_species_level_moves(SPECIES_ID_BULBASAUR, 0, b, 768) == plain && memcmp(a, b, sizeof(gc_learn_row) * (size_t)plain));
    /* a line shares its first stage's offset only through the root: Ivysaur's moves are not Bulbasaur's, and a move learned twice at the
     * same species is rolled once per (level, move) pair */
    CHECK(gc_species_level_moves(SPECIES_ID_IVYSAUR, 0, a, 768) > 0);
    /* Smeargle: its Sketches at different levels do not all become the same move */
    CHECK(gc_species_level_moves(SPECIES_ID_SMEARGLE, 0, a, 768) > 4);
    bool different = false;
    for (int i = 1; i < 6; i++) different |= a[i].move != a[0].move;
    CHECK(different);
    gc_run_new(&run, GAME_MODES_CLASSIC, "randomizer-c", 777);
    CHECK(gc_moveset_randomizer_value() == 0);

    /* the starter: the first three level 1-5 moves of the randomized learnset, and a STAB move of the species' first type when none of them
     * attacks (the table is upstream's getFallbackStabMove); with Fresh Start on the starter is Fresh Start's alone */
    static const struct { int species, stab; } stab[] = {{SPECIES_ID_BULBASAUR, MOVE_ID_LEAFAGE}, {SPECIES_ID_CHARMANDER, MOVE_ID_EMBER},
        {SPECIES_ID_SQUIRTLE, MOVE_ID_WATER_GUN}, {SPECIES_ID_PIKACHU, MOVE_ID_THUNDER_SHOCK}, {SPECIES_ID_RATTATA, MOVE_ID_POUND},
        {SPECIES_ID_GASTLY, MOVE_ID_LICK}, {SPECIES_ID_MACHOP, MOVE_ID_ROCK_SMASH}};
    int fallbacks = 0;
    for (int seed = 0; seed < 400; seed++) {
        char name[32];
        snprintf(name, sizeof name, "randomizer-s%d", seed);
        for (size_t t = 0; t < sizeof stab / sizeof stab[0]; t++) {
            randomizer_run(name, 1 + seed % 2, 0);
            const gc_mon *m = one_starter(stab[t].species);
            static gc_learn_row rows[128];
            const int n = gc_level_moves(m, 1, false, false, false, rows, 128);
            int first = n < 3 ? n : 3;
            bool attack = false;
            for (int i = 0; i < first; i++) attack |= pr_move_is_attack(rows[i].move);
            CHECK(m->b.n_moves == first + (attack ? 0 : 1));
            for (int i = 0; i < first; i++) CHECK(m->b.moves[i] == rows[i].move);
            if (!attack) { CHECK(m->b.moves[first] == stab[t].stab); fallbacks++; }
            CHECK(has_attack(&m->b));
        }
    }
    CHECK(fallbacks > 10);
    /* Fresh Start first: with both on, applyChallenges stops at Fresh Start, so the moves are Fresh Start's (the randomized level 1-5 moves, in
     * learnset order, no STAB fallback) */
    randomizer_run("randomizer-f", 1, 1);
    const gc_mon *fm = one_starter(SPECIES_ID_BULBASAUR);
    static gc_learn_row frows[128];
    const int fn = gc_species_level_moves(SPECIES_ID_BULBASAUR, 0, frows, 128);
    int k = 0;
    for (int i = 0; i < fn && k < 4; i++) if (frows[i].level >= 1 && frows[i].level <= 5) CHECK(fm->b.moves[k++] == frows[i].move);
    CHECK(fm->b.n_moves == k);

    /* the Memory Mushroom's egg moves: gone with the randomizer (and with Fresh Start), kept otherwise */
    randomizer_run("randomizer-e", 1, 0);
    one_starter(SPECIES_ID_BULBASAUR);
    CHECK(!gc_reward_ctx(&run)->party[0].egg_relearn_allowed);
    randomizer_run("randomizer-e", 0, 1);
    one_starter(SPECIES_ID_BULBASAUR);
    CHECK(!gc_reward_ctx(&run)->party[0].egg_relearn_allowed);
    randomizer_run("randomizer-e", 0, 0);
    one_starter(SPECIES_ID_BULBASAUR);
    CHECK(gc_reward_ctx(&run)->party[0].egg_relearn_allowed);

    /* the wave 200 Eternatus: four Metronomes with the randomizer, the fixed set on any other wave or without it */
    for (int value = 0; value <= 1; value++)
        for (int wave = 199; wave <= 200; wave++) {
            randomizer_run("randomizer-t", value, 0);
            pr_enemy_gen_ctx ctx;
            pr_enemy_gen out;
            memset(&ctx, 0, sizeof ctx);
            memset(&out, 0, sizeof out);
            ctx.species = SPECIES_ID_ETERNATUS;
            ctx.level = 200;
            ctx.wave = wave;
            ctx.biome = BIOME_ID_END;
            ctx.battle_type = BATTLE_TYPE_WILD;
            ctx.trainer_type = -1;
            ctx.boss = true;
            run.run.wave_seed = run.run.seed;
            CHECK(pr_run_enemy_pokemon_base(&run.run, &ctx, &out) == 0);
            for (int i = 0; i < 4; i++) {
                if (value && wave == 200) CHECK(out.moveset[i] == MOVE_ID_METRONOME);
                else CHECK(out.moveset[i] != MOVE_ID_METRONOME && out.moveset[i] != 0);
            }
        }
}

/* applyPlayerTMCompatibility / applyEnemyTMCompatibility: the first `count` of randSeedShuffle(the global TM list), rolled on the run seed at 500 * species.
 * The differential (tools/msrdiff.sh) compares the lists; this is what it cannot: the one-entry cache must follow the run and the species */
static void tm_shuffles(void)
{
    static uint16_t a[PR_REWARD_MAX_TM_SET], b[PR_REWARD_MAX_TM_SET], c[PR_REWARD_MAX_TM_SET];
    randomizer_run("tm-a", 1, 0);
    CHECK(gc_moveset_randomizer_tms(SPECIES_ID_PIKACHU, 40, a) == 40);
    for (int i = 0; i < 40; i++) {
        CHECK(a[i] > 0 && a[i] < PR_MOVE_COUNT && pr_tm_tier[a[i]] >= 0);   /* a TM of tmPoolTiers */
        for (int k = 0; k < i; k++) CHECK(a[k] != a[i]);                    /* a permutation's prefix: no move twice */
    }
    CHECK(gc_moveset_randomizer_tms(SPECIES_ID_PIKACHU, 40, b) == 40 && !memcmp(a, b, 40 * sizeof a[0]));   /* asked again (the cache): the same list */
    CHECK(gc_moveset_randomizer_tms(SPECIES_ID_PIKACHU, 12, b) == 12 && !memcmp(a, b, 12 * sizeof a[0]));   /* a shorter list is its prefix */
    CHECK(gc_moveset_randomizer_tms(SPECIES_ID_RATTATA, 40, c) == 40 && memcmp(a, c, 40 * sizeof a[0]));    /* another species: its own shuffle */
    CHECK(gc_moveset_randomizer_tms(SPECIES_ID_PIKACHU, 40, b) == 40 && !memcmp(a, b, 40 * sizeof a[0]));   /* and back to the first */
    randomizer_run("tm-b", 1, 0);
    CHECK(gc_moveset_randomizer_tms(SPECIES_ID_PIKACHU, 40, b) == 40 && memcmp(a, b, 40 * sizeof a[0]));    /* another run's seed: another list, not the cached one */
    randomizer_run("tm-a", 2, 0);
    CHECK(gc_moveset_randomizer_tms(SPECIES_ID_PIKACHU, 40, b) == 40 && !memcmp(a, b, 40 * sizeof a[0]));   /* the first run's seed again: its list again */
    int total = 0;
    CHECK(gc_moveset_randomizer_tms(SPECIES_ID_PIKACHU, PR_REWARD_MAX_TM_SET, b) == (total = gc_moveset_randomizer_tms(SPECIES_ID_PIKACHU, PR_REWARD_MAX_TM_SET, c)) && total > 100 && total < PR_REWARD_MAX_TM_SET);
    CHECK(!memcmp(a, b, 40 * sizeof a[0]));   /* a count above the list's length is the whole list, and still the same shuffle */

    /* a party member: as many TMs as its own list, all from the shuffled one, the screens' and the teaching filters agreeing with it */
    randomizer_run("tm-a", 0, 0);
    const gc_mon *plain = one_starter(SPECIES_ID_PIKACHU);
    static uint16_t own[PR_REWARD_MAX_TM_SET], mixed[PR_REWARD_MAX_TM_SET];
    const int n_own = gc_mon_compatible_tms(plain, own, PR_REWARD_MAX_TM_SET);
    CHECK(n_own > 20);
    for (int i = 0; i < n_own; i++) CHECK(gc_can_learn_move(plain, own[i]));
    randomizer_run("tm-a", 1, 0);
    const gc_mon *m = one_starter(SPECIES_ID_PIKACHU);
    const int n_mixed = gc_mon_compatible_tms(m, mixed, PR_REWARD_MAX_TM_SET);
    CHECK(n_mixed == n_own);
    CHECK(!memcmp(mixed, a, (size_t)(n_own < 40 ? n_own : 40) * sizeof a[0]));   /* its TMs are the species' shuffled list's first n */
    CHECK(memcmp(mixed, own, (size_t)n_own * sizeof own[0]));                     /* not the list the species has without the randomizer */
    for (int i = 0; i < n_mixed; i++) CHECK(gc_can_learn_move(m, mixed[i]) && gc_mon_tm_state(m, mixed[i]) >= 1);
    int dropped = 0;
    for (int i = 0; i < n_own; i++) {
        bool in_mixed = false;
        for (int k = 0; k < n_mixed; k++) in_mixed |= mixed[k] == own[i];
        if (!in_mixed) { dropped++; CHECK(gc_mon_tm_state(m, own[i]) != 1); }   /* a TM the species had and the shuffle did not keep is no longer compatible */
    }
    CHECK(dropped > 0);
    /* the wave's TM reward is rolled from the shuffled list: reward-core is handed it for the party slot */
    CHECK(gc_reward_ctx(&run)->tm_compat != NULL);
    randomizer_run("tm-a", 0, 0);
    one_starter(SPECIES_ID_PIKACHU);
    CHECK(gc_reward_ctx(&run)->tm_compat == NULL);
}

/* CanLearnMoveRequirement (Lost at Sea's Surf and Fly): getLevelMoves() with its defaults (the moves learned at exactly the level), getCompatibleTms() and getEggMoves(),
 * each read through the randomizer. Upstream compares the three (moveset_randomizer_diff_test: the G records of combo 1, the T records, the egg list the randomizer does not
 * touch); checked here is that the requirement and the Lost at Sea screen are made of those and not of the species' own lists */
static void can_learn_move(void)
{
    static const int species[] = {SPECIES_ID_PIKACHU, SPECIES_ID_RATTATA, SPECIES_ID_MAGIKARP, SPECIES_ID_BULBASAUR, SPECIES_ID_EEVEE, SPECIES_ID_GEODUDE,
                                  SPECIES_ID_ZUBAT, SPECIES_ID_PSYDUCK};
    static const char *seeds[] = {"clm-a", "clm-b", "clm-c", "clm-d", "clm-e", "clm-f"};
    enum { NS = sizeof species / sizeof *species, NSEEDS = sizeof seeds / sizeof *seeds };
    static uint16_t tms[PR_REWARD_MAX_TM_SET];
    static gc_learn_row rows[64];
    static bool plain_can[NS][PR_MOVE_COUNT];
    bool plain_lost[NS][2] = {{false}};
    int level_rows = 0, moves_flipped = 0, lost_flipped = 0;
    for (int variant = 0; variant <= NSEEDS; variant++) {
        for (int k = 0; k < NS; k++) {
            if (variant == 0) randomizer_run("clm-a", 0, 0);
            else randomizer_run(seeds[variant - 1], 1 + variant % 2, 0);   /* the learnsets, then the learnsets and the TMs */
            one_starter(species[k]);
            gc_mon *m = &run.party[run.party_order[0]];
            /* the level with the most moves learned at exactly it: the requirement reads those and no other level's */
            int best = 10, best_n = -1;
            for (int level = 1; level <= 70; level++) {
                m->b.level = (uint8_t)level;
                const int n = gc_level_moves(m, level, false, false, false, rows, 64);
                for (int i = 0; i < n; i++) { CHECK(gc_can_learn_move(m, rows[i].move)); level_rows++; }
                if (level >= 10 && n > best_n) { best_n = n; best = level; }   /* above level 1, where most of a learnset is: the requirement must not read the levels below */
            }
            m->b.level = (uint8_t)best;
            const int n_rows = gc_level_moves(m, best, false, false, false, rows, 64);
            const int n_tms = gc_mon_compatible_tms(m, tms, PR_REWARD_MAX_TM_SET);
            uint16_t egg[4];
            const int n_egg = gc_egg_moves(m, egg);
            for (int move = 1; move < PR_MOVE_COUNT; move++) {
                bool expected = false;
                for (int i = 0; i < n_rows; i++) expected |= rows[i].move == move;
                for (int i = 0; i < n_tms; i++) expected |= tms[i] == move;
                for (int i = 0; i < n_egg; i++) expected |= egg[i] == move;
                const bool can = gc_can_learn_move(m, move);
                CHECK(can == expected);
                if (variant == 0) plain_can[k][move] = can;
                else moves_flipped += can != plain_can[k][move];
            }
            /* Lost at Sea: the option is on offer when the party has a Pokemon that can learn its move */
            for (int option = 0; option < 2; option++) {
                const bool can = gc_can_learn_move(m, option == 0 ? MOVE_ID_SURF : MOVE_ID_FLY);
                CHECK((gc_mystery_primary_pokemon(&run, GC_ME_LOST_AT_SEA, option) >= 0) == can);
                if (variant == 0) plain_lost[k][option] = can;
                else lost_flipped += can != plain_lost[k][option];
            }
        }
    }
    CHECK(level_rows > 100);
    CHECK(moves_flipped > 100);   /* the randomizer's lists are not the species' own */
    CHECK(lost_flipped > 0);      /* and Lost at Sea answers with them */
}

int main(void)
{
    admission();
    starters();
    party_rule();
    ribbons();
    win();
    save();
    run_rules();
    single_type();
    single_gen();
    moveset_randomizer();
    tm_shuffles();
    can_learn_move();
    printf("Challenge host: %d checks passed\n", checks);
    return 0;
}

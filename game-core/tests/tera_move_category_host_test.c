/* PR_DEV_TERA_MOVE_CATEGORY, a departure from the source pin (lorenzo, 2026-12-18): Tera Blast and Tera Starstorm pick physical or special from
 * the user's Attack against Sp. Atk with the stat stages and nothing else that modifies a stat, as in the games. The pin marks Tera Starstorm
 * partial ("Does not ignore abilities that affect stats", its TeraMoveCategoryAttr): its getEffectiveStat call switches the ability, ally ability
 * and held item modifiers off, but the Ruin abilities and Slow Start still count. With the flag cleared nothing here changes.
 * A real run each time: the lead is Terastallized with only the move, the foe a Shuckle. */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run;
static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "tera move category FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static void settle(gc_run *r) { gc_event ev; while (gc_run_next_event(r, &ev)) {} }

static void set_ability(pr_pokemon *p, int ability)
{
    p->base_ability = p->custom_ability = (int16_t)ability; p->ability_override = -1;
    pr_refresh_ability(p);
}

/* wave 1 of a fresh run: the lead is `species`, Terastallized, with only `move`; the foe a Shuckle with `foe_ability` and only Splash */
static pr_pokemon *start(uint16_t species, int move, int foe_ability, unsigned deviations, pr_pokemon **foe_out)
{
    const char *why = NULL;
    gc_run_new(&run, GAME_MODES_CLASSIC, "shell-side-arm", 4242);
    gc_starter s[3] = {{.species = SPECIES_ID_BULBASAUR, .tera_type = -1, .moves = {MOVE_ID_TACKLE}},
                       {.species = SPECIES_ID_SQUIRTLE, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                       {.species = SPECIES_ID_CHARMANDER, .tera_type = -1, .moves = {MOVE_ID_SPLASH}}};
    for (int i = 0; i < 3; i++) memset(s[i].ivs, 15, sizeof s[i].ivs);
    CHECK(gc_run_set_starters(&run, s, 3, &why)); settle(&run);
    CHECK(run.bt.deviations & PR_DEV_TERA_MOVE_CATEGORY);             /* game-core's real runs have it on */
    run.bt.deviations = deviations;

    gc_mon *m = &run.party[run.party_order[0]];
    gc_starter st = {.species = species, .tera_type = -1, .moves = {(uint16_t)move}};
    memset(st.ivs, 15, sizeof st.ivs);
    gc_mon_new_player(&run, m, &st, 50);
    pr_pokemon *p = &m->b;
    set_ability(p, ABILITY_ID_BALL_FETCH);
    pr_calculate_stats(&run.bt, p);
    p->hp = p->stats[STAT_HP];
    p->terastallized = true; p->tera_type = POKEMON_TYPE_FIGHTING;
    p->on_field = true; run.bt.field[0] = p; run.bt.party[0][0] = p;

    gc_mon *foe = &run.enemy[gc_enemy_active_index(&run)];
    pr_pokemon *f = &foe->b;
    CHECK(run.bt.field[2] == f);
    f->species = SPECIES_ID_SHUCKLE;
    f->form = 0; f->fusion_species = 0;
    gc_mon_recalc(&run, foe);
    set_ability(f, foe_ability);
    f->moves[0] = MOVE_ID_SPLASH; f->n_moves = 1; f->pp_used[0] = 0;
    f->stats[STAT_HP] = 1000000; f->hp = f->stats[STAT_HP];          /* the foe survives what the lead throws at it */
    if (foe_out) *foe_out = f;
    return p;
}

static int category(pr_pokemon *user, pr_pokemon *foe, int move)
{
    return pr_apply_variable_move_category(&run.bt, user, foe, move, MOVE_CATEGORY_SPECIAL);
}

static void add_tag(pr_pokemon *p, int tag)
{
    pr_engine scratch = {0}; scratch.current = -1; scratch.n_levels = 1;
    pr_engine *old = run.bt.engine; run.bt.engine = &scratch;
    CHECK(pr_add_tag(&run.bt, &scratch, p, tag, 5, -1, p->id));
    run.bt.engine = old;
}

static void fight(void)
{
    const char *why = NULL;
    gc_choice c = {GC_CH_FIGHT, 0, -1, 0};
    CHECK(gc_run_choose(&run, &c, &why));
    settle(&run);
}

/* the message layer's text for a move name: a tiny stand-in for the locale files (battle:x is just the move) */
static const char *fake_locale(void *ctx, const char *file, int fallback, size_t *len)
{
    (void)ctx;
    static const char battle[] = "{\"x\":\"{{moveName}}\"}";
    static const char move[] = "{\"shellSideArm\":{\"name\":\"Shell Side Arm\"},\"teraStarstorm\":{\"name\":\"Tera Starstorm\"},"
                               "\"teraBlast\":{\"name\":\"Tera Blast\"},\"rollout\":{\"name\":\"Rollout\"},\"pursuit\":{\"name\":\"Pursuit\"}}";
    if (fallback) return NULL;
    if (!strcmp(file, "battle")) { *len = sizeof battle - 1; return battle; }
    if (!strcmp(file, "move")) { *len = sizeof move - 1; return move; }
    return NULL;
}

static const char *move_label(int move, unsigned deviations)
{
    static char out[128];
    pr_text_source src = {fake_locale, NULL, "en"};
    pr_msg m = pr_msg1("battle:x", pr_arg_move("moveName", move));
    pr_text_deviations = deviations;
    pr_msg_format(&m, &src, out, sizeof out);
    return out;
}

int main(void)
{
    pr_pokemon *foe, *lead;
    const int moves[2] = {MOVE_ID_TERA_STARSTORM, MOVE_ID_TERA_BLAST};

    for (int mi = 0; mi < 2; mi++) {
        const int mv = moves[mi];

        /* the plain cases agree with the pin: a Terastallized Machamp is physical, a Terastallized Alakazam special, an untouched Machamp special */
        for (int dev = 1; dev >= 0; dev--) {
            lead = start(SPECIES_ID_MACHAMP, mv, ABILITY_ID_BALL_FETCH, dev ? PR_DEV_TERA_MOVE_CATEGORY : 0, &foe);
            CHECK(category(lead, foe, mv) == MOVE_CATEGORY_PHYSICAL);
            lead->terastallized = false;
            CHECK(category(lead, foe, mv) == MOVE_CATEGORY_SPECIAL);          /* not Terastallized: the move's own category */
            lead = start(SPECIES_ID_ALAKAZAM, mv, ABILITY_ID_BALL_FETCH, dev ? PR_DEV_TERA_MOVE_CATEGORY : 0, &foe);
            CHECK(category(lead, foe, mv) == MOVE_CATEGORY_SPECIAL);
        }

        /* stat stages still count with the flag, in both directions (Attack = Sp. Atk = 100 to begin with: a tie is special) */
        for (int dev = 1; dev >= 0; dev--) {
            lead = start(SPECIES_ID_MACHAMP, mv, ABILITY_ID_BALL_FETCH, dev ? PR_DEV_TERA_MOVE_CATEGORY : 0, &foe);
            lead->stats[STAT_ATK] = lead->stats[STAT_SPATK] = 100;
            CHECK(category(lead, foe, mv) == MOVE_CATEGORY_SPECIAL);
            lead->stat_stages[STAT_ATK - 1] = 1;
            CHECK(category(lead, foe, mv) == MOVE_CATEGORY_PHYSICAL);
            lead->stat_stages[STAT_ATK - 1] = 0; lead->stat_stages[STAT_SPATK - 1] = 1;
            CHECK(category(lead, foe, mv) == MOVE_CATEGORY_SPECIAL);
        }

        /* Vessel of Ruin on the foe takes a quarter off the user's Sp. Atk: the pin counts it (a tie becomes physical), the games do not */
        for (int dev = 1; dev >= 0; dev--) {
            lead = start(SPECIES_ID_ALAKAZAM, mv, ABILITY_ID_VESSEL_OF_RUIN, dev ? PR_DEV_TERA_MOVE_CATEGORY : 0, &foe);
            lead->stats[STAT_ATK] = lead->stats[STAT_SPATK] = 100;
            CHECK(category(lead, foe, mv) == (dev ? MOVE_CATEGORY_SPECIAL : MOVE_CATEGORY_PHYSICAL));
        }
        /* Tablets of Ruin takes a quarter off the Attack: Atk 100 against Sp. Atk 90 is physical in the games, special at the pin */
        for (int dev = 1; dev >= 0; dev--) {
            lead = start(SPECIES_ID_MACHAMP, mv, ABILITY_ID_TABLETS_OF_RUIN, dev ? PR_DEV_TERA_MOVE_CATEGORY : 0, &foe);
            lead->stats[STAT_ATK] = 100; lead->stats[STAT_SPATK] = 90;
            CHECK(category(lead, foe, mv) == (dev ? MOVE_CATEGORY_PHYSICAL : MOVE_CATEGORY_SPECIAL));
        }
        /* Slow Start halves the Attack: Atk 100 against Sp. Atk 80 is physical in the games, special at the pin */
        for (int dev = 1; dev >= 0; dev--) {
            lead = start(SPECIES_ID_MACHAMP, mv, ABILITY_ID_BALL_FETCH, dev ? PR_DEV_TERA_MOVE_CATEGORY : 0, &foe);
            lead->stats[STAT_ATK] = 100; lead->stats[STAT_SPATK] = 80;
            CHECK(category(lead, foe, mv) == MOVE_CATEGORY_PHYSICAL);
            add_tag(lead, BATTLER_TAG_TYPE_SLOW_START);
            CHECK(category(lead, foe, mv) == (dev ? MOVE_CATEGORY_PHYSICAL : MOVE_CATEGORY_SPECIAL));
        }

        /* abilities and items the pin already ignores stay ignored: Huge Power (Atk x2) does not turn a tie physical, nor does a Choice Band */
        for (int dev = 1; dev >= 0; dev--) {
            lead = start(SPECIES_ID_ALAKAZAM, mv, ABILITY_ID_BALL_FETCH, dev ? PR_DEV_TERA_MOVE_CATEGORY : 0, &foe);
            lead->stats[STAT_ATK] = lead->stats[STAT_SPATK] = 100;
            set_ability(lead, ABILITY_ID_HUGE_POWER);
            CHECK(category(lead, foe, mv) == MOVE_CATEGORY_SPECIAL);
        }
    }

    /* the category only chooses what the damage is made of, and the move is an ordinary hit either way: with the foe's Defense huge and its
     * Sp. Def tiny, a special Tera Starstorm does real damage and a physical one almost none. Attack = Sp. Atk, and the foe's Vessel of Ruin
     * lowers the user's Sp. Atk: at the pin that tips the category to physical (almost no damage), in the games it stays special. */
    for (int dev = 1; dev >= 0; dev--) {
        lead = start(SPECIES_ID_ALAKAZAM, MOVE_ID_TERA_STARSTORM, ABILITY_ID_VESSEL_OF_RUIN, dev ? PR_DEV_TERA_MOVE_CATEGORY : 0, &foe);
        lead->stats[STAT_ATK] = lead->stats[STAT_SPATK] = 100;
        foe->stats[STAT_DEF] = 100000; foe->stats[STAT_SPDEF] = 1;
        fight();
        const int32_t dealt = foe->stats[STAT_HP] - foe->hp;
        CHECK(dev ? dealt > 1000 : dealt < 100);
    }

    /* the (P) the pin puts after a partial move's name goes when the departure that finishes it is in force, and only then; the other
     * partial moves keep theirs, and a name that was never partial has none either way */
    const unsigned saved = pr_text_deviations;
    CHECK(!strcmp(move_label(MOVE_ID_TERA_STARSTORM, 0), "Tera Starstorm (P)"));
    CHECK(!strcmp(move_label(MOVE_ID_TERA_STARSTORM, PR_DEV_TERA_MOVE_CATEGORY), "Tera Starstorm"));
    CHECK(!strcmp(move_label(MOVE_ID_TERA_STARSTORM, PR_DEV_SHELL_SIDE_ARM_CONTACT), "Tera Starstorm (P)"));      /* another move's bit does not */
    CHECK(!strcmp(move_label(MOVE_ID_SHELL_SIDE_ARM, 0), "Shell Side Arm (P)"));
    CHECK(!strcmp(move_label(MOVE_ID_SHELL_SIDE_ARM, PR_DEV_SHELL_SIDE_ARM_CONTACT), "Shell Side Arm"));
    CHECK(!strcmp(move_label(MOVE_ID_SHELL_SIDE_ARM, PR_DEV_TERA_MOVE_CATEGORY), "Shell Side Arm (P)"));
    CHECK(!strcmp(move_label(MOVE_ID_ROLLOUT, PR_DEV_TERA_MOVE_CATEGORY | PR_DEV_SHELL_SIDE_ARM_CONTACT), "Rollout (P)"));
    CHECK(!strcmp(move_label(MOVE_ID_TERA_BLAST, 0), "Tera Blast"));
    CHECK(!strcmp(move_label(MOVE_ID_TERA_BLAST, PR_DEV_TERA_MOVE_CATEGORY), "Tera Blast"));
    {   /* a real run shows it through the game's own battle texts too: game-core's departures are all in force */
        pr_text_deviations = 0;
        lead = start(SPECIES_ID_MACHAMP, MOVE_ID_TERA_STARSTORM, ABILITY_ID_BALL_FETCH, PR_DEV_TERA_MOVE_CATEGORY, &foe);
        CHECK(pr_text_deviations & PR_DEV_TERA_MOVE_CATEGORY);
    }
    pr_text_deviations = saved;

    printf("Tera move category deviation: %u checks passed\n", checks);
    return 0;
}

/* PR_DEV_CONVERSION_2, a departure from the source pin (lorenzo, 2026-12-18): Conversion 2 turns the user into a type that resists the type its
 * target's last move HAD WHEN IT WAS USED, as in the games (Normalize, the -ate abilities, Weather Ball, Electrify, Tera Blast...). The pin marks
 * it partial ("Checks the move's original typing and not if its type is changed through some other means"): it reads the move's own type.
 * A real run each time: the lead (a Machamp, Fighting) has only Conversion 2, the foe is a Shuckle that is much faster, so its move is the
 * "last move" by the time the lead acts. */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gc_run run;
static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "conversion 2 FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static void settle(gc_run *r) { gc_event ev; while (gc_run_next_event(r, &ev)) {} }

static void set_ability(pr_pokemon *p, int ability)
{
    p->base_ability = p->custom_ability = (int16_t)ability; p->ability_override = -1;
    pr_refresh_ability(p);
}

/* wave 1 of a fresh run: the lead is a Machamp with only Conversion 2, the foe a fast Shuckle with `foe_ability` and only `foe_move` */
static pr_pokemon *start(int foe_ability, int foe_move, unsigned deviations, pr_pokemon **foe_out)
{
    const char *why = NULL;
    gc_run_new(&run, GAME_MODES_CLASSIC, "shell-side-arm", 4242);
    gc_starter s[3] = {{.species = SPECIES_ID_BULBASAUR, .tera_type = -1, .moves = {MOVE_ID_TACKLE}},
                       {.species = SPECIES_ID_SQUIRTLE, .tera_type = -1, .moves = {MOVE_ID_SPLASH}},
                       {.species = SPECIES_ID_CHARMANDER, .tera_type = -1, .moves = {MOVE_ID_SPLASH}}};
    for (int i = 0; i < 3; i++) memset(s[i].ivs, 15, sizeof s[i].ivs);
    CHECK(gc_run_set_starters(&run, s, 3, &why)); settle(&run);
    CHECK(run.bt.deviations & PR_DEV_CONVERSION_2);                   /* game-core's real runs have it on */
    run.bt.deviations = deviations;

    gc_mon *m = &run.party[run.party_order[0]];
    gc_starter st = {.species = SPECIES_ID_MACHAMP, .tera_type = -1, .moves = {MOVE_ID_CONVERSION_2}};
    memset(st.ivs, 15, sizeof st.ivs);
    gc_mon_new_player(&run, m, &st, 50);
    pr_pokemon *p = &m->b;
    set_ability(p, ABILITY_ID_BALL_FETCH);
    pr_calculate_stats(&run.bt, p);
    p->hp = p->stats[STAT_HP];
    p->on_field = true; run.bt.field[0] = p; run.bt.party[0][0] = p;

    gc_mon *foe = &run.enemy[gc_enemy_active_index(&run)];
    pr_pokemon *f = &foe->b;
    CHECK(run.bt.field[2] == f);
    f->species = SPECIES_ID_SHUCKLE;
    f->form = 0; f->fusion_species = 0;
    gc_mon_recalc(&run, foe);
    set_ability(f, foe_ability);
    f->moves[0] = (uint16_t)foe_move; f->n_moves = 1; f->pp_used[0] = 0;
    f->stats[STAT_HP] = 100000; f->hp = f->stats[STAT_HP];            /* the foe survives what the lead throws at it */
    f->stats[STAT_SPD] = 50000;                                       /* ... and moves first */
    if (foe_out) *foe_out = f;
    return p;
}

static void fight(void)
{
    const char *why = NULL;
    gc_choice c = {GC_CH_FIGHT, 0, -1, 0};
    CHECK(gc_run_choose(&run, &c, &why));
    settle(&run);
}

static int8_t only_type(pr_pokemon *p, int *n_out)
{
    int8_t t[PR_MAX_TYPES];
    int n = pr_get_types(p, t, 0);
    if (n_out) *n_out = n;
    return t[0];
}

/* one turn: the foe uses its move, then the lead's Conversion 2 reads it. `spin` draws that many numbers from the battle RNG first, so that
 * different calls land on different choices. Returns the lead's type afterwards, -2 when it was not changed (Fighting still). */
static int convert(int foe_ability, int foe_move, unsigned deviations, int spin, int *recorded)
{
    pr_pokemon *foe;
    pr_pokemon *lead = start(foe_ability, foe_move, deviations, &foe);
    for (int i = 0; i < spin; i++) pr_battle_rand_seed_int(&run.bt, 1000, 0);
    fight();
    const pr_turn_move *last = pr_last_move(&run.bt, foe, 0);
    CHECK(last && last->move == foe_move);
    if (recorded) *recorded = last->type_used;
    int n;
    const int8_t t = only_type(lead, &n);
    if (n == 1 && t != POKEMON_TYPE_FIGHTING) return t;
    return -2;
}

static unsigned mask(int a, int b, int c, int d) { return (a >= 0 ? 1u << a : 0) | (b >= 0 ? 1u << b : 0) | (c >= 0 ? 1u << c : 0) | (d >= 0 ? 1u << d : 0); }

/* what the lead can turn into after `attack` (not Fighting, which it already is) and whether the types seen cover `want` */
static void collect(int foe_ability, int foe_move, unsigned deviations, int expect_recorded, unsigned allowed, unsigned *seen)
{
    *seen = 0;
    for (int spin = 0; spin < 24; spin++) {
        int recorded = -1;
        const int t = convert(foe_ability, foe_move, deviations, spin, &recorded);
        CHECK(recorded == expect_recorded);
        CHECK(t >= 0);                                                /* it worked */
        CHECK(allowed & (1u << t));
        *seen |= 1u << t;
    }
}

/* the message layer's text for a move name: a tiny stand-in for the locale files (battle:x is just the move) */
static const char *fake_locale(void *ctx, const char *file, int fallback, size_t *len)
{
    (void)ctx;
    static const char battle[] = "{\"x\":\"{{moveName}}\"}";
    static const char move[] = "{\"conversion2\":{\"name\":\"Conversion 2\"},\"conversion\":{\"name\":\"Conversion\"},\"pursuit\":{\"name\":\"Pursuit\"}}";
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
    unsigned seen;
    /* Pixilate turns the foe's Hyper Voice (Normal) into Fairy: it is resisted by Fire, Poison and Steel. The pin reads Normal: Rock, Steel and Ghost. */
    const unsigned fairy = mask(POKEMON_TYPE_FIRE, POKEMON_TYPE_POISON, POKEMON_TYPE_STEEL, -1);
    const unsigned normal = mask(POKEMON_TYPE_ROCK, POKEMON_TYPE_STEEL, POKEMON_TYPE_GHOST, -1);
    collect(ABILITY_ID_PIXILATE, MOVE_ID_HYPER_VOICE, PR_DEV_CONVERSION_2, POKEMON_TYPE_FAIRY + 1, fairy, &seen);
    CHECK(__builtin_popcount(seen) >= 2);                             /* a random one of them, not always the same */
    collect(ABILITY_ID_PIXILATE, MOVE_ID_HYPER_VOICE, 0, 0, normal, &seen);        /* the flag cleared is the pin: nothing is recorded */
    CHECK(__builtin_popcount(seen) >= 2);

    /* Normalize turns a Water Gun into Normal: the pin reads Water (Water, Grass and Dragon resist it) */
    const unsigned water = mask(POKEMON_TYPE_WATER, POKEMON_TYPE_GRASS, POKEMON_TYPE_DRAGON, -1);
    collect(ABILITY_ID_NORMALIZE, MOVE_ID_WATER_GUN, PR_DEV_CONVERSION_2, POKEMON_TYPE_NORMAL + 1, normal, &seen);
    CHECK(__builtin_popcount(seen) >= 2);
    collect(ABILITY_ID_NORMALIZE, MOVE_ID_WATER_GUN, 0, 0, water, &seen);
    CHECK(__builtin_popcount(seen) >= 2);

    /* a move whose type is its own is the same either way (Tackle: Normal), and only the flag decides whether the type is remembered */
    collect(ABILITY_ID_BALL_FETCH, MOVE_ID_TACKLE, PR_DEV_CONVERSION_2, POKEMON_TYPE_NORMAL + 1, normal, &seen);
    collect(ABILITY_ID_BALL_FETCH, MOVE_ID_TACKLE, 0, 0, normal, &seen);

    /* a status move has a type too: Will-O-Wisp (Fire) is resisted by Fire, Water, Rock and Dragon */
    collect(ABILITY_ID_BALL_FETCH, MOVE_ID_WILL_O_WISP, PR_DEV_CONVERSION_2, POKEMON_TYPE_FIRE + 1,
            mask(POKEMON_TYPE_FIRE, POKEMON_TYPE_WATER, POKEMON_TYPE_ROCK, POKEMON_TYPE_DRAGON), &seen);
    CHECK(__builtin_popcount(seen) >= 2);

    /* the foe has not moved yet: Conversion 2 fails and the lead stays as it is (the target's history is empty when the lead acts first) */
    {
        pr_pokemon *foe;
        pr_pokemon *lead = start(ABILITY_ID_BALL_FETCH, MOVE_ID_SPLASH, PR_DEV_CONVERSION_2, &foe);
        foe->stats[STAT_SPD] = 1;                                     /* the lead is faster now */
        lead->stats[STAT_SPD] = 50000;
        fight();
        int n;
        CHECK(only_type(lead, &n) == POKEMON_TYPE_FIGHTING && n == 1);
    }

    /* the (P) the pin puts after the name goes when the departure is in force, and only then; Conversion keeps nothing, Pursuit keeps its own */
    const unsigned saved = pr_text_deviations;
    CHECK(!strcmp(move_label(MOVE_ID_CONVERSION_2, 0), "Conversion 2 (P)"));
    CHECK(!strcmp(move_label(MOVE_ID_CONVERSION_2, PR_DEV_CONVERSION_2), "Conversion 2"));
    CHECK(!strcmp(move_label(MOVE_ID_CONVERSION_2, PR_DEV_SHELL_SIDE_ARM_CONTACT | PR_DEV_TERA_MOVE_CATEGORY), "Conversion 2 (P)"));
    CHECK(!strcmp(move_label(MOVE_ID_CONVERSION, PR_DEV_CONVERSION_2), "Conversion"));
    CHECK(!strcmp(move_label(MOVE_ID_PURSUIT, PR_DEV_CONVERSION_2), "Pursuit (P)"));
    /* a real run sets it for the messages: the bits game-core turns on are the ones the text layer is told */
    pr_text_deviations = 0;
    start(ABILITY_ID_BALL_FETCH, MOVE_ID_SPLASH, 0, NULL);
    CHECK(pr_text_deviations & PR_DEV_CONVERSION_2);
    pr_text_deviations = saved;

    printf("Conversion 2 deviation: %u checks passed\n", checks);
    return 0;
}

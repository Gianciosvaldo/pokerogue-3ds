/* Task 49: Gym Leader / Elite Four / Champion team closures.
 * The explicit positive-slot pools are tools/gen-evil-closures.py's (gen/out/run_evil_closures.c, read off trainer-config.ts: before 1.12.3.0 this file held a
 * hand-transcribed copy of the same pools, identical to the generated one entry for entry). Gym/E4 negative signature closures reuse the generated
 * signature-species data. The closures' postProcess callbacks are ops (evil_team.c). */
#include "pr/run.h"

static int seed_item(pr_rng *rng, int n)
{
    return n == 1 ? 0 : pr_rng_integer_in_range(rng, 0, n - 1);
}

static const pr_trainer_species *trainer_species(int type)
{
    int lo = 0, hi = pr_trainer_species_count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (pr_trainer_species_data[mid].type == type) return &pr_trainer_species_data[mid];
        if (pr_trainer_species_data[mid].type < type) lo = mid + 1; else hi = mid - 1;
    }
    return NULL;
}

static const pr_evil_closure *explicit_closure(int type, int slot)
{
    for (int i = 0; i < pr_evil_closure_count; i++)
        if (pr_evil_closures[i].type == type && pr_evil_closures[i].slot == slot) return &pr_evil_closures[i];
    return NULL;
}

int pr_run_gen_gym_e4_closure_member(pr_run *run, const pr_trainer_party_ctx *ctx,
                                     int index, int func_key, pr_enemy_gen *out, int *out_species)
{
    const int type = ctx->enemy.trainer_type;
    const pr_trainer_species *ts = trainer_species(type);
    if (!ts) return 0;

    int species = -1;
    bool ignore_evolution = false;

    if (func_key < 0 && ((type >= TRAINER_TYPE_BROCK && type <= TRAINER_TYPE_GRUSHA)
                        || (type >= TRAINER_TYPE_LORELEI && type <= TRAINER_TYPE_DRAYTON))) {
        const int group_index = -func_key - 1;
        if (group_index < 0 || group_index >= ts->n_groups) return 0;
        const pr_signature_group *g = &pr_trainer_signature_groups[ts->group_start + group_index];
        if (!g->n) { run->unported |= PR_RUN_UNDEFINED_UPSTREAM; return -1; }
        species = pr_trainer_signature_species[g->start + seed_item(&run->rng, g->n)];
    } else if (func_key >= 0 && type >= TRAINER_TYPE_LORELEI && type <= TRAINER_TYPE_KIERAN) {
        const pr_evil_closure *cl = explicit_closure(type, func_key);
        if (!cl || !cl->n) return 0;
        species = pr_evil_closure_species[cl->start + seed_item(&run->rng, cl->n)];
        ignore_evolution = cl->ignore_evolution != 0;
    } else {
        return 0;
    }

    const pr_party_template *tpl = ctx->template_;
    const int level = ctx->levels[index];
    const int evo_kind = (tpl->member[index] >> 2) & 3;
    if (!ignore_evolution) {
        species = pr_run_determine_enemy_species(&run->rng, species, level, true, evo_kind, true,
                                                 ctx->classic_wave20_trainer);
        if (species < 0) return -1;
    }

    pr_enemy_gen_ctx ec = ctx->enemy;
    ec.species = species;
    ec.level = level;
    ec.trainer_slot = 1;
    ec.boss = false;
    ec.shiny_lock = false;
    if (pr_run_enemy_pokemon_base(run, &ec, out) < 0) return -1;
    *out_species = species;
    /* the rest of the constructor and the closure's postProcess (ability slot, form, boss segments, fixed moves...) run on this member's RNG */
    if (func_key >= 0) pr_run_evil_attach(run, type, func_key, out);
    return 1;
}

typedef struct { uint16_t a, b; } pr_trainer_choice;
static const pr_trainer_choice e4_fixed[5][10] = {
    { {TRAINER_TYPE_LORELEI,0}, {TRAINER_TYPE_WILL,0}, {TRAINER_TYPE_SIDNEY,0}, {TRAINER_TYPE_AARON,0},
      {TRAINER_TYPE_SHAUNTAL,0}, {TRAINER_TYPE_MALVA,0}, {TRAINER_TYPE_HALA,TRAINER_TYPE_MOLAYNE},
      {TRAINER_TYPE_MARNIE_ELITE,TRAINER_TYPE_BEDE_ELITE}, {TRAINER_TYPE_RIKA,0}, {TRAINER_TYPE_CRISPIN,0} },
    { {TRAINER_TYPE_BRUNO,0}, {TRAINER_TYPE_KOGA,0}, {TRAINER_TYPE_PHOEBE,0}, {TRAINER_TYPE_BERTHA,0},
      {TRAINER_TYPE_MARSHAL,0}, {TRAINER_TYPE_SIEBOLD,0}, {TRAINER_TYPE_OLIVIA,0}, {TRAINER_TYPE_NESSA_ELITE,0},
      {TRAINER_TYPE_POPPY,0}, {TRAINER_TYPE_AMARYS,0} },
    { {TRAINER_TYPE_AGATHA,0}, {TRAINER_TYPE_BRUNO,0}, {TRAINER_TYPE_GLACIA,0}, {TRAINER_TYPE_FLINT,0},
      {TRAINER_TYPE_GRIMSLEY,0}, {TRAINER_TYPE_WIKSTROM,0}, {TRAINER_TYPE_ACEROLA,0},
      {TRAINER_TYPE_BEA_ELITE,TRAINER_TYPE_ALLISTER_ELITE}, {TRAINER_TYPE_LARRY_ELITE,0}, {TRAINER_TYPE_LACEY,0} },
    { {TRAINER_TYPE_LANCE,0}, {TRAINER_TYPE_KAREN,0}, {TRAINER_TYPE_DRAKE,0}, {TRAINER_TYPE_LUCIAN,0},
      {TRAINER_TYPE_CAITLIN,0}, {TRAINER_TYPE_DRASNA,0}, {TRAINER_TYPE_KAHILI,0}, {TRAINER_TYPE_RAIHAN_ELITE,0},
      {TRAINER_TYPE_HASSEL,0}, {TRAINER_TYPE_DRAYTON,0} },
    { {TRAINER_TYPE_BLUE,0}, {TRAINER_TYPE_RED,TRAINER_TYPE_LANCE_CHAMPION},
      {TRAINER_TYPE_STEVEN,TRAINER_TYPE_WALLACE}, {TRAINER_TYPE_CYNTHIA,0}, {TRAINER_TYPE_ALDER,TRAINER_TYPE_IRIS},
      {TRAINER_TYPE_DIANTHA,0}, {TRAINER_TYPE_KUKUI,TRAINER_TYPE_HAU}, {TRAINER_TYPE_LEON,TRAINER_TYPE_MUSTARD},
      {TRAINER_TYPE_GEETA,TRAINER_TYPE_NEMONA}, {TRAINER_TYPE_KIERAN,0} }
};

int pr_run_fixed_e4_trainer(const pr_run *run, int wave)
{
    int row;
    switch (wave) {
    case CLASSIC_FIXED_BOSS_WAVES_ELITE_FOUR_1: row = 0; break;
    case CLASSIC_FIXED_BOSS_WAVES_ELITE_FOUR_2: row = 1; break;
    case CLASSIC_FIXED_BOSS_WAVES_ELITE_FOUR_3: row = 2; break;
    case CLASSIC_FIXED_BOSS_WAVES_ELITE_FOUR_4: row = 3; break;
    case CLASSIC_FIXED_BOSS_WAVES_CHAMPION: row = 4; break;
    default: return -1;
    }
    if (run->mode != GAME_MODES_CLASSIC && run->mode != GAME_MODES_CHALLENGE) return -1;

    pr_rng rng = pr_run_seed_offset_rng(run, CLASSIC_FIXED_BOSS_WAVES_ELITE_FOUR_1 << 8, NULL);
    const pr_trainer_choice ch = e4_fixed[row][seed_item(&rng, 10)];
    if (!ch.b) return ch.a;
    return seed_item(&rng, 2) ? ch.b : ch.a;
}

/* The level moves a Pokemon can learn: Pokemon.getLevelMoves (src/field/learnsets.ts and
 * src/data/species-data-registry.ts at 8555c08) and PlayerPokemon.getUnlockedEggMoves, as the reward screen
 * reads them (reward-core takes the rows from its caller). Function names follow upstream's. A species'
 * own level moves are battle-core's pr_species.level_moves; the form-specific ones are gen/out/gc_learnsets.c.
 * The LEVEL_UP_MOVESET challenge hook (Species.getLevelMoves applies it) is the Moveset Randomizer's: see gc_moveset_randomizer_set. */
#include "internal.h"

/* Rows before the filter: a three-stage line with form moves, twice over for a fusion. A list that doesn't
 * fit is reported (-1), never cut. */
#define ROWS_MAX 768
typedef gc_learn_row row;

static int base_source(int source) { return source - source % 2; }

/* speciesDataRegistry.getFormKey(species, form): "" for a species without forms, else the form's key
 * (the base form's for an index no form has) */
static const char *form_key(const pr_species *sp, int form)
{
    return pr_forms[sp->form0 + (form >= 0 && form < sp->nforms ? form : 0)].form_key;
}

/* ---- ChallengeType.LEVEL_UP_MOVESET: MovesetRandomizerChallenge.applyLevelUpMoveset (src/data/challenge.ts at 8555c08).
 * The Pokemon structs carry no run, so the run's value and seed are kept here, set by gc_challenge_sync (and cleared by gc_run_new and a
 * save's load): one run at a time, which is how the app and the host tests play. */
static struct { int value; pr_seedstr seed; } rnd_ctx;

/* gc_level_moves_have_any's answers, per species (an index of pr_species_table): bit j = the species' level moves have pr_trainer_move_filter_moves[j], LM_KNOWN once read.
 * They depend on the value and the seed only, so a change of either empties them (gc_challenge_sync sets the same ones again at every sync). */
#define LM_KNOWN 0x8000u
static uint16_t lm_mask[PR_SPECIES_COUNT];
static row lm_rows[ROWS_MAX];   /* the rows of one species while gc_level_moves_have_any reads them (one buffer, the two readers never overlap) */

void gc_moveset_randomizer_set(int value, const pr_seedstr *seed)
{
    pr_seedstr next;
    memset(&next, 0, sizeof next);
    if (seed) next = *seed;
    bool same = value == rnd_ctx.value && next.len == rnd_ctx.seed.len;
    for (size_t i = 0; same && i < next.len && i < sizeof next.u / sizeof next.u[0]; i++) same = next.u[i] == rnd_ctx.seed.u[i];
    if (!same) memset(lm_mask, 0, sizeof lm_mask);
    rnd_ctx.value = value;
    rnd_ctx.seed = next;
}

int gc_moveset_randomizer_value(void) { return rnd_ctx.value; }

/* validMoveIds: getEnumValues(MoveId) (ascending) without NONE, SPLASH, HOLD_HANDS and STRUGGLE and without the moves upstream marks
 * isUnimplemented, built once */
const uint16_t *gc_moveset_randomizer_moves(int *count)
{
    static uint16_t ids[PR_MOVE_COUNT];
    static int n = -1;
    if (n < 0) {
        n = 0;
        for (int i = 0; i < PR_MOVE_COUNT; i++) {
            const int id = pr_moves[i].id;
            if (i && !id) continue;   /* a hole in the enum */
            if (id == MOVE_ID_NONE || id == MOVE_ID_SPLASH || id == MOVE_ID_HOLD_HANDS || id == MOVE_ID_STRUGGLE || pr_moves[i].unimplemented) continue;
            ids[n++] = (uint16_t)id;
        }
    }
    if (count) *count = n;
    return ids;
}

static int root_species_for_starter(int species);

/* applyLevelUpMoveset: each level move [level, move] becomes [level, randSeedItem(validMoveIds)] rolled on the run seed at
 * 2000 * rootSpeciesId(forStarter) + move (+ the level for Smeargle, whose Sketches would all be the same otherwise) */
static void randomize_level_moves(int species, row *out, int n)
{
    int count;
    const uint16_t *ids = gc_moveset_randomizer_moves(&count);
    const int base = 2000 * root_species_for_starter(species);
    for (int i = 0; i < n; i++) {
        pr_seedstr s;
        pr_rng r;
        pr_seed_shift(&s, &rnd_ctx.seed, base + out[i].move + (species == SPECIES_ID_SMEARGLE ? out[i].level : 0));
        pr_rng_sow(&r, &s);
        out[i].move = ids[count == 1 ? 0 : pr_rng_integer_in_range(&r, 0, count - 1)];
    }
}

/* PokemonSpecies.getLevelMoves(form): levelMoves then formLevelMoves[formKey] (no duplicate removal: the
 * Set holds distinct arrays), applyChallenges (the Moveset Randomizer) aside, sorted by level (a stable sort) */
int gc_species_level_moves(int species, int form, row *out, int cap)
{
    const pr_species *sp = gc_species(species);
    if (!sp) return 0;
    int n = 0;
    if (sp->level_moves.n > cap) return -1;
    for (int i = 0; i < sp->level_moves.n; i++)
        out[n++] = (row){sp->level_moves.v[i].level, sp->level_moves.v[i].move, 0};
    const char *key = form_key(sp, form);
    for (int i = 0; i < gc_form_level_moves_count; i++) {
        const gc_form_level_moves *f = &gc_form_level_moves_data[i];
        if (f->species != species || strcmp(f->form_key, key)) continue;
        if (n + f->n > cap) return -1;
        for (int k = 0; k < f->n; k++) out[n++] = (row){f->v[k].level, f->v[k].move, 0};
    }
    if (rnd_ctx.value) randomize_level_moves(species, out, n);
    for (int i = 1; i < n; i++) {
        const row v = out[i];
        int j = i;
        while (j > 0 && out[j - 1].level > v.level) { out[j] = out[j - 1]; j--; }
        out[j] = v;
    }
    return n;
}
/* the moves of pr_trainer_move_filter_moves the species' level moves have, as a mask (one read of its rows, kept) */
static uint16_t tracked_moves_learned(const pr_species *sp)
{
    uint16_t *mask = &lm_mask[sp - pr_species_table];
    if (*mask & LM_KNOWN) return *mask;
    int n = gc_species_level_moves(sp->id, 0, lm_rows, ROWS_MAX);
    if (n < 0) n = 0;
    uint16_t v = LM_KNOWN;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < pr_trainer_move_filter_move_count; j++)
            if (lm_rows[i].move == pr_trainer_move_filter_moves[j]) v |= (uint16_t)(1u << j);
    return *mask = v;
}

bool gc_level_moves_have_any(int species, const uint16_t *moves, int n)
{
    const pr_species *sp = gc_species(species);
    if (!sp || n <= 0) return false;
    uint16_t want = 0;
    bool tracked = pr_trainer_move_filter_move_count <= 15;
    for (int k = 0; tracked && k < n; k++) {
        int j = 0;
        while (j < pr_trainer_move_filter_move_count && pr_trainer_move_filter_moves[j] != moves[k]) j++;
        if (j == pr_trainer_move_filter_move_count) tracked = false; else want |= (uint16_t)(1u << j);
    }
    if (tracked) return (tracked_moves_learned(sp) & want) != 0;
    /* a move no filter lists: read the rows */
    const int total = gc_species_level_moves(species, 0, lm_rows, ROWS_MAX);
    for (int i = 0; i < total; i++)
        for (int k = 0; k < n; k++)
            if (lm_rows[i].move == moves[k]) return true;
    return false;
}

int gc_starter_moves(const gc_system *sys, int species, int form, uint16_t *out, int cap)
{
    const pr_species *sp=gc_species(species);
    if (!sp || gc_starter_cost(species)<0 || form<0 || form>=sp->nforms || !out || cap<0) return -1;
    static row rows[ROWS_MAX];
    /* StarterSelect reads the registry's concatenation order, unlike battle
     * learnsets which sort by level. Form moves follow all base moves. */
    int n=0,w=0;
    if(sp->level_moves.n>ROWS_MAX)return -1;
    for(int i=0;i<sp->level_moves.n;i++)rows[n++]=(row){sp->level_moves.v[i].level,sp->level_moves.v[i].move,0};
    const char *key=form_key(sp,form);
    for(int i=0;i<gc_form_level_moves_count;i++) {
        const gc_form_level_moves *f=&gc_form_level_moves_data[i];
        if(f->species!=species || strcmp(f->form_key,key))continue;
        if(n+f->n>ROWS_MAX)return -1;
        for(int k=0;k<f->n;k++)rows[n++]=(row){f->v[k].level,f->v[k].move,0};
    }
    uint16_t eggs[4]={0};
    if (sys && species<=GC_MAX_SPECIES_ID) for(int i=0;i<gc_starter_egg_moves_count;i++)
        if(gc_starter_egg_moves_data[i].species==species) {
            for(int k=0;k<4;k++) if(sys->starters[species].egg_moves&(1<<k))
                eggs[k]=gc_starter_egg_moves_data[i].egg_moves[k];
            break;
        }
    for(int i=0;i<n+4;i++) {
        int move=i<n ? (rows[i].level>0 && rows[i].level<=5 ? rows[i].move : 0) : eggs[i-n];
        if(!move) continue;
        bool duplicate=false;for(int k=0;k<w;k++) if(out[k]==move) duplicate=true;
        if(duplicate) continue;
        if(w>=cap) return -1;
        out[w++]=(uint16_t)move;
    }
    return w;
}

/* getRegularLevelMoves(context, includeEvolutionMoves, includeRelearnerMoves, fromFusion) */
static int regular_level_moves(const gc_mon *m, bool evo, bool relearn, bool from_fusion, row *out, int cap)
{
    static row moves[ROWS_MAX];
    const pr_pokemon *p = &m->b;
    const int n = from_fusion ? gc_species_level_moves(p->fusion_species, p->fusion_form, moves, ROWS_MAX)
                              : gc_species_level_moves(p->species, p->form, moves, ROWS_MAX);
    if (n < 0) return -1;
    int w = 0;
    for (int i = 0; i < n; i++) {
        const int level = moves[i].level;
        if (!((evo && level == 0) || (relearn && level == -1) || level > 0)) continue;
        if (w >= cap) return -1;
        const int source = level == -1 ? PR_LEARN_SOURCE_RELEARN : level == 0 ? PR_LEARN_SOURCE_EVOLUTION
                                                                              : PR_LEARN_SOURCE_LEVEL;
        out[w++] = (row){(int16_t)level, moves[i].move, (int8_t)(source + from_fusion)};
    }
    return w;
}

/* getPrevolutionMoves(context, includeEvolutionMoves, includeRelearnerMoves, fromFusion). Upstream reads
 * every stage's moves for the primary's form index, the fusion's chain included. */
static int prevolution_moves(const gc_mon *m, bool evo, bool relearn, bool from_fusion, row *out, int cap)
{
    static row moves[ROWS_MAX];
    const pr_pokemon *p = &m->b;
    const int base = from_fusion ? p->fusion_species : p->species;
    if (!base) return 0;
    /* evolutionLine = [...getPrevolutionChain(base), base]: the nearest prevolution first, the root next to
     * last, the species itself last. Only the first entry counts as `index 0` below. */
    int line[16], n_line = 0;
    {
        const pr_species *sp = gc_species(base);
        for (int id = sp ? sp->prevolution : -1, guard = 0; id > 0 && guard < 14; guard++) {
            line[n_line++] = id;
            sp = gc_species(id);
            id = sp ? sp->prevolution : -1;
        }
        line[n_line++] = base;
    }
    int w = 0;
    for (int k = 0; k < n_line; k++) {
        const int index = k;
        const bool is_prevo = k < n_line - 1;
        const int n = gc_species_level_moves(line[k], p->form, moves, ROWS_MAX);
        if (n < 0) return -1;
        for (int i = 0; i < n; i++) {
            const int level = moves[i].level;
            const bool include_level_one = !index || level > 1 || relearn;
            int source;
            if (relearn && level == -1) source = is_prevo ? PR_LEARN_SOURCE_PREVO : PR_LEARN_SOURCE_RELEARN;
            else if (evo && level == 0) source = is_prevo ? PR_LEARN_SOURCE_PREVO : PR_LEARN_SOURCE_EVOLUTION;
            else if (include_level_one && (!is_prevo || level <= p->level))
                source = is_prevo ? PR_LEARN_SOURCE_PREVO : PR_LEARN_SOURCE_LEVEL;
            else continue;
            if (w >= cap) return -1;
            out[w++] = (row){(int16_t)level, moves[i].move, (int8_t)(source + from_fusion)};
        }
    }
    return w;
}

/* filterAndSortLevelMoves(context, levelMoves, includeEvolutionMoves, includeRelearnerMoves): sorted by level,
 * then by base source (a stable sort); in place, returns the new length */
static int filter_and_sort(const gc_mon *m, int starting_level, row *rows, int n, bool evo, bool relearn)
{
    const int level_cap = m->b.level;
    for (int i = 1; i < n; i++) {
        const row v = rows[i];
        int j = i;
        while (j > 0 && (rows[j - 1].level > v.level
                         || (rows[j - 1].level == v.level && base_source(rows[j - 1].source) > base_source(v.source)))) {
            rows[j] = rows[j - 1];
            j--;
        }
        rows[j] = v;
    }
    /* moves the species gets by level above its level, and the ones it already learns by level */
    static uint8_t above[PR_MOVE_COUNT], own[PR_MOVE_COUNT], seen[PR_MOVE_COUNT];
    memset(above, 0, sizeof above);
    memset(own, 0, sizeof own);
    memset(seen, 0, sizeof seen);
    for (int i = 0; i < n; i++) {
        if (base_source(rows[i].source) != PR_LEARN_SOURCE_LEVEL) continue;
        if (rows[i].level > level_cap) above[rows[i].move] = 1; else own[rows[i].move] = 1;
    }
    int w = 0;
    for (int i = 0; i < n; i++) {
        const row r = rows[i];
        const bool is_relearner = r.level < starting_level;
        const bool allowed_evolution_move = r.level == 0 && evo;
        const bool is_level_source = base_source(r.source) == PR_LEARN_SOURCE_LEVEL;
        const bool own_from_non_level = own[r.move] && !is_level_source;
        const bool locked_prevo = above[r.move] && (r.source == PR_LEARN_SOURCE_PREVO || r.source == PR_LEARN_SOURCE_FUSION_PREVO);
        if (r.level > level_cap || own_from_non_level || locked_prevo
            || !(relearn || !is_relearner || allowed_evolution_move))
            continue;
        if (seen[r.move]) continue;   /* getUniqueMoves, after the filter */
        seen[r.move] = 1;
        rows[w++] = r;
    }
    return w;
}

int gc_level_moves(const gc_mon *m, int starting_level, bool evo, bool prevo, bool relearn, gc_learn_row *out, int cap)
{
    static row levels[ROWS_MAX];
    const pr_pokemon *p = &m->b;
    const bool is_fusion = p->fusion_species != 0;
    if (relearn) evo = true;   /* relearner moves inherently allow evolution moves */
    int n = prevo ? prevolution_moves(m, evo, relearn, false, levels, ROWS_MAX)
                  : regular_level_moves(m, evo, relearn, false, levels, ROWS_MAX);
    if (n < 0) return -1;
    if (is_fusion) {
        const int k = prevo ? prevolution_moves(m, evo, relearn, true, levels + n, ROWS_MAX - n)
                            : regular_level_moves(m, evo, relearn, true, levels + n, ROWS_MAX - n);
        if (k < 0) return -1;
        n += k;
    }
    n = filter_and_sort(m, starting_level, levels, n, evo, relearn);
    if (n > cap) return -1;
    memcpy(out, levels, (size_t)n * sizeof *out);
    return n;
}

int gc_dex_level_moves(int species, int form, gc_learn_row *out, int cap)
{
    static gc_mon m;
    memset(&m, 0, sizeof m);
    m.b.species = species;
    m.b.form = form;
    m.b.level = 100;
    const int value = rnd_ctx.value;
    rnd_ctx.value = 0;   /* the Pokedex shows the real learnsets; the seed stays */
    const int n = gc_level_moves(&m, 1, true, true, true, out, cap);
    rnd_ctx.value = value;
    return n;
}

/* postEvolve: getLevelMoves({startingLevel: lastLevel + 1, includeEvolutionMoves}) filtered to the evolution moves (level 0)
 * of the evolved form. The starting level does not matter to level-0 rows (the evolution moves are always allowed). */
int gc_evolution_moves(const gc_mon *m, uint16_t *out, int max)
{
    gc_learn_row rows[64];
    const int n = gc_level_moves(m, m->b.level + 1, true, false, false, rows, 64);
    int k = 0;
    for (int i = 0; i < n && k < max; i++) if (rows[i].level == 0) out[k++] = rows[i].move;
    return k;
}

/* PokemonSpeciesForm.getRootSpeciesId(true): back along the prevolutions until a starter */
static int root_species_for_starter(int species)
{
    for (int guard = 0; guard < 15; guard++) {
        const pr_species *sp = gc_species(species);
        if (!sp || sp->prevolution <= 0 || gc_starter_cost(species) >= 0) break;
        species = sp->prevolution;
    }
    return species;
}

/* PlayerPokemon.getUnlockedEggMoves(): speciesEggMoves[metSpecies], or of the root starter when the Pokemon's
 * metSpecies has none; the ones the player unlocked (starterData.eggMoves bits). game-core keeps no
 * metSpecies: a starter's is its root species, which is what the current species resolves to. */
int gc_unlocked_egg_moves(const gc_run *run, const gc_mon *m, uint16_t out[4])
{
    int n = 0;
    const int species = root_species_for_starter(m->b.species);
    for (int i = 0; i < gc_starter_egg_moves_count; i++) {
        const gc_starter_egg_moves *e = &gc_starter_egg_moves_data[i];
        if (e->species != species) continue;
        const unsigned unlocked = run->sys && species <= GC_MAX_SPECIES_ID ? run->sys->starters[species].egg_moves : 0;
        for (int k = 0; k < 4; k++)
            if ((unlocked & (1u << k)) && e->egg_moves[k]) out[n++] = e->egg_moves[k];
        break;
    }
    return n;
}

/* PokemonSpeciesForm.getRootSpeciesId(false): back along the prevolutions to the first stage */
int gc_root_species(int species)
{
    for (int guard = 0; guard < 15; guard++) {
        const pr_species *sp = gc_species(species);
        if (!sp || sp->prevolution <= 0) break;
        species = sp->prevolution;
    }
    return species;
}

/* Pokemon.getEggMoves(): speciesEggMoves[getSpeciesForm().getRootSpeciesId()], all four, unlocked or not */
int gc_egg_moves(const gc_mon *m, uint16_t out[4])
{
    const int species = gc_root_species(m->b.species);
    for (int i = 0; i < gc_starter_egg_moves_count; i++) {
        const gc_starter_egg_moves *e = &gc_starter_egg_moves_data[i];
        if (e->species != species) continue;
        int n = 0;
        for (int k = 0; k < 4; k++) if (e->egg_moves[k]) out[n++] = e->egg_moves[k];
        return n;
    }
    return 0;
}

/* species.getTms(getFormKey()) of one species form (speciesDataRegistry.getTms: its own list plus the prevolutions'
 * are all in the generated pr_tm_lists row). A form index past the species' forms (no Pokemon has one) is read as the base form */
static bool form_tms_have(int species, int form, int move)
{
    int lo = 0, hi = pr_reward_species_count - 1;
    const pr_reward_species *s = NULL;
    while (lo <= hi && !s) {
        const int mid = (lo + hi) / 2;
        const int id = pr_reward_species_data[mid].id;
        if (id == species) s = &pr_reward_species_data[mid];
        else if (id < species) lo = mid + 1;
        else hi = mid - 1;
    }
    if (!s) return false;
    const int f = s->n_forms && form >= 0 && form < s->n_forms ? form : 0;
    const pr_tm_list *l = &pr_tm_lists[pr_reward_forms[s->form_start + f].tms];
    for (unsigned i = 0; i < l->n; i++) if (pr_tm_pool[l->start + i] == move) return true;
    return false;
}

/* tmPoolTiers' keys, ascending (Object.keys of an object with integer keys): the global TM list the Moveset Randomizer shuffles */
static int global_tm_list(const uint16_t **out)
{
    static uint16_t list[PR_REWARD_MAX_TM_SET];
    static int n = -1;
    if (n < 0) {
        n = 0;
        for (int i = 0; i < pr_tm_tier_count && i < PR_MOVE_COUNT && n < PR_REWARD_MAX_TM_SET; i++)
            if (pr_tm_tier[i] >= 0) list[n++] = (uint16_t)i;
    }
    *out = list;
    return n;
}

/* applyPlayerTMCompatibility / applyEnemyTMCompatibility: the first `count` of randSeedShuffle(the global TM list) rolled on the run seed at
 * 500 * species (Phaser's shuffle: for i from the end, j = integerInRange(0, i), swap). One entry is kept: a party screen asks for one species
 * many times. Returns the number of TMs written (count, or fewer when the global list is shorter) */
int gc_moveset_randomizer_tms(int species, int count, uint16_t *out)
{
    static uint16_t shuffled[PR_REWARD_MAX_TM_SET];
    static int cached_species = -1, cached_n;
    static pr_seedstr cached_seed;
    const uint16_t *global;
    const int n = global_tm_list(&global);
    if (cached_species != species || cached_seed.len != rnd_ctx.seed.len || memcmp(cached_seed.u, rnd_ctx.seed.u, rnd_ctx.seed.len * sizeof(uint16_t))) {
        pr_seedstr s;
        pr_rng r;
        pr_seed_shift(&s, &rnd_ctx.seed, 500 * species);
        pr_rng_sow(&r, &s);
        memcpy(shuffled, global, (size_t)n * sizeof shuffled[0]);
        for (int i = n - 1; i > 0; i--) {
            const int j = pr_rng_integer_in_range(&r, 0, i);
            const uint16_t t = shuffled[i];
            shuffled[i] = shuffled[j];
            shuffled[j] = t;
        }
        cached_species = species;
        cached_n = n;
        cached_seed = rnd_ctx.seed;
    }
    const int k = count < cached_n ? count : cached_n;
    memcpy(out, shuffled, (size_t)k * sizeof out[0]);
    return k;
}

/* the Set getCompatibleTms starts from: the species form's TMs, then the fusion's, each once, in that order. Returns its size, or -1 when it
 * does not fit `cap` */
static int own_tm_set(const gc_mon *m, uint16_t *out, int cap)
{
    int n = 0;
    for (int part = 0; part < 2; part++) {
        const int species = part ? m->b.fusion_species : m->b.species, form = part ? m->b.fusion_form : m->b.form;
        if (!species) break;
        int lo = 0, hi = pr_reward_species_count - 1;
        const pr_reward_species *s = NULL;
        while (lo <= hi && !s) {
            const int mid = (lo + hi) / 2, id = pr_reward_species_data[mid].id;
            if (id == species) s = &pr_reward_species_data[mid];
            else if (id < species) lo = mid + 1;
            else hi = mid - 1;
        }
        if (!s) continue;
        const int f = s->n_forms && form >= 0 && form < s->n_forms ? form : 0;
        const pr_tm_list *l = &pr_tm_lists[pr_reward_forms[s->form_start + f].tms];
        for (unsigned i = 0; i < l->n; i++) {
            const uint16_t tm = pr_tm_pool[l->start + i];
            bool dup = false;
            for (int k = 0; k < n && !dup; k++) dup = out[k] == tm;
            if (dup) continue;
            if (n >= cap) return -1;
            out[n++] = tm;
        }
    }
    return n;
}

/* getCompatibleTms(false, false, false) as a list: the Set of the species form's and the fusion's TMs (even while transformed), then
 * PLAYER_TM_COMPATIBILITY: with the Moveset Randomizer the first as many of the shuffled global list. -1 when it does not fit */
int gc_mon_compatible_tms(const gc_mon *m, uint16_t *out, int cap)
{
    const int n = own_tm_set(m, out, cap);
    if (n < 0 || !rnd_ctx.value) return n;
    return gc_moveset_randomizer_tms(m->b.species, n, out);
}

/* applyMysteryEncounterMovesetModify: an enemy Pokemon a mystery encounter's config gives a moveSet (initBattleWithEnemyConfig; the seven encounters
 * that call this are Absolute Avarice, Clowning Around, the Mysterious Chest, the Expert Pokemon Breeder, the Strong Stuff, the Winstrate Challenge and
 * Trash to Treasure: each call site is theirs) gets four fresh moves instead: the first four of randSeedShuffle(validMoveIds), rolled on the run seed
 * at the Pokemon's id. False (nothing changed) when the randomizer is off. */
bool gc_me_randomize_moveset(gc_mon *m)
{
    if (!rnd_ctx.value) return false;
    static uint16_t shuffled[PR_MOVE_COUNT];
    int count;
    const uint16_t *valid = gc_moveset_randomizer_moves(&count);
    if (count < 4) return false;
    pr_seedstr s;
    pr_rng r;
    pr_seed_shift(&s, &rnd_ctx.seed, (int)m->b.id);
    pr_rng_sow(&r, &s);
    memcpy(shuffled, valid, (size_t)count * sizeof shuffled[0]);
    for (int i = count - 1; i > 0; i--) {
        const int j = pr_rng_integer_in_range(&r, 0, i);
        const uint16_t t = shuffled[i];
        shuffled[i] = shuffled[j];
        shuffled[j] = t;
    }
    memset(m->b.moves, 0, sizeof m->b.moves);
    memset(m->b.pp_used, 0, sizeof m->b.pp_used);
    memset(m->b.pp_up, 0, sizeof m->b.pp_up);
    m->b.n_moves = 0;
    for (int k = 0; k < 4; k++) { m->b.max_pp_override[k] = -1; gc_mon_set_move(m, k, shuffled[k]); }
    return true;
}

static bool tm_compatible(const gc_mon *m, int move)
{
    if (!m || move <= 0 || move >= PR_MOVE_COUNT) return false;
    if (rnd_ctx.value) {
        uint16_t list[PR_REWARD_MAX_TM_SET];
        const int n = gc_mon_compatible_tms(m, list, PR_REWARD_MAX_TM_SET);
        for (int i = 0; i < n; i++) if (list[i] == move) return true;
        return false;
    }
    return form_tms_have(m->b.species, m->b.form, move)
        || (m->b.fusion_species && form_tms_have(m->b.fusion_species, m->b.fusion_form, move));
}

/* TmModifierType.selectFilter calls isTmCompatible(move, true), which excludes
 * Pokemon.moveset (permanent moves), not getMoveset()'s temporary override. */
bool gc_mon_can_learn_tm(const gc_mon *m, int move)
{
    if (!tm_compatible(m, move)) return false;
    for (int i = 0; i < m->b.n_moves; i++) if (m->b.moves[i] == move) return false;
    return true;
}

/* PartySlot displays getMoveset()'s effective moves first, then compatibility.
 * A displayed Learned/Able label is therefore not itself the teaching filter. */
int gc_mon_tm_state(const gc_mon *m, int move)
{
    if (!m || move <= 0 || move >= PR_MOVE_COUNT) return 0;
    for (int i = 0; i < PR_N_MOVES(&m->b); i++) if (PR_MOVES(&m->b)[i] == move) return 2;
    return tm_compatible(m, move);
}

/* CanLearnMoveRequirement.getAllPokemonMoves(pkm) includes the move: getLevelMoves() with its defaults (startingLevel =
 * the level, nothing extra: the move learned at exactly this level), getCompatibleTms() (the species' TMs for its form
 * and the fusion's) and getEggMoves() */
bool gc_can_learn_move(const gc_mon *m, int move)
{
    gc_learn_row rows[64];
    const int n = gc_level_moves(m, m->b.level, false, false, false, rows, 64);
    for (int i = 0; i < n; i++) if (rows[i].move == move) return true;
    if (tm_compatible(m, move)) return true;
    uint16_t egg[4];
    const int ne = gc_egg_moves(m, egg);
    for (int i = 0; i < ne; i++) if (egg[i] == move) return true;
    return false;
}

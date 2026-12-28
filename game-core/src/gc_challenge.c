/* Challenge Mode (GAME_MODES_CHALLENGE): the thirteen challenges' values, and the rules of the ones game-core plays.
 *
 * Upstream's Challenge (src/data/challenge.ts) is a value 0..maxValue and a set of hooks that game code reads through applyChallenges
 * (src/utils/challenge-utils.ts). Challenge Mode is Classic (isClassic) with every challenge listed, so the run, its fixed battles, its
 * Mystery Encounter waves and its win are Classic's; what the challenges change is here and in the places that call this file.
 *
 * Upstream lists eleven challenges in Challenge Mode (initChallenges: allChallenges; the Ability Randomizer is the one 1.12.3.0 adds). LOWER_MAX_STARTER_COST and LOWER_STARTER_POINTS have a class
 * and an id, but are not in that list: a game mode never has them, setChallengeValue on them does nothing, and the title screen cannot offer
 * them. Here their values must be 0 (gc_challenge_max) so no run ever carries one.
 *
 * Ported (gc_challenge_played_mask): INVERSE_BATTLE, FLIP_STAT and PASSIVES, which are battle rules (battle-core's pr_type_chart_multiplier,
 * pr_calculate_stats and pr_has_passive read them from bt->challenge_flags and bt->challenge_passives, which gc_challenge_sync keeps on run->bt),
 * and FRESH_START, with these hooks:
 *   STARTER_COST           the base cost, the profile's value reduction ignored                         gc_challenge_starter_cost
 *   STARTER_CHOICE         value 1: only the default starters and their evolutions                      gc_challenge_starter_valid
 *   STARTER_SELECT_MODIFY  the profile as a new save has it (getStarterData)                            gc_challenge_starter_view
 *   STARTER_MODIFY         the starter Pokemon as a new save has it                                     gc_challenge_modify_starter
 * and, for every challenge, the win's ribbons (ribbonAwarded, GameOverPhase.awardRibbons)               gc_challenge_ribbon_flags
 * and the run rules:
 *   LIMITED_SUPPORT  SHOP (value 1 keeps the shop) and PARTY_HEAL (value 2 keeps the heal)        pr_run_get_shop_status, pr_run_get_party_heal_status
 *   HARDCORE         SHOP_ITEM / WAVE_REWARD (no revive group), PREVENT_REVIVE (the party heal skips the fainted, revives do nothing),
 *                    POKEMON_FUSION (no fainted fusion), POKEMON_MOVE (no Revival Blessing for the player: battle-core)
 *   LIMITED_CATCH    POKEMON_ADD_TO_PARTY: a catch joins the party only on a biome's first wave (wave % 10 == 1) or after
 *                    Teleporting Hijinks' teleport                                                gc_catch_start
 *   SINGLE_TYPE      STARTER_CHOICE (run-core), the soft step through item form changes, STARTER_SELECT_MODIFY's genders, and
 *                    POKEMON_IN_BATTLE (isAllowedInChallenge): battle-core's pr_challenge_allowed / pr_allowed_in_battle, read from
 *                    bt->challenge_type (gc_challenge_to_battle) by every isActive/isAllowedInBattle site, TurnInitPhase's switch
 *                    (pr_run_turn_init_challenge), the party screens, the rewards' allowed_in_challenge and the win's ribbons
 *   SINGLE_GENERATION STARTER_CHOICE (run-core), STARTER_SELECT_MODIFY's genders (Ralts, Snorunt), POKEMON_IN_BATTLE (pr_challenge_allowed
 *                    on bt->challenge_generation) and FIXED_BATTLES: the generation's evil team, Elite Four and Champion (run-core's
 *                    pr_run_new_battle), with the randSeedItem draws getFixedBattle makes on the scene's RNG at newBattle, at the
 *                    VictoryPhase of 182 and 186 and at the SelectBiomePhase of 190 without the party heal (gc_phases.c)
 *   MOVESET_RANDOMIZER  LEVEL_UP_MOVESET (gc_species_level_moves: every species' learnset), STARTER_MODIFY (the starters' first three level moves and
 *                    a STAB fallback; the egg-move validation), MOVESET_MODIFY (the wave 200 Eternatus' four Metronomes: run-core), PLAYER_TM_COMPATIBILITY
 *                    (gc_mon_compatible_tms: the party screen's TM check and the TM rewards' draw through reward-core's tm_compat) and
 *                    ENEMY_TM_COMPATIBILITY (gc_moveset_randomizer_tms in the trainers' TM pool), AI_MOVE_GENERATION_EGG_POOL and _SUPERCEDED_MAP (gc_movegen.c:
 *                    both emptied), MODIFY_EVOLUTIONS (value 2: gc_mon.c getEvolution), ME_MOVESET_MODIFY (gc_me_randomize_moveset, at the seven
 *                    encounters' configs) and EGG_MOVE_RELEARN_AVAILABILITY (the Memory Mushroom's egg moves are off)
 *   ABILITY_RANDOMIZER  SPECIES_ABILITY_MODIFY and PASSIVE_ABILITY_MODIFY (battle-core's ability_randomizer.c: PokemonSpeciesForm.getAbility and the species'
 *                    passive roll on the run seed, read by pr_get_ability and pr_get_passive_ability and by gc_form_ability at a Pokemon's creation), STARTER_COST
 *                    (seven species re-priced before the candy reductions: gc_starter_value; not with Fresh Start on, which answers first), ME_DISALLOWED
 *                    (Training Session: gc_mystery.c's table) and the win's ribbons and the other challenges' achievements, which it blocks
 * All eleven challenges of allChallenges are played now: gc_challenges_unplayed stays as the guard for a flag no build plays.
 *
 * Checked against the pinned upstream by tests/challenge-starters.producer.test.ts (tools/challengestartersdiff.sh). */
#include "internal.h"
#include "pr_item_forms.h"

static const uint8_t challenge_max[GC_CHALLENGE_COUNT] = {
    9,  /* SINGLE_GENERATION */
    18, /* SINGLE_TYPE */
    0,  /* LOWER_MAX_STARTER_COST: not in allChallenges (see above) */
    0,  /* LOWER_STARTER_POINTS: likewise */
    2,  /* FRESH_START */
    1,  /* INVERSE_BATTLE */
    1,  /* FLIP_STAT */
    1,  /* LIMITED_CATCH */
    3,  /* LIMITED_SUPPORT */
    1,  /* HARDCORE */
    2,  /* PASSIVES */
    2,  /* MOVESET_RANDOMIZER */
    3,  /* ABILITY_RANDOMIZER */
};

int gc_challenge_max(int challenge)
{
    return challenge >= 0 && challenge < GC_CHALLENGE_COUNT ? challenge_max[challenge] : -1;
}

uint32_t gc_challenge_played_mask(void)
{
    return (1u << CHALLENGES_FRESH_START) | (1u << CHALLENGES_INVERSE_BATTLE) | (1u << CHALLENGES_FLIP_STAT) | (1u << CHALLENGES_PASSIVES)
           | (1u << CHALLENGES_LIMITED_CATCH) | (1u << CHALLENGES_LIMITED_SUPPORT) | (1u << CHALLENGES_HARDCORE) | (1u << CHALLENGES_SINGLE_TYPE)
           | (1u << CHALLENGES_SINGLE_GENERATION) | (1u << CHALLENGES_MOVESET_RANDOMIZER)
           | (1u << CHALLENGES_ABILITY_RANDOMIZER);
}

bool gc_challenge_set_valid(const gc_challenge_set *set, const char **why)
{
    if (!set) { if (why) *why = "no challenge values"; return false; }
    for (int i = 0; i < GC_CHALLENGE_COUNT; i++)
        if (set->value[i] > challenge_max[i]) { if (why) *why = "a challenge value above its maximum"; return false; }
    return true;
}

static uint32_t active_flags(const gc_challenge_set *set)
{
    uint32_t f = 0;
    if (set) for (int i = 0; i < GC_CHALLENGE_COUNT; i++) if (set->value[i]) f |= 1u << i;
    return f;
}

/* run.challenge_flags and the fields run-core and battle-core read, from the values */
void gc_challenge_sync(gc_run *run)
{
    pr_run *r = &run->run;
    const gc_challenge_set *set = &run->challenges;
    r->challenge_flags = active_flags(set);
    r->has_challenges = r->challenge_flags != 0;
    r->challenge_generation = set->value[CHALLENGES_SINGLE_GENERATION];
    r->challenge_type = set->value[CHALLENGES_SINGLE_TYPE];
    r->challenge_fresh_start = set->value[CHALLENGES_FRESH_START];
    r->challenge_passives = set->value[CHALLENGES_PASSIVES];
    r->challenge_moveset_randomizer = set->value[CHALLENGES_MOVESET_RANDOMIZER];
    gc_moveset_randomizer_set(r->mode == GAME_MODES_CHALLENGE ? set->value[CHALLENGES_MOVESET_RANDOMIZER] : 0, &r->seed);
    pr_ability_randomizer_set(set->value[CHALLENGES_ABILITY_RANDOMIZER], &r->seed);   /* (a run that is not Challenge Mode has no values) */
    r->challenge_limited_support = set->value[CHALLENGES_LIMITED_SUPPORT];
    /* the battle rules (Inverse Battle, Flip Stat, Passives) are read from the battle: run->bt computes the stats of Pokemon made outside a
     * battle too (the starters, a Mystery Encounter's), so it carries them from here; a battle's setup sets them again */
    gc_challenge_to_battle(run, &run->bt);
    run->bt.challenge_flags_known = true;
}

/* The challenge state battle-core reads (the battle rules, and isAllowedInChallenge's Single Generation and Single Type values), on `bt` */
void gc_challenge_to_battle(const gc_run *run, pr_battle *bt)
{
    const bool challenge = run->run.mode == GAME_MODES_CHALLENGE;
    bt->challenge_flags = challenge ? run->run.challenge_flags : 0;
    if (gc_fm_mod(run, GC_FM_NO_REVIVING)) bt->challenge_flags |= 1u << CHALLENGES_HARDCORE;   /* Revival Blessing fails */
    bt->challenge_flags_known = !run->run.has_challenges || run->run.challenge_flags != 0;
    bt->challenge_passives = challenge ? run->run.challenge_passives : 0;
    bt->challenge_generation = challenge ? run->run.challenge_generation : 0;
    bt->challenge_type = challenge ? run->run.challenge_type : 0;
}

/* Whether the run has an active challenge whose rules game-core does not play yet. An active set nobody told game-core about (run.has_challenges
 * with no flags: a caller that predates the values) counts as unplayed. */
bool gc_challenges_unplayed(const gc_run *run)
{
    if (!run->run.has_challenges) return false;
    if (!run->run.challenge_flags) return true;
    return (run->run.challenge_flags & ~gc_challenge_played_mask()) != 0;
}

/* applyChallenges(POKEMON_ADD_TO_PARTY): LimitedCatchChallenge keeps a catch only when its metWave (the wave it was made in, the current
 * one) is a biome's first (% 10 == 1) or the fight is Teleporting Hijinks' after its teleport */
bool gc_challenge_add_to_party_ok(const gc_run *run)
{
    if (run->run.mode != GAME_MODES_CHALLENGE || !(run->run.challenge_flags & PR_CHALLENGE_LIMITED_CATCH)) return true;
    return gc_int((gc_run *)run)->me_teleport_catch || run->wave % 10 == 1;
}

bool gc_run_set_challenges(gc_run *run, const gc_challenge_set *set, const char **why)
{
    const char *dummy;
    if (!why) why = &dummy;
    if (run->run.mode != GAME_MODES_CHALLENGE) { *why = "not a Challenge Mode run"; return false; }
    if (run->screen.kind != GC_SCREEN_STARTERS) { *why = "not on the starter screen"; return false; }
    if (!gc_challenge_set_valid(set, why)) return false;
    if (active_flags(set) & ~gc_challenge_played_mask()) { *why = "a challenge that is not ported yet"; return false; }
    run->challenges = *set;
    gc_challenge_sync(run);
    return true;
}

/* ---------------------------------------------------------------- the starter select's rules */
static const gc_challenge_set none;

/* GameData.getSpeciesStarterValue: the value reduction, then the challenges' STARTER_COST (FreshStartChallenge: the base cost) */
double gc_challenge_starter_cost(const gc_system *sys, const gc_challenge_set *set, int species)
{
    /* FreshStartChallenge.applyStarterCost adds the stored value reduction to the cost, so the reductions that follow cancel out; the Ability Randomizer's
     * change (listed after it) still applies (1e55f5b74) */
    if (set && set->value[CHALLENGES_FRESH_START]) return gc_starter_cost(species) + pr_ability_randomizer_cost_delta(species);
    return gc_starter_value(sys, species);
}

/* the species an evolution of `species` leads to, as indexes into gc_evo_data */
static const gc_species_evo *evolutions_of(int species)
{
    int lo = 0, hi = gc_species_evo_count - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (gc_species_evos[mid].id == species) return &gc_species_evos[mid];
        if (gc_species_evos[mid].id < species) lo = mid + 1; else hi = mid - 1;
    }
    return NULL;
}

/* checkSpeciesValidForChallenge without the form-change step (soft false): every STARTER_CHOICE hook on the species and the form's dex props.
 * An out-of-range form index reads the species itself, as speciesDataRegistry.getPokemonSpeciesForm does */
static bool choice_valid(const gc_challenge_set *set, int species, int form)
{
    const pr_species *sp = gc_species(species);
    if (!sp) return false;
    if (form < 0 || form >= sp->nforms) form = 0;
    /* Single Generation, Single Type and Fresh Start: run-core's rules (challenges.c) */
    pr_run tmp;
    memset(&tmp, 0, sizeof tmp);
    tmp.mode = GAME_MODES_CHALLENGE;
    tmp.has_challenges = true;
    tmp.challenge_flags = active_flags(set);
    tmp.challenge_generation = set->value[CHALLENGES_SINGLE_GENERATION];
    tmp.challenge_type = set->value[CHALLENGES_SINGLE_TYPE];
    tmp.challenge_fresh_start = set->value[CHALLENGES_FRESH_START];
    return pr_run_challenge_starter_allowed(&tmp, species, form);
}

/* checkSpeciesValidForChallenge(species, props, soft = true): the form in props passes, or (a species with form changes) one of its form
 * changes whose trigger has an item ("item" in trigger: SpeciesFormChangeItemTrigger, the mega stones, plates, memories and the like) leads
 * to a form that passes. battle-core's item-form registrations (pr_item_form_rules) are those changes: their `to` is the form. */
static bool species_valid_soft(const gc_challenge_set *set, int species, int form)
{
    if (choice_valid(set, species, form)) return true;
    for (int i = 0; i < PR_ITEM_FORM_RULE_COUNT; i++) {
        const pr_item_form_rule *r = &pr_item_form_rules[i];
        if (r->species == species && choice_valid(set, species, r->to)) return true;
    }
    return false;
}

/* checkStarterValidForChallenge(starterId, props, soft). With `soft` the starter also passes when it or one of its evolutions does
 * (checkSpeciesValidForChallenge with soft: its item form changes count); the party select allows such a starter next to a valid one. An
 * evolution whose preFormKey is not the starter's form is not followed. */
bool gc_challenge_starter_valid(const gc_challenge_set *set, int species, int form, bool soft)
{
    if (!set) set = &none;
    if (!soft) return choice_valid(set, species, form);
    const pr_form *own = gc_form(species, form);
    const char *own_key = own ? own->form_key : NULL;
    uint16_t stack[64];
    int n = 0;
    stack[n++] = (uint16_t)species;
    while (n > 0) {
        const int checking = stack[--n];
        if (species_valid_soft(set, checking, form)) return true;
        const gc_species_evo *ev = evolutions_of(checking);
        if (!ev) continue;
        for (int k = 0; k < ev->n; k++) {
            const gc_evo *e = &gc_evo_data[ev->start + k];
            if (e->pre_form != -1 && e->pre_form != -3) {
                /* `!e.preFormKey || e.preFormKey === species.forms[props.formIndex].formKey`, the starter's own form against the evolving
                 * species' key. An empty key ("") is falsy and is followed like none: -3 (no form has it: Hisuian Basculin, Dunsparce) or a
                 * form whose key is "" */
                const pr_form *pf = e->pre_form >= 0 ? gc_form(checking, e->pre_form) : NULL;
                if (!(pf && !pf->form_key[0]) && (!pf || !own_key || strcmp(pf->form_key, own_key))) continue;
            }
            if (n < (int)(sizeof stack / sizeof stack[0])) stack[n++] = e->species;
        }
    }
    return false;
}

/* The party select's challenge rules: every member is valid, or (next to a valid one) one an evolution of which is (checkStarterValidForChallenge
 * with soft = isPartyValid), and the party starts only with at least one valid member (isPartyValid). `why` is the locale key / reason on a refusal. */
bool gc_challenge_party_ok(const gc_challenge_set *set, const gc_starter *team, int n, const char **why)
{
    const char *dummy;
    if (!why) why = &dummy;
    bool any_valid = false;
    for (int i = 0; i < n; i++) {
        const bool valid = gc_challenge_starter_valid(set, team[i].species, team[i].form, false);
        if (!valid && !gc_challenge_starter_valid(set, team[i].species, team[i].form, true)) {
            *why = "a starter this challenge does not allow";
            return false;
        }
        any_valid |= valid;
    }
    if (!any_valid) { *why = "starterSelectUiHandler:invalidParty"; return false; }
    return true;
}

/* The species whose forms Fresh Start takes back to the default one (FreshStartChallenge: Pikachu, Eevee, Pichu, Rotom, Meloetta) */
static bool fresh_start_form_reset(int species)
{
    return species == SPECIES_ID_PIKACHU || species == SPECIES_ID_EEVEE || species == SPECIES_ID_PICHU || species == SPECIES_ID_ROTOM
           || species == SPECIES_ID_MELOETTA;
}

/* getStarterData(starterId): a copy of the profile's dex and starter entries with every STARTER_SELECT_MODIFY applied */
void gc_challenge_starter_view(const gc_system *sys, const gc_challenge_set *set, int species, gc_starter_view *out)
{
    memset(out, 0, sizeof *out);
    if (!sys || species <= 0 || species > GC_MAX_SPECIES_ID) return;
    const gc_dex_entry *d = &sys->dex[species];
    const gc_starter_entry *s = &sys->starters[species];
    out->caught_attr = d->caught_attr;
    out->nature_attr = d->nature_attr;
    out->ability_attr = s->ability_attr;
    out->passive_attr = s->passive_attr;
    out->value_reduction = s->value_reduction;
    out->egg_moves = s->egg_moves;
    memcpy(out->ivs, d->ivs, 6);
    if (set && set->value[CHALLENGES_FRESH_START]) {
        out->egg_moves = 0;                                   /* all egg moves */
        out->ability_attr &= 1u | 2u;                         /* hidden ability */
        out->passive_attr = 0;
        out->value_reduction = 0;
        /* natures except the neutral ones: Hardy, Docile, Serious, Bashful, Quirky (bit nature + 1) */
        out->nature_attr &= (1u << 1) | (1u << 7) | (1u << 13) | (1u << 19) | (1u << 25);
        for (int i = 0; i < 6; i++) if (out->ivs[i] > 15) out->ivs[i] = 15;
        if (fresh_start_form_reset(species)) out->caught_attr &= 0xFF;   /* (DexAttr.DEFAULT_FORM << 1) - 1: no forms but the default */
    }
    /* applyChallenges runs `ret ||= c.applyStarterSelectModify(..)`: once one challenge answers true the later ones are not called. Fresh
     * Start, Single Generation and Single Type always answer true, so only the first of them that is on (in allChallenges' order) applies.
     * DexAttr.MALE 4, FEMALE 8: the gender a form of the line needs to be of the challenge's generation or type */
    if (!set || set->value[CHALLENGES_FRESH_START]) return;
    if (set->value[CHALLENGES_SINGLE_GENERATION]) {
        if (set->value[CHALLENGES_SINGLE_GENERATION] == 4) {   /* SingleGenerationChallenge: Ralts male (Gallade), Snorunt female (Froslass) */
            if (species == SPECIES_ID_RALTS) out->caught_attr &= ~(uint64_t)8;
            if (species == SPECIES_ID_SNORUNT) out->caught_attr &= ~(uint64_t)4;
        }
        return;
    }
    if (set->value[CHALLENGES_SINGLE_TYPE]) {
        const int type = set->value[CHALLENGES_SINGLE_TYPE] - 1;
        if (species == SPECIES_ID_RALTS && type == POKEMON_TYPE_FIGHTING) out->caught_attr &= ~(uint64_t)8;
        else if (species == SPECIES_ID_SNORUNT && type == POKEMON_TYPE_GHOST) out->caught_attr &= ~(uint64_t)4;
        else if (species == SPECIES_ID_BURMY) {
            if (type == POKEMON_TYPE_FLYING) out->caught_attr &= ~(uint64_t)8;   /* Mothim */
            else if (type == POKEMON_TYPE_GRASS || type == POKEMON_TYPE_GROUND || type == POKEMON_TYPE_STEEL) out->caught_attr &= ~(uint64_t)4;   /* Wormadam */
        }
    }
}

/* ChallengeType.STARTER_MODIFY on a starter Pokemon (SelectStarterPhase.initBattle, after its nickname and fusion): Fresh Start takes it back
 * to what a new save's starter is. The stats are recalculated here: upstream does at the first battle's updateModifiers, nothing in between
 * reads them. */
/* MovesetRandomizerChallenge.applyStarterModify: the starter's first three level 1-5 moves of the randomized learnset, and a STAB move of the
 * species' first type when none of them attacks (a fourth slot is taken by it, else the first is replaced). applyChallenges stops at the
 * first challenge that answers true, and Fresh Start (listed first) always does: with both on, only Fresh Start's rules apply. */
static void randomizer_modify_starter(gc_run *run, gc_mon *m)
{
    static const uint16_t stab[18] = {   /* getFallbackStabMove, by PokemonType 0..17 */
        MOVE_ID_POUND, MOVE_ID_ROCK_SMASH, MOVE_ID_PECK, MOVE_ID_ACID, MOVE_ID_MUD_SLAP, MOVE_ID_ROCK_THROW, MOVE_ID_POUNCE, MOVE_ID_LICK,
        MOVE_ID_METAL_CLAW, MOVE_ID_EMBER, MOVE_ID_WATER_GUN, MOVE_ID_LEAFAGE, MOVE_ID_THUNDER_SHOCK, MOVE_ID_CONFUSION, MOVE_ID_POWDER_SNOW,
        MOVE_ID_TWISTER, MOVE_ID_PURSUIT, MOVE_ID_FAIRY_WIND};
    pr_pokemon *p = &m->b;
    gc_learn_row rows[128];
    const int total = gc_level_moves(m, 1, false, false, false, rows, 128);
    uint16_t list[4];
    int nl = 0;
    for (int i = 0; i < total && nl < 3; i++) list[nl++] = rows[i].move;
    bool attacks = false;
    for (int i = 0; i < nl; i++) attacks |= pr_move_is_attack(list[i]);
    if (!attacks) {
        const pr_species *sp = gc_species(p->species);
        const pr_form *f0 = gc_form(p->species, 0);
        const int type = f0 ? f0->type1 : (sp ? 0 : -1);
        const uint16_t fallback = type >= 0 && type < 18 ? stab[type] : MOVE_ID_TACKLE;
        if (nl < 4) list[nl++] = fallback; else list[0] = fallback;
    }
    p->n_moves = 0;
    for (int i = 0; i < 4; i++) { p->moves[i] = 0; p->pp_used[i] = 0; p->pp_up[i] = 0; p->max_pp_override[i] = -1; }
    for (int i = 0; i < nl; i++) pr_set_original_move(p, i, list[i]);
}

static void clear_moves(pr_pokemon *p)
{
    p->n_moves = 0;
    for (int i = 0; i < 4; i++) { p->moves[i] = 0; p->pp_used[i] = 0; p->pp_up[i] = 0; p->max_pp_override[i] = -1; }
}

/* Pokemon.tryPopulateMoveset(starter.moveset) validates the handed moves (PokemonSpeciesForm.validateStarterMoveset): each must be one of the root's
 * egg moves the profile has unlocked, or a move the species form's level moves (the randomized ones, with the Moveset Randomizer) hold at level
 * 5 or lower (upstream's test is `l <= 5`, evolution and relearn rows included). One that fails leaves the starter without moves. */
static void validate_starter_moveset(gc_run *run, gc_mon *m)
{
    const pr_pokemon *p = &m->b;
    static gc_learn_row rows[768];
    const int total = gc_species_level_moves(p->species, p->form, rows, 768);
    const int root = gc_root_species(p->species);
    for (int i = 0; i < p->n_moves; i++) {
        bool ok = false;
        for (int e = 0; e < gc_starter_egg_moves_count && !ok; e++) {
            const gc_starter_egg_moves *eg = &gc_starter_egg_moves_data[e];
            if (eg->species != root) continue;
            for (int k = 0; k < 4; k++)
                if (eg->egg_moves[k] == p->moves[i] && run->sys && root <= GC_MAX_SPECIES_ID && (run->sys->starters[root].egg_moves & (1u << k))) ok = true;
        }
        for (int k = 0; k < total && !ok; k++) ok = rows[k].move == p->moves[i] && rows[k].level <= 5;
        if (!ok) { clear_moves(&m->b); return; }
    }
}

void gc_challenge_modify_starter(gc_run *run, gc_mon *m)
{
    if (run->run.mode != GAME_MODES_CHALLENGE) return;
    if (run->challenges.value[CHALLENGES_MOVESET_RANDOMIZER]) validate_starter_moveset(run, m);
    if (!run->challenges.value[CHALLENGES_FRESH_START]) {
        if (run->challenges.value[CHALLENGES_MOVESET_RANDOMIZER]) randomizer_modify_starter(run, m);
        return;
    }
    pr_pokemon *p = &m->b;
    const pr_species *sp = gc_species(p->species);
    if (!sp) return;

    m->ability_index %= 2;   /* always the base ability: a hidden one wraps to the first */
    p->ability_index = (int8_t)m->ability_index;
    p->passive_flag = false;

    /* moveset: keep what is a level 1-5 move of the species, then fill the empty slots with the level 1-5 moves not known, in learnset order */
    uint16_t valid[64], list[4];
    uint8_t vlev[64];
    int nv = 0, nl = 0;
    /* species.getLevelMoves() = levelMoves + formLevelMoves[forms[0].formKey] (no duplicate removal), the Moveset Randomizer's rows when it is on,
     * stable-sorted by level */
    static gc_learn_row rows[256];
    const int cap = (int)(sizeof valid / sizeof valid[0]);
    const int total = gc_species_level_moves(p->species, 0, rows, (int)(sizeof rows / sizeof rows[0]));
    for (int i = 0; i < total && nv < cap; i++)
        if (rows[i].level >= 1 && rows[i].level <= 5) { vlev[nv] = (uint8_t)rows[i].level; valid[nv++] = rows[i].move; }
    for (int i = 0; i < p->n_moves && nl < 4; i++)
        for (int k = 0; k < nv; k++) if (valid[k] == p->moves[i]) { list[nl++] = p->moves[i]; break; }
    if (nl < 4) {
        const int known = nl;
        for (int k = 0; k < nv && nl < 4; k++) {
            bool have = false;
            for (int j = 0; j < known; j++) have |= list[j] == valid[k];
            if (!have) list[nl++] = valid[k];
        }
    }
    p->n_moves = 0;
    for (int i = 0; i < 4; i++) { p->moves[i] = 0; p->pp_used[i] = 0; p->pp_up[i] = 0; p->max_pp_override[i] = -1; }
    for (int i = 0; i < nl; i++) pr_set_original_move(p, i, list[i]);

    m->luck = 0;   /* no luck, even if shiny */
    if (p->form > 0 && fresh_start_form_reset(p->species)) p->form = 0;
    for (int i = 0; i < 6; i++) if (p->ivs[i] > 15) p->ivs[i] = 15;
    {
        const pr_form *f0 = gc_form(p->species, 0);
        if (f0) p->tera_type = f0->type1;   /* always the primary tera type: the species' own first type */
    }
    const pr_form *f = gc_form(p->species, p->form);
    if (f) p->base_ability = p->ability = (uint16_t)gc_form_ability(p->species, f, m->ability_index);
    pr_update_passive(&run->bt, p);
    pr_calculate_stats(&run->bt, p);
}

/* ---------------------------------------------------------------- the win's ribbons */
/* GameOverPhase.awardRibbons: the ribbons a won run gives each Pokemon of the party (and its prevolutions); 0 = none (Moveset or Ability Randomizer).
 * A Classic run gives the Classic ribbon. In Challenge Mode every challenge with a value adds its own (Challenge.ribbonAwarded); Flip Stat or
 * Inverse Battle keep only their own ribbons, Passives on "all" only the Passives one; otherwise Classic's is added, and the Nuzlocke ribbon
 * when Fresh Start, Limited Catch and Hardcore are all on. */
uint64_t gc_challenge_ribbon_flags(const gc_run *run)
{
    if (run->run.mode != GAME_MODES_CHALLENGE) return GC_RIBBON_CLASSIC;
    const uint8_t *v = run->challenges.value;
    if (v[CHALLENGES_MOVESET_RANDOMIZER] || v[CHALLENGES_ABILITY_RANDOMIZER]) return 0;   /* ribbonBlockChallenges */
    uint64_t f = 0;
    if (v[CHALLENGES_SINGLE_GENERATION]) f |= GC_RIBBON_MONO_GEN_1 << (v[CHALLENGES_SINGLE_GENERATION] - 1);
    if (v[CHALLENGES_SINGLE_TYPE]) f |= GC_RIBBON_MONO_NORMAL << (v[CHALLENGES_SINGLE_TYPE] - 1);
    if (v[CHALLENGES_FRESH_START]) f |= GC_RIBBON_FRESH_START;
    if (v[CHALLENGES_INVERSE_BATTLE]) f |= GC_RIBBON_INVERSE;
    if (v[CHALLENGES_FLIP_STAT]) f |= GC_RIBBON_FLIP_STATS;
    if (v[CHALLENGES_LIMITED_CATCH]) f |= GC_RIBBON_LIMITED_CATCH;
    if (v[CHALLENGES_HARDCORE]) f |= GC_RIBBON_HARDCORE;
    if (v[CHALLENGES_PASSIVES]) f |= GC_RIBBON_PASSIVE;
    switch (v[CHALLENGES_LIMITED_SUPPORT]) {
    case 1: f |= GC_RIBBON_NO_HEAL; break;
    case 2: f |= GC_RIBBON_NO_SHOP; break;
    case 3: f |= GC_RIBBON_NO_HEAL | GC_RIBBON_NO_SHOP | GC_RIBBON_NO_SUPPORT; break;
    default: break;
    }
    const uint64_t flip_or_inverse = f & (GC_RIBBON_FLIP_STATS | GC_RIBBON_INVERSE);
    if (flip_or_inverse) return flip_or_inverse;
    if (v[CHALLENGES_PASSIVES] == 2) return f & GC_RIBBON_PASSIVE;
    f |= GC_RIBBON_CLASSIC;
    if (v[CHALLENGES_FRESH_START] && v[CHALLENGES_LIMITED_CATCH] && v[CHALLENGES_HARDCORE]) f |= GC_RIBBON_NUZLOCKE;
    return f;
}

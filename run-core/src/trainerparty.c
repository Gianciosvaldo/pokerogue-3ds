/* Trainer.genPartyMember (src/field/trainer.ts) for each party member in turn, as the EncounterPhase
 * calls it: the member's own RNG (executeWithSeedOffset on the run seed), the species (partyMemberFuncs
 * use guarded explicit owners or report PR_RUN_UNPORTED_TRAINER; the double named trainers' split signature pools;
 * same-species templates; genNewPartyMemberSpecies; the final getSpeciesForLevel) and addEnemyPokemon up
 * to the moveset, whose form gives the member's types for the next members' balance check. The JS each
 * step replaces is quoted where it happens. */
#include "pr/run.h"
#include <string.h>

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

/* Object.hasOwn(config.partyMemberFuncs, key) */
static bool has_func(const pr_trainer_species *ts, int key)
{
    return key >= -8 && key < 8 && (ts->member_funcs >> (key + 8) & 1);
}

static int seed_item(pr_rng *rng, int n) { return n == 1 ? 0 : pr_rng_integer_in_range(rng, 0, n - 1); }

static int rival_fight(int type)
{
    switch (type) {
    case TRAINER_TYPE_RIVAL: return 1;
    case TRAINER_TYPE_RIVAL_2: return 2;
    case TRAINER_TYPE_RIVAL_3: return 3;
    case TRAINER_TYPE_RIVAL_4: return 4;
    case TRAINER_TYPE_RIVAL_5: return 5;
    case TRAINER_TYPE_RIVAL_6: return 6;
    default: return 0;
    }
}

/* signatureSpecies[TrainerType[type]] without the groups that hold a species already in the party,
 * flattened */
static int filtered_signature(const pr_trainer_species *ts, const pr_trainer_party *party, uint16_t *out)
{
    int n = 0;
    for (int g = 0; g < ts->n_groups; g++) {
        const pr_signature_group *grp = &pr_trainer_signature_groups[ts->group_start + g];
        bool used = false;
        for (int k = 0; k < grp->n && !used; k++)
            for (int m = 0; m < party->n; m++)
                if (party->species[m] == pr_trainer_signature_species[grp->start + k]) used = true;
        if (used) continue;
        for (int k = 0; k < grp->n && n < 64; k++) out[n++] = pr_trainer_signature_species[grp->start + k];
    }
    return n;
}

/* getRandomPartyMemberFunc factories on the three ordinary paired classes.
 * Pools and explicit partner slots are from the pinned trainer-config source. */
int pr_run_gen_pair_closure_member(pr_run *run,const pr_trainer_party_ctx *ctx,
                                  int index,int func_key,pr_enemy_gen *out,int *out_species)
{
    if(!run||!ctx||!out||!out_species)return -1;
    static const uint16_t twins[2][18]={
        {SPECIES_ID_METAPOD,SPECIES_ID_LEDYBA,SPECIES_ID_CLEFFA,SPECIES_ID_MAREEP,SPECIES_ID_WOOPER,SPECIES_ID_TEDDIURSA,SPECIES_ID_REMORAID,SPECIES_ID_HOUNDOUR,SPECIES_ID_SILCOON,SPECIES_ID_PLUSLE,SPECIES_ID_VOLBEAT,SPECIES_ID_SPINDA,SPECIES_ID_BONSLY,SPECIES_ID_PETILIL,SPECIES_ID_SPRITZEE,SPECIES_ID_BOUNSWEET,SPECIES_ID_MILCERY,SPECIES_ID_PICHU},
        {SPECIES_ID_KAKUNA,SPECIES_ID_SPINARAK,SPECIES_ID_IGGLYBUFF,SPECIES_ID_MAREEP,SPECIES_ID_PALDEA_WOOPER,SPECIES_ID_PHANPY,SPECIES_ID_MANTYKE,SPECIES_ID_ELECTRIKE,SPECIES_ID_CASCOON,SPECIES_ID_MINUN,SPECIES_ID_ILLUMISE,SPECIES_ID_SPINDA,SPECIES_ID_MIME_JR,SPECIES_ID_COTTONEE,SPECIES_ID_SWIRLIX,SPECIES_ID_FOMANTIS,SPECIES_ID_FIDOUGH,SPECIES_ID_EEVEE}
    };
    static const uint16_t sisters[2][11]={
        {SPECIES_ID_GASTLY,SPECIES_ID_MISDREAVUS,SPECIES_ID_DRIFLOON,SPECIES_ID_SABLEYE,SPECIES_ID_BANETTE,SPECIES_ID_ESPURR,SPECIES_ID_PUMPKABOO,SPECIES_ID_HATENNA,SPECIES_ID_SINISTEA,SPECIES_ID_GREAVARD,SPECIES_ID_ALOLA_MAROWAK},
        {SPECIES_ID_CLEFFA,SPECIES_ID_AZURILL,SPECIES_ID_TOGEPI,SPECIES_ID_MAWILE,SPECIES_ID_MIMIKYU,SPECIES_ID_ESPURR,SPECIES_ID_SWIRLIX,SPECIES_ID_IMPIDIMP,SPECIES_ID_MILCERY,SPECIES_ID_SNUBBULL,SPECIES_ID_ALOLA_VULPIX}
    };
    static const uint16_t couple[2][8]={
        {SPECIES_ID_NIDORAN_F,SPECIES_ID_MILTANK,SPECIES_ID_SILCOON,SPECIES_ID_SKITTY,SPECIES_ID_ILLUMISE,SPECIES_ID_LUVDISC,SPECIES_ID_ALOLA_VULPIX,SPECIES_ID_GALAR_PONYTA},
        {SPECIES_ID_NIDORAN_M,SPECIES_ID_TAUROS,SPECIES_ID_CASCOON,SPECIES_ID_ELECTRIKE,SPECIES_ID_VOLBEAT,SPECIES_ID_LUVDISC,SPECIES_ID_VULPIX,SPECIES_ID_PONYTA}
    };
    if(func_key<0||func_key>1)return 0;
    const uint16_t *pool;int count;
    if(ctx->enemy.trainer_type==TRAINER_TYPE_TWINS){pool=twins[func_key];count=18;}
    else if(ctx->enemy.trainer_type==TRAINER_TYPE_MYSTERIOUS_SISTERS){pool=sisters[func_key];count=11;}
    else if(ctx->enemy.trainer_type==TRAINER_TYPE_YOUNG_COUPLE){pool=couple[func_key];count=8;}
    else return 0;
    if(!ctx->template_||index<0||index>=ctx->n_levels||index>=PR_MAX_PARTY_TEMPLATE)return -1;
    const int kind=(ctx->template_->member[index]>>2)&3;
    if(kind!=PR_EVO_KIND_NORMAL&&kind!=PR_EVO_KIND_STRONG)return -1;
    int species=pool[pr_rng_integer_in_range(&run->rng,0,count-1)];
    species=pr_run_determine_enemy_species(&run->rng,species,ctx->levels[index],true,kind,true,ctx->classic_wave20_trainer);
    if(species<0)return -1;
    pr_enemy_gen_ctx ec=ctx->enemy;ec.species=species;ec.level=ctx->levels[index];ec.trainer_slot=func_key+1;ec.boss=false;ec.shiny_lock=false;
    if(pr_run_enemy_pokemon_base(run,&ec,out)<0)return -1;
    *out_species=species;return 1;
}

/* EncounterPhase's generation order: the slots with a partyMemberFunc first, then the others, each in slot order */
static int gen_order(const pr_trainer_species *ts, int template_size, int n_members, bool named_double, int *order)
{
    int n_order = 0;
    if (!named_double) for (int e = 0; e < n_members; e++) if (has_func(ts, e) || has_func(ts, e - template_size)) order[n_order++] = e;
    for (int e = 0; e < n_members; e++) {
        bool predetermined = false;
        for (int k = 0; k < n_order; k++) predetermined |= order[k] == e;
        if (!predetermined) order[n_order++] = e;
    }
    return n_order;
}

/* EnemyPokemon.initialTeamIndex: battle.enemyParty.length when the member was constructed, and the array has holes while predetermined members are made ahead of the
 * others (a gym leader's last slots come first, so the first of them gets 0 and the next 6). instantTeras and the Illusion check read it. */
void pr_run_trainer_initial_indices(int trainer_type, bool is_double, int template_size, int n, int8_t *out)
{
    const pr_trainer_species *ts = trainer_species(trainer_type);
    for (int e = 0; e < n; e++) out[e] = (int8_t)e;
    if (!ts || n > PR_MAX_PARTY_TEMPLATE) return;
    int order[PR_MAX_PARTY_TEMPLATE];
    const int n_order = gen_order(ts, template_size, n, ts->type_double && is_double && !ts->double_only, order);
    int length = 0;
    for (int k = 0; k < n_order; k++) {
        out[order[k]] = (int8_t)length;
        if (order[k] + 1 > length) length = order[k] + 1;
    }
}

static int gen_party(pr_run *run, const pr_trainer_party_ctx *ctx, pr_trainer_party *out, pr_trainer_constructor_owner owner, void *user)
{
    memset(out, 0, sizeof *out);
    const pr_trainer_species *ts = trainer_species(ctx->enemy.trainer_type);
    if (!ts) { run->unported |= PR_RUN_UNPORTED_TRAINER; return -1; }
    const int rf = rival_fight(ctx->enemy.trainer_type);
    if (rf) return pr_run_gen_rival_party_with_constructor(run, ctx, rf, out, owner, user);
    const pr_party_template *tpl = ctx->template_;
    pr_party_species_ctx sc;
    memset(&sc, 0, sizeof sc);
    sc.trainer_type = ctx->enemy.trainer_type;
    sc.wave = ctx->enemy.wave;
    sc.evo_kind = tpl->evo_kind;
    sc.classic_wave20_trainer = ctx->classic_wave20_trainer;
    sc.level_moves_have = ctx->level_moves_have;
    sc.level_moves_user = ctx->level_moves_user;
    /* config.trainerTypeDouble && isDouble() && !config.doubleOnly: a double of two named trainers */
    const bool named_double = ts->type_double && ctx->is_double && !ts->double_only;
    const pr_rng saved = run->rng;
    const int n_members = ctx->n_levels < PR_MAX_PARTY_TEMPLATE ? ctx->n_levels : PR_MAX_PARTY_TEMPLATE;
    /* 1.12.3.0 EncounterPhase generates the predetermined members first (the slots with a partyMemberFunc, in slot order), then the others in slot order; a double of
     * two named trainers generates every slot in order */
    int order[PR_MAX_PARTY_TEMPLATE];
    const int n_order = gen_order(ts, tpl->size, n_members, named_double, order);
    /* battle.enemyParty is filled by slot, so while members are generated out of order it has holes: its length is the highest slot filled + 1 */
    int party_length = 0;
    for (int step = 0; step < n_order; step++) {
        const int e = order[step];
        const int level = ctx->levels[e];
        int func_key = 99;
        if (!named_double) {
            if (has_func(ts, e)) func_key = e;
            else if (has_func(ts, e - tpl->size)) func_key = e - tpl->size;
        }
        /* genPartyMember(index): a predetermined member passes its function's key (negative for a slot counted from the end) as `index`.
         * seedOffset: hasStaticParty ? derivedType + ((index + 1) << 8)
         *   : waveIndex + (derivedType << 10) + (((useSameSeedForAllMembers ? 0 : index) + 1) << 8) */
        const int index = func_key != 99 ? func_key : e;
        const int offset = ts->static_party ? ts->derived_type + (index + 1) * 256
                                            : ctx->enemy.wave + (ts->derived_type << 10)
                                                  + ((ts->same_seed ? 0 : index) + 1) * 256;
        run->rng = pr_run_seed_offset_rng(run, offset, NULL);

        int species = -1;
        bool closure_generated = false;
        if (func_key != 99) {
            int handled = 0;
            if(ctx->enable_gym_e4){
                handled=pr_run_gen_pair_closure_member(run,ctx,e,func_key,&out->mons[e],&species);
                if(!handled)handled=pr_run_gen_gym_e4_closure_member(run,ctx,e,func_key,&out->mons[e],&species);
                if(!handled)handled=pr_run_gen_evil_closure_member(run,ctx,e,func_key,&out->mons[e],&species);
            }
            if (handled < 0) { run->rng = saved; return -1; }
            if (!handled) {
                run->unported |= PR_RUN_UNPORTED_TRAINER;
                run->rng = saved;
                return -1;
            }
            closure_generated = true;
        }

        const int inner_offset = tpl->offsets[e];

        uint16_t pool[64];
        int n_pool = 0;
        if (named_double) {
            /* the even members from the trainer's own signature species, the odd ones from the partner's;
             * Tate's first member is Solrock and Liza's Lunatone */
            if (!(e % 2)) {
                if (e == 0 && ts->type == TRAINER_TYPE_TATE) pool[n_pool++] = SPECIES_ID_SOLROCK;
                else if (e == 0 && ts->type == TRAINER_TYPE_LIZA) pool[n_pool++] = SPECIES_ID_LUNATONE;
                else n_pool = filtered_signature(ts, out, pool);
            } else if (e == 1 && ts->type_double == TRAINER_TYPE_TATE) {
                pool[n_pool++] = SPECIES_ID_SOLROCK;
            } else if (e == 1 && ts->type_double == TRAINER_TYPE_LIZA) {
                pool[n_pool++] = SPECIES_ID_LUNATONE;
            } else {
                const pr_trainer_species *partner = trainer_species(ts->type_double);
                if (!partner) { run->unported |= PR_RUN_UNPORTED_TRAINER; run->rng = saved; return -1; }
                n_pool = filtered_signature(partner, out, pool);
            }
        }

        if (!closure_generated) {
            /* let species = this.genNewPartyMemberSpecies(level, strength): rolled even when a pool replaces it */
            sc.level = level;
            sc.balanced = tpl->member[party_length] >> 1 & 1;   /* template.isBalanced(battle.enemyParty.length) */
            species = pr_run_gen_new_party_member_species(run, &sc);
            if (species < 0) { run->rng = saved; return -1; }
            if (n_pool) {
                species = pool[seed_item(&run->rng, n_pool)];
            } else if ((tpl->member[e] & 1) && e > inner_offset) {
                /* same species as the inner template's first member: its getTrainerSpeciesForLevel(level, false, ...) */
                species = pr_run_determine_enemy_species(&run->rng, out->species[inner_offset], level, false, tpl->evo_kind,
                                                         true, ctx->classic_wave20_trainer);
            }
            /* if (newSpeciesPool) — an array, always truthy: getSpeciesForLevel(level, true, true, strength, kind) */
            species = pr_run_determine_enemy_species(&run->rng, species, level, true, tpl->evo_kind, true,
                                                     ctx->classic_wave20_trainer);

            /* addEnemyPokemon(species, level, !isDouble() || !(index % 2) ? TRAINER : TRAINER_PARTNER) */
            pr_enemy_gen_ctx ec = ctx->enemy;
            ec.species = species;
            ec.level = level;
            ec.trainer_slot = !ctx->is_double || !(e % 2) ? 1 : 2;
            ec.boss = false;
            ec.shiny_lock = false;
            if (pr_run_enemy_pokemon_base(run, &ec, &out->mons[e]) < 0) { run->rng = saved; return -1; }
        }
        out->species[e] = (uint16_t)species;
        out->levels[e] = level;
        if (e + 1 > out->n) out->n = e + 1;

        if (owner) {
            pr_enemy_gen_ctx ec = ctx->enemy;
            ec.species = species;
            ec.level = level;
            ec.trainer_slot = !ctx->is_double || !(e % 2) ? 1 : 2;
            ec.boss = false;
            ec.shiny_lock = false;
            const pr_rng base_rng = run->rng;
            const pr_enemy_gen base = out->mons[e];
            const int handled = owner(run, &ec, e, &out->mons[e], user);
            if (handled < 0) { run->rng = saved; return -1; }
            if (!handled) { run->rng = base_rng; out->mons[e] = base; }
        }

        /* what the next members see: registerRepresentedSpecies(species.speciesId) (the species the member was made from, with its prevolution chain) and
         * getTypes() of the new member (its fusion's types too, in spliced endless) */
        int8_t types[2];
        const int n_types = pr_run_enemy_types(&out->mons[e], species, types);
        for (int i = 0; i < n_types && sc.n_party_types < PR_MAX_PARTY_TYPES; i++)
            sc.party_types[sc.n_party_types++] = types[i];
        if (n_types < 0 || sc.n_represented >= (int)(sizeof sc.represented / sizeof *sc.represented)) {
            run->unported |= PR_RUN_UNDEFINED_UPSTREAM;
            run->rng = saved;
            return -1;
        }
        sc.represented[sc.n_represented++] = (uint16_t)species;
        if (e + 1 > party_length) party_length = e + 1;
    }
    run->rng = saved;   /* each member rolled inside executeWithSeedOffset: RND comes back */
    return 0;
}

int pr_run_gen_trainer_party_with_constructor(pr_run *run, const pr_trainer_party_ctx *ctx,
                                              pr_trainer_party *out,
                                              pr_trainer_constructor_owner owner, void *user)
{
    /* determineEnemySpecies reads currentBattle.trainer.config.specialtyType for the whole battle */
    const int type = ctx ? ctx->enemy.trainer_type : -1;
    pr_run_set_trainer_specialty(type >= 0 && type < pr_trainer_specialty_count ? pr_trainer_specialty[type] : -1);
    const int result = gen_party(run, ctx, out, owner, user);
    pr_run_set_trainer_specialty(-1);
    return result;
}

int pr_run_gen_trainer_party(pr_run *run, const pr_trainer_party_ctx *ctx, pr_trainer_party *out)
{
    return pr_run_gen_trainer_party_with_constructor(run, ctx, out, NULL, NULL);
}

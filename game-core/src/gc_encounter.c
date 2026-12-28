/* A new wave: upstream's NewBattlePhase (battleScene.newBattle and its post-battle cleanup) and the
 * EncounterPhase's generation of the enemy side (src/battle-scene.ts, src/phases/encounter-phase.ts),
 * through run-core. What run-core can't generate yet gets a stand-in that is counted in run->stubs:
 * unsupported fixed classic battles and mystery encounters become counted wild stand-ins. */
#include "internal.h"
#include "gc/up_achv.h"
#include <stdio.h>

/* run-core's trainer entry for a TrainerType (the table skips the unused numbers), NULL = none */
static const pr_trainer_info *trainer_info(int type)
{
    int lo = 0, hi = pr_trainer_count - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (pr_trainers[mid].type == type) return &pr_trainers[mid];
        if (pr_trainers[mid].type < type) lo = mid + 1; else hi = mid - 1;
    }
    return NULL;
}

const char *gc_trainer_dialogue_key(const gc_run *run, int kind)
{
    if (run->battle_type != BATTLE_TYPE_TRAINER || (kind != 0 && kind != 1)) return NULL;
    const gc_trainer_config *c = gc_trainer_config_of(run->trainer_type);
    const int v = run->trainer_variant;
    if (!c || v < 0 || v > 2) return NULL;
    const gc_dialogue_list l = c->dialogue[v][kind];
    if (!l.n) return NULL;
    int pick = 0;
    if (l.n > 1) {
        /* randSeedItem: Phaser's RND.pick on the sown RNG; one message needs no roll */
        pr_rng rng = pr_run_seed_offset_rng(&run->run, run->wave, NULL);
        pick = pr_rng_integer_in_range(&rng, 0, l.n - 1);
    }
    return gc_trainer_dialogue_keys[l.first + pick];
}

/* The trainer's line, as an event (EncounterPhase before the fight, TrainerVictoryPhase after it) */
void gc_ev_trainer_dialogue(gc_run *run, int kind)
{
    const char *key;
    if (!gc_jobin_trainer_line(run, kind, &key)) key = gc_trainer_dialogue_key(run, kind);
    if (!key) return;
    gc_event *ev = gc_ev_new(run, GC_EV_DIALOGUE);
    if (!ev) return;
    ev->a = run->trainer_type;
    ev->b = run->trainer_variant;
    ev->c = kind;
    ev->msg.key = key;
    /* the speaker, taken now: a win on a wave that has no reward screen (every tenth: the gym leaders, the Champion) goes straight on
     * to the next wave in the same batch of events, so the run no longer holds this trainer's names when the app plays the line */
    const char *speaker = run->trainer_names[kind == 0 ? GC_TNAME_TITLED : GC_TNAME_SPEAKER];
    if (speaker) {
        ev->msg.args[0] = (pr_msg_arg){"speaker", PR_ARG_STR, 0, speaker, 0};
        ev->msg.n_args = 1;
    }
}

bool gc_trainer_is_double(const gc_run *run)
{
    const pr_trainer_info *t = trainer_info(run->trainer_type);
    return run->trainer_variant == TRAINER_VARIANT_DOUBLE || (t && t->double_only);
}

const gc_trainer_config *gc_trainer_config_of(int type)
{
    int lo = 0, hi = gc_trainer_config_count - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (gc_trainer_configs[mid].type == type) return &gc_trainer_configs[mid];
        if (gc_trainer_configs[mid].type < type) lo = mid + 1; else hi = mid - 1;
    }
    return NULL;
}

/* trainersCommon's key for a name run-core rolled (index `n` among the class's names), into out */
static void name_key(char *out, size_t cap, const char *class_key, const char *gender, int n)
{
    snprintf(out, cap, "$t(trainersCommon:%s%s.%d)", class_key, gender, n + 1);
}

/* Copies tpl into out with each @N / @P replaced by n / p */
static void fill_names(char *out, size_t cap, const char *tpl, const char *n, const char *p)
{
    size_t o = 0;
    for (; *tpl && o + 1 < cap; tpl++) {
        const char *put = tpl[0] == '@' && tpl[1] == 'N' ? n : tpl[0] == '@' && tpl[1] == 'P' ? p : NULL;
        if (!put) { out[o++] = *tpl; continue; }
        while (*put && o + 1 < cap) out[o++] = *put++;
        tpl++;
    }
    out[o] = 0;
}

/* Trainer.getName for the current trainer (run->trainer_names), from the templates the dump took from
 * upstream's getName and the names run-core rolled. The texts sit in a ring of three, so a message of
 * the battle before that is still queued keeps its name. A double-only pair (Twins) has one name,
 * "Amy & May", which upstream splits in two: its send-out here names both */
void gc_trainer_names(gc_run *run)
{
    gc_internal *in = gc_int(run);
    for (int i = 0; i < GC_TNAME_COUNT_; i++) run->trainer_names[i] = NULL;
    if (run->battle_type == BATTLE_TYPE_TRAINER && in->custom_trainer_name[0]) {
        /* a custom team's trainer: one plain text for every message (no title, no locale key) */
        in->name_ring = (uint8_t)((in->name_ring + 1) % 3);
        for (int i = 0; i < GC_TNAME_COUNT_; i++) {
            snprintf(in->name_text[in->name_ring][i], sizeof in->name_text[0][0], "%s", in->custom_trainer_name);
            in->name_arg[in->name_ring][i][0] = 0;
            in->name_exact[in->name_ring] &= (uint8_t)~(1u << i);
            run->trainer_names[i] = in->name_text[in->name_ring][i];
        }
        return;
    }
    const gc_trainer_config *c = run->battle_type == BATTLE_TYPE_TRAINER ? gc_trainer_config_of(run->trainer_type) : NULL;
    const int v = run->trainer_variant;
    if (!c || v < 0 || v > 2) return;
    in->name_ring = (uint8_t)((in->name_ring + 1) % 3);
    /* the Trainer constructor: the name from trainersCommon:<class>, .male/.female by variant when the
     * class has them; a partner's from .female when it has it */
    const pr_trainer_info *t = trainer_info(run->trainer_type);
    char n[80] = "", p[80] = "";
    if (c->class_key && run->trainer_name >= 0)
        name_key(n, sizeof n, c->class_key,
                 t && t->names_male >= 0 ? (v == TRAINER_VARIANT_FEMALE ? ".female" : ".male") : "", run->trainer_name);
    if (c->class_key && run->trainer_partner_name >= 0)
        name_key(p, sizeof p, c->class_key, t && t->names_female >= 0 ? ".female" : "", run->trainer_partner_name);
    for (int i = 0; i < GC_TNAME_COUNT_; i++) {
        char *out = in->name_text[in->name_ring][i];
        const char *tpl = gc_trainer_name_templates[c->names[v][i]];
        if (c->double_only && !p[0]) {
            /* the pair's one name stands for "@N & @P", and for each half */
            char whole[128];
            const char *pair = strstr(tpl, "@N & @P");
            if (pair) {
                snprintf(whole, sizeof whole, "%.*s@N%s", (int)(pair - tpl), tpl, pair + 7);
                tpl = whole;
            }
            fill_names(out, sizeof in->name_text[0][0], tpl, n, n);
        } else {
            fill_names(out, sizeof in->name_text[0][0], tpl, n, p);
        }
        run->trainer_names[i] = out;
        /* the message argument gc_m_trainer gives until messages can take a text with several keys: the
         * one key when the name is just that, else the name after the title (the second key) */
        char *arg = in->name_arg[in->name_ring][i];
        arg[0] = 0;
        int segs = 0;
        for (const char *q = strstr(out, "$t("); q; q = strstr(q, "$t(")) {
            const char *e = strchr(q, ')');
            if (!e) break;
            if (segs++ < 2) snprintf(arg, sizeof in->name_arg[0][0], "%.*s", (int)(e - q - 3), q + 3);
            q = e;
        }
        const size_t len = strlen(out);
        if (segs == 1 && !strncmp(out, "$t(", 3) && out[len - 1] == ')') in->name_exact[in->name_ring] |= (uint8_t)(1u << i);
        else in->name_exact[in->name_ring] &= (uint8_t)~(1u << i);
    }
}

/* trainer.getPartyTemplate(), as run-core's newbattle.c resolves it for the Battle constructor */
static const pr_party_template *party_template(const pr_run *run, int trainer_type, int index, int prev_wave)
{
    const pr_trainer_info *t = trainer_info(trainer_type);
    if (!t) return NULL;
    if (!t->has_template_func) return index >= 0 && index < t->n_templates ? &pr_party_templates[t->templates[index]] : NULL;
    const pr_template_segment *best = NULL;
    for (int i = 0; i < t->n_segments; i++) {
        const pr_template_segment *s = &pr_template_segments[t->segment_start + i];
        if (s->mode != run->mode) continue;
        if (prev_wave == 0 ? s->from_wave == 0 : (s->from_wave > 0 && s->from_wave <= prev_wave)) best = s;
    }
    return best ? &pr_party_templates[best->template] : NULL;
}

void gc_enemy_ctx(gc_run *run, pr_enemy_gen_ctx *ec)
{
    memset(ec, 0, sizeof *ec);
    ec->wave = run->wave;
    ec->biome = run->biome;
    ec->wave_cycle_offset = run->wave_cycle_offset;
    ec->battle_type = run->battle_type;
    ec->trainer_type = run->trainer_type;
    ec->hidden_ability_charm_stacks = gc_item_stack(run, "ABILITY_CHARM");
    ec->shiny_charm_stacks = gc_item_stack(run, "SHINY_CHARM");
    if (run->battle_type != BATTLE_TYPE_TRAINER) {
        for (int i = 0; i < run->n_enemy_items; i++)
            if (!strcmp(run->enemy_items[i].key, "ENEMY_FUSED_CHANCE") && !run->enemy_items[i].pokemon_id)
                ec->enemy_fusion_stacks += run->enemy_items[i].stack;
        ec->enemy_fusion_chance = 0.01;
    }
    ec->trainer_id = (uint16_t)run->trainer_id;
    ec->secret_id = (uint16_t)run->secret_id;
    ec->event_shiny_multiplier = 1;
    /* timed events (gc/events.h), asked now: the shiny roll of every Pokemon this context makes. run-core applies them as upstream's
     * trySetShiny does (a trainer's Pokemon take the larger of the event's trainer chance and the base odds, any other the multiplier) */
    const gc_event_effects fx = gc_event_effects_now(run);
    if (fx.shiny_encounter_mult || fx.trainer_shiny_chance) {
        ec->event_active = true;
        if (fx.shiny_encounter_mult) ec->event_shiny_multiplier = fx.shiny_encounter_mult;
        ec->event_trainer_shiny_chance = fx.trainer_shiny_chance;
    }
}

/* getPartyLuckValue(party) */
int gc_party_luck(gc_run *run)
{
    pr_luck_member m[6];
    for (int i = 0; i < run->n_party; i++) {
        memset(&m[i], 0, sizeof m[i]);
        m[i].species = run->party[i].b.species;
        m[i].luck = run->party[i].luck;
        /* getLuck(): luck + (isFusion() ? fusionLuck : 0) */
        m[i].fusion = run->party[i].b.fusion_species != 0;
        m[i].fusion_luck = run->party[i].fusion_luck;
        m[i].allowed = gc_mon_allowed(run, &run->party[i]);
    }
    /* getEventLuckBoost() and getEventLuckBoostedSpecies(): a timed event's luck and its species (gc/events.h), asked now; the Daily Run's
     * seeded luck has neither */
    const gc_event_effects fx = gc_event_effects_now(run);
    int species[GC_EVENT_SPECIES_MAX], n_species = 0;
    for (int i = 0; i < GC_EVENT_SPECIES_MAX && fx.luck_species[i]; i++) species[n_species++] = fx.luck_species[i];
    return pr_run_get_party_luck_value(&run->run, m, run->n_party, species, n_species, fx.luck_boost);
}

/* regenerateModifierPoolThresholds(getEnemyField(), WILD or TRAINER) on the run's RNG, without the item rolls that follow it: each
 * non-plain entry of every tier asks its generator for a type (generateType(party)), and each rolls once. A mystery encounter's
 * battle with held items given in its config does only this (initBattleWithEnemyConfig, after the first await: the run's own RNG).
 * Same draws as the first step of run-core's pr_run_generate_enemy_items */
void gc_enemy_pool_thresholds(gc_run *run)
{
    /* battle.battleType === TRAINER picks the trainer pool: a mystery encounter's battle is a MYSTERY_ENCOUNTER battle even with a trainer, so the wild pool */
    const int pool = run->battle_type == BATTLE_TYPE_TRAINER && !run->me_battle ? 1 : 0;
    const int n_field = run->n_enemy < (run->double_battle ? 2 : 1) ? run->n_enemy : (run->double_battle ? 2 : 1);
    pr_rng *r = &run->run.rng;
    for (int t = 0; t < 6; t++) {
        const pr_pool_tier *pt = &pr_enemy_pools[pool][t];
        for (int i = 0; i < pt->n; i++) {
            const pr_pool_entry *e = &pr_pool_entries[pt->start + i];
            if (e->kind == PR_POOL_BERRY) {
                /* rand = randSeedInt(12): < 6 a fixed berry, else berryTypes[randSeedInt(berryTypes.length - 3) + 2] */
                if (pr_rng_seed_int(r, 12, 0) >= 6) pr_rng_seed_int(r, (BERRY_TYPE_LEPPA + 1) - 3, 0);
            } else if (e->kind == PR_POOL_BASE_STAT) {
                pr_rng_seed_int(r, STAT_SPD + 1, 0);
            } else if (e->kind == PR_POOL_ATTACK_TYPE) {
                /* each attack move's type of the field, at most 3 weights per type; no types, no roll */
                int8_t types[32];
                int weights[32], n = 0, total = 0;
                for (int p = 0; p < n_field; p++) {
                    const pr_pokemon *mon = &run->enemy[p].b;
                    for (int k = 0; k < mon->n_moves; k++) {
                        if (!mon->moves[k] || !pr_move_is_attack(mon->moves[k])) continue;
                        const int ty = pr_moves[mon->moves[k]].type;
                        int j = 0;
                        while (j < n && types[j] != ty) j++;
                        if (j == n) {
                            if (n == 32) continue;
                            types[n] = (int8_t)ty;
                            weights[n++] = 0;
                        }
                        if (weights[j] < 3) { weights[j]++; total++; }
                    }
                }
                if (n) pr_rng_seed_int(r, total, 0);
            }
        }
    }
}

/* getMaxHeldItemCount of the held items an enemy's pools roll (modifier.ts): a berry 2 (Sitrus, Lum, Leppa, Enigma) or 3, a base stat booster the
 * holder's IV of that stat, an attack type booster 99, White Herb 2, Lucky and Golden Egg 99, Focus Band 5, Quick Claw 3, Grip Claw 5, Wide Lens 3,
 * King's Rock 3, Leftovers 4, Shell Bell 4, Scope Lens 1 */
static int enemy_item_max_stack(const gc_run *run, const gc_item *it)
{
    const char *k = it->key;
    if (!strcmp(k, "BERRY")) return it->arg == BERRY_TYPE_SITRUS || it->arg == BERRY_TYPE_LUM || it->arg == BERRY_TYPE_LEPPA || it->arg == BERRY_TYPE_ENIGMA ? 2 : 3;
    if (!strcmp(k, "BASE_STAT_BOOSTER")) {
        for (int i = 0; i < run->n_enemy; i++)
            if (run->enemy[i].b.id == it->pokemon_id && it->arg >= 0 && it->arg < 6) return run->enemy[i].b.ivs[it->arg];
        return 0;
    }
    if (!strcmp(k, "ATTACK_TYPE_BOOSTER") || !strcmp(k, "LUCKY_EGG") || !strcmp(k, "GOLDEN_EGG")) return 99;
    if (!strcmp(k, "WHITE_HERB")) return 2;
    if (!strcmp(k, "FOCUS_BAND") || !strcmp(k, "GRIP_CLAW")) return 5;
    if (!strcmp(k, "QUICK_CLAW") || !strcmp(k, "WIDE_LENS") || !strcmp(k, "KINGS_ROCK")) return 3;
    if (!strcmp(k, "LEFTOVERS") || !strcmp(k, "SHELL_BELL")) return 4;
    if (!strcmp(k, "SCOPE_LENS")) return 1;
    return 999;
}

/* PR_IE_ABILITY_*: Pokemon.hasAbility(id, false, true) for the abilities a trainer's genModifiersFunc asks about: its ability with no override applied, or its passive
 * (pokemon.passive is what hasPassive() lets through) */
static uint8_t item_ability_flags(const pr_pokemon *p)
{
    static const struct { uint16_t ability; uint8_t bit; } ask[] = {
        {ABILITY_ID_GUTS, PR_IE_ABILITY_GUTS}, {ABILITY_ID_POISON_HEAL, PR_IE_ABILITY_POISON_HEAL}, {ABILITY_ID_MARVEL_SCALE, PR_IE_ABILITY_MARVEL_SCALE}};
    const uint16_t own = pr_get_ability(p, true);
    uint8_t f = 0;
    for (size_t i = 0; i < sizeof ask / sizeof *ask; i++)
        if (own == ask[i].ability || p->passive == ask[i].ability) f |= ask[i].bit;
    return f;
}

/* The enemy's held items: regenerateModifierPoolThresholds + generateEnemyModifiers */
static void enemy_items(gc_run *run)
{
    gc_item carried_buffs[32];
    int n_carried_buffs = 0;
    for (int i = 0; i < run->n_enemy_items; i++) {
        const gc_item *it = &run->enemy_items[i];
        for (int item = 14; item <= 22; item++)
            if (!strcmp(it->key, pr_item_names[item]) && !it->pokemon_id) {
                if (n_carried_buffs < 32) carried_buffs[n_carried_buffs++] = *it;
                break;
            }
    }
    pr_enemy_items_ctx ic;
    memset(&ic, 0, sizeof ic);
    ic.wave = run->wave;
    ic.trainer_battle = run->battle_type == BATTLE_TYPE_TRAINER && !run->me_battle;   /* an encounter's trainer fight keeps BattleType.MYSTERY_ENCOUNTER */
    ic.double_battle = run->double_battle;
    ic.trainer_type = run->trainer_type;
    ic.n_party = run->n_enemy;
    for (int i = 0; i < run->n_enemy; i++) {
        const pr_pokemon *p = &run->enemy[i].b;
        ic.party[i].boss = p->is_boss;
        ic.party[i].species = p->species;
        ic.party[i].abilities = item_ability_flags(p);
        /* getTypesForItemSpawn: each attack move's types (Hidden Power's, Aura Wheel's, a type-changing ability's), in moveset order */
        for (int k = 0; k < p->n_moves; k++) {
            int8_t ty[2];
            if (!p->moves[k] || !pr_move_is_attack(p->moves[k])) continue;
            const int n = gc_types_for_item_spawn(run, &run->enemy[i], p->moves[k], ty);
            for (int j = 0; j < n && ic.party[i].n_attack_types < 16; j++) ic.party[i].attack_types[ic.party[i].n_attack_types++] = ty[j];
        }
    }
    static pr_enemy_items out;
    run->n_enemy_items = 0;
    if (pr_run_generate_enemy_items(&run->run, &ic, &out) < 0) { gc_stub(run, GC_STUB_UNPORTED_ENEMY); gc_custom_team_items(run); return; }
    /* Trainer.genModifiers: the config's own items go on before any enemy rolls (they never merge with a rolled one: the pools hold none of them) */
    for (int c = 0; c < out.n_closure && run->n_enemy_items < GC_MAX_ITEMS; c++) {
        static const char *const KEY[] = {NULL, "RARE_SPECIES_STAT_BOOSTER", "MYSTICAL_ROCK", "TOXIC_ORB", "FLAME_ORB"};
        const int member = out.closure[c].member, kind = out.closure[c].item;
        if (member >= run->n_enemy || kind <= 0 || kind >= (int)(sizeof KEY / sizeof *KEY)) continue;
        gc_item *it = &run->enemy_items[run->n_enemy_items++];
        memset(it, 0, sizeof *it);
        it->key = KEY[kind];
        it->non_transferable = gc_item_key_locked(it->key);
        it->arg = kind == PR_CLOSURE_LIGHT_BALL ? 0 : -1;   /* LIGHT_BALL: the first of SpeciesStatBoosterModifierTypeGenerator.items */
        it->stack = 1;
        it->pokemon_id = run->enemy[member].b.id;
    }
    for (int i = 0; i < run->n_enemy; i++)
        for (int k = 0; k < out.n[i] && run->n_enemy_items < GC_MAX_ITEMS; k++) {
            gc_item *it = &run->enemy_items[run->n_enemy_items++];
            memset(it, 0, sizeof *it); /* fresh generated stock must not inherit prior-holder state */
            const bool token = out.items[i][k].item >= 14;   /* the ENEMY_* tokens and the Mini Black Hole */
            it->key = pr_item_names[out.items[i][k].item];
            it->non_transferable = gc_item_key_locked(it->key);
            it->arg = out.items[i][k].arg;
            it->stack = 1;
            it->pokemon_id = token && out.items[i][k].item != (uint8_t)pr_item_mini_black_hole ? 0 : run->enemy[i].b.id;
            /* stack onto a matching entry, as addEnemyModifier does: add() -> incrementStack(), which refuses what would pass the item's
             * maximum (the tokens' own are run-core's) */
            for (int j = 0; j < run->n_enemy_items - 1; j++) {
                gc_item *o = &run->enemy_items[j];
                if (o->key == it->key && o->arg == it->arg && o->pokemon_id == it->pokemon_id) {
                    if (token || o->stack + 1 <= enemy_item_max_stack(run, o)) o->stack++;
                    run->n_enemy_items--;
                    break;
                }
            }
        }
    for (int i = 0; i < n_carried_buffs && run->n_enemy_items < GC_MAX_ITEMS; i++)
        run->enemy_items[run->n_enemy_items++] = carried_buffs[i];
    gc_custom_team_items(run);
    gc_cache_generated_item_tiers(run);
}

/* gc_mon_new_enemy again once pr_run_enemy_pokemon_finish has filled in the rest of the rolls, keeping
 * the moveset made in between */
void gc_refresh_enemy(gc_run *run, gc_mon *m, int species, int level, const pr_enemy_gen *g, int slot)
{
    uint16_t mv[4];
    int8_t pp_up[4];
    int16_t max_pp[4];
    const int n = m->b.n_moves;
    const uint8_t shared = m->b.pp_shared_mask;
    memcpy(mv, m->b.moves, sizeof mv);
    memcpy(pp_up, m->b.pp_up, sizeof pp_up);
    memcpy(max_pp, m->b.max_pp_override, sizeof max_pp);
    gc_mon_new_enemy(run, m, species, level, g, slot);
    for (int k = 0; k < n; k++) {
        gc_mon_set_move(m, k, mv[k]);
        m->b.pp_up[k] = pp_up[k];
        m->b.max_pp_override[k] = max_pp[k];
    }
    m->b.pp_shared_mask = shared;   /* the slots that are one PokemonMove stay so */
}

/* MovesetRandomizerChallenge.applyMovesetModify (ChallengeType.MOVESET_MODIFY, the last step of EnemyPokemon's constructor): the wave 200 enemy Eternatus
 * has four Metronomes. run-core's pr_enemy_gen has them too (pokemongen.c, compared with upstream), but the moveset a battle uses is this one's */
static void moveset_modify(const gc_run *run, gc_mon *m)
{
    if (run->run.mode != GAME_MODES_CHALLENGE || !run->run.challenge_moveset_randomizer || run->wave != 200 || m->b.species != SPECIES_ID_ETERNATUS) return;
    for (int k = 0; k < 4; k++) gc_mon_set_move(m, k, MOVE_ID_METRONOME);
    m->b.pp_shared_mask = 0x0F;   /* new Array(4).fill(new PokemonMove(MoveId.METRONOME)): one PokemonMove, four times, so one PP pool */
}

/* Classic (Fusion): "many of the wild pokemon (and in this case gym leaders, rivals etc. if possible) should be fused pokemon" (lorenzo). Upstream's own
 * roll for its fusion token does it, with this mode's chance, so the second species is chosen as in Endless (Spliced). Not the final boss */
static void fusion_mode_enemies(const gc_run *run, pr_enemy_gen_ctx *ec, bool wild)
{
    if (!run->fm.on || pr_run_is_wave_final(run->run.mode, run->wave)) return;
    ec->enemy_fusion_stacks = 1;
    ec->enemy_fusion_chance = wild && gc_fm_mod(run, GC_FM_FUSE_ALL) ? 1.0 : GC_FM_ENEMY_FUSION_CHANCE;
}

/* A wild battle's enemy: the species and addEnemyPokemon's rolls (run-core), the moveset, then the rest
 * of the constructor (run-core) */
static bool gen_wild_slot(gc_run *run, int level,int idx)
{
    pr_wild_enemy_ctx wc;
    memset(&wc, 0, sizeof wc);
    gc_enemy_ctx(run, &wc.enemy);
    fusion_mode_enemies(run, &wc.enemy, true);
    wc.level = level;
    wc.luck = gc_party_luck(run);
    wc.golden_bug_net = gc_item_stack(run, "GOLDEN_BUG_NET") > 0;
    pr_wild_enemy w;
    if (pr_run_gen_wild_enemy(&run->run, &wc, &w) < 0) return false;
    wc.enemy.species = w.species;
    wc.enemy.level = level;
    if (gc_fm_mod(run, GC_FM_RANDOM_WILD) && !pr_run_is_wave_final(run->run.mode, run->wave)) {
        /* the species run-core rolled is met as the run's other one: made again from the constructor's first roll, a boss where it was one */
        const int to = gc_fm_random_species(run, w.species, false, 0);
        pr_enemy_gen_ctx ec = wc.enemy;
        ec.species = to;
        ec.trainer_slot = 0;
        ec.boss = w.boss;
        ec.shiny_lock = w.shiny_lock;
        static pr_enemy_gen g;
        if (to != w.species && pr_run_enemy_pokemon_base(&run->run, &ec, &g) >= 0) {
            w.mon = g;
            w.species = wc.enemy.species = to;
        }
    }
    gc_fm_fix_fusion(run, &run->run, &wc.enemy, w.species, &w.mon);
    gc_mon *m = &run->enemy[idx];
    gc_internal *in = gc_int(run);
    if (!idx) {
        memset(in->enemy_learned_form, 0, sizeof in->enemy_learned_form);
        memset(in->enemy_pre_form, 0, sizeof in->enemy_pre_form);
    }
    gc_mon_new_enemy(run, m, w.species, level, &w.mon, 0);
    if (gc_enemy_moveset(run, m, &w.mon)) {
        /* the form change the constructor's moveset queued (Keldeo with Secret Sword): it runs after EncounterPhase */
        const int target = gc_enemy_learned_form_target(run, m);
        in->enemy_learned_form[idx] = (uint8_t)(target >= 0 ? target + 1 : 0);
    } else gc_port_enemy_moveset(run, m);
    moveset_modify(run, m);
    wc.enemy.boss = w.boss;
    wc.enemy.shiny_lock = w.shiny_lock;
    if (pr_run_enemy_pokemon_finish(&run->run, &wc.enemy, &w.mon) < 0) return false;
    gc_refresh_enemy(run, m, w.species, level, &w.mon, 0);
    /* the classic final boss gets perfect IVs */
    if (gc_is_classic_mode(run->run.mode) && pr_run_is_wave_final(run->run.mode, run->wave))
        for (int i = 0; i < 6; i++) m->b.ivs[i] = 31;
    run->n_enemy = idx+1;
    return true;
}

static bool gen_wild(gc_run *run,int level) { return gen_wild_slot(run,level,0); }

bool gc_gen_wild(gc_run *run, int level)
{
    return gen_wild(run, level);
}

/* A continuation of addEnemyPokemon inside Trainer.genPartyMember's member RNG.
 * Only publish these staged mons after the entire party's prefix succeeds. */
typedef struct {
    gc_run *run;
    gc_mon mons[6];
    bool ready[6];
} trainer_constructor_state;

/* A closure member's postProcess (run-core's ops, at the end of pr_run_enemy_pokemon_finish) reads and writes the moveset of the Pokemon being made
 * and may regenerate it (p.generateAndPopulateMoveset()), which upstream does with the form, ability, gender and boss status the ops have assigned
 * so far and the stats the constructor calculated. `m` is the staged Pokemon of the constructor; the regenerated moves go to it and to `g`. A member
 * the owner could not make (instant Tera, rivals) has the stand-in moveset instead. */
typedef struct { gc_run *run; gc_mon *m; int species, level, slot; bool real, will_tera; } post_regen_state;

static void post_moveset_from(gc_mon *m, pr_enemy_gen *g)
{
    memset(g->moveset, 0, sizeof g->moveset);
    for (int k = 0; k < m->b.n_moves && k < 4; k++) g->moveset[k] = m->b.moves[k];
}

static void post_moveset(gc_run *run, gc_mon *m, pr_enemy_gen *g)
{
    gc_port_enemy_moveset(run, m);
    post_moveset_from(m, g);
}

static int post_regen(void *user, void *gen, pr_rng *rng)
{
    post_regen_state *st = user;
    pr_enemy_gen *g = gen;
    if (!st->real) {   /* the stand-in rolls nothing */
        post_moveset(st->run, st->m, g);
        return 0;
    }
    /* the Pokemon as it is now: the postProcess's form, ability slot, gender, Tera type and boss segments and the IVs the constructor rerolled (Hidden
     * Power's type reads them); its stats are still the ones the constructor calculated */
    static gc_mon cur;   /* 4 KB: off the 3DS stack */
    cur = *st->m;
    pr_pokemon *p = &cur.b;
    p->form = (uint8_t)g->form;
    cur.ability_index = (uint8_t)g->ability_index;
    p->base_ability = p->ability = (uint16_t)gc_form_ability(p->species, gc_form(p->species, g->form), g->ability_index);
    p->gender = (int8_t)g->gender;
    for (int i = 0; i < 6; i++) p->ivs[i] = (uint8_t)g->ivs[i];   /* the rerolled IVs: Hidden Power's type */
    p->tera_type = g->tera_type;   /* a postProcess's teraType (Tera Blast, the Tera STAB of the pool) */
    p->is_boss = g->boss_segments > 0;
    p->boss_segments = (uint8_t)(g->boss_segments > 0 ? g->boss_segments : 0);
    if (g->level_set) p->level = (int32_t)gc_fm_trainer_level(st->run, g->level_set);   /* a rival's postProcess sets the slot's level first: the regeneration reads it (the stats stay the constructor's) */
    memset(p->moves, 0, sizeof p->moves);
    memset(p->pp_used, 0, sizeof p->pp_used);
    memset(p->pp_up, 0, sizeof p->pp_up);
    p->n_moves = 0;
    /* generateAndPopulateMoveset(forRival): a rival's postProcess asks for its signature moves in some calls and not in others */
    gc_int(st->run)->rival_sig_off = !g->regen_for_rival;
    const bool made = gc_generate_moveset_stale(st->run, rng, &cur, st->m, st->will_tera);
    gc_int(st->run)->rival_sig_off = false;
    if (!made) return -1;
    gc_mon *m = st->m;
    memset(m->b.moves, 0, sizeof m->b.moves);
    memset(m->b.pp_used, 0, sizeof m->b.pp_used);
    memset(m->b.pp_up, 0, sizeof m->b.pp_up);
    m->b.n_moves = 0;
    for (int i = 0; i < 4; i++) m->b.max_pp_override[i] = -1;
    for (int i = 0; i < cur.b.n_moves; i++) {
        gc_mon_set_move(m, i, cur.b.moves[i]);
        m->b.pp_up[i] = cur.b.pp_up[i];
    }
    post_moveset_from(m, g);
    return 0;
}

/* for an encounter that builds its own team (src/gc_superfan.c): the REGEN op of a closure's postProcess */
int gc_member_regen(gc_run *run, gc_mon *m, int species, int level, int slot, pr_enemy_gen *g, pr_rng *rng)
{
    post_regen_state st = {run, m, species, level, slot, true, false};
    return post_regen(&st, g, rng);
}

static void post_apply_moves(gc_mon *m, const pr_enemy_gen *g)
{
    for (int k = 0; k < 4; k++)
        if (g->moveset[k] && (k >= m->b.n_moves || m->b.moves[k] != g->moveset[k])) gc_mon_set_move(m, k, g->moveset[k]);
}

static int finish_trainer_constructor(pr_run *r, const pr_enemy_gen_ctx *ec,
                                      int member, pr_enemy_gen *g, void *user)
{
    trainer_constructor_state *state = user;
    if (member < 0 || member >= 6 || ec->trainer_type != state->run->trainer_type) return 0;
    memset(gc_int(state->run)->ctor_moves[member], 0, sizeof gc_int(state->run)->ctor_moves[member]);
    const gc_trainer_config *tc = gc_trainer_config_of(ec->trainer_type);
    const bool will_tera = tc && (tc->tera_static & (1u << member));   /* willTerastallize(): the config's setInstantTera slots */
    gc_mon *m = &state->mons[member];
    gc_fm_fix_fusion(state->run, r, ec, ec->species, g);
    const int level = gc_fm_trainer_level(state->run, ec->level);
    gc_mon_new_enemy(state->run, m, ec->species, level, g, ec->trainer_slot);
    /* a closure member's whole constructor and postProcess run on its own RNG (g->evil_rng, a rival's g->rival_rng), the others' on the member RNG installed in r */
    pr_rng *rng = g->rival_pending ? &g->rival_rng : g->evil_pending ? &g->evil_rng : &r->rng;
    gc_int(state->run)->ctor_will_tera = will_tera;
    const bool made = gc_generate_moveset(state->run, rng, m);
    gc_int(state->run)->ctor_will_tera = false;
    if (!made) return 0;
    memset(g->moveset, 0, sizeof g->moveset);
    for (int k = 0; k < m->b.n_moves; k++) g->moveset[k] = gc_int(state->run)->ctor_moves[member][k] = m->b.moves[k];
    pr_enemy_gen_ctx lec = *ec;
    post_regen_state regen = {state->run, m, ec->species, level, ec->trainer_slot, true, will_tera};
    lec.post_regen = post_regen;
    lec.post_regen_user = &regen;
    if (pr_run_enemy_pokemon_finish(r, &lec, g) < 0) return -1;
    post_apply_moves(m, g);   /* what the closure's postProcess did to it */
    /* a rival's postProcess sets the slot's fixed level (pokemon.level = n) after the constructor made the moveset at the template's */
    gc_refresh_enemy(state->run, m, ec->species, g->level_set ? gc_fm_trainer_level(state->run, g->level_set) : level, g, ec->trainer_slot);
    state->ready[member] = true;
    return 1;
}

/* the Moveset Randomizer's getLevelMoves() for the trainer species filters that read it (run-core's random_species asks, only under that challenge) */
static bool trainer_level_moves_have(void *user, int species, const uint16_t *moves, int n)
{
    (void)user;
    return gc_level_moves_have_any(species, moves, n);
}

/* Randomize Trainers: the finished member as another species. It keeps the level, the trainer's side and the boss bars; everything else is an ordinary
 * trainer's Pokemon of the new species (what a config gave the old one, its form or its moves, does not carry over) */
static bool randomize_member(gc_run *run, const pr_enemy_gen_ctx *party_ctx, int e)
{
    gc_mon *m = &run->enemy[e];
    int level = m->b.level;
    const int to = gc_fm_random_species(run, m->b.species, true, (uint32_t)run->wave * 8u + (uint32_t)e);
    if (to == m->b.species) return true;
    pr_enemy_gen_ctx ec = *party_ctx;
    ec.species = to;
    ec.level = level;
    ec.trainer_slot = m->trainer_slot;
    ec.boss = false;
    ec.shiny_lock = false;
    ec.post_regen = NULL;
    ec.post_regen_user = NULL;
    static pr_enemy_gen g;
    static gc_mon made;   /* 4 KB: off the 3DS stack */
    if (pr_run_enemy_pokemon_base(&run->run, &ec, &g) < 0) return false;
    gc_fm_fix_fusion(run, &run->run, &ec, to, &g);
    gc_mon_new_enemy(run, &made, to, level, &g, ec.trainer_slot);
    if (!gc_generate_moveset(run, &run->run.rng, &made)) gc_port_enemy_moveset(run, &made);
    post_moveset_from(&made, &g);
    if (pr_run_enemy_pokemon_finish(&run->run, &ec, &g) < 0) return false;
    gc_refresh_enemy(run, &made, to, level, &g, ec.trainer_slot);
    made.b.is_boss = m->b.is_boss;
    made.b.boss_segments = m->b.boss_segments;
    made.b.boss_segment_index = m->b.boss_segment_index;
    *m = made;
    memset(gc_int(run)->ctor_moves[e], 0, sizeof gc_int(run)->ctor_moves[e]);
    for (int k = 0; k < m->b.n_moves && k < 4; k++) gc_int(run)->ctor_moves[e][k] = m->b.moves[k];
    return true;
}

/* the ordinary party of a trainer: `tpl`'s members at `levels`, as EncounterPhase generates them (unfinished: gc_enemy_finish_party follows) */
static bool gen_trainer_party(gc_run *run, const pr_party_template *tpl, int trainer_type, int variant, const int *levels, int n_levels)
{
    if (!tpl) return false;
    pr_trainer_party_ctx tc;
    memset(&tc, 0, sizeof tc);
    gc_enemy_ctx(run, &tc.enemy);
    fusion_mode_enemies(run, &tc.enemy, false);
    const pr_trainer_info *t = trainer_info(trainer_type);
    tc.is_double = (t && t->double_only) || variant == TRAINER_VARIANT_DOUBLE;
    tc.classic_wave20_trainer = run->wave == 20 && gc_is_classic_mode(run->run.mode);
    /* the gym leaders', Elite Four's and champions' partyMemberFuncs (run-core's gym_e4.c, diff-tested). Every trainer fight takes them: the
     * Mysterious Challengers' teams (which this was first turned on for) are made the same way */
    tc.enable_gym_e4 = true;
    tc.template_ = tpl;
    tc.level_moves_have = trainer_level_moves_have;
    tc.n_levels = n_levels;
    memcpy(tc.levels, levels, sizeof(int) * (size_t)n_levels);
    static pr_trainer_party party;
    static trainer_constructor_state state; /* six mons exceed the 3DS stack budget */
    memset(&state, 0, sizeof state);
    state.run = run;
    if (pr_run_gen_trainer_party_with_constructor(&run->run, &tc, &party,
                                                  finish_trainer_constructor, &state) < 0) return false;
    run->n_enemy = 0;
    for (int e = 0; e < party.n && e < 6; e++) {
        if (state.ready[e]) {
            run->enemy[run->n_enemy++] = state.mons[e];
            continue;
        }
        pr_enemy_gen_ctx ec = tc.enemy;
        ec.species = party.species[e];
        ec.level = levels[e];
        ec.trainer_slot = tc.is_double && e % 2 ? TRAINER_SLOT_TRAINER_PARTNER : TRAINER_SLOT_TRAINER;
        gc_mon *m = &run->enemy[run->n_enemy];
        const int level = gc_fm_trainer_level(run, levels[e]);
        gc_fm_fix_fusion(run, &run->run, &ec, party.species[e], &party.mons[e]);
        gc_mon_new_enemy(run, m, party.species[e], level, &party.mons[e], ec.trainer_slot);
        post_moveset(run, m, &party.mons[e]);   /* the constructor's moveset */
        post_regen_state regen = {run, m, party.species[e], level, ec.trainer_slot, false, false};
        ec.post_regen = post_regen;
        ec.post_regen_user = &regen;
        if (pr_run_enemy_pokemon_finish(&run->run, &ec, &party.mons[e]) < 0) return false;
        post_apply_moves(m, &party.mons[e]);   /* what the closure's postProcess did to it */
        gc_refresh_enemy(run, m, party.species[e], party.mons[e].level_set ? gc_fm_trainer_level(run, party.mons[e].level_set) : level, &party.mons[e], ec.trainer_slot);
        run->n_enemy++;
    }
    if (gc_fm_mod(run, GC_FM_RANDOM_TRAINERS))
        for (int e = 0; e < run->n_enemy; e++)
            if (!randomize_member(run, &tc.enemy, e)) return false;
    return run->n_enemy > 0;
}

static bool gen_trainer(gc_run *run, const pr_new_battle *nb, int prev_wave)
{
    return gen_trainer_party(run, party_template(&run->run, nb->trainer_type, nb->template_index, prev_wave), nb->trainer_type, nb->variant,
                             nb->levels, nb->n_levels);
}

/* for src/gc_pillar.c */
const pr_trainer_info *gc_trainer_info_of(int type) { return trainer_info(type); }
const pr_party_template *gc_party_template_of(const gc_run *run, int trainer_type, int index, int prev_wave)
{
    return party_template(&run->run, trainer_type, index, prev_wave);
}
bool gc_gen_trainer_party(gc_run *run, const pr_party_template *tpl, int trainer_type, int variant, const int *levels, int n_levels)
{
    return gen_trainer_party(run, tpl, trainer_type, variant, levels, n_levels);
}

/* the run-core stand-ins a call just reported (bits set since `before`), for the soak runs */
static void note_run_core(gc_run *run, unsigned before)
{
    const unsigned now = run->run.unported & ~before;
    for (int b = 0; b < 8; b++) if (now & (1u << b)) run->run_core_unported[b]++;
}

/* isNewBiome(battle of `wave`) */
bool gc_is_new_biome(const gc_run *run, int wave)
{
    const int m = run->run.mode;
    const bool short_biomes = m == GAME_MODES_ENDLESS || m == GAME_MODES_SPLICED_ENDLESS;
    const bool daily = m == GAME_MODES_DAILY;
    return wave % 10 == 0 || (short_biomes && wave % 5 == 0) || ((short_biomes || daily) && wave % 50 == 49);
}

/* doPostBattleCleanup's resetArenaState for the battle of `wave` (prev_wave 0 = the run's first), and whether
 * EncounterPhase rolls the biome's weather and terrain for it (not NextEncounterPhase, a wave in the same biome) */
static void arena_flags(const gc_run *run, int prev_wave, bool *reset, bool *new_biome, bool *roll)
{
    *new_biome = prev_wave && gc_is_new_biome(run, prev_wave);
    *reset = !prev_wave || *new_biome || run->battle_type == BATTLE_TYPE_TRAINER
             || run->battle_type == BATTLE_TYPE_MYSTERY_ENCOUNTER
             || (gc_is_classic_mode(run->run.mode) && pr_run_is_wave_final(run->run.mode,run->wave));
    *roll = !prev_wave || *new_biome || run->run.mode == GAME_MODES_DAILY;
}

/* What follows the enemy party's generation: passives and stats, the dex's seen flags, the enemy's items, the AI's view, the trainer names.
 * Also run after a custom rematch replaced the wild enemy (gc_custom_build_enemy), so the rematch enemy goes through the same paths. */
#define GC_ME_RANDOM_ITEMS (-2)
static void finish_party_ex(gc_run *run, const gc_item *given, int n_given, bool own_holders)
{
    gc_internal *in = gc_int(run);
    for (int i = 0; i < run->n_enemy; i++) {
        in->enemy_start_species[i] = run->enemy[i].b.species;
        in->enemy_start_form[i] = run->enemy[i].b.form;
        pr_update_passive(&run->bt, &run->enemy[i].b);
        pr_calculate_stats(&run->bt, &run->enemy[i].b);
        if (run->sys && !gc_int(run)->me_no_stats) {   /* an encounter that prevents game stats updates does not count them as seen */
            bool is_trainer = (run->battle_type == BATTLE_TYPE_TRAINER);
            gc_system_set_pokemon_seen(run->sys, &run->enemy[i], true, is_trainer);
        }
    }
    gc_up_achv_encounter(run->sys, run);   /* EncounterPhase: a shiny wild Pokemon in view (SEE_SHINY), a party of six shiny ones (SHINY_PARTY), whatever the encounter does with the stats */
    if (n_given < 0) {
        enemy_items(run);
        if (n_given == GC_ME_RANDOM_ITEMS) {
            /* generateEnemyModifiers' updateModifiers(false): the stat boosters it rolled count in the stats; a Pokemon at full HP stays at full HP */
            gc_items_to_battle(run);
            for (int i = 0; i < run->n_enemy; i++) {
                const bool full = run->enemy[i].b.hp >= run->enemy[i].b.stats[STAT_HP];
                pr_calculate_stats(&run->bt, &run->enemy[i].b);
                if (full) run->enemy[i].b.hp = run->enemy[i].b.stats[STAT_HP];
            }
        }
    } else {
        /* generateEnemyModifiers(customModifierTypes) with a config for the first Pokemon: its items as given, no item rolls; the
         * thresholds were regenerated just before */
        gc_enemy_pool_thresholds(run);
        run->n_enemy_items = 0;
        for (int k = 0; k < n_given && run->n_enemy_items < GC_MAX_ITEMS; k++) {
            gc_item *it = &run->enemy_items[run->n_enemy_items++];
            *it = given[k];
            if (!own_holders) it->pokemon_id = run->enemy[0].b.id;
            it->detached = false;
            it->virtual_stack = 0;
            it->type_ref = 0;
            it->loot_ref = 0;
        }
        gc_custom_team_items(run);
        gc_cache_generated_item_tiers(run);
        /* addEnemyModifier: the stat boosters it just gave count in the stats */
        gc_items_to_battle(run);
        for (int i = 0; i < run->n_enemy; i++) {
            const bool full = run->enemy[i].b.hp >= run->enemy[i].b.stats[STAT_HP];
            pr_calculate_stats(&run->bt, &run->enemy[i].b);
            if (full) run->enemy[i].b.hp = run->enemy[i].b.stats[STAT_HP];
        }
    }
    /* EncounterPhase.end() makes Eternatus's Mini Black Hole non-transferable at the
     * Classic final boss and each Endless major boss. This runs after item creation so
     * generated and explicitly configured stocks share the same rule. */
    const bool lock_black_hole =
        (gc_is_classic_mode(run->run.mode) && pr_run_is_wave_final(run->run.mode, run->wave))
        || pr_run_is_endless_major_boss(&run->run, run->wave);
    if (lock_black_hole) {
        for (int p = 0; p < run->n_enemy; p++) {
            if (run->enemy[p].b.species != SPECIES_ID_ETERNATUS) continue;
            const uint32_t id = run->enemy[p].b.id;
            for (int i = 0; i < run->n_enemy_items; i++) {
                gc_item *it = &run->enemy_items[i];
                if (strcmp(it->key, "MINI_BLACK_HOLE") || it->pokemon_id != id) continue;
                it->non_transferable = true;
                for (int j = 0; j < run->bt.n_mods[1]; j++) {
                    pr_modifier *m = &run->bt.mods[1][j];
                    if (m->cls == PR_MOD_TURN_HELD_TRANSFER && m->pokemon_id == (int64_t)id)
                        m->is_transferable = false;
                }
            }
        }
    }
    if (run->battle_type == BATTLE_TYPE_TRAINER) gc_trainer_gen_ai(run);   /* EncounterPhase: currentBattle.trainer.genAI(enemyParty) */
    gc_ai_enemy_party(run);
    gc_trainer_names(run);
}

static void finish_party(gc_run *run, const gc_item *given, int n_given) { finish_party_ex(run, given, n_given, false); }

void gc_enemy_finish_party(gc_run *run) { finish_party(run, NULL, -1); }

/* the same for the party of an initBattleWithEnemyConfig whose configs name no items: the ordinary item rolls, then the stats made again */
void gc_enemy_finish_party_me(gc_run *run) { finish_party(run, NULL, GC_ME_RANDOM_ITEMS); }

/* the same for an encounter whose EnemyPokemonConfig names the first Pokemon's held items (modifierConfigs) */
void gc_enemy_finish_party_items(gc_run *run, const gc_item *items, int n) { finish_party(run, items, n); }
void gc_enemy_finish_party_holders(gc_run *run, const gc_item *items, int n) { finish_party_ex(run, items, n, true); }

/* setNature changes the underlying nature even if a Mint/custom nature keeps
 * getNature (b.nature) unchanged. The scene owns that split and saves both. */
bool gc_set_encounter_nature(pr_battle *bt, pr_pokemon *p, int nature, void *data)
{
    gc_run *run = data;
    gc_mon *m = NULL;
    for (int k = 0; k < run->n_party; k++) if (&run->party[k].b == p) m = &run->party[k];
    for (int k = 0; k < run->n_enemy; k++) if (&run->enemy[k].b == p) m = &run->enemy[k];
    if (!m || nature < 0 || nature >= PR_NATURE_COUNT) return false;
    m->base_nature = (uint8_t)nature;
    if (!m->has_custom_nature) p->nature = (uint8_t)nature;
    pr_update_passive(bt, p);
    pr_recalculate_stats(bt, p);
    return true;
}

static void sync_wild_nature(gc_run *run, bool new_double,int idx)
{
    pr_battle *bt = &run->bt;
    bool outgoing_double = bt->double_battle;
    bt->engine = &run->eng;
    bt->game_mode = run->run.mode;
    gc_challenge_to_battle(run, bt);
    bt->wave_index = run->wave;
    bt->double_battle = new_double;
    bt->n_party[0] = run->n_party;
    for (int k = 0; k < run->n_party; k++) {
        pr_pokemon *p = &run->party[run->party_order[k]].b;
        bt->party[0][k] = p;
        pr_update_passive(bt, p);
    }
    gc_items_to_battle(run);
    bt->rng = run->run.rng;
    bt->rng_live = true;
    pr_sync_encounter_nature(bt, &run->enemy[idx].b, gc_set_encounter_nature, run);
    run->run.rng = bt->rng;
    gc_battle_note_unported(run);
    bt->double_battle = outgoing_double;
}

/* newBattle() + EncounterPhase.start() for the next wave */
typedef struct { gc_run *run; int n_lures; } double_chance_context;

static double scene_double_chance(void *data, int wave)
{
    double_chance_context *ctx = data;
    gc_run *run = ctx->run;
    pr_battle *bt = &run->bt;
    /* Before the first encounter, party objects exist but the battle field has
     * not been constructed. Later calls retain the outgoing double/arena state. */
    bt->engine = &run->eng;
    bt->game_mode = run->run.mode;
    gc_challenge_to_battle(run, bt);
    bt->n_party[0] = run->n_party;
    for (int k = 0; k < run->n_party; k++) {
        pr_pokemon *p = &run->party[run->party_order[k]].b;
        bt->party[0][k] = p;
        pr_update_passive(bt, p);
    }
    bt->rng = run->run.rng;
    bt->rng_live = true;
    double chance = pr_get_double_battle_chance(bt, wave, ctx->n_lures);
    run->run.rng = bt->rng;
    gc_battle_note_unported(run);
    return chance;
}

void gc_new_battle(gc_run *run)
{
    gc_internal *in = gc_int(run);
    const int prev_wave = run->in_battle || run->wave ? run->wave : 0;
    const int wave = prev_wave + 1;
    /* Leaving an encounter wave: the outgoing battle is the encounter's (getPlayerField, read by the cleanup and the double-battle roll below).
     * One with no fight never set the battle scene up, so the scene still has the width of the fight before it, which a loaded save does not
     * have. Done here and not when the encounter wave starts: the app is still drawing that earlier fight then */
    if (prev_wave && run->battle_type == BATTLE_TYPE_MYSTERY_ENCOUNTER) run->bt.double_battle = run->double_battle;
    run->wave = wave;
    run->in_battle = true;
    run->n_enemy = 0;
    run->n_enemy_items = 0;
    run->trainer_type = run->trainer_variant = -1;
    run->trainer_name = run->trainer_partner_name = -1;
    gc_ai_reset(run);
    in->reroll_count = 0;
    in->battle_won = false;
    in->victory_queued = false;
    run->me_battle = run->me_catch_allowed = false;
    in->custom_trainer_name[0] = 0;
    in->custom_team_on = false;
    in->pillar.active = false;
    in->me_teleport_catch = false;
    in->me_no_flee = in->me_reward.active = in->me_reward.before = in->me_no_stats = false;
    in->me_reward.n_more = in->me_reward.n_tiers = 0;
    in->berries.pending = false;
    in->me_exp.pending = false;
    in->fiery_item = false;
    in->n_me_start = 0;

    pr_new_battle_ctx ctx;
    memset(&ctx, 0, sizeof ctx);
    ctx.biome = run->biome;
    ctx.trainer_chance = run->biome >= 0 && run->biome < PR_BIOME_ID_LIMIT ? pr_biomes[run->biome].trainer_chance : 0;
    ctx.prev_wave = prev_wave;
    if (!gc_lure_count(run, &ctx.n_lures)) gc_stub(run, GC_STUB_REWARD_INPUT);
    double_chance_context chance_ctx = {run, ctx.n_lures};
    ctx.double_chance = scene_double_chance;
    ctx.double_chance_ctx = &chance_ctx;
    ctx.me = run->me;
    /* the six Classic rival fights (waves 8, 25, 55, 95, 145, 195) are run-core's fixed battles. The app's player is the male one, so the rival
     * is the female variant, Ivy (ctx.player_female stays false) */
    ctx.enable_fixed_rivals = true;
    /* and the Elite Four (waves 182, 184, 186, 188) and the Champion (190): run-core picks their trainers (gym_e4.c) */
    ctx.enable_gym_e4 = true;
    /* the Town Youngster (wave 5), the evil team grunt fights (35, 62, 64, 112), the admins (66, 114, 164) and the bosses (115, 165). getRandomTrainerFunc rolls the grunt's gender and double variant
     * with Math.random (randInt), which is not a seeded stream upstream. Here they come from a hash of the run's seed and the wave, so that each run
     * has its own mix and the same wave started again (a reload does not get here: it loads the saved trainer) is the same fight */
    ctx.enable_evil_grunts = true;
    ctx.enable_evil_bosses = true;
    /* a Bizarre run (gc/custom.h bizarre, lorenzo 2026-11-30): none of them. run-core then has no battle for those waves (rc < 0) and they are
     * plain wild waves below */
    const bool bizarre = in->custom && gc_custom_bizarre(run);
    if (bizarre) ctx.enable_fixed_rivals = ctx.enable_gym_e4 = ctx.enable_evil_grunts = ctx.enable_evil_bosses = false;
    /* but the sixth rival's wave (195) stays a trainer wave: the app makes it DIO Over Heaven's fight (lorenzo 2026-11-30), and a wild wave
     * when it declines */
    if (bizarre && wave == CLASSIC_FIXED_BOSS_WAVES_RIVAL_6) ctx.enable_fixed_rivals = true;
    if (wave == CLASSIC_FIXED_BOSS_WAVES_EVIL_GRUNT_1 || wave == CLASSIC_FIXED_BOSS_WAVES_EVIL_GRUNT_2
        || wave == CLASSIC_FIXED_BOSS_WAVES_EVIL_GRUNT_3 || wave == CLASSIC_FIXED_BOSS_WAVES_EVIL_GRUNT_4
        || wave == CLASSIC_FIXED_BOSS_WAVES_EVIL_ADMIN_1 || wave == CLASSIC_FIXED_BOSS_WAVES_EVIL_ADMIN_2
        || wave == CLASSIC_FIXED_BOSS_WAVES_EVIL_ADMIN_3
        || wave == CLASSIC_FIXED_BOSS_WAVES_EVIL_BOSS_1 || wave == CLASSIC_FIXED_BOSS_WAVES_EVIL_BOSS_2) {
        /* an admin's gender is the first roll too (and, under Single Generation, a boss's: getRandomTrainerFunc(list, true)); only a grunt
         * reads the second */
        uint32_t h = 2166136261u ^ (uint32_t)wave;   /* FNV-1a over the seed's code units */
        for (size_t i = 0; i < run->run.seed.len; i++) h = (h ^ run->run.seed.u[i]) * 16777619u;
        h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12;
        ctx.evil_gender_roll = in->evil_roll_pinned ? in->evil_roll[0] : (int)(h % 2);
        ctx.evil_double_roll = in->evil_roll_pinned ? in->evil_roll[1] : (int)((h >> 8) % 3);
    }
    pr_new_battle nb;
    unsigned before = run->run.unported;
    int rc = pr_run_new_battle(&run->run, wave, &ctx, &nb);
    note_run_core(run, before);
    bool stand_in = rc < 0;   /* a stand-in for a battle run-core could not make (gc/custom.h: GC_ENC_FIXED_OR_SCRIPTED) */
    if (rc < 0) {
        /* A fixed battle/config closure still outside the current game-core integration: use the
         * established wild stand-in. Mystery Encounters are handled separately below. A Bizarre run's fixed wave is that wild wave by design,
         * not a stand-in */
        const bool bizarre_fixed = bizarre && pr_run_is_fixed_battle(&run->run, wave);
        if (!bizarre_fixed) gc_stub(run, GC_STUB_UNPORTED_ENEMY);
        stand_in = !bizarre_fixed;
        run->run.unported = before;
        pr_run_reset_seed(&run->run, wave);
        pr_rng br = pr_run_battle_rng(&run->run, wave);
        memset(&nb, 0, sizeof nb);
        nb.battle_type = BATTLE_TYPE_WILD;
        nb.trainer_type = nb.variant = nb.template_index = -1;
        pr_run_random_seed_string(&br, nb.battle_seed, 16);
        nb.double_battle=false;
        nb.n_levels = 1;
        nb.levels[0] = pr_run_get_level_for_wave(&run->run, &br, wave);
    }
    if ((!in->custom || gc_debug_mystery_custom()) && nb.battle_type == BATTLE_TYPE_WILD && gc_debug_mystery_pending(run, wave)) {   /* rundriver.txt "mystery=": this wave is the encounter */
        nb.battle_type = BATTLE_TYPE_MYSTERY_ENCOUNTER;
        nb.double_battle = false;
    }
    run->double_battle=nb.double_battle;
    run->battle_type = nb.battle_type;
    run->trainer_type = nb.trainer_type;
    run->trainer_variant = nb.variant;
    run->trainer_name = (int16_t)nb.name;
    run->trainer_partner_name = (int16_t)nb.partner_name;
    memcpy(run->battle_seed, nb.battle_seed, sizeof run->battle_seed);

    /* doPostBattleCleanup (not for the first battle): Pokerus spreads */
    if (prev_wave) {
        bool pk[6];
        for (int i = 0; i < run->n_party; i++) pk[i] = run->party[run->party_order[i]].pokerus;
        pr_run_try_spread_pokerus(&run->run, wave, pk, run->n_party);
        for (int i = 0; i < run->n_party; i++) run->party[run->party_order[i]].pokerus = pk[i];
    }

    /* doPostBattleCleanup precedes the new encounter's generation and save point.
     * The old double flag and player field still belong to the outgoing battle. */
    if (prev_wave) {
        bool reset, new_biome, roll;
        arena_flags(run,prev_wave,&reset,&new_biome,&roll);
        if (reset) {
            gc_battle_cleanup_players(run);
        }
    }

    if (nb.battle_type == BATTLE_TYPE_MYSTERY_ENCOUNTER) {
        int type = GC_ME_MYSTERIOUS_CHALLENGERS, tier = GC_ME_COMMON;
        run->battle_type = BATTLE_TYPE_MYSTERY_ENCOUNTER;
        memcpy(run->battle_seed, nb.battle_seed, sizeof run->battle_seed);
        if (!gc_mystery_select(run, &type, &tier)) {
            type = GC_ME_MYSTERIOUS_CHALLENGERS;
            tier = GC_ME_GREAT;
        }
        gc_mystery_record(run, type, tier);
        in->pending_me_miss = false;

        gc_event *ev = gc_ev_new(run, GC_EV_WAVE);
        if (ev) { ev->a = wave; ev->b = run->biome; ev->c = BATTLE_TYPE_MYSTERY_ENCOUNTER; }
        ev = gc_ev_new(run, GC_EV_MYSTERY);
        if (ev) { ev->a = type; ev->b = tier; ev->c = wave; }

        /* resetArenaEffects, then the biome's weather and terrain, before the save */
        bool reset, new_biome, roll;
        arena_flags(run, prev_wave, &reset, &new_biome, &roll);
        gc_arena_new_battle(run, reset && !prev_wave, roll);

        if (in->custom) {   /* custom content: the wave is reported (a mystery encounter is never offered a rematch) */
            gc_custom_encounter enc;
            memset(&enc, 0, sizeof enc);
            enc.wave = wave;
            enc.biome = run->biome;
            enc.kind = pr_run_is_wave_final(run->run.mode, wave) ? GC_ENC_FINAL : GC_ENC_MYSTERY;
            gc_custom_report(run, &enc);
        }

        /* Upstream saves at the encounter start before showing the mystery node. */
        gc_ev_new(run, GC_EV_SAVE_POINT);
        in->at_save_point = true;
        pr_run_reset_seed(&run->run, wave);
        gc_rq_unshift(run, gc_rp(RP_MYSTERY, type, tier, 0));
        return;
    }

    in->pending_me_miss = pr_run_is_mystery_encounter_valid_for_wave(
        &run->run, nb.battle_type == BATTLE_TYPE_WILD, wave);

    /* EncounterPhase: the enemy party */
    bool ok;
    if(nb.battle_type==BATTLE_TYPE_TRAINER)ok=gen_trainer(run,&nb,prev_wave);
    else {
        ok=true;
        for(int i=0;i<(nb.double_battle?2:1)&&ok;i++) {
            ok=gen_wild_slot(run,nb.levels[i],i);
            if(ok&&!stand_in)sync_wild_nature(run,nb.double_battle,i);
        }
    }
    note_run_core(run, before);
    if (!ok) {
        /* run-core couldn't make it (a trainer's config closure, an unported species pool...): a wild
         * battle of the same level stands in, rolled again on the wave's seed */
        stand_in = true;
        gc_stub(run, GC_STUB_UNPORTED_ENEMY);
        run->run.unported = before;
        run->battle_type = BATTLE_TYPE_WILD;
        run->double_battle=false;
        run->trainer_type = run->trainer_variant = -1;
        run->trainer_name = run->trainer_partner_name = -1;
        pr_run_reset_seed(&run->run, wave);
        if (!gen_wild(run, nb.levels[0])) {
            /* last resort: the lead of the player's species list at the wave's level */
            pr_enemy_gen g;
            memset(&g, 0, sizeof g);
            g.id = (uint32_t)floor(pr_rng_real_in_range(&run->run.rng, 0, 4294967296.0));
            g.fusion_species = -1;
            g.friendship = -1;
            gc_mon_new_enemy(run, &run->enemy[0], SPECIES_ID_RATTATA, nb.levels[0], &g, 0);
            gc_port_enemy_moveset(run, &run->enemy[0]);
            run->n_enemy = 1;
            run->run.unported = before;
        }
    }

    /* EncounterPhase distributes shields by primary-form BST when both wild
     * opponents are bosses; the denominator includes the whole enemy party. */
    if(run->battle_type==BATTLE_TYPE_WILD&&run->double_battle){
        int bosses=0,total=0;
        for(int k=0;k<run->n_enemy;k++){pr_pokemon *p=&run->enemy[k].b;bosses+=p->is_boss;const pr_form *f=gc_form(p->species,p->form);for(int j=0;j<6;j++)total+=f->base_stats[j];}
        if(bosses>1&&total>0)for(int k=0;k<run->n_enemy;k++){
            pr_pokemon *p=&run->enemy[k].b;if(!p->is_boss)continue;const pr_form *f=gc_form(p->species,p->form);int bst=0;for(int j=0;j<6;j++)bst+=f->base_stats[j];
            p->boss_segments=(uint8_t)ceil((double)p->boss_segments*bst/total);p->boss_segment_index=p->boss_segments-1;
        }
    }
    /* custom content: an eligible ordinary trainer wave may become a custom team's (gc/custom.h, trainer()); before the party is finished,
     * so the dex, the items and the AI see only the party that fights */
    /* D'Arby's rematch (custom content, Bizarre runs): only with sealed souls, which only his encounter makes; it takes the wave before the app's hook */
    const bool darby = !stand_in && gc_darby_sealed(run) && gc_custom_trainer_wave(run, wave) && gc_darby_rematch_due(run, wave) && gc_darby_build_rematch(run);
    /* a Bizarre run offers every trainer wave (gc/custom.h bizarre) and a wave the app declines (no JoJo trainer of the biome left) is a wild one */
    if (!darby && in->custom && !stand_in && (bizarre ? gc_custom_bizarre_wave(run, wave) : gc_custom_trainer_wave(run, wave))) {
        gc_custom_encounter enc;
        memset(&enc, 0, sizeof enc);
        enc.wave = wave;
        enc.biome = run->biome;
        enc.kind = GC_ENC_TRAINER;
        enc.level = run->enemy[0].b.level;
        enc.species = run->enemy[0].b.species;
        if (!gc_custom_trainer(run, &enc) && bizarre) {
            run->battle_type = BATTLE_TYPE_WILD;
            run->double_battle = false;
            run->trainer_type = run->trainer_variant = -1;
            run->trainer_name = run->trainer_partner_name = -1;
            pr_run_reset_seed(&run->run, wave);
            pr_rng br = pr_run_battle_rng(&run->run, wave);
            const int level = pr_run_get_level_for_wave(&run->run, &br, wave);
            if (!gen_wild(run, level)) {   /* as the stand-in's last resort */
                pr_enemy_gen g;
                memset(&g, 0, sizeof g);
                g.id = (uint32_t)floor(pr_rng_real_in_range(&run->run.rng, 0, 4294967296.0));
                g.fusion_species = -1;
                g.friendship = -1;
                gc_mon_new_enemy(run, &run->enemy[0], SPECIES_ID_RATTATA, level, &g, 0);
                gc_port_enemy_moveset(run, &run->enemy[0]);
                run->n_enemy = 1;
            }
            else sync_wild_nature(run, false, 0);
        }
        nb.double_battle = run->double_battle;   /* a single team on a double trainer wave, or the wild wave */
    }
    gc_enemy_finish_party(run);
    run->run.unported = before;
    /* newBattle's resetArenaEffects, then arena.setBiomeWeather / setBiomeTerrain: before the save point and
     * resetSeed, so what they roll is only the arena, not the rolls after them */
    bool reset, new_biome, roll;
    arena_flags(run, prev_wave, &reset, &new_biome, &roll);
    /* Cleanup already reset the outgoing arena. Its removal callbacks may
     * have established new weather, which survives an ordinary trainer entry. */
    gc_arena_new_battle(run, reset && !prev_wave, roll);
    /* custom content: a team's weather for its fight (Howler's fog), right before it, after the arena's own */
    if (in->custom_team_on && in->custom_team.weather) gc_arena_fight_weather(run, in->custom_team.weather);

    gc_event *ev = gc_ev_new(run, GC_EV_WAVE);
    if (ev) { ev->a = wave; ev->b = run->biome; ev->c = run->battle_type; }
    if (run->battle_type == BATTLE_TYPE_TRAINER) {
        ev = gc_ev_new(run, GC_EV_TRAINER);
        if (ev) { ev->a = run->trainer_type; ev->b = run->trainer_variant; }
    }
    /* custom content (gc/custom.h): the wave is reported once its enemy is final, before the save point. The player may be asked here; the
     * rest of the encounter (from the save point on) then runs when the answer comes (gc_custom_answer), or at once when nobody is asked. */
    if (in->custom) {
        gc_custom_encounter enc;
        memset(&enc, 0, sizeof enc);
        enc.wave = wave;
        enc.biome = run->biome;
        enc.level = run->n_enemy ? run->enemy[0].b.level : 0;
        enc.species = run->n_enemy ? run->enemy[0].b.species : 0;
        bool boss = false;
        for (int i = 0; i < run->n_enemy; i++) boss |= run->enemy[i].b.is_boss;
        if (pr_run_is_wave_final(run->run.mode, wave)) enc.kind = GC_ENC_FINAL;
        else if (boss) enc.kind = GC_ENC_BOSS;
        else if (run->battle_type == BATTLE_TYPE_TRAINER) enc.kind = GC_ENC_TRAINER;
        else if (stand_in) enc.kind = GC_ENC_FIXED_OR_SCRIPTED;
        else enc.kind = GC_ENC_ORDINARY_WILD;
        if (nb.double_battle) enc.flags |= GC_ENF_DOUBLES;
        if (enc.kind == GC_ENC_TRAINER && !stand_in && gc_custom_trainer_wave(run, wave)) enc.flags |= GC_ENF_RANDOM_TRAINER;
        if (run->n_enemy && run->enemy[0].b.fusion_species) enc.flags |= GC_ENF_FUSED;
        if (run->n_enemy && run->enemy[0].b.terastallized) enc.flags |= GC_ENF_TERA;
        if (gc_custom_report(run, &enc)) {
            in->custom_offering = true;
            in->custom_offer_reset = reset;
            in->custom_offer_new_biome = new_biome;
            gc_rq_unshift(run, gc_rp(RP_CUSTOM_OFFER, 0, 0, 0));
            return;
        }
    }
    gc_new_battle_start(run, reset, new_biome);
}

/* EncounterPhase from the save point on: what newBattle's start does once the enemy and the arena are set */
void gc_new_battle_start(gc_run *run, bool reset, bool new_biome)
{
    gc_internal *in = gc_int(run);
    const int wave = run->wave;
    /* the save point: gameData.saveAll at the start of the encounter, before anything is shown */
    gc_ev_new(run, GC_EV_SAVE_POINT);
    in->at_save_point = true;
    if (in->pending_me_miss) {
        gc_mystery_increment_miss(run);
        in->pending_me_miss = false;
    }
    /* doEncounter: resetWaveData, then resetSeed() once the encounter is set up */
    pr_run_reset_seed(&run->run, wave);

    if (run->battle_type == BATTLE_TYPE_TRAINER) {
        gc_ev_trainer_dialogue(run, 0);   /* the trainer's line comes before "X would like to battle!" */
        gc_ev_msg(run, run->double_battle ? "battle:trainerAppearedDouble" : "battle:trainerAppeared", 1, gc_m_trainer(run, "trainerName", GC_TNAME_TITLED));
    } else {
        if(run->double_battle&&run->n_enemy>1)
            gc_ev_msg(run,"battle:multiWildAppeared",2,gc_m_mon_name(run,"pokemonName1",1,0),gc_m_mon_name(run,"pokemonName2",1,1));
        else gc_ev_msg(run, "battle:singleWildAppeared", 1, gc_m_mon_name(run, "pokemonName", 1, 0));
    }
    /* the QuietFormChangePhases the wild enemies' constructors queued run right after EncounterPhase, before the player's SummonPhase */
    gc_enemy_apply_learned_forms(run);
    /* doPostBattleCleanup's resetArenaState */
    const bool sent_out = gc_battle_setup_field(run, reset);
    if (run->battle_type == BATTLE_TYPE_TRAINER)
        gc_ev_msg(run, "battle:trainerSendOut", 2, gc_m_trainer(run, "trainerName", GC_TNAME_TRAINER), gc_m_mon_name(run, "pokemonName", 1, 0));
    if (sent_out) gc_ev_msg(run, "battle:playerGo", 1, gc_m_mon(run, "pokemonName", 0, gc_player_active_index(run)));
    /* CheckSwitchPhase: battle-core's start stopped to ask "Will you switch?" (run->ask_switch); the rest of the
     * start (InitEncounterPhase and the enemy's PostSummonPhase) runs once it is answered */
    if (run->eng.awaiting_confirm) gc_rq_unshift(run, gc_rp(RP_CHECK_SWITCH, 0, 0, 0));
    /* LevelCapPhase, after a new biome's encounter */
    if (new_biome && run->bt.max_exp_level > in->last_max_exp_level)
        gc_ev_msg(run, "battle:levelCapUp", 1, pr_arg_int("levelCap", run->bt.max_exp_level));
}

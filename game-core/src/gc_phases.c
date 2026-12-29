/* The run-level phases, one handler each: src/phases/ from the CommandPhase to the GameOverPhase,
 * minus what only draws (the messages are events, the rest is the app's). gc_phase_start runs a phase
 * and returns true when it is done, false when it waits on a screen; gc_phase_choose takes the answer
 * to that screen (returns true when the phase is done, *ok = false when the answer isn't legal). */
#include "internal.h"
#include "gc/up_achv.h"
#include "gc/football.h"

static gc_mon *pm(gc_run *run, int idx) { return &run->party[idx]; }

/* The battle is won: what VictoryPhase queues after the BattleEndPhase it pushes (battle-core's pr_continue
 * pushed that one, and the turn's rest ran before it). Reached when battle-core stops at that BattleEndPhase. */
void gc_queue_battle_end(gc_run *run)
{
    gc_internal *in = gc_int(run);
    if (gc_rq_has(run, RP_TRAINER_VICTORY)) return;   /* upstream's "temporary hotfix": hasPhaseOfType("TrainerVictoryPhase") */
    if (in->fg.active) {   /* Fun and Games!: handleMysteryEncounterVictory, the Wobbuffet was KOed */
        gc_fg_battle_end(run, true);
        return;
    }
    if (in->clown.active) {   /* Clowning Around: BattleEndPhase, TrainerVictoryPhase, then the shop that fills itself */
        gc_clown_victory(run);
        return;
    }
    if (in->weird.fight) {   /* Weird Dream: BattleEndPhase, TrainerVictoryPhase, then the rewards it set */
        gc_weird_victory(run);
        return;
    }
    if (in->trtest.active) {   /* A Trainer's Test: BattleEndPhase, TrainerVictoryPhase, then the rewards it set */
        gc_trtest_victory(run);
        return;
    }
    if (in->winstrate.active) {   /* The Winstrate Challenge: BattleEndPhase, TrainerVictoryPhase, then doContinueEncounter */
        gc_winstrate_victory(run);
        return;
    }
    if (in->me_reward.active) {   /* handleMysteryEncounterVictory with setEncounterRewards in place: the shop it set */
        gc_me_win_rewards(run);
        return;
    }
    if (in->jobin.punish) {   /* Jobin's team, after he caught the player cheating: his money (half) and the normal reward screen */
        gc_jobin_victory(run);
        return;
    }
    if (in->pillar.active) {   /* the Pillar Men: handleMysteryEncounterVictory, no TrainerVictoryPhase */
        gc_pillar_victory(run);
        return;
    }
    gc_rq_push(run, gc_rp(RP_BATTLE_END, 1, 0, 0));
    if (run->battle_type == BATTLE_TYPE_TRAINER) gc_rq_push(run, gc_rp(RP_TRAINER_VICTORY, 0, 0, 0));
    /* DIO Over Heaven (custom content, an Over Heaven team): the player's party is fully restored after the win (lorenzo 2026-11-30). From the
     * enemies' own passive, which a save keeps (the built team, custom_team, is not saved: a battle reloaded at its start has none) */
    bool over_heaven = false;
    for (int i = 0; i < run->n_enemy; i++) over_heaven |= run->enemy[i].b.custom_passive == PR_CUSTOM_PASSIVE_OVER_HEAVEN;
    if (run->battle_type == BATTLE_TYPE_TRAINER && over_heaven) gc_rq_push(run, gc_rp(RP_PARTY_HEAL, 0, 0, 0));
    gc_darby_rematch_won(run);   /* D'Arby's rematch: after his money and rewards, a screen for each sealed soul */
    const int mode = run->run.mode, wave = run->wave;
    const bool endless = mode == GAME_MODES_ENDLESS || mode == GAME_MODES_SPLICED_ENDLESS;
    const bool classic = gc_is_classic_mode(mode);
    if (endless || !pr_run_is_wave_final(mode, wave)) {
        gc_rq_push(run, gc_rp(RP_EGG_LAPSE, 0, 0, 0));
        if (classic && wave == 165) {
            gc_rphase p = gc_rp(RP_MODIFIER_REWARD, 0, 0, 0); p.key = "LOCK_CAPSULE"; gc_rq_push(run, p);
        }
        if (classic) gc_event_queue_wave_rewards(run, wave);   /* timed events (gc/events.h): getFixedBattleEventRewards, before the shop */
        if (wave % 10) {
            gc_rq_push(run, gc_rp(RP_SELECT_MODIFIER, 0, 0, 0));
        } else if (mode == GAME_MODES_DAILY) {
            gc_rphase p = gc_rp(RP_MODIFIER_REWARD, 0, 0, 0); p.key = "EXP_CHARM"; gc_rq_push(run, p);
            if (wave > 10 && !pr_run_is_wave_final(mode, wave)) { p.key = "GOLDEN_POKEBALL"; gc_rq_push(run, p); }
        } else {
            const int super_exp_wave = endless ? 10 : run->run.offset_gym ? 0 : 20;
            gc_rphase p = gc_rp(RP_MODIFIER_REWARD, 0, 0, 0);
            if (endless && wave == 10) { p.key = "EXP_SHARE"; gc_rq_push(run, p); }
            if (classic && wave == 10) { p.key = "EXP_CHARM"; gc_rq_push(run, p); }
            /* a Bizarre run has no rival to give the Exp Shares: one after each of waves 10, 20, 40 and 100 (lorenzo 2026-11-30) */
            if (classic && (wave == 10 || wave == 20 || wave == 40 || wave == 100) && gc_custom_bizarre(run)) { p.key = "EXP_SHARE"; gc_rq_push(run, p); }
            /* and Ivy's other two items (lorenzo 2026-12-01): the Super Exp Charm with the first Exp Share (wave 10), the Tera Orb with the last (wave 100) */
            if (classic && wave == 10 && gc_custom_bizarre(run)) { p.key = "SUPER_EXP_CHARM"; gc_rq_push(run, p); }
            if (classic && wave == 100 && gc_custom_bizarre(run)) { p.key = "TERA_ORB"; gc_rq_push(run, p); }
            if (wave <= 750 && (wave <= 500 || wave % 30 == super_exp_wave)) {
                p.key = wave % 30 != super_exp_wave || wave > 250 ? "EXP_CHARM" : "SUPER_EXP_CHARM";
                gc_rq_push(run, p);
            }
            if (wave <= 150 && !(wave % 50)) { p.key = "GOLDEN_POKEBALL"; gc_rq_push(run, p); }
            if (endless && !(wave % 50)) {
                p.key = wave % 250 ? "VOUCHER_PLUS" : "VOUCHER_PREMIUM";
                gc_rq_push(run, p);
                gc_rq_push(run, gc_rp(RP_ENEMY_BUFF, 0, 0, 0));
            }
        }
        if (gc_is_new_biome(run, wave)) gc_rq_push(run, gc_rp(RP_SELECT_BIOME, 0, 0, 0));
        gc_rq_push(run, gc_rp(RP_NEW_BATTLE, 0, 0, 0));
    } else {
        run->battle_type = BATTLE_TYPE_CLEAR;
        run->score += pr_run_get_clear_score_bonus(&run->run);
        gc_rq_push(run, gc_rp(RP_GAME_OVER, 1, 0, 0));
    }
    (void)in;
}

/* FaintPhase, on every faint: `for (const pokemon of globalScene.getPlayerField()) if (pokemon?.isActive() || pokemon?.isFainted()) addParticipant(pokemon)`.
 * getPlayerField() is the first one or two members of the party (two in a double battle), whether or not they were sent out, so a member that fainted in
 * an earlier wave and sits behind the lead of a double battle is a participant too and takes its share of the experience. battle-core's own faint step
 * reads its field slots, which hold nothing for a member that was never sent out: this is that step for the foe's faint, where battle-core stops. */
static void add_faint_participants(gc_run *run)
{
    pr_battle *bt = &run->bt;
    for (int k = 0; k < (bt->double_battle ? 2 : 1) && k < run->n_party; k++) {
        const uint32_t id = pm(run, run->party_order[k])->b.id;
        bool have = false;
        for (int i = 0; i < bt->n_participants; i++) have |= bt->participants[i] == id;
        if (have || bt->n_participants >= PR_MAX_PARTY) continue;
        int i = bt->n_participants++;   /* kept sorted, as the producer lists the Set */
        while (i > 0 && bt->participants[i - 1] > id) { bt->participants[i] = bt->participants[i - 1]; i--; }
        bt->participants[i] = id;
    }
}

/* battle-core stopped: queue what upstream would run next */
static void after_stop(gc_run *run, int stop)
{
    gc_internal *in = gc_int(run);
    switch (stop) {
    case PH_TURN_INIT:
        break;   /* the queue is empty: the next turn */
    case PH_SWITCH:
    case PH_REVIVAL_BLESSING:
        if (run->eng.awaiting_pick) gc_rq_unshift(run, gc_rp(RP_SWITCH, 0, 0, 0));
        break;
    case PH_CHECK_SWITCH:
        /* the start's next CheckSwitchPhase asked its question (a double battle has one per Pokemon, the second after the
         * first one's answer or after the party screen a Yes opened) */
        if (run->eng.awaiting_confirm) gc_rq_unshift(run, gc_rp(RP_CHECK_SWITCH, 0, 0, 0));
        break;
    case PH_VICTORY: {
        /* an enemy fainted (or was caught): its VictoryPhase, with the experience, then the rest of the turn.
         * A trainer's next Pokemon is battle-core's: FaintPhase pushed its SwitchSummonPhase, which pr_continue
         * runs where upstream does, after the turn's end-of-turn phases. */
        const pr_pokemon *p = run->bt.field[run->eng.stop_phase.battler >= 0 ? run->eng.stop_phase.battler : 2];
        add_faint_participants(run);
        int idx = -1;
        for (int i = 0; i < run->n_enemy; i++) if (&run->enemy[i].b == p) idx = i;
        /* a Pokemon that was caught: AttemptCapturePhase.catch() runs first (the dex, the party, the held items)
         * and unshifts the VictoryPhase when it is done */
        if (gc_catch_is_catch(run, idx)) gc_rq_unshift(run, gc_rp(RP_CATCH, idx, 0, 0));
        gc_rq_unshift(run, gc_rp(RP_VICTORY, idx, 0, 0));
        in->battle_won = true;
        break;
    }
    case PH_GAME_OVER:
        /* GameOverPhase is unshifted: the rest of the turn never runs, upstream ends the run there */
        gc_rq_clear(run);
        gc_rq_unshift(run, gc_rp(RP_GAME_OVER, 0, 0, 0));
        break;
    case PH_BATTLE_END:
        /* after a VictoryPhase it is the victory's BattleEndPhase, followed by the wave's rewards */
        if (in->battle_won) {
            in->battle_won = false;
            gc_queue_battle_end(run);
            break;
        }
        /* else the wild Pokemon left the field (Roar, Whirlwind, Emergency Exit...): BattleEndPhase(false),
         * then the next wave */
        if (in->fg.active) {   /* Fun and Games!: the Wobbuffet left, which loses the game (handleLoseMinigame) */
            gc_fg_battle_end(run, false);
            break;
        }
        /* fall through */
    case PH_SELECT_MODIFIER: case PH_SELECT_BIOME: case PH_NEW_BATTLE:
        gc_rq_push(run, gc_rp(RP_BATTLE_END, 0, 0, 0));
        if (gc_is_new_biome(run, run->wave)) gc_rq_push(run, gc_rp(RP_SELECT_BIOME, 0, 0, 0));
        gc_rq_push(run, gc_rp(RP_NEW_BATTLE, 0, 0, 0));
        break;
    default:
        break;
    }
}

/* ---- applyPartyExp ---- */
/* The party as applyPartyExp reads it. participants = the Set of participant ids; the caller sets trainer_battle and
 * me_exp_multiplier (NAN: not a mystery encounter's battle) */
void gc_exp_party_build(gc_run *run, pr_exp_party *pp, const uint32_t *participants, int n_participants)
{
    memset(pp, 0, sizeof *pp);
    for (int k = 0; k < run->n_party; k++) {
        const gc_mon *m = pm(run, run->party_order[k]);
        pp->party[k].id = m->b.id;
        pp->party[k].level = m->b.level;
        pp->party[k].hp = m->b.hp;
        pp->party[k].pokerus = m->pokerus;
        for (int i = 0; i < n_participants; i++) pp->party[k].participated |= participants[i] == m->b.id;
    }
    pp->n_party = run->n_party;
    pp->n_participants = n_participants;
    pp->max_exp_level = pr_run_get_max_exp_level(&run->run, run->wave, false);
    pp->trainer_battle = run->battle_type == BATTLE_TYPE_TRAINER;
    pp->me_exp_multiplier = NAN;
    pp->exp_share_stacks = gc_item_stack(run, "EXP_SHARE");
    pp->exp_balance_stacks = gc_item_stack(run, "EXP_BALANCE");
    pp->oval_charm_stacks = gc_item_stack(run, "OVAL_CHARM");
    for (int i = 0; i < run->n_items && pp->n_eggs < 16; i++) {
        const gc_item *it = &run->items[i];
        double boost = !strcmp(it->key, "LUCKY_EGG") ? 40 : !strcmp(it->key, "GOLDEN_EGG") ? 100 : 0;
        if (boost > 0 && it->pokemon_id) {
            pp->eggs[pp->n_eggs].pokemon_id = it->pokemon_id;
            pp->eggs[pp->n_eggs].stacks = it->stack;
            pp->eggs[pp->n_eggs].boost_percent = boost;
            pp->n_eggs++;
        }
    }
}

/* the phases applyPartyExp unshifts: an ExpPhase / ShowPartyExpBarPhase per member that gets experience */
void gc_exp_party_queue(gc_run *run, const pr_exp_party *pp, double exp_value, bool use_wave_index_multiplier)
{
    int idx[PR_MAX_EXP_PARTY];
    double amount[PR_MAX_EXP_PARTY];
    const int n = pr_run_apply_party_exp(pp, exp_value, use_wave_index_multiplier, run->wave, idx, amount);
    for (int i = 0; i < n; i++) {
        if (!amount[i]) continue;
        const int storage = run->party_order[idx[i]];
        gc_rphase p = gc_rp(RP_EXP, storage, pm(run, storage)->b.on_field, 0);
        p.d = amount[i];
        gc_rq_unshift(run, p);
    }
}

/* ---- VictoryPhase ---- */
static void victory(gc_run *run, int enemy_idx)
{
    pr_battle *bt = &run->bt;
    if (enemy_idx >= 0) {
        const pr_pokemon *e = &run->enemy[enemy_idx].b;
        const pr_form *f = gc_form(e->species, e->form);
        /* getExpValue(): getBaseExp() (x1.5 for mega, primal and gigantamax forms) * level / 5 + 1 */
        const double base = f->exp_boost ? f->base_exp * 1.5 : f->base_exp;
        const double exp_value = base * e->level / 5 + 1;
        /* applyPartyExp(expValue, pokemonDefeated = true) */
        pr_exp_party pp;
        gc_exp_party_build(run, &pp, bt->participants, bt->n_participants);
        if (run->me_battle) {   /* isBattleMysteryEncounter(): floor(expValue * the encounter's expMultiplier), 1; Mysterious Challengers' brutal fight sets 0.9 */
            const gc_internal *gi = gc_int(run);
            pp.me_exp_multiplier = gi->pillar.active && gi->pillar.mc && gi->pillar.option == 2 ? 0.9 : 1.0;
        }
        /* Participating survivors gain friendship through the bounded Bell
         * projection. Unrepresented stock retains the counted legacy gain. */
        if (bt->n_participants > 0)
            for (int k = 0; k < run->n_party; k++) {
                gc_mon *m = pm(run, run->party_order[k]);
                if (m->b.hp > 0 && pp.party[k].participated) {
                    if (!gc_soothe_battle_gain(run,run->party_order[k])) {
                        gc_stub(run,GC_STUB_REWARD_APPLY);
                        gc_system_add_friendship(run->sys, run, m, 3, false);
                    }
                    /* applyPartyExp: first held Brace before the EXP-level cap
                     * gate. Pinned capture also queues VictoryPhase, hence true. */
                    for (int j = 0; j < run->n_items; j++) {
                        gc_item *it = &run->items[j];
                        if (it->detached || it->pokemon_id != m->b.id
                            || strcmp(it->key, "MYSTERY_ENCOUNTER_MACHO_BRACE")) continue;
                        if (it->stack < 50) {
                            it->stack++;
                            for (int q = 0; q < run->n_items; q++) run->items[q].virtual_stack = 0;
                            gc_items_to_battle(run);
                            for (int q = 0; q < run->n_party; q++) gc_mon_recalc(run, &run->party[q]);
                        }
                        break;
                    }
                }
            }
        gc_exp_party_queue(run, &pp, exp_value, false);
    }
    /* VictoryPhase.start, at the trainer's last Pokemon (not a mystery encounter's battle, and once: the second VictoryPhase of a double KO finds
     * the TrainerVictoryPhase queued): pushing the SelectModifierPhase (a wave not ending in 0, before the final one) calls getFixedBattle(wave).
     * Its Single Generation hook builds the Elite Four list, with its randSeedItem calls on the scene's RNG: two draws at 182, one at 186.
     * reward-core's pr_reward_fixed_battle_settings is that call. The settings it returns are not used yet: the reward screen after a fixed battle is
 * a plain one, so the rivals' and the evil bosses' guaranteed tiers are missing in every mode (a known gap, not this hook's) */
    if (run->me_battle || run->battle_type != BATTLE_TYPE_TRAINER || gc_int(run)->victory_queued) return;
    for (int i = 0; i < run->n_enemy; i++) if (run->enemy[i].b.hp > 0) return;
    gc_int(run)->victory_queued = true;
    const int mode = run->run.mode, wave = run->wave;
    const bool endless = mode == GAME_MODES_ENDLESS || mode == GAME_MODES_SPLICED_ENDLESS;
    if ((endless || !pr_run_is_wave_final(mode, wave)) && wave % 10) {
        pr_reward_custom unused;
        run->run.rng = bt->rng;
        pr_reward_fixed_battle_settings(&run->run, wave, false, &unused);
        bt->rng = run->run.rng;
    }
}

/* ---- ExpPhase / ShowPartyExpBarPhase ---- */
static void exp_phase(gc_run *run, gc_rphase *p)
{
    gc_mon *m = pm(run, p->a);
    const double exp = floor(gc_apply_exp_boosters(run, p->d));
    /* Decimal integer interpolation agrees with native Number for safe
     * integers. Keep larger/invalid awards explicit rather than narrowing or
     * inventing text for the unsupported Number-to-string domain. */
    if (!isfinite(exp) || exp < 0 || exp > 9007199254740991.0) {
        run->run.unported |= PR_REWARD_UNPORTED_LEVEL;
        return;
    }
    if (p->b) gc_ev_msg(run, "battle:expGain", 2, gc_m_mon(run, "pokemonName", 0, p->a), pr_arg_int64("exp", (int64_t)exp));
    const int last = m->b.level;
    const double before = m->exp;
    gc_mon_add_exp(run, m, exp);
    gc_event *ev = gc_ev_new(run, GC_EV_EXP);
    if (ev) {
        ev->a = p->a;
        ev->b = exp <= INT32_MAX ? (int32_t)exp : 0;
        ev->c = last;
        ev->exp_amount = exp;
        ev->exp_before = before;
    }
    if (m->b.level > last) gc_rq_unshift(run, gc_rp(RP_LEVEL_UP, p->a, last, m->b.level));
}

/* ---- LevelUpPhase ---- */
static void level_up(gc_run *run, gc_rphase *p)
{
    gc_mon *m = pm(run, p->a);
    gc_stats_level_up(run->sys, p->c);   /* LevelUpPhase.start: gameStats.highestLevel */
    gc_up_achv_level(run->sys, p->c);    /* ... and validateAchvs(LevelAchv, new NumberHolder(this.level)) */
    gc_mon_recalc(run, m);
    gc_event *ev = gc_ev_new(run, GC_EV_LEVEL_UP);
    if (ev) { ev->a = p->a; ev->b = p->c; ev->c = p->b; ev->hp = (int32_t)m->b.hp; }
    gc_ev_msg(run, "battle:levelUp", 2, gc_m_mon(run, "pokemonName", 0, p->a), pr_arg_int("level", p->c));
    /* end(): the new level moves, then the evolution check */
    if (p->b < 100) {
        uint16_t mv[32];
        const int n = gc_level_up_moves(m, p->b + 1, mv, 32);
        for (int i = 0; i < n; i++) gc_rq_unshift(run, gc_rp(RP_LEARN_MOVE, p->a, mv[i], 0));
        /* the prevolutions' moves only get a message (battle:prevoMovePrompt): their learnsets aren't
         * walked yet */
    }
    if (!m->pause_evolutions) {
        bool fusion = false;
        int evo;
        if (gc_int(run)->football) {
            /* football's own rules (the first of the forms its screen offers); a member there is never a fusion */
            int forms[GC_FOOTBALL_MAX_EVOLUTIONS];
            evo = gc_mon_football_evolutions(run, m, p->b, forms, GC_FOOTBALL_MAX_EVOLUTIONS) > 0 ? forms[0] : -1;
        } else {
            evo = gc_mon_get_evolution_target(run, m, &fusion);
        }
        if (evo >= 0) {
            gc_rphase request = gc_rp(RP_EVOLUTION, p->a, evo, p->b);
            request.d = fusion;
            gc_rq_unshift(run, request);
        }
    }
}

/* ---- LearnMovePhase ---- */
static void learn(gc_run *run, int idx, int move, int slot)
{
    gc_mon *m = pm(run, idx);
    gc_mon_set_move(m, slot, move);
    gc_event *ev = gc_ev_new(run, GC_EV_MOVE_LEARNED);
    if (ev) { ev->a = idx; ev->b = slot; ev->c = move; }
    gc_ev_msg(run, "battle:learnMove", 2, gc_m_mon(run, "pokemonName", 0, idx), pr_arg_move("moveName", move));
    uint16_t form;
    if (pr_learned_form_target(&run->bt, &m->b, &form))
        gc_rq_push(run, gc_rp(RP_REWARD_FORM, idx, form, 0));
}

/* LearnMovePhase.learnMove's first lines, by learn type (p->c: 1 = TM, 2 = Memory Mushroom with its price in p->d, -1 for a free
 * reward; 0 = a level-up move, which does nothing here). A TM and a free Memory Mushroom take the queued copy of the reward screen
 * with them (SelectModifierPhase.applyModifier queued it so a move that is NOT learned returns to the screen); a bought Memory Mushroom
 * is paid for only now, and the copy stays as the shop goes on */
static void learned_tm(gc_run *run,const gc_rphase *p){
    if(p->c==2){
        /* Memory Mushroom: a bought one pays now (the pick did not), a free one drops the screen's copy like a TM */
        if(p->d>=0){run->money-=p->d;gc_ev_money(run,-p->d);return;}
    }else{
        if(p->c!=1)return;
        if(!gc_mon_remember_tm(run,pm(run,p->a),p->b))return;
    }
    gc_rq_remove(run,RP_SELECT_MODIFIER);
    gc_int(run)->reward.copy_pending=false;
}

static bool learn_move_start(gc_run *run, gc_rphase *p)
{
    gc_mon *m = pm(run, p->a);
    const int move = p->b;
    if (pr_moves[move].unimplemented) return true;
    for (int i = 0; i < PR_N_MOVES(&m->b); i++) if (PR_MOVES(&m->b)[i] == move && move != MOVE_ID_SKETCH) return true;
    if (PR_N_MOVES(&m->b) < 4) { learned_tm(run,p);learn(run, p->a, move, PR_N_MOVES(&m->b)); return true; }
    gc_ev_msg(run, "battle:learnMovePrompt", 2, gc_m_mon(run, "pokemonName", 0, p->a), pr_arg_move("moveName", move));
    gc_ev_msg(run, "battle:learnMoveLimitReached", 1, gc_m_mon(run, "pokemonName", 0, p->a));
    gc_screen *s = &run->screen;
    memset(s, 0, sizeof *s);
    s->kind = GC_SCREEN_LEARN_MOVE;
    s->party = (int8_t)p->a;
    s->move = (uint16_t)move;
    return false;
}

/* ---- EvolutionPhase ---- */
static bool evolution_start(gc_run *run, gc_rphase *p)
{
    gc_mon *m = pm(run, p->a);
    gc_ev_msg(run, "menu:evolving", 1, gc_m_mon(run, "pokemonName", 0, p->a));
    gc_screen *s = &run->screen;
    memset(s, 0, sizeof *s);
    s->kind = GC_SCREEN_EVOLVE;
    s->party = (int8_t)p->a;
    s->species = gc_evo_data[p->b].species;
    (void)m;
    return false;
}

static void evolve(gc_run *run, gc_rphase *p)
{
    gc_mon *m = pm(run, p->a);
    const bool fusion = p->d == 1;
    const int before = fusion ? m->b.fusion_species : m->b.species;
    const pr_msg_arg pre_name = gc_m_mon(run, "pokemonName", 0, p->a);
    gc_mon_evolve_target(run, m, p->b, fusion);
    gc_event *ev = gc_ev_new(run, GC_EV_EVOLVED);
    if (ev) { ev->a = p->a; ev->b = before; ev->c = fusion ? m->b.fusion_species : m->b.species; }
    gc_ev_msg(run, "menu:evolutionDone", 2, pre_name, pr_arg_pokemon_plain_name(&run->bt, "evolvedPokemonName", &m->b)); /* upstream: this.pokemon.name, not the nickname */
    /* postEvolve: getLevelMoves({startingLevel: lastLevel + 1, includeEvolutionMoves}) filtered to the evolution moves
     * (level 0) of the evolved form, one LearnMovePhase each */
    uint16_t learned[64];
    const int n_learned = gc_evolution_moves(m, learned, 64);
    for (int i = 0; i < n_learned; i++) gc_rq_unshift(run, gc_rp(RP_LEARN_MOVE, p->a, learned[i], 0));
}

/* ---- BattleEndPhase ---- */
/* Battle.pickUpScatteredMoney: every MoneyMultiplierModifier (Amulet Coin) in the list's order adds
 * floor(value * 0.2 * stacks), Happy Hour doubles it, then addMoney and the "picked up" message */
void gc_pick_up_scattered_money(gc_run *run)
{
    pr_battle *bt = &run->bt;
    double amount = bt->money_scattered;
    for (int i = 0; i < run->n_items; i++)
        if (!strcmp(run->items[i].key, "AMULET_COIN")) amount += floor(amount * 0.2 * run->items[i].stack);
    if (pr_arena_has_tag(bt, ARENA_TAG_TYPE_HAPPY_HOUR, ARENA_TAG_SIDE_BOTH)) amount *= 2;
    run->money = pr_run_add_money(run->money, amount);
    gc_ev_money(run, amount);
    gc_event *message = gc_ev_msg(run, "battle:moneyPickedUp", 1, pr_arg_money_en_us("moneyAmount", amount));
    if (message) message->prompt = true;
    bt->money_scattered = 0;
}

/* BattleEndPhase callbacks in party order, before money and enemy-item cleanup. */
static void post_battle_money(gc_run *run, bool victory)
{
    pr_battle *bt = &run->bt;
    bt->game_mode = run->run.mode;
    bt->wave_index = run->wave;
    gc_challenge_to_battle(run, bt);
    bt->n_party[0] = run->n_party;
    for (int k = 0; k < run->n_party; k++) {
        pr_pokemon *p = &run->party[run->party_order[k]].b;
        bt->party[0][k] = p;
        pr_update_passive(bt, p);
    }
    gc_items_to_battle(run);
    bt->rng = run->run.rng;
    bt->rng_live = true;
    pr_prepare_post_battle_money(bt, &run->eng, victory);
    pr_run_post_battle_money(bt, &run->eng);
    gc_items_from_battle(run);
    run->run.rng = bt->rng;
    gc_battle_note_unported(run);
    gc_ev_battle(run);
}

static void battle_end(gc_run *run, gc_rphase *p)
{
    gc_internal *in = gc_int(run);
    pr_battle *bt = &run->bt;
    bool victory = p->a;
    /* hasPhaseOfType with the victory predicate observes every level before removal. */
    gc_rqueue *q = &in->rq;
    for (int l = 0; l < q->n_levels; l++)
        for (int k = 0; k < q->n[l]; k++)
            if (q->q[l][k].type == RP_BATTLE_END) victory |= q->q[l][k].a;
    gc_rq_remove_all(run, RP_BATTLE_END);
    /* gameStats.battles++, highestEndlessWave and, for a won battle with a trainer (an encounter's trainer fight is a TRAINER battle here), trainersDefeated++ */
    gc_stats_battle_end(run->sys, run->run.mode, run->wave, victory, run->battle_type == BATTLE_TYPE_TRAINER);
    if (victory) {
        /* currentBattle.addBattleScore(): Sine.easeIn over the turns taken */
        double mult = run->n_enemy / 2.0 + 0.5;
        for (int i = 0; i < run->n_enemy; i++)
            if (run->enemy[i].b.is_boss) mult *= run->enemy[i].b.boss_segments / 1.5 / run->n_enemy;
        double t = bt->turn - 2 < 10 * mult ? bt->turn - 2 : 10 * mult;
        double v = 1 - t / (10 * mult);
        double ease = v == 0 ? 0 : v == 1 ? 1 : 1 - cos(v * 3.141592653589793 / 2);   /* Phaser's Sine.In */
        run->score += (int)ceil(bt->battle_score * ease);
    }
    /* Endless graceful end runs before callbacks and cancels queued rewards/new battle. */
    if ((run->run.mode == GAME_MODES_ENDLESS || run->run.mode == GAME_MODES_SPLICED_ENDLESS)
        && run->wave >= 5850) {
        if (victory) gc_reward_gain(run, "VOUCHER_PREMIUM");
        gc_rq_clear(run);
        gc_rq_unshift(run, gc_rp(RP_GAME_OVER, 1, 0, 0));
    }
    post_battle_money(run, victory);
    /* PR_DEV_ILLUSION: IllusionPostBattleAbAttr, the disguise ends with the battle (the next one's start gives it again) */
    if (bt->deviations & PR_DEV_ILLUSION)
        for (int i = 0; i < run->n_party; i++) pr_break_illusion(&run->party[i].b);
    /* BattleEndPhase: currentBattle.pickUpScatteredMoney() (Pay Day) */
    if (bt->money_scattered) gc_pick_up_scattered_money(run);
    /* clearEnemyHeldItemModifiers; then the bounded temporary booster lapse. */
    run->n_enemy_items = 0;
    gc_items_prune_orphans(run);   /* updateModifiers() in BattleEndPhase: the enemies' items a catch carried over are nobody's now */
    if (!gc_temp_lapse(run, NULL)) gc_stub(run, GC_STUB_POST_BATTLE);
    if (!gc_lure_lapse(run, NULL)) gc_stub(run, GC_STUB_POST_BATTLE);
    if (!victory && !gc_rq_has(run, RP_SELECT_MODIFIER)) {
        /* a successful run gives nothing, a kill earlier in the battle or not (upstream 86649c6b4: the player won't get rewards when running after
         * defeating an enemy) */
        if (!bt->successful_run) {
            if (bt->enemy_faints > 0) gc_rq_unshift(run, gc_rp(RP_SELECT_MODIFIER, 0, 0, 0));
            else gc_rq_unshift(run, gc_rp(RP_SELECT_MODIFIER, 1, 0, 0));   /* no reroll, no fill: rewards stub */
        }
    }
    in->last_battle_type = run->battle_type;
    in->last_final_boss = gc_is_classic_mode(run->run.mode) && pr_run_is_wave_final(run->run.mode, run->wave);
    in->last_max_exp_level = bt->max_exp_level;
    gc_tonio_resolve(run);   /* Tonio's Trattoria (custom content): the wave after the meals is over, the Pokemon still standing are healed and level up, before the rewards */
    gc_battle_end_cleanup(run);
}

/* ---- TrainerVictoryPhase / MoneyRewardPhase ---- */
static void trainer_victory(gc_run *run)
{
    const gc_trainer_config *c = gc_trainer_config_of(run->trainer_type);
    gc_rphase p = gc_rp(RP_MONEY_REWARD, 0, 0, 0);
    p.d = (c ? c->money_multiplier : 1) * gc_jobin_take_money_multiplier(run);   /* config.moneyMultiplier; Jobin's punishment fight pays half */
    gc_rq_unshift(run, p);
    /* TrainerVictoryPhase's rewards: the config's modifierRewardFuncs, one ModifierRewardPhase each, in order, then the
     * boss voucher. Which items and which trainer has a voucher are reward-core's (pr_reward_trainer_victory_rewards,
     * diff-tested): its items are the reward funcs' first and the voucher's reward last. If reward-core doesn't have
     * the trainer's rewards, they are not given and the stand-in counts it. */
    const int n_funcs = c ? c->n_reward_funcs : 0;
    pr_reward_trainer_victory tv;
    const bool unlocked = gc_system_has_voucher_unlock(run->sys, run->trainer_type);
    if (pr_reward_trainer_victory_rewards(run->trainer_type, unlocked, gc_event_effects_now(run).upgrade_vouchers != 0, &tv) != 0 || tv.n_items < n_funcs) {
        if (n_funcs) gc_stub(run, GC_STUB_TRAINER_REWARDS);
        tv.voucher_type = -1;
        tv.n_items = 0;
    }
    for (int i = 0; i < n_funcs && i < tv.n_items; i++) {
        gc_rphase rp = gc_rp(RP_MODIFIER_REWARD, 0, 0, 0);
        rp.key = pr_item_keys[tv.items[i]];
        gc_rq_unshift(run, rp);
    }
    /* The boss voucher: Object.hasOwn(vouchers, key) && !globalScene.validateVoucher(voucher) && config.isBoss.
     * validateVoucher unlocks the voucher now and counts it (the first win of a boss: unlocked, +1 of the voucher's
     * own type, no reward) and returns true, so the ModifierRewardPhase is queued only on a later win, when it was
     * unlocked already. Without system data (sys NULL = no system updates) nothing unlocks and no voucher is given.
     * getUpgradeUnlockedVouchers(): a timed event's (gc/events.h, asked now) gives the upgraded voucher of the table. */
    /* a custom team on the trainer's wave (a JoJo character on a gym wave, lorenzo 2026-12-01) is not that trainer: beating it unlocks and
     * gives no voucher of his, so it counts toward no Gym Leader, Elite Four or Champion achievement (they read the unlocks) */
    if (tv.voucher_type >= 0 && !gc_custom_trainer_named(run)) {
        if (tv.unlock_voucher) {
            gc_system_unlock_voucher(run->sys, run->trainer_type, tv.voucher_type);
        } else if (tv.n_items > n_funcs) {
            gc_rphase vp = gc_rp(RP_MODIFIER_REWARD, 0, 0, 0);
            vp.key = pr_item_keys[tv.items[tv.n_items - 1]];
            gc_rq_unshift(run, vp);
        }
    }
    /* a custom team on a Breeder's wave is not a Breeder */
    if (!gc_custom_trainer_named(run)) gc_up_achv_trainer_won(run->sys, run->biome, run->trainer_type);   /* Breeders in Space */
    gc_event *defeated = gc_ev_msg(run, "battle:trainerDefeated", 1, gc_m_trainer(run, "trainerName", GC_TNAME_TITLED));
    if (defeated) {
        defeated->a = run->trainer_type;   /* for the victory music: the next wave may have started by the time the app plays this */
        defeated->b = gc_custom_trainer_named(run);   /* a custom team's (a JoJo character's) battle */
    }
    gc_ev_trainer_dialogue(run, 1);   /* then the trainer's victory line, before the money and the rewards */
}

static void money_reward(gc_run *run, double mult)
{
    int stacks[8], n = 0;
    for (int i = 0; i < run->n_items && n < 8; i++)
        if (!strcmp(run->items[i].key, "AMULET_COIN")) stacks[n++] = run->items[i].stack;
    const double amount = pr_run_get_money_reward(run->wave, mult, stacks, n,
        pr_arena_has_tag(&run->bt, ARENA_TAG_TYPE_HAPPY_HOUR, ARENA_TAG_SIDE_BOTH));
    run->money = pr_run_add_money(run->money, amount);
    gc_ev_money(run, amount);
    gc_event *message = gc_ev_msg(run, "battle:moneyWon", 1, pr_arg_money_en_us("moneyAmount", amount));
    if (message) message->prompt = true;
}

/* ---- SelectModifierPhase ---- */
/* kind: GC_REWARD_* (gc/ports.h). The options and the reroll price are reward-core's, through gc_reward.c */
static void reward_screen(gc_run *run, int kind)
{
    gc_screen *s = &run->screen;
    memset(s, 0, sizeof *s);
    s->kind = GC_SCREEN_REWARD;
    s->n_options = gc_port_reward_options(run, kind, s->options, &s->reroll_cost);
    s->n_shop = 0;
    if (pr_run_get_shop_status(&run->run)) {
        pr_shop_option so[PR_SHOP_ITEM_COUNT_];
        const double base = pr_run_get_wave_money_amount(run->wave, 1);
        const int n = pr_run_get_player_shop_options(&run->run, run->wave, base, so);
        for (int i = 0; i < n && s->n_shop < 16; i++) {
            /* No Reviving: the revive items Hardcore takes out of the shop (run-core does it for the challenge) */
            if (gc_fm_mod(run, GC_FM_NO_REVIVING)
                && (so[i].item == PR_SHOP_REVIVE || so[i].item == PR_SHOP_MAX_REVIVE || so[i].item == PR_SHOP_SACRED_ASH)) continue;
            gc_offer *o = &s->shop[s->n_shop++];
            o->key = pr_shop_item_name[so[i].item];
            o->arg = -1;
            o->tier = 0;
            o->target = gc_reward_target(o->key);
            o->cost = so[i].cost;
        }
    }
    s->can_skip = true;
}

/* SelectModifierPhase.start(): p->a = 1 the no-victory screen, 2 a mystery encounter's custom shop; p->b = a copy of the screen (copy()) */
static bool select_modifier_start(gc_run *run, gc_rphase *p)
{
    if (p->c == 1) { run->screen = run->fm.held; return false; }   /* Classic (Fusion): the screen a fusion left for its moves */
    reward_screen(run, p->b ? GC_REWARD_COPY : p->a == 2 ? GC_REWARD_CUSTOM : p->a ? GC_REWARD_RESTRICTED : GC_REWARD_FIRST);
    return false;
}

static bool select_modifier_choose(gc_run *run, gc_rphase *p, const gc_choice *c, const char **why, bool *ok)
{
    gc_internal *in = gc_int(run);
    gc_screen *s = &run->screen;
    bool moves = false;
    if (gc_fm_choose(run, c, why, ok, &moves)) {
        if (!*ok || !moves) return false;
        run->fm.held = *s;
        gc_rq_unshift(run, gc_rp(RP_SELECT_MODIFIER, p->a, p->b, 1));   /* after the moves */
        return true;
    }
    switch (c->kind) {
    case GC_CH_SKIP:
        *ok = true;
        return true;
    case GC_CH_REWARD:
        if (c->a < 0 || c->a >= s->n_options) { *why = "no such option"; return false; }
        if (!gc_port_apply_reward(run, &s->options[c->a], c->b, c->c, why)) return false;
        *ok = true;
        return true;
    case GC_CH_SHOP: {
        if (c->a < 0 || c->a >= s->n_shop) { *why = "no such item"; return false; }
        gc_offer o = s->shop[c->a];
        o.is_purchase = true;
        if (run->money < o.cost) { *why = "modifierSelectUiHandler:notEnoughMoney"; return false; }
        if (!gc_port_apply_reward(run, &o, c->b, c->c, why)) return false;
        /* applyModifier: a Memory Mushroom is not paid for here but by the LearnMovePhase that learns the move (cancel it and you keep
         * the money); every other purchase is paid now */
        const bool memory = !strcmp(o.key, "MEMORY_MUSHROOM");
        if (!memory) {
            run->money -= o.cost;
            gc_ev_money(run, -o.cost);
        }
        *ok = true;
        /* a purchase keeps the screen open (applyModifier with a cost doesn't end the phase), except the Memory Mushroom's: that phase
         * ends, the LearnMovePhase runs, and the copy of the screen it queued comes back */
        return memory;
    }
    case GC_CH_REROLL:
        if (s->reroll_cost < 0) { *why = "no reroll here"; return false; }
        if (!pr_reward_try_deduct_money(&run->money, s->reroll_cost)) { *why = "modifierSelectUiHandler:notEnoughMoney"; return false; }
        {
            gc_ev_money(run, -s->reroll_cost);
        }
        reward_screen(run, GC_REWARD_REROLL);
        *ok = true;
        return false;
    case GC_CH_LOCK_RARITIES:
        /* toggleRerollLock(): only where a reroll is allowed, and the button only exists with the Lock Capsule */
        if (s->reroll_cost < 0) { *why = "no reroll here"; return false; }
        if (gc_item_stack(run, "LOCK_CAPSULE") <= 0) { *why = "no Lock Capsule"; return false; }
        in->lock_rarities = !in->lock_rarities;
        s->reroll_cost = gc_reward_reroll_cost(run);
        *ok = true;
        return false;
    case GC_CH_TRANSFER:
        /* the transfer callback; leaving the party screen is resetModifierSelect, which shows this same screen again */
        if (!gc_item_transfer(run, c->b, c->a, c->c)) { *why = "the item can't go to that Pokemon"; return false; }
        *ok = true;
        return false;
    case GC_CH_DISCARD:
        if (!gc_item_discard(run, c->b, c->c)) { *why = "no such held item"; return false; }
        *ok = true;
        return false;
    case GC_CH_UNFUSE:
        if (run->fm.on) { *why = "this mode gives both Pokemon back"; return false; }   /* GC_CH_SPLIT */
        /* the party screen's Unsplice, from the Splice and Check Team screens: the reward screen stays as it was */
        if (!gc_fusion_unfuse(run, c->a)) { *why = "not a fusion"; return false; }
        *ok = true;
        return false;
    default:
        *why = "not a reward choice";
        return false;
    }
}

/* ---- SelectBiomePhase / SwitchBiomePhase / PartyHealPhase ---- */
static void set_next_biome(gc_run *run, int biome)
{
    if ((run->wave + 1) % 10 == 1) {
        /* MoneyInterestModifier (Coin Case) */
        int stacks[8], n = 0;
        for (int i = 0; i < run->n_items && n < 8; i++)
            if (!strcmp(run->items[i].key, "COIN_CASE")) stacks[n++] = run->items[i].stack;
        if (n) {
            const double before = run->money;
            run->money = pr_run_apply_money_interest(run->money, stacks, n);
            gc_ev_money(run, run->money - before);
        }
        /* applyChallenges(PARTY_HEAL): without the heal (Limited Support), a SelectModifierPhase with the current wave's fixed battle's
         * customModifierRewardSettings; no Classic fixed battle at a wave X0 (only the Champion's, 190) sets any, so it is a plain one */
        if (pr_run_get_party_heal_status(&run->run)) gc_rq_unshift(run, gc_rp(RP_PARTY_HEAL, 0, 0, 0));
        else {
            /* isFixedBattle(wave) ? getFixedBattle(wave) : undefined: under Single Generation the Champion's wave (190) builds its list,
             * six randSeedItem draws on the scene's RNG (pr_reward_fixed_battle_settings, the biome path) */
            pr_reward_custom unused;
            pr_reward_fixed_battle_settings(&run->run, run->wave, true, &unused);
            gc_rq_unshift(run, gc_rp(RP_SELECT_MODIFIER, 0, 0, 0));
        }
    }
    gc_rq_unshift(run, gc_rp(RP_SWITCH_BIOME, biome, 0, 0));
}

static bool select_biome_start(gc_run *run, gc_rphase *p)
{
    uint8_t choices[PR_MAX_BIOME_LINKS];
    int n = 0;
    const bool map = gc_item_stack(run, "MAP") > 0;
    const int next = pr_run_select_next_biome(&run->run, &run->depths, run->biome, run->wave, map, choices, &n);
    if (next >= 0) { set_next_biome(run, next); return true; }
    gc_screen *s = &run->screen;
    memset(s, 0, sizeof *s);
    s->kind = GC_SCREEN_BIOME;
    s->n_biomes = n;
    memcpy(s->biomes, choices, (size_t)n);
    (void)p;
    return false;
}

static void party_heal(gc_run *run)
{
    run->bt.player_teras_used_known = true;
    run->bt.player_teras_used = 0;
    /* applyChallenges(PREVENT_REVIVE): Hardcore skips the fainted, and Classic (Fusion)'s No Reviving with it */
    const bool prevent_revive = pr_run_prevent_revive(&run->run) || gc_fm_mod(run, GC_FM_NO_REVIVING);
    for (int i = 0; i < run->n_party; i++) {
        pr_pokemon *b = &run->party[i].b;
        if (prevent_revive && b->hp <= 0) continue;
        b->hp = b->stats[0];
        b->status = STATUS_EFFECT_NONE;
        b->pending_status = STATUS_EFFECT_NONE;
        b->status_toxic_turns = 0;
        b->status_sleep_turns = b->status_freeze_turns = -1;
        for (int k = 0; k < 4; k++) PR_PP_USED(b)[k] = 0;
        pr_sync_moveset_aliases(b);
        gc_event *ev = gc_ev_new(run, GC_EV_HP);
        if (ev) { ev->a = 0; ev->b = i; ev->c = b->hp; }
    }
}

/* ---------------------------------------------------------------- dispatch */
bool gc_phase_start(gc_run *run, gc_rphase *p)
{
    gc_internal *in = gc_int(run);
    switch (p->type) {
    case RP_NEW_BATTLE: {
        bool any = false;
        for (int i = 0; i < run->n_party; i++) any |= gc_mon_allowed(run, &run->party[i]);
        if (!any) { gc_rq_unshift(run, gc_rp(RP_GAME_OVER, 0, 0, 0)); return true; }
        if (in->tonio.n && run->wave > in->tonio.wave) {
            /* Tonio's Trattoria: the wave after the meals had no battle of its own to end (an encounter without a fight): it ends here, the level ups first and then this phase again */
            gc_tonio_resolve(run);
            gc_rq_unshift(run, gc_rp(RP_NEW_BATTLE, 0, 0, 0));
            return true;
        }
        gc_new_battle(run);
        return true;
    }
    case RP_TURN_INIT: {
        /* the battle's start ended in a VictoryPhase: the wild enemy fainted on entry (Stealth Rock or Spikes on a Shedinja or another
         * 1-HP summon). Upstream's FaintPhase queues the VictoryPhase and the TurnInitPhase never comes; the commands must not be asked
         * with nobody to fight (the soak's "asked command with no enemy") */
        if (run->eng.stop == PH_VICTORY) { after_stop(run, PH_VICTORY); return true; }
        /* a TurnInitPhase that came up mid-turn (shiftPhase popped a dynamic marker whose MovePhase was removed): the rest of the turn runs
         * first, then the TurnInitPhase that ends it brings the commands */
        if (gc_battle_has_pending(run)) { after_stop(run, gc_battle_continue_pending(run)); return true; }
        /* TurnInitPhase.start: first a player Pokemon on the field that the challenges no longer allow is switched out; the turn starts
         * again from here once that is done */
        const int illegal = gc_battle_turn_init_challenge(run);
        if (illegal >= 0) { after_stop(run, illegal); return true; }
    }
        if (gc_fg_turn_init(run)) return true;   /* handleMysteryEncounterTurnStartEffects: the minigame decides before the commands */
        gc_battle_turn_init(run);
        if (run->bt.n_me_start) {   /* handleMysteryEncounterBattleStartEffects: the encounter's moves before the first command */
            const int stop = gc_battle_start_effects(run);
            after_stop(run, stop);
            if (stop != PH_TURN_INIT) return true;
        }
        for(int field=0;field<(run->bt.double_battle?2:1);field++) {
            if(run->bt.field[field]&&run->bt.field[field]->hp>0)continue;
            bool bench=false,alive=false;
            for(int i=0;i<run->n_party;i++){bool allowed=gc_mon_allowed(run, &run->party[i]);alive|=allowed;bench|=allowed&&!run->party[i].b.on_field;}
            if(!alive){gc_rq_unshift(run,gc_rp(RP_GAME_OVER,0,0,0));return true;}
            if(bench){gc_rq_unshift(run,gc_rp(RP_SWITCH,1,field,0));return true;}
        }
        gc_rq_unshift(run, gc_rp(RP_COMMAND, 0, 0, 0));
        if(run->bt.double_battle)gc_rq_unshift(run,gc_rp(RP_COMMAND,1,0,0));
        gc_rq_unshift(run, gc_rp(RP_TURN, 0, 0, 0));
        return true;
    case RP_COMMAND:
        run->screen.slot=p->a;
        /* a CommandPhase for each isActive() Pokemon of the field */
        if(!pr_allowed_in_battle(&run->bt,run->bt.field[p->a])||run->bt.commands[p->a].skip)return true;
        if (gc_battle_queued_command(run)) return true;
        gc_battle_command_screen(run);
        return false;
    case RP_TURN: {
        gc_port_enemy_command(run, 2);
        if(run->bt.double_battle)gc_port_enemy_command(run,3);
        /* withSkipEnemyBattleTurns: EnemyCommandPhase still chose (and drew for) the move, but the command is skipped */
        if (gc_int(run)->fg.active) run->bt.commands[2].skip = true;
        after_stop(run, gc_battle_run(run, -2));
        return true;
    }
    case RP_SWITCH:
        if (p->a) {
            /* game-core's own prompt for a fainted lead: every allowed bench member, no skipping */
            gc_screen *s = &run->screen;
            memset(s, 0, sizeof *s);
            s->kind = GC_SCREEN_SWITCH;
            s->slot=p->b;
            for (int i = 0; i < run->n_party; i++) s->pick_ok[i] = gc_mon_allowed(run, &run->party[i]) && !run->party[i].b.on_field;
            return false;
        }
        gc_battle_switch_screen(run);
        return false;
    case RP_VICTORY:
        /* VictoryPhase.start: pokemonDefeated++ except for a mystery encounter that prevents game stats updates (Training Session) */
        if (!gc_int(run)->me_no_stats) gc_stats_pokemon_defeated(run->sys);
        victory(run, p->a);
        /* VictoryPhase.end(): the experience phases it unshifted run first, then the turn goes on where the
         * faint interrupted it */
        gc_rq_unshift(run, gc_rp(RP_CONTINUE, 0, 0, 0));
        return true;
    case RP_CONTINUE:
        after_stop(run, gc_battle_continue(run));
        return true;
    case RP_CHECK_SWITCH: {
        gc_screen *s = &run->screen;
        memset(s, 0, sizeof *s);
        s->kind = GC_SCREEN_CHECK_SWITCH;
        return false;
    }
    case RP_CUSTOM_OFFER: {
        gc_screen *s = &run->screen;
        memset(s, 0, sizeof *s);
        s->kind = GC_SCREEN_CUSTOM_OFFER;
        return false;
    }
    case RP_EXP:
        exp_phase(run, p);
        return true;
    case RP_LEVEL_UP:
        level_up(run, p);
        return true;
    case RP_LEARN_MOVE:
        return learn_move_start(run, p);
    case RP_EVOLUTION:
        return evolution_start(run, p);
    case RP_REWARD_FORM:
        gc_reward_change_form(run, p->a, p->b, p->c);
        return true;
    case RP_EGG_LAPSE:
        if (run->sys) {
            gc_system_increment_egg_steps(run->sys);
            gc_system_hatch_ready_eggs(run);
        }
        return true;
    case RP_BATTLE_END:
        battle_end(run, p);
        return true;
    case RP_TRAINER_VICTORY:
        trainer_victory(run);
        return true;
    case RP_MONEY_REWARD:
        money_reward(run, p->d);
        return true;
    case RP_MODIFIER_REWARD: {
        gc_event *said = gc_reward_gain(run, p->key);
        if (said && p->a) said->prompt = true;   /* ModifierRewardPhase's showText(..., null, true); the waves' own rewards are left as they were */
        return true;
    }
    case RP_ENEMY_BUFF: {
        pr_enemy_buffs buffs;
        memset(&buffs, 0, sizeof buffs);
        /* EnemyPersistentModifiers carry across encounters. Their saved representation is
         * the run's enemy item list with pokemon_id == 0; the encounter builder preserves
         * these entries while replacing per-Pokemon held items. */
        for (int i = 0; i < run->n_enemy_items; i++) {
            const gc_item *it = &run->enemy_items[i];
            for (int item = 14; item <= 22; item++) {
                if (!strcmp(it->key, pr_item_names[item]) && !it->pokemon_id) {
                    int j = 0;
                    while (j < buffs.n && buffs.buff[j].item != item) j++;
                    if (j == buffs.n && buffs.n < 32) buffs.buff[buffs.n++].item = (uint8_t)item;
                    if (j < buffs.n) buffs.buff[j].stack = it->stack;
                    break;
                }
            }
        }
        if (pr_run_add_enemy_buffs(&run->run, run->wave, &buffs) < 0) {
            gc_stub(run, GC_STUB_UNPORTED_ENEMY);
            return true;
        }
        for (int i = 0; i < run->n_enemy_items; ) {
            const gc_item *it = &run->enemy_items[i];
            bool buff = false;
            for (int item = 14; item <= 22; item++) buff |= !strcmp(it->key, pr_item_names[item]) && !it->pokemon_id;
            if (!buff) { i++; continue; }
            for (int j = i; j < run->n_enemy_items - 1; j++) run->enemy_items[j] = run->enemy_items[j + 1];
            memset(&run->enemy_items[--run->n_enemy_items], 0, sizeof run->enemy_items[0]);
        }
        for (int i = 0; i < buffs.n; i++) {
            const int item = buffs.buff[i].item;
            if (item >= 14 && item <= 22 && run->n_enemy_items < GC_MAX_ITEMS) {
                gc_item *it = &run->enemy_items[run->n_enemy_items++];
                memset(it, 0, sizeof *it);
                it->key = pr_item_names[item]; it->arg = -1; it->stack = buffs.buff[i].stack;
                it->non_transferable = true;
            }
        }
        return true;
    }
    case RP_SELECT_MODIFIER:
        return select_modifier_start(run, p);
    case RP_SELECT_BIOME:
        pr_run_reset_seed(&run->run, run->wave);
        return select_biome_start(run, p);
    case RP_SWITCH_BIOME: {
        run->bt.player_teras_used_known = true;
        run->bt.player_teras_used = 0;
        run->biome = p->a;
        gc_event *ev = gc_ev_new(run, GC_EV_BIOME);
        if (ev) ev->a = p->a;
        /* behind the heal, which waits in front of it at this level's end (set_next_biome: the heal is queued first) */
        if (gc_run_has_pc(run)) gc_rq_unshift(run, gc_rp(RP_PC, 0, 0, 0));
        return true;
    }
    case RP_PC:
        return gc_fm_pc_start(run);
    case RP_PARTY_HEAL:
        party_heal(run);
        return true;
    case RP_ME_BEFORE_REWARDS:
        if (gc_superfan_tutor_start(run)) return false;   /* the Bug-type move tutor waits for the player's pick */
        if (gc_int(run)->training.away) gc_training_return(run);
        else { gc_berries_reward(run); gc_avarice_reward(run); gc_fiery_reward(run); gc_teleport_reward(run); gc_breeder_reward(run); gc_trtest_reward(run); gc_weird_reward(run); }
        return true;
    case RP_SAFARI:
        return gc_safari_next(run, p->a);
    case RP_WINSTRATE:
        gc_winstrate_next(run);
        return true;
    case RP_MYSTERY: {
        gc_screen *s = &run->screen;
        memset(s, 0, sizeof *s);
        s->kind = GC_SCREEN_MYSTERY;
        s->mystery_type = (int8_t)p->a;
        s->mystery_tier = (int8_t)p->b;
        in->me_question = true;
        if (in->me_loaded) {
            /* the question's setup counts the stand-ins it uses (Fight or Flight's boss: not-ported counters), and the saved counters already hold that count from the
             * first setup: the one a load makes again is not counted twice, so the loaded run's counters are the saved run's */
            static uint32_t unported[GC_MAX_UNPORTED], stubs[16], rc_unported[8];
            memcpy(unported, run->unported, sizeof unported);
            memcpy(stubs, run->stubs, sizeof stubs);
            memcpy(rc_unported, run->run_core_unported, sizeof rc_unported);
            gc_mystery_setup_screen(run);
            memcpy(run->unported, unported, sizeof unported);
            memcpy(run->stubs, stubs, sizeof stubs);
            memcpy(run->run_core_unported, rc_unported, sizeof rc_unported);
            in->me_loaded = false;
        } else {
            gc_mystery_setup_screen(run);
        }
        return false;
    }
    case RP_GAME_OVER: {
        if (!p->a && gc_breeder_game_over(run)) return true;   /* GameOverPhase: the encounter's onGameOver says the run goes on */
        gc_screen *s = &run->screen;
        memset(s, 0, sizeof *s);
        bool clear = p->a || (gc_is_classic_mode(run->run.mode) && run->wave > 200);
        if (run->terminal_result) clear = run->terminal_result == 2;
        if (gc_is_classic_mode(run->run.mode) && !gc_classic_finish(run,clear,NULL)) gc_stub(run,GC_STUB_REWARD_INPUT);
        if (run->run.mode == GAME_MODES_DAILY) gc_daily_finish(run, clear);
        s->kind = clear ? GC_SCREEN_CLEAR : GC_SCREEN_GAME_OVER;
        if (run->in_battle) gc_battle_end_cleanup(run);
        run->finished = true;
        return false;
    }
    case RP_CATCH:
        return gc_catch_start(run, p);
    case RP_ME_POST:
        if (p->a == GC_ME_CLOWNING_AROUND) return gc_clown_post_start(run, p);   /* the ability swap waits for its answer */
        gc_mystery_post(run, p);
        return true;
    case RP_DARBY:
        return gc_darby_stage_start(run, p);
    case RP_JOBIN:
        return gc_jobin_stage_start(run, p);
    case RP_TONIO:
        return gc_tonio_stage_start(run, p);
    case RP_FG_KO:
        gc_fg_lose(run);
        return true;
    default:
        (void)in;
        return true;
    }
}

bool gc_phase_choose(gc_run *run, gc_rphase *p, const gc_choice *c, const char **why, bool *ok)
{
    *ok = false;
    switch (p->type) {
    case RP_COMMAND:
        if(run->screen.kind==GC_SCREEN_TARGET){
            if(c->kind==GC_CH_CANCEL){
                run->bt.commands[p->a].command=-1;run->bt.pre_commands[p->a].command=-1;
                gc_battle_command_screen(run);*ok=true;return false;
            }
            if(c->kind!=GC_CH_TARGET||c->a<0||c->a>=4||!run->screen.target_ok[c->a]){
                *why="invalid move target";return false;
            }
            struct pr_turn_command *tc=&run->bt.commands[p->a];
            tc->targets[0]=c->a;tc->n_targets=1;*ok=true;return true;
        }
        if(c->kind==GC_CH_CANCEL && p->a==1 && gc_int(run)->undo_first){
            gc_internal *in=gc_int(run);
            memcpy(run->bt.commands,in->undo_commands,sizeof in->undo_commands);
            memcpy(run->bt.pre_commands,in->undo_pre_commands,sizeof in->undo_pre_commands);
            run->bt.rng=in->undo_rng;run->bt.battle_rng=in->undo_battle_rng;
            run->bt.rng_live=in->undo_rng_live;run->bt.battle_rng_live=in->undo_battle_rng_live;
            in->at_save_point=in->undo_save_point;in->undo_first=false;
            p->a=0;run->screen.slot=0;
            gc_rq_unshift(run,gc_rp(RP_COMMAND,1,0,0));
            gc_battle_command_screen(run);*ok=true;return false;
        }
        if (c->kind != GC_CH_FIGHT && c->kind != GC_CH_POKEMON && c->kind != GC_CH_BALL && c->kind != GC_CH_RUN) {
            *why = "not a command";
            return false;
        }
        if(p->a==0){
            gc_internal *in=gc_int(run);in->undo_first=false;
            in->undo_rng=run->bt.rng;in->undo_battle_rng=run->bt.battle_rng;
            in->undo_rng_live=run->bt.rng_live;in->undo_battle_rng_live=run->bt.battle_rng_live;
            in->undo_save_point=in->at_save_point;
            memcpy(in->undo_commands,run->bt.commands,sizeof in->undo_commands);
            memcpy(in->undo_pre_commands,run->bt.pre_commands,sizeof in->undo_pre_commands);
        }
        if (!gc_battle_player_command(run, c, why)) return false;
        if(p->a==0)gc_int(run)->undo_first=true;
        gc_int(run)->at_save_point=false;
        if(run->screen.kind==GC_SCREEN_TARGET){*ok=true;return false;}
        if(c->kind==GC_CH_BALL||c->kind==GC_CH_RUN)for(int i=0;i<2;i++)if(i!=p->a){
            run->bt.commands[i].skip=true;run->bt.pre_commands[i].skip=true;
        }
        *ok = true;
        return true;
    case RP_SWITCH: {
        if (c->kind != GC_CH_PICK) { *why = "pick a Pokemon"; return false; }
        const gc_screen *s = &run->screen;
        if (c->a == -1 ? !s->can_skip : (c->a < 0 || c->a >= run->n_party || !s->pick_ok[c->a])) {
            const bool barred = !s->revival_blessing && c->a >= 0 && c->a < run->n_party && run->party[c->a].b.hp > 0
                                && !run->party[c->a].b.on_field && !pr_challenge_allowed(&run->bt, &run->party[c->a].b);
            *why = s->revival_blessing ? "partyUiHandler:hasEnergy" : barred ? "partyUiHandler:cantBeUsed" : "partyUiHandler:noEnergy";
            return false;
        }
        *ok = true;
        if (p->a) {
            /* game-core's own prompt: straight onto the field, then the turn goes on as usual */
            int field=p->b;
            pr_pokemon *old = run->bt.field[field];
            if (old) old->on_field = false;
            gc_mon *m = &run->party[c->a];
            pr_reset_summon_data(&m->b);
            pr_reset_turn_data(&m->b);
            m->b.on_field = true;
            m->b.switch_out_status = false;
            run->bt.field[field] = &m->b;
            /* the party order: the new lead takes the old one's slot */
            int k_new = gc_battle_slot_of(run, c->a), k_old = field;
            int8_t t = run->party_order[k_old]; run->party_order[k_old] = run->party_order[k_new]; run->party_order[k_new] = t;
            for (int k = 0; k < run->n_party; k++) run->bt.party[0][k] = &run->party[run->party_order[k]].b;
            gc_event *ev = gc_ev_new(run, GC_EV_SUMMON);
            if (ev) {
                ev->a=0;ev->b=c->a;ev->c=field;
                ev->summon_hp=m->b.hp;ev->summon_max_hp=m->b.stats[STAT_HP];
                ev->summon_status=m->b.status;ev->summon_snapshot=true;
            }
            gc_ev_msg(run, "battle:playerGo", 1, gc_m_mon(run, "pokemonName", 0, c->a));
            return true;
        }
        after_stop(run, gc_battle_run(run, c->a));
        return true;
    }
    case RP_LEARN_MOVE: {
        if (c->kind != GC_CH_FORGET) { *why = "forget a move or not"; return false; }
        gc_mon *m = pm(run, p->a);
        if (c->a < -1 || c->a >= PR_N_MOVES(&m->b)) { *why = "no such move slot"; return false; }
        *ok = true;
        if (c->a == -1) {
            gc_ev_msg(run, "battle:learnMoveNotLearned", 2, gc_m_mon(run, "pokemonName", 0, p->a), pr_arg_move("moveName", p->b));
            return true;
        }
        gc_ev_msg(run, "battle:countdownPoof", 0);
        gc_ev_msg(run, "battle:learnMoveForgetSuccess", 2, gc_m_mon(run, "pokemonName", 0, p->a), pr_arg_move("moveName", m->b.moves[c->a]));
        gc_ev_msg(run, "battle:learnMoveAnd", 0);
        learned_tm(run,p);
        learn(run, p->a, p->b, c->a);
        return true;
    }
    case RP_EVOLUTION:
        if (c->kind == GC_CH_EVOLVE) { *ok = true; evolve(run, p); return true; }
        if (c->kind == GC_CH_CANCEL) {
            *ok = true;
            gc_ev_msg(run, "menu:stoppedEvolving", 1, gc_m_mon(run, "pokemonName", 0, p->a));
            if (c->a == 1) {
                pm(run, p->a)->pause_evolutions = true;
                gc_ev_msg(run, "menu:evolutionsPaused", 1, gc_m_mon(run, "pokemonName", 0, p->a));
            }
            return true;
        }
        *why = "evolve or cancel";
        return false;
    case RP_CHECK_SWITCH:
        if (c->kind != GC_CH_CONFIRM || (c->a != 0 && c->a != 1)) { *why = "answer yes or no"; return false; }
        *ok = true;
        /* yes: SwitchPhase(INITIAL_SWITCH) opens the party screen (a stop at PH_SWITCH), no: the encounter goes on */
        after_stop(run, gc_battle_answer_switch(run, c->a == 1));
        return true;
    case RP_CUSTOM_OFFER:
        if (c->kind != GC_CH_CONFIRM || (c->a != 0 && c->a != 1)) { *why = "answer yes or no"; return false; }
        *ok = true;
        gc_custom_answer(run, c->a == 1);
        return true;
    case RP_SELECT_MODIFIER:
        return select_modifier_choose(run, p, c, why, ok);
    case RP_SELECT_BIOME:
        if (c->kind != GC_CH_BIOME || c->a < 0 || c->a >= run->screen.n_biomes) { *why = "no such biome"; return false; }
        *ok = true;
        set_next_biome(run, run->screen.biomes[c->a]);
        return true;
    case RP_MYSTERY:
    case RP_SAFARI:   /* the Safari Zone's four actions wait on the phase that summoned the Pokemon */
        if (c->kind != GC_CH_MYSTERY) { *why = "choose a mystery encounter action"; return false; }
        {
            const bool more = gc_mystery_execute(run, c->a, c->b, c->c, why, ok);
            if (*ok) gc_int(run)->me_question = false;   /* an answer ends the encounter's save point */
            return more;
        }
    case RP_ME_BEFORE_REWARDS:
        return gc_superfan_tutor_choose(run, c, why, ok);
    case RP_ME_POST:
        return gc_clown_post_choose(run, p, c, why, ok);
    case RP_DARBY:
        return gc_darby_stage_choose(run, p, c, why, ok);
    case RP_JOBIN:
        return gc_jobin_stage_choose(run, p, c, why, ok);
    case RP_TONIO:
        return gc_tonio_stage_choose(run, p, c, why, ok);
    case RP_PC:
        return gc_fm_pc_choose(run, c, why, ok);
    case RP_CATCH:
        return gc_catch_choose(run, p, c, why, ok);
    default:
        *why = "nothing to answer";
        return false;
    }
}

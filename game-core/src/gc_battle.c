/* The battle as game-core drives it through battle-core, until battle-core publishes the battle API of
 * its own (the battle thread's "a battle the game can drive"): the field at the start of a battle, the
 * TurnInitPhase's bookkeeping, the player's CommandPhase, the turn itself and the switch prompts.
 *
 * Singles only. What this layer leaves out is counted in run->stubs or comes back from battle-core as
 * unported: fleeing (catching is src/gc_catch.c; its roll is battle-core's). The enemy's commands, the
 * command restrictions and trapping come from ai-core, and so does the trainer's pick of its next Pokemon
 * (next_summon_cb), which battle-core's own SwitchSummonPhase asks for. */
#include "internal.h"
#include "gc/up_achv.h"

static void sync_ability_indices(gc_run *run);
static void battle_event_chunk(const pr_event *events, int count, void *ctx);

static int next_summon_cb(pr_battle *bt, int trainer_slot, void *ctx);

void gc_wallet_to_battle(gc_run *run) { run->bt.money = run->money; }
void gc_wallet_from_battle(gc_run *run)
{
    const bool gained = run->bt.money > run->money;
    run->money = run->bt.money;
    if (gained) gc_up_achv_money(run->sys, run->money);   /* DamageMoneyRewardModifier.apply: addMoney -> validateAchvs(MoneyAchv) */
}

static void balls_to_battle(gc_run *run)
{
    run->bt.pokeball_counts_known=true;
    for(int i=0;i<8;i++)run->bt.pokeball_counts[i]=run->pokeballs[i];
    /* what a throw's critical capture chance reads: the species caught so far and the Catching Charm */
    int caught = 0;
    if (run->sys) for (int i = 1; i <= GC_MAX_SPECIES_ID; i++) caught += run->sys->dex[i].caught_attr != 0;
    run->bt.caught_species_count = caught;
    run->bt.catching_charm_stacks = (uint8_t)gc_item_stack(run, "CATCHING_CHARM");
}

static void balls_from_battle(gc_run *run)
{
    if(!run->bt.pokeball_counts_known)return;
    for(int i=0;i<8;i++) {
        double n=run->bt.pokeball_counts[i];
        /* A real throw spends one before Fetch can return it. Preserve the run's
         * byte inventory without silently truncating missing caller invariants. */
        if(n<0 || n>255 || n!=floor(n)) {
            pr_note_unported(&run->bt,PR_FEAT_TURN_MODIFIERS);continue;
        }
        run->pokeballs[i]=(uint8_t)n;
    }
}


static int index_of(const gc_mon *arr, int n, const pr_pokemon *p)
{
    for (int i = 0; i < n; i++) if (&arr[i].b == p) return i;
    return -1;
}
int gc_player_active_index(const gc_run *run) { return run->bt.field[0] ? index_of(run->party, run->n_party, run->bt.field[0]) : -1; }
int gc_enemy_active_index(const gc_run *run) { return run->bt.field[2] ? index_of(run->enemy, run->n_enemy, run->bt.field[2]) : -1; }
const gc_mon *gc_field_mon(const gc_run *run, int side)
{
    int i = side ? gc_enemy_active_index(run) : gc_player_active_index(run);
    return i < 0 ? NULL : side ? &run->enemy[i] : &run->party[i];
}

static void summon(gc_run *run, int side, int idx,int field)
{
    gc_mon *m = side ? &run->enemy[idx] : &run->party[idx];
    pr_reset_summon_data(&m->b);
    pr_reset_turn_data(&m->b);
    m->b.on_field = true;
    m->b.switch_out_status = false;
    run->bt.field[side*2+field] = &m->b;
    gc_event *ev = gc_ev_new(run, GC_EV_SUMMON);
    if (ev) {
        ev->a=side;ev->b=idx;ev->c=field;
        ev->summon_hp=m->b.hp;ev->summon_max_hp=m->b.stats[STAT_HP];
        ev->summon_status=m->b.status;ev->summon_snapshot=true;
    }
}

/* ---- the arena's weather and terrain at a new battle ---- */

/* Arena.setBiomeWeather's pick: the biome's weatherPool as weights by WeatherType, no sun at dusk or night, fog in
 * the forest then, NONE alone when every weight is 0; weightedPick = one randSeedInt(total) */
int gc_roll_biome_weather(gc_run *run)
{
    int w[10] = {0};
    for (int i = 0; i < gc_biome_field_count; i++)
        if (gc_biome_fields[i].biome == run->biome) for (int k = 0; k < 10; k++) w[k] = gc_biome_fields[i].weather[k];
    /* a timed event's weather for the biome (gc/events.h; upstream: weatherPool = timedEventManager.getWeather()?.[biomeId], the whole pool
     * replaced): the Town is {SNOW: 1} */
    if (run->biome == BIOME_ID_TOWN && gc_event_effects_now(run).town_snow) {
        memset(w, 0, sizeof w);
        w[WEATHER_TYPE_SNOW] = 1;
    }
    const int tod = pr_run_get_time_of_day(run->biome, run->wave, run->wave_cycle_offset);
    if (tod == TIME_OF_DAY_DUSK || tod == TIME_OF_DAY_NIGHT) {
        w[WEATHER_TYPE_SUNNY] = 0;
        if (run->biome == BIOME_ID_FOREST) w[WEATHER_TYPE_FOG] = 1;
    }
    int total = 0;
    for (int k = 0; k < 10; k++) total += w[k];
    if (!total) { w[WEATHER_TYPE_NONE] = 1; total = 1; }
    const int roll = pr_rng_seed_int(&run->run.rng, total, 0);
    int so_far = 0;
    for (int k = 0; k < 10; k++) {
        so_far += w[k];
        if (roll < so_far) return k;
    }
    return 0;
}

/* Arena.setBiomeTerrain's pick: the terrainPool by TerrainType, the same weightedPick */
int gc_roll_biome_terrain(gc_run *run)
{
    int w[5] = {0};
    for (int i = 0; i < gc_biome_field_count; i++)
        if (gc_biome_fields[i].biome == run->biome) for (int k = 0; k < 5; k++) w[k] = gc_biome_fields[i].terrain[k];
    int total = 0;
    for (int k = 0; k < 5; k++) total += w[k];
    if (!total) return 0;   /* upstream's failsafe picks the first entry, NONE (every biome has a NONE weight) */
    const int roll = pr_rng_seed_int(&run->run.rng, total, 0);
    int so_far = 0;
    for (int k = 0; k < 5; k++) {
        so_far += w[k];
        if (roll < so_far) return k;
    }
    return 0;
}

/* Arena.trySetWeather(weather) with no user (a permanent weather) on the arena the next battle keeps. Only what is
 * on the arena: the field is empty or about to be recalled, so there are no PostWeatherChange abilities to run, and
 * the start / clear / "continues" text goes straight out as game-core's own message */
static void arena_set_weather(gc_run *run, int weather)
{
    pr_battle *bt = &run->bt;
    if (bt->weather == weather) return;
    if (pr_weather_immutable(bt->weather) && !pr_weather_immutable(weather) && weather != WEATHER_TYPE_NONE) {
        gc_ev_msg(run, pr_weather_key(bt->weather, PR_WEATHER_CONTINUE), 0);
        return;
    }
    const int old = bt->weather;
    bt->weather = (uint8_t)weather;
    bt->weather_turns_left = bt->weather_max_duration = 0;
    gc_ev_msg(run, pr_weather_key(weather == WEATHER_TYPE_NONE ? old : weather,
                                  weather == WEATHER_TYPE_NONE ? PR_WEATHER_CLEAR : PR_WEATHER_START), 0);
}

static void arena_set_terrain(gc_run *run, int terrain)
{
    pr_battle *bt = &run->bt;
    if (bt->terrain == terrain) return;
    const int old = bt->terrain;
    bt->terrain = (uint8_t)terrain;
    bt->terrain_turns_left = bt->terrain_max_duration = 0;
    gc_ev_msg(run, terrain == TERRAIN_NONE ? pr_terrain_key(old, PR_TERRAIN_CLEAR) : pr_terrain_key(terrain, PR_TERRAIN_START), 0);
}

/* Arena.resetArenaEffects' weather and terrain: a timed one goes, a permanent one (the biome's, a primal weather)
 * stays across trainer battles, mystery encounters and the next biome */
void gc_arena_reset_effects(gc_run *run)
{
    pr_battle *bt = &run->bt;
    if (bt->weather != WEATHER_TYPE_NONE && bt->weather_turns_left != 0) arena_set_weather(run, WEATHER_TYPE_NONE);
    if (bt->terrain != TERRAIN_NONE && bt->terrain_turns_left != 0) arena_set_terrain(run, TERRAIN_NONE);
}

/* A team's weather for its fight (gc_custom_team.weather, Howler's fog): set with no turn limit after the arena's own weather, the arena's
 * weather kept to be put back at the next wave's arena (gc_arena_new_battle) */
void gc_arena_fight_weather(gc_run *run, int weather)
{
    gc_internal *in = gc_int(run);
    pr_battle *bt = &run->bt;
    if (weather <= WEATHER_TYPE_NONE || weather > WEATHER_TYPE_STRONG_WINDS) return;
    if (!in->fight_weather.pending) {
        in->fight_weather.pending = true;
        in->fight_weather.weather = bt->weather;
        in->fight_weather.turns_left = bt->weather_turns_left;
        in->fight_weather.max_duration = bt->weather_max_duration;
    }
    arena_set_weather(run, weather);
}

/* newBattle's resetArenaEffects when the arena is reset, then EncounterPhase's trySetWeatherIfNewBiome and
 * trySetTerrainIfNewBiome (the first wave, a new biome, every wave of a mode with random biomes), weather first.
 * They roll on the run's RNG before resetSeed(), so the rest of the wave's rolls are not moved by them */
void gc_arena_new_battle(gc_run *run, bool reset, bool roll)
{
    if (reset) gc_arena_reset_effects(run);
    /* a team's fight weather is over: the arena gets back the weather it had before it, whatever the fight left (a move's weather has just
     * been reset), before a new biome rolls its own */
    gc_internal *in = gc_int(run);
    if (in->fight_weather.pending) {
        in->fight_weather.pending = false;
        arena_set_weather(run, in->fight_weather.weather);
        if (run->bt.weather == in->fight_weather.weather) {
            run->bt.weather_turns_left = in->fight_weather.turns_left;
            run->bt.weather_max_duration = in->fight_weather.max_duration;
        }
    }
    if (roll) {
        arena_set_weather(run, gc_roll_biome_weather(run));
        arena_set_terrain(run, gc_roll_biome_terrain(run));
    }
}

/* newBattle's player cleanup runs before EncounterPhase constructs its enemies.
 * Keep the outgoing field's summon data until PostBattleInit and Return have run. */
void gc_battle_cleanup_players(gc_run *run)
{
    pr_battle *bt=&run->bt;
    bt->field[2]=bt->field[3]=NULL;
    bt->n_party[1]=0;
    bt->rng=run->run.rng;
    bt->rng_live=true;
    gc_items_to_battle(run);
    /* Source getPlayerField()/getField() derives slots from the current party.
     * A fusion can splice out the old lead and shift the surviving ally before
     * ReturnPhase runs; its snapshot must use that member, not a stale hole. */
    for(int k=0;k<(bt->double_battle?2:1)&&k<bt->n_party[0];k++)bt->field[k]=bt->party[0][k];
    pr_prepare_player_cleanup(bt,&run->eng,true);
    pr_run_player_cleanup(bt,&run->eng);
    sync_ability_indices(run);
    gc_battle_note_unported(run);
    gc_items_from_battle(run);
    gc_ev_battle(run);
    run->run.rng=bt->rng;
}

/* The scene for a new battle: battle-core's pr_battle built from the run. SummonPhase swaps a fainted
 * lead with the first Pokemon that can fight, as upstream reorders the party.
 *
 * Between two battles in the same biome (no trainer, no mystery encounter, not the final boss before),
 * upstream keeps the arena (weather, terrain, the arena tags) and leaves the player's lead on the field
 * with its summon data (stat stages, tags): doPostBattleCleanup only recalls and resets on
 * resetArenaState. reset_arena says which case this is. true when the player's lead was sent out. */
/* PR_DEV_ILLUSION: a wild Illusion user looks like arena.randomSpecies(wave, level), as the source's draft
 * has it, rolled on a copy of the run's RNG so that the rest of the run is the same with or without it */
static bool wild_illusion_species(pr_battle *bt, const pr_pokemon *p, void *ctx, uint16_t *species, uint8_t *form)
{
    (void)bt;
    const gc_run *run = ctx;
    static pr_run copy;
    copy = run->run;
    bool evo_boss;
    const int sp = pr_run_random_species(&copy, run->biome, run->wave, p->level, 0, -1, run->wave_cycle_offset, &evo_boss);
    if (sp <= 0 || sp == p->species) return false;
    *species = (uint16_t)sp;
    *form = 0;
    return true;
}

/* battle-core's pr_game_stat_fn: the hit or heal of a player's Pokemon that upstream's highestDamage / highestHeal read */
static void battle_game_stat(const pr_battle *bt, int stat, int32_t value, void *ctx)
{
    (void)bt;
    gc_run *run = ctx;
    if (stat == PR_GAME_STAT_DAMAGE) {
        gc_stats_damage(run->sys, value);
        gc_up_achv_damage(run->sys, value);   /* validateAchvs(DamageAchv, new NumberHolder(finalDmg)) */
    } else if (stat == PR_GAME_STAT_HEAL) {
        gc_stats_heal(run->sys, value);
        gc_up_achv_heal(run->sys, value);     /* validateAchvs(HealAchv, healAmount) */
    }
}

/* battle-core's pr_achievement_check_fn: TeraPhase.end and Pokemon.transferSummon onto a player's Pokemon (a form change to a Mega or Gigantamax form is the reward screen's:
 * gc_reward_change_form; battle-core's FormChangePhase is only reached for Keldeo, no item form change is triggered in a battle) */
static void battle_achievement_check(const pr_battle *bt, int check, void *ctx)
{
    (void)bt;
    gc_run *run = ctx;
    if (check == PR_ACHV_CHECK_TERASTALLIZE) gc_up_achv_unlock(run->sys, GC_UACHV_TERASTALLIZE);
    else if (check == PR_ACHV_CHECK_STELLAR_TERASTALLIZE) gc_up_achv_unlock(run->sys, GC_UACHV_STELLAR_TERASTALLIZE);
    else if (check == PR_ACHV_CHECK_TRANSFER_MAX_STAT_STAGE) gc_up_achv_unlock(run->sys, GC_UACHV_TRANSFER_MAX_STAT_STAGE);
}

static bool setup_field(gc_run *run, bool reset_arena, bool restoring)
{
    pr_battle *bt = &run->bt;
    /* Direct battle-setup callers (scripted encounters and host adapters) can
     * still own an outgoing player field. Recall it before rebuilding pointers. */
    if (reset_arena && !restoring) {
        bool outgoing=false;
        for (int i=0;i<bt->n_party[0];i++)
            if (bt->party[0][i]->on_field && !bt->party[0][i]->switch_out_status) outgoing=true;
        if (outgoing) gc_battle_cleanup_players(run);
    }
    /* what the arena keeps */
    const int lead = run->party_order[0];
    const bool keep_lead = !reset_arena && lead >= 0 && lead < run->n_party && run->party[lead].b.on_field
                           && run->party[lead].b.hp > 0;
    uint8_t weather = bt->weather, terrain = bt->terrain;
    int16_t wt = bt->weather_turns_left, wm = bt->weather_max_duration, tt = bt->terrain_turns_left,
            tm = bt->terrain_max_duration;
    static pr_arena_tag tags[PR_MAX_ARENA_TAGS];
    static pr_positional_tag pos[PR_MAX_POSITIONAL_TAGS];
    const uint8_t n_tags = bt->n_arena_tags, n_pos = bt->n_pos_tags;
    memcpy(tags, bt->arena_tags, sizeof tags);
    memcpy(pos, bt->pos_tags, sizeof pos);
    const int player_faints = bt->player_faints;
    const double player_teras_used = bt->player_teras_used;

    memset(bt, 0, sizeof *bt);
    bt->event_sink = battle_event_chunk; bt->event_sink_ctx = run;
    bt->game_stat = battle_game_stat; bt->game_stat_ctx = run;
    bt->achievement_check = battle_achievement_check; bt->achievement_check_ctx = run;
    bt->deviations = PR_DEV_ENEMY_ZERO_TO_HERO | PR_DEV_ILLUSION | PR_DEV_FUSION_ABILITIES | PR_DEV_SHELL_SIDE_ARM_CONTACT
                     | PR_DEV_TERA_MOVE_CATEGORY | PR_DEV_CONVERSION_2 | PR_DEV_ROLLOUT | PR_DEV_UPROAR | PR_DEV_DRAGON_DARTS
                     | PR_DEV_PURSUIT | PR_DEV_SKY_DROP;   /* lorenzo's departures from the pin */
    pr_text_deviations = bt->deviations;
    bt->player_teras_used_known = true;
    bt->player_teras_used = player_teras_used;
    bt->illusion_species = wild_illusion_species; bt->illusion_species_ctx = run;
    /* the weather and terrain: gc_arena_new_battle has already cleared or rolled them in the previous scene */
    bt->weather = weather; bt->terrain = terrain;
    bt->weather_turns_left = wt; bt->weather_max_duration = wm;
    bt->terrain_turns_left = tt; bt->terrain_max_duration = tm;
    if (!reset_arena) {
        memcpy(bt->arena_tags, tags, sizeof tags); bt->n_arena_tags = n_tags;
        memcpy(bt->pos_tags, pos, sizeof pos); bt->n_pos_tags = n_pos;
        bt->player_faints = player_faints;
    }
    gc_wallet_to_battle(run);
    balls_to_battle(run);
    bt->rng = run->run.rng;
    bt->rng_live = true;
    pr_seed_from_ascii(&bt->battle_seed, run->battle_seed);
    bt->battle_rng_live = false;
    bt->wave_seed = run->run.wave_seed;
    bt->turn = 1;
    bt->double_battle = run->double_battle;
    bt->trainer_partner = gc_trainer_is_double(run);
    bt->wave_index = run->wave;
    bt->game_mode = (int8_t)run->run.mode;
    gc_challenge_to_battle(run, bt);
    bt->battle_type = (uint8_t)run->battle_type;
    bt->me_no_flee = gc_int(run)->me_no_flee;
    bt->me_fight = run->me_battle;
    if (!restoring) {
        bt->n_me_start = gc_int(run)->n_me_start;
        for (int k = 0; k < bt->n_me_start; k++) {
            bt->me_start[k].source = gc_int(run)->me_start[k].source;
            bt->me_start[k].target = gc_int(run)->me_start[k].target;
            bt->me_start[k].move = gc_int(run)->me_start[k].move;
            bt->me_start[k].use_mode = gc_int(run)->me_start[k].use_mode;
        }
    }
    bt->biome = (int16_t)run->biome;
    bt->has_biome = true;
    bt->last_player_involved = bt->last_enemy_involved = -1;
    bt->ignoring_effect_source = -1;
    bt->last_used_pokeball = -1;
    bt->max_exp_level = (int)pr_run_get_max_exp_level(&run->run, run->wave, false);
    for (int k = 0; k < 4; k++) bt->commands[k].command = bt->pre_commands[k].command = -1;
    gc_items_to_battle(run);

    if (!keep_lead && !restoring) {
        /* A reset arena has already executed its callbacks and Return phases.
         * The fallback below handles a missing lead on an ordinary continuation. */
        for (int i = 0; !reset_arena && i < run->n_party; i++) {
            if (run->party[i].b.on_field) {
                gc_event *ev = gc_ev_new(run, GC_EV_RECALL);
                if (ev) { ev->a = 0; ev->b = i; ev->c=run->n_party>1&&run->party_order[1]==i?1:0; }
            }
            run->party[i].b.on_field = false;
            pr_reset_battle_data(&run->party[i].b);
            pr_reset_summon_data(&run->party[i].b);
            pr_reset_turn_data(&run->party[i].b);
        }
        int first = -1;
        for (int k = 0; k < run->n_party; k++) if (gc_mon_allowed(run, &run->party[run->party_order[k]])) { first = k; break; }
        if (first > 0) {
            int8_t t = run->party_order[0];
            run->party_order[0] = run->party_order[first];
            run->party_order[first] = t;
        }
    }
    for (int k = 0; k < run->n_party; k++) {
        gc_mon *m = &run->party[run->party_order[k]];
        m->b.is_player = true;
        if (!restoring) pr_reset_wave_data(&m->b);
        bt->party[0][k] = &m->b;
        m->b.fusion_shiny_seen = m->fusion_shiny;   /* isShiny(): the fusion half's shine counts for the summon sparkle */
        pr_update_passive(bt, &m->b);
    }
    bt->n_party[0] = (uint8_t)run->n_party;
    for (int i = 0; i < run->n_enemy; i++) {
        if (!restoring) run->enemy[i].b.on_field = false;
        run->enemy[i].b.is_player = false;
        run->enemy[i].b.trainer_slot = run->enemy[i].trainer_slot;
        bt->party[1][i] = &run->enemy[i].b;
        run->enemy[i].b.fusion_shiny_seen = run->enemy[i].fusion_shiny;
        pr_update_passive(bt, &run->enemy[i].b);
    }
    bt->n_party[1] = (uint8_t)run->n_enemy;
    if (restoring) {
        /* The legal save point is after summon effects. Rebuild pointers without
         * summoning again: otherwise Intimidate/hazards/item effects run twice. */
        for(int k=0;k<(bt->double_battle?2:1)&&k<bt->n_party[0];k++)
            bt->field[k]=bt->party[0][k];
        for(int k=0;k<(bt->double_battle?2:1)&&k<bt->n_party[1];k++)
            bt->field[2+k]=bt->party[1][k];
    } else if (run->battle_type != BATTLE_TYPE_TRAINER && run->n_enemy) {
        for(int k=0;k<(bt->double_battle?2:1)&&k<run->n_enemy;k++)summon(run,1,k,k);
    }
    if (keep_lead) {
        bt->field[0] = &run->party[lead].b;
        pr_reset_turn_data(&run->party[lead].b);
    }
    if(!restoring)for(int k=0;k<2&&k<run->n_party;k++)
        if(bt->party[0][k]->on_field&&bt->party[0][k]->hp>0)bt->field[k]=bt->party[0][k];
    /* CheckSwitchPhase asks "Will you switch?" only in the SWITCH battle style (run->ask_switch) */
    bt->battle_style_set = !run->ask_switch;
    bt->next_summon_index = next_summon_cb;
    bt->next_summon_ctx = run;
    memset(run->last_faint, 0, sizeof run->last_faint);
    gc_custom_install_observer(run);   /* final-blow provenance and optional custom callbacks */
    bt->trainer_names[0] = run->trainer_names[GC_TNAME_TRAINER];
    bt->trainer_names[1] = run->trainer_names[GC_TNAME_PARTNER];
    if (!restoring) {
        pr_start_battle(bt, &run->eng);
        /* Return keeps its old pointer for phase snapshots. Outside the start
         * phases a single battle has no second slot, even if that mon is later
         * switched into the lead position. */
        if(!bt->double_battle)bt->field[1]=bt->field[3]=NULL;
        sync_ability_indices(run);
        gc_battle_note_unported(run);
        gc_items_from_battle(run);
        gc_ev_battle(run);
    }
    gc_sync_party_order(run);
    run->run.rng = bt->rng;
    return !keep_lead && run->n_party && gc_mon_allowed(run, &run->party[run->party_order[0]]);
}

bool gc_battle_setup_field(gc_run *run, bool reset_arena)
{
    return setup_field(run, reset_arena, false);
}

void gc_battle_restore_field(gc_run *run)
{
    setup_field(run, false, true);
}

/* battle-core's party list is upstream's party order: switching swaps its entries */
void gc_sync_party_order(gc_run *run)
{
    const pr_battle *bt = &run->bt;
    if (bt->n_party[0] != run->n_party) return;
    for (int k = 0; k < run->n_party; k++) {
        int i = index_of(run->party, run->n_party, bt->party[0][k]);
        if (i >= 0) run->party_order[k] = (int8_t)i;
    }
}

int gc_battle_slot_of(const gc_run *run, int party_index)
{
    for (int k = 0; k < run->n_party; k++) if (run->party_order[k] == party_index) return k;
    return -1;
}

/* TurnInitPhase: each active Pokemon's turn data is reset, and the player's join the participants */
void gc_battle_turn_init(gc_run *run)
{
    gc_int(run)->undo_first=false;
    pr_battle *bt = &run->bt;
    for (int k = 0; k < 4; k++) {
        bt->commands[k].command = bt->pre_commands[k].command = -1;
        bt->commands[k].skip = bt->pre_commands[k].skip = false;
    }
    for (int s = 0; s < 4; s++) {
        pr_pokemon *p = bt->field[s];
        if (!p || !p->on_field || !pr_allowed_in_battle(bt, p)) continue;   /* isActive() */
        if (s < 2) {
            bool have = false;
            for (int i = 0; i < bt->n_participants; i++) have |= bt->participants[i] == p->id;
            if (!have && bt->n_participants < PR_MAX_PARTY) {
                /* kept sorted, as the producer lists the Set */
                int i = bt->n_participants++;
                while (i > 0 && bt->participants[i - 1] > p->id) { bt->participants[i] = bt->participants[i - 1]; i--; }
                bt->participants[i] = p->id;
            }
        }
        pr_reset_turn_data(p);
    }
}

/* isTrapped(): the trapping tags, Fairy Lock, and the foe's Shadow Tag, Arena Trap or Magnet Pull */
static bool trapped(gc_run *run, pr_pokemon *p)
{
    return pr_ai_is_trapped(&run->bt, &gc_int(run)->ai, p);
}

/* PokemonMove.isUsable(pokemon, false, true) as the fight menu checks it: gc_move_usable's checks (with
 * upstream's text for no PP), then the challenge's (Hardcore, and Classic's No Reviving with it, take Revival Blessing out), then the restricting tags (Disable, Taunt, Torment, Encore, Throat Chop,
 * Heal Block, Gorilla Tactics) and the moves' own restrictions (Gravity, Belch, Stuff Cheeks, Gigaton
 * Hammer). Until battle-core's pr_move_usable gives each one's own text, a restricted move answers
 * with upstream's generic battle:moveCannotBeSelected. */
static bool player_move_usable(gc_run *run, const pr_pokemon *p, int slot, const char **why)
{
    if (!gc_move_usable(p, slot, why)) return false;
    if (!pr_challenge_move_allowed(&run->bt, PR_MOVES(p)[slot])) {
        if (why) *why = "battle:moveCannotUseChallenge";
        return false;
    }
    if (!pr_ai_move_usable(&run->bt, p, slot, false, true)) {
        if (why) *why = "battle:moveCannotBeSelected";
        return false;
    }
    return true;
}

static int allowed_bench(const gc_run *run)
{
    int n = 0;
    for (int i = 0; i < run->n_party; i++)
        if (gc_mon_allowed(run, &run->party[i]) && !run->party[i].b.on_field) n++;
    return n;
}

static bool has_any_pokeball(const gc_run *run)
{
    for (int i = 0; i < 8; i++) if (run->pokeballs[i] > 0) return true;
    return false;
}

/* canTerastallize(pokemon): hasAvailableTeras (arena.playerTerasUsed < MAX_TERAS_PER_ARENA) && canSpeciesTera */
#define GC_MAX_TERAS_PER_ARENA 1
bool gc_can_terastallize(const gc_run *run, const pr_pokemon *p)
{
    return run->bt.player_teras_used < GC_MAX_TERAS_PER_ARENA && gc_can_species_tera(run, p);
}

/* CommandUiHandler.canTera(): the field Pokemon is the player's, canTerastallize, and the Tera already chosen for slot 0 this turn counts
 * against the arena's limit when the command is for slot 1 (the pre-turn command is kept per slot, set by CommandPhase.handleFightCommand) */
bool gc_can_tera_command(const gc_run *run, int field)
{
    const pr_pokemon *p = field >= 0 && field < 2 ? run->bt.field[field] : NULL;
    if (!p || !p->is_player || !gc_can_terastallize(run, p)) return false;
    const int planned = run->bt.pre_commands[0].command == COMMAND_TERA && field > 0;
    return run->bt.player_teras_used + planned < GC_MAX_TERAS_PER_ARENA;
}

/* A rematch's enemy (gc/custom.h foe_locked) cannot be run from or forced out: the flag a mystery encounter's no-flee fight sets, which pr_can_run
 * ("An unseen force prevents escape"), a forced switch and the enemy's own flight read. Set at every command, not only at the battle's start:
 * a battle loaded from a save is built before the app has its rematch state back. It is never cleared here, a new battle sets it from the encounter. */
static void sync_foe_lock(gc_run *run)
{
    if (gc_custom_foe_locked(run)) run->bt.me_no_flee = true;
}

/* The app's rematch state came after the battle was loaded (gc_run_set_custom): the command screen the load built was made without the lock, so it
 * offers Run; the lock takes it away. Nothing else on the screen depends on it. */
void gc_battle_custom_refresh(gc_run *run)
{
    if (!gc_custom_foe_locked(run)) return;
    sync_foe_lock(run);
    if (run->screen.kind == GC_SCREEN_COMMAND) run->screen.can_run = false;
}

void gc_battle_command_screen(gc_run *run)
{
    sync_foe_lock(run);
    gc_screen *s = &run->screen;
    int field=s->slot==1?1:0;
    memset(s, 0, sizeof *s);
    s->kind = GC_SCREEN_COMMAND;
    s->slot = field;
    s->can_undo=field==1 && gc_int(run)->undo_first;
    pr_pokemon *p = run->bt.field[field];
    bool any = false;
    for (int i = 0; i < 4; i++) {
        s->move_ok[i] = p && player_move_usable(run, p, i, &s->move_why[i]);
        any |= s->move_ok[i];
    }
    s->struggle = p && !any;
    s->can_switch = p && allowed_bench(run) > 0 && !trapped(run, p);
    s->can_ball = run->battle_type == BATTLE_TYPE_WILD && has_any_pokeball(run);
    s->can_run = p && pr_can_run(&run->bt, p, NULL);
    s->can_tera = p && gc_can_tera_command(run, field);
    s->tera_type = s->can_tera ? (int8_t)pr_get_tera_type(p) : (int8_t)POKEMON_TYPE_UNKNOWN;
    if (gc_fg_active(run)) {
        /* withSkipToFightInput and withFleeAllowed(false): the FIGHT menu straight away, nothing else to choose */
        s->fight_only = true;
        s->can_switch = s->can_ball = s->can_run = s->can_tera = false;
    }
}

/* CommandPhase.handleFightCommand / handleSwitchCommand for field slot 0 */
bool gc_battle_player_command(gc_run *run, const gc_choice *c, const char **why)
{
    sync_foe_lock(run);
    pr_battle *bt = &run->bt;
    int field=run->screen.slot==1?1:0;
    pr_pokemon *p = bt->field[field];
    struct pr_turn_command *tc = &bt->commands[field], *pc = &bt->pre_commands[field];
    if (!p) { *why = "no Pokemon on the field"; return false; }
    if (c->kind != GC_CH_FIGHT && gc_fg_active(run)) { *why = "not a command"; return false; }
    if (c->kind == GC_CH_FIGHT) {
        int slot = c->a;
        const char *reason = "";
        bool can = player_move_usable(run, p, slot, &reason);
        bool struggle = false;
        if (!can) {
            bool any = false;
            for (int i = 0; i < 4; i++) any |= player_move_usable(run, p, i, NULL);
            struggle = slot >= 0 && !any;
            if (!struggle) { *why = reason; return false; }
        }
        /* c = 1: the Terastallize command (Command.TERA): the same fight command with a TERA pre-turn command. The menu only offers it
         * through canTera(); a caller that sends it anyway is refused here rather than Terastallizing a Pokemon upstream would not let */
        const bool tera = c->c == 1;
        if (tera && !gc_can_tera_command(run, field)) { *why = "Terastallization is not available."; return false; }
        int move = struggle ? MOVE_ID_STRUGGLE : PR_MOVES(p)[slot];
        memset(tc, 0, sizeof *tc);
        tc->command = COMMAND_FIGHT;
        tc->cursor = (int8_t)slot;
        tc->move = (uint16_t)move;
        tc->use_mode = MOVE_USE_MODE_NORMAL;
        int8_t tg[4];
        bool multiple = false;
        int n = pr_get_move_targets(bt, p, move, -1, tg, &multiple);
        if (n > 4) n = 4;
        bool select_target=!multiple&&n>1&&c->b<0;
        if(!multiple&&n>0&&c->b>=0) {
            bool found=false;for(int i=0;i<n;i++)if(tg[i]==c->b)found=true;
            if(!found){*why="invalid move target";return false;}
            tg[0]=c->b;n=1;
        }
        tc->n_targets = (uint8_t)n;
        memcpy(tc->targets, tg, (size_t)n);
        memset(pc, 0, sizeof *pc);
        pc->command = tera ? COMMAND_TERA : COMMAND_FIGHT;
        pc->targets[0] = field;
        pc->n_targets = 1;
        pc->skip = !tera;   /* skip: command === Command.FIGHT */
        pc->cursor = PR_CURSOR_UNDEFINED;
        if(select_target){
            gc_screen *screen=&run->screen;memset(screen,0,sizeof *screen);
            screen->kind=GC_SCREEN_TARGET;screen->slot=field;
            for(int i=0;i<n;i++)if(tg[i]>=0&&tg[i]<4)screen->target_ok[tg[i]]=true;
        }
        return true;
    }
    if (c->kind == GC_CH_POKEMON) {
        int k = c->a;
        if (k < 0 || k >= run->n_party || run->party[k].b.on_field || !gc_mon_allowed(run, &run->party[k])) {
            /* the party screen's filter, then FilterChallengeLegal for SEND_OUT: partyUiHandler:cantBeUsed */
            const bool barred = k >= 0 && k < run->n_party && !run->party[k].b.on_field && run->party[k].b.hp > 0;
            *why = barred ? "partyUiHandler:cantBeUsed" : "partyUiHandler:noEnergy";
            return false;
        }
        pr_msg refusal={0};
        if (!pr_can_switch(bt,p,false,&refusal)) {
            gc_int(run)->refusal_message=refusal;
            *why=refusal.key?refusal.key:"battle:noEscapeForce";
            return false;
        }
        for(int i=0;i<2;i++)if(i!=field&&bt->commands[i].command==COMMAND_POKEMON&&bt->commands[i].cursor==gc_battle_slot_of(run,k)){
            *why="that Pokemon is already selected";return false;}
        memset(tc, 0, sizeof *tc);
        tc->command = COMMAND_POKEMON;
        tc->cursor = (int8_t)gc_battle_slot_of(run, k);
        tc->baton = false;
        tc->no_move = true;
        return true;
    }
    if (c->kind == GC_CH_BALL) {
        int ball = c->a;
        if (ball < 0 || ball >= 8 || run->pokeballs[ball] == 0) { *why = "no ball of that type"; return false; }
        /* CommandPhase.checkCanUseBall + handleBallCommand: the command takes the five types up to the Master Ball */
        const char *refused = gc_catch_ball_refusal(run, ball);
        if (refused) { *why = refused; return false; }
        if (ball >= 5) { *why = "that ball can't be thrown"; return false; }
        /* AttemptCapturePhase spends the ball when it starts; it always does once the command is given. The
         * battle's lastUsedPokeball is set only by a throw that fails (battle-core's phase), and the type a catch
         * is made with is this one */
        run->pokeballs[ball]--;
        gc_int(run)->thrown_ball = (uint8_t)ball;
        bt->catch_not_added = !gc_challenge_add_to_party_ok(run);   /* AttemptCapturePhase's text: Limited Catch's verdict, as gc_catch_start takes it */
        memset(tc, 0, sizeof *tc);
        tc->command = COMMAND_BALL;
        tc->cursor = (int8_t)ball;
        tc->n_targets = 1;
        tc->targets[0] = bt->field[2]&&bt->field[2]->hp>0&&bt->field[2]->on_field&&!bt->field[2]->switch_out_status?2:3;
        memset(pc, 0, sizeof *pc);
        pc->command = COMMAND_BALL;
        pc->targets[0] = field;
        pc->n_targets = 1;
        pc->skip = true;
        pc->cursor = PR_CURSOR_UNDEFINED;
        return true;
    }
    if (c->kind == GC_CH_RUN) {
        pr_msg run_why = {0};
        if (!p || !pr_can_run(bt, p, &run_why)) {
            gc_int(run)->refusal_message=run_why;
            *why = run_why.key ? run_why.key : "battle:noEscapeForce";
            return false;
        }
        memset(tc, 0, sizeof *tc);
        tc->command = COMMAND_RUN;
        tc->cursor = PR_CURSOR_UNDEFINED;
        memset(pc, 0, sizeof *pc);
        pc->command = COMMAND_RUN;
        pc->targets[0] = field;
        pc->n_targets = 1;
        pc->skip = true;
        pc->cursor = PR_CURSOR_UNDEFINED;
        return true;
    }
    *why = "not a command";
    return false;
}

/* A move locked in by the last turn (a charging move's second turn, Outrage, a recharge turn): upstream's
 * CommandPhase.tryExecuteQueuedMove skips the screen */
bool gc_battle_queued_command(gc_run *run)
{
    pr_battle *bt = &run->bt;
    int field=run->screen.slot==1?1:0;
    pr_pokemon *p = bt->field[field];
    if (!p || !p->n_move_queue) return false;
    const pr_turn_move *q = &p->move_queue[0];
    struct pr_turn_command *tc = &bt->commands[field], *pc = &bt->pre_commands[field];
    memset(tc, 0, sizeof *tc);
    tc->command = COMMAND_FIGHT;
    tc->move = q->move;
    tc->use_mode = q->use_mode;
    tc->n_targets = q->n_targets;
    memcpy(tc->targets, q->targets, sizeof tc->targets);
    int slot = -1;
    for (int i = 0; i < PR_N_MOVES(p); i++) if (PR_MOVES(p)[i] == q->move) { slot = i; break; }
    tc->cursor = (int8_t)(q->move == 0 ? -1 : slot);
    memset(pc, 0, sizeof *pc);
    pc->command = COMMAND_FIGHT;
    pc->targets[0] = field;
    pc->n_targets = 1;
    pc->skip = true;
    pc->cursor = PR_CURSOR_UNDEFINED;
    return true;
}

void gc_battle_note_unported(gc_run *run)
{
    pr_battle *bt = &run->bt;
    for (int i = 0; i < bt->n_unported; i++) if (bt->unported[i] < GC_MAX_UNPORTED) run->unported[bt->unported[i]]++;
    for (int i = 0; i < bt->n_deferred; i++) if (bt->deferred[i] < GC_MAX_UNPORTED) run->unported[bt->deferred[i]]++;
    bt->n_unported = bt->n_deferred = 0;
}

/* ---- the enemy AI (ai-core) ---- */

/* A new battle: currentBattle.enemySwitchCounter = 0, and every Pokemon's waveData is new
 * (resetWaveData at each encounter), so no ability is revealed yet */
void gc_ai_reset(gc_run *run)
{
    gc_internal *in = gc_int(run);
    memset(&in->ai, 0, sizeof in->ai);
    memset(&in->ai_trainer, 0, sizeof in->ai_trainer);
    in->ai.seed = run->run.seed;
}

/* The enemy's AI entries once its party is made: initialTeamIndex is the place in the party when it
 * was generated (run->enemy[] never moves). The AI type follows isBoss / hasTrainer (the default). */
void gc_ai_enemy_party(gc_run *run)
{
    gc_internal *in = gc_int(run);
    /* upstream 1.12.3.0 constructs a partyMemberFunc's member before the others, so enemyParty.length at that moment (not the slot) is its initialTeamIndex */
    int8_t first[PR_MAX_PARTY_TEMPLATE];
    for (int i = 0; i < PR_MAX_PARTY_TEMPLATE; i++) first[i] = (int8_t)i;
    if (run->battle_type == BATTLE_TYPE_TRAINER && run->n_enemy <= PR_MAX_PARTY_TEMPLATE)
        pr_run_trainer_initial_indices(run->trainer_type, run->double_battle, run->n_enemy, run->n_enemy, first);
    for (int i = 0; i < run->n_enemy; i++) {
        pr_ai_mon *m = pr_ai_mon_of(&in->ai, &run->enemy[i].b);
        if (m) { m->initial_team_index = first[i < PR_MAX_PARTY_TEMPLATE ? i : 0]; m->trainer_slot = run->enemy[i].trainer_slot; }
    }
}

/* TrainerConfig.setRandomTeraModifiers' genAIFunc (the gym leaders' from wave 100, the Elite Four's always): one party member
 * Terastallizes at its first move. The slot is teraSlot wrapped to the party size when it is not a Shedinja that cannot (Shedinja
 * only with no specialty type or Bug), otherwise randSeedItem over the eligible members; the pick gets the specialty type as its Tera
 * type. Upstream pushes the pick into the shared config's list, so it also stays on for that trainer's later battles in the same
 * session; here it belongs to the battle's party (saved with the member) and a new battle starts clean. */
void gc_trainer_gen_ai(gc_run *run)
{
    for (int i = 0; i < run->n_enemy; i++) run->enemy[i].tera_instant = false;
    const gc_trainer_config *tc = gc_trainer_config_of(run->trainer_type);
    const int n = run->n_enemy;
    if (!tc || !tc->tera_random || run->wave < tc->tera_min_wave || n < 1 || n > 6) return;
    const bool shedinja_ok = tc->tera_type < 0 || tc->tera_type == POKEMON_TYPE_BUG;
    int idx[6], ni = 0;
    for (int i = 0; i < n; i++)
        if (shedinja_ok || run->enemy[i].b.species != SPECIES_ID_SHEDINJA) idx[ni++] = i;
    if (!ni) return;   /* upstream would index the party with undefined */
    const int slot = tc->tera_slot[n];
    bool fixed = false;
    for (int k = 0; k < ni; k++) fixed |= slot >= 0 && idx[k] == slot;
    const int pick = fixed ? slot : idx[ni == 1 ? 0 : pr_rng_integer_in_range(&run->run.rng, 0, ni - 1)];
    if (tc->tera_type >= 0) run->enemy[pick].b.tera_type = tc->tera_type;
    run->enemy[pick].tera_instant = true;
}

/* config.trainerAI.instantTeras: the slots setInstantTera listed when the config was made, then the one genAI picked */
int gc_trainer_instant_teras(const gc_run *run, int8_t *out, int cap)
{
    const gc_trainer_config *tc = run->battle_type == BATTLE_TYPE_TRAINER ? gc_trainer_config_of(run->trainer_type) : NULL;
    int n = 0;
    if (!tc) return 0;
    for (int i = 0; i < 8 && n < cap; i++) if ((tc->tera_static | gc_int((gc_run *)run)->me_tera_static) & (1u << i)) out[n++] = (int8_t)i;
    for (int i = 0; i < run->n_enemy && n < cap; i++) if (run->enemy[i].tera_instant) out[n++] = (int8_t)i;
    return n;
}

/* currentBattle.trainer for the AI's calls (NULL in a wild battle); ai.trainer goes back to NULL after
 * each call. isBoss is the trainer config's (gym leaders, the Elite Four, champions, the later rivals: they switch at 2x the
 * matchup, not 3x); teraMode is INSTANT_TERA when the config or genAI listed a slot (instantTeras is empty otherwise).
 * Trainer pairs retain separate reserve ownership. */
static void ai_trainer_on(gc_run *run)
{
    gc_internal *in = gc_int(run);
    const gc_trainer_config *tc = run->battle_type == BATTLE_TYPE_TRAINER ? gc_trainer_config_of(run->trainer_type) : NULL;
    in->ai_trainer.is_boss = tc && tc->is_boss;
    in->ai_trainer.is_double = gc_trainer_is_double(run);
    run->bt.trainer_partner = in->ai_trainer.is_double;
    in->ai_trainer.n_instant_teras = (uint8_t)gc_trainer_instant_teras(run, in->ai_trainer.instant_teras, 6);
    in->ai_trainer.tera_mode = in->ai_trainer.n_instant_teras ? PR_TERA_AI_INSTANT_TERA : PR_TERA_AI_NO_TERA;
    in->ai.trainer = run->battle_type == BATTLE_TYPE_TRAINER ? &in->ai_trainer : NULL;
}

/* EnemyCommandPhase for the enemy in field slot 2 */
void gc_port_enemy_command(gc_run *run, int enemy_slot)
{
    gc_internal *in = gc_int(run);
    pr_battle *bt = &run->bt;
    pr_pokemon *p = bt->field[enemy_slot];
    if (!p || !p->on_field || p->hp <= 0) return;
    ai_trainer_on(run);
    /* Some move conditions the scores call read the phase queue (Protect fails unless a MovePhase is
     * queued) or add to it, as upstream's queue stands at command time: empty, with the turn about to
     * start. The engine is set up the way pr_run_turn starts it (the last turn's leftovers, such as the
     * tail a victory stop cut off, must not show) */
    memset(&run->eng, 0, sizeof run->eng);
    run->eng.n_levels = 1;
    run->eng.current = -1;
    for (int i = 0; i < 4; i++) run->eng.command_targets[i] = -1;
    bt->engine = &run->eng;
    pr_ai_enemy_command(bt, &in->ai, enemy_slot - BATTLER_INDEX_ENEMY);
    bt->engine = NULL;
    in->ai.trainer = NULL;
    /* a COMMAND_POKEMON the AI picked (a trainer's switch-out) is left in bt->commands: TurnStartPhase queues
     * the enemy's SwitchSummonPhase for it */
}

/* Trainer.getNextSummonIndex(trainerSlot), asked by battle-core's SwitchSummonPhase when its slot is -1
 * (the Pokemon FaintPhase sends for a trainer whose Pokemon fainted): ai-core's pick, the best matchup
 * against the player's field with a tie settled by a roll on the session seed and bt->turn. */
static int next_summon_cb(pr_battle *bt, int trainer_slot, void *ctx)
{
    gc_run *run = ctx;
    gc_internal *in = gc_int(run);
    ai_trainer_on(run);
    const int k = pr_ai_next_summon_index(bt, &in->ai, trainer_slot);
    in->ai.trainer = NULL;
    return k;
}

/* The one Pokemon of a side with this species and form, NULL when none or several have them */
static pr_pokemon *unique_mon(pr_battle *bt, int side, const pr_event_field *f)
{
    pr_pokemon *found = NULL;
    for (int k = 0; k < bt->n_party[side]; k++) {
        pr_pokemon *q = bt->party[side][k];
        if (!q || q->species != f->species || q->form != f->form) continue;
        if (found) return NULL;
        found = q;
    }
    return found;
}

static void reveal(gc_run *run, int side, const pr_event_field *f)
{
    if (!f->species) return;
    pr_pokemon *q = unique_mon(&run->bt, side, f);
    pr_ai_mon *m = q ? pr_ai_mon_of(&gc_int(run)->ai, q) : NULL;
    if (m) m->ability_revealed = true;
}

/* waveData.abilityRevealed from the turn's events: ShowAbilityPhase reveals the Pokemon whose bar it
 * shows, Frisk reveals its opponents, Trace the one it copies (in singles, the one opponent). battle-core
 * doesn't keep the flag, and its events say where a Pokemon stands, not which one it is: it is matched
 * by species and form, and left unrevealed (as upstream's default) when two of a side share them. */
static void note_revealed_chunk(gc_run *run, const pr_event *ev, int count)
{
    for (int i = 0; i < count; i++) {
        if (ev[i].type != PR_EV_ABILITY_SHOW || ev[i].battler < 0 || ev[i].battler > 3) continue;
        const int side = ev[i].battler / 2;
        reveal(run, side, &ev[i].field[ev[i].battler]);
        if (ev[i].id == ABILITY_ID_FRISK || ev[i].id == ABILITY_ID_TRACE)
            for (int b = (1 - side) * 2; b < (1 - side) * 2 + 2; b++) reveal(run, 1 - side, &ev[i].field[b]);
    }
}

static void note_revealed(gc_run *run)
{
    int first = run->eng.n_events_acknowledged;
    note_revealed_chunk(run, run->eng.events + first, run->eng.n_events - first);
}

static void battle_event_chunk(const pr_event *events, int count, void *ctx)
{
    gc_run *run = ctx;
    note_revealed_chunk(run, events, count);
    gc_ev_battle_chunk(run, events, count);
}

/* changeForm can clamp the battle actor's permanent abilityIndex. Keep the
 * game-core bridge used by evolution, reward adapters and saves in step. */
static void sync_ability_indices(gc_run *run)
{
    for (int side=0;side<2;side++) {
        gc_mon *mons=side ? run->enemy : run->party;
        int n=side ? run->n_enemy : run->n_party;
        for (int i=0;i<n;i++)
            if (mons[i].b.ability_lookup_known)
                mons[i].ability_index=(uint8_t)mons[i].b.ability_index;
    }
}

/* What the run keeps from a battle-core call (the turn, a switch pick, the rest of a turn, the start's answer) */
static int engine_returned(gc_run *run)
{
    gc_wallet_from_battle(run);
    balls_from_battle(run);
    sync_ability_indices(run);
    gc_battle_note_unported(run);
    note_revealed(run);
    gc_items_from_battle(run);
    gc_ev_battle(run);
    gc_sync_party_order(run);
    run->run.rng = run->bt.rng;
    return run->eng.stop;
}

int gc_battle_run(gc_run *run, int pick)
{
    pr_battle *bt = &run->bt;
    gc_wallet_to_battle(run);
    balls_to_battle(run);
    /* a timed event's shiny catch rate (gc/events.h), asked as the turn is played: the capture phase reads it from the battle */
    bt->event_shiny_catch_mult = gc_event_effects_now(run).shiny_catch_mult;
    if (pick < -1) {
        gc_int(run)->at_save_point = false;
        gc_event *ev = gc_ev_new(run, GC_EV_TURN);
        if (ev) ev->a = bt->turn;
        pr_run_turn(bt, &run->eng);
    } else {
        pr_resume_party_pick(bt, &run->eng, pick >= 0 ? gc_battle_slot_of(run, pick) : -1);
    }
    return engine_returned(run);
}

/* handleMysteryEncounterBattleStartEffects: the MovePhases and the cleanup, run to the next stop (not a turn: the turn counter stays) */
int gc_battle_start_effects(gc_run *run)
{
    gc_wallet_to_battle(run);
    balls_to_battle(run);
    gc_int(run)->at_save_point = false;
    gc_int(run)->n_me_start = 0;
    pr_run_start_of_battle_effects(&run->bt, &run->eng);
    return engine_returned(run);
}

/* TurnInitPhase.start's challenge step (pr_run_turn_init_challenge): -1 when every player Pokemon on the field is allowed, else the stop */
int gc_battle_turn_init_challenge(gc_run *run)
{
    if (run->run.mode != GAME_MODES_CHALLENGE) return -1;
    gc_wallet_to_battle(run);
    balls_to_battle(run);
    if (!pr_run_turn_init_challenge(&run->bt, &run->eng)) return -1;
    gc_int(run)->at_save_point = false;
    return engine_returned(run);
}

int gc_battle_continue(gc_run *run)
{
    gc_wallet_to_battle(run);
    balls_to_battle(run);
    gc_int(run)->at_save_point = false;
    pr_continue(&run->bt, &run->eng);
    return engine_returned(run);
}

/* the engine stopped at a TurnInitPhase with the turn's phases still queued (see pr_has_pending_phases) */
bool gc_battle_has_pending(const gc_run *run)
{
    return pr_has_pending_phases(&run->eng);
}

int gc_battle_continue_pending(gc_run *run)
{
    gc_wallet_to_battle(run);
    balls_to_battle(run);
    gc_int(run)->at_save_point = false;
    pr_continue_pending(&run->bt, &run->eng);
    return engine_returned(run);
}

int gc_battle_answer_switch(gc_run *run, bool yes)
{
    gc_wallet_to_battle(run);
    balls_to_battle(run);
    pr_answer_check_switch(&run->bt, &run->eng, yes);
    return engine_returned(run);
}

/* A player's SwitchSummonPhase queued and not run yet: a pick made earlier in the same stretch of phases. Its member is as good as on the
 * field. The dynamic queue runs another side's switch-in (the trainer's next Pokemon) and the next SwitchPhase before it, and a double
 * faint with one reserve left would ask for the same Pokemon twice: the second summon then took the fainted Pokemon that the first had
 * swapped into the reserve's slot. */
static bool switch_pending_for(const gc_run *run, const pr_pokemon *p)
{
    for (int i = 0; i < PR_MAX_PHASES; i++) {
        if (!run->eng.used[i]) continue;
        const pr_phase *ph = &run->eng.pool[i];
        if (ph->type != PH_SWITCH_SUMMON || !ph->sw_player) continue;
        if (ph->sw_slot >= 0 && ph->sw_slot < run->bt.n_party[0] && run->bt.party[0][ph->sw_slot] == p) return true;
    }
    return false;
}

void gc_battle_switch_screen(gc_run *run)
{
    gc_screen *s = &run->screen;
    memset(s, 0, sizeof *s);
    s->kind = GC_SCREEN_SWITCH;
    if(run->eng.stop==PH_REVIVAL_BLESSING) {
        s->revival_blessing=true;int battler=pr_battler_index(&run->bt,run->eng.stop_phase.pokemon);s->slot=battler<0?-1:battler%2;
        for(int i=0;i<run->n_party;i++)s->pick_ok[i]=run->party[i].b.hp<=0;
        s->can_skip=false;return;
    }
    s->slot = run->eng.stop_phase.sw_field_index;
    /* the Pokemon being switched out (a move's switch-out: Teleport, U-turn) is still in its party slot, and
     * upstream's party screen doesn't let a Pokemon be sent into the slot it already holds. It's off the
     * field by now, so on_field doesn't exclude it: picking it left switch_out_status set and the battle
     * never went on. */
    const pr_pokemon *leaving = s->slot >= 0 && s->slot < 2 ? run->bt.field[s->slot] : NULL;
    bool any = false;
    for (int i = 0; i < run->n_party; i++) {
        s->pick_ok[i] = gc_mon_allowed(run, &run->party[i]) && !run->party[i].b.on_field && &run->party[i].b != leaving
                        && !switch_pending_for(run, &run->party[i].b);
        any |= s->pick_ok[i];
    }
    /* a modal SwitchPhase (after a faint) must be answered; a move's switch-out can be left empty */
    s->can_skip = !run->eng.stop_phase.sw_modal || !any;
}

/* BattleEndPhase's part: the battle is over. The player's Pokemon stay where they are: the next
 * battle's setup recalls them or keeps the lead out (see gc_battle_setup_field). */
static bool unfinished_charge_move(int move)
{
    if(move<=MOVE_ID_NONE||move>=PR_MOVE_COUNT)return false;
    const char *kind=pr_moves[move].kind;
    return !strcmp(kind,"ChargingAttackMove")||!strcmp(kind,"ChargingSelfStatusMove");
}

/* User-requested encounter policy: unfinished two-turn moves (and a frenzy) end with the
 * encounter. The pinned source preserves them across ordinary waves; retain
 * unrelated queues, stat boosts and history while preventing stale hidden state. */
static bool cancel_encounter_charges(gc_run *run)
{
    bool reveal=false;
    for(int i=0;i<run->n_party;i++){
        pr_pokemon *p=&run->party[i].b;
        bool hidden=pr_find_battler_tag_class(p,PR_TAGCLASS_SEMI_INVULNERABLE)!=NULL;
        /* A frenzy (Petal Dance, Outrage, Thrash...) ends with the encounter too: the last foe fainting leaves its
         * next turn queued with no target, which the next wave's first turn cancels in silence (and the frenzy then
         * ends without its confusion). The tag has turns left, so removing it confuses nobody. */
        const pr_battler_tag *frenzy=pr_get_battler_tag(p,BATTLER_TAG_TYPE_FRENZY);
        int frenzy_move=frenzy?frenzy->source_move:-1;
        if(frenzy&&frenzy->turn_count>0)pr_remove_tag(&run->bt,&run->eng,p,BATTLER_TAG_TYPE_FRENZY);
        else frenzy_move=-1;
        if(frenzy_move>0){
            int kept=0;
            for(int q=0;q<p->n_move_queue;q++)if(p->move_queue[q].move!=frenzy_move)p->move_queue[kept++]=p->move_queue[q];
            p->n_move_queue=(uint8_t)kept;
        }
        int keep=0;
        for(int q=0;q<p->n_move_queue;q++)
            if(!unfinished_charge_move(p->move_queue[q].move))p->move_queue[keep++]=p->move_queue[q];
        p->n_move_queue=(uint8_t)keep;
        for(int k=p->n_tags-1;k>=0;k--){
            const pr_battler_tag *t=&p->tags[k];
            bool charge=t->type==BATTLER_TAG_TYPE_CHARGING||t->type==BATTLER_TAG_TYPE_FLYING
                ||t->type==BATTLER_TAG_TYPE_UNDERGROUND||t->type==BATTLER_TAG_TYPE_UNDERWATER||t->type==BATTLER_TAG_TYPE_HIDDEN;
            if(charge&&unfinished_charge_move(t->source_move))pr_remove_tag(&run->bt,&run->eng,p,t->type);
        }
        if(hidden&&p->hp>0&&p->on_field&&!p->switch_out_status&&pr_battler_index(&run->bt,p)>=0
           &&!pr_find_battler_tag_class(p,PR_TAGCLASS_SEMI_INVULNERABLE))reveal=true;
    }
    return reveal;
}

/* A state-only field snapshot lets the ordinary visibility bridge reveal both
 * combatants before the reward screen. Publish only the appended event, since
 * the preceding post-battle callback events have already been handed over. */
static void charge_cleanup_snapshot(gc_run *run)
{
    pr_event *snapshot=pr_event_add(&run->bt,&run->eng,PR_EV_NONE,-1,-1,0,0,NULL);
    if(!snapshot){run->battle_events_overflow=true;return;}
    gc_ev_battle_chunk(run,snapshot,1);
    pr_event_acknowledge(&run->eng);
}

void gc_battle_end_cleanup(gc_run *run)
{
    gc_int(run)->at_save_point = false;
    run->run.rng = run->bt.rng;
    gc_sync_party_order(run);
    if(cancel_encounter_charges(run))charge_cleanup_snapshot(run);
    for (int i = 0; i < run->n_party; i++) pr_reset_turn_data(&run->party[i].b);
    run->bt.field[2] = run->bt.field[3] = NULL;
    run->bt.n_party[1] = 0;
    run->in_battle = false;
}

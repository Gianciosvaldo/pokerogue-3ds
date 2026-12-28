/* game-core internals shared by the files in src/ */
#ifndef GC_INTERNAL_H
#define GC_INTERNAL_H
#include "gc/run.h"
#include "gc/custom.h"
#include "gc/events.h"
#include "gc/ports.h"
#include "gc/data.h"
#include "pr/ai.h"
#include "pr/reward.h"
#include "pr/ability_randomizer.h"
#include <math.h>
#include <string.h>

/* ---- the run's phase queue: upstream's PhaseTree for the run-level phases (src/phase-tree.ts). A push
 * goes to the bottom level (runs last); a phase added while another runs (unshiftNew) goes to the level
 * above, so the phases one phase adds run right after it, in the order it added them. */
enum {
    RP_NONE,
    RP_NEW_BATTLE,       /* NewBattlePhase + the EncounterPhase that follows it */
    RP_TURN_INIT,        /* TurnInitPhase, then the COMMAND screen */
    RP_COMMAND,          /* CommandPhase: waits on the COMMAND screen */
    RP_TURN,             /* battle-core's turn, from TurnStartPhase to its next stop */
    RP_SWITCH,           /* battle-core's SwitchPhase: waits on the SWITCH screen */
    RP_VICTORY,          /* VictoryPhase: a = enemy party index */
    RP_EXP,              /* ExpPhase / ShowPartyExpBarPhase: a = party index, d = exp */
    RP_LEVEL_UP,         /* LevelUpPhase: a = party index, b = last level, c = new level */
    RP_LEARN_MOVE,       /* LearnMovePhase: a = party index, b = move; may wait on LEARN_MOVE */
    RP_EVOLUTION,        /* EvolutionPhase: a = party index, b = gc_evo_data index, c = last level, d = secondary half */
    RP_CONTINUE,         /* the rest of the turn after a VictoryPhase's experience (battle-core's pr_continue) */
    RP_CHECK_SWITCH,     /* CheckSwitchPhase: waits on CHECK_SWITCH (only with run->ask_switch) */
    RP_BATTLE_END,       /* BattleEndPhase: a = victory */
    RP_TRAINER_VICTORY,  /* TrainerVictoryPhase */
    RP_MONEY_REWARD,     /* MoneyRewardPhase: d = money multiplier */
    RP_MODIFIER_REWARD,  /* ModifierRewardPhase: key; a = an encounter's own reward, whose line waits for a press */
    RP_ENEMY_BUFF,       /* AddEnemyBuffModifierPhase (Endless): permanent enemy tokens */
    RP_SELECT_MODIFIER,  /* SelectModifierPhase: waits on REWARD */
    RP_SELECT_BIOME,     /* SelectBiomePhase: may wait on BIOME */
    RP_SWITCH_BIOME,     /* SwitchBiomePhase: a = biome */
    RP_PARTY_HEAL,       /* PartyHealPhase */
    RP_GAME_OVER,        /* GameOverPhase: a = victory; waits on GAME_OVER / CLEAR */
    RP_CATCH,            /* AttemptCapturePhase.catch() after the roll: a = enemy index, b = ball; waits on SWITCH when the party is full */
    RP_MYSTERY,          /* MysteryEncounterPhase: a = selected type, b = selected tier */
    RP_REWARD_FORM,      /* bounded FormChangePhase: a = storage party index, b = target form */
    RP_ME_POST,          /* PostMysteryEncounterPhase's onPostOptionPhase: a = encounter type, b = party index, c = option */
    RP_CUSTOM_OFFER,     /* custom content: the app's rematch offer, waits on CUSTOM_OFFER (gc/custom.h) */
    RP_FG_KO,            /* Fun and Games!: MysteryEncounterRewardsPhase running doContinueEncounter (handleLoseMinigame) */
    RP_EGG_LAPSE,        /* EggLapsePhase: wave progress and ready hatch/profile rewards */
    RP_ME_BEFORE_REWARDS, /* a mystery encounter's callback before the rewards (Training Session: the Pokemon comes back changed; Berries Abound: the berries) */
    RP_SAFARI,           /* the Safari Zone after a catch: the next Pokemon (and its four actions) or the way out; waits on the actions' screen */
    RP_WINSTRATE,        /* The Winstrate Challenge's MysteryEncounterRewardsPhase: doContinueEncounter, the next trainer or the end */
    RP_DARBY,            /* D'Arby the Gambler's stages (custom content): a = gc_darby_stage; waits on a MYSTERY screen, except the shop stage */
    RP_JOBIN,            /* Jobin's duel stages (custom content): a = GC_JOBIN_STAGE_*, b = the stage's own argument; waits on a MYSTERY screen, except the give stage */
    RP_TONIO,            /* Tonio's Trattoria menu after a meal (custom content): waits on a MYSTERY screen (gc_tonio.c) */
    RP_PC,               /* Classic (Fusion): the PC after a move to a new biome, waits on GC_SCREEN_PC (gc_fusion_mode.c) */
    RP_COUNT_
};
typedef struct { uint8_t type; int32_t a, b, c; double d; const char *key; } gc_rphase;
#define GC_DARBY_DECK 6
typedef struct { uint16_t species; uint8_t form; } gc_darby_card;   /* one of D'Arby's cards, or the player's (gc_darby.c) */
#define GC_JOBIN_POOL 11   /* BEETLE_POOL */
#define GC_JOBIN_PRE 10    /* the pool's earlier stages: the player's own beetle only */
/* Jobin's duel (gc_jobin.c). Not saved: a duel is never on a save point, and the punishment fight he starts keeps no save (in->at_save_point = false). */
typedef struct {
    bool active, rental, bluff, used_stand, caught, punish, half_money;
    bool lines;              /* his team's fight speaks his lines (gc_jobin_trainer_line), until its victory line */
    int8_t own;              /* the party's storage index of your own beetle, -1 for the loan */
    int8_t tele;             /* the Speed King attack announced for the coming round (0 Superheated Horn, 1 Thermal Dash, 2 Bubbling Sap), -1 none */
    uint8_t streak, round;   /* consecutive Stand Tricks; rounds played */
    uint16_t jobin_species, you_species, bonus_species;
    uint8_t you_form, you_shiny, you_variant, bonus_variant;
    int16_t grip_you, grip_jobin, susp;
    int8_t d_you, d_him, d_susp;   /* what the last round moved, after the caps */
    pr_rng r, gen;           /* the duel's rolls; the loan's and the shiny beetle's */
} gc_jobin_state;
#define GC_DARBY_CHIP_ITEMS 24   /* the held items the sealed souls keep (three Pokemon) */
#define GC_RQ_LEVELS 12
#define GC_RQ_CAP 24
typedef struct {
    gc_rphase q[GC_RQ_LEVELS][GC_RQ_CAP];
    int n[GC_RQ_LEVELS];
    int n_levels, current_level;
    gc_rphase current;          /* the phase running now (type RP_NONE = none) */
    bool waiting;               /* it waits on a screen */
    bool overflow;
} gc_rqueue;

/* ---- the reward screen (src/gc_reward.c): what a SelectModifierPhase keeps between its calls ---- */
typedef struct {
    pr_reward_option options[PR_REWARD_MAX_OPTIONS];   /* typeOptions of the open phase */
    int n_options;
    bool has_custom, is_copy;
    pr_reward_custom custom;    /* its customModifierSettings: the no-victory screen's, or a copy's old options */
    pr_reward_thresholds th;    /* modifierPoolThresholds: global upstream, kept so a copy rolls with the old ones */
    /* copy(): the options, rerollCount and rerollMultiplier a copy of the screen is made from, until it starts */
    bool copy_pending;
    int copy_reroll_count;
    double copy_reroll_multiplier;
    pr_reward_option copy_options[PR_REWARD_MAX_OPTIONS];
    int n_copy_options;
    pr_reward_custom me_custom; /* the customModifierSettings of a mystery encounter's setEncounterRewards, until its screen opens */
    int me_round;               /* the custom screen to open starts as this reroll (0 = a first roll that resets the seed): D'Arby's second Master screen must not repeat the first */
} gc_reward_state;

/* run-level state that isn't part of the public struct */
typedef struct {
    gc_rqueue rq;
    uint32_t next_tm_alias;    /* runtime array identities, independent of Pokemon IDs */
    uint32_t stub_rng;          /* the stand-ins' own RNG, so they never move upstream's */
    /* tests only: pin the unseeded rolls of an evil team grunt fight (randInt(2) gender, randInt(3) double) instead of drawing them from stub_rng */
    bool evil_roll_pinned;
    uint8_t evil_roll[2];
    bool ctor_will_tera;        /* the party member being made is in its trainer config's setInstantTera list: gc_generate_moveset generates for a Pokemon that will Terastallize */
    bool rival_sig_off;         /* a postProcess's regeneration of a rival's member without the rival signature moves (generateAndPopulateMoveset() with its default false) */
    uint16_t ctor_moves[6][4];  /* tests: the moveset each party member's constructor made (a postProcess's regeneration replaces it) */
    int reroll_count;
    int battle_item_count[2];   /* represented inventory prefix; rebuilt on load/setup */
    /* ai-core's view of the battle: enemySwitchCounter, each Pokemon's AI entry (initialTeamIndex,
     * waveData.abilityRevealed); reset at each new battle. ai.trainer is set at each call, as it
     * points into this struct */
    pr_ai ai;
    pr_ai_trainer ai_trainer;
    bool lock_rarities;         /* globalScene.lockModifierTiers (the Lock Capsule's switch) */
    gc_reward_state reward;
    int last_battle_type;       /* the finished battle's BattleType, -1 = none yet */
    bool last_final_boss;       /* it was the classic final boss */
    double last_max_exp_level;  /* getMaxExpLevel() when it ended, for LevelCapPhase */
    bool pending_trainer_victory;
    bool battle_won;            /* a VictoryPhase has run in this battle: its BattleEndPhase is the victory's */
    bool victory_queued;        /* a VictoryPhase found the last enemy down and queued the wave's rewards (upstream's TrainerVictoryPhase check) */
    uint8_t thrown_ball;        /* the PokeballType of the last ball command: the one a catch is made with */
    bool pending_me_miss;       /* EncounterPhase increments spawn chance after the save point */
    pr_msg refusal_message;     /* structured reason for the last refused choice; never saved */
    bool undo_first, undo_save_point, undo_rng_live, undo_battle_rng_live;
    pr_rng undo_rng, undo_battle_rng;
    struct pr_turn_command undo_commands[2], undo_pre_commands[2];
    bool at_save_point;         /* from GC_EV_SAVE_POINT until the battle's first turn runs (gc_run_can_save) */
    bool me_question;           /* an encounter's first question is up and nothing has been chosen: its one save (gc_run_can_save), as upstream saves at the encounter's start */
    bool me_loaded;             /* the run was loaded at an encounter's question and RP_MYSTERY has not set the screen up again yet: that setup's not-ported counts are already in the saved ones */
    /* gc_trainer_names' ring: run->trainer_names' texts, gc_m_trainer's key for each and whether that
     * key is the whole name (bit per GC_TNAME_*) */
    uint8_t name_ring, name_exact[3];
    char name_text[3][GC_TNAME_COUNT_][128];
    char name_arg[3][GC_TNAME_COUNT_][72];
    /* custom content (gc/custom.h): the app's hooks (not saved, the app installs them again after a load) and the offer a wave is waiting on */
    const gc_custom_hooks *custom;
    const gc_event_source *events;     /* timed events (gc/events.h): the app's source of the effects open now (not saved, the app installs it again after a load) */
    char custom_trainer_name[48];      /* a team's plain-text trainer name (not saved: gc_custom_set_trainer_name after a load) */
    bool custom_team_on;               /* the battle's party came from a team: enemy_items gives its members the team's items */
    /* a team's fight weather (gc_custom_team.weather): the arena's weather before it, put back at the next wave's arena. Saved (gc_save.c "fight_weather") */
    struct { bool pending; uint8_t weather; int16_t turns_left, max_duration; } fight_weather;
    gc_custom_team custom_team;
    bool custom_offering, custom_offer_reset, custom_offer_new_biome;
    uint16_t enemy_start_species[6];   /* the enemy party's species and forms when the battle began (gc_custom_actor.start_*); not saved */
    uint8_t enemy_start_form[6];
    /* Keldeo's form change on learning Secret Sword (SpeciesFormChangeMoveLearnedTrigger), for a wild enemy (src/gc_enemy_form.c). enemy_learned_form[i] = the form
     * + 1 that the QuietFormChangePhase queued by the enemy's constructor changes it to (0 = none); gc_new_battle_start runs it once EncounterPhase is over. enemy_pre_form[i]
     * = the form + 1 the enemy had before that phase ran: upstream saves the session inside EncounterPhase.start, before the phase, so gc_run_save writes that form.
     * Neither is saved. */
    uint8_t enemy_learned_form[6], enemy_pre_form[6];
    /* Fun and Games!: the minigame is running (the encounter's misc.turnsRemaining and its handlers). Not saved: the only
     * save point is the encounter's start, before the option is chosen */
    struct { bool active; int8_t turns_remaining; } fg;
    /* the Pillar Men's fight is running (option 0..2): its victory is the encounter's rewards. Not saved, for the same reason as fg */
    struct { bool active; bool mc; int8_t option; } pillar;   /* mc: Mysterious Challengers (gc_pillar.c) */
    /* an encounter's fight that is not allowed to flee (withFleeAllowed(false)) and, for a fight with a guaranteed reward (Fight or Flight), what its
     * victory opens: setEncounterRewards({guaranteedModifierTypeOptions: [item], fillRemaining: false}). Not saved, for the same reason as fg */
    bool me_no_flee;
    /* Limited Catch's exception (LimitedCatchChallenge.applyPokemonAddToParty isTeleporter): the fight of Teleporting Hijinks after its
     * teleport (options 1 and 2, not the third). Not saved, for the same reason as fg */
    bool me_teleport_catch;
    /* the encounter's EnemyPartyConfig.disableSwitch: no "Will you switch?" at the fight's start. Read and cleared by gc_me_begin_battle */
    bool me_no_switch;
    struct { bool active, fill, before; int16_t func; bool has_item; pr_reward_option item; uint8_t n_more, n_tiers; int8_t tiers[3]; pr_reward_option more[5]; } me_reward;   /* the shop: one item (has_item) or one reward function (func >= 0) */
    /* the encounter's startOfBattleEffects (source battler, its target, the move): copied into the battle at its setup, played once by the
     * first TurnInitPhase */
    struct { int8_t source, target; uint16_t move; uint8_t use_mode; } me_start[4];
    uint8_t n_me_start;
    /* withPreventGameStatsUpdates(true): the enemy is not counted as seen (Training Session: it is the player's own Pokemon) */
    bool me_no_stats;
    /* Training Session: the Pokemon picked is out of the party for the fight (removePokemonFromPlayerParty(.., false)), with the held items
     * it will get back and what the rewards phase does to it (onBeforeRewardsPhase). Not saved, for the same reason as fg */
    struct { bool pending; } avarice;   /* Absolute Avarice: the Reviver Seeds the fight's win gives */
    /* the Safari Zone (gc_safari.c): the minigame is running (encounter.misc and continuousEncounter). Not saved, for the same reason as fg */
    struct { bool active; int8_t remaining, catch_stage, flee_stage, token_remaining; int32_t last_twitch; uint8_t n_trace; int32_t trace_max[12], trace_val[12]; } safari;   /* last_twitch and trace: the ball's twitch rate and the run-RNG rolls of the step, for the differential */
    struct { bool pending; uint8_t n; } berries;   /* Berries Abound: the berries the fight's win gives */
    struct { bool pending; int8_t primary; double base; bool wave; } me_exp;   /* setEncounterExp(primary.id, base, wave) of a fight (Teleporting Hijinks), run by the rewards phase of the won fight */
    /* The Expert Pokemon Breeder: the party is the chosen Pokemon alone for the fight (removePokemonFromPartyAndStoreHeldItems), the others and their
     * held items wait here until the rewards callback or onGameOver puts them back. Not saved: the only save point is the encounter's start. */
    struct { uint16_t tutor[4]; bool tutor_pending; } superfan;   /* the Bug-Type Superfan's four Bug-type moves the winner may learn (physical, special, status, misc). Not saved, as fg */
    struct { bool active; } clown;   /* Clowning Around: the fight is running. Not saved, as trtest */
    struct { uint8_t wager, n_souls; int8_t souls[3]; bool dealt; gc_darby_card deck[6]; int16_t level; int8_t fair, shown, card, detector; bool cheated, won;
             uint8_t vitamins_left, shops; pr_rng r; } darby;   /* D'Arby the Gambler's hand (gc_darby.c). Not saved, as the other encounters' middle states */
    /* D'Arby's chips (lorenzo 2026-11-18): the souls of an accepted loss, sealed with their held items until his rematch. Saved (gc_save.c "darby_chips").
     * battle: the rematch is being fought (his team holds them); taken: the chips the win's screens have answered */
    gc_jobin_state jobin;   /* Jobin's beetle duel and the fight after it */
    /* Tonio's Trattoria (gc_tonio.c): the Pokemon that ate (their stable ids, so a release or a swap never moves the effect to another member) and the wave they
     * ate in; resolved when the next wave's battle ends. Saved (gc_save.c "tonio_fed") */
    struct { uint8_t n; uint16_t wave; uint32_t id[6]; } tonio;
    struct { uint8_t n, n_items, taken; bool battle; uint8_t level[3]; gc_mon mon[3]; gc_item items[GC_DARBY_CHIP_ITEMS]; } chips;   /* level: the one each fought at (it comes back with it) */
    /* Weird Dream (gc_weird.c): the species onInit chose for each party position (party order), once, with the wave stream as it stood after that (the Pokemon are made from it each time they are
     * asked for: the process-wide BST ranges widen when a draw is short, so the choice itself is made once per encounter). Not saved: gc_weird_plan makes it again after a load */
    struct { bool valid, fight, reward; uint8_t n; int16_t wave; uint16_t species[6]; pr_rng s1; } weird;
    struct { bool active; uint8_t pick, egg; } trtest;   /* A Trainer's Test: the fight is running (pick = the stat trainer, 0..4). Not saved, as fg */
    struct { bool active; uint8_t next; } winstrate;   /* The Winstrate Challenge: the chain of five trainer fights is running; next = the fight to make when this one is won. Not saved, as fg */
    struct { bool away, failed; uint32_t chosen_id; uint8_t n_rest, n_kept, commons, rares; gc_mon rest[5]; gc_item kept[160]; } breeder;
    /* a text the encounter says after its shop (PostMysteryEncounterPhase: the outro), queued ahead of the next wave by the encounter's leave */
    struct { bool pending; int a, b, c; } me_post;
    uint8_t me_tera_static;   /* trainerAI.instantTeras slots an encounter's config set (setInstantTera) on top of the trainer class's own */
    bool fiery_item;   /* Fiery Fallout: the won fight's rewards phase gives the lead an attack type booster (setEncounterRewards' callback) */
    struct { bool away; int8_t kind, nature, ability; int n_kept; gc_mon mon; gc_item kept[64]; } training;
    /* A football run (gc_football_new): its members evolve by the football rules (gc_mon_football_evolutions). Never set on a classic or
     * custom run, and not saved */
    bool football;
} gc_internal;
gc_internal *gc_int(gc_run *run);

void gc_rq_reset(gc_rqueue *q);
void gc_rq_push(gc_run *run, gc_rphase p);        /* pushNew */
void gc_rq_unshift(gc_run *run, gc_rphase p);     /* unshiftNew */
bool gc_rq_has(gc_run *run, int type);
bool gc_rq_remove(gc_run *run, int type);          /* tryRemovePhase */
void gc_rq_remove_all(gc_run *run, int type);
void gc_rq_clear(gc_run *run);
bool gc_rq_next(gc_rqueue *q, gc_rphase *out);
void gc_run_until_screen(gc_run *run);            /* runs phases until one waits on a screen */
static inline gc_rphase gc_rp(int type, int a, int b, int c) { gc_rphase p = {(uint8_t)type, a, b, c, 0, NULL}; return p; }

/* ---- events (src/gc_run.c) ---- */
gc_event *gc_ev_new(gc_run *run, int kind);
void gc_ev_money(gc_run *run, double change);
gc_event *gc_ev_msg(gc_run *run, const char *key, int n, ...);   /* n pr_msg_arg values follow */
pr_msg_arg gc_m_mon(gc_run *run, const char *name, int side, int idx);   /* getPokemonNameWithAffix */
pr_msg_arg gc_m_mon_name(gc_run *run, const char *name, int side, int idx);   /* getNameToRender */
pr_msg_arg gc_m_trainer(gc_run *run, const char *name, int which);       /* trainer.getName (GC_TNAME_*) */
pr_msg_arg gc_m_item(const char *name, const char *item_key);            /* a modifier type's name */
pr_msg_arg gc_m_item_arg(const char *name, const char *item_key, int arg); /* generated modifier's concrete type name */
void gc_ev_battle_chunk(gc_run *run, const pr_event *events, int count);
void gc_ev_battle(gc_run *run);                   /* battle-core's events of the last call, as GC_EV_BATTLE */
void gc_stub(gc_run *run, int which);

/* ---- Pokemon (src/gc_mon.c) ---- */
const pr_species *gc_species(int id);
const pr_form *gc_form(int species, int form);
int gc_form_ability(int species, const pr_form *f, int ability_index);
void gc_mon_new_player(gc_run *run, gc_mon *m, const gc_starter *s, int level);
void gc_mon_new_player_id(gc_run *run, gc_mon *m, const gc_starter *s, int level, uint32_t id);   /* the id given, no roll */
/* A Daily Run's start in its two halves (src/gc_daily.c): everything up to and including the starting biome's roll, which leaves the run's RNG where upstream's is
 * when newArena is called (what the differential compares), then the first battle. gc_run_start_daily is the two together. */
bool gc_daily_make(gc_run *run, const char **why);
void gc_daily_begin(gc_run *run);
/* ---- Challenge Mode (src/gc_challenge.c) ---- */
void gc_challenge_sync(gc_run *run);                     /* run.has_challenges / challenge_flags / ... from run.challenges */
bool gc_challenge_add_to_party_ok(const gc_run *run);    /* applyChallenges(POKEMON_ADD_TO_PARTY): Limited Catch */
void gc_challenge_to_battle(const gc_run *run, pr_battle *bt);   /* the challenge fields of a battle */
bool gc_challenges_unplayed(const gc_run *run);          /* an active challenge game-core does not play yet (or an active set nobody listed) */
void gc_challenge_modify_starter(gc_run *run, gc_mon *m);   /* ChallengeType.STARTER_MODIFY */
uint64_t gc_challenge_ribbon_flags(const gc_run *run);   /* GameOverPhase.awardRibbons: the flags to give the party's lines, 0 = none */
/* gameMode.isClassic: Classic and Challenge Mode run the same game */
static inline bool gc_is_classic_mode(int mode) { return mode == GAME_MODES_CLASSIC || mode == GAME_MODES_CHALLENGE; }
/* SelectStarterPhase.initBattle's party (src/gc_run.c), and its Spliced Endless fusion (generateFusionSpecies(true)) */
void gc_starters_build_party(gc_run *run, const gc_starter *starters, int n);
bool gc_mon_starter_fusion(gc_run *run, gc_mon *m);
void gc_mon_new_enemy(gc_run *run, gc_mon *m, int species, int level, const pr_enemy_gen *g, int trainer_slot);
const pr_species_gen *gc_species_gen(int id);                          /* run-core's per-species facts (by SpeciesId), NULL = none */
/* new PlayerPokemon(species, level, abilityIndex, formIndex, undefined, shiny, undefined) as PokemonData.toPokemon()
 * makes an EnemyPokemon of it (is_player false, the stats of the player's constructor); the rolls are on `rng`.
 * form < 0 = getSpeciesFormIndex() (only for a species without forms), shiny < 0 = trySetShiny(). The moveset is
 * not rolled (Pokemon.generateAndPopulateMoveset isn't ported for a player's Pokemon: the stand-in is the caller's).
 * false = a species the roll can't be made for; the mon is then unusable. */
bool gc_egg_generate(gc_run *run, const gc_egg *egg, gc_mon *out);
int gc_system_hatch_ready_eggs(gc_run *run);
bool gc_mon_roll_player(gc_run *run, pr_rng *rng, gc_mon *m, int species, int level, int ability_index, int form, int shiny);
/* Clean factory followed by validated ordinary wild level pools; false leaves RNG/mon untouched. */
bool gc_enemy_moveset(gc_run *run, gc_mon *m, const pr_enemy_gen *g);
/* Source weighted movesets for the guarded wild/fresh-trainer constructor domains.
 * false leaves Pokemon/RNG untouched. Trainer postProcess regeneration needs its
 * actual generation-time stats and a separate owner; do not recalculate blindly. */
bool gc_generate_moveset(gc_run *run, pr_rng *rng, gc_mon *m);
/* ...the same for a Pokemon whose form, ability, gender or boss status were assigned after its constructor (a closure's postProcess):
 * its stats stay those of `stats_of`, the Pokemon as the constructor made it; will_tera = willTerastallize(): the member's party slot is one the
 * trainer config lists in setInstantTera */
bool gc_generate_moveset_stale(gc_run *run, pr_rng *rng, gc_mon *m, const gc_mon *stats_of, bool will_tera);
/* Move.calculateEffectivePower(pokemon) of each of `n` moves for a Pokemon (what the differential compares); false = a passive */
bool gc_mg_effective_powers(gc_run *run, const gc_mon *m, const uint16_t *moves, int n, double *out);
void gc_mon_set_move(gc_mon *m, int slot, int move);                  /* setMove */
int gc_move_max_pp(const pr_pokemon *p, int slot);                     /* PokemonMove.getMovePp */
bool gc_move_usable(const pr_pokemon *p, int slot, const char **why);  /* the PP and implementation checks */
/* the moves LevelUpPhase queues for levels last+1..level (own level moves, no prevolution ones) */
int gc_level_up_moves(const gc_mon *m, int starting_level, uint16_t *out, int max);
/* the level-0 (EVOLVE_MOVE) moves EvolutionPhase queues */
void gc_mon_add_exp(gc_run *run, gc_mon *m, double exp);              /* addExp */
double gc_level_total_exp(int level, int growth_rate);
/* EvolutionItemModifier.apply's evolution: the gc_evo_data index, -1 = none */
int gc_mon_football_evolutions(gc_run *run, const gc_mon *m, int from_level, int *out, int cap);
int gc_mon_item_evolution(gc_run *run, const gc_mon *m, int item);
int gc_mon_item_evolution_target(gc_run *run, const gc_mon *m, int item, bool *fusion);
int gc_mon_item_evolutions(gc_run *run, const gc_mon *m, int *out, int cap);
/* getEvolution(): the gc_evo_data index, -1 = none */
int gc_mon_get_evolution(gc_run *run, const gc_mon *m); /* primary-only compatibility helper */
int gc_mon_get_evolution_target(gc_run *run, const gc_mon *m, bool *fusion);
void gc_mon_evolve(gc_run *run, gc_mon *m, int evo);
void gc_mon_evolve_target(gc_run *run, gc_mon *m, int evo, bool fusion);
bool gc_mon_share_tms(gc_run *run, gc_mon *source, gc_mon *copy);
void gc_mon_publish_ivs(gc_run *run, const gc_mon *source);
bool gc_mon_remember_tm(gc_run *run, gc_mon *m, int move);
void gc_mon_recalc(gc_run *run, gc_mon *m);                            /* calculateStats on a living Pokemon */
bool gc_mon_fainted(const gc_mon *m);
bool gc_mon_allowed(const gc_run *run, const gc_mon *m);              /* isAllowedInBattle: not fainted, allowed by the challenges */

/* ---- learnsets (src/gc_learnset.c): field/learnsets.ts getLevelMoves, as the reward screen reads it ---- */
/* rows are gc_learn_row (gc/data.h) */
/* Pokemon.getLevelMoves({startingLevel, includeEvolutionMoves, includePrevolutionMoves, includeRelearnerMoves}):
 * the rows, or -1 when they don't fit in `cap` */
int gc_level_moves(const gc_mon *m, int starting_level, bool evo, bool prevo, bool relearn, gc_learn_row *out, int cap);
/* the level-0 (EVOLVE_MOVE) moves postEvolve queues for the mon's current species and form, one LearnMovePhase each */
int gc_evolution_moves(const gc_mon *m, uint16_t *out, int max);
/* PlayerPokemon.getUnlockedEggMoves(): how many (out holds 4) */
int gc_unlocked_egg_moves(const gc_run *run, const gc_mon *m, uint16_t out[4]);
int gc_egg_moves(const gc_mon *m, uint16_t out[4]);
int gc_mystery_primary_pokemon(const gc_run *run, int type, int option);   /* the option's primaryPokemon (storage index) or -1 */
int gc_species_level_moves(int species, int form, gc_learn_row *out, int cap);   /* Species.getLevelMoves(form): both halves, the Moveset Randomizer applied, sorted by level */
/* ChallengeType.LEVEL_UP_MOVESET: the Moveset Randomizer's value (0 off) and the run seed its rolls use, kept for the learnset readers (gc_challenge_sync) */
void gc_moveset_randomizer_set(int value, const pr_seedstr *seed);
int gc_moveset_randomizer_value(void);
/* PokemonSpecies.getLevelMoves() (form 0, the Moveset Randomizer applied) has any of moves[0..n): what the trainer species filters of Baker, Doctor, Firebreather, Musician and Parasol
 * Lady ask (run-core's pr_trainer_move_filters); a species' answer is kept while the value and seed stand */
bool gc_level_moves_have_any(int species, const uint16_t *moves, int n);
const uint16_t *gc_moveset_randomizer_moves(int *count);   /* validMoveIds */
int gc_moveset_randomizer_tms(int species, int count, uint16_t *out);   /* applyPlayer/EnemyTMCompatibility: the first `count` of the shuffled global TM list */
bool gc_me_randomize_moveset(gc_mon *m);   /* applyMysteryEncounterMovesetModify: a config moveSet's four moves, replaced (false = randomizer off)  */
int gc_mon_compatible_tms(const gc_mon *m, uint16_t *out, int cap);   /* getCompatibleTms(false, false, false) in its Set order, the randomizer applied */
int gc_root_species(int species);   /* PokemonSpeciesForm.getRootSpeciesId(): the first stage of the species' evolution line */
void gc_party_remove(gc_run *run, int idx);   /* removePokemonFromPlayerParty: storage index; the storage behind it moves down */
int gc_offer_terms(const gc_run *run, double *price);   /* An Offer You Can't Refuse: the strongest Pokemon (storage index) and what it is worth */
bool gc_salesman_offer(gc_run *run, gc_mon *mon, double *price);   /* The Pokemon Salesman: what he sells (an enemy-shaped level 5 Pokemon with the moveset generateAndPopulateMoveset gives it) and its price; false = a species not ported */
double gc_part_timer_multiplier(const gc_mon *m, int option);   /* Part Timer's money multiplier for a Pokemon: option 0 by Speed, 1 by HP/Attack/Defense, 2 fixed */
bool gc_can_learn_move(const gc_mon *m, int move);   /* CanLearnMoveRequirement: level (now), TM or egg move */
void gc_exp_party_build(gc_run *run, pr_exp_party *pp, const uint32_t *participants, int n_participants);
void gc_exp_party_queue(gc_run *run, const pr_exp_party *pp, double exp_value, bool use_wave_index_multiplier);

/* ---- rewards (src/gc_reward.c): the adapter between game-core's run and reward-core ---- */
/* getPartyLuckValue(party) */
int gc_party_luck(gc_run *run);
/* A pr_reward_ctx made from the run as it is now (a static: valid until the next call). Its party is in
 * upstream's party order (run->party_order), so ctx party index k is run->party[run->party_order[k]]. */
pr_reward_ctx *gc_reward_ctx(gc_run *run);
/* the same without the learnsets: what the application of a reward reads (the party, the items, the unlocks, the balls, the arena) */
pr_reward_ctx *gc_reward_ctx_base(gc_run *run);
/* The types an attack move counts as for the type-boosting items: VariableMoveTypeAttr.getTypesForItemSpawn
 * or Pokemon.getMoveTypeForItemSpawn. Returns how many (out holds 2). */
int gc_types_for_item_spawn(gc_run *run, const gc_mon *m, int move, int8_t out[2]);
/* SelectModifierPhase.copy(): queue the screen again, with the options it showed (what a TM or the Memory
 * Mushroom does when it is taken) */
void gc_reward_queue_copy(gc_run *run);
/* SelectModifierPhase.getRerollCost(lockModifierTiers) for the screen that is open */
double gc_reward_reroll_cost(gc_run *run);
/* the reward-core item (enum pr_item) of a modifierTypes key, -1 = none */
int gc_reward_item_index(const char *key);
/* what a reward is used on (GC_TARGET_*): the type's own PokemonModifierType / PokemonMoveModifierType class */
uint8_t gc_reward_target(const char *key);
/* Task 60: the application of healing, revive, PP restore and PP Up rewards (Potions, Full Restore, Revives,
 * Sacred Ash, Ether, Elixir, PP Up, PP Max) by reward-core's pr_reward_apply, on a context made from the run,
 * its result written back. `party` is an index into run->party[], `move_slot` a moveset slot. GC_APPLY_REFUSED
 * (and *why) = it can't be used there; GC_APPLY_UNHANDLED = not one of these items, the
 * caller's own code applies it. A free reward (offer cost 0) is taken even when it did nothing and has no target
 * (Sacred Ash with nobody fainted), as SelectModifierPhase.applyModifier does with cost -1.
 * Vitamin exception: an applied purchase returns REFUSED with an empty reason,
 * preserving upstream's persistent-add error/no-payment result after mutation. */
enum { GC_APPLY_UNHANDLED, GC_APPLY_DONE, GC_APPLY_REFUSED };
int gc_reward_apply(gc_run *run, const gc_offer *o, int party, int move_slot, const char **why);
int gc_reward_lifecycle_apply(gc_run *run, const gc_offer *o, int party, const char **why);
/* DNA Splicers (FusePokemonModifierType) taken from the reward screen: party[primary] gets party[donor] as its fusion half and the donor
 * leaves the party (src/gc_fusion.c). Both are party indices (run->party[]); GC_APPLY_DONE / GC_APPLY_REFUSED with *why */
int gc_fusion_scene_apply(gc_run *run, const gc_offer *o, int primary, int donor, const char **why);
void gc_fusion_party_changed(gc_run *run, const int field_at[2], int gone);   /* the battle's pointers after storage index `gone` left the party (field_at: gc_fusion_field_at before) */
void gc_fusion_field_at(gc_run *run, int field_at[2]);
/* Classic (Fusion) (src/gc_fusion_mode.c) */
#define GC_FM_ENEMY_FUSION_CHANCE 0.25   /* of every wild and trainer Pokemon above level 1, the final boss aside (lorenzo 2026-12-23: "maybe 25%") */
void gc_fm_keep_half(gc_run *run, const gc_mon *host, const gc_mon *donor);    /* before a fusion: the second member as it is */
bool gc_fm_choose(gc_run *run, const gc_choice *c, const char **why, bool *ok, bool *moves);   /* the choices of both screens; false = not one of them. *moves: moves to learn come first */
bool gc_fm_box_room(const gc_run *run, uint32_t id, int extra);
void gc_fm_box_put(gc_run *run, const gc_mon *m);   /* ask gc_fm_box_room first */
bool gc_fm_pc_start(gc_run *run);
bool gc_fm_pc_choose(gc_run *run, const gc_choice *c, const char **why, bool *ok);
void gc_fm_from_stored(gc_run *run, const gc_stored *s, gc_mon *m);
const char *gc_release_key(gc_run *run);   /* PartyUiHandler.getReleaseMessage (src/gc_catch.c) */
void gc_mon_init_common(gc_mon *m);        /* the constructor's defaults (src/gc_mon.c); reads m->variant and m->ability_index */
/* Task 96: Poke Ball rewards. add_pokeballs = AddPokeballModifier.apply (+5, Master Ball +1, at most 99) for a reward
 * key, false when the key is not a Poke Ball; gc_reward_gain = ModifierRewardPhase.doReward: give the reward, then
 * queue battle:rewardGain naming it. */
bool gc_reward_add_pokeballs(gc_run *run, const char *key);
gc_event *gc_reward_gain(gc_run *run, const char *key);   /* returns the battle:rewardGain line (NULL if the queue is full) */
void gc_reward_change_form(gc_run *run, int party, int form, int half);   /* half 1: the fusion's second species */

/* ---- a wild enemy's learned-move form change (src/gc_enemy_form.c) ---- */
int gc_enemy_learned_form_target(gc_run *run, const gc_mon *m);   /* the form Pokemon.generateAndPopulateMoveset's trigger queues a QuietFormChangePhase for, -1 = none */
void gc_enemy_quiet_form_change(gc_run *run, int idx, int form);  /* QuietFormChangePhase.start for the wild enemy `idx`, on the field and visible */
void gc_enemy_apply_learned_forms(gc_run *run);                   /* the queued phases of the wild enemies, once EncounterPhase is over */

/* ---- items (src/gc_items.c) ---- */
int gc_item_stack(const gc_run *run, const char *key);                 /* stack count of a player item, 0 = none */
bool gc_item_key_form_change(const char *key);
bool gc_form_items_context_known(const gc_run *run, const pr_pokemon *pokemon, int candidate);
bool gc_item_key_locked(const char *key); /* intrinsic pinned constructor property */
void gc_item_add(gc_run *run, const char *key, int16_t arg, uint32_t pokemon_id, int stack);
bool gc_item_clone_held(gc_run *run, int item, int to);
void gc_item_remove_at(gc_run *run, int idx);
/* The enemy's held items (the modifiers with a Pokemon) and the player's, as catching moves them. Each rebuilds
 * battle-core's modifier lists (gc_items_to_battle) from the lists as they stand. */
void gc_items_take_enemy_held(gc_run *run);      /* addToParty: findModifiers(held, false) -> addModifier: onto the player's list */
void gc_items_drop_enemy_held(gc_run *run);      /* clearEnemyHeldItemModifiers() */
void gc_items_drop_held_of(gc_run *run, uint32_t pokemon_id);   /* removePartyMemberModifiers: a released member's */
int gc_items_prune_orphans(gc_run *run);   /* updateModifiers' removal of held items whose Pokemon is gone (a caught wild Pokemon's double-battle partner's): how many went */
void gc_items_fuse_transfer(gc_run *run, uint32_t from_id, int to);   /* PlayerPokemon.fuse: all of `from_id`'s held items onto party[to] */
int gc_item_remove_stacks(gc_run *run, const char *key, int count);
void gc_items_from_battle(gc_run *run); /* persist consumed berries/White Herb */
void gc_items_to_battle(gc_run *run);                                  /* the player's and the enemy's lists into bt->mods */
void gc_cache_generated_item_tiers(gc_run *run);
bool gc_item_stock_ported(const char *key, int arg, int stack);   /* the battle layer knows this held item (gc_custom_team_check) */
double gc_apply_exp_boosters(const gc_run *run, double exp);          /* ExpBoosterModifier */

/* ---- the encounter and the battle (src/gc_encounter.c, src/gc_battle.c) ---- */
void gc_new_battle(gc_run *run);                  /* NewBattlePhase + EncounterPhase */
void gc_new_battle_start(gc_run *run, bool reset, bool new_biome);   /* the part of EncounterPhase from the save point on (after a custom offer) */
/* custom hooks (src/gc_custom.c) */
void gc_custom_install_observer(gc_run *run);                        /* puts the faint observer into the battle when hooks want it */
bool gc_custom_report(gc_run *run, const gc_custom_encounter *enc);  /* encounter(): true = the player is asked */
void gc_custom_answer(gc_run *run, bool accept);                     /* the player's answer: builds the enemy for an accept, then the battle starts */
bool gc_custom_build_enemy(gc_run *run, const gc_custom_enemy *spec, const char **why);   /* the ordinary enemy replaced by spec's identity */
bool gc_custom_build_trainer(gc_run *run, const gc_custom_team *team);                    /* the ordinary trainer party replaced by the team (unfinished: gc_enemy_finish_party follows) */
bool gc_custom_bizarre_wave(gc_run *run, int wave);                                     /* a Bizarre run's trainer wave (gc/custom.h bizarre) */
bool gc_custom_trainer_wave(gc_run *run, int wave);                                      /* the wave just generated may become a team's */
bool gc_custom_trainer(gc_run *run, const gc_custom_encounter *enc);                      /* trainer(): an eligible wave asks the app for a team and builds it */
void gc_custom_team_items(gc_run *run);                                                   /* the team's items instead of the generated ones (enemy_items) */
void gc_enemy_finish_party(gc_run *run);                             /* passives, stats, seen flags, items, AI, trainer names of the enemy party */
void gc_enemy_finish_party_me(gc_run *run);                          /* the same for an initBattleWithEnemyConfig without item configs: the item rolls, then updateModifiers' stats */
void gc_event_queue_wave_rewards(gc_run *run, int wave);              /* VictoryPhase's getFixedBattleEventRewards loop (Classic): the ModifierRewardPhases for `wave` */
void gc_queue_battle_end(gc_run *run);                                  /* what VictoryPhase queues after a won battle's BattleEndPhase (tests call it) */
gc_event_effects gc_event_effects_now(const gc_run *run);             /* gc/events.h: the effects open now, all zero without a source */
void gc_enemy_ctx(gc_run *run, pr_enemy_gen_ctx *ec);                /* the scene addEnemyPokemon sees (run-core's context) */
void gc_refresh_enemy(gc_run *run, gc_mon *m, int species, int level, const pr_enemy_gen *g, int slot);   /* gc_mon_new_enemy again, keeping the moveset */
/* Task 45: getMysteryEncounter() inside executeWithSeedOffset(wave * 16). */
bool gc_mystery_select(gc_run *run, int *type, int *tier);
bool gc_debug_mystery_custom(void);   /* the forced encounter is one of lorenzo's own: it may be forced in a custom (Bizarre) run */
bool gc_debug_mystery_pending(const gc_run *run, int wave);   /* the developer hook below: this wave becomes the forced encounter */
bool gc_mystery_in_biome(int biome, int type);   /* mysteryEncountersByBiome */
bool gc_mystery_rule(int type, int *tier, int *min_wave, int *max_wave, int *max_seen, int *min_party, int *challenges, double *money, int *mod_mask);
void gc_mystery_record(gc_run *run, int type, int tier);
void gc_mystery_increment_miss(gc_run *run);
void gc_mystery_setup_screen(gc_run *run);
int gc_trash_items(gc_run *run,gc_item out[10]);
void gc_trash_execute(gc_run *run,int option);
bool gc_mystery_execute(gc_run *run, int option, int b, int c, const char **why, bool *ok);
bool gc_mystery_pick_ok(const gc_run *run, int type, int option, int idx);   /* the option's party screen filter accepts the Pokemon */
void gc_mystery_post(gc_run *run, const gc_rphase *p);
bool gc_gen_wild(gc_run *run, int level);
/* Classic (Fusion)'s modifiers (gc_fusion_mode.c) */
bool gc_fm_mod(const gc_run *run, int mod);
int gc_fm_trainer_level(const gc_run *run, int level);   /* Hard's +10% on a trainer's Pokemon's level */
/* a randomizer's species for `species`; `salt` tells a trainer's places apart (0 for the wild) */
int gc_fm_random_species(const gc_run *run, int species, bool trainer, uint32_t salt);
/* a CUSTOM modifier's pair without a picture draws its second half again (from `r`, the run or a member's RNG), else the Pokemon is not fused */
void gc_fm_fix_fusion(const gc_run *run, pr_run *r, const pr_enemy_gen_ctx *ec, int species, pr_enemy_gen *g);
bool gc_trainer_is_double(const gc_run *run);
void gc_trainer_names(gc_run *run);               /* run->trainer_names for the current trainer */
void gc_ev_trainer_dialogue(gc_run *run, int kind);   /* GC_EV_DIALOGUE for the current trainer (0 before the fight, 1 after it is won) */
bool gc_is_new_biome(const gc_run *run, int wave);   /* isNewBiome for the battle of `wave` */
void gc_arena_fight_weather(gc_run *run, int weather);   /* a team's weather for its fight (gc_custom_team.weather); the arena's is put back after */
int gc_roll_biome_weather(gc_run *run);            /* Arena.setBiomeWeather's pick (consumes the run RNG) */
int gc_roll_biome_terrain(gc_run *run);            /* Arena.setBiomeTerrain's pick */
void gc_arena_reset_effects(gc_run *run);          /* Arena.resetArenaEffects: weather and terrain */
void gc_arena_new_battle(gc_run *run, bool reset, bool roll);   /* ...then the biome's rolls */
void gc_battle_note_unported(gc_run *run); /* drain battle diagnostics into persistent counters */
bool gc_set_encounter_nature(pr_battle *bt, pr_pokemon *p, int nature, void *data);
void gc_battle_cleanup_players(gc_run *run);   /* outgoing field, before generating the encounter */
bool gc_battle_setup_field(gc_run *run, bool reset_arena);   /* bt from the parties, before the first turn */
void gc_battle_restore_field(gc_run *run); /* pointers only; summon effects already saved */
void gc_ai_reset(gc_run *run);                    /* ai-core's state for a new battle */
void gc_ai_enemy_party(gc_run *run);              /* ...and the enemy party's entries once it is made */
void gc_battle_turn_init(gc_run *run);            /* TurnInitPhase's part: participants, resetTurnData */
/* The player's command for field slot 0: fills bt->commands[0]; false (and why) if not allowed */
bool gc_battle_player_command(gc_run *run, const gc_choice *c, const char **why);
/* canSpeciesTera / canTerastallize (pokemon-utils.ts): the Tera Orb and a form that may Terastallize / also fewer than
 * MAX_TERAS_PER_ARENA (1) used in this arena; and the command menu's own canTera() for field slot `field`, which also counts the
 * Tera already chosen for slot 0 this turn */
bool gc_can_species_tera(const gc_run *run, const pr_pokemon *p);
/* Trainer.genAI for a trainer battle's party (EncounterPhase, after the enemy's items): picks the slot setRandomTeraModifiers makes
 * Terastallize and gives it the specialty type; gc_trainer_instant_teras = config.trainerAI.instantTeras (the config's own slots plus that one) */
void gc_trainer_gen_ai(gc_run *run);
int gc_trainer_instant_teras(const gc_run *run, int8_t *out, int cap);
bool gc_can_terastallize(const gc_run *run, const pr_pokemon *p);
bool gc_can_tera_command(const gc_run *run, int field);
void gc_battle_command_screen(gc_run *run);       /* fills run->screen for COMMAND */
/* battle-core's turn from TurnStartPhase (or the pick after a SwitchPhase, pick >= -1), to its next
 * stop: returns the stop's phase type */
int gc_battle_run(gc_run *run, int pick);
/* After a stop at PH_VICTORY and the experience: the rest of the turn (the other moves, the end-of-turn
 * effects, the trainer's next Pokemon) to the next stop (pr_continue) */
int gc_battle_continue(gc_run *run);
/* After the wild battle's start stopped at PH_CHECK_SWITCH: the answer, run to the next stop */
int gc_battle_answer_switch(gc_run *run, bool yes);
void gc_battle_switch_screen(gc_run *run);        /* fills run->screen for SWITCH */
void gc_pick_up_scattered_money(gc_run *run);     /* pickUpScatteredMoney (src/battle.ts:204) */
void gc_battle_end_cleanup(gc_run *run);          /* after a battle: the party off the field */
int gc_enemy_active_index(const gc_run *run);     /* the enemy party index on the field, -1 = none */
int gc_player_active_index(const gc_run *run);
bool gc_battle_queued_command(gc_run *run);       /* a move locked in by the last turn: no COMMAND screen */
int gc_battle_slot_of(const gc_run *run, int party_index);   /* upstream party slot of party[i] */
void gc_sync_party_order(gc_run *run);            /* party_order from battle-core's party list */

/* ---- catching (src/gc_catch.c) ---- */
/* CommandPhase.checkCanUseBall + handleBallCommand's boss rule: NULL = this ball may be thrown now, else the locale
 * key of the text upstream shows instead */
const char *gc_catch_ball_refusal(const gc_run *run, int ball);
void gc_battle_custom_refresh(gc_run *run);          /* the lock on a command screen already built (gc_run_set_custom after a load) */
bool gc_custom_foe_locked(const gc_run *run);   /* gc/custom.h foe_locked: the battle's enemy is a rematch's (wild battles only) */
bool gc_catch_is_catch(const gc_run *run, int enemy_idx);   /* at a stop for a VictoryPhase: the enemy was caught, not fainted */
bool gc_catch_start(gc_run *run, gc_rphase *p);
bool gc_catch_choose(gc_run *run, gc_rphase *p, const gc_choice *c, const char **why, bool *ok);

/* ---- Fun and Games! (src/gc_fungames.c) ---- */
bool gc_fg_active(const gc_run *run);
bool gc_fg_pick_ok(const gc_run *run, int idx);                 /* the party screen's filter: allowed in battle */
void gc_fg_start(gc_run *run, int pick);                        /* the "Play the Game" option, with the party screen's pick (a storage index) */
bool gc_fg_turn_init(gc_run *run);                              /* handleNextTurn from TurnInitPhase: true = skip the rest of the phase */
void gc_fg_lose(gc_run *run);                                   /* handleLoseMinigame, in MysteryEncounterRewardsPhase (RP_FG_KO) */
void gc_fg_battle_end(gc_run *run, bool victory);               /* handleMysteryEncounterVictory's phases, after the minigame's battle ended */
bool gc_fg_wobbuffet_moveset(gc_run *run, gc_mon *m);           /* generateMoveset for a wild Wobbuffet, on the run's RNG */
/* mystery-encounter exits for gc_fungames.c (src/gc_mystery.c) */
void gc_enemy_finish_party_items(gc_run *run, const gc_item *items, int n);   /* gc_enemy_finish_party with the first Pokemon's items given (no item rolls) */
void gc_me_begin_battle(gc_run *run, int type);                /* the encounter's battle starts: the field, the first turn (an EnemyPartyConfig's enemy party is in place) */
void gc_dark_deal_execute(gc_run *run, int option);
/* getRandomSpeciesByStarterCost on a seed-offset stream (src/gc_darkdeal.c); `excluded` are SpeciesIds */
int gc_species_by_starter_cost(pr_rng *r, int min, int max, const uint16_t *excluded, int n_excluded, const int8_t *types, int n_types,
                               bool allow_sub_legendary, bool allow_legendary, bool allow_mythical);
/* Pokemon.trySetShinySeed / tryRerollHiddenAbilitySeed (src/gc_gts.c) */
void gc_try_set_shiny_seed(gc_run *run, pr_rng *r, gc_mon *out, double threshold, double max_threshold);
void gc_try_reroll_hidden_ability(gc_run *run, pr_rng *r, gc_mon *out, double threshold);
bool gc_me_new_boss(gc_run *run, pr_rng *r, int species, int level, bool second_iv, gc_mon *out);   /* new EnemyPokemon(.., boss) on a seed-offset stream */
int gc_me_boosted_level(gc_run *run, pr_rng *r);               /* getEncounterPokemonLevelForWave(1): the wave's level on `r` plus round(wave / 10) */
bool gc_me_new_enemy(gc_run *run, pr_rng *r, int species, int level, bool boss, bool second_iv, gc_mon *out);   /* the same for a Pokemon that is no boss (Fiery Fallout) */
bool gc_me_new_enemy_slot(gc_run *run, pr_rng *r, int species, int level, bool boss, bool second_iv, int trainer_slot, gc_mon *out);   /* addEnemyPokemon(.., trainer_slot, boss): a trainer's Pokemon (Clowning Around) */
/* Dancing Lessons (src/gc_dance.c) */
bool gc_dance_execute(gc_run *run, int option, int b, int c);   /* false: the pick is not one the screen allows */
bool gc_dance_roll(gc_run *run, gc_mon *mon);                    /* onInit's Oricorio (the oracle's test reads it) */
void gc_dance_tokens(gc_run *run, pr_msg_arg *name);             /* the token onInit sets: oricorioName */
bool gc_is_dance_move(int move);                                 /* DANCING_MOVES */
bool gc_dance_has_move(const gc_run *run, const gc_mon *m);                      /* allowed in battle with a dance move */
int gc_dance_first_move(const gc_mon *m);
bool gc_dance_pick_ok(const gc_run *run, int option, int idx);   /* the party screen's filter: option 1 = learn its dance, 2 = show it a dance */
bool gc_dance_move_ok(const gc_run *run, int member, int slot);  /* the second list of the third option */
void gc_me_start_boss_battle_at_wave_level(gc_run *run, const gc_mon *boss, int post_summon, pr_rng *stream, int type);   /* a config without a level (Dancing Lessons) */
void gc_fof_execute(gc_run *run, int option);                    /* Fight or Flight (src/gc_fof.c) */
bool gc_fof_init(gc_run *run, gc_mon *boss, int *level, pr_reward_option *item);   /* onInit, worked out from the run (the oracle's test reads it) */
bool gc_fof_tokens(gc_run *run, pr_msg_arg *enemy_name, pr_msg_arg *item_name);   /* the tokens onInit sets: enemyPokemon, itemName */
void gc_me_win_rewards(gc_run *run);                            /* an encounter's fight is won with setEncounterRewards in place: the shop it set, then the next wave */
void gc_snorlax_execute(gc_run *run, int option);                /* Slumbering Snorlax (src/gc_snorlax.c) */
void gc_snorlax_tokens(gc_run *run, pr_msg_arg *name);
void gc_me_add_start_effect(gc_run *run, int source, int target, int move);   /* startOfBattleEffects.push({sourceBattlerIndex, targets: [target], move, useMode: IGNORE_PP}) */
bool gc_battle_has_pending(const gc_run *run);                  /* stopped at a TurnInitPhase with the turn's phases still queued */
int gc_battle_continue_pending(gc_run *run);                    /* ... runs them: the stop it ends at */
int gc_battle_turn_init_challenge(gc_run *run);                 /* TurnInitPhase: a Pokemon the challenges bar leaves the field: -1 = none */
int gc_battle_start_effects(gc_run *run);                       /* handleMysteryEncounterBattleStartEffects: the engine runs them to its next stop */
void gc_me_leave(gc_run *run);                                   /* leaveEncounterWithoutBattle(): no heal shop */
bool gc_me_roll_boss_at(gc_run *run, pr_rng *stream, gc_mon *boss, int level);   /* the same boss at a level the encounter chose (Uncommon Breed), src/gc_fof.c */
void gc_me_start_data_battle(gc_run *run, const gc_mon *mon, int level, int post_summon, pr_rng *stream, int type);   /* initBattleWithEnemyConfig with isBoss false and the Pokemon as data source */
bool gc_me_roll_boss(gc_run *run, pr_rng *stream, gc_mon *boss, int *level);   /* the same boss rolled on a given stream (Teleporting Hijinks), src/gc_fof.c */
bool gc_me_init_boss(gc_run *run, gc_mon *boss, int *level, pr_rng *after);   /* onInit's boss (Fight or Flight, Berries Abound), src/gc_fof.c */
void gc_me_start_boss_battle(gc_run *run, const gc_mon *boss, int level, int post_summon, pr_rng *stream, int type);
void gc_avarice_execute(gc_run *run, int option);                 /* Absolute Avarice (src/gc_avarice.c) */
void gc_avarice_reward(gc_run *run);
bool gc_avarice_spawnable(const gc_run *run);                     /* six BerryModifier stacks */
void gc_avarice_tokens(gc_run *run, pr_msg_arg *name);
/* The Safari Zone (src/gc_safari.c) */
bool gc_safari_execute(gc_run *run, int option);                    /* the first screen's two options and the minigame's four; true = the phase is done */
bool gc_safari_next(gc_run *run, int cursor);                       /* RP_SAFARI: the next Pokemon with the cursor on `cursor`, or the way out (true) */
double gc_safari_cost(const gc_run *run);                           /* MoneyRequirement(0, 2).requiredMoney */
void gc_berries_execute(gc_run *run, int option);                  /* Berries Abound (src/gc_berries.c) */
void gc_berries_reward(gc_run *run);
bool gc_berries_tokens(gc_run *run, pr_msg_arg *enemy_name, pr_msg_arg *fastest_name, int *grab);
bool gc_berries_race_lost(gc_run *run);
int gc_berries_fastest(const gc_run *run);                          /* getHighestStatPlayerPokemon(SPD, true, false): a storage index */
void gc_training_execute(gc_run *run, int option, int member, int choice);
void gc_training_return(gc_run *run);
bool gc_training_pick_ok(const gc_run *run, int idx);
bool gc_training_party_ok(const gc_run *run);
bool gc_training_nature_new(const gc_run *run, int member, int nature);
int gc_training_abilities(const gc_run *run, int member, int slots[3], bool is_new[3]);
const char *gc_nature_key(int nature);
void gc_me_steal_exp(gc_run *run, int primary, int species);    /* setEncounterExp(primary.id, species.baseExp) */                               /* the fight is won: the item's shop, then the next wave */
bool gc_fof_preview(gc_run *run, int *species, int *form, bool *shiny, int *variant, const char **item_key);   /* what onInit made, for the question screen; false when it could not */
void gc_me_give_vitamin(gc_run *run, int idx, int stat);       /* applyModifierTypeToPlayerPokemon(BASE_STAT_BOOSTER of `stat`) */
void gc_me_leave_with_heal_shop(gc_run *run);                   /* leaveEncounterWithoutBattle(true) */
void gc_me_leave_with_shop(gc_run *run, const char *key);       /* setEncounterRewards({guaranteedModifierTypeFuncs: [key], fillRemaining: false}), leaveEncounterWithoutBattle() */

/* ---- Global Trade System (src/gc_gts.c) ---- */
typedef struct { const char *key; bool gendered; struct { int n; const char *parts; } list[3]; } gc_trader_class;
extern const gc_trader_class gc_trader_classes[];
extern const int gc_trader_class_count;
bool gc_gts_trade_options(gc_run *run, int party_idx, gc_mon out[3]);    /* the 3 offers of a party member (generateTradeOption x3, then the 3 EnemyPokemon) */
bool gc_gts_item_transferable(const gc_item *it);
int gc_item_pool_tier(gc_run *run, const gc_item *it);          /* ModifierType.tier after withTierFromPool(PLAYER, party): -1 when the type has none */
int gc_gts_held_items(const gc_run *run, int idx, int out[GC_MAX_ITEMS]);
bool gc_gts_pick_ok(const gc_run *run, int option, int idx);
int gc_gts_allowed(const gc_run *run);
bool gc_gts_execute(gc_run *run, int option, int b, int c, const char **why);
/* The Bug-Type Superfan's options 2 and 3 (src/gc_superfan.c) */
int gc_superfan_num_bug_types(const gc_run *run);                 /* the party's Bug types, fainted ones too */
bool gc_superfan_pick_ok(const gc_run *run, int idx);              /* option 3's party screen filter: holds a Quick Claw, a Grip Claw or a Bug attack type booster */
int gc_superfan_held_items(const gc_run *run, int idx, int out[GC_MAX_ITEMS]);   /* the transferable ones, as run->items indexes */
bool gc_superfan_spawnable(const gc_run *run);                     /* the encounter's primary requirement */
bool gc_superfan_option_ok(const gc_run *run, int option);
extern pr_rng gc_superfan_pre_rng;   /* the option select's stream after option 2's rolls (for the differential) */
int gc_superfan_band(int wave);                                    /* getTrainerConfigForWave's band of a wave (0..7) */
void gc_superfan_pool3(const gc_run *run, int species[2], int form[2]);   /* onInit's two Pool 3 picks (randSeedShuffle on the wave's stream, pop() twice) */
extern int gc_superfan_generated[5][4];   /* the last fight's movesets as the constructor made them (the differential compares them) */
void gc_superfan_outro(gc_run *run);
bool gc_superfan_tutor_start(gc_run *run);   /* the callback before the fight's rewards: opens the move tutor's screen (true) or does nothing */
bool gc_superfan_tutor_choose(gc_run *run, const gc_choice *c, const char **why, bool *ok);
int gc_member_regen(gc_run *run, gc_mon *m, int species, int level, int slot, pr_enemy_gen *g, pr_rng *rng);   /* a closure's REGEN op: generateAndPopulateMoveset() on the Pokemon as `g` now has it */
bool gc_superfan_execute(gc_run *run, int option, int b, int c, const char **why);   /* option 1 or 2 (the screen's 2 and 3); b = the Pokemon, c = which of gc_superfan_held_items */

/* Delibird-y (src/gc_delibirdy.c) */
int gc_delibirdy_held_items(const gc_run *run, int option, int idx, int out[GC_MAX_ITEMS]);   /* the held items option 1 or 2 takes from party member idx, as run->items indexes */
bool gc_delibirdy_pick_ok(const gc_run *run, int option, int idx);
bool gc_delibirdy_spawnable(const gc_run *run);                  /* the encounter's primary requirement */
bool gc_delibirdy_option_ok(const gc_run *run, int option);
double gc_delibirdy_price(const gc_run *run);                    /* getWaveMoneyAmount(2) */
bool gc_delibirdy_execute(gc_run *run, int option, int b, int c, const char **why);   /* b = the Pokemon (storage index), c = which of gc_delibirdy_held_items */
/* The Strong Stuff (src/gc_strong.c) */
void gc_strong_execute(gc_run *run, int option);
void gc_teleport_execute(gc_run *run, int option);                 /* Teleporting Hijinks (src/gc_teleport.c) */
void gc_teleport_reward(gc_run *run);
bool gc_teleport_tokens(gc_run *run, double *price, int *primary);
bool gc_teleport_helper_ok(const gc_run *run);
void gc_breed_execute(gc_run *run, int option);                    /* Uncommon Breed (src/gc_breed.c) */
bool gc_breed_tokens(gc_run *run, pr_msg_arg *enemy_name);
bool gc_breed_preview(gc_run *run, int *species, int *form, bool *shiny, int *variant);   /* onInit's Pokemon, for the intro sprite */
bool gc_breed_food_ok(const gc_run *run);
bool gc_breed_roll(gc_run *run, gc_mon *mon, int *egg_move);   /* onInit's Pokemon and its egg move (0 = none), for the oracle's test */
void gc_fiery_execute(gc_run *run, int option);                    /* Fiery Fallout (src/gc_fiery.c) */
void gc_fiery_init(gc_run *run);                                   /* onInit: the weather turns Sunny */
void gc_fiery_reward(gc_run *run);
/* The Winstrate Challenge (src/gc_winstrate.c) */
#define GC_WINSTRATE_FIGHTS 5
void gc_winstrate_execute(gc_run *run, int option);              /* option 1: the first trainer's fight starts; option 2: the heal and the Rarer Candy */
void gc_winstrate_victory(gc_run *run);                          /* a fight of the chain is won: the battle's end, the trainer's rewards, then RP_WINSTRATE */
void gc_winstrate_next(gc_run *run);                             /* RP_WINSTRATE: the next trainer's fight, or the end of the encounter */
extern int gc_winstrate_generated[5][4];                         /* the last fight's movesets as the constructor made them (the differential compares them) */
void gc_me_say_trainer_fight(gc_run *run, gc_internal *in);      /* the trainer's lines, the send-outs and the first turn of a mystery encounter's trainer fight */
/* Clowning Around (src/gc_clown.c) */
void gc_clown_roll(const gc_run *run, int *ability, int *first_type, int *second_type);   /* onInit: Blacephalon's ability (AbilityId) and its two types */
void gc_clown_execute(gc_run *run, int option);                 /* option 1: the fight; options 2 and 3: the item shuffle, the type shuffle (both leave with the heal shop) */
void gc_clown_victory(gc_run *run);                             /* the fight is won: BattleEndPhase, TrainerVictoryPhase, the shop that fills itself */
bool gc_clown_post_start(gc_run *run, const gc_rphase *p);      /* PostMysteryEncounterPhase: option 1 offers the ability (true = waits for the answer); the others say the outro */
bool gc_clown_post_choose(gc_run *run, const gc_rphase *p, const gc_choice *c, const char **why, bool *ok);   /* Yes + a party member, or No */
void gc_clown_outro(gc_run *run);                               /* the outro */

/* A Trainer's Test (src/gc_trtest.c) */
const char *gc_trtest_key(int pick);                            /* the stat trainer's key ("buck"): trainerNames:buck and the dialogue's section */
int gc_trtest_pick(const gc_run *run);                          /* onInit's randSeedInt(5): Buck, Cheryl, Marley, Mira or Riley (0..4) */
void gc_trtest_execute(gc_run *run, int option);                /* option 1: the stat trainer's fight; option 2: the heal and the Rare Egg */
void gc_trtest_victory(gc_run *run);                            /* the fight is won: the battle's end, the trainer's rewards, the shop and the Epic Egg */
void gc_trtest_reward(gc_run *run);                             /* RP_ME_BEFORE_REWARDS: doEncounterRewards' eggs */
void gc_trtest_outro(gc_run *run, const gc_rphase *p);          /* PostMysteryEncounterPhase: "X gave you an Epic Egg!" */
/* The Expert Pokemon Breeder (src/gc_breeder.c) */
bool gc_breeder_execute(gc_run *run, int option);
/* ---- Weird Dream (src/gc_weird.c) ---- */
bool gc_generate_moveset_player(gc_run *run, pr_rng *rng, gc_mon *m, const gc_mon *stats_of);   /* Pokemon.generateAndPopulateMoveset() of a PlayerPokemon; its stats stay those of `stats_of` (src/gc_movegen.c) */
void gc_weird_start(gc_run *run);          /* an encounter begins: its plan is chosen when first asked for */
bool gc_weird_plan(gc_run *run);           /* onInit: false when a party Pokemon cannot be transformed (a species the data does not cover) */
int gc_weird_species(gc_run *run, int position);   /* the species the party member at `position` (party order) becomes, 0 = none */
bool gc_weird_new_pokemon(gc_run *run, int position, gc_mon *out);   /* the transformation's new Pokemon as onInit made it (constructor rolls, Tera type) */
void gc_weird_execute(gc_run *run, int option);   /* option 0: the transformation, 1: the fight against the alternate team, 2: lose 10% of every level */
void gc_weird_hold_start(bool hold);       /* tests: the fight is made but its first turn is not started until gc_weird_begin_fight */
void gc_weird_begin_fight(gc_run *run);    /* the fight's first turn (the trainer's lines, the send-outs) */
void gc_weird_victory(gc_run *run);        /* the fight is won: the battle's end, the trainer's victory, the passive pick, the shop of six tiers */
void gc_weird_reward(gc_run *run);         /* RP_ME_BEFORE_REWARDS: one Pokemon without a passive gets it */
void gc_weird_reset_ranges(void);          /* tests: the BST ranges back to their initial values (a new page load upstream) */
void gc_weird_set_ranges(int high, int standard);   /* tests: widened by that many steps of 10 each way */
void gc_weird_get_ranges(int *high, int *standard);
extern int gc_breeder_generated[3][4];   /* the last fight's three movesets as the constructor made them (the differential compares them) */
void gc_breeder_reward(gc_run *run);                       /* the won fight's rewards callback (doPostEncounterCleanup) and the eggs */
bool gc_breeder_game_over(gc_run *run);                    /* onGameOver: true = the run goes on */
bool gc_breeder_picks(const gc_run *run, int out[3]);      /* the three Pokemon onInit offers (storage indexes), the ones allowed in battle with the least friendship */
void gc_breeder_eggs(const gc_mon *m, int *commons, int *rares);
void gc_breeder_party_species(const gc_run *run, int out[3]);
void gc_breeder_outro(gc_run *run, const gc_rphase *p);
void gc_enemy_finish_party_holders(gc_run *run, const gc_item *items, int n);   /* as _items, each item keeps the holder it names */
int gc_fiery_primary(const gc_run *run);                           /* the third option's primary Pokemon (a storage index), -1 without */
bool gc_fiery_option_ok(const gc_run *run);
void gc_me_apply_damage(const gc_run *run, gc_mon *m, int damage);  /* applyDamageToPokemon */
void gc_me_exp_value(gc_run *run, int primary, double base_exp, bool use_wave_multiplier);   /* setEncounterExp(primary.id, base, wave multiplier) */
/* The Mysterious Chest (src/gc_chest.c) */
int gc_chest_roll(const gc_run *run);                       /* onPreOptionPhase's randSeedInt(100): below 30 is the trap */
void gc_chest_execute(gc_run *run, int option);
/* the Pillar Men (src/gc_pillar.c, custom runs) */
bool gc_pillar_offered(const gc_run *run);                  /* the hook says the encounter is on offer */
void gc_pillar_execute(gc_run *run, int option);            /* the option chosen: the fight starts (or the encounter leaves with the heal shop) */
/* D'Arby the Gambler's hand (src/gc_darby.c, Bizarre runs only, lorenzo's spec) */
int gc_darby_base_speed(const gc_darby_card *c);
int gc_darby_score4(const gc_darby_card *a, const gc_darby_card *b);     /* max-STAB effectiveness of a against b, in quarters (4 = 1x) */
int gc_darby_compare(const gc_darby_card *a, const gc_darby_card *b);    /* +1 a wins, -1 b wins, 0 a tie down to the base Speed */
int gc_darby_reveal(const gc_darby_card deck[GC_DARBY_DECK], int fair, const gc_darby_card *player, pr_rng *r, bool *cheated);
bool gc_darby_player_wins(const gc_darby_card *player, const gc_darby_card *darby, pr_rng *r);
enum { GC_DARBY_STANDARD = 0, GC_DARBY_ALL_IN = 1, GC_DARBY_WALK_AWAY = 2 };   /* the first screen's options */
enum { GC_DARBY_STAGE_SOUL, GC_DARBY_STAGE_CARD, GC_DARBY_STAGE_ACCUSE, GC_DARBY_STAGE_VITAMIN, GC_DARBY_STAGE_SHOP, GC_DARBY_STAGE_GIVE, GC_DARBY_STAGE_RETURN };   /* RP_DARBY's a */
void gc_darby_execute(gc_run *run, int option, int member);   /* the wager (member: the soul the Standard wager's party screen picked, -1 = ask) */
bool gc_darby_stage_start(gc_run *run, const gc_rphase *p);   /* false = waits on its screen */
bool gc_darby_stage_choose(gc_run *run, const gc_rphase *p, const gc_choice *c, const char **why, bool *ok);
bool gc_darby_pick_ok(const gc_run *run, int option, int idx);   /* the party screen's filter of the screen on now */
int gc_darby_detector(const gc_run *run, int *ability, int *move);   /* the lie detector: the first conscious party member (storage index) with one of the abilities or moves, -1 = none */
void gc_darby_deal(gc_run *run);                                /* the six cards (any species, distinct, face up), the fair one, their level */
/* D'Arby's rematch (lorenzo 2026-11-18): after an accepted loss he takes a later ordinary trainer wave with his own three and the sealed souls */
bool gc_darby_rematch_due(gc_run *run, int wave);               /* this eligible trainer wave is his (the chance, or the sure window) */
bool gc_darby_build_rematch(gc_run *run);                       /* the wave's party becomes his team; false = it stays */
void gc_darby_rematch_items(gc_run *run);                       /* enemy_items: the sealed souls hold their own items (gc_custom_team_items) */
enum { GC_JOBIN_STAGE_ROUND, GC_JOBIN_STAGE_KEEP, GC_JOBIN_STAGE_CHARCOAL, GC_JOBIN_STAGE_GIVE };   /* RP_JOBIN's a */
enum { GC_JOBIN_GIVE_OWN, GC_JOBIN_GIVE_RELIC, GC_JOBIN_GIVE_BONUS, GC_JOBIN_GIVE_END };             /* the give stage's b */
/* the rules (pure: the tests read them) */
int gc_jobin_pool_species(int i);
bool gc_jobin_in_pool(int species);
bool gc_jobin_own_species(int species);   /* a pool species or an earlier stage of one: may fight as the player's own beetle */
int gc_jobin_stand_suspicion(int streak);   /* the suspicion of the streak-th consecutive Stand Trick: 35, 50, 70, 70... */
void gc_jobin_normal_delta(int player, int jobin, int *you, int *him, int *susp);   /* moves 0 Horn Lock, 1 Dig In, 2 Flank */
void gc_jobin_king_delta(int king, int player, int *you, int *him, int *susp);      /* king 0 Horn, 1 Dash, 2 Sap; player 0..3 (3 = Stand Trick) */
int gc_jobin_bluff_move(int king);
int gc_jobin_anim_move(int move);   /* the MoveId whose animation plays for move 0 Horn Lock, 1 Dig In, 2 Flank, 3 Stand Trick (0: none) */
int gc_jobin_anim_king(int king);   /* ... for the Speed King attack 0 Superheated Horn, 1 Thermal Dash, 2 Bubbling Sap */
void gc_jobin_round(gc_jobin_state *s, int player, int jobin, int king);            /* one round's meter changes (jobin: his normal move; king >= 0: his attack) */
int gc_jobin_outcome(const gc_jobin_state *s);                                      /* 0 on, 1 you flipped, 2 he is, 3 both (rematch), 4 caught */
const char *gc_jobin_move_name(int m);
const char *gc_jobin_king_name(int k);
int gc_jobin_roll_species(const gc_run *run);             /* the beetle Jobin draws on this wave */
bool gc_jobin_pick_ok(const gc_run *run, int option, int idx);
bool gc_jobin_own_available(const gc_run *run);
void gc_jobin_setup_screen(gc_run *run);                  /* the first screen's options and args */
void gc_jobin_execute(gc_run *run, int option, int member);
bool gc_jobin_stage_start(gc_run *run, const gc_rphase *p);
bool gc_jobin_stage_choose(gc_run *run, const gc_rphase *p, const gc_choice *c, const char **why, bool *ok);
/* Tonio's Trattoria (src/gc_tonio.c, Bizarre runs only, lorenzo's spec 2026-12-20). The fee for one Pokemon's meal is the wave's money amount times this: lorenzo
 * said "a multiple of the wave's money amount", then named the multiple: 0.5x (2026-12-21). The encounter also needs that much money to be offered at all. */
#define GC_TONIO_MONEY_MULTIPLIER 0.5
double gc_tonio_price(const gc_run *run);                  /* the fee for one Pokemon's meal: the wave's money amount times TONIO_MONEY_MULTIPLIER */
bool gc_tonio_pick_ok(const gc_run *run, int option, int idx);   /* option 0: a member that is not fainted, has not eaten, and the money is there */
void gc_tonio_setup_screen(gc_run *run);                   /* the first screen's pick and args */
void gc_tonio_execute(gc_run *run, int option, int member);   /* the first screen: a meal for `member` (option 0) or leaving (option 1) */
bool gc_tonio_stage_start(gc_run *run, const gc_rphase *p);
bool gc_tonio_stage_choose(gc_run *run, const gc_rphase *p, const gc_choice *c, const char **why, bool *ok);
void gc_tonio_resolve(gc_run *run);                        /* the wave after the meals has ended: those still standing are healed and gain 2 levels */
bool gc_tonio_fed(const gc_run *run, uint32_t pokemon_id);
bool gc_jobin_team(gc_custom_team *team);                 /* his four, checked */
void gc_jobin_victory(gc_run *run);                       /* the punishment fight is won */
bool gc_jobin_trainer_line(gc_run *run, int kind, const char **key);   /* his team's fight: his line before it (key), none after; false: the class's own lines */
double gc_jobin_take_money_multiplier(gc_run *run);       /* 0.5 once, for the prize money of the fight that was just won ("50% reduced prize money"), else 1 */
bool gc_new_enemy_mon(gc_run *run, pr_rng *r, int species, int level, gc_mon *out);   /* new EnemyPokemon(species, level) on `r` (gc_gts.c) */
void gc_darby_rematch_won(gc_run *run);                         /* the trainer victory of his rematch: one screen per chip, the achievement */
void gc_mc_execute(gc_run *run, int option);                /* its option chosen: the fight starts (victory is gc_pillar_victory) */
void gc_pillar_victory(gc_run *run);                        /* the fight is won: the encounter's rewards, then the next wave */
void gc_me_end_with_shop(gc_run *run);                      /* the shop in me_custom, then on to the next wave (end_mystery_encounter_shop) */
const pr_trainer_info *gc_trainer_info_of(int type);
const pr_party_template *gc_party_template_of(const gc_run *run, int trainer_type, int index, int prev_wave);
bool gc_gen_trainer_party(gc_run *run, const pr_party_template *tpl, int trainer_type, int variant, const int *levels, int n_levels);
/* mystery-encounter internals for gc_gts.c (src/gc_mystery.c) */
pr_rng gc_me_option_rng(const gc_run *run);
void gc_me_prune_items(gc_run *run);
void gc_me_update_modifiers(gc_run *run);
void gc_me_end_shop(gc_run *run);

/* run-phase handlers (src/gc_phases.c): return true when the phase is done, false when it waits on a screen */
bool gc_phase_start(gc_run *run, gc_rphase *p);
bool gc_phase_choose(gc_run *run, gc_rphase *p, const gc_choice *c, const char **why, bool *ok);

uint32_t gc_stub_rand(gc_run *run, uint32_t n);

/* GlobalScene wallet transport, separate from currentBattle Pay Day money. */
void gc_wallet_to_battle(gc_run *run);
void gc_wallet_from_battle(gc_run *run);

int gc_temp_add(gc_run *run, int item, int arg);
int gc_temp_apply(gc_run *run, const gc_offer *o, const char **why);
bool gc_temp_lapse(gc_run *run, int *expired);

bool gc_classic_finish(gc_run *run,bool victory,const char **why);

int gc_multi_add(gc_run *run,int storage);
int gc_multi_scene_apply(gc_run *run,const gc_offer *o,int storage,const char **why,bool selection);
int gc_wide_add(gc_run *run,int storage);
int gc_wide_scene_apply(gc_run *run,const gc_offer *o,int storage,const char **why,bool selection);

#endif

int gc_orb_add(gc_run *run,int storage,int item);
int gc_orb_scene_apply(gc_run *run,const gc_offer *o,int storage,const char **why,bool selection);

int gc_lure_add(gc_run *run,int item);
bool gc_lure_lapse(gc_run *run,int *expired);
bool gc_lure_count(gc_run *run,int *count);
int gc_lure_apply(gc_run *run,const gc_offer *o,const char **why);
int gc_soothe_add(gc_run *run,int storage);
bool gc_soothe_battle_gain(gc_run *run,int storage);
bool gc_soothe_friendship(gc_run *run,int storage,int base);   /* Pokemon.addFriendship(base), positive: the Soothe Bell's multiplier, then the candy bar */
int gc_soothe_scene_apply(gc_run *run,const gc_offer *o,int storage,const char **why,bool selection);

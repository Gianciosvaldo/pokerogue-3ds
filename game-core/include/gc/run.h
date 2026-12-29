/* game-core: the run between the battles. A new run and its starters, each wave's encounter, the
 * battle's commands, victory, experience, level ups, new moves, evolution, money, rewards, biome
 * changes, game over and saving, following upstream's run-level phases (src/phases/: EncounterPhase,
 * CommandPhase, VictoryPhase, ExpPhase, LevelUpPhase, LearnMovePhase, EvolutionPhase, BattleEndPhase,
 * TrainerVictoryPhase, SelectModifierPhase, SelectBiomePhase, NewBattlePhase, GameOverPhase).
 *
 * It calls battle-core for the turns, run-core for the waves and the enemies, and the enemy AI and the
 * rewards through gc/ports.h, where stubs stand in until ai-core and reward-core land. It has no
 * graphics, sound or file access: the app shows the events and screens, and writes the save buffer.
 *
 * How the app drives a run:
 *     gc_run_new(run, mode, seed)                 a new run, waiting on the STARTERS screen
 *     gc_run_set_starters(run, starters, n, &why) runs to the first screen of wave 1
 *     loop:
 *         while (gc_run_next_event(run, &ev))    show each event in order (text, HP bars, exp...)
 *         s = gc_run_screen(run)                  what the player must answer, and the legal choices
 *         gc_run_choose(run, &choice, &why)       the answer; runs on to the next screen
 *     until s->kind is GC_SCREEN_GAME_OVER or GC_SCREEN_CLEAR (then the run is finished).
 * A run can be saved whenever gc_run_can_save() is true (between battles, never mid-turn) and loaded
 * back into the same screen.
 *
 * Everything the app shows can also be read from the run itself (party, money, wave, the battle's
 * field): see gc_run below. The app must not change it. */
#ifndef GC_RUN_H
#define GC_RUN_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "pr/engine.h"   /* battle-core: pr_battle, pr_pokemon, pr_engine */
#include "pr/run.h"      /* run-core: pr_run, pr_biome_depths */
#include "pr/tm-history.h"
#include "gc/system.h"   /* game-core: gc_system */

#define GC_API_VERSION 1

/* ---------------------------------------------------------------- events */
/* Messages are battle-core's pr_msg (include/pr/text.h): upstream's i18n key ("battle:expGain") and its
 * named arguments, fixed when the message is made, so pr_msg_format gives the same text upstream shows.
 * The turns' own events (moves, damage, faints, switches, their texts) are battle-core's pr_event list
 * (include/pr/events.h), handed over as GC_EV_BATTLE. */
typedef enum {
    GC_EV_MESSAGE,       /* a text box: msg. "battle:trainerDefeated" also has a = the TrainerType that was beaten (the run may be a
                          * wave further by the time it is played: see GC_EV_DIALOGUE) */
    GC_EV_BATTLE,        /* play b events from gc_run_battle_event_data(run) + a (a turn, the
                          * rest of one after a switch prompt or after a victory's experience, the start of
                          * a battle after the "Will you switch?" answer). They stay valid until the next
                          * gc_run_choose */
    GC_EV_WAVE,          /* a new wave: a = wave, b = biome, c = BattleType (the app sets the scene up) */
    GC_EV_BIOME,         /* the run moves to biome a (SwitchBiomePhase) */
    GC_EV_TRAINER,       /* a trainer appears: a = TrainerType, b = TrainerVariant */
    GC_EV_SUMMON,        /* outside a turn, a Pokemon comes onto the field: a = side (0 player, 1 enemy),
                          * b = party index (party[] or enemy[]), c = field slot */
    GC_EV_RECALL,        /* outside a turn, a Pokemon goes back into its ball: a = side, b = party index */
    GC_EV_HP,            /* outside a turn (items, the party heal): a = side, b = party index, c = HP now */
    GC_EV_EXP,           /* a = party index, c = level before; see exp_amount/exp_before */
    GC_EV_LEVEL_UP,      /* a = party index, b = the new level (stats are already updated), c = the level before; hp = its HP right after
                          * the level-up (the rest of the turn can still change it before the app plays this) */
    GC_EV_MOVE_LEARNED,  /* a = party index, b = move slot, c = MoveId */
    GC_EV_EVOLVED,       /* a = party index, b = species before, c = species after */
    GC_EV_MONEY,         /* money_change / money_after; a/b truncate in-range values, otherwise zero */
    GC_EV_TURN,          /* a turn is about to run: a = turn number (its events follow as GC_EV_BATTLE) */
    GC_EV_MYSTERY,       /* MysteryEncounterSelectPhase: a = MysteryEncounterType, b = tier, c = wave */
    GC_EV_SAVE_POINT,    /* the run has reached upstream's save point (the start of an encounter): a good
                          * moment for the app to call gc_run_save and write the buffer */
    GC_EV_EGG_HATCH,     /* presentation only: a species, b form, c gender; appearance below */
    GC_EV_DIALOGUE,      /* a trainer speaks (TrainerConfig dialogue): a = TrainerType, b = TrainerVariant, c = 0 before the fight
                          * (EncounterPhase, after the trainer slides in and before "X would like to battle!"), 1 after it is won
                          * (TrainerVictoryPhase, after "X was defeated!"). msg.key is the line's locale key; the text keeps its
                          * @c{expression} markers, @d{delay} and "$" page breaks. The app shows it with the trainer's name and,
                          * where gc_trainer_config.has_char_sprite, the trainer's portrait. msg.args[0].s is the speaker's name
                          * (i18next nesting text for i18n_resolve; getName(NONE, true) before the fight, getName(TRAINER, true)
                          * after it), read from the event and not from gc_run.trainer_names: a win on a wave with no reward screen
                          * (every tenth) goes straight on to the next wave in the same batch of events, and by the time the app
                          * plays the line the run holds the next battle's names. The text stays valid for the next two trainer battles */
    GC_EV_DREAM,         /* Weird Dream's transformation of one party member (doPokemonTransformationSequence), in party order between the cutscene
                          * text and the dream's end: a = the storage index in gc_run.party of the new Pokemon, b = the old Pokemon's species,
                          * c = its form, hp = its looks: bit 0 female, bit 1 shiny, bits 2 and 3 the variant; when it was a fusion also bits 4..17 the
                          * fusion species, 18..23 its form, 24..25 its gender + 1, bit 26 its shiny, bits 27 and 28 its variant. Presentation only */
    GC_EV_JOBIN,         /* Jobin's beetle duel (gc_jobin.c), presentation only: a = your Grip, b = Jobin's Grip, c = the Suspicion (0..100 each), hp = what
                          * happened in its low byte (GC_JOBIN_HUD_*: the duel starts, the meters moved, a Speed King attack is telegraphed, the duel is over)
                          * and, for a telegraph, the attack above it (hp >> 8: 0 Superheated Horn, 1 Thermal Dash, 2 Bubbling Sap); for the end hp >> 8 is
                          * 1 you lost (Jobin victorious), 2 you won (Jobin defeated), 0 caught cheating (neither pose). GC_JOBIN_HUD_MOVES (once a round, before its lines):
                          * a = the MoveId whose animation your beetle plays, b = his (0: none), c = 1 when his plays first; they play one after the other, by the
                          * move (lorenzo 2026-11-23): Dig In and Bubbling Sap, then Flank and Thermal Dash, then Horn Lock and Superheated Horn, then the Stand
                          * Trick; the same place: yours first.
                          * GC_JOBIN_HUD_FAINT: a beetle's Grip ran out and the bet is decided (not a rematch, not caught): hp >> 8 = 0 yours, 1 his; it
                          * faints as in a battle, after the round's result and before the line that says so (lorenzo 2026-11-23) */
    GC_EV_COUNT,
} gc_event_kind;
enum { GC_JOBIN_HUD_START = 1, GC_JOBIN_HUD_UPDATE = 2, GC_JOBIN_HUD_TELEGRAPH = 3, GC_JOBIN_HUD_END = 4, GC_JOBIN_HUD_MOVES = 5, GC_JOBIN_HUD_FAINT = 6 };

typedef struct {
    uint8_t kind;               /* gc_event_kind */
    int32_t a, b, c;
    pr_msg msg;                 /* GC_EV_MESSAGE */
    /* GC_EV_SUMMON: the send-out state, before entry effects can damage the
     * live Pokemon. Runtime-only; never part of the session save format. */
    int32_t summon_hp, summon_max_hp;
    uint8_t summon_status;
    bool summon_snapshot;
    /* GC_EV_EXP only: exact native award and the pre-award display state.
     * b mirrors the amount only when it fits int32, otherwise zero. Runtime
     * events are not part of the session save format. */
    double exp_amount, exp_before;
    double money_change, money_after; /* GC_EV_MONEY only: native Numbers, never narrowed */
    bool prompt;               /* GC_EV_MESSAGE: require confirmation */
    uint8_t egg_tier, egg_variant;
    bool egg_shiny, egg_move_rare;
    uint8_t egg_nature, egg_ivs[6], egg_previous_ivs[6];
    uint16_t egg_move;
    /* GC_EV_EGG_HATCH: what the profile held just BEFORE this egg's hatch updated it (EggHatchData.setDex: dexEntryBeforeUpdate / starterDataEntryBeforeUpdate),
     * which the Egg Summary reads to mark what is new (the dex entry is the hatched species', the starter entry its root's). egg_ability_index is the hatched
     * Pokemon's own (0, 1, 2 = hidden). Runtime only, like the rest of the event. */
    uint8_t egg_ability_index, egg_moves_before;   /* egg_moves_before: the root's StarterDataEntry.eggMoves bits */
    uint32_t egg_nature_before, egg_ability_attr_before;
    uint64_t egg_caught_before;
    int32_t hp;                /* GC_EV_LEVEL_UP only */
} gc_event;

/* ---------------------------------------------------------------- screens and choices */
typedef enum {
    GC_SCREEN_NONE,         /* nothing to answer (only while events are pending, or before a run exists) */
    GC_SCREEN_STARTERS,     /* pick the starters: gc_run_set_starters */
    GC_SCREEN_COMMAND,      /* Fight, Ball, Pokemon or Run for field slot `slot` (CommandPhase) */
    GC_SCREEN_SWITCH,       /* pick the party member to send into field slot `slot` (after a faint, or a
                             * move that switches out): GC_CH_PICK. After a catch with six in the party it is
                             * the release prompt instead (events battle:partyFull, menu:swapOrRelease):
                             * pick the member to release, or -1 = No (can_skip) */
    GC_SCREEN_LEARN_MOVE,   /* party member `party` wants to learn `move` but knows 4 moves: GC_CH_FORGET */
    GC_SCREEN_EVOLVE,       /* party member `party` is evolving into `species`: GC_CH_EVOLVE or GC_CH_CANCEL */
    GC_SCREEN_REWARD,       /* the reward options after a wave (SelectModifierPhase) */
    GC_SCREEN_BIOME,        /* choose the next biome (the player holds a Map) */
    GC_SCREEN_MYSTERY,      /* Mystery Encounter node selected; Task 46 supplies its action choices */
    GC_SCREEN_GAME_OVER,    /* the party is out of Pokemon: the run is over */
    GC_SCREEN_CLEAR,        /* the run is won (classic wave 200) */
    GC_SCREEN_CHECK_SWITCH, /* CheckSwitchPhase: "Will you switch Pokemon?" at the start of a wild battle,
                             * only when run->ask_switch is set: GC_CH_CONFIRM */
    GC_SCREEN_CUSTOM_OFFER, /* custom content (gc/custom.h): the app's hook offered a rematch before the battle's save point:
                             * GC_CH_CONFIRM, a = 1 accept, 0 decline. Only with hooks installed; never saved (no save point yet) */
    GC_SCREEN_TARGET,       /* choose one of target_ok; GC_CH_TARGET or GC_CH_CANCEL */
    GC_SCREEN_PC,           /* Classic (Fusion): the PC, after a move to a new biome: the GC_CH_PC_* choices, the fusion ones, GC_CH_SKIP to go on */
} gc_screen_kind;

typedef enum {
    GC_CH_FIGHT,            /* COMMAND: a = move slot (0-3), b = target BattlerIndex (-1 = the move's own), c = 1 to Terastallize
                             * this turn (Command.TERA; only when the screen's can_tera is set, refused otherwise) */
    GC_CH_BALL,             /* COMMAND: a = PokeballType */
    GC_CH_POKEMON,          /* COMMAND: a = party index to switch in */
    GC_CH_RUN,              /* COMMAND */
    GC_CH_PICK,             /* SWITCH: a = party index, or -1 for none when the screen allows it */
    GC_CH_FORGET,           /* LEARN_MOVE: a = the move slot to forget (0-3), or -1 to not learn it */
    GC_CH_EVOLVE,           /* EVOLVE */
    GC_CH_CANCEL,           /* EVOLVE: stop the evolution (upstream's B button); a = 1 also answers yes to
                             * "pause evolutions for this Pokemon?" */
    GC_CH_REWARD,           /* REWARD: a = option index, b = the party index it is used on (-1 = none),
                             * c = the move slot it is used on (-1 = none); for DNA Splicers (GC_TARGET_FUSE) c = the
                             * party index of the member that is fused into b and leaves the party */
    GC_CH_SHOP,             /* REWARD: a = shop item index, b = party index, c = move slot */
    GC_CH_REROLL,           /* REWARD */
    GC_CH_SKIP,             /* REWARD: take nothing */
    GC_CH_BIOME,            /* BIOME: a = index into screen.biomes */
    GC_CH_MYSTERY,          /* MYSTERY: Task 45 continuation placeholder; Task 46 replaces with actions */
    GC_CH_CONTINUE,         /* GAME_OVER / CLEAR */
    GC_CH_LOCK_RARITIES,    /* REWARD: switch the Lock Capsule's lock on or off (toggleRerollLock; needs the capsule) */
    GC_CH_CONFIRM,          /* CHECK_SWITCH: a = 1 yes (the party screen follows), 0 no; CUSTOM_OFFER: a = 1 accept, 0 decline */
    GC_CH_TRANSFER,         /* REWARD: Manage Items (openModifierTransferScreen): a = the party index that gets the item,
                             * b = the held item's index in run->items, c = how many copies; the screen stays open */
    GC_CH_DISCARD,          /* REWARD: Manage Items' discard: b = the held item's index in run->items, c = how many copies */
    GC_CH_TARGET,           /* TARGET: a = target BattlerIndex 0..3 */
    GC_CH_UNFUSE,           /* REWARD: the party screen's Unsplice (PlayerPokemon.unfuse): a = the fused member's party index; the screen stays open */
    /* Classic (Fusion) only (gc_fusion_mode.c), on REWARD and PC. Party members are party indexes, box places 0..GC_BOX_SLOTS-1 */
    GC_CH_FUSE,             /* a = the first member (stays), b = the second (goes in): a fusion with no item; the second's moves are offered next */
    GC_CH_SPLIT,            /* a = the fused member: both Pokemon come back. b = who leaves the party to make room: GC_SPLIT_NOBODY (there is room),
                             * GC_SPLIT_SECOND (the second one itself) or a member; c = where that one goes: GC_LEAVE_RELEASE or GC_LEAVE_PC */
    GC_CH_REVERSE,          /* a = the fused member: its two halves change places */
    GC_CH_PC_DEPOSIT,       /* PC: a = the member, b = the box place (-1 = the first empty one) */
    GC_CH_PC_WITHDRAW,      /* PC: a = the box place */
    GC_CH_PC_SWAP,          /* PC: a = the member, b = the box place */
    GC_CH_PC_MOVE,          /* PC: a, b = two box places */
    GC_CH_PC_RELEASE,       /* PC: a = the box place */
} gc_choice_kind;
enum { GC_SPLIT_NOBODY = -1, GC_SPLIT_SECOND = -2 };
enum { GC_LEAVE_RELEASE = 0, GC_LEAVE_PC = 1 };
/* GC_CH_PICK for a catch with a full party, Classic (Fusion): a = GC_PICK_TO_PC the caught Pokemon goes to the PC; b = GC_LEAVE_PC the member does */
enum { GC_PICK_TO_PC = -2 };

typedef struct {
    uint8_t kind;           /* gc_choice_kind */
    int16_t a, b, c;
} gc_choice;

#define GC_MAX_OPTIONS 8
/* One reward on offer. The rewards themselves are reward-core's (gc/ports.h). */
typedef struct {
    const char *key;        /* upstream's modifierTypes key ("POTION", "RARE_CANDY"...) */
    int16_t arg;            /* the item's parameter (a berry, a stat, a type, a move), -1 = none */
    int8_t tier;            /* ModifierTier, for the ball colour */
    uint8_t target;         /* GC_TARGET_*: what it must be used on */
    double cost;            /* shop items: the price; 0 for a free reward */
    int8_t upgrade_count;   /* ModifierTypeOption.upgradeCount: how many tiers the luck upgrade raised it */
    bool is_purchase;       /* set by SHOP even at price 0; free offers use cost 0 or -1 */
} gc_offer;
/* GC_TARGET_FUSE: the DNA Splicers' party screen (PartyUiMode.SPLICE): two members are picked, the first stays and takes the second's
 * species as its fusion half. Choose it with b = the member that stays and c = the one that goes, both party indices */
enum { GC_TARGET_NONE, GC_TARGET_POKEMON, GC_TARGET_MOVE, GC_TARGET_FUSE };

typedef struct {
    uint8_t kind;           /* gc_screen_kind */
    int8_t slot;            /* COMMAND / SWITCH: the field slot (0 in singles) */
    int8_t party;           /* LEARN_MOVE / EVOLVE: the party index */
    uint16_t move;          /* LEARN_MOVE: the new move */
    uint16_t species;       /* EVOLVE: what it becomes */
    /* COMMAND: which commands are allowed now; a move slot that can't be picked has its reason (an
     * upstream i18n key, e.g. "battle:moveNoPp"; {{moveName}} is the slot's move and
     * {{pokemonNameWithAffix}} the Pokemon) in move_why */
    bool can_ball, can_switch, can_run, can_undo;
    bool can_tera;          /* CommandUiHandler.canTera(): the Terastallize button is offered; tera_type = its type (getTeraType()) */
    int8_t tera_type;
    bool fight_only;        /* a mystery encounter skips to the FIGHT menu (skipToFightInput): the menu cannot be backed out of */
    bool target_ok[4];       /* TARGET: legal single-target choices */
    bool move_ok[4];
    const char *move_why[4];
    bool struggle;          /* every move is unusable: FIGHT with any slot uses Struggle */
    /* SWITCH: which party members can be sent in; can_skip = GC_CH_PICK -1 is allowed */
    bool pick_ok[6];
    bool can_skip;
    bool revival_blessing;     /* SWITCH picker selects fainted party members to revive */
    /* REWARD */
    gc_offer options[GC_MAX_OPTIONS];
    int n_options;
    gc_offer shop[16];
    int n_shop;
    double reroll_cost;     /* < 0: no reroll */
    /* BIOME */
    uint8_t biomes[PR_MAX_BIOME_LINKS];
    int n_biomes;
    /* MYSTERY */
    int8_t mystery_type;         /* MysteryEncounterType 0..30 */
    int8_t mystery_tier;         /* 0 COMMON, 1 GREAT, 2 ULTRA, 3 ROGUE */
    bool option_ok[8];
    /* Mysterious Challengers: the three trainers of its easy, hard and brutal fights (trainer types, -1 = none) and their variants, for the silhouettes */
    int16_t mc_trainer[3];
    int8_t mc_variant[3];
    /* what the encounter's screen needs to word its texts and ask for its picks (gc_mystery_setup_screen): the {{tokens}} the intro, option
     * labels and tooltips use (only the encounters ported with their texts fill them), and for each option what the player picks first:
     * GC_PICK_NONE, a party member (GC_CH_MYSTERY.b) or a party member and then one of its moves, natures or abilities (b and c) */
    pr_msg_arg me_args[12];
    int n_me_args;
    uint8_t option_pick[8];
    /* a stage of the encounter other than its first screen: GC_ME_STAGE_TUTOR (the Bug-Type Superfan's move tutor after the win: options 0..3 are the four moves, gc_superfan_tutor_move, each asks for a
     * party member; option 4 teaches nothing) */
    uint8_t me_stage;
} gc_screen;
/* GC_ME_STAGE_SAFARI: the Safari Zone's minigame (options 0..3 = throw a ball, throw bait, throw mud, run; `slot` = where the cursor starts; the Pokemon is
 * enemy[0]) */
/* GC_ME_STAGE_ABILITY: Clowning Around after the shop (n_options 2: 0 = Yes, which asks for a party member (GC_CH_MYSTERY.b; any Pokemon), 1 = No; me_args "ability", "blacephalonName") */
/* D'Arby the Gambler (gc_darby.c): GC_ME_STAGE_DARBY_SOUL picks one soul of the wager (n_options 1, a party member; me_args "soulsLeft"), GC_ME_STAGE_DARBY_CARD
 * picks the Pokemon played as the card (n_options 1, a party member; me_args "card1".."card6" = his six cards face up, PR_ARG_POKEMON_NAME, and "cardLevel"),
 * GC_ME_STAGE_DARBY_ACCUSE after a lost hand (0 = Accept the Deal, 1 = You Cheated!), GC_ME_STAGE_DARBY_VITAMIN after a Standard win (options 0..5 = the
 * vitamin of HP, Atk, Def, SpAtk, SpDef, Spd, each asks for a party member; me_args "vitaminsLeft"), GC_ME_STAGE_DARBY_RETURN after his rematch is won, one per
 * sealed soul (0 = take it back: with six in the party it asks for the member it replaces, whose held items are dropped; 1 = leave it, gone for the run;
 * me_args "pokemonName" = the soul, PR_ARG_POKEMON_NAME, and "partyFull" 0/1) */
enum { GC_ME_STAGE_FIRST = 0, GC_ME_STAGE_TUTOR = 1, GC_ME_STAGE_SAFARI = 2, GC_ME_STAGE_ABILITY = 3,
       GC_ME_STAGE_DARBY_SOUL = 4, GC_ME_STAGE_DARBY_CARD = 5, GC_ME_STAGE_DARBY_ACCUSE = 6, GC_ME_STAGE_DARBY_VITAMIN = 7,
       GC_ME_STAGE_DARBY_RETURN = 8,
       GC_ME_STAGE_JOBIN_ROUND = 9, GC_ME_STAGE_JOBIN_KEEP = 10, GC_ME_STAGE_JOBIN_CHARCOAL = 11,
       GC_ME_STAGE_TONIO_MENU = 12 };
/* Tonio's Trattoria (gc_tonio.c): the first screen and GC_ME_STAGE_TONIO_MENU (after each meal) both have two options, 0 = a meal for one more Pokemon (asks for a
 * party member; greyed out when nobody can eat or the money is short), 1 = leave; me_args "price" (PR_ARG_MONEY, the fee for one meal) and, on the menu, "fed"
 * (how many have eaten so far). */
/* Jobin's beetle duel (gc_jobin.c): the first screen is 0 Use your own beetle (asks for a party member; greyed out without a pool beetle that is not the species
 * Jobin drew), 1 Borrow one of his, 2 Walk away; me_args "jobinBeetle" (PR_ARG_POKEMON_NAME). GC_ME_STAGE_JOBIN_ROUND is one round: options 0..3 = Horn Lock,
 * Dig In, Flank, Stand Trick; me_args "yourBeetle" and "jobinBeetle" (PR_ARG_POKEMON_NAME), "gripYou", "gripJobin", "suspicion" (0..100) and "telegraph" (the Speed
 * King attack announced for this round: -1 none, 0 Superheated Horn, 1 Thermal Dash, 2 Bubbling Sap). GC_ME_STAGE_JOBIN_KEEP: a beetle he offers (the loan
 * after a win with it, or the shiny one of a clean win): 0 = keep it (with six in the party it asks for the member it replaces), 1 = leave it; me_args "pokemonName",
 * "partyFull", "bonus" (0 the loan, 1 the shiny one) and "variant" (0..2, the shiny one's star). GC_ME_STAGE_JOBIN_CHARCOAL: n_options 1, a party member for the Charcoal. */
enum { GC_JOBIN_OWN = 0, GC_JOBIN_RENTAL = 1, GC_JOBIN_WALK_AWAY = 2 };
int gc_superfan_tutor_move(const gc_run *run, int k);   /* the k-th (0..3) move the Bug-Type Superfan's tutor offers */
enum { GC_PICK_NONE = 0, GC_PICK_MEMBER = 1, GC_PICK_MEMBER_MOVE = 2,
       GC_PICK_MEMBER_NATURE = 3,    /* a party member and then one of the 25 natures (c); gc_training_nature_new marks the ones new to its dex entry */
       GC_PICK_MEMBER_ABILITY = 4,   /* a party member and then one of its abilities (c = the ability slot 0..2); gc_training_abilities lists them */
       GC_PICK_MEMBER_TRADE = 5,     /* GTS: a party member, then one of its three offers (c = 0..2) */
       GC_PICK_MEMBER_ITEM = 6 };    /* a holder, then one of its held items the option takes (c = the position in gc_mystery_held_items: GTS's item trade, Delibird-y) */


/* ---------------------------------------------------------------- the run's state */
/* A Pokemon of the run: battle-core's Pokemon (species, form, level, stats, HP, status, moves and PP,
 * ability, nature, gender, friendship, shiny...) plus what only the run keeps. Party members keep their
 * `b` across battles; its summon and turn data are reset as upstream resets them. */
typedef struct gc_mon {
    pr_pokemon b;
    double exp;                 /* total experience (Pokemon.exp) */
    uint8_t ability_index;      /* 0, 1 or 2 (hidden) */
    uint8_t variant;
    bool pokerus;
    bool pause_evolutions;
    int8_t luck;
    uint8_t pokeball;           /* PokeballType it was caught in */
    int16_t met_wave;           /* -1 for a starter */
    uint8_t trainer_slot;       /* enemies: TrainerSlot */
    bool tera_instant;          /* enemies: the slot a trainer's genAI picked to Terastallize (setRandomTeraModifiers), on top of the config's own */
    int32_t met_level;          /* Pokemon.metLevel: its level when it joined (a catch sets it again) */
    int8_t met_biome;           /* Pokemon.metBiome (BiomeId), -1 for a starter */
    uint16_t met_species;       /* Pokemon.metSpecies */
    uint16_t used_tms[PR_TM_HISTORY_CAPACITY]; /* ordered distinct taught TMs */
    uint16_t n_used_tms;
    uint32_t used_tm_alias;     /* runtime shared-array identity; JSON/save reconstruction separates arrays */
    uint32_t iv_alias;          /* independent runtime IV-array identity; excluded from saves */
    /* b.nature is getNature() for battle/stat callers. Before a Mint it is also
     * the base nature; old saves default has_custom_nature to false. */
    uint8_t base_nature;
    bool has_custom_nature;
    /* What a DNA Splicers fusion keeps of the second member (PlayerPokemon.fuse: fusionShiny, fusionVariant,
     * fusionLuck). The fusion half's luck counts in getLuck(); zero for an unfused Pokemon. Saved in a section
     * of its own, so older saves load with these at zero */
    bool fusion_shiny;
    uint8_t fusion_variant;
    int8_t fusion_luck;
} gc_mon;

/* The player's items and the enemy's: upstream's modifier list entries, by modifierTypes key */
typedef struct {
    const char *key;            /* "LEFTOVERS", "EXP_SHARE", "BERRY"... (a static string) */
    int16_t arg;                /* BerryType, Stat, PokemonType...; -1 = none */
    int32_t stack;
    uint32_t pokemon_id;        /* stable holder ID; 0 maps to wildcard -1 */
    bool detached;             /* battle loot owner 0, distinct from wildcard -1 */
    int32_t virtual_stack;     /* transient battle state; excluded from saves */
    int32_t battle_count;      /* canonical temporary booster lifetime; old saves default 0 */
    bool non_transferable;    /* explicit held-item lock, e.g. final-boss Mini Black Hole */
    uint8_t type_tier;         /* cached ModifierType.tier + 1; 0 absent */
    uint32_t type_ref;         /* transient shared ModifierType reference, excluded from saves */
    uint16_t loot_ref;         /* transient detached-stock identity, excluded from saves */
    bool eviolite_base;        /* transferred Eviolite inherits the base stat-booster clone */
    bool form_inactive;        /* form items default active; legacy saves therefore default false */
} gc_item;
#define GC_MAX_ITEMS (PR_MAX_MODIFIERS + 32) /* staging/validation headroom; battle/reward limit remains explicit */

enum gc_mystery_type {
    GC_ME_MYSTERIOUS_CHALLENGERS = 0, GC_ME_MYSTERIOUS_CHEST, GC_ME_DARK_DEAL, GC_ME_FIGHT_OR_FLIGHT,
    GC_ME_SLUMBERING_SNORLAX, GC_ME_TRAINING_SESSION, GC_ME_DEPARTMENT_STORE_SALE,
    GC_ME_SHADY_VITAMIN_DEALER, GC_ME_FIELD_TRIP, GC_ME_SAFARI_ZONE, GC_ME_LOST_AT_SEA,
    GC_ME_FIERY_FALLOUT, GC_ME_THE_STRONG_STUFF, GC_ME_THE_POKEMON_SALESMAN,
    GC_ME_AN_OFFER_YOU_CANT_REFUSE, GC_ME_DELIBIRDY, GC_ME_ABSOLUTE_AVARICE, GC_ME_A_TRAINERS_TEST,
    GC_ME_TRASH_TO_TREASURE, GC_ME_BERRIES_ABOUND, GC_ME_CLOWNING_AROUND, GC_ME_PART_TIMER,
    GC_ME_DANCING_LESSONS, GC_ME_WEIRD_DREAM, GC_ME_THE_WINSTRATE_CHALLENGE,
    GC_ME_TELEPORTING_HIJINKS, GC_ME_BUG_TYPE_SUPERFAN, GC_ME_FUN_AND_GAMES,
    GC_ME_UNCOMMON_BREED, GC_ME_GLOBAL_TRADE_SYSTEM, GC_ME_THE_EXPERT_POKEMON_BREEDER,
    GC_ME_PILLAR_MEN,   /* custom content only (gc/custom.h, pillar): not an upstream encounter */
    GC_ME_DARBY,        /* D'Arby the Gambler (Soul Poker): custom content only, Bizarre runs, lorenzo's spec */
    GC_ME_JOBIN,        /* Jobin's beetle duel: custom content only, Bizarre runs, lorenzo's spec (2026-11-23) */
    GC_ME_TONIO,        /* Tonio's Trattoria: custom content only, Bizarre runs, lorenzo's spec (2026-12-20) */
    GC_ME_COUNT
};
/* every encounter from here on is lorenzo's own and is offered only when the app's pillar hook says the run is a Bizarre one (gc/custom.h) */
#define GC_ME_UPSTREAM_COUNT GC_ME_PILLAR_MEN
enum gc_mystery_tier { GC_ME_COMMON = 0, GC_ME_GREAT, GC_ME_ULTRA, GC_ME_ROGUE };

#define GC_MAX_MYSTERY_HISTORY 48
typedef struct {
    uint8_t type;                /* MysteryEncounterType */
    uint8_t tier;                /* gc_mystery_tier */
    uint16_t wave;
} gc_mystery_seen;

/* A starter as the starter select screen hands it over (upstream's Starter) */
typedef struct {
    uint16_t species;
    uint8_t form, ability_index, nature;
    bool female, shiny;
    uint8_t variant;
    bool passive, pokerus;
    int8_t tera_type;           /* -1 = the species' first type */
    uint8_t ivs[6];
    uint16_t moves[4];          /* 0 = empty; all 0 = the default moveset (gc_starter_default_moves) */
    char nickname[PR_NICKNAME_BYTES]; /* StarterPreferences.nickname as the select screen hands it over (SelectStarterPhase: starterPokemon.nickname
                                 * = starter.nickname when set); "" = none. Must pass gc_nickname_valid */
} gc_starter;

/* Challenge Mode's thirteen challenges (upstream Challenges, battle-core's CHALLENGES_*), each a value 0 (off) .. its maximum */
#define GC_CHALLENGE_COUNT 13
typedef struct { uint8_t value[GC_CHALLENGE_COUNT]; } gc_challenge_set;

#define GC_MAX_EVENTS 256
#define GC_MAX_UNPORTED (PR_FEAT_COUNT_ + 16)
#define GC_MAX_BATTLE_EVENTS 384
/* Optional caller-owned storage growth. Preserve the `used` event prefix before
 * releasing/moving old_data. On success, return storage/capacity >= required;
 * on failure leave old_data valid. Synchronous, no engine/run reentry. */
typedef bool (*gc_battle_event_reserve_fn)(void *ctx, const pr_event *old_data, int used,
                                         int required, pr_event **storage, int *capacity);
/* The Trainer.getName calls the game makes (gc_run.trainer_names) */
enum {
    GC_TNAME_TITLED,            /* getName(NONE, true): appeared, defeated */
    GC_TNAME_TRAINER,           /* getName(TRAINER): sends out, comes back */
    GC_TNAME_PARTNER,           /* getName(TRAINER_PARTNER): a double's second Pokemon */
    GC_TNAME_SPEAKER,           /* getName(TRAINER, true): the victory dialogue's speaker */
    GC_TNAME_COUNT_
};

/* Read-only FaintPhase provenance for the current battle, copied before the
 * observer's pointers expire. Residual damage never inherits an earlier hit. */
typedef struct {
    bool observed, direct;
    uint8_t remaining, source_side, form;
    uint16_t species, move;
    int wave, turn;
} gc_faint_record;

/* Classic (Fusion): lorenzo's own mode (2026-12-23), a Classic run with free fusions (src/gc_fusion_mode.c). Upstream has none of it.
 * A Pokemon outside the party, in the PC or inside a fusion: what a gc_mon keeps between battles, without its battle state (a gc_mon is 4 KB) */
typedef struct {
    uint32_t id;
    uint16_t species;           /* 0 = an empty place */
    uint16_t fusion_species, met_species;
    uint8_t form, fusion_form;
    int8_t fusion_gender, fusion_ability_index, gender;
    bool fusion_gender_known, shiny, fusion_shiny, passive_flag, pokerus, pause_evolutions, has_custom_nature;
    int32_t level, met_level;
    double exp;
    uint8_t ivs[6], nature, base_nature, ability_index, variant, fusion_variant, friendship, pokeball;
    int16_t custom_passive, custom_ability, fusion_custom_ability, met_wave;
    uint8_t custom_types[2], fusion_custom_types[2];
    int8_t tera_type, luck, fusion_luck, met_biome;
    uint32_t stellar_types_boosted;
    uint16_t moves[4];
    uint8_t pp_used[4], n_moves;
    int8_t pp_up[4];
    int16_t max_pp_override[4];
    char nickname[PR_NICKNAME_BYTES];
    uint16_t n_used_tms, used_tms[PR_TM_HISTORY_CAPACITY];
    /* a second half inside a fusion only */
    uint32_t host;              /* the fused Pokemon's id */
    int32_t host_level;         /* the fused Pokemon's level when they were fused */
    bool reversed;              /* the halves have changed places since */
    /* the fused Pokemon's own moves when they were fused, which an unfuse gives it back in place of the second one's (0 entries: none on record) */
    uint16_t host_moves[4];
    uint8_t host_pp_used[4], host_n_moves;
    int8_t host_pp_up[4];
    int16_t host_max_pp_override[4];
} gc_stored;
#define GC_BOX_SLOTS 30
#define GC_HALF_SLOTS (GC_BOX_SLOTS + 6 + 4)   /* every Pokemon of the box and the party can be a fusion; the rest is for those an encounter took away for a while */
#define GC_BOX_ITEMS 160
/* Classic (Fusion)'s modifiers (the Fusion Modifiers screen, lorenzo 2026-12-28), from Infinite Fusion's options. Each is 0 (off) or 1, the two
 * DEGREEs aside:
 *   WILD_CUSTOM / TRAINER_CUSTOM  a fused wild / trainer Pokemon only comes in a pair that has an Infinite Fusion picture (gc_set_fusion_art)
 *   FUSE_ALL                      every wild Pokemon is met fused (the final boss aside)
 *   NO_REVIVING                   the Hardcore challenge's rules: no revive is offered or works, the heal skips the fainted, and the PC takes none
 *   HARD                          Infinite Fusion's Hard: trainers' Pokemon are 10% higher in level (rounded up)
 *   RANDOM_WILD                   each wild species is always met as one other species, picked for the run among those of a near base stat total
 *   WILD_DEGREE                   how near: 1 .. GC_FM_DEGREE_MAX steps of GC_FM_DEGREE_STEP base stat points (0 while RANDOM_WILD is off)
 *   WILD_LEGENDS                  with RANDOM_WILD: any species may turn into a legendary one. Legendary ones only ever turn into legendary ones
 *   RETIRED_1 / RETIRED_2         were the trainer randomizer and its degree, taken out on lorenzo's word (2026-12-28: trainers' teams are not
 *                                 randomized). Always 0; the places stay so that a save keeps its layout
 *   NO_PC                         there is no PC: it does not open after a new biome and nothing can be sent to it (lorenzo 2026-12-29)
 *   NO_COST_LIMIT                 the starters may cost any number of points (lorenzo 2026-12-29). HARD keeps the limit, so it is 0 then
 * A save keeps the values by these numbers: add new ones at the end. */
enum { GC_FM_WILD_CUSTOM, GC_FM_TRAINER_CUSTOM, GC_FM_FUSE_ALL, GC_FM_NO_REVIVING, GC_FM_HARD,
       GC_FM_RANDOM_WILD, GC_FM_WILD_DEGREE, GC_FM_WILD_LEGENDS, GC_FM_RETIRED_1, GC_FM_RETIRED_2, GC_FM_NO_PC, GC_FM_NO_COST_LIMIT, GC_FM_MOD_COUNT };
#define GC_FM_DEGREE_STEP 25    /* Infinite Fusion's randomness degree: 25 to 500, 50 to begin with */
#define GC_FM_DEGREE_MAX 20
#define GC_FM_DEGREE_DEFAULT 2
typedef struct {
    bool on;
    uint8_t mods[GC_FM_MOD_COUNT];
    gc_stored box[GC_BOX_SLOTS];
    gc_stored half[GC_HALF_SLOTS];
    gc_item items[GC_BOX_ITEMS];   /* held by the Pokemon in the box, by their ids */
    int32_t n_items;
    gc_screen held;             /* the reward screen a fusion left for its moves, shown again as it was (never saved: no save point there) */
} gc_fusion_mode;

typedef struct gc_run {
    int api_version;
    gc_faint_record last_faint[2]; /* most recent actual faint per side; not saved mid-battle */
    gc_system *sys;             /* overall system data across runs (NULL = no system updates) */
    pr_run run;                 /* run-core: mode, seed, wave seed, Phaser.Math.RND */
    gc_challenge_set challenges; /* Challenge Mode's values (gc_run_set_challenges); all 0 in the other modes. run.challenge_flags and the rest are derived from it */
    pr_biome_depths depths;
    int wave, biome;
    int wave_cycle_offset;
    double money;
    int score;
    int trainer_id, secret_id;  /* gameData.trainerId / secretId (shiny checks) */
    uint8_t pokeballs[8];       /* pokeballCounts by PokeballType */
    gc_mon party[6];
    int n_party;
    gc_fusion_mode fm;          /* Classic (Fusion) */
    /* upstream's party order (the party screen's, which switching in battle changes), as indexes into
     * party[]. party[] itself never moves, so an index in an event or a choice always means the same
     * Pokemon */
    int8_t party_order[6];
    gc_item items[GC_MAX_ITEMS];
    int n_items;
    pr_me_save me;              /* mysteryEncounterSaveData spawn state */
    gc_mystery_seen mystery_history[GC_MAX_MYSTERY_HISTORY];
    uint8_t n_mystery_history;
    int8_t mystery_type, mystery_tier; /* selected node; -1 when none is active */
    /* the current battle */
    bool in_battle;
    int battle_type;            /* BattleType */
    bool double_battle;         /* current encounter width, retained across save/load */
    /* the wild battle a mystery encounter starts (battle_type stays WILD here): MysteryEncounter.catchAllowed
     * decides whether a ball may be thrown at it */
    bool me_battle, me_catch_allowed;
    int trainer_type, trainer_variant;   /* -1 = none */
    int16_t trainer_name, trainer_partner_name;   /* run-core's rolled locale name indexes, -1 = none */
    /* Trainer.getName as upstream builds it, by GC_TNAME_*: text with $t(key) where upstream translates
     * (i18next's nesting syntax), e.g. "$t(trainerClasses:aceTrainer) $t(trainersCommon:aceTrainer.male.3)"
     * or "$t(titles:gymLeader) $t(trainerNames:brock)". NULL = no trainer */
    const char *trainer_names[GC_TNAME_COUNT_];
    char battle_seed[17];
    gc_mon enemy[6];
    int n_enemy;
    gc_item enemy_items[GC_MAX_ITEMS];
    int n_enemy_items;
    pr_battle bt;               /* battle-core's scene: field, weather, tags, the turn's commands */
    pr_engine eng;
    gc_screen screen;           /* what gc_run_screen returns */
    uint64_t internal_[8576];   /* game-core's own state (the run's phase queue...): opaque; grew by 1 KB when pr_pokemon gained its nickname (gc_internal holds 9 pr_pokemon, 88 bytes more each) */
    /* the event queue */
    gc_event events[GC_MAX_EVENTS];
    int ev_head, ev_count;
    bool ev_overflow;
    /* Events since the last choice; GC_EV_BATTLE ranges use the read accessor. */
    pr_event battle_events[GC_MAX_BATTLE_EVENTS]; /* default inline store */
    pr_event *battle_event_storage;              /* optional caller-owned store */
    int battle_event_capacity;
    gc_battle_event_reserve_fn battle_event_reserve;
    void *battle_event_reserve_ctx;
    int n_battle_events;
    bool battle_events_overflow;
    /* what the run hit that isn't ported yet: counts by battle-core's unported ids, and game-core's own
     * stand-ins (GC_STUB_*), for the soak runs' report */
    uint32_t unported[GC_MAX_UNPORTED];   /* battle-core's ids, then ai-core's (PR_AI_FEAT_*) */
    uint32_t stubs[16];
    uint32_t run_core_unported[8];      /* run-core's stand-ins, by PR_RUN_UNPORTED_* bit */
    int load_dropped;           /* after gc_run_load: saved values this build couldn't read back (0 normally;
                                 * more when the save comes from a build whose battle structs differ) */
    bool finished;
    uint8_t terminal_result; /* 0 unprocessed, 1 defeat, 2 awarded Classic clear */
    /* A Daily Run whose seed was cleared before (upstream offlineNewClear's localStorage list of cleared seeds, which the app keeps): its win is not a new clear and
     * counts for nothing. Not saved: the app sets it after it starts or loads the run. */
    bool daily_cleared_before;
    /* settings.general.battleStyle: false = SET (the default here), the wild battle's start doesn't ask "Will
     * you switch Pokemon?"; true = SWITCH (upstream's own default), it opens GC_SCREEN_CHECK_SWITCH. A setting
     * of the app's, not run state: it isn't saved and the app sets it again after gc_run_load. Off until the
     * app has the screen */
    bool ask_switch;
} gc_run;

/* Whether the encounter's party screen accepts the member for the option (a member that cannot be picked is shown but not selectable). */
bool gc_mystery_member_ok(const gc_run *run, int option, int idx);
/* GC_PICK_MEMBER_MOVE's second list: whether move slot `slot` of party member `member` can be picked for `option` (Dancing Lessons: the dance moves only) */
bool gc_mystery_move_ok(const gc_run *run, int option, int member, int slot);
/* Source-seeded trainer previews for the three Mysterious Challengers; RNG-pure. */
bool gc_mc_trainers(const gc_run *run,int types[3],int variants[3]);
/* GTS's second pick. Offers use the encounter's seed offset and preserve the run RNG; the returned Pokemon
 * are previews, not party members. Item indexes are in held-item order, not in the run's entire inventory. */
bool gc_gts_trade_options(gc_run *run, int party_idx, gc_mon out[3]);
int gc_gts_held_items(const gc_run *run, int idx, int out[GC_MAX_ITEMS]);
/* GC_PICK_MEMBER_ITEM's second list: the held items of party member `member` that `option` of the encounter takes (GTS: the item trade's, Delibird-y's
 * two item options), as indexes into run->items in the order they are listed; at most `max` (n written). The choice's c is the position in this list. */
int gc_mystery_held_items(const gc_run *run, int option, int member, int *out, int max);
/* Training Session's lists (GC_PICK_MEMBER_NATURE / _ABILITY): whether nature 0..24 is new to the party member's dex entry; the member's ability
 * slots to offer (n of them, at most 3) and whether each is new to its starter; the locale key of a nature ("adamant"). */
bool gc_training_nature_new(const gc_run *run, int member, int nature);
int gc_training_abilities(const gc_run *run, int member, int slots[3], bool is_new[3]);
const char *gc_nature_key(int nature);
int gc_ability_of_slot(const gc_run *run, int member, int slot);

/* game-core's own stand-ins, counted in run->stubs */
enum {
    GC_STUB_ENEMY_MOVESET,      /* run-core has no enemy moveset yet: the last 4 level moves */
    GC_STUB_REWARDS,            /* reward-core couldn't roll a reward screen (it flagged it): the screen is empty */
    GC_STUB_DOUBLE_AS_SINGLE,   /* a double battle roll played as a single battle (M1 rule) */
    GC_STUB_MYSTERY_ENCOUNTER,  /* a mystery encounter roll played as a wild battle */
    GC_STUB_EVOLUTION,          /* an evolution condition other than level (item, friendship...) not checked */
    GC_STUB_UNPORTED_ENEMY,     /* run-core couldn't generate an enemy (a PR_RUN_UNPORTED_* case): a stand-in */
    GC_STUB_TRAINER_REWARDS,    /* a trainer's own rewards (modifierRewardFuncs, voucher) that reward-core has no row for: not given */
    GC_STUB_POST_BATTLE,        /* PostBattle abilities (Pickup, Honey Gather), Pay Day money, lapsing items */
    GC_STUB_TRAINER_TITLE,      /* a trainer's name in a message without its title ("Aaron" for "Ace Trainer
                                 * Aaron"): battle-core's messages take one locale key per argument */
    GC_STUB_REWARD_INPUT,       /* a reward-core input game-core can't give: an item it doesn't know, a learnset too long */
    GC_STUB_REWARD_APPLY,       /* a reward taken without its own effect (not a healing, revive, PP or PP Up item: reward-core applies those) */
    GC_STUB_COUNT_
};
extern const char *const gc_stub_name[GC_STUB_COUNT_];

/* ---------------------------------------------------------------- the calls */
/* A new run in `mode` (GameModes: CLASSIC, ENDLESS, SPLICED_ENDLESS; the others are partly ported) from `seed` (upstream's 24-char
 * run seed; NULL = a new random one from `entropy`). Waits on the STARTERS screen. */
void gc_run_new(gc_run *run, int mode, const char *seed, uint32_t entropy);

/* Challenge Mode (GAME_MODES_CHALLENGE): the player's challenge values, set on the STARTERS screen before gc_run_set_starters. A value above the
 * challenge's maximum (gc_challenge_max) is refused, and so is a challenge this build does not play yet (gc_challenge_played_mask): *why says which.
 * Fills run.has_challenges / challenge_flags / challenge_generation / challenge_type / challenge_fresh_start from the values.
 * Upstream's Challenge Mode lists eleven challenges: Lower Max Starter Cost and Lower Starter Points (ids 2 and 3) are not among them, their maximum here is 0. */
bool gc_run_set_challenges(gc_run *run, const gc_challenge_set *set, const char **why);
int gc_challenge_max(int challenge);                    /* the challenge's highest value (Challenge.maxValue); -1 = no such challenge */
uint32_t gc_challenge_played_mask(void);                /* bit CHALLENGES_* of the challenges the run plays out with every rule ported */
bool gc_challenge_set_valid(const gc_challenge_set *set, const char **why);   /* every value within its maximum (does not look at the played mask) */
/* The challenge rules of the starter select (the screen asks them of the profile before a run exists; `set` is NULL or all 0 outside Challenge Mode).
 *   gc_challenge_starter_cost:   getSpeciesStarterValue (STARTER_COST: Fresh Start ignores the value reduction)
 *   gc_challenge_starter_valid:  checkStarterValidForChallenge (STARTER_CHOICE); soft = also true when an evolution of it is valid
 *   gc_challenge_starter_view:   getStarterData (STARTER_SELECT_MODIFY): what the profile offers for the species under Fresh Start */
double gc_challenge_starter_cost(const gc_system *sys, const gc_challenge_set *set, int species);
bool gc_challenge_starter_valid(const gc_challenge_set *set, int species, int form, bool soft);
typedef struct { uint64_t caught_attr; uint32_t nature_attr, ability_attr, passive_attr, value_reduction; uint8_t egg_moves, ivs[6]; } gc_starter_view;
void gc_challenge_starter_view(const gc_system *sys, const gc_challenge_set *set, int species, gc_starter_view *out);

/* The starter select screen's result: validates the cost budget (gc_starter_budget) and each starter,
 * builds the party, and runs to the first screen. false (and *why, an i18n key or a plain reason) if
 * the list isn't allowed. */
bool gc_run_set_starters(gc_run *run, const gc_starter *starters, int n, const char **why);

/* A Daily Run (GAME_MODES_DAILY): gc_run_new with the seed from gc_daily_seed, then this instead of gc_run_set_starters. It makes the three starters, their
 * held items and the starting items from the seed alone (TitlePhase.initDailyRun) and runs to the first screen of wave 1. Needs run->sys set first (the
 * session counts) and the run's mode GAME_MODES_DAILY. False (with *why) for anything else or when the run cannot be made. */
bool gc_run_start_daily(gc_run *run, const char **why);
/* GameOverPhase.handleGameOver for a Daily Run, at the end of one: a WIN that is the seed's first clear counts gameStats.dailyRunSessionsWon and unlocks DAILY_VICTORY (a Daily win
 * gives no unlocks, ribbons or vouchers). `run->daily_cleared_before` says it was not the first. True when something was counted. */
bool gc_daily_finish(gc_run *run, bool victory);
/* The seed an offline Daily Run uses: btoa(new Date().toISOString().slice(0, 10)), the UTC date as "YYYY-MM-DD" in base 64. out holds 17 bytes. */
void gc_daily_seed(int year, int month, int day, char out[17]);

/* Pokemon.nickname (upstream: PartyUiHandler.processRenameOption sets pokemon.nickname to the rename form's text; the form's input has maxLength 20 and
 * trims what it submits). `text` is UTF-8 and must be what gc_nickname_valid accepts: at most 20 UTF-16 code units (an emoji counts two, as the input's
 * maxLength does), no control characters, valid UTF-8. The caller trims it, as the form does (a nickname keeps the spaces it is given). "" or NULL clears the
 * nickname, which falls back to the species name, as an empty submit does upstream. */
bool gc_nickname_valid(const char *text);
/* Sets (or clears) the nickname of party[idx] (storage index). False, and nothing changed, for a bad index or text. Not an event: the app redraws what it
 * shows (the names read the nickname). It reaches the next save through the nickname section of gc_run_save. */
bool gc_run_set_nickname(gc_run *run, int idx, const char *text);

/* The Summary screen's move page between waves (upstream SummaryUiHandler): gc_run_swap_moves swaps two moves of party[idx] (storage index) with their PP,
 * PP ups and PP caps; gc_run_forget_move removes one (SelectModifierPhase only; the later moves move up, the last slot is emptied, n_moves shrinks) and
 * refuses the last move. False, and nothing changed, for a bad slot or move. Not events: the app redraws what it shows. The moveset is saved with the run. */
bool gc_run_swap_moves(gc_run *run, int idx, int a, int b);
bool gc_run_forget_move(gc_run *run, int idx, int move);

/* The party screen's Swap on Check Team (between waves; upstream PartyUiHandler.swapPartyMembers, isSwappable): gc_party_swappable says whether the member
 * in screen slot `slot` (a party_order position) may change places; gc_run_swap_party swaps two slots in run->party_order (and the battle's party list).
 * When either member is on the field every Pokemon on it is recalled (a GC_EV_RECALL each, on_field cleared) and the next wave sends the new order's
 * first out. False, and nothing changed, for a bad or equal slot or a member that cannot switch. Saved with the run (party_order is). */
bool gc_party_swappable(gc_run *run, int slot);
bool gc_run_swap_party(gc_run *run, int a, int b);

/* The next event to show, oldest first; false when there are none left. */
bool gc_run_next_event(gc_run *run, gc_event *out);

/* Read the complete presentation sequence until the next choice/reset. Default
 * callers still use the inline store. An opt-in growth owner must use this view,
 * keep returned memory alive, and bind again after new/load (not serialized). */
const pr_event *gc_run_battle_event_data(const gc_run *run);
void gc_run_set_battle_event_storage(gc_run *run, gc_battle_event_reserve_fn reserve, void *ctx);

/* What the player must answer now. */
const gc_screen *gc_run_screen(const gc_run *run);

/* Whether the Lock Capsule's lock is on (globalScene.lockModifierTiers): the reward screen's Lock Rarities button shows this, and the
 * Reroll price on the screen already includes it. Switch it with GC_CH_LOCK_RARITIES. */
bool gc_run_lock_rarities(const gc_run *run);

/* The player's answer to the current screen. Runs on to the next screen, queuing events. false (and
 * *why) if the choice isn't legal on this screen. Vitamin purchase exception:
 * pinned upstream may add the item/update stats, then report an error with an
 * empty reason and no payment. That applied purchase also returns false. */
bool gc_run_choose(gc_run *run, const gc_choice *c, const char **why);
/* Full localized arguments, when available, for the last refused choice.
 * Cleared on the next choice; NULL when the reason is plain text/key only. */
const pr_msg *gc_run_refusal_message(const gc_run *run);

/* Saving, at upstream's save point: from GC_EV_SAVE_POINT (the start of an encounter) until the battle's
 * first turn runs, while its first COMMAND screen waits (gc_run_can_save); a mystery encounter has no battle there, so its save is while its first MYSTERY
 * question waits and nothing has been chosen, and a load comes back to that question. The buffer holds everything
 * needed to come back to that screen with the run as it was; gc_run_save returns the bytes written (0 =
 * not allowed now, or the buffer is too small; GC_SAVE_MAX always fits). gc_run_load replaces the whole
 * run and queues the scene's events (WAVE, TRAINER, SUMMON) before the COMMAND screen; false (and *why)
 * for a damaged save or one from a newer format, and the run is left empty then. A save made by another
 * build loads as far as its fields still match (see load_dropped). */
#define GC_SAVE_MAX (512 * 1024)
bool gc_run_can_save(const gc_run *run);
size_t gc_run_save(const gc_run *run, void *buf, size_t cap);
bool gc_run_load(gc_run *run, const void *buf, size_t len, const char **why);

/* ---- starters (upstream's starter select rules) ---- */
/* TM party labels: 0 not able, 1 able, 2 known in the effective moveset.
 * Compatibility uses raw species/form plus fusion, including while transformed. */
int gc_mon_tm_state(const gc_mon *mon, int move);
/* TmModifierType.selectFilter separately excludes permanent known moves. */
bool gc_mon_can_learn_tm(const gc_mon *mon, int move);

/* held items: getMaxStackCount() of `key`/`arg` held by `mon`, and the reward screen's transfer (GC_CH_TRANSFER does it;
 * returns the copies moved, 0 = refused) */
int gc_item_max_held(const gc_run *run, const char *key, int16_t arg, const gc_mon *mon);
/* Source party form-item list, as global inventory indices in source order.
 * Returns the total eligible count, writing at most capacity entries. */
int gc_form_item_options(const gc_run *run, int party, int *indices, int capacity);
/* Toggle one offered global inventory index while SelectModifierPhase waits. */
bool gc_form_item_toggle(gc_run *run, int party, int item, const char **why);
int gc_item_transfer(gc_run *run, int item_idx, int to, int qty);
int gc_item_discard(gc_run *run, int item_idx, int count);

int gc_party_luck(gc_run *run); /* actual allowed living party, clamped by native rules */
/* GC_TARGET_FUSE's party filter (FusePokemonModifierType.selectFilter) for one pick: false for a Pokemon that is already fused, or a
 * fainted one in a Hardcore run. The party screen shows "it won't have any effect" for it */
bool gc_fusion_pickable(const gc_run *run, int party);
/* PlayerPokemon.unfuse() (the party screen's Unsplice): the fusion half is dropped and nothing else comes back: the member that was
 * spliced in stays gone and the held items it brought stay with this one. False when `party` is not a fusion */
bool gc_fusion_unfuse(gc_run *run, int party);
/* What a fusion of party[primary] (stays) with party[donor] (goes) would give, before it is done; the run is not changed */
typedef struct {
    uint16_t fusion_species;
    uint8_t fusion_form;
    int8_t types[2];    /* getTypes(); types[1] = -1 when single-typed */
    uint16_t ability;   /* getAbility(true): the fusion half's, at the second member's ability index */
    uint16_t passive;
    bool has_passive;
} gc_fusion_preview_t;
bool gc_fusion_preview(gc_run *run, int primary, int donor, gc_fusion_preview_t *out);

/* ---- Classic (Fusion) (src/gc_fusion_mode.c) ---- */
bool gc_run_set_fusion_mode(gc_run *run, const char **why);   /* a Classic run on the STARTERS screen becomes one */
/* a modifier's largest value */
int gc_fm_mod_max(int mod);
bool gc_fm_mod_shared(int mod);   /* a modifier a Classic run without the fusions may have too */
/* the run's modifiers, on the STARTERS screen; a Classic (Fusion) run sets them after gc_run_set_fusion_mode. A randomizer that is on needs its degree;
 * one that is off keeps none. A Classic run without the fusions (the app's Classic (Bizarre), lorenzo 2026-12-28) may have only the ones that
 * gc_fm_mod_shared names: nothing about fusion, and no trainer's team is randomized */
bool gc_run_set_fusion_mods(gc_run *run, const uint8_t mods[GC_FM_MOD_COUNT], const char **why);
/* whether Infinite Fusion has a picture of this pair of Pokemon, for the two CUSTOM modifiers. The app sets it from its picture pack; without one they
 * change nothing */
typedef bool (*gc_fusion_art_fn)(int species, int form, int fusion_species, int fusion_form);
void gc_set_fusion_art(gc_fusion_art_fn fn);
/* the Hardcore challenge's revive rules are on: Hardcore itself, or Classic (Fusion)'s No Reviving */
bool gc_run_no_revive(const gc_run *run);
bool gc_run_has_pc(const gc_run *run);          /* a Classic (Fusion) run without NO_PC */
bool gc_run_no_cost_limit(const gc_run *run);   /* NO_COST_LIMIT, and not HARD */
/* What GC_CH_SPLIT brings back: the first half in place of the fusion and the second one, both as they would be (the run is not changed).
 * A fusion that was caught or met as one has no second Pokemon on record: it is made from what the fusion shows */
bool gc_fusion_split_preview(gc_run *run, int member, gc_mon *first, gc_mon *second);
/* A fused member with its halves changed (the preview of GC_CH_REVERSE) */
bool gc_fusion_reverse_preview(gc_run *run, int member, gc_mon *out);
int gc_box_count(const gc_run *run);
bool gc_box_mon(gc_run *run, int slot, gc_mon *out);          /* the Pokemon in a box place as a party member would be; false = empty */
int gc_box_held_items(const gc_run *run, int slot, const gc_item **out, int max);
int gc_starter_budget(int mode);                       /* the cost limit: 10 in Classic, 15 in Endless */
int gc_starter_cost(int species);                      /* base speciesStarterCosts, -1 = not a starter */
void gc_pokerus_starters(uint64_t unix_ms,uint16_t out[3]);
double gc_starter_value(const gc_system *sys, int species); /* cost with value reduction (game-data.ts:2018) */
bool gc_starter_is_available(const gc_system *sys, const gc_starter *starter, double *cost_out, const char **why);
/* The party select's challenge rules for a team (see gc_challenge.c); false with `why` when a member is not allowed or none is valid. */
bool gc_challenge_party_ok(const gc_challenge_set *set, const gc_starter *team, int n, const char **why);
bool gc_starter_is_available_set(const gc_system *sys, const gc_challenge_set *set, const gc_starter *starter, double *cost_out, const char **why);
/* The default moveset: the first four level 1-5 moves (getStarterMoves). Returns how many. */
int gc_starter_default_moves(int species, uint16_t out[4]);
/* Unique native starting-level moves for this form, then unlocked egg moves.
 * Returns -1 if invalid or the caller's buffer is too small; never truncates. */
int gc_starter_moves(const gc_system *sys, int species, int form, uint16_t *out, int cap);
extern const uint16_t gc_default_starters[];           /* defaultStarterSpecies (unlocked in a new save) */
extern const int gc_default_starter_count;

/* ---- helpers the app may use ---- */
/* The line the trainer of this battle says (TrainerConfig dialogue): `kind` 0 = getEncounterMessages, 1 = getVictoryMessages. Upstream picks
 * randSeedItem(messages) under executeWithSeedOffset(wave), so the choice is the wave's and costs the run no roll. The locale key (static
 * storage), or NULL when the trainer says nothing */
const char *gc_trainer_dialogue_key(const gc_run *run, int kind);
const gc_mon *gc_field_mon(const gc_run *run, int side);   /* the Pokemon on the field (singles), or NULL */
double gc_exp_to_next_level(const gc_mon *m);             /* for the EXP bar: exp still needed, 0 at the cap */
double gc_exp_level_fraction(const gc_mon *m);            /* 0..1 of the way through the current level */

/* Developer hook: from wave `min_wave` on, the first plain wave of each run (not a multiple of 10, no earlier encounter of that kind in the run) is mystery encounter
 * `type` (a gc_mystery_type), whatever its own wave window; -1 turns it off (the default). The app sets it from rundriver.txt. Custom runs ignore it. */
/* D'Arby the Gambler's table, for the app's cards (custom content): once the hand is revealed, the party index of the Pokemon the player played and
 * the species and form of his card. False before. It stays readable after the encounter has ended (a straight win can run on to the next wave
 * before the app plays the reveal lines). */
bool gc_darby_table(const gc_run *run, int *party_index, int *species, int *form);
/* D'Arby's rematch (custom content): the current trainer battle is his (his sprite, his name). Saved with the run. */
bool gc_darby_rematch_battle(const gc_run *run);
/* the souls sealed in his chips (0..3), waiting for the rematch */
int gc_darby_sealed(const gc_run *run);
/* Jobin's duel for the app's HUD (custom content): the meters, the beetles and the telegraphed attack now; false when no duel is on. */
typedef struct { int grip_you, grip_jobin, suspicion, telegraph, you_species, you_form, you_shiny, you_variant, jobin_species, you_index /* the party member, -1 a rental */; bool rental; } gc_jobin_view;
bool gc_jobin_view_get(const gc_run *run, gc_jobin_view *v);
/* the current trainer battle is Jobin's team (the fight after he catches you cheating): his sprite and name. Not saved: a save is never made in it. */
bool gc_jobin_punish_battle(const gc_run *run);
void gc_debug_force_mystery(int type, int min_wave);

#endif

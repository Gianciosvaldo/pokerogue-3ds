/*
 * battle_view: the battle screen. Upstream's battle field (arena, Pokemon sprites), the info
 * boxes (src/ui/battle-info/), the message window and the command and fight menus
 * (battle-message-, command- and fight-ui-handler.ts), playing back a list of battle events.
 *
 * The battle logic lives elsewhere (battle-core, driven by the run loop). The caller:
 *   1. bv_begin(): sets up both sides and the arena, shows the screen (ui_set).
 *   2. bv_play(): queues events (messages, damage, faints, summons...); the screen plays them in
 *      order, each one waiting for its animation or message, then calls on_done.
 *   3. bv_ask_command(): shows "What will X do?" with the command and fight menus and calls
 *      back with the player's choice.
 * Events use this header's own bv_event; battle_events.h maps battle-core's events onto them.
 */
#ifndef GM_BATTLE_VIEW_H
#define GM_BATTLE_VIEW_H

#include <stdbool.h>
#include <stdint.h>

#include "me_screen.h"

#ifdef __cplusplus
extern "C" {
#endif

/* the name buffer: a nickname of at most 20 characters is up to 80 bytes of UTF-8 (game-core's PR_NICKNAME_BYTES; battle_events.c checks it) */
#define BV_NAME_BYTES 84
#define BV_PLAYER 0 /* battler index 0 = player's first, 2 = enemy's first (upstream BattlerIndex) */
#define BV_ENEMY 2
#define BV_PLAYER_ALLY 1
#define BV_ENEMY_ALLY 3

/* One Pokemon as the screen shows it. */
typedef struct {
  uint32_t pokemon_id;bool identity_known;
  int species, form;         /* SpeciesId, form index */
  bool female, shiny;
  int variant;               /* 0..2 */
  int fusion_species;        /* the other half of a fused Pokemon (0 = not fused): the sprite is recoloured towards its palette */
  int fusion_form, fusion_gender, fusion_variant;
  bool fusion_shiny;
  int pokeball;              /* stored ball, supplied by the run for the opening throw */
  char name[BV_NAME_BYTES];  /* the name to render (nickname or species name) */
  int level;
  int hp, max_hp;
  int status;                /* StatusEffect (0 = none) */
  int gender;                /* Gender: -1 genderless, 0 male, 1 female */
  int types[3], n_types;     /* PokemonType */
  float exp_ratio;           /* 0..1 of the level's EXP bar */
  int moves[4], pp_left[4], pp_max[4], move_power[4], n_moves;
  bool boss;
  bool terastallized;        /* Pokemon.isTerastallized: the Tera icon sits beside the name (BattleInfo.updateTeraType) */
  int tera_type;             /* getTeraType(), a PokemonType; read only with terastallized */
  int boss_segments;         /* EnemyPokemon.bossSegments: the HP bar's dividers are one fewer */
  int boss_segment_index;    /* bossSegmentIndex: shields still up; the divider s is white while this is >= s */
  int8_t stat_stages[7];     /* ATK DEF SPATK SPDEF SPD ACC EVA */
  bool caught_before;        /* the "owned" ball icon on the enemy's box */
  bool substitute;           /* a Substitute doll stands in front of it (set by the screen as the
                              * doll's animations play; battle_events.c compares it with
                              * battle-core's) */
  bool illusion; /* displayed disguise, retained until its ending is presented */
  bool hidden;               /* out of sight in the air, underground or underwater (upstream's
                              * pokemon.setVisible(false) from a SemiInvulnerableTag); the info
                              * box stays */
  float sprite_scale;        /* getSpriteScale, which uses permanent form keys even after Transform */
} bv_mon;

typedef enum {
  BEV_MESSAGE,     /* text, like a MessagePhase: a = callbackDelay ms (0 = upstream's default:
                    * 1500, or none with a prompt), prompt = wait for a button */
  BEV_INTRO_WILD,  /* the encounter: arenas slide in, then the message. Wild (a = 0, the enemy battler's
                    * Pokemon is on the field): the enemy untints, cries, its info box slides in, and the
                    * message is "a wild X appeared". Trainer (a = 1): nobody on the enemy side yet, and the
                    * message is `text` ("X would like to battle!"); with b = 1 it ends with the slide and shows
                    * no message (the trainer's dialogue and then the message follow as events of their own).
                    * Wild with b = 4: a custom rematch's offer; the enemy comes in as above and the message is `text` */
  BEV_SUMMON,      /* battler sent out (mon = its data); player: text, or "Go! X!" when NULL */
  BEV_WITHDRAW,    /* battler returns to its ball */
  BEV_MOVE_ANIM,   /* an animation (battle_anim.h): b = ba_kind (move, common, charge), a = its id
                    * (MoveId, CommonAnim, ChargeAnim), battler = user, target (-1 = none) */
  BEV_DAMAGE,      /* hit flash and HP bar: battler, a = new hp, b = HitResult (upstream) */
  BEV_HEAL,        /* HP bar up: battler, a = new hp */
  BEV_STATUS,      /* status icon: battler, a = StatusEffect */
  BEV_STAT_STAGES, /* battler, a = stat (1..7, Stat enum), b = stages (+/-) */
  BEV_ABILITY,     /* ability bar: battler, a = AbilityId, b = passive */
  BEV_FAINT,       /* battler faints: cry, sprite drops, info box leaves */
  BEV_EXP,         /* battler (player), a = new exp ratio x 1000, b = new level (0 = same); with `mon`, the HP,
                    * max HP and level after the level up are taken from it */
  BEV_WAIT,        /* a = ms */
  BEV_POKEMON_ANIM,/* PokemonAnimPhase: battler, a = PokemonAnimType (the Substitute doll's
                    * ADD, PRE_MOVE, POST_MOVE, REMOVE), or -1: the doll goes without an animation
                    * (SubstituteTag.onRemove while the Pokemon is in focus) */
  BEV_VISIBLE,     /* battler, a = 0: hide it (SemiInvulnerableTag.onAdd), 1: show it again two
                    * frames later (onRemove); the queue doesn't wait */
  BEV_FORM_CHANGE, /* battler, a = species, b = form (Mega Evolution, Gigantamax, form change); target = 1: QuietFormChangePhase's white
                    * tween (the final boss's Eternamax: white 1 s, shrinks to a point, grows as the new form, fades back, 3.5 s);
                    * mon = an evolution's new look, whichever half of a fusion evolved (NULL: species and form say it all) */
  BEV_MAX_HP,      /* battler, a = new max HP (a form with other base stats); the HP follows in a heal or damage event */
  BEV_CATCH,       /* AttemptCapturePhase's animation on the enemy battler: the ball (a = PokeballType 0..4) is thrown, takes
                    * the Pokemon in, bounces and shakes b times. caught: the ball locks and the event ends with the Pokemon
                    * inside, for the messages and the enemy's withdraw that follow (the ball fades at that withdraw). Not
                    * caught: the ball breaks free after the shakes, the Pokemon is back whole and the ball fades */
  BEV_TRANSFORM,   /* mon = temporary display; a = play Transform sound (Imposter) */
  BEV_ILLUSION,    /* PR_DEV_ILLUSION: mon = the new look, name and types when a disguise starts or ends; a = play the
                    * Transform sound (breakIllusion plays it, setIllusion doesn't) */
  BEV_IVS,        /* ScanIvsPhase: stats[0..5] IVs, stats[6..11] starter IVs; A/B closes */
  BEV_LEVEL_UP,    /* LevelUpPhase.showLevelUpMessages: the fanfare and `text` ("X grew to Lv. N!") with a prompt, then
                    * promptLevelUpStats: the stat window with the gains (stats[6..11] - stats[0..5]), A, the totals, A */
  BEV_FIELD_SWAP, /* ToggleDoublePosition: player slots 0 and 1 exchange places */
  BEV_DIALOGUE,    /* ui.showDialogue (a trainer or the final boss): `text` is the line with its "$" pages and @c{expression} markers (up to
                    * BV_DIALOGUE_TEXT bytes), `name` the speaker's name for the name box, `atlas` the gfx.pak key of the portrait
                    * that slides in beside it (upstream's CharSprite, with the field darkened for the talk) or NULL for a
                    * dialogue with the name box alone. A button for each page; the portrait goes out and the field clears when
                    * the last page is read */
  BEV_TRAINER_SHOW,/* TrainerVictoryPhase's showEnemyTrainer: the defeated trainer slides back onto the enemy platform (750 ms) */
  BEV_BOSS_SHIELD, /* battler, a = bossSegmentIndex after a hit broke a shield: the HP bar's dividers above it stay white, the ones
                    * at or below it go dark (EnemyBattleInfo.updateBossSegmentDividers; upstream does it as the damage is dealt,
                    * before the bar moves, so this event comes before the hit's BEV_DAMAGE) */
  BEV_SHINY_SPARKLE, /* native ShinySparklePhase: battler, one-second phase; variant from the displayed Pokemon */
  BEV_DOUBLES,     /* initFinalBossPhaseTwo's ToggleDoublePositionPhase(true): the player's side goes to two columns. The lead steps
                    * to the left over 500 ms (setFieldPosition(LEFT, 500)) and both player info boxes take their doubles places;
                    * the ally the next BEV_SUMMON sends out stands to its right. The foe is not moved: the one boss stays where
                    * it was, in the single layout. Nothing happens on a screen that already shows two player columns */
  BEV_TERA,        /* TeraPhase.end: battler, a = the PokemonType it is now Terastallized as, or -1 when it is not any more. The Tera icon
                    * appears beside the name (BattleInfo.updateTeraType) */
  BEV_MUSIC,       /* the music hook (bv_set_music_hook) is called with a: 0 = fadeOutBgm(2000) (initFinalBossPhaseTwo, before the first
                    * stage's dialogue), 1 = playBgm() for what the field now shows (QuietFormChangePhase.end of the final boss: the
                    * Eternamax music). Does nothing without a hook; the queue does not wait */
  BEV_DREAM_ADD,   /* Weird Dream: one party member's transformation, to be played by BEV_DREAM_PLAY. mon = the new Pokemon; a = the old species,
                    * b = its form, c = its looks as GC_EV_DREAM's hp (female, shiny, variant, then a fusion half's species, form, gender, shiny, variant).
                    * Takes no time */
  BEV_DREAM_PLAY,  /* the dream background and the transformations of every BEV_DREAM_ADD since the last play (doPokemonTransformationSequence,
                    * three centred back to back or three side by side), until all have finished; the background then fades away while the next
                    * events go on */
  BEV_PLAYER_CENTRE, /* ToggleDoublePositionPhase's setFieldPosition in a double: a = 1: the player's only Pokemon able to fight goes to the centre
                    * over 500 ms (FieldPosition.CENTER, Sine.easeOut) and its info box becomes the single battle's (setMini(false), setOffset(false):
                    * at once); a = 0: it takes its column again (LEFT) when a partner is back. b = 1: at once, with no slide (SummonPhase.summon
                    * places a Pokemon as it is sent out). The foes are not moved. Nothing happens on a screen that is already there. After a faint
                    * it comes after the events of the turn it ends: lorenzo wants the lone Pokemon to stay where it is until the turn is over
                    * (upstream moves it right after the faint) */
  BEV_HEAVEN,      /* Pucci's stand (lorenzo's JoJo content, PR_EV_MADE_IN_HEAVEN): a = 1 C-Moon (his first faint), 2 Made in Heaven (his
                    * second). He slides back in with the C-Moon sprite (images/trainer/custom/<id>_cmoon; Made in Heaven: <id>_heaven from the fade on; without the file his
                    * sprite stays), speaks his line in the name box. Made in Heaven: the introduction, then the field fades to the space arena while
                    * his sprite becomes Made in Heaven, then "MADE IN HEAVEN" in a box of its own */
  BEV_WORLD,       /* DIO's stand (lorenzo's JoJo content, PR_EV_THE_WORLD): a = 1 time stops: his second sprite (images/trainer/custom/<id>_world,
                    * else his own) slides in beside his Pokemon, "THE WORLD!", a circle of inverted colour grows from him over the field with
                    * coloured fringes, then the field drains to a grey blue; a = 0 time moves again: "Time has begun to move again.", he slides
                    * out while the colour comes back. Only the background, the platforms and the player's side are touched: DIO, his
                    * Pokemon, the move animations and the boxes keep their colours */
  BEV_PERFECT,     /* Kars's Perfect Being (lorenzo's JoJo content, PR_EV_PERFECT_BEING): a = 1 the faint that leaves his last Pokemon: his
                    * second sprite (images/trainer/custom/<id>_perfect, else his own) slides in beside his Pokemon like DIO's and stays,
                    * then "<trainer> has become the Ultimate Life Form!", "Physical attacks will have no effect!", "Special attacks will do half damage!"; a = 2 a physical move did nothing to the Pokemon at battler:
                    * "<it>'s flesh flowed aside like water!", "The attack did nothing!"; a = 3 a special move's damage was halved:
                    * "<it>'s perfect body softened the blow!". When the defeated trainer comes back, it is with that sprite. */
  BEV_OVER_HEAVEN, /* DIO Over Heaven (lorenzo's JoJo content, PR_EV_OVER_HEAVEN): the side's second faint turns the single fight into a double.
                    * He slides back onto his platform (750 ms), says bv_setup.trainer_line2 in his name box, slides back out (750 ms), and the
                    * foe's side goes to two columns, so the two Pokemon the next summons send out stand LEFT and RIGHT as in a double */
  BEV_JOBIN_FAINT, /* Jobin's duel (bv_jobin_*): the beetle whose Grip ran out faints as a Pokemon does (cry, then the faint sound while it sinks below
                    * the drum over 500 ms), after its Grip bar has finished moving; a = 0 the player's beetle, 1 his. It stays gone until the duel ends */
} bev_type;
/* BEV_ABILITY's a for Made in Heaven (battle-core's PR_ABILITY_SHOW_MADE_IN_HEAVEN): a red box at the top left of the top screen in
 * place of the ability bar */
#define BV_ABILITY_MADE_IN_HEAVEN 0xFFFE
#define BV_DIALOGUE_TEXT 2048

typedef struct {
  bev_type type;
  int8_t battler, target;
  int a, b;
  int c;                     /* BEV_FORM_CHANGE: the gender + 2 when the change brings one (-1 genderless .. 1 female), 0 = as it was:
                              * a Ditto whose transform ends takes its own gender back */
  const char* text;          /* BEV_MESSAGE, BEV_SUMMON: the text (already translated) */
  const char* name;          /* BEV_DIALOGUE: the speaker's name (already translated) */
  const char* atlas;         /* BEV_DIALOGUE: the portrait's gfx.pak key ("images/character/rival_f"), NULL = none */
  bool prompt;               /* BEV_MESSAGE: wait for a button */
  bool caught;               /* BEV_CATCH: the ball holds (b is then 3: a catch always passes the three shake checks) */
  const bv_mon* mon;         /* BEV_SUMMON */
  const int* stats;          /* BEV_LEVEL_UP: the six permanent stats before, then after */
} bv_event;

/* The player's command (upstream Command enum: FIGHT 0, BALL 1, POKEMON 2, RUN 3). */
typedef struct {
  int command;
  int move_slot;  /* FIGHT: 0..3 */
  int tera;       /* FIGHT: 1 = Terastallize this turn (the Tera button, then a move; upstream's Command.TERA) */
} bv_command;

typedef struct {
  int biome;             /* BiomeId (arena images) */
  bool doubles;
  bv_mon player_ally,enemy_ally;
  bool player_ally_present;
  bool player_centred;   /* a doubles encounter in which only one of the player's Pokemon can fight: it stands in the centre with the single
                          * battle's info box from the start (upstream's EncounterPhase pushes ToggleDoublePositionPhase(true) only with two
                          * allowed; a Pokemon's field position starts as CENTER). The foes are in two columns as in any double */
  bv_mon player, enemy;  /* the first Pokemon of each side (singles); enemy.species 0 = nobody */
  bool trainer;          /* trainer sprites appear during the encounter intro */
  bool player_female;    /* avatar; defaults to the current app's male player */
  char trainer_keys[2][64]; /* gfx.pak atlas keys, optional partner */
  char trainer_name[48];  /* BEV_HEAVEN's name box (a JoJo trainer's name), "" = none */
  char trainer_line2[160]; /* BEV_OVER_HEAVEN's line (a JoJo trainer's cc_jojo_char.line2), "" = none */
  int heaven;             /* a battle reloaded after BEV_HEAVEN: the stage it had reached (1 C-Moon sprite, 2 also the space arena), 0 = none */
  bool player_present;   /* the player's lead is already out (it stays out between wild waves): its sprite
                          * and info box are there from the start, with no summon. Its platform stays too: only the enemy side
                          * slides in (upstream's NextEncounterPhase / NewBiomeEncounterPhase; the player's platform slides in
                          * only when a run begins, EncounterPhase) */
  bool next_encounter;   /* the next wave of the same biome with the lead out, on the same screen with no fade: the old enemy
                          * platform slides out to the right as the new one slides in from the left (NextEncounterPhase) */
} bv_setup;

/* The biome the screen shows now (the last bv_begin's), -1 before the first. */
int bv_biome(void);
/* Whether the player's side stands in the centre column, the single battle's layout, in a double (bv_setup.player_centred, BEV_PLAYER_CENTRE). */
bool bv_player_centred(void);
/* Whether the screen is a double battle's now (begun as one, or turned into one by the final boss' second phase). */
bool bv_doubles(void);
/* A wild fight an encounter turns into a double (Fiery Fallout's two Volcarona) begins in the scene the encounter was shown in, which was made
 * single: both sides go to two columns before the summons that follow (player_centred: only one of the player's Pokemon can fight, as
 * bv_setup.player_centred says). A screen that is a double already, or not begun, is left as it is. */
void bv_make_double(bool player_centred);

/* One of the foe's items as the bottom screen's item bar shows it: a frame of the "items" atlas and the stack count. */
/* Who holds a foe item in a double battle (lorenzo, 2026-12-02: "the smallest pokemon sprite available"): that Pokemon's party icon, beside the
 * item's. species 0 = nobody (a token, or a single battle). */
typedef struct {
  int species, form, gender, variant;
  bool shiny;
  int fusion_species, fusion_form, fusion_gender, fusion_variant;
  bool fusion_shiny;
} bv_holder;
typedef struct {
  const char* icon;
  int count;
  const char* name; /* English name and brief effect text for the item window (static storage; desc may be NULL) */
  const char* desc;
  bv_holder holder; /* the foe bar in doubles: the foe holding it */
} bv_item;
#define BV_MAX_FOE_ITEMS 36

/* What the command menu allows (game-core's COMMAND screen). A command that is off, or a move that can't be
 * used, plays the error sound; an unusable move shows its reason (an upstream message) instead. */
typedef struct {
  bool can_ball, can_switch, can_run, can_undo;
  int command_slot; /* native player field index 0 or 1 */
  int party_luck; /* actual allowed party luck, 0..14 */
  bool move_ok[4];
  const char* move_why[4];   /* the reason text for each move that is not ok (already translated), or NULL; the strings
                              * stay the caller's and must live until the command is answered */
  bool can_tera;             /* the Tera button is offered (game-core's screen.can_tera: Tera Orb, under the arena limit, not Mega/Max) */
  int tera_type;             /* the button's type (PokemonType); only read with can_tera */
  bool struggle;             /* every move is unusable: FIGHT goes straight to Struggle (move slot 0) */
  /* START on the command menu (ui-inputs.ts buttonMenu: UiMode.COMMAND opens the menu overlay). Called with the argument of
   * bv_ask_command; NULL = START does nothing. The fight menu is a mode of its own upstream and does not open it. */
  void (*on_menu)(void* arg);
  /* The enemy side's items (its Pokemon's held items and its tokens): shown on the bottom screen while the command and fight
   * menus are up, where upstream's enemy ModifierBar would crowd the top screen. Copied. */
  const bv_item* foe_items;
  int n_foe_items;
  /* The player's own items that no Pokemon holds (Mega Bracelet, Dynamax Band, Tera Orb...): the other item bar (L and R switch).
   * Copied. */
  const bv_item* key_items;
  int n_key_items;
  /* The party tray beside the command window: one Poke Ball per party slot, 6 slots. */
  bool has_party_balls;
  uint8_t party_balls[6]; /* BV_BALL_* */
} bv_command_opts;
enum { BV_BALL_EMPTY, BV_BALL_ALIVE, BV_BALL_FAINTED };

/* The summary screen over the battle asks for an item's description in the message window (name with its stack, effect text); NULL
 * clears it. Shown only while no command is being asked. */
void bv_set_info(const char* name, const char* desc);

void bv_begin(const bv_setup* setup);

/* A mystery encounter's intro sprites (upstream's MysteryEncounterIntroVisuals), standing on the enemy platform and sliding in with it; places as
 * me_flow_intro_sprites gives them (a 320 wide field, feet at y 164). Call after bv_begin, which clears them. The next bv_begin removes them. */
void bv_me_intro(const me_intro_sprite* sprites, int n);
/* D'Arby's table (custom encounter): deal = he slides off and a face-down card lies on each platform over `mine` (the player's Pokemon played,
 * drawn from the back) and `his` (his card's Pokemon); reveal(0 player, 1 his) fades that card; clear = cards and Pokemon gone, he slides back */
void bv_darby_deal(const bv_mon* mine, const bv_mon* his);
void bv_darby_reveal(int k);
void bv_darby_clear(void);
bool bv_darby_table(void);
/* Jobin's duel (custom encounter): the drum instead of the platforms with `mine` (the player's beetle, from the back) and `his`, both Grip bars and the
 * Suspicion bar (percent, 0..100); set eases the bars to new values; end clears it all (the Speed King has no sprite: lorenzo 2026-11-23) */
void bv_jobin_start(const bv_mon* mine, const bv_mon* his, int grip_you, int grip_him, int susp);
void bv_jobin_set(int grip_you, int grip_him, int susp);
void bv_jobin_end(void);
bool bv_jobin_on(void);
/* Queues events (copied; text is copied too) and plays them; on_done runs after the last one. */
void bv_play(const bv_event* ev, int n, void (*on_done)(void* arg), void* arg);
/* where BEV_MUSIC goes (the app's music is not the view's): a is the event's a */
void bv_set_music_hook(void (*hook)(int a));
/* The game-speed key's hook (Y on the battle screen; without one the key does nothing). step true moves the game to the next speed; either way it
 * answers the locale key of the speed now in force ("settings:gameSpeedFast"), which the bottom screen shows. */
void bv_set_speed_hook(const char* (*hook)(bool step));
/* The clock the Pokemon sprites' frame loop reads, in ms at 1x whatever the game speed (ui_real_now): upstream's game speed does not touch a Phaser
 * animation, so a sprite changes frame every 100 ms of real time at Slow, Normal, Fast and Turbo alike. NULL (the default) reads ui_now. */
void bv_set_real_clock(float (*clock)(void));
bool bv_playing(void);
/* opts NULL = everything allowed. */
void bv_set_item_bars(const bv_item *foe,int n_foe,const bv_item *keys,int n_keys,int luck);
/* The run's wave, biome name and money, already in words ("Grassy Field", "₽1,234"), for the HUD row at the top of the bottom screen (it also
 * shows the luck bv_set_item_bars was given). wave 0 hides the row: a battle outside a run, which is what bv_begin starts from. Copied. */
void bv_set_hud(int wave, const char* biome, const char* money);
/* The panel the bottom screen's Field view draws (field_panel.c's fp_draw: the arena's weather, terrain and tags); NULL = nothing. */
void bv_set_field_view(void (*draw)(void));
/* a tap on that panel (physical px) while the command or the fight menu is up; true = it was the panel's (NULL = no taps) */
void bv_set_field_touch(bool (*touch)(float x, float y));
/* Settings' options (game_settings.h): the HP bar's and the EXP bar's tween lengths in ms (each function takes the length upstream would use and returns
 * the one at the chosen speed: 0 at Skip) and whether a move's animation plays (false: none does). NULL = upstream's defaults. */
void bv_set_options(float (*hp_ms)(float), float (*exp_ms)(float), bool (*move_anims)(void));
/* Settings' Type Icons (game_settings.h): whether the type icons are drawn on the info boxes. NULL = they are, as upstream always shows them. */
void bv_set_type_icons(bool (*shown)(void));

/* The zoom the field is drawn at (about (160, 132), in field coordinates) right now: what main.c's clip for a move's background needs to find a field rectangle
 * on the screen (battle_anim.h: ba_set_clip). 1 when the field is not zoomed. */
float bv_field_zoom(void);
void bv_ask_command(const bv_command_opts* opts, void (*on_command)(bv_command c, void* arg), void* arg);

/* Jobin's duel (lorenzo 2026-11-23: "the standard battle screen, where horn lock dig in flank and stand trick substitute the 4 moves of the pokemon"):
 * the fight menu, opened at once (there is no command menu), with these four names in the move cells and each one's text where a move's description
 * is. No type, category, PP, power or accuracy (the duel's moves have none). A takes the move under the cursor (one that is not ok plays the error
 * sound), B does nothing. Strings are copied. */
typedef struct {
  const char* name[4];
  const char* desc[4];
  bool ok[4];
} bv_duel_moves;
void bv_ask_duel_move(const bv_duel_moves* moves, void (*on_pick)(int move, void* arg), void* arg);

/* The target of a single-target move in a double (upstream's TargetSelectUiHandler). The pointed Pokemon flashes on the field (alpha 1 to
 * 0.25 and back, 450 ms each way, 150 ms rest) and its info box bobs 1 px; the D-pad moves between the targets by where they stand (UP to the
 * foes, DOWN to the player's side, LEFT / RIGHT inside a side), A picks, B goes back (field -1). The cursor starts on the foe the same slot
 * picked last turn, else on the first foe (upstream's resetCursor: a new wave, a Pokemon just sent out or an ally picked last turn start fresh).
 * The bottom screen shows the four places as tiles: a tap points at a tile, a tap on the pointed one picks it; "A: choose" / "B: back" are
 * tappable. */
typedef struct {
  bool ok[4];          /* field index (BattlerIndex 0..3) the move can be aimed at */
  int slot;            /* the attacker's field index, 0 or 1 */
  const char* title;   /* the move's name for the bottom screen's heading (copied), NULL = none */
} bv_target_opts;
void bv_ask_target(const bv_target_opts* opts, void (*on_target)(int field, void* arg), void* arg);
/* The screen's current view of a side's Pokemon (after the events played so far). */
bv_mon* bv_mon_of(int battler);
/* A fusion's chosen design changed (fusion_design.h): load that pair's sprites on the field again */
void bv_fusion_design_changed(int head, int body);

/* px lower a JoJo trainer sprite (its id) is drawn: a few of lorenzo's sprites are a little taller than 99 px (0 for the rest) */
int jojo_sprite_sink(const char* id);

#ifdef __cplusplus
}
#endif
#endif

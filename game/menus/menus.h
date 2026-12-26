/*
 * Menu screens of the PokeRogue 3DS port (game/menus/, the second screens
 * thread): party, summary, reward select, starter select, learn move and the
 * next-biome choice. Ports of upstream's src/ui/handlers/ (party-ui-handler.ts and co.).
 *
 * The screens don't read battle-core or game-core state. The caller fills the
 * plain display structs below and gets choices back through callbacks, like
 * upstream's selectCallback. Each screen is a single instance (upstream's
 * handlers are too): open it, feed it buttons, update and draw it each frame
 * until its callback says it closed.
 *
 * Drawing uses upstream's 320x180 canvas coordinates; see mui.h.
 */
#ifndef MENUS_H
#define MENUS_H

#include <stdbool.h>
#include <stdint.h>

#include "mui.h"

/* A Pokemon's displayed name: a nickname of at most 20 characters is up to 80 bytes of UTF-8 (a fusion's blended species name is shorter); game-core's
 * PR_NICKNAME_BYTES is the same number (party_screen.c checks it) */
#define MENU_NAME_BYTES 84

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------ display data */

/* upstream StatusEffect */
enum { MS_NONE, MS_POISON, MS_TOXIC, MS_PARALYSIS, MS_SLEEP, MS_FREEZE, MS_BURN, MS_FAINT };
/* upstream Gender */
enum { MG_GENDERLESS = -1, MG_MALE = 0, MG_FEMALE = 1 };

#define MENU_MAX_ITEMS 24

typedef struct {
  char name[40];          /* modifier type name, e.g. "Leftovers" */
  const char* icon;       /* frame in the "items" atlas, e.g. "leftovers" (may be NULL) */
  uint16_t count, max;    /* stack count and its maximum */
  bool transferable;
  int16_t src;            /* the caller's own index for the item (the run's item list), -1 = none */
  const char* desc;       /* its effect text for the item window (static storage, may be NULL) */
} menu_held_item;

typedef struct {
  uint16_t id;            /* MoveId */
  uint8_t pp_used, pp_max;
  bool has_type;          /* pokemon.getMoveType() differs from the move's own type (Hidden Power, -ate abilities...) */
  int8_t type;            /* PokemonType when has_type */
} menu_move;

#define MENU_MAX_FORM_ITEMS 2048
typedef struct {
  const char* name;
  int inventory_index;
  bool active;
} menu_form_item;

/* One party member, as the menus show it. */
typedef struct {
  uint16_t species;       /* SpeciesId */
  uint8_t form;           /* formIndex */
  int8_t gender;          /* MG_* */
  bool shiny;
  uint8_t variant;        /* 0..2 */
  bool fusion;
  uint16_t fusion_species;
  uint8_t fusion_form;
  int8_t fusion_gender;
  bool fusion_shiny;
  uint8_t fusion_variant;
  /* A past team (the Hall of Fame, lorenzo 2026-12-26): the fusion is drawn with the Infinite Fusion picture `design_tag` (fusion_design.h's fdes_snapshot) stood for
   * when the team won, not with the pair's choice as it is now. Zero: the pair's current choice, as everywhere else. */
  bool design_fixed;
  uint32_t design_tag;

  char name[MENU_NAME_BYTES]; /* getNameToRender(): nickname or species name */
  uint32_t level;
  uint32_t hp, max_hp;
  uint8_t status;         /* MS_* (the non-volatile status; 0 = none) */

  menu_move moves[4];
  uint8_t nmoves;
  menu_held_item items[MENU_MAX_ITEMS];
  uint8_t nitems;
  /* Separate from the sorted/truncated summary held-items row. */
  const menu_form_item* form_items;
  int nform_items;

  bool has_evolutions;    /* shows "Pause Evolution" (either fused species evolving counts) */
  bool pause_evolutions;
  bool allowed_in_battle; /* challenge rules (FilterChallengeLegal); true outside challenges */
  uint8_t tm_state;       /* TM_MODIFIER mode: 0 not able, 1 able, 2 learned */
  /* REMEMBER_MOVE_MODIFIER mode: the relearnable moves (getLearnableLevelMoves) */
  /* Full core bound is 160 level rows + 322 TMs + 4 egg moves. */
  uint16_t relearn[512];
  uint32_t relearn_level[512]; /* level learned, 0 = TM/egg source */
  uint16_t nrelearn;

  /* ---- summary screen ---- */
  int8_t types[2];        /* getTypes (no tera, no third type); types[1] = -1 when single-typed */
  uint16_t ability, passive; /* AbilityId (getAbility(true), getPassiveAbility) */
  bool has_passive;
  uint8_t nature;         /* Nature */
  uint32_t stats[6];      /* getStat, in PERMANENT_STATS order (stats[0] unused: hp/max_hp) */
  uint8_t ivs[6];
  bool show_battle_stages; /* active party member: show current stages beside base stats */
  int8_t stat_stages[7]; /* ATK DEF SPATK SPDEF SPD ACC EVA */
  uint32_t exp, next_lv_exp; /* exp and getLevelTotalExp(level + 1) - exp (0 at the level cap) */
  float exp_ratio;        /* levelExp / getLevelRelExp(level + 1), 0 at the level cap */
  uint8_t pokeball;       /* PokeballType */
  uint8_t friendship;
  uint8_t luck;           /* getLuck() */
  bool pokerus;
  bool champion;          /* classic wins for both root species (champion ribbon) */
  int8_t tera_type;       /* shown when show_tera (the Terastallize achievement is unlocked) */
  bool show_tera;
  int16_t met_biome;      /* BiomeId, -1 = unknown ("apparently met") */
  uint32_t met_level;
  uint16_t met_wave; /* met_wave 0 = unknown */
  /* starter data of the root species */
  uint16_t candy_count;
  uint16_t starter_friendship, friendship_cap; /* getStarterValueFriendshipCap */
  uint32_t candy_colors[2]; /* getStarterColors: candy and overlay tints, 0xRRGGBB */
} menu_mon;

/* ------------------------------------------------------------ party screen */

/* upstream PartyUiMode */
typedef enum {
  PARTY_SWITCH, PARTY_FAINT_SWITCH, PARTY_POST_BATTLE_SWITCH, PARTY_REVIVAL_BLESSING, PARTY_MODIFIER,
  PARTY_MOVE_MODIFIER, PARTY_TM_MODIFIER, PARTY_REMEMBER_MOVE_MODIFIER, PARTY_MODIFIER_TRANSFER, PARTY_SPLICE,
  PARTY_RELEASE, PARTY_CHECK, PARTY_SELECT, PARTY_DISCARD,
} party_mode;

/* upstream PartyOption */
enum {
  PO_CANCEL = -1, PO_SEND_OUT, PO_PASS_BATON, PO_REVIVE, PO_APPLY, PO_TEACH, PO_TRANSFER, PO_SUMMARY, PO_POKEDEX,
  PO_UNPAUSE_EVOLUTION, PO_SPLICE, PO_UNSPLICE, PO_RELEASE, PO_RENAME, PO_SELECT, PO_DISCARD, PO_SWITCH,
  PO_DESIGN, /* the port's own (lorenzo 2026-12-23): which Infinite Fusion picture a fusion is drawn with */
  PO_FUSE, PO_UNFUSE, PO_REVERSE, /* the port's own: Classic (Fusion)'s free fusions */
  PO_SCROLL_UP = 1000, PO_SCROLL_DOWN = 1001, PO_FORM_CHANGE_ITEM = 2000, PO_MOVE_1 = 3000, PO_MOVE_2, PO_MOVE_3,
  PO_MOVE_4, PO_ALL = 4000,
};

/* A filter returns NULL when the Pokemon (or its move) may be picked, else the
 * message to show (upstream PokemonSelectFilter / PokemonMoveSelectFilter). */
typedef const char* (*party_filter)(void* ctx, int slot);
typedef const char* (*party_move_filter)(void* ctx, int slot, int move_index);

typedef struct party_events {
  /* A pick (upstream PartySelectCallback). slot 0..5, or 6 with PO_CANCEL
   * when the player backs out. For PO_MOVE_1..4 the move index is
   * option - PO_MOVE_1; in REMEMBER_MOVE_MODIFIER option is the index into
   * relearn[]. The screen stays open; the caller closes it (party_close) or
   * leaves it open for another pick, like upstream. */
  void (*on_select)(void* ctx, int slot, int option);
  /* MODIFIER_TRANSFER: move `count` of held item `item` from `from` to `to`
   * (upstream PartyModifierTransferSelectCallback). The caller updates the
   * party data and calls party_refresh. */
  void (*on_transfer)(void* ctx, int from, int item, int count, int to);
  /* DISCARD: throw away `count` of held item `item` (-1 = all items). */
  void (*on_discard)(void* ctx, int slot, int item, int count);
  /* RELEASE confirmed (any mode that offers it): remove the member. The caller
   * removes it from its party, then calls party_refresh. */
  void (*on_release)(void* ctx, int slot);
  /* Pause/unpause evolutions was toggled. */
  void (*on_pause_evolution)(void* ctx, int slot, bool paused);
  /* SUMMARY picked: the caller shows the summary screen and calls
   * party_resume when it closes (menus' own summary_open does). NULL = the
   * option is hidden. */
  void (*on_summary)(void* ctx, int slot);
  void* ctx;
  void (*on_form_item)(void* ctx, int slot, int inventory_index);
  /* RENAME picked (upstream's processRenameOption; the option is in every mode's common options, after Summary): the caller shows the text entry
   * and calls party_resume when it closes, after party_refresh when the name changed. NULL = the option is hidden. */
  void (*on_rename)(void* ctx, int slot);
  /* CHECK, Swap (upstream PartyOption.SWITCH, 1.12.3.0: "swap party order"): the option is shown after Summary when the party has two members (both
   * hooks are required in CHECK). can_swap says whether the member in `slot` may change places (isSwappable). on_switch(from, to) asks the caller to swap
   * the two members in the run's party order (only after can_swap said yes for both); the screen then swaps its own two entries and the selection ends
   * with the cursor on `to`. */
  bool (*can_swap)(void* ctx, int slot);
  void (*on_switch)(void* ctx, int from, int to);
  /* DESIGN (the port's own, after Rename): shown for a member can_design says yes to, a fusion with more than one Infinite Fusion picture. The caller
   * shows the picker and calls party_resume when it closes. NULL = the option is hidden. */
  bool (*can_design)(void* ctx, int slot);
  void (*on_design)(void* ctx, int slot);
  /* Classic (Fusion) (the port's own), CHECK in the reward phase: FUSE for a member that is no fusion, UNFUSE and REVERSE for one that is. The caller asks
   * what is left to ask over this screen; backing out ends with party_resume, a choice with party_close. NULL = the options are hidden. */
  void (*on_fusion_op)(void* ctx, int slot, int option);
} party_events;

typedef struct {
  party_mode mode;
  int field_index;          /* which active Pokemon is switching (SWITCH) */
  int battler_count;        /* 1 singles, 2 doubles (getBattlerCount) */
  bool double_battle;
  int max_level;            /* getMaxExpLevel(): levels at or above it show red */
  party_filter filter;      /* NULL = FilterAll */
  party_move_filter move_filter; /* NULL = FilterAllMoves */
  uint16_t tm_move;         /* TM_MODIFIER: the move (for the "Able"/"Learned" labels see menu_mon.tm_state) */
  bool show_move_pp;        /* MOVE_MODIFIER: "Tackle 35/35" */
  bool baton_item;          /* the switching Pokemon holds a Baton (SwitchEffectTransferModifier) */
  bool baton_pass_move;     /* FAINT_SWITCH after a successful Baton Pass */
  bool prefer_baton_pass;   /* settings.general.preferBatonPass */
  bool hardcore;            /* HARDCORE challenge: fainted members only offer release */
  bool in_reward_phase;     /* CHECK opened from the reward screen: offers Release (and Unsplice) */
  int initial_cursor;
  bool preserve_roster;     /* host does not implement releasing/unsplicing here */
  bool allow_unsplice;      /* ...but it does unsplice: a fused member gets the Unsplice option in SPLICE and (reward) CHECK anyway */
} party_args;

void party_open(const party_args* args, const menu_mon* party, int n, const party_events* ev);
/* The caller changed the party (release, item transfer, heal...): redraw from it. */
void party_refresh(const menu_mon* party, int n);
/* Show a message in the party's box (upstream partyUiHandler.showText), e.g.
 * "It won't have any effect." after an APPLY; prompt waits for A. */
void party_show_text(const char* text, bool prompt);
void party_resume(void);   /* back from a screen opened on top (summary) */
void party_close(void);
bool party_active(void);
bool party_input(mui_button b);
/* A tap at canvas (x, y) (the bottom screen's canvas: its physical y less 30): a slot is selected and opened as ACTION does, a row of the
 * options window picks it, the Cancel and Transfer / Discard buttons act at once, a tap outside the options window is CANCEL, and a message
 * waiting for a button takes it as ACTION. Not for the quantity of a transferred item (LEFT / RIGHT). True when it did something. */
bool party_touch(float x, float y);
void party_update(float dt_ms);
void party_draw(void);

/* ------------------------------------------------------------ summary screen */

/* upstream SummaryUiMode and Page */
typedef enum { SUMMARY_DEFAULT, SUMMARY_LEARN_MOVE } summary_mode;
typedef enum { SUMMARY_PROFILE, SUMMARY_STATS, SUMMARY_MOVES } summary_page;

typedef struct {
  /* DEFAULT: the player backed out (selectCallback(-1)). The screen is
   * closed; go back to the party screen (party_resume) or the message box. */
  void (*on_close)(void* ctx);
  /* DEFAULT: the player swapped two moves of party member `slot`. The screen
   * already shows them swapped; the caller swaps its own moveset. */
  void (*on_move_swap)(void* ctx, int slot, int a, int b);
  /* LEARN_MOVE (moveSelectFunction): 0..3 = forget that move, 4 = give up on
   * the new move. The screen stays open; the caller closes it (summary_close)
   * when the learn-move phase moves on, like upstream. */
  void (*on_move_select)(void* ctx, int cursor);
  void* ctx;
  /* DEFAULT, Stats page: the held item the cursor is on has its description open (name with stack, effect text), or NULL, NULL: it
   * closed. The caller shows it where it has room (the message window on the other screen). Optional. */
  void (*on_item_info)(void* ctx, const char* name, const char* desc);
  /* DEFAULT, Moves page, only with summary_args.in_reward_phase: the player chose Forget Move on move `idx` of party member `slot` and said yes. The
   * screen already shows the later moves one row up and a blank last row; the caller removes the move from its own moveset. Optional. */
  void (*on_move_forget)(void* ctx, int slot, int idx);
} summary_events;

typedef struct {
  summary_mode mode;
  summary_page page;           /* DEFAULT: the page to open on */
  const menu_mon* party;       /* the member shown is party[index] */
  int n, index;
  bool from_party;             /* opened from the party screen: UP/DOWN go through the party */
  uint16_t new_move;           /* LEARN_MOVE: the move to learn */
  int8_t new_move_type;        /* its getMoveType, -1 = the move's own type */
  const char* trainer_name;    /* OT (loggedInUser.username; NULL = "Unknown") */
  const char* trainer_id;      /* gameData.trainerId as text */
  bool player_female;          /* OT colour */
  bool in_reward_phase;        /* the current phase is SelectModifierPhase: A on a move offers Forget Move too (a Pokemon with one move left refuses it) */
} summary_args;

void summary_open(const summary_args* args, const summary_events* ev);
void summary_close(void);
bool summary_active(void);
bool summary_input(mui_button b);
/* A tap at (x, y) in the screen's canvas coordinates: on a held item (Stats page) it opens the item window (a second tap on the same item,
 * or a tap anywhere else, closes it). True when it did something. */
bool summary_touch(float x, float y);
void summary_update(float dt_ms);
void summary_draw(void);

/* Helper to parse active unit's Shiny Tier (0 = None, 1 = Yellow, 2 = Blue, 3 = Red) */
int summary_mon_shiny_tier(const menu_mon* m, int* fusion_tier);
const char* summary_shiny_tier_name(int tier);

/* ------------------------------------------------------------ learn move */

/* The learn-move dialog (upstream LearnMovePhase's messages, confirm boxes and
 * the summary in LEARN_MOVE mode). The host shows the text in its message box
 * (battle or evolution scene) and the yes/no box; this runs the sequence. */
typedef void (*menu_cb)(void* ctx);
typedef struct {
  /* ui.showText: text may hold "$" page breaks and upstream's @d{ms} / @s{sound}
   * tags. With prompt, wait for A before calling done. */
  void (*show_text)(void* host, const char* text, bool prompt, menu_cb done, void* done_ctx);
  /* UiMode.CONFIRM (mui_confirm does it) */
  void (*confirm)(void* host, menu_cb yes, menu_cb no, void* cb_ctx);
  /* The answer (game-core's GC_CH_FORGET): the slot the move goes into
   * (0..3; a free slot when the moveset has room), or -1 = not learned. The
   * host changes the moveset, then the dialog shows "learned" and calls on_end. */
  void (*on_result)(void* host, int slot);
  void (*on_end)(void* host);  /* the phase ends (after the last message) */
  void* host;
} learn_move_host;

typedef struct {
  const menu_mon* party;  /* the summary pages through nothing else: only party[index] is shown */
  int n, index;
  uint16_t move;
  const char* pokemon_name; /* getPokemonNameWithAffix (party members: the name) */
  bool level_move_confirmation; /* settings.general.levelMoveConfirmation (default true) */
  const char* trainer_name;
  const char* trainer_id;
  bool player_female;
} learn_move_args;

void learn_move_start(const learn_move_args* args, const learn_move_host* host);

/* ------------------------------------------------------------ sprites */

/* A Pokemon's battle sprite (front or back; upstream getSpriteKey: forms,
 * female sprites, shiny and variant colours) and its animation. A fusion
 * (menu_mon.fusion) is the base species' sprite with its colours moved towards
 * the fusion half's palette (source/fusion_palette.c, upstream updateFusionPalette), unless the optional pack of Infinite Fusion's own
 * sprites (menus/ifpak.h) has that pair: then that picture is drawn. */
#define MENU_SPRITE_MAX_FRAMES 400
typedef struct {
  rr_atlas* atlas;
  const rr_frame* frames[MENU_SPRITE_MAX_FRAMES]; /* 0001.png, 0002.png... in order */
  int n;
  bool mirror; /* draw it flipped left to right: the back view of an Infinite Fusion sprite, which only has a front (menus/ifpak.h) */
  bool design; /* an Infinite Fusion picture: finer pixels than PokeRogue's sheets, so the battle screen draws it 1:1 */
} menu_sprite;
bool menu_sprite_load(menu_sprite* s, const menu_mon* m, bool back);
/* One design of an Infinite Fusion picture (menus/ifpak.h) for this fusion, in its shiny colours when a half is shiny, whatever the player chose: the design picker (source/fusion_design_screen.c) */
bool menu_sprite_load_design(menu_sprite* s, const menu_mon* m, int design);
/* PokeRogue's own sprite, whatever the player chose: the same picker */
bool menu_sprite_load_own(menu_sprite* s, const menu_mon* m, bool back);
void menu_sprite_free(menu_sprite* s);
/* Settings > Sprite Set: when `on` says so, sprites loaded from then are upstream's experimental (animated) sheets where it has them. NULL: never */
void menu_sprite_set_experimental(bool (*on)(void));
/* The frame `ms` into the animation (upstream: 10 frames a second, looping). */
const rr_frame* menu_sprite_frame(const menu_sprite* s, uint32_t ms);
/* That frame standing on (x, feet): the lowest row the whole animation draws is there, as in battle. At its own size, made smaller only when its picture is
 * taller than max_h; the colour multiplied in. False with no frame. */
bool menu_sprite_stand(const menu_sprite* s, uint32_t ms, float x, float feet, float max_h, rr_color tint);
/* The same drawn `scale` times its size (a pixel stays a block of pixels: 1.5 and 2.0 look best), made smaller only when what it draws would be taller than
 * max_h (the picture's own rows, not its empty margin). The Hall of Fame's team. */
bool menu_sprite_stand_scaled(const menu_sprite* s, uint32_t ms, float x, float feet, float scale, float max_h, rr_color tint);

/* ------------------------------------------------------------ names */

const char* menu_move_name(uint16_t id);
/* The form key of a species' form ("mega-x"), "" for the normal one */
const char* menu_form_key(uint16_t species, int form);
/* The Pokemon's cry sound key (without "audio/"), e.g. "cry/257". */
void menu_cry_key(const menu_mon* m, char* out, size_t n);

/* ------------------------------------------------------------ icons */

/* Draws a Pokemon's party icon (upstream addPokemonIcon; fusions show the top
 * half of one icon over the bottom half of the other). ox/oy as in upstream:
 * x is the icon's centre when ox = 0.5; oy 0.5 centres it vertically. */
void menu_draw_icon(const menu_mon* m, float x, float y, float ox, float oy);
/* The same scaled around its origin (upstream draws the save slots' icons at 0.75). */
void menu_draw_icon_scaled(const menu_mon* m, float x, float y, float ox, float oy, float scale);
/* The same with a tint (RR_RGBA(255, 255, 255, a) draws it at alpha a: the starter select greys what the budget can't pay for). */
void menu_draw_icon_tinted(const menu_mon* m, float x, float y, float ox, float oy, float scale, rr_color tint);

/* ------------------------------------------------------------ biome map choice */

#define BIOME_MAP_MAX_OPTIONS 8

typedef struct {
  /* Option selected (0..n_biomes-1). Selection is mandatory (no cancel). */
  void (*on_select)(void* ctx, int option);
  void* ctx;
} biome_map_events;

typedef struct {
  const uint8_t* biomes; /* BiomeId list (from gc_screen.biomes) */
  int n_biomes;
} biome_map_args;

void biome_map_open(const biome_map_args* args, const biome_map_events* ev);
void biome_map_close(void);
bool biome_map_active(void);
bool biome_map_input(mui_button b);
void biome_map_update(float dt_ms);
void biome_map_draw(void);
/* The same list on the bottom screen (canvas origin (0, 30)), and a tap there: (x, y) in that canvas; true when it chose a row */
void biome_map_draw_bottom(void);
bool biome_map_touch(float x, float y);

/* ------------------------------------------------------------ shop & reward select UI */

#include "shop_ui.h"
#include "starter.h"

#ifdef __cplusplus
}
#endif
#endif

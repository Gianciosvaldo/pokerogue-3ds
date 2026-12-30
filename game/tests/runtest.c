/* runtest: the app's run driver (run_screen.c) over the real game-core run, on the host.
 *
 *   build/runtest [runs] [first]      N seeded runs (default 20), starting at run number `first`
 *
 * The battle screen and the menus are replaced by a fake that keeps a model of what the real screen would show
 * (who is out, their HP and level) and checks every screen event against it; the fake player answers each
 * screen at random. A run ends at the game over (or the clear), the driver starts the next one.
 *
 * It fails (exit 1) when the driver or the converter breaks the model (a summon over a Pokemon already out, a
 * hit on nobody, an HP over the maximum...), when the screen shown at a COMMAND screen is not the battle game-core
 * has, when the driver gets stuck or can't find a switch-in Pokemon, or when a run makes no progress.
 *
 *   RUNTEST_SAVE=1       the runs save into slot 0 (in a temporary folder) at their save points. Fails when a first command
 *                        is asked before the run was written, when a write fails, or when what the slot holds is not the run.
 *   RUNTEST_SAVE=resume  the same, and every 4th save point the run is dropped and continued from its slot (rs_resume, as
 *                        the title's Continue does): the loaded run must be the one that was saved, and the fake screen must
 *                        then agree with it at the next command.
 *   RUNTEST_SAVE=quit    the same, and at every 7th command (and every 7th reward screen) the player presses START: the in-run menu's
 *                        Save and Quit is answered Yes (the run is dropped and continued from its slot, which must hold the save of
 *                        the battle's start: the run that comes back is the slot's) or backed out of (the run goes on), alternately.
 *                        Fails when the menu is not offered, is told another turn than the battle's, or the driver goes on after a quit.
 *   RUNTEST_ME=cycle     every run is given one upstream mystery encounter, from wave 3 on (the developer hook), a different one each run
 *                        (RUNTEST_ME=<number>: that one every run). With
 *                        RUNTEST_SAVE the first question of an encounter is a save point like a battle's first command (the run must be in
 *                        its slot before the question is answered, and the slot must hold it), and with =resume every 4th save point is
 *                        dropped and continued from the slot, the question included. Fails when too few kinds of encounter were saved.
 * The music is the app's own (bgm.c, bgm_choose.c, bgm_player.c) over a fake DSP (snd_fake.c). The runs fail when a track is started
 * while a battle animation plays (the SD card reads would stall it), when a scene starts with other music than upstream's
 * Battle.getBgmOverride gives (checked against bgm_choose, not the app's own scene code), when a command is asked with other music
 * playing (a trainer's battle music must have replaced its encounter music by then), when a trainer's reward screen is not under its
 * victory music, or when the music does not fade at the end of a run.
 *
 *   RUNTEST_CUSTOM=1     the runs are custom runs (task C10): saved into the custom slot, with the rematch hooks, over a real custom store, profile
 *                        transactions and system data in a temporary folder; every defeat is committed as the app does (a Nemesis when the
 *                        faint hook named the finisher). The fake player answers the offer at random. RUNTEST_CUSTOM=strong: once a
 *                        Nemesis is remembered the party is level 100 and healed at every command until wave 36 (so the runs reach the
 *                        rematch windows), then it is left at 1 HP. Fails when an offer is left unanswered, a rematch is paid other
 *                        than once, a voucher is not a claim, or the roster stops validating. With RUNTEST_SAVE=resume the custom
 *                        slot is dropped and continued from as well.
 *   RUNTEST_SYS=1        the runs have system data (gc_run.sys), as the app gives them: a new save's (the nine default starters),
 *                        and every run starts with a team the starter select would offer. RUNTEST_SYS=all: every starter unlocked.
 *                        The system data lives across the runs (what one catches the next one can pick), and with RUNTEST_SAVE
 *                        each save point serializes it and loads it back: the copy must be byte for byte the same.
 *   RUNTEST_EGGS=N       (with RUNTEST_SYS) every run starts with N eggs due on the first three waves (1, 2, 3, 1, 2, 3, ...), and RUNTEST_EGG_SKIP=0|1|2
 *                        (Never, Ask, Always; Ask when not given) is the Egg Skip setting: one egg plays its own hatch, two or more on a wave ask (Ask), go
 *                        to the Egg Summary (Always) or play each (Never); every hatch is shown once, and the prompts and the summaries are counted. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "gc/data.h"
#include "egsummary_screen.h"
#include "game_settings.h"
#include "gc/reward.h"
#include "../../game-core/src/internal.h"   /* gc_mon_recalc, for the strong party of RUNTEST_CUSTOM=strong */
#include "starter_data.h"
#include "events_host.h"
#include "battle_view.h"
#include "gm_item_ui.h"
#include "achv_toast.h"
#include "ball_menu.h"
#include "combat_observer.h"
#include "custom_run.h"
#include "custom_store.h"
#include "profile_tx.h"
#include "system_data.h"
#include "bgm.h"
#include "bgm_choose.h"
#include "i18n.h"
#include "party_fake.h"
#include "fusion_ops.h"
#include "fusion_preview.h"
#include "pc_screen.h"
#include "party_screen.h"
#include "pr_data.h"
#include "pr_enums.h"
#include "reward_host.h"
#include "run_history.h"
#include "run_menu.h"
#include "run_saves.h"
#include "run_screen.h"
#include "field_panel.h"
#include "save.h"
#include "snd_fake.h"
#include "ui.h"
#include "ui_widgets.h"

/* The render-specific hatch test checks animation; this driver resumes after it. */
static int n_egg_each, n_egg_summary, n_egg_summary_hatches, n_egg_pops;
static bool g_anims_released;   /* the Egg Summary is opened over the battle only after the move animation sheets were given back (run_screen.c eh_summary) */
static int egg_given;     /* RUNTEST_EGGS (give_eggs, below) */
static bool eggs_enabled;
static void give_eggs(void);
/* the wave of a run an egg thing happened on: the flow asks once, shows the summary once, and plays the rest one at a time only after a No */
static void bad(const char* fmt, ...);
typedef struct { int run, wave; } egg_key;
static egg_key egg_asked = {-1, -1}, egg_no = {-1, -1}, egg_each = {-1, -1}, egg_summed = {-1, -1};
static bool egg_same(const egg_key* k) { return k->run == rs_stats_get()->runs && k->wave == rs_run()->wave; }
static void egg_mark(egg_key* k) { k->run = rs_stats_get()->runs; k->wave = rs_run()->wave; }
void egg_hatch_open(const gc_event *e,void (*done)(void *),void *arg) {
  if(e->a<=0||e->a>GC_MAX_SPECIES_ID)abort();
  if (gset_egg_skip() != GSET_EGG_NEVER && egg_same(&egg_each) && !egg_same(&egg_no)) bad("two hatches of one wave played one at a time with no No to the summary");
  if (egg_same(&egg_summed)) bad("a hatch played after its wave's summary");
  egg_mark(&egg_each);
  n_egg_each++;
  if(done)done(arg);
}
/* RUNTEST_EGGS: the Egg Summary (egsummary_screen_test checks what it draws): the flow gives it every hatch of the wave, over the battle screen, and goes on when it leaves */
static int egg_summary_block_ms, n_egg_oh, n_egg_prompts, n_egg_yes;
void egsummary_screen_open(const egsummary_args* a) {
  if (!a->overlay) { fprintf(stderr, "the Egg Summary was not put over the battle screen\n"); abort(); }
  if (a->n < 2 || !a->hatches || !a->on_exit) { fprintf(stderr, "the Egg Summary was opened with %d hatches\n", a->n); abort(); }
  for (int i = 0; i < a->n; i++)
    if (a->hatches[i].species <= 0 || a->hatches[i].species > GC_MAX_SPECIES_ID || a->hatches[i].tier < 0 || a->hatches[i].tier > 3) { fprintf(stderr, "hatch %d of the Egg Summary has species %d tier %d\n", i, a->hatches[i].species, a->hatches[i].tier); abort(); }
  if (egg_same(&egg_summed) || egg_same(&egg_each)) bad("a summary on a wave that had a summary or a hatch one at a time already");
  int distinct = 0;
  for (int i = 1; i < a->n; i++) distinct |= a->hatches[i].species != a->hatches[0].species;
  if (!distinct) bad("every hatch of a summary is species %d (a wave's eggs differ)", a->hatches[0].species);
  egg_mark(&egg_summed);
  if (!g_anims_released) bad("the Egg Summary opened with the move animation sheets still in texture memory");
  g_anims_released = false;
  egg_summary_block_ms = a->block_ms;
  n_egg_summary++;
  n_egg_summary_hatches += a->n;
  a->on_exit(a->arg);
}
/* the Egg Summary leaves through ui_pop_then (a UI_FADE screen is gone only at the fade's black point, and the driver must go on after that, not before: ui_stack_test
 * runs the real ui.c on it): here it is gone at once */
void ui_pop_then(void (*after)(void*), void* arg) {
  n_egg_pops++;
  if (after) after(arg);
}

/* ------------------------------------------------------------------ the fake world */

static uint32_t rs32 = 1;
static uint32_t rnd(uint32_t n) {
  rs32 ^= rs32 << 13;
  rs32 ^= rs32 >> 17;
  rs32 ^= rs32 << 5;
  return n ? rs32 % n : 0;
}

static struct {
  bv_mon mon[4];
  bool present[4];
  bool fainted_shown[4];  /* fainted and not replaced yet: its data is still on the screen (an ability bar can still name it) */
  bool begun;
  int biome;
  /* pending continuations (each is one thing the real UI would be waiting on) */
  void (*play_done)(void*);
  void* play_arg;
  bool playing;
  void (*on_command)(bv_command, void*);
  void* command_arg;
  bv_command_opts opts;
  bool asking;
  void (*opt_done)(int, void*);
  void* opt_arg;
  int opt_n;
  char opt_label[40][72];
  int refused_streak;
  bool opt_cancel;
  void (*target_done)(int, void*); /* bv_ask_target: the battle screen's own target choice */
  void* target_arg;
  bv_target_opts target;
  void (*confirm_done)(int, void*);
  void* confirm_arg;
  void (*party_pick)(int, int, void*);
  void* party_arg;
  bool rel_open;          /* the full-party release list (menus' party.c, through party_fake.c) is open */
  const pr_battle* party_bt;
  ps_mode party_mode;
  void (*ball_pick)(int, void*);
  void* ball_arg;
  const int* ball_counts;
  int ball_counts_copy[BALL_TYPES];
  /* saving (RUNTEST_SAVE) */
  int expected_saves;     /* save points whose first command (or an encounter's first question) was asked, not counting a run that was just loaded */
  int save_points;        /* the same, to pick the ones to resume from */
  bool resume_now;        /* drop the run and continue it from its slot (the main loop does it) */
  bool resumed;           /* the run was just loaded: its save point is the file it came from */
  bool sp_open;           /* this battle's first command was already asked (it is asked again after a refusal) */
  /* the in-run menu (RUNTEST_SAVE=quit) */
  int menu_asks;          /* commands and reward screens that could have opened it */
  bool menu_try;          /* press START at the next step */
  bool quit_now;          /* Save and Quit was answered Yes: the main loop drops the run and continues it from its slot */
  char last_text[160];    /* the last text the screen wrote (message, send-out, intro, talk): what the Yes / No of a CheckSwitchPhase opens under */
  bool centred;           /* the player's side stands in the centre column of a double (bv_setup.player_centred, BEV_PLAYER_CENTRE) */
  bool doubles;           /* the scene is a double (bv_setup.doubles, or the final boss' second phase: BEV_DOUBLES) */
} W;
static int n_centred_scenes, n_centre_events, n_centre_back_events, n_centred_commands;

/* the reward / shop screen, the biome map and the party screen in item mode (the app's own, on the stack, are not built here) */
static struct {
  bool shop, biome;
  shop_ui_args shop_args;
  gc_screen screen;
  shop_ui_events shop_ev;
  biome_map_events biome_ev;
  int n_biomes;
  void (*item_pick)(int slot, int move_slot, void* arg);
  void* item_arg;
  bool item_move, item_memory;
  void (*menu)(void* arg);   /* rh_set_menu: START on the reward screen */
  void* menu_arg;
} X;
/* Manage Items: the transfer screen's callbacks while it is open, and what went through */
static struct {
  void (*move)(int, int, int, void*);
  void (*done)(void*);
  void* arg;
} MI;
static int n_manage, n_transfers, n_transfer_copies, n_transfer_refused, n_discards;
static bool scanner_fixture;
static int n_scanner_yes, n_scanner_no, n_scanner_windows;
/* RUNTEST_SAFARI (with RUNTEST_SCANNER): the Safari Zone is forced from wave 5, and the scanner is offered for each Pokemon it summons, once */
static bool safari_forced;
static int n_safari_yes, n_safari_no, n_safari_keys, n_safari_windows, n_safari_rng_checks;
static struct { uint32_t id; int wave, remaining; } safari_keys[4096];
static bool safari_rng_pending;                 /* a Safari scan question was answered and the four actions have not been reached yet */
static pr_rng safari_rng_run, safari_rng_battle; /* the run's streams when the question was asked */
extern bool (*me_fake_before_open)(void);
static int n_intro_foe0_down;   /* loaded wild doubles that began with only the second foe standing */
static int n_me_saves, n_me_resumes;   /* save points that were an encounter's first question, and the ones the run was continued from */
static int n_tonio_questions, n_tonio_menus, n_tonio_fed_seen, n_tonio_survived, n_tonio_fainted;   /* RUNTEST_TONIO */
static uint64_t me_types_saved, me_types_resumed;   /* which encounters (a bit each) those were */
static bool me_cycle;   /* RUNTEST_ME=cycle: every run is given one upstream encounter from wave 3 on, a different one each run */
static int me_fixed = -1;   /* RUNTEST_ME=<number>: the same one every run */
static int n_shops, n_maps, n_item_opens, n_seamless, n_level_ups, n_level_windows, n_foe_bars, n_foe_hidden, n_foe_benched, n_foe_named_bars, n_key_bars, n_trays, n_fainted_balls, n_reordered_trays;
static bool save_on, resume_on, quit_on;
static int n_menu_opened, n_menu_yes, n_menu_no, n_quit_callbacks;
/* RUNTEST_CUSTOM */
static bool custom_on, custom_strong;
static unsigned vouchers0;
static struct {
  int commits, nemeses, store_refused, no_finisher;
  int refusal[CC_REFUSE_COUNT_];
} CU;
static int n_resumes;

static int check_form_events;
static int n_teras_shown, n_teras_cleared;   /* Tera icons the screen was told to show, and to take away */
static int n_boss_foes, n_boss_shields;   /* boss enemies the screen was shown (a wave's own, or a trainer's sent out) and the shield breaks it was told */
static int violations, n_scenes, n_ask, n_dialogs, n_options, n_party_opens, n_balls, n_party_full_swaps;
static int n_talk_enc, n_talk_win, n_talk_portrait, n_trainer_show;
static int n_dreams, n_dream_pairs, dream_pending;   /* Weird Dream: dreams played, pairs in them, pairs handed over and not played yet */
static int n_mystery_trainer_scenes;
static int n_darby_rematches;   /* scenes of D'Arby's rematch (sealed souls) */
static int n_me_scenes, n_me_intro_calls;   /* the encounter waves' scenes, and the intro sprites they were given (bv_me_intro) */
static bool me_scene_open;
static int n_jojo_intro, n_jojo_talk;   /* RUNTEST_CUSTOM: JoJo trainers' intros and iconic lines */
/* RUNTEST_CUSTOM: the rematch offer's intro shows the Nemesis asking (the screen's enemy is its species), and after the answer the screen shows
 * the run's enemy: the Nemesis stayed (accepted and built) or it went back and the wave's own came out (declined or refused) */
static int n_offer_intros, n_offer_kept, n_offer_swapped;
static uint32_t offer_results;    /* rematch results the roster had when the offer's intro played */
static int offer_shown;          /* the species the offer's intro put on the enemy side until the first command after the answer (0 = none) */
static bool offer_withdrawn;     /* ... and whether it went back to its ball in between */
static int n_throw_ev, n_caught_ev, n_broke_ev, n_bv_farewell, n_real_releases, n_list_backs, n_rel_checked, n_decl_checked, n_rel_replaced;
static int n_rematch_cmds;   /* RUNTEST_CUSTOM: commands asked against a rematch enemy: the menu must not offer Run (it cannot be run from or caught) */

/* A full-party catch: the party as the question "release one?" found it, and the Pokemon about to be caught */
static struct {
  bool armed;
  int n, releases0, kept0;
  uint32_t id[6];
  int species[6];
  uint32_t caught_id;
  int caught_species;
  int pick;               /* the place in the party the player picked in the release list (-1: none yet) */
} REL;

extern int gc_evolution_moves(const gc_mon *m, uint16_t *out, int max);

/* An evolution prompt: party member, species before, target species, the moves it knew, the player's answer */
static struct {
  bool armed;
  int party_idx;
  int species_before;
  int fusion_before;   /* the fusion half's species (0: not fused): a fused member evolves either half */
  int species_target;
  int n_moves_before;
  uint16_t moves_before[4];
  int choice;
} EVO;
/* After an accepted evolution: the new species' evolution moves the party member did not know (game-core skips the known ones and the
 * unimplemented ones). Each must be learned straight away (room in the moveset) or offered in the learn dialog (a full moveset). */
static struct {
  bool pending;
  int party_idx;
  int n_moves_before;
  int n;
  uint16_t move[16];
  bool offered[16];
} EVM;
static int n_evo_checked, n_cancel_checked, n_evo_moves_checked, n_evo_fusion, n_evo_half_shown;

static char first_violation[300];

static void bad(const char* fmt, ...);
#define BAD(...) bad(__VA_ARGS__)

/* The four actions are about to be answered: whatever the question and its window did in between (a Yes, a No, a window), the streams are as they were. */
static void safari_actions_reached(void) {
  if (!safari_rng_pending) return;
  safari_rng_pending = false;
  n_safari_rng_checks++;
  const gc_run* r = rs_run();
  if (memcmp(&safari_rng_run, &r->run.rng, sizeof safari_rng_run) || memcmp(&safari_rng_battle, &r->bt.battle_rng, sizeof safari_rng_battle))
    BAD("the Safari Zone's IV scanner question advanced an RNG stream");
}

static int verbose_bad;
static char trail[120][80];
static int trail_n;
static void trail_add(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(trail[trail_n++ % 120], 80, fmt, ap);
  va_end(ap);
}
static void bad(const char* fmt, ...) {
  char msg[260];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof msg, fmt, ap);
  va_end(ap);
  char full[300];
  snprintf(full, sizeof full, "run %d wave %d: %s", rs_stats_get()->runs, rs_run()->wave, msg);
  if (!violations++) snprintf(first_violation, sizeof first_violation, "%s", full);
  if (verbose_bad) {
    printf("VIOLATION %s\n", full);
    for (int i = trail_n > 120 ? trail_n - 120 : 0; i < trail_n; i++) printf("    %s\n", trail[i % 120]);
    const gc_run* r = rs_run();
    printf("  encounter double%d battle double%d order:",r->double_battle,r->bt.double_battle);
    for(int k=0;k<r->n_party;k++)printf(" %d",r->party_order[k]);printf("\n");
    for(int k=0;k<4;k++){const pr_pokemon *p=r->bt.field[k];if(p)printf("  field%d id%u hp%d on%d\n",k,p->id,p->hp,p->on_field);}
    for(int k=0;k<r->bt.n_party[1];k++){const pr_pokemon *p=r->bt.party[1][k];if(p)printf("  enemy%d id%u hp%d on%d slot%d\n",k,p->id,p->hp,p->on_field,p->trainer_slot);}
    for (int p = 0; p < r->n_party; p++) {
      printf("  party %d id %u species %d hp %d/%d:", p, (unsigned)r->party[p].b.id, r->party[p].b.species, r->party[p].b.hp, r->party[p].b.stats[0]);
      for (int i = 0; i < r->n_items; i++)
        if (r->items[i].pokemon_id == r->party[p].b.id) printf(" %s/%d x%d", r->items[i].key, r->items[i].arg, r->items[i].stack);
      printf("\n");
    }
    printf("  battle-core events of this drain (%d):\n", r->n_battle_events);
    for (int i = 0; i < r->n_battle_events; i++) {
      const pr_event* e = &gc_run_battle_event_data(r)[i];
      printf("    ev type=%d b=%d t=%d id=%d v=%d%s%s", e->type, e->battler, e->target, e->id, e->value, e->msg.key ? " key=" : "", e->msg.key ? e->msg.key : "");
      if (e->battler >= 0 && e->battler < 4) printf(" snap sp=%d slot=%d hp=%d/%d", e->field[e->battler].species, e->field[e->battler].party_slot, e->field[e->battler].hp, e->field[e->battler].max_hp);
      printf("\n");
    }
  }
  if(getenv("RUNTEST_FAILFAST"))exit(1);
}

/* ---- stubs for the app's other modules ---- */
const char* i18n_language(void) { return "en"; }
const char* i18n_species_name(int id) {
  static char name[8][32];
  static int k;
  k = (k + 1) & 7;
  snprintf(name[k], sizeof name[k], "Species_%d", id);
  return name[k];
}
const char* i18n_move_name(int id) {
  static char name[8][32];
  static int k;
  k = (k + 1) & 7;
  snprintf(name[k], sizeof name[k], "Move_%d", id);
  return name[k];
}
const char* i18n_t(char* out, int n, const char* key, ...) {
  snprintf(out, (size_t)n, "%s", key);
  return out;
}
const char* i18n_type_name(int type) {
  static char name[32];
  snprintf(name, sizeof name, "Type_%d", type);
  return name;
}
const char* i18n_resolve(char* out, int n, const char* text) {
  snprintf(out, (size_t)n, "%s", text);
  return out;
}
/* RUNTEST_ME_TEXT: the encounters' own English texts (the excerpts me_screen_test reads), so the run's messages are the real ones */
#include "fixtures/mystery-encounters-en.inc"
extern bool me_fake_talks;
extern const char me_fake_intro[], me_fake_picked[];
static int n_paged, n_intro_talks, n_picked_talks, n_tired_lines, n_ability_prompts;
void* pak_read(const char* key, size_t* len) {
  if (len) *len = 0;
  if (!me_fake_talks || strncmp(key, "locales/en/", 11)) return NULL;
  for (size_t i = 0; i < sizeof source_locales / sizeof *source_locales; i++) {
    const size_t l = strlen(source_locales[i].file);
    if (strncmp(key + 11, source_locales[i].file, l) || strcmp(key + 11 + l, ".json")) continue;
    if (len) *len = strlen(source_locales[i].json);
    return strdup(source_locales[i].json);
  }
  return NULL;
}
void ba_preload_move(int move) { (void)move; }
bool ba_release_graphics(void) { g_anims_released = true; return true; }
void ba_drop_moves(void) {}
void img_drop_prefix(const char* prefix) { (void)prefix; }
bool img_has(const char* key) { return !strncmp(key, "images/trainer/custom/", 22); }   /* the host has only the JoJo sprites: the pack of the SD card holds them */
/* the achievement bar (achv_toast.h): the run driver gives it the unlocks; the test counts them (what each says is achv_toast_test's) */
static unsigned n_toast_pushes;
void atoast_push(const tv_info* t, bool brisk) { (void)t, (void)brisk; n_toast_pushes++; }
/* the candy bar (candy_bar.h): the driver forgets it when a run starts or loads and lets what was held in when a screen settles */
static unsigned n_candy_resets, n_candy_releases;
void candybar_reset(void) { n_candy_resets++; }
void candybar_release(void) { n_candy_releases++; }
/* the time-of-day widget (tod_widget.h): the driver sets it once for each battle scene it sets up, to the time of the wave that begins (what it draws is tod_widget_test's) */
static unsigned n_tod_sets, n_scene_begins;
void tod_set(int time) {
  n_tod_sets++;
  const gc_run* r = rs_run();
  const int want = pr_run_get_time_of_day(r->biome, r->wave, r->wave_cycle_offset);
  if (time != want) BAD("the time of day of wave %d (biome %d) was set to %d, it is %d", r->wave, r->biome, time, want);
}

int ui_depth(void) { return W.begun ? 1 : 0; }
bool ui_busy(void) { return false; }
static int n_error_sounds;   /* a shop pick the player cannot pay answers with upstream's error sound (run_screen.c) */
void ui_play_error(void) { n_error_sounds++; }
/* one postponed step at most (run_screen.c keeps one): it runs when the fake player next steps */
static struct {
  void (*fn)(void*);
  void* arg;
  int id;
} T;
static int timer_ids;
int ui_after(float ms, void (*fn)(void* arg), void* arg) {
  (void)ms;
  T.fn = fn;
  T.arg = arg;
  return T.id = ++timer_ids;
}
void ui_timer_cancel(int id) {
  if (id && id == T.id) T.fn = NULL;
}
void ui_fade(float out_ms, float hold_ms, float in_ms, void (*at_black)(void* arg), void* arg) {
  (void)out_ms, (void)hold_ms, (void)in_ms;
  if (at_black) at_black(arg);
}

/* ---- the music ---- */
static struct {
  bool have;
  char battle[BGM_NAME_LEN]; /* what this wave's battle plays once it is going, as the chooser answers for the run when the scene is set up */
  int trainer;               /* the trainer of this wave's scene (TrainerType), -2 when the battle is not a trainer's */
  char theme[BGM_NAME_LEN];  /* the JoJo character's own theme on this wave's scene ("" = none): it plays on through his defeat */
  int scenes, encounter_scenes, commands, victories, run_end_fades, starts, slide_backs;
  char seen[400][BGM_NAME_LEN];
  int n_seen;
} M;

/* every track start is SD card reading on the main thread: never while a battle animation plays */
static void snd_start(const char* key) {
  if (W.playing) BAD("the music track %s was started while a battle animation plays", key);
  M.starts++;
}

/* The JoJo themes (bgm.h, bgm_set_foe_source): the fake pack has none, as a builder with an empty extra-audio folder makes it, unless
 * RUNTEST_THEMES is set; then it has custom/<id> for every character except the three Pillar Men, who share custom/pillar_men. Without them, Akira
 * still has a theme: the game's battle_star_boss. */
static bool themes;
static bool pack_has(const char* key) {
  if (strncmp(key, "audio/bgm/custom/", 17)) return true;
  if (!themes) return false;
  const char* id = key + 17;
  return strcmp(id, "esidisi") && strcmp(id, "wamuu") && strcmp(id, "kars");
}
static const char* theme_of(const gc_run* r, char buf[BGM_NAME_LEN]) {
  const cc_jojo_char* j = cr_jojo_foe(r);
  if (j && !themes && !strcmp(j->id, "akira")) return snprintf(buf, BGM_NAME_LEN, "battle_star_boss"), buf;   /* the game's Team Star boss music (lorenzo 2026-12-02) */
  if (!themes) j = NULL;
  if (!j) return NULL;
  if (!strcmp(j->id, "esidisi") || !strcmp(j->id, "wamuu") || !strcmp(j->id, "kars")) snprintf(buf, BGM_NAME_LEN, "custom/pillar_men");
  else snprintf(buf, BGM_NAME_LEN, "custom/%s", j->id);
  return buf;
}
static int theme_scenes;

/* what upstream's Battle.getBgmOverride / the biome's music gives for the run as it is now (bgm_choose, not the app's scene code); a JoJo
 * trainer's theme when the pack has it */
static const char* expect_track(const gc_run* r, int biome, bool started, char buf[BGM_NAME_LEN]) {
  if (theme_of(r, buf)) return buf;
  bgm_scene sc;
  memset(&sc, 0, sizeof sc);
  sc.wave = r->wave;
  sc.biome = biome;
  sc.battle_type = r->battle_type;
  sc.me_default = r->battle_type == BATTLE_TYPE_MYSTERY_ENCOUNTER;
  sc.started = started;
  sc.final_boss = r->run.mode == GAME_MODES_CLASSIC && r->wave == 200;
  sc.all_gens = true;
  sc.trainer_type = r->trainer_type;
  sc.trainer_variant = r->trainer_variant;
  for (int i = 0; i < r->n_enemy && i < 6; i++) {
    sc.enemy[i].species = r->enemy[i].b.species;
    sc.enemy[i].form = r->enemy[i].b.form;
    sc.n_enemy++;
  }
  return bgm_scene_track(&sc, buf);
}

static void music_seen(const char* name) {
  for (int i = 0; i < M.n_seen; i++)
    if (!strcmp(M.seen[i], name)) return;
  if (M.n_seen < 400) snprintf(M.seen[M.n_seen++], BGM_NAME_LEN, "%s", name);
}

/* Force valid external storage even for short ordinary turns, and poison the
 * inactive inline buffer before the real driver reads any published events. */
static pr_event event_store_shadow[GC_MAX_BATTLE_EVENTS];
static int event_store_promotions;
static void promote_event_storage(gc_run *run){
 if(!getenv("RUNTEST_EVENT_STORE")||run!=rs_run()||run->battle_event_storage||run->n_battle_events<=0)return;
 if(run->n_battle_events>GC_MAX_BATTLE_EVENTS){fprintf(stderr,"invalid inline event count\n");exit(1);}
 memcpy(event_store_shadow,run->battle_events,(size_t)run->n_battle_events*sizeof(pr_event));
 run->battle_event_storage=event_store_shadow;run->battle_event_capacity=GC_MAX_BATTLE_EVENTS;
 memset(run->battle_events,0,sizeof run->battle_events);event_store_promotions++;
}
void __real_gc_ev_battle(gc_run*);
void __real_gc_ev_battle_chunk(gc_run*,const pr_event*,int);
void __wrap_gc_ev_battle(gc_run*run){__real_gc_ev_battle(run);promote_event_storage(run);}
void __wrap_gc_ev_battle_chunk(gc_run*run,const pr_event*events,int n){__real_gc_ev_battle_chunk(run,events,n);promote_event_storage(run);}

/* the trainer a "battle:trainerDefeated" named since the wave began, as the app told the music (-1: none). Clowning Around, Weird Dream, A Trainer's Test and The
 * Winstrate Challenge queue a TrainerVictoryPhase after their fights (game-core's ports of upstream), the others' trainer fights do not */
static int victory_trainer = -1;
void __real_bgm_on_trainer_defeated(int trainer_type, bool custom);
void __wrap_bgm_on_trainer_defeated(int trainer_type, bool custom) { victory_trainer = trainer_type; __real_bgm_on_trainer_defeated(trainer_type, custom); }
/* a scene was just set up (at black): its music is upstream's, with the trainer's encounter music before its first send-out */
static void music_scene(int scene_biome) {
  const gc_run* r = rs_run();
  if(!r->battle_event_reserve) BAD("new/resumed app run has no presentation storage owner");
  char b1[BGM_NAME_LEN], b2[BGM_NAME_LEN];
  /* the scene's biome is the one its wave event named: when a batch of events holds two waves (a hit that wins the wave before the player is
   * asked anything, as with a locked-in move), the run is already in the next wave's biome when the first wave's scene is set up */
  const char* first = expect_track(r, scene_biome, false, b1);
  const char* battle = expect_track(r, scene_biome, true, b2);
  if (strcmp(bgm_current(), first)) BAD("the wave starts with the music \"%s\", upstream plays \"%s\"", bgm_current(), first);
  char key[BGM_NAME_LEN + 16];
  snprintf(key, sizeof key, "audio/bgm/%s", first);
  if (strcmp(SND.key, key) || SND.volume != 1.0f) BAD("the DSP plays \"%s\" at volume %.2f, the wave wants \"%s\"", SND.key, SND.volume, key);
  snprintf(M.battle, sizeof M.battle, "%s", battle);
  victory_trainer = -1;
  M.trainer = r->battle_type == BATTLE_TYPE_TRAINER ? r->trainer_type : -2;
  char tb[BGM_NAME_LEN];
  snprintf(M.theme, sizeof M.theme, "%s", theme_of(r, tb) ? tb : "");
  M.have = true;
  M.scenes++;
  if (!strncmp(first, "custom/", 7)) theme_scenes++;
  if (strcmp(first, battle)) M.encounter_scenes++;
  music_seen(first);
}

/* the track a mystery encounter of the run starts when its visuals begin (Weird Dream, Delibirdy-y, Fun and Games, the GTS), which then plays through any
 * fight it holds; NULL for the others. The player has had the 750 ms upstream's fade takes by the time a command is asked or a reward screen opens
 * (the host has no clock): settle the fade before looking */
static int me_seen_type = -1; /* the type of the encounter the screen last showed (the run forgets it when the fight starts) */
void __real_bgm_on_mystery(int type);
void __wrap_bgm_on_mystery(int type) { me_seen_type = type; __real_bgm_on_mystery(type); }
static const char* me_music_now(const gc_run* r) {
  if (r->battle_type != BATTLE_TYPE_MYSTERY_ENCOUNTER && !r->me_battle) return NULL;
  const int type = r->mystery_type >= 0 ? r->mystery_type : me_seen_type;
  const char* t = themes && type == GC_ME_PILLAR_MEN ? "custom/pillar_men" : bgm_mystery_track(type, true);
  if (t) bgm_tick(1000);
  return t;
}

/* a command is asked: the battle is on, with the music it plays from here on */
static void music_command(void) {
  if (!M.have) return;
  M.commands++;
  const char* want = me_music_now(rs_run());
  if (!want) want = M.battle;
  char key[BGM_NAME_LEN + 16];
  snprintf(key, sizeof key, "audio/bgm/%s", want);
  if (strcmp(bgm_current(), want)) BAD("a command was asked with the music \"%s\", the battle plays \"%s\"", bgm_current(), want);
  if (strcmp(SND.key, key) || SND.volume != 1.0f) BAD("a command was asked with the DSP on \"%s\" at volume %.2f, want \"%s\"", SND.key, SND.volume, key);
  music_seen(want);
}

/* the reward screen: a won trainer battle has its victory music, a won wild battle the music it had */
static void music_reward(void) {
  if (!M.have) return;
  const gc_run* r = rs_run();
  const char* me = me_music_now(r);
  if (me) {
    if (strcmp(bgm_current(), me)) BAD("the reward screen after an encounter that starts \"%s\" plays \"%s\"", me, bgm_current());
  } else if (r->battle_type == BATTLE_TYPE_TRAINER && !r->me_battle) { /* an encounter's trainer fight has no TrainerVictoryPhase (handleMysteryEncounterVictory) */
    /* a JoJo character with his own theme keeps it playing through the win (lorenzo 2026-12-01); the others give their class's victory music */
    const char* v = M.theme[0] ? M.theme : bgm_trainer_victory(r->trainer_type);
    if (strcmp(bgm_current(), v)) BAD("the reward screen after trainer %d plays \"%s\", its victory music is \"%s\"", r->trainer_type, bgm_current(), v);
    M.victories++;
    music_seen(v);
  } else if (r->battle_type == BATTLE_TYPE_TRAINER && r->me_battle && victory_trainer >= 0) { /* an encounter's trainer fight that had a TrainerVictoryPhase */
    const char* v = bgm_trainer_victory(victory_trainer);
    if (strcmp(bgm_current(), v)) BAD("the reward screen after an encounter's trainer fight with a victory message plays \"%s\", its victory music is \"%s\"", bgm_current(), v);
    M.victories++;
    music_seen(v);
  } else if (strcmp(bgm_current(), M.battle)) {
    BAD("the reward screen after a wild battle plays \"%s\", the battle played \"%s\"", bgm_current(), M.battle);
  }
}

/* ---- the battle screen ---- */
static int screen_slot(int field){return field<0||field>3?0:(field%2)*2+(field>=2);}
static const gc_mon *acting_mon(const gc_run *run){int field=run->screen.slot==1?1:0;
 for(int i=0;i<run->n_party;i++)if(&run->party[i].b==run->bt.field[field])return &run->party[i];return NULL;}
static bool side_ok(int battler, const char* what) {
  const int s = screen_slot(battler);
  if (!W.present[s]) {
    BAD("%s on side %d with nobody out", what, s);
    return false;
  }
  return true;
}

static bool me_scene_up;   /* an encounter scene got its sprites: D'Arby's result pose may give them again (run_screen field_sprites) */
static int n_darby_deals, n_darby_reveals, n_darby_clears;
static bool darby_dealt;
void bv_me_intro(const me_intro_sprite* sprites, int n) {
  if (!me_scene_open && !me_scene_up) BAD("intro sprites given with no encounter scene waiting for them");
  if (me_scene_open) n_me_intro_calls++;
  me_scene_open = false;
  me_scene_up = true;
  for (int i = 0; i < n; i++) if (!sprites[i].key[0] || sprites[i].scale <= 0) BAD("an intro sprite with no key or no size");
}
/* D'Arby's table: the cards are dealt on an encounter scene, revealed only once dealt, cleared once */
void bv_darby_deal(const bv_mon* mine, const bv_mon* his) {
  if (!me_scene_up) BAD("D'Arby's cards dealt with no encounter scene");
  if (!mine || mine->species <= 0 || !his || his->species <= 0) BAD("a D'Arby card with no Pokemon under it");
  darby_dealt = true; n_darby_deals++;
}
void bv_darby_reveal(int k) { if (!darby_dealt || k < 0 || k > 1) BAD("a D'Arby card turned before the deal"); n_darby_reveals++; }
void bv_darby_clear(void) { if (darby_dealt) n_darby_clears++; darby_dealt = false; }
bool bv_darby_table(void) { return darby_dealt; }
/* Jobin's duel: started on an encounter scene with a beetle on each side, the meters in 0..100, moved only while it is on, ended once */
static bool jobin_on_now;
static int n_jobin_punish_scenes, n_jobin_tissue;   /* scenes of the fight after Jobin catches the player cheating */
static int n_jobin_starts, n_jobin_sets, n_jobin_ends, n_jobin_anims, n_jobin_faints, n_jobin_flips;
static int jobin_anim_first_battler, jobin_anim_first_id, n_jobin_his_first;   /* the first animation of a round's pair; rounds whose pair began with his */
/* where a duel animation plays in a round (lorenzo 2026-11-23), by its MoveId: Harden / Burning Bulwark (Dig In and its powered form), Lunge / Flame
 * Charge (Flank), Take Down / Flare Blitz (Horn Lock), Nasty Plot (the Stand Trick); -1 not a duel animation */
static int jobin_anim_place(int id) {
  if (id == MOVE_ID_HARDEN || id == MOVE_ID_BURNING_BULWARK) return 0;
  if (id == MOVE_ID_LUNGE || id == MOVE_ID_FLAME_CHARGE) return 1;
  if (id == MOVE_ID_TAKE_DOWN || id == MOVE_ID_FLARE_BLITZ) return 2;
  if (id == MOVE_ID_NASTY_PLOT) return 3;
  return -1;
}
static int jobin_grip_now[2], jobin_susp_now;   /* the meters the screen was last given: a beetle faints only at 0 Grip */
static bool jobin_fainted_now;     /* a beetle fainted in this duel */
void bv_jobin_start(const bv_mon* mine, const bv_mon* his, int grip_you, int grip_him, int susp) {
  if (!me_scene_up) BAD("Jobin's duel started with no encounter scene");
  if (!mine || mine->species <= 0 || !his || his->species <= 0) BAD("Jobin's duel with no beetle on a side");
  if (grip_you < 0 || grip_you > 100 || grip_him < 0 || grip_him > 100 || susp < 0 || susp > 100) BAD("Jobin's meters out of range");
  jobin_on_now = true; n_jobin_starts++;
  jobin_grip_now[0] = grip_you; jobin_grip_now[1] = grip_him; jobin_susp_now = susp; jobin_fainted_now = false;
}
void bv_jobin_set(int grip_you, int grip_him, int susp) {
  if (!jobin_on_now) BAD("Jobin's meters moved with no duel");
  if (grip_you < 0 || grip_you > 100 || grip_him < 0 || grip_him > 100 || susp < 0 || susp > 100) BAD("Jobin's meters out of range");
  /* the end gives the meters again, as they stand: only a change after the faint is wrong */
  if (jobin_fainted_now && (grip_you != jobin_grip_now[0] || grip_him != jobin_grip_now[1] || susp != jobin_susp_now))
    BAD("Jobin's meters moved after a beetle fainted: %d/%d/%d to %d/%d/%d", jobin_grip_now[0], jobin_grip_now[1], jobin_susp_now, grip_you, grip_him, susp);
  jobin_grip_now[0] = grip_you; jobin_grip_now[1] = grip_him; jobin_susp_now = susp;
  n_jobin_sets++;
}
/* the duel ends: a bet decided by a Grip at 0 (not caught: Suspicion under 100) had its loser faint first (lorenzo 2026-11-23) */
void bv_jobin_end(void) {
  if (jobin_on_now) {
    n_jobin_ends++;
    if (jobin_susp_now < 100 && (jobin_grip_now[0] == 0) != (jobin_grip_now[1] == 0)) {
      n_jobin_flips++;
      if (!jobin_fainted_now) BAD("a duel ended with a beetle at 0 Grip that did not faint");
    }
  }
  jobin_on_now = false;
}
bool bv_jobin_on(void) { return jobin_on_now; }

void bv_begin(const bv_setup* setup) {
  n_scene_begins++;
  me_scene_up = darby_dealt = jobin_on_now = false;
  if (me_scene_open) BAD("an encounter scene got no call for its intro sprites");
  me_scene_open = rs_run()->battle_type == BATTLE_TYPE_MYSTERY_ENCOUNTER && !rs_run()->me_battle;
  n_me_scenes += me_scene_open;
  if (setup->trainer) {
    const gc_run* r=rs_run();
    if(r->me_battle){
      n_mystery_trainer_scenes++;
      if(setup->next_encounter)BAD("same-wave mystery trainer reused a seamless wild transition");
    }
    if (!setup->trainer_keys[0][0]) BAD("trainer %d variant%d has no sprite key",r->trainer_type,r->trainer_variant);
    const cc_jojo_char* foe = custom_on ? cr_jojo_foe(r) : NULL;
    char custom_key[64] = "";
    if (foe) snprintf(custom_key, sizeof custom_key, "images/trainer/custom/%s", foe->id);
    if (foe && (strcmp(setup->trainer_keys[0], custom_key) || setup->trainer_keys[1][0])) BAD("%s is drawn as \"%s\" / \"%s\"", foe->id, setup->trainer_keys[0], setup->trainer_keys[1]);
    /* D'Arby's rematch (game-core gc_darby.c): his battle sprite, else his encounter one, alone, named D'Arby */
    const bool darby = gc_darby_rematch_battle(r);
    if (darby) {
      n_darby_rematches++;
      if ((strcmp(setup->trainer_keys[0], "images/trainer/custom/darby_battle") && strcmp(setup->trainer_keys[0], "images/trainer/custom/darby")) || setup->trainer_keys[1][0] || strcmp(setup->trainer_name, "D'Arby"))
        BAD("D'Arby's rematch is drawn as \"%s\" / \"%s\" named \"%s\"", setup->trainer_keys[0], setup->trainer_keys[1], setup->trainer_name);
      if (foe) BAD("D'Arby's rematch is also a JoJo trainer (%s)", foe->id);
    }
    /* Jobin's team after he catches the player cheating: his battle sprite, else his encounter one, alone, named Jobin */
    const bool jobin = gc_jobin_punish_battle(r);
    if (jobin) {
      n_jobin_punish_scenes++;
      if ((strcmp(setup->trainer_keys[0], "images/trainer/custom/jobin_battle") && strcmp(setup->trainer_keys[0], "images/trainer/custom/jobin")) || setup->trainer_keys[1][0] || strcmp(setup->trainer_name, "Jobin"))
        BAD("Jobin's team is drawn as \"%s\" / \"%s\" named \"%s\"", setup->trainer_keys[0], setup->trainer_keys[1], setup->trainer_name);
      if (foe) BAD("Jobin's team is also a JoJo trainer (%s)", foe->id);
    }
    if (!foe && !darby && !jobin && !strncmp(setup->trainer_keys[0], "images/trainer/custom/", 22)) BAD("an ordinary trainer drawn as a JoJo one: %s", setup->trainer_keys[0]);
    if (r->trainer_type>=TRAINER_TYPE_RIVAL && r->trainer_type<=TRAINER_TYPE_RIVAL_6) {
      const char* expected=r->trainer_variant==TRAINER_VARIANT_FEMALE?"images/trainer/rival_f":"images/trainer/rival_m";
      if (strcmp(setup->trainer_keys[0],expected)) BAD("wrong rival sprite %s",setup->trainer_keys[0]);
    }
  } else if (setup->trainer_keys[0][0] || setup->trainer_keys[1][0]) BAD("wild battle has a trainer sprite");

  if (scanner_fixture) {
    gc_run* r = (gc_run*)rs_run();
    bool found = false;
    for (int i=0;i<r->n_items;i++) if (!strcmp(r->items[i].key,"IV_SCANNER") && r->items[i].stack>0) found=true;
    if (!found && r->n_items<GC_MAX_ITEMS) r->items[r->n_items++]=(gc_item){.key="IV_SCANNER",.arg=-1,.stack=1};
  }

  trail_add("--- bv_begin biome %d trainer %d present %d", setup->biome, setup->trainer, setup->player_present);
  /* the next wave of the same biome with the lead out (no fade, the player's platform stays): only ever with the lead out and under
   * the biome that was on screen */
  if (setup->next_encounter) {
    n_seamless++;
    if (!W.begun || !setup->player_present || setup->biome != W.biome) BAD("a next-encounter scene with the lead %s, biome %d after %d", setup->player_present ? "out" : "away", setup->biome, W.biome);
  }
  W.begun = true;
  W.biome = setup->biome;
  n_scenes++;
  /* a double in which only one of the player's Pokemon can fight starts with it in the centre, and no other double does */
  {
    const gc_run* r = rs_run();
    int able = 0;
    for (int i = 0; i < r->n_party; i++) able += r->party[i].b.hp > 0;
    const bool want = setup->doubles && able < 2;
    if (setup->player_centred != want) BAD("a scene with doubles %d and %d Pokemon able to fight has player_centred %d", setup->doubles, able, setup->player_centred);
    W.centred = setup->doubles && setup->player_centred;
    W.doubles = setup->doubles;
    n_centred_scenes += W.centred;
  }
  W.mon[0] = setup->player;
  W.mon[1] = setup->enemy;
  W.mon[2]=setup->player_ally;W.mon[3]=setup->enemy_ally;
  W.present[2]=setup->player_ally_present;W.present[3]=false;
  W.present[0] = setup->player_present;
  W.present[1] = false;
  memset(W.fainted_shown,0,sizeof W.fainted_shown);
  W.playing = W.asking = false;
  W.sp_open = false;
  music_scene(setup->biome);
}

bv_mon* bv_mon_of(int battler) { return &W.mon[screen_slot(battler)]; }
int bv_biome(void) { return W.begun ? W.biome : -1; }
bool bv_player_centred(void) { return W.centred; }
/* an encounter's fight that is a double (Fiery Fallout), begun in the encounter's single scene: the view goes to two columns before the summons */
static int n_me_doubles;
bool bv_doubles(void) { return W.begun && W.doubles; }
void bv_make_double(bool player_centred) {
  if (!W.begun || W.doubles) return;
  const gc_run* r = rs_run();
  int able = 0;
  for (int i = 0; i < r->n_party; i++) able += r->party[i].b.hp > 0;
  if (!r->me_battle || !r->double_battle) BAD("the scene was made a double outside an encounter's double fight (me %d, double %d)", r->me_battle, r->double_battle);
  if (player_centred != (able < 2)) BAD("a scene made a double with %d Pokemon able to fight has player_centred %d", able, player_centred);
  W.doubles = true;
  W.centred = player_centred;
  n_centred_scenes += W.centred;
  n_me_doubles++;
}

void bv_set_music_hook(void (*hook)(int a)) { (void)hook; }

void bv_play(const bv_event* ev, int n, void (*on_done)(void*), void* arg) {
  if (W.playing) BAD("bv_play while the last one is still playing");
  /* the real battle screen is not on the UI stack until bv_begin (the first wave's black): events played before it have no screen to run on,
   * the starter select stays up with its input shut and the run never starts (the Snowy Town event's weather text, 2026-11-17) */
  if (!W.begun) BAD("events played before the first bv_begin: no battle screen is up to play them (the run would never start)");
  for (int i = 0; i < n; i++) {
    const bv_event* e = &ev[i];
    const int s = screen_slot(e->battler);
    if (e->text && (e->type == BEV_MESSAGE || e->type == BEV_SUMMON || e->type == BEV_INTRO_WILD || e->type == BEV_DIALOGUE))
      snprintf(W.last_text, sizeof W.last_text, "%s", e->type == BEV_MESSAGE ? e->text : "");
    if (!(e->type == BEV_MESSAGE && e->text && !strncmp(e->text, "modifierSelectUiHandler", 23)))
      trail_add("bev %d b=%d a=%d b=%d%s%s", e->type, e->battler, e->a, e->b, e->text ? " t=" : "", e->text ? e->text : "");
    switch (e->type) {
      case BEV_FIELD_SWAP: {
        bv_mon m=W.mon[0];W.mon[0]=W.mon[2];W.mon[2]=m;
        bool p=W.present[0];W.present[0]=W.present[2];W.present[2]=p;
        p=W.fainted_shown[0];W.fainted_shown[0]=W.fainted_shown[2];W.fainted_shown[2]=p;
        break;
      }

      case BEV_MESSAGE:
        if (!e->text) BAD("a message with no text");
        else {
          /* "$" is a page break: the message box only splits a message that waits for a press, any other prints the "$" */
          if (strchr(e->text, '$')) { n_paged++; if (!e->prompt) BAD("a paged message that does not wait for a press: %s", e->text); }
          /* a one-page encounter line waits where upstream's does (the Part-Timer's), and the ability question's line does not (prompt false there) */
          if (me_fake_talks && strstr(e->text, "is worn out!")) { n_tired_lines++; if (!e->prompt) BAD("an encounter line that upstream waits on moves on: %s", e->text); }
          if (me_fake_talks && strstr(e->text, "permanently teach a")) { n_ability_prompts++; if (e->prompt) BAD("the ability question's line waits, upstream opens the question by itself"); }
          if (!strncmp(e->text, "zzintro", 7)) { n_intro_talks++; if (!e->prompt || strcmp(e->text, me_fake_intro)) BAD("the encounter's intro is cut short or does not wait for a press"); }
          if (!strncmp(e->text, "zzpicked", 8)) { n_picked_talks++; if (!e->prompt || strcmp(e->text, me_fake_picked)) BAD("the chosen option's text is cut short or does not wait for a press"); }
          if (!strcmp(e->text, "battle:eggHatching")) { n_egg_oh++; }
          if (strstr(e->text, "Tonio's meal has done wonders for")) n_tonio_survived++;       /* the wave after the meals ended: the Pokemon still standing */
          if (strstr(e->text, "could not keep Tonio's meal down")) n_tonio_fainted++;         /* ... and one that fainted in it */
          /* game-core's copy of the farewell must not reach the screen: the party screen said it (party_fake.c counts those) */
          static const char* const K[] = {"goodbye", "byebye", "farewell", "soLong", "thisIsWhereWePart",
                                          "illMissYou", "illNeverForgetYou", "untilWeMeetAgain", "sayonara", "smellYaLater"};
          for (size_t k = 0; k < sizeof K / sizeof *K; k++)
            if (!strcmp(e->text, K[k])) n_bv_farewell++;
        }
        break;
      case BEV_CATCH: {
        n_throw_ev++;
        if (e->battler < 2 || e->battler > 3 || !W.present[s]) BAD("a ball thrown at nobody (battler %d, enemy out %d)", e->battler, W.present[1]);
        if (e->a < 0 || e->a >= BALL_TYPES) BAD("a ball of type %d", e->a);
        if (e->caught ? e->b != 3 : (e->b < 0 || e->b > 2)) BAD("a ball that %s shows %d shakes", e->caught ? "holds" : "breaks free", e->b);
        /* the throw says what the run decided: "Gotcha!" (battle:pokemonCaught) comes with it when it held, and only then */
        bool gotcha = false;
        for (int j = i + 1; j < n; j++)
          if (ev[j].type == BEV_MESSAGE && ev[j].text && strstr(ev[j].text, "pokemonCaught")) gotcha = true;
        if (gotcha != e->caught) BAD("the ball %s but the messages %s Gotcha!", e->caught ? "held" : "broke free", gotcha ? "have" : "have no");
        if (e->caught) n_caught_ev++;
        else n_broke_ev++;
        if (W.mon[s].hp <= 0) BAD("a ball thrown at a Pokemon with no HP");
        break;
      }
      case BEV_DIALOGUE:
        /* a trainer's line: text, a speaker for the name box and, with a portrait, a character atlas */
        if (!e->text || !*e->text) BAD("a dialogue with no text");
        if (!e->name || !*e->name) BAD("a dialogue with no speaker");
        if (e->atlas && strncmp(e->atlas, "images/character/", 17)) BAD("a dialogue portrait outside images/character: %s", e->atlas);
        if (gc_jobin_punish_battle(rs_run())) {   /* Jobin's team: his tissue line, by him, never the Ace Trainer class's talk (lorenzo 2026-12-01) */
          if (!e->text || !strstr(e->text, "tissue") || !e->name || strcmp(e->name, "Jobin")) BAD("Jobin's team speaks \"%s\" by %s", e->text ? e->text : "", e->name ? e->name : "nobody");
          n_jobin_tissue++;
        }
        if (custom_on && i > 0 && ev[i - 1].type == BEV_INTRO_WILD && ev[i - 1].a == 1 && ev[i - 1].b == 0 && ev[i - 1].text && !strcmp(ev[i - 1].text, "A Bizarre Foe appears!")) {
          /* a JoJo trainer of a custom run: his intro, then his iconic line in his name box, no portrait */
          const cc_jojo_char* foe = cr_jojo_foe(rs_run());
          if (!foe) BAD("a Bizarre Foe with no JoJo trainer in the run");
          else if (strcmp(e->text, foe->line) || strcmp(e->name, foe->name)) BAD("the line of %s is \"%s\" by %s", foe->id, e->text, e->name);
          if (e->atlas) BAD("a JoJo trainer with a portrait");
          n_jojo_talk++;
        } else if (i > 0 && ev[i - 1].type == BEV_INTRO_WILD && ev[i - 1].b == 1) {
          n_talk_enc++;
          if (custom_on && cr_jojo_foe(rs_run())) BAD("a JoJo trainer speaks his class's line before the fight");
          if (i + 1 >= n || ev[i + 1].type != BEV_MESSAGE) BAD("the encounter talk is not followed by the battle message");
        } else if (i > 0 && ev[i - 1].type == BEV_TRAINER_SHOW) {
          n_talk_win++;
          if (custom_on && cr_jojo_foe(rs_run())) BAD("a JoJo trainer gives his class's victory talk");
        }
        else if (e->battler >= 2 && e->battler < 4 && e->a == SPECIES_ID_ETERNATUS &&
                 !strcmp(e->text, "secondStageWin")) {
          /* The final boss speaks without a trainer/portrait before its faint.
           * This host has no locale pack, so the exact source key is displayed. */
          if (e->atlas || strcmp(e->name, i18n_species_name(e->a))) BAD("invalid final-boss dialogue speaker/portrait");
          if (!W.present[s] || W.mon[s].species != e->a || W.fainted_shown[s]) BAD("final-boss dialogue after its sprite left");
        }
        else BAD("a dialogue that follows neither the trainer's intro nor its slide back");
        if (e->atlas) n_talk_portrait++;
        break;
      case BEV_TRAINER_SHOW:
        n_trainer_show++;
        /* the beaten trainer slides back to his victory music: the trainer of this scene, even when the run is a wave further by now (a win on
         * a wave with no reward screen goes straight on to the next one) */
        if (M.have && M.trainer != -2) {
          const char* v = M.theme[0] ? M.theme : bgm_trainer_victory(M.trainer);   /* a JoJo character's theme plays on (lorenzo 2026-12-01) */
          if (strcmp(bgm_current(), v)) BAD("trainer %d slides back with the music \"%s\", its victory music is \"%s\"", M.trainer, bgm_current(), v);
          M.slide_backs++;
        }
        break;
      case BEV_INTRO_WILD:
        if (custom_on && rs_run()->screen.kind == GC_SCREEN_CUSTOM_OFFER) {
          /* the offer: the Nemesis that is asking shows itself like a wild Pokemon, with the line that says so */
          if (e->a != 0 || e->b != 4 || !e->text || !*e->text) BAD("the rematch offer's intro is a=%d b=%d text \"%s\", not the Nemesis showing itself", e->a, e->b, e->text ? e->text : "");
          else if (W.mon[1].species != cr_offer_species()) BAD("the rematch offer's intro shows species %d, the Nemesis asking is %d", W.mon[1].species, cr_offer_species());
          offer_shown = W.mon[1].species;
          offer_withdrawn = false;
          offer_results = cr_stats_get()->wins + cr_stats_get()->losses;
          n_offer_intros++;
        } else if (e->b == 4) BAD("a rematch intro with no offer on screen");
        if (custom_on && e->a == 1 && e->text && !strcmp(e->text, "A Bizarre Foe appears!")) {
          n_jojo_intro++;
          if (i + 1 >= n || ev[i + 1].type != BEV_DIALOGUE) BAD("a Bizarre Foe intro with no iconic line after it");
        }
        if (e->b == 1 && (e->a != 1 || e->text || i + 1 >= n || ev[i + 1].type != BEV_DIALOGUE)) BAD("a held-back intro message with no talk after it");
        if (e->a == 0) {
          if (W.mon[1].species <= 0) {
            /* a loaded wild double whose first foe was already down (e.g. fainted to Stealth Rock on entry before the save at the first
             * command): run_screen.c shows only the foe still standing, in its own column (slot 3). Any other empty intro fails
             * (lorenzo 2026-12-06, card "Narrow the check") */
            const gc_run* lr = rs_run();
            const bool foe0_down = lr->double_battle && lr->bt.field[2] && (!lr->bt.field[2]->on_field || lr->bt.field[2]->hp <= 0);
            if (!foe0_down || W.mon[3].species <= 0) BAD("wild intro with no enemy");
            else n_intro_foe0_down++;
          }
          W.present[1] = W.mon[1].species > 0;
          W.present[3]=W.mon[3].species>0;
          n_boss_foes += W.mon[1].boss_segments > 0;
          n_boss_foes += W.mon[3].boss_segments > 0;
        }
        break;
      case BEV_SUMMON:
        if (W.present[s]) BAD("summon over a Pokemon already out (side %d)", s);
        if (!e->mon || e->mon->species <= 0) {
          BAD("summon with no Pokemon");
          break;
        }
        if (e->mon->hp <= 0) BAD("summon of a fainted Pokemon (side %d, species %d)", s, e->mon->species);
        if ((e->battler == 1 || e->battler == 3) && !W.doubles) BAD("a partner (battler %d, species %d) summoned in a single scene", e->battler, e->mon->species);
        if (e->mon->max_hp <= 0 || e->mon->hp > e->mon->max_hp) BAD("summon with HP %d/%d", e->mon->hp, e->mon->max_hp);
        W.mon[s] = *e->mon;
        W.present[s] = true;
        W.fainted_shown[s] = false;
        n_boss_foes += e->mon->boss_segments > 0 && e->battler >= 2;
        break;
      case BEV_WITHDRAW:
        if (side_ok(e->battler, "withdraw")) W.present[s] = false;
        if (offer_shown && e->battler == 2) offer_withdrawn = true;
        break;
      case BEV_DAMAGE:
        if (side_ok(e->battler, "damage")) {
          if (e->a < 0 || e->a > W.mon[s].max_hp) BAD("damage to HP %d of %d", e->a, W.mon[s].max_hp);
          W.mon[s].hp = e->a;
        }
        break;
      case BEV_HEAL:
        if (side_ok(e->battler, "heal")) {
          if (e->a < 0 || e->a > W.mon[s].max_hp) BAD("heal to HP %d of %d", e->a, W.mon[s].max_hp);
          W.mon[s].hp = e->a;
        }
        break;
      case BEV_FAINT:
        if (side_ok(e->battler, "faint")) {
          if (W.mon[s].hp != 0) BAD("faint at HP %d (side %d)", W.mon[s].hp, s);
          W.present[s] = false;
          W.fainted_shown[s] = true;
        }
        break;
      case BEV_STATUS:
        if (side_ok(e->battler, "status")) W.mon[s].status = e->a;
        break;
      case BEV_ABILITY:
        /* an ability bar names the Pokemon that has it, and one can trigger as it faints (Air Lock ending,
         * Aftermath); the bar is an overlay, the screen still has the fainted Pokemon's data */
        /* A captured actor label permits a source ability after flee/recall,
         * without asserting that its sprite remains on the field. Unlabelled
         * ability events still require a present or just-fainted owner. */
        if(!W.fainted_shown[s]&&!(e->text&&*e->text))side_ok(e->battler,"ability bar");
        break;
      case BEV_STAT_STAGES:
      case BEV_POKEMON_ANIM:
      case BEV_VISIBLE:
        side_ok(e->battler, "effect");
        break;
      case BEV_SHINY_SPARKLE:
        side_ok(e->battler,"shiny sparkle");
        break;
      case BEV_DOUBLES:
        /* the final boss' second phase turns a single fight into a double (the SummonPhase after it sends the ally out): the screen
         * switch names no battler */
        if (e->battler != -1) BAD("the doubles switch names battler %d", e->battler);
        W.doubles = true;
        break;
      case BEV_PLAYER_CENTRE:
        /* the player's only Pokemon able to fight goes to the centre when the turn is over (or back to its column when a partner is
         * there again): the converter says it once, never for a screen that is already there, and only in a double */
        if (e->battler != -1) BAD("the centre move names battler %d", e->battler);
        if (e->a != 0 && e->a != 1) BAD("the centre move has a = %d", e->a);
        if ((e->a != 0) == W.centred) BAD("a no-op centre move (a = %d with the screen centred %d)", e->a, W.centred);
        if (!W.doubles) BAD("a centre move in a single scene");
        W.centred = e->a != 0;
        if (W.centred) n_centre_events++; else n_centre_back_events++;
        break;
      case BEV_HEAVEN:
        /* Pucci's stand (custom, Bizarre): 1 C-Moon at his first faint, 2 Made in Heaven at his second */
        if (e->a != 1 && e->a != 2) BAD("Made in Heaven stage %d", e->a);
        break;
      case BEV_WORLD:
        /* DIO's stand (custom, Bizarre): 1 time stops, 0 it moves again (2, a frozen Pokemon, is a message by then) */
        if (e->a != 0 && e->a != 1) BAD("The World value %d", e->a);
        break;
      case BEV_PERFECT:
        /* Kars's Perfect Being (custom, Bizarre): 1 he becomes it, 2 a physical move flows aside, 3 a special one is halved */
        if (e->a < 1 || e->a > 3) BAD("Perfect Being value %d", e->a);
        break;
      case BEV_OVER_HEAVEN:
        /* DIO Over Heaven's second faint (custom, Bizarre wave 195): a foe of a single scene */
        if (e->battler != 2 && e->battler != 3) BAD("Over Heaven names battler %d", e->battler);
        break;
      case BEV_JOBIN_FAINT:
        /* the beetle at 0 Grip faints: only in a duel, once (one bet, one loser), and only after the meters have moved to that 0 */
        if (!jobin_on_now) BAD("a duel faint with no duel");
        if (e->a != 0 && e->a != 1) BAD("a duel faint of side %d", e->a);
        if (jobin_fainted_now) BAD("a second duel faint in one duel");
        if (jobin_grip_now[e->a == 1] != 0) BAD("a duel faint of a beetle with %d Grip", jobin_grip_now[e->a == 1]);
        jobin_fainted_now = true;
        n_jobin_faints++;
        break;
      case BEV_MOVE_ANIM:
        if (jobin_on_now) {   /* Jobin's duel: the two beetles are on the drum, the player's as battler 0, his as 2, and each move is aimed at the other */
          if (!((e->battler == 0 && e->target == 2) || (e->battler == 2 && e->target == 0))) BAD("a duel animation from battler %d to %d", e->battler, e->target);
          if (e->b != 0 /* BA_MOVE */ || e->a <= 0) BAD("a duel animation of kind %d, id %d", e->b, e->a);
          if (jobin_anim_place(e->a) < 0) BAD("a duel animation of move %d, none of the duel's", e->a);
          /* every round plays both (yours and his), the earlier place first, yours first on the same place */
          if (n_jobin_anims % 2 == 0) {
            jobin_anim_first_battler = e->battler;
            jobin_anim_first_id = e->a;
          } else {
            if (e->battler == jobin_anim_first_battler) BAD("a round's two duel animations both from battler %d", e->battler);
            const int first = jobin_anim_place(jobin_anim_first_id), second = jobin_anim_place(e->a);
            if (jobin_anim_first_battler == 2 ? !(first < second) : !(first <= second))
              BAD("duel animations out of order: battler %d's move %d, then move %d", jobin_anim_first_battler, jobin_anim_first_id, e->a);
            if (jobin_anim_first_battler == 2) n_jobin_his_first++;
          }
          n_jobin_anims++;
          break;
        }
        side_ok(e->battler, "move animation");
        break;
      case BEV_EXP:
        if (side_ok(e->battler, "exp")) {
          if (e->a < 0 || e->a > 1000) BAD("exp ratio %d", e->a);
          if (e->b > 0) {
            if (e->b <= W.mon[s].level) BAD("level up to %d from %d", e->b, W.mon[s].level);
            W.mon[s].level = e->b;
            if (e->mon) {
              W.mon[s].max_hp = e->mon->max_hp;
              W.mon[s].hp = e->mon->hp;
            }
          }
        }
        break;
      case BEV_IVS:
        n_scanner_windows++;
        if (!e->stats || e->battler < 2 || e->battler > 3) BAD("invalid IV scanner window");
        else for (int k = 0; k < 12; k++) if (e->stats[k] < 0 || e->stats[k] > 31) BAD("invalid scanner IV");
        {   /* in a Safari Zone the assessment is of the Pokemon in front of the player, with its own IVs */
          const gc_run* sr = rs_run();
          if (e->stats && sr->screen.kind == GC_SCREEN_MYSTERY && sr->screen.me_stage == GC_ME_STAGE_SAFARI) {
            n_safari_windows++;
            if (sr->n_enemy != 1) BAD("a Safari IV window with %d enemies", sr->n_enemy);
            else for (int k = 0; k < 6; k++) if (e->stats[k] != sr->enemy[0].b.ivs[k]) BAD("the Safari IV window shows %d for stat %d, the Pokemon has %d", e->stats[k], k, sr->enemy[0].b.ivs[k]);
          } else if (e->stats && e->battler >= 2 && e->battler <= 3) {   /* a wild battle's: the Pokemon on the field in that slot (a double's second foe is not the first) */
            const pr_pokemon* fp = sr->bt.field[e->battler];
            if (!fp) BAD("an IV scanner window for an empty slot %d", e->battler);
            else for (int k = 0; k < 6; k++) if (e->stats[k] != fp->ivs[k]) BAD("the IV window of slot %d shows %d for stat %d, the Pokemon has %d", e->battler, e->stats[k], k, fp->ivs[k]);
          }
        }
        break;
      case BEV_LEVEL_UP:
        /* "X grew to Lv. N!" and the stat window: the gains can't be negative at a higher level of the same species */
        n_level_ups++;
        if (!e->text || !e->text[0]) BAD("level up without its message");
        if (e->stats) {
          n_level_windows++;
          for (int k = 0; k < 6; k++)
            if (e->stats[k] <= 0 || e->stats[6 + k] < e->stats[k])
              BAD("level up stat %d went from %d to %d", k, e->stats[k], e->stats[6 + k]);
        }
        break;
      case BEV_BOSS_SHIELD:
        /* a hit broke a boss's shield: only a segmented boss has them, the index only ever counts down and stays a valid shield */
        if (side_ok(e->battler, "boss shield")) {
          if (W.mon[s].boss_segments < 2) BAD("a shield broke on a Pokemon with %d segments", W.mon[s].boss_segments);
          else if (e->a < 0 || e->a >= W.mon[s].boss_segment_index) BAD("shield index %d after %d of %d segments", e->a, W.mon[s].boss_segment_index, W.mon[s].boss_segments);
          W.mon[s].boss_segment_index = e->a;
          n_boss_shields++;
        }
        break;
      case BEV_TERA:
        /* TeraPhase.end: the Tera icon appears (a = the type) or goes (-1). The converter sends it only when the screen's copy differs. */
        if (side_ok(e->battler, "Terastallization")) {
          if (e->a < -1 || e->a > POKEMON_TYPE_STELLAR) BAD("Terastallization to type %d", e->a);
          else if ((e->a >= 0) == W.mon[s].terastallized) BAD("a Terastallization event that changes nothing (icon %d, type %d)", W.mon[s].terastallized, e->a);
          else {
            W.mon[s].terastallized = e->a >= 0;
            if (e->a >= 0) W.mon[s].tera_type = e->a;
            if (e->a >= 0) n_teras_shown++; else n_teras_cleared++;
          }
        }
        break;
      case BEV_MAX_HP:
        if (side_ok(e->battler, "max HP change")) {
          if (e->a <= 0) BAD("max HP changed to %d", e->a);
          W.mon[s].max_hp = e->a;
        }
        break;
      case BEV_FORM_CHANGE:
        check_form_events++;
        if (side_ok(e->battler, "form change")) {
          W.mon[s].species = e->a;
          W.mon[s].form = e->b;
          if (e->mon) {
            /* an evolution brings the whole look: a fusion's second half can be the one that evolved (lorenzo, 2026-12-23: "the sprite that came back
             * was still the one before the evolution") */
            const gc_run* r = rs_run();
            /* (the player's own Pokemon, or a foe: a fused foe's second Pokemon changing form brings the look too) */
            bool of_party = false;
            if (e->battler < 2)
              for (int i = 0; i < r->n_party; i++) of_party |= r->party[i].b.species == e->mon->species && r->party[i].b.fusion_species == e->mon->fusion_species;
            else
              for (int i = 0; i < r->n_enemy; i++) of_party |= r->enemy[i].b.species == e->mon->species && r->enemy[i].b.fusion_species == e->mon->fusion_species;
            if (e->mon->species != e->a || !of_party) BAD("a look change shows %d (fusion %d), no %s member is that", e->mon->species, e->mon->fusion_species, e->battler < 2 ? "party" : "enemy");
            if (e->mon->fusion_species != W.mon[s].fusion_species) n_evo_half_shown++;
            W.mon[s].fusion_species = e->mon->fusion_species;
            W.mon[s].fusion_form = e->mon->fusion_form;
          }
          if (e->c) W.mon[s].gender = e->c - 2;
        }
        break;
      case BEV_TRANSFORM:
        if (side_ok(e->battler, "Transform")) {
          if (!e->mon || e->mon->species <= 0 || e->mon->n_moves < 0 || e->mon->n_moves > 4) {
            BAD("Transform without a valid display payload");
            break;
          }
          if (e->mon->hp != W.mon[s].hp || e->mon->max_hp != W.mon[s].max_hp
              || e->mon->level != W.mon[s].level || strcmp(e->mon->name, W.mon[s].name)
              || e->mon->shiny != W.mon[s].shiny || e->mon->variant != W.mon[s].variant)
            BAD("Transform changed permanent HP, level, name or shiny identity");
          W.mon[s] = *e->mon;
        }
        break;
      case BEV_ILLUSION:
        /* PR_DEV_ILLUSION: a disguise starts or ends: the look, name and types change; HP, level and shininess stay */
        if (side_ok(e->battler, "Illusion")) {
          if (!e->mon || e->mon->species <= 0) {
            BAD("Illusion without a valid display payload");
            break;
          }
          if (e->mon->hp != W.mon[s].hp || e->mon->max_hp != W.mon[s].max_hp || e->mon->level != W.mon[s].level
              || e->mon->shiny != W.mon[s].shiny || e->mon->variant != W.mon[s].variant)
            BAD("Illusion changed permanent HP, level or shiny identity");
          W.mon[s] = *e->mon;
        }
        break;
      case BEV_DREAM_ADD:
        /* Weird Dream: one pair (the new Pokemon is the payload, the old one's species is a); each game-core event plays alone, so the pairs and the play
         * arrive in separate batches: the pending count carries over */
        if (!e->mon || e->mon->species <= 0 || e->a <= 0 || e->b < 0) BAD("a dream pair with no new or no old Pokemon");
        if (e->mon && e->a == e->mon->species && e->b == e->mon->form) BAD("a dream pair whose two halves are the same species and form");
        if (++dream_pending > 6) BAD("a dream of more than six pairs");
        n_dream_pairs++;
        break;
      case BEV_DREAM_PLAY:
        if (dream_pending <= 0) BAD("a dream played with no pairs");
        dream_pending = 0;
        n_dreams++;
        break;
      case BEV_WAIT:
        break;
      default:
        BAD("unknown screen event %d", e->type);
    }
  }
  W.playing = true;
  W.play_done = on_done;
  W.play_arg = arg;
}

bool bv_playing(void) { return W.playing; }

void bv_set_item_bars(const bv_item *foe,int nf,const bv_item *keys,int nk,int luck){(void)foe;(void)nf;(void)keys;(void)nk;(void)luck;}
/* the bottom screen's HUD row (wave, biome, money): what the run last gave the view, checked at every command against the run itself */
static int hud_wave, n_hud_commands, n_foe_halves;
static char hud_biome[48], hud_money[32];
void bv_set_hud(int wave, const char* biome, const char* money) {
  hud_wave = wave;
  snprintf(hud_biome, sizeof hud_biome, "%s", biome ? biome : "");
  snprintf(hud_money, sizeof hud_money, "%s", money ? money : "");
}
static bool cfg_ask_switch;
static int n_switch_yes, n_switch_no, n_switch_second;

/* A save point's first question is up, a battle's first command or an encounter's first question: the run must be in its slot by now, and the slot must hold this run.
 * True when the run is to be dropped and continued from the slot instead of going on (the main loop does it). */
static bool save_point_asked(const gc_run* r) {
  const bool just_resumed = W.resumed;
  if (W.resumed) {
    W.resumed = false;
    W.sp_open = true;
  } else if (!W.sp_open) {
    W.sp_open = true;
    W.expected_saves++;
    W.save_points++;
    if (r->screen.kind == GC_SCREEN_MYSTERY) { n_me_saves++; me_types_saved |= 1ull << r->screen.mystery_type; }
  }
  const rs_stats* st = rs_stats_get();
  if (st->saves != W.expected_saves) BAD("a save point was asked with %d saves written, %d expected", st->saves, W.expected_saves);
  rsv_info info;
  if ((custom_on ? cr_inspect(0, &info) : rsv_inspect(0, &info)) != RSV_OK) {
    BAD("the slot does not load after a save: %s", info.why);
  } else {
    rsv_info now;
    memset(&now, 0, sizeof now);
    rsv_summarize(r, &now);
    if (info.wave != now.wave || info.score != now.score || info.money != now.money || info.n_party != now.n_party ||
        info.biome != now.biome || memcmp(info.party, now.party, sizeof(rsv_mon) * (size_t)now.n_party))
      BAD("the slot holds wave %d score %d, the run is at wave %d score %d (money %d/%d, biome %d/%d, party %d/%d, party bytes %s)", info.wave, info.score,
          now.wave, now.score, (int)info.money, (int)now.money, (int)info.biome, (int)now.biome, (int)info.n_party, (int)now.n_party,
          memcmp(info.party, now.party, sizeof(rsv_mon) * (size_t)now.n_party) ? "differ" : "same");
  }
  if (resume_on && !just_resumed && W.save_points % 4 == 0) {
    W.resume_now = true; /* the player quits to the title and continues: the main loop does it */
    if (r->screen.kind == GC_SCREEN_MYSTERY) { n_me_resumes++; me_types_resumed |= 1ull << r->screen.mystery_type; }
    return true;
  }
  return false;
}

/* An encounter's screen is about to be answered (me_fake.c): its first question is a save point like a battle's first command, and the Safari Zone's scanner question
 * must have left the RNG streams where they were. False: the run is dropped here and continued from its slot. */
static bool me_screen_reached(void) {
  safari_actions_reached();
  const gc_run* r = rs_run();
  if (r->screen.kind == GC_SCREEN_MYSTERY && r->screen.mystery_type == GC_ME_TONIO) {   /* Tonio's Trattoria: the first question, and the menu after each meal */
    if (r->screen.me_stage == GC_ME_STAGE_TONIO_MENU) n_tonio_menus++; else n_tonio_questions++;
    for (int i = 0; i < r->n_party; i++)
      if (gc_tonio_fed(r, r->party[i].b.id)) {   /* whoever ate is at 1 HP while the encounter is up, and cannot be offered a second plate */
        n_tonio_fed_seen++;
        if (r->party[i].b.hp != 1) BAD("Tonio: a Pokemon that ate has %d HP at his table", (int)r->party[i].b.hp);
        if (gc_tonio_pick_ok(r, 0, i)) BAD("Tonio: a Pokemon that ate may eat again");
      }
  }
  if (save_on && gc_run_can_save(r) && save_point_asked(r)) return false;
  return true;
}

void bv_ask_command(const bv_command_opts* opts, void (*on_command)(bv_command, void*), void* arg) {
  n_ask++;
  music_command();
  const gc_run* r = rs_run();
  /* the HUD row's words are the run's own at the moment the command is asked: the wave, a biome name, the money */
  if (hud_wave != (int)r->wave || !hud_biome[0] || !hud_money[0]) BAD("HUD row at a command: wave %d (the run's %d), biome \"%s\", money \"%s\"", hud_wave, (int)r->wave, hud_biome, hud_money);
  n_hud_commands++;
  /* the Field view's panel: a fused foe's two halves (a tap on its window shows them); a disguise shows its disguise's */
  for (int i = 0; i < 2; i++) {
    const pr_pokemon* p = r->bt.field[2 + i];
    const fp_foe* foe = &fp_current()->foes[i];
    if (!foe->present || !p || W.mon[2 * i + 1].illusion) continue;
    if (foe->fusion_species != p->fusion_species) BAD("the Field view says foe %d has fusion species %d, it has %d", i, foe->fusion_species, p->fusion_species);
    n_foe_halves += foe->fusion_species > 0;
  }
  /* the bottom screen's foe item bar: one icon per enemy item the item table can draw, each with its own stack, for the Pokemon on the field
   * and the tokens (a benched Pokemon's held items are not on the bar: upstream's isIconVisible) */
  {
    int drawable = 0, held = 0;
    for (int i = 0; i < r->n_enemy_items; i++) {
      const gc_item* it = &r->enemy_items[i];
      if (!it->key || it->stack <= 0) continue;
      bool out = !it->pokemon_id;
      for (int b = 2; b < 4; b++) out |= it->pokemon_id && r->bt.field[b] && r->bt.field[b]->on_field && r->bt.field[b]->id == it->pokemon_id;
      if (!out) { n_foe_benched++; continue; }
      if (gm_item_ui_find(it->key, it->arg) || gm_item_ui_find(it->key, -1)) { drawable++; held += it->pokemon_id != 0; }
      else n_foe_hidden++;
    }
    const int want = drawable < BV_MAX_FOE_ITEMS ? drawable : BV_MAX_FOE_ITEMS;
    if (!opts || opts->n_foe_items != want) BAD("foe item bar has %d items, the enemy %d", opts ? opts->n_foe_items : -1, want);
    else if (want) {
      n_foe_bars++;
      for (int i = 0; i < want; i++) {
        bool found = false;
        for (int j = 0; j < r->n_enemy_items && !found; j++) found = r->enemy_items[j].stack == opts->foe_items[i].count;
        if (!opts->foe_items[i].icon || !found) BAD("foe item %d: icon %s, stack %d", i, opts->foe_items[i].icon ? "set" : "missing", opts->foe_items[i].count);
      }
      /* a double battle names the holder of each held item (its party icon beside the item); a single one, and a token, names nobody */
      int named = 0;
      for (int i = 0; i < want; i++) named += opts->foe_items[i].holder.species != 0;
      const int expect_named = r->bt.double_battle ? held : 0;
      if (want == drawable && named != expect_named) BAD("foe item bar names %d holders, %d expected (%s battle)", named, expect_named, r->bt.double_battle ? "double" : "single");
      if (named) n_foe_named_bars++;
    }
  }
  /* the top screen's second bar: the player's own items no Pokemon holds; and the party tray: one ball per slot */
  {
    int key = 0;
    for (int i = 0; i < r->n_items; i++) {
      const gc_item* it = &r->items[i];
      if (!it->key || it->stack <= 0 || it->pokemon_id || it->detached) continue;
      if (gm_item_ui_find(it->key, it->arg) || gm_item_ui_find(it->key, -1)) key++;
    }
    const int want = key < BV_MAX_FOE_ITEMS ? key : BV_MAX_FOE_ITEMS;
    if (!opts || opts->n_key_items != want) BAD("key item bar has %d items, the player %d", opts ? opts->n_key_items : -1, want);
    else if (want) {
      n_key_bars++;
      for (int i = 0; i < want; i++)
        if (!opts->key_items[i].icon || !opts->key_items[i].name || opts->key_items[i].count <= 0) BAD("key item %d has no icon, name or stack", i);
    }
    if (!opts || !opts->has_party_balls) {
      BAD("no party tray");
    } else {
      n_trays++;
      bool reordered = false;
      for (int i = 0; i < 6; i++) {
        /* upstream's tray (PokeballTray.showPbTray(getPlayerParty())) lists the party in its order, which a lead change in battle moves */
        const int idx = i < r->n_party ? r->party_order[i] : -1;
        if (i < r->n_party && (idx < 0 || idx >= r->n_party)) {
          BAD("party order slot %d points at party[%d] of %d", i, idx, r->n_party);
          continue;
        }
        const int exp = i >= r->n_party ? BV_BALL_EMPTY : r->party[idx].b.hp > 0 ? BV_BALL_ALIVE : BV_BALL_FAINTED;
        const int stored = i >= r->n_party ? BV_BALL_EMPTY : r->party[i].b.hp > 0 ? BV_BALL_ALIVE : BV_BALL_FAINTED;
        if (opts->party_balls[i] != exp) BAD("party tray slot %d shows %d, the party has %d", i, opts->party_balls[i], exp);
        if (exp != stored) reordered = true;
        if (opts->party_balls[i] == BV_BALL_FAINTED) n_fainted_balls++;
      }
      if (reordered) n_reordered_trays++;
    }
  }
  const gc_mon* me=acting_mon(r);
  if(!opts||opts->command_slot!=r->screen.slot||!me)BAD("command actor differs from run");
  /* a double battle (the run's, not the final boss' second phase) with one Pokemon of the player's able to fight shows it in the centre once the
   * turn that left it alone is over; with two it stands in its column */
  if (r->double_battle) {
    int able = 0;
    for (int i = 0; i < r->n_party; i++) able += r->party[i].b.hp > 0;
    if (W.centred != (able < 2)) BAD("a double with %d Pokemon able to fight is asked a command with the player %s", able, W.centred ? "centred" : "in its columns");
    n_centred_commands += W.centred;
  }
  bool enemy=false;
  for(int field=0;field<4;field++){
    const pr_pokemon *p=r->bt.field[field];int index=screen_slot(field);
    bool active=p&&p->on_field&&p->hp>0;
    if(!active){if(W.present[index])BAD("field%d still displayed without an active Pokemon",field);continue;}
    if(field>=2)enemy=true;
    if(!W.present[index]){BAD("field%d active but absent from screen",field);continue;}
    const bv_mon *a=&W.mon[index];const pr_form *form=pr_shown_form(&r->bt,p);
    int gender=pr_shows_illusion(&r->bt,p)?pr_apparent_gender(p,true):pr_get_gender(p);
    if(a->species!=form->species||a->level!=p->level||a->hp!=p->hp||a->max_hp!=p->stats[STAT_HP])
      BAD("field%d screen %d L%d %d/%d, run %d L%d %d/%d",field,a->species,a->level,a->hp,a->max_hp,form->species,p->level,p->hp,p->stats[STAT_HP]);
    /* a fusion's second Pokemon in the form the run has it in (Schooling, Zen Mode...: its form change is no event of the snapshots, the converter tells the screen) */
    if(p->fusion_species&&!pr_shows_illusion(&r->bt,p)&&a->fusion_species==p->fusion_species&&a->fusion_form!=p->fusion_form)
      BAD("field%d screen shows the second Pokemon %d in form %d, run %d",field,p->fusion_species,a->fusion_form,p->fusion_form);
    if(a->form!=form->form_index||a->gender!=gender||a->shiny!=p->shiny||a->variant!=p->variant)
      BAD("field%d displayed form/gender/shiny identity differs: species%d shown %d/%d/%d/%d live %d/%d/%d/%d",field,form->species,a->form,a->gender,a->shiny,a->variant,form->form_index,gender,p->shiny,p->variant);
    for(int stat=0;stat<7;stat++)if(a->stat_stages[stat]!=p->stat_stages[stat])BAD("field%d stage%d differs",field,stat);
    /* the boss's box: the wide one and its dividers need the segments, and the shields the screen shows are the battle's */
    if(a->boss!=p->is_boss||a->boss_segments!=p->boss_segments||a->boss_segment_index!=p->boss_segment_index)
      BAD("field%d screen boss %d %d/%d, run %d %d/%d",field,a->boss,a->boss_segment_index,a->boss_segments,p->is_boss,p->boss_segment_index,p->boss_segments);
  }
  if(!enemy)BAD("asked command with no enemy");
  if (custom_on) {
    cr_view v;
    cr_view_get(&v);
    if (v.rematch_enemy) {
      n_rematch_cmds++;
      if (opts->can_run) BAD("the command menu against a rematch enemy offers Run (wave %d)", r->wave);
    }
  }
  if (offer_shown) {
    /* the first command after a rematch offer: if the run's enemy is the Nemesis the intro showed, it never left; if not, the Nemesis went back
     * and the wave's own enemy came out (the identity check above says the screen's enemy is the run's) */
    cr_view v;
    cr_view_get(&v);
    if (cr_stats_get()->wins + cr_stats_get()->losses != offer_results) {
      /* taken, and over before any command was asked: the player's move was already queued (a two-turn move charging since the wave
       * before), so this command is a later wave's and its enemy is not the offer's */
      if (offer_withdrawn) BAD("the Nemesis of an accepted rematch went back to its ball");
      n_offer_kept++;
    } else if (v.rematch_enemy) {
      if (offer_withdrawn) BAD("the Nemesis of an accepted rematch went back to its ball");
      if (r->enemy[0].b.species != offer_shown) BAD("the rematch enemy is species %d, the intro showed %d", r->enemy[0].b.species, offer_shown);
      n_offer_kept++;
    } else {
      if (!offer_withdrawn && r->enemy[0].b.species != offer_shown) BAD("an offer that was not taken left the Nemesis (species %d) on screen over the wave's own enemy (%d)", offer_shown, r->enemy[0].b.species);
      n_offer_swapped++;
    }
    offer_shown = 0;
    offer_withdrawn = false;
  }
  if(me){
    const bv_mon *a=&W.mon[screen_slot(r->screen.slot)];
    if(a->n_moves!=PR_N_MOVES(&me->b))BAD("fight menu move count differs for actor%d",r->screen.slot);
    for(int i=0;i<PR_N_MOVES(&me->b)&&i<4;i++){
      int base=pr_moves[PR_MOVES(&me->b)[i]].pp,step=base/5<1?1:base/5;
      int max=PR_MAX_PP(&me->b)[i]>0?PR_MAX_PP(&me->b)[i]:base+PR_PP_UP(&me->b)[i]*step;
      if(a->moves[i]!=PR_MOVES(&me->b)[i]||a->pp_left[i]!=max-PR_PP_USED(&me->b)[i])BAD("fight menu move/PP differs for actor%d slot%d",r->screen.slot,i);
    }
  }
  if (save_on && gc_run_can_save(r) && save_point_asked(r)) return;
  /* the first command is asked only once every "Will you switch?" of the start (one per Pokemon in a double battle) is answered */
  if (rs_run()->eng.awaiting_confirm) BAD("a command was asked with a Will you switch? still waiting");
  W.opts = *opts;
  W.on_command = on_command;
  W.command_arg = arg;
  W.asking = true;
  if (quit_on) {
    if (!opts->on_menu) BAD("a command was asked with no menu hook (START would do nothing) in a run that has an app around");
    if (++W.menu_asks % 7 == 0) W.menu_try = true;
  }
}

/* The target choice of a single-target move in a double: answered with the same rolls the option list it replaced took (cancel 1 in 7, else
 * one of the targets in field order), so every run plays as it did */
void bv_ask_target(const bv_target_opts* opts, void (*on_target)(int, void*), void* arg) {
  n_options++;
  const gc_screen* sc = gc_run_screen(rs_run());
  if (sc->kind != GC_SCREEN_TARGET) BAD("a target choice was asked on screen %d", sc->kind);
  int n = 0;
  for (int f = 0; f < 4; f++) {
    if (opts->ok[f] != sc->target_ok[f]) BAD("target %d offered %d, game-core says %d", f, opts->ok[f], sc->target_ok[f]);
    n += opts->ok[f];
  }
  if (n < 2) BAD("a target choice with %d targets", n);
  if (opts->slot != sc->slot) BAD("the target choice is for slot %d, the screen's is %d", opts->slot, sc->slot);
  if (!opts->title || !opts->title[0]) BAD("the target choice has no move name");
  W.target = *opts;
  W.target.title = NULL;
  W.target_done = on_target;
  W.target_arg = arg;
}

/* ---- menus ---- */
void ui_push_options(const char* const* labels, int n, bool can_cancel, void (*on_done)(int, void*), void* arg) {
  n_options++;
  if (n <= 0) BAD("an option list with no options");
  for (int i = 0; i < n; i++)
    if (!labels[i] || !labels[i][0]) BAD("option %d of %d has no label", i, n);
  W.opt_done = on_done;
  W.opt_arg = arg;
  W.opt_n = n;
  for (int i = 0; i < n && i < 40; i++) snprintf(W.opt_label[i], sizeof W.opt_label[i], "%s", labels[i]);
  W.opt_cancel = can_cancel;
}

void ui_push_confirm(void (*on_done)(int yes, void* arg), void* arg) {
  W.confirm_done = on_done;
  W.confirm_arg = arg;
  /* CheckSwitchPhase: the question is the text the Yes / No opens under, not another line written after it (lorenzo, 2026-11-15: the biome's
   * weather text stood there: "it started to snow   Yes / No") */
  if (gc_run_screen(rs_run())->kind == GC_SCREEN_CHECK_SWITCH && !strstr(W.last_text, "switchQuestion"))
    BAD("the Yes / No of a Will you switch? opens under \"%s\"", W.last_text);
  /* On a switch screen the only yes / no is the full-party question: the party and the Pokemon about to be caught are noted now */
  const gc_run* r = rs_run();
  const gc_screen* sc = gc_run_screen(r);
  if (sc->kind == GC_SCREEN_SWITCH && !REL.armed) {
    if (r->n_party != 6 || sc->party < 0 || sc->party >= r->n_enemy) {
      BAD("a switch screen asked yes / no with %d in the party and the caught Pokemon %d", r->n_party, sc->party);
      return;
    }
    REL.armed = true;
    REL.pick = -1;
    REL.n = r->n_party;
    REL.releases0 = rs_stats_get()->releases;
    REL.kept0 = rs_stats_get()->kept_out;
    for (int i = 0; i < REL.n; i++) {
      const pr_pokemon* p = &r->party[r->party_order[i]].b;
      REL.id[i] = p->id;
      REL.species[i] = p->species;
    }
    REL.caught_id = r->enemy[sc->party].b.id;
    REL.caught_species = r->enemy[sc->party].b.species;
    for (int i = 0; i < REL.n; i++)
      for (int j = 0; j < i; j++)
        if (REL.id[i] == REL.id[j] || REL.id[i] == REL.caught_id) BAD("two Pokemon with the id %u", REL.id[i]);
  }
  if (sc->kind == GC_SCREEN_EVOLVE && !EVO.armed) {
    EVO.armed = true;
    EVO.party_idx = sc->party;
    EVO.species_before = r->party[sc->party].b.species;
    EVO.fusion_before = r->party[sc->party].b.fusion_species;
    EVO.species_target = sc->species;
    EVO.n_moves_before = r->party[sc->party].b.n_moves;
    for (int i = 0; i < EVO.n_moves_before && i < 4; i++) EVO.moves_before[i] = r->party[sc->party].b.moves[i];
    EVO.choice = -1;
  }
}

/* The full-party question after a catch (ui_push_catch_room): the Yes / No box above answers it as it always did (the same rolls, so no run changes),
 * and every third catch has the caught Pokemon's Summary looked at first (no roll), then the question again. Looking must change nothing: the
 * party, the stats counters and both RNG streams are the same when the Summary closes. */
#define CATCH_LOOK_EVERY 3
static struct {
  void (*done)(int, void*);
  void* arg;
  int catches;       /* catches with a full party asked about */
  bool looked;       /* this catch's Summary was looked at */
  bool looking;      /* the question was answered Summary and the app has yet to open it */
  bool open;         /* the Summary is up */
  void (*closed)(void*);
  void* closed_arg;
  pr_rng rng_run, rng_battle;
  int releases, kept_out, n_party, n_enemy;
  uint32_t party_id[6], caught_id;
  int caught_hp, party_hp[6];
} CR;
static int n_catch_looks;

static void catch_room_adapter(int yes, void* arg) {
  (void)arg;
  void (*d)(int, void*) = CR.done;
  CR.done = NULL;
  if (d) d(yes ? CATCH_ROOM_YES : CATCH_ROOM_NO, CR.arg);
}

void ui_push_catch_room(void (*on_done)(int answer, void* arg), void* arg) {
  const gc_run* r = rs_run();
  if (r->screen.kind != GC_SCREEN_SWITCH) BAD("the full-party question was asked on screen %d", r->screen.kind);
  if (!REL.armed) {
    CR.catches++;
    CR.looked = false;
  }
  CR.done = on_done;
  CR.arg = arg;
  ui_push_confirm(catch_room_adapter, NULL);
}

/* Summary: answered before any roll. The app opens the Summary of the caught Pokemon (ps_open_summary below) and asks again when it closes. */
static bool catch_room_look(void) {
  if (W.confirm_done != catch_room_adapter || CR.looked || CR.catches % CATCH_LOOK_EVERY != 1) return false;
  const gc_run* r = rs_run();
  const rs_stats* st = rs_stats_get();
  W.confirm_done = NULL;
  CR.looked = CR.looking = true;
  CR.rng_run = r->run.rng;
  CR.rng_battle = r->bt.battle_rng;
  CR.releases = st->releases;
  CR.kept_out = st->kept_out;
  CR.n_party = r->n_party;
  CR.n_enemy = r->n_enemy;
  for (int i = 0; i < r->n_party && i < 6; i++) {
    CR.party_id[i] = r->party[i].b.id;
    CR.party_hp[i] = r->party[i].b.hp;
  }
  CR.caught_id = r->enemy[r->screen.party].b.id;
  CR.caught_hp = r->enemy[r->screen.party].b.hp;
  n_catch_looks++;
  void (*d)(int, void*) = CR.done;
  CR.done = NULL;
  d(CATCH_ROOM_SUMMARY, CR.arg);
  if (CR.looking) BAD("the Summary answer did not open the Summary");
  return true;
}

void ps_open_summary(const void* run, const void* mon, void (*on_closed)(void*), void* arg) {
  const gc_run* r = rs_run();
  if (!CR.looking || CR.open) BAD("a Summary was opened that no question asked for");
  CR.looking = false;
  if (run != (const void*)r) BAD("the Summary was given another run");
  if (r->screen.kind != GC_SCREEN_SWITCH || r->screen.party < 0 || r->screen.party >= r->n_enemy) {
    BAD("the Summary was opened on screen %d", r->screen.kind);
    return;
  }
  if (mon != (const void*)&r->enemy[r->screen.party]) BAD("the Summary is of another Pokemon than the one caught");
  if (!on_closed) BAD("the Summary has no way back to the question");
  CR.open = true;
  CR.closed = on_closed;
  CR.closed_arg = arg;
}

static void catch_room_close(void) {
  const gc_run* r = rs_run();
  const rs_stats* st = rs_stats_get();
  CR.open = false;
  if (memcmp(&CR.rng_run, &r->run.rng, sizeof CR.rng_run) || memcmp(&CR.rng_battle, &r->bt.battle_rng, sizeof CR.rng_battle))
    BAD("looking at the caught Pokemon advanced a random stream");
  if (st->releases != CR.releases || st->kept_out != CR.kept_out) BAD("looking at the caught Pokemon released or let one go");
  if (r->n_party != CR.n_party || r->n_enemy != CR.n_enemy) BAD("looking at the caught Pokemon changed the party (%d, was %d)", r->n_party, CR.n_party);
  for (int i = 0; i < CR.n_party && i < 6; i++)
    if (r->party[i].b.id != CR.party_id[i] || r->party[i].b.hp != CR.party_hp[i]) BAD("looking at the caught Pokemon changed party slot %d", i);
  if (r->enemy[r->screen.party].b.id != CR.caught_id || r->enemy[r->screen.party].b.hp != CR.caught_hp) BAD("looking changed the caught Pokemon");
  if (!REL.armed) BAD("the full-party question was lost while its Summary was up");
  void (*f)(void*) = CR.closed;
  CR.closed = NULL;
  f(CR.closed_arg);
}

static void evo_check(void) {
  if (!EVO.armed || EVO.choice == -1) return;
  EVO.armed = false;
  const gc_run* r = rs_run();
  if (EVO.party_idx < 0 || EVO.party_idx >= r->n_party) {
    BAD("evolution party index %d out of bounds (n_party %d)", EVO.party_idx, r->n_party);
    return;
  }
  int current_species = r->party[EVO.party_idx].b.species;
  const int current_fusion = r->party[EVO.party_idx].b.fusion_species;
  if (EVO.choice == 1) {
    /* the base species evolves and the fusion half stays, or (a fused member) the fusion half evolves and the base stays */
    const bool base_evolved = current_species == EVO.species_target && current_fusion == EVO.fusion_before;
    const bool fusion_evolved = EVO.fusion_before && current_fusion == EVO.species_target && current_species == EVO.species_before;
    if (!base_evolved && !fusion_evolved) {
      BAD("party slot %d holds species %d (fusion %d) after evolution, expected target species %d (it was %d, fusion %d)",
          EVO.party_idx, current_species, current_fusion, EVO.species_target, EVO.species_before, EVO.fusion_before);
      return;
    }
    if (fusion_evolved && !base_evolved) n_evo_fusion++;
    n_evo_checked++;
    uint16_t mv[16];
    const int n = gc_evolution_moves(&r->party[EVO.party_idx], mv, 16);
    EVM.pending = !custom_strong;   /* a party the strong mode set to level 100 gets moves the evolution check does not expect */
    EVM.party_idx = EVO.party_idx;
    EVM.n_moves_before = EVO.n_moves_before;
    EVM.n = 0;
    for (int i = 0; i < n; i++) {
      bool known = false;
      for (int k = 0; k < EVO.n_moves_before; k++) known |= EVO.moves_before[k] == mv[i];
      if (pr_moves[mv[i]].unimplemented || (known && mv[i] != MOVE_ID_SKETCH)) continue;
      EVM.move[EVM.n] = mv[i];
      EVM.offered[EVM.n++] = false;
    }
  } else {
    if (current_species != EVO.species_before || current_fusion != EVO.fusion_before) {
      BAD("party slot %d holds species %d (fusion %d) after cancelled evolution, expected original species %d (fusion %d)",
          EVO.party_idx, current_species, current_fusion, EVO.species_before, EVO.fusion_before);
      return;
    }
    n_cancel_checked++;
  }
}

/* Once the screen has moved past the learn dialogs: every evolution move must have been learned or offered */
static void evo_move_check(void) {
  if (!EVM.pending) return;
  const gc_run* r = rs_run();
  const gc_screen* sc = gc_run_screen(r);
  if (sc->kind == GC_SCREEN_LEARN_MOVE || sc->kind == GC_SCREEN_NONE) return;
  EVM.pending = false;
  const pr_pokemon* p = &r->party[EVM.party_idx].b;
  for (int i = 0; i < EVM.n; i++) {
    bool in_moves = false;
    for (int k = 0; k < p->n_moves; k++) in_moves |= p->moves[k] == EVM.move[i];
    /* a full moveset always gets the dialog; with room the move is simply learned */
    const bool ok = EVM.offered[i] || (EVM.n_moves_before < 4 && in_moves);
    if (!ok) {
      BAD("evolution move %d of party slot %d (species %d, %d moves before) was neither learned nor offered in the learn dialog",
          (int)EVM.move[i], EVM.party_idx, p->species, EVM.n_moves_before);
      return;
    }
    n_evo_moves_checked++;
  }
}

/* The question was answered: the party must be the one before, with the released member's place taken by the caught Pokemon (game-core
 * splices it in at the cursor, except that releasing the last place puts it one before: the party screen's RELEASE mode), or, when it
 * was let go, the same party */
static void rel_check(void) {
  const rs_stats* st = rs_stats_get();
  if (!REL.armed || (st->releases == REL.releases0 && st->kept_out == REL.kept0)) return;
  REL.armed = false;
  const gc_run* r = rs_run();
  uint32_t id[6];
  int species[6];
  if (r->n_party != REL.n) {
    BAD("the party has %d members after a full-party catch, it had %d", r->n_party, REL.n);
    return;
  }
  for (int i = 0; i < REL.n; i++) {
    const pr_pokemon* p = &r->party[r->party_order[i]].b;
    id[i] = p->id;
    species[i] = p->species;
  }
  uint32_t want_id[6];
  int want_species[6];
  memcpy(want_id, REL.id, sizeof want_id);
  memcpy(want_species, REL.species, sizeof want_species);
  if (st->releases != REL.releases0) {
    int k = -1;
    for (int i = 0; i < REL.n; i++) {
      bool still = false;
      for (int j = 0; j < REL.n; j++) still |= id[j] == REL.id[i];
      if (still) continue;
      if (k >= 0) BAD("two members left the party for one catch");
      k = i;
    }
    if (k < 0) {
      BAD("a member was released and all of them are still in the party");
      return;
    }
    if (REL.pick >= 0 && k != REL.pick) BAD("the player picked place %d in the release list, place %d left the party", REL.pick, k);
    want_id[k] = REL.caught_id;
    want_species[k] = REL.caught_species;
    if (k == REL.n - 1 && k > 0) {
      const uint32_t ti = want_id[k - 1];
      const int ts = want_species[k - 1];
      want_id[k - 1] = want_id[k];
      want_species[k - 1] = want_species[k];
      want_id[k] = ti;
      want_species[k] = ts;
    }
    n_rel_checked++;
  } else {
    n_decl_checked++;
  }
  /* The question is asked inside the turn that threw the ball, so a forced replacement of a lead that fainted earlier in that turn can
   * still follow the answer: a switch swaps the two places in the party list. That is the only reorder let through: exactly two
   * places exchanged, the one that held the fainted lead (HP 0, off the field) and the one that held the member now on the field. */
  bool differs = false;
  for (int i = 0; i < REL.n; i++) differs |= id[i] != want_id[i];
  if (differs) {
    int a = -1, b = -1, nd = 0;
    for (int i = 0; i < REL.n; i++)
      if (id[i] != want_id[i]) {
        nd++;
        if (a < 0) a = i; else b = i;
      }
    bool swapped = nd == 2 && id[a] == want_id[b] && id[b] == want_id[a];
    if (swapped) {
      const pr_pokemon *fainted = NULL, *entered = NULL;
      for (int i = 0; i < r->n_party; i++) {
        if (r->party[i].b.id == want_id[a]) fainted = &r->party[i].b;
        if (r->party[i].b.id == want_id[b]) entered = &r->party[i].b;
      }
      swapped = fainted && entered && fainted->hp == 0 && !fainted->on_field && entered->hp > 0 && entered->on_field;
    }
    if (swapped) {
      const uint32_t ti = want_id[a];
      want_id[a] = want_id[b];
      want_id[b] = ti;
      const int ts = want_species[a];
      want_species[a] = want_species[b];
      want_species[b] = ts;
      n_rel_replaced++;
    }
  }
  for (int i = 0; i < REL.n; i++)
    if (id[i] != want_id[i] || species[i] != want_species[i])
      BAD("party slot %d holds species %d (id %u) after the full-party catch, expected species %d (id %u)", i, species[i], id[i],
          want_species[i], want_id[i]);
}

void ps_open(const pr_battle* bt, ps_mode mode, void (*on_pick)(int slot, int option, void* arg), void* arg) {
  n_party_opens++;
  if (mode == PS_RELEASE) {
    /* the real party screen (menus/party.c) in RELEASE mode: the player's actions go in as buttons */
    if (!REL.armed) BAD("the release list opened without the question before it");
    pf_open_release(bt, on_pick, arg);
    W.rel_open = true;
    return;
  }
  W.party_pick = on_pick;
  W.party_arg = arg;
  W.party_bt = bt;
  W.party_mode = mode;
}
void ps_set_run(const void* gc_run_ptr) { (void)gc_run_ptr; }
static void fo_close(void);
void ps_close(void) {
  fo_close();
  W.party_pick = NULL;
  if (W.rel_open) pf_close();
  W.rel_open = false;
}

void rh_open_shop(const shop_ui_args* args, const shop_ui_events* ev) {
  n_shops++;
  music_reward();
  if (!args || !args->screen || !ev) {
    BAD("the shop opened with no screen or no callbacks");
    return;
  }
  X.shop = true;
  X.screen = *args->screen;
  X.shop_args = *args;
  X.shop_args.screen = &X.screen;
  X.shop_ev = *ev;
  /* a Daily Run has no shop (gameMode.getShopStatus()): after a catch its screen has no options either, and upstream opens it all the same (Transfer, Check Team, Skip) */
  if (!X.screen.n_options && !X.screen.n_shop && rs_run()->run.mode != GAME_MODES_DAILY) BAD("the reward screen opened with nothing on offer");
}

void rh_open_biome_map(const biome_map_args* args, const biome_map_events* ev) {
  n_maps++;
  if (!args || args->n_biomes <= 0 || !ev) BAD("the biome map opened with no biomes");
  X.biome = true;
  X.n_biomes = args ? args->n_biomes : 0;
  X.biome_ev = *ev;
}

void rh_close(void) {
  X.shop = X.biome = false;
  X.menu = NULL;
}
void rh_set_menu(void (*fn)(void*), void* arg) {
  X.menu = fn;
  X.menu_arg = arg;
}

/* The in-run menu (run_menu.c has its own host test): answered here at once, Yes and No alternately. It checks what the driver tells it. */
static bool g_menu_open;
/* Yes is only answered at a wave other than the one the last Yes was at: a quit sends the run back to the start of its battle, so a
 * Yes at every 14th prompt of a long battle would replay that battle forever. */
static int g_last_quit_wave = -1;
bool run_menu_is_open(void) { return g_menu_open; }
bool run_menu_open(const runmenu_args* a) {
  const gc_run* r = rs_run();
  n_menu_opened++;
  if (!quit_on) BAD("the in-run menu was opened in a run that is not testing it");
  if (a->turn != r->bt.turn) BAD("the menu was told turn %d, the battle is at turn %d", a->turn, r->bt.turn);
  if (a->unsaved) BAD("the menu was told the save failed, but every write went through");
  if (!a->on_quit) BAD("the menu has no Save and Quit to call");
  if (n_menu_opened % 2 == 0 || r->wave == g_last_quit_wave) {
    n_menu_no++;
    return true; /* backed out with B: the menu is gone and nothing else happens */
  }
  n_menu_yes++;
  g_last_quit_wave = r->wave;
  a->on_quit(a->arg);
  return true;
}

void ps_open_item(const void* run, int pmode, bool target_move, int tm_move, void (*on_pick)(int slot, int move_slot, void* arg), void* arg) {
  (void)run, (void)pmode, (void)tm_move;
  n_item_opens++;
  X.item_pick = on_pick;
  X.item_arg = arg;
  X.item_move = target_move;
  X.item_memory = false;
}

/* Keep the headless host's callback boundary aligned with the real adapter.
 * Real filtering, labels, scrolling and cancellation are in party_item_test. */
void ps_open_reward(const void* run,const char* key,bool target_move,int item_arg,void (*pick)(int,int,void*),void* arg) {
  ps_open_item(run,0,target_move,item_arg,pick,arg);
  X.item_memory=!strcmp(key,"MEMORY_MUSHROOM");
}

/* DNA Splicers' party screen: the driver picks two members the screen's filter allows (or backs out), as a person would */
static struct {
  void (*pick)(int keep, int donor, void* arg);
  void* arg;
} FU;
static int n_fuse_opens, n_fusions, n_fuse_back, n_previews, n_preview_back;
void ps_set_unsplice(void (*cb)(int party, void* arg), void* arg) { (void)arg; if (cb && rs_run()->fm.on) BAD("Unsplice was offered in Classic (Fusion), where it would lose a Pokemon"); }
void ps_open_fusion(const void* run, void (*on_pick)(int keep, int donor, void* arg), void* arg) {
  (void)run;
  n_fuse_opens++;
  FU.pick = on_pick;
  FU.arg = arg;
}

/* The preview before a fusion (fusion_preview.c has its own host test). Every second one is answered B first: the driver must ask for the two members
 * again with nothing changed, and the same pair is then taken with A. No random number is drawn, so the runs are the ones they were. */
static gc_fusion_preview_t g_preview;
bool fusion_preview_open(gc_run* run, int keep, int donor, void (*on_done)(bool go, void* arg), void* arg) {
  static bool again;
  if (!gc_fusion_preview(run, keep, donor, &g_preview)) return false;
  if (!again && ++n_previews % 2 == 0) {
    const int n = run->n_party;
    const uint32_t id = run->party[keep].b.id;
    n_preview_back++;
    on_done(false, arg);
    if (!FU.pick) BAD("B at the fusion preview did not ask for the two Pokemon again");
    if (run->n_party != n || run->party[keep].b.id != id || run->party[keep].b.fusion_species) BAD("B at the fusion preview changed the party");
    void (*f)(int, int, void*) = FU.pick;
    FU.pick = NULL;
    again = true;
    if (f) f(keep, donor, FU.arg);
    again = false;
    return true;
  }
  on_done(true, arg);
  return true;
}

/* Classic (Fusion) (RUNTEST_FUSION): the questions of fusion_ops.c and the PC are answered here at random; both files have their own host test
 * (fusion_ui_test). What is checked: every choice comes back to the screen it was made on, and nobody is lost or doubled on the way. */
static bool fusion_on;
static struct {
  void (*op)(int, ps_op, void*);
  void* arg;
  bool resumed;
  void (*pc)(const gc_choice*, void*);
  void* pc_arg;
  int pc_left;            /* choices to make before leaving the PC */
  int heads;              /* party + PC + second halves, before the choice */
  bool pending;
  int delta;              /* what the choice does to `heads` */
  int from;               /* the screen it was made on */
} FO;
static int n_op_scenes, n_ops[3], n_op_back, n_pcs, n_pc_fresh, n_pc_ops, n_pc_leaves, n_catch_room[3], n_op_checks;
static int fo_heads(const gc_run* r) {
  int n = r->n_party + gc_box_count(r);
  for (int i = 0; i < r->n_party; i++) n += r->party[i].b.fusion_species != 0;
  for (int i = 0; i < GC_BOX_SLOTS; i++) n += r->fm.box[i].species && r->fm.box[i].fusion_species;
  return n;
}
static void (*check_done)(void*);
static void fo_close(void) { check_done = NULL; FO.op = NULL; }
static void fo_expect(const gc_choice* c) {
  FO.pending = true;
  FO.heads = fo_heads(rs_run());
  n_op_scenes += c && c->kind == GC_CH_FUSE;
  FO.from = gc_run_screen(rs_run())->kind;
  FO.delta = 0;
  const gc_run* r = rs_run();
  if (c && c->kind == GC_CH_SPLIT && c->b != GC_SPLIT_NOBODY && c->c == GC_LEAVE_RELEASE) FO.delta = c->b >= 0 && c->b != c->a && r->party[c->b].b.fusion_species ? -2 : -1;
  if (c && c->kind == GC_CH_PC_RELEASE) FO.delta = r->fm.box[c->a].fusion_species ? -2 : -1;
}
/* the next reward screen, Check Team or PC after a choice (its moves were learned or not in between) */
static void fo_back(int kind) {
  if (!FO.pending) return;
  FO.pending = false;
  n_op_checks++;
  if (kind != FO.from) BAD("a fusion choice made on screen %d came back to screen %d", FO.from, kind);
  if (fo_heads(rs_run()) != FO.heads + FO.delta) BAD("%d Pokemon and halves after a fusion choice, %d before (expected %+d)", fo_heads(rs_run()), FO.heads, FO.delta);
}
void ps_set_fusion_ops(void (*on_op)(int, ps_op, void*), void* arg) { FO.op = on_op; FO.arg = arg; }
void ps_resume(void) { FO.resumed = true; }
static void fo_end(fop_done done, void* arg, const gc_choice* c) {
  if (rnd(6) == 0) {
    n_op_back++;
    FO.resumed = false;
    const bool party = gc_run_screen(rs_run())->kind == GC_SCREEN_REWARD;
    done(NULL, arg);
    if (party && !FO.resumed) BAD("the party screen was not given back after backing out of a fusion question");
    return;
  }
  fo_expect(c);
  done(c, arg);
}
void fop_fuse(gc_run* run, int member, fop_done done, void* arg) {
  int to = -1;
  for (int i = 0, k = (int)rnd((uint32_t)run->n_party); i < run->n_party && to < 0; i++, k = (k + 1) % run->n_party)
    if (k != member && gc_fusion_pickable(run, k)) to = k;
  const gc_choice c = {.kind = GC_CH_FUSE, .a = (int16_t)member, .b = (int16_t)to};
  if (to < 0) { FO.resumed = false; done(NULL, arg); return; }
  n_ops[0]++;
  fo_end(done, arg, &c);
}
void fop_unfuse(gc_run* run, int member, fop_done done, void* arg) {
  const bool full = run->n_party == 6;
  int who = !full ? GC_SPLIT_NOBODY : (int)rnd(8) - 2;
  if (full && who == GC_SPLIT_NOBODY) who = GC_SPLIT_SECOND;
  const gc_choice c = {.kind = GC_CH_SPLIT, .a = (int16_t)member, .b = (int16_t)who, .c = (int16_t)(rnd(4) && gc_box_count(run) < GC_BOX_SLOTS ? GC_LEAVE_PC : GC_LEAVE_RELEASE)};
  n_ops[1]++;
  fo_end(done, arg, &c);
}
void fop_reverse(gc_run* run, int member, fop_done done, void* arg) {
  (void)run;
  const gc_choice c = {.kind = GC_CH_REVERSE, .a = (int16_t)member};
  n_ops[2]++;
  fo_end(done, arg, &c);
}
void fop_make_room(gc_run* run, const char* name, const gc_mon* look, void (*done)(int, int, void*), void* arg) {
  if (run->n_party != 6 || !name[0]) BAD("room was asked for with %d in the party", run->n_party);
  /* a catch: the question can look at it (its Summary, in the real one: fusion_ui_test) */
  if (look != &run->enemy[run->screen.party]) BAD("the room question was not given the Pokemon that was caught");
  const int k = (int)rnd(5);
  if (k == 4) { done(GC_SPLIT_NOBODY, 0, arg); return; }   /* B: asked again */
  const bool pc = gc_box_count(run) < GC_BOX_SLOTS;
  const int heads = fo_heads(run), who = k == 1 || k == 3 ? (int)rnd(6) : GC_SPLIT_SECOND;
  const int caught = 1 + (run->enemy[run->screen.party].b.fusion_species != 0), gone = who >= 0 ? 1 + (run->party[who].b.fusion_species != 0) : 0;
  const bool keep = pc && k < 2;
  n_catch_room[keep ? who >= 0 ? 1 : 0 : 2]++;
  done(who, keep ? GC_LEAVE_PC : GC_LEAVE_RELEASE, arg);
  const int want = heads + (keep ? caught : who >= 0 ? caught - gone : 0);
  if (fo_heads(rs_run()) != want) BAD("a catch with a full party: %d Pokemon and halves, expected %d", fo_heads(rs_run()), want);
}
void pc_open(gc_run* run, bool fresh, void (*on_choice)(const gc_choice*, void*), void* arg) {
  if (!fusion_on || !run->fm.on || gc_run_screen(run)->kind != GC_SCREEN_PC) BAD("the PC opened outside its screen");
  if (fresh != (FO.pc_left < 0)) BAD("the PC says it is a %s visit", fresh ? "new" : "running");
  if (fresh) { n_pc_fresh++; FO.pc_left = (int)rnd(8); }
  n_pcs++;
  fo_back(GC_SCREEN_PC);
  FO.pc = on_choice;
  FO.pc_arg = arg;
}
/* one choice in the PC */
static void drive_pc(void) {
  void (*f)(const gc_choice*, void*) = FO.pc;
  FO.pc = NULL;
  gc_run* r = (gc_run*)rs_run();
  gc_choice c = {.kind = GC_CH_SKIP};
  if (FO.pc_left-- <= 0) {
    FO.pc_left = -1;
    n_pc_leaves++;
    f(&c, FO.pc_arg);
    return;
  }
  const int m = (int)rnd((uint32_t)r->n_party), box = (int)rnd(8);
  const bool there = r->fm.box[box].species != 0;
  int able = 0;
  for (int i = 0; i < r->n_party; i++) able += i != m && r->party[i].b.hp > 0;
  bool party = false;
  switch (rnd(8)) {
    case 0: case 1: if (able) c = (gc_choice){.kind = GC_CH_PC_DEPOSIT, .a = (int16_t)m, .b = (int16_t)(there ? -1 : box)}; break;
    case 2: if (there && r->n_party < 6) c = (gc_choice){.kind = GC_CH_PC_WITHDRAW, .a = (int16_t)box}; break;
    case 3: if (there) c = (gc_choice){.kind = GC_CH_PC_SWAP, .a = (int16_t)m, .b = (int16_t)box}; break;
    case 4: if (there) c = (gc_choice){.kind = GC_CH_PC_MOVE, .a = (int16_t)box, .b = (int16_t)rnd(30)}; break;
    case 5: if (there) c = (gc_choice){.kind = GC_CH_PC_RELEASE, .a = (int16_t)box}; break;
    case 6: if (r->party[m].b.fusion_species) c = (gc_choice){.kind = GC_CH_REVERSE, .a = (int16_t)m}; break;
    case 7: party = r->n_party > 1 && gc_run_swap_party(r, 0, r->n_party - 1); break;
  }
  if (c.kind == GC_CH_SKIP && !party) { FO.pc = f; return; }   /* nothing to do it with: another one next time */
  n_pc_ops++;
  if (!party) fo_expect(&c);
  f(party ? NULL : &c, FO.pc_arg);
}
/* Check Team's options, as the party menu would call them */
static bool drive_check_ops(void) {
  if (!FO.op || rnd(100) < 25) return false;
  gc_run* r = (gc_run*)rs_run();
  const int m = (int)rnd((uint32_t)r->n_party);
  const bool fused = r->party[m].b.fusion_species != 0;
  if (!fused && r->n_party < 2) return false;
  FO.op(m, !fused ? PS_OP_FUSE : rnd(2) ? PS_OP_UNFUSE : PS_OP_REVERSE, FO.arg);
  return true;
}

/* the scene after every fusion: two single Pokemon and what they became, and every other time the pack isn't there */
static int n_fuse_scenes;
static void (*g_scene_done)(void*);
bool fusion_scene_open(const menu_mon* a, const menu_mon* b, const menu_mon* f, const char* name, void (*on_done)(void*), void* arg) {
  (void)arg;
  if (a->fusion || b->fusion || !f->fusion || f->species != a->species || f->fusion_species != b->species || !name[0])
    BAD("the fusion scene shows %d + %d = %d/%d", a->species, b->species, f->species, f->fusion_species);
  if (++n_fuse_scenes % 2) return false;
  if (g_scene_done) BAD("a fusion scene opened over another");
  g_scene_done = on_done;
  return true;
}
/* no Infinite Fusion pack here: no design is ever asked for (fusion_design_test has the picker) */
bool fdes_has_choice(const menu_mon* m) { (void)m; return false; }
bool fdes_custom_art(int species, int form, int fusion_species, int fusion_form) { (void)species, (void)form, (void)fusion_species, (void)fusion_form; return true; }
bool fusion_design_open(const menu_mon* m, void (*on_done)(bool, void*), void* arg) { (void)m, (void)on_done, (void)arg; BAD("the design picker was opened"); return false; }

void ps_open_transfer(const void* run, void (*on_move)(int, int, int, void*), void (*on_done)(void*), void* arg) {
  (void)run;
  n_manage++;
  MI.move = on_move;
  MI.done = on_done;
  MI.arg = arg;
}

/* The focused party harness exercises real Check Team widgets; the run driver
 * harness can also open/back out without inventing a reward choice. */
static void (*check_done)(void*);
static void* check_arg;
static void (*check_form)(int,int,void*);
static const gc_run* check_run;
static int check_cursor;
static struct {
  bool enabled,active;int stage,item,opens,form_events;
  gc_screen screen;gc_rqueue queue;
  pr_rng global,battle,run_rng;double money;
  int species,form,hp,count;
} FORM;
void ps_open_check(const void* run,int cursor,void (*form)(int,int,void*),
                   void (*pause)(int,bool,void*),void (*done)(void*),void* arg) {
  fo_back(GC_SCREEN_REWARD);
  (void)pause;check_run=run;check_cursor=cursor;check_form=form;check_done=done;check_arg=arg;FORM.opens++;
}

static int held_copies(const gc_run* r, const char* key, int16_t arg, uint32_t id) {
  int n = 0;
  for (int i = 0; i < r->n_items; i++)
    if (r->items[i].pokemon_id == id && !strcmp(r->items[i].key, key) && r->items[i].arg == arg) n += r->items[i].stack;
  return n;
}

/* one transfer (or discard) through the screen's callback, checked against tryTransferHeldItemModifier's rules, then out */
static void drive_manage_items(void) {
  const gc_run* r = rs_run();
  int cand[GC_MAX_ITEMS], nc = 0;
  for (int i = 0; i < r->n_items; i++) {
    const gc_item* it = &r->items[i];
    if (!it->pokemon_id || it->non_transferable || it->stack <= 0) continue;
    for (int p = 0; p < r->n_party; p++)
      if (r->party[p].b.id == it->pokemon_id) cand[nc++] = i;
  }
  if (!nc) BAD("Manage Items was offered with no transferable held item in the party");
  if (nc && r->n_party > 1) {
    const int src = cand[rnd((uint32_t)nc)];
    const gc_item it = r->items[src];
    int to = (int)rnd((uint32_t)r->n_party);
    if (r->party[to].b.id == it.pokemon_id) to = (to + 1) % r->n_party;
    const int qty = 1 + (int)rnd((uint32_t)it.stack);
    const uint32_t to_id = r->party[to].b.id;
    const int had_from = held_copies(r, it.key, it.arg, it.pokemon_id), had_to = held_copies(r, it.key, it.arg, to_id);
    const int max = gc_item_max_held(r, it.key, it.arg, &r->party[to]);
    /* Source TurnStatusEffectModifier.matchType deliberately ignores the
     * orb effect and constructor argument. An opposite orb occupies capacity
     * even though held_copies correctly counts zero literal incoming copies. */
    int matched = had_to;
    if (!strcmp(it.key,"FLAME_ORB") || !strcmp(it.key,"TOXIC_ORB")) {
      matched=0;
      for(int j=0;j<r->n_items;j++)if(r->items[j].pokemon_id==to_id &&
          (!strcmp(r->items[j].key,"FLAME_ORB") || !strcmp(r->items[j].key,"TOXIC_ORB"))){matched=r->items[j].stack;break;}
    }
    const int n_before = r->n_items;
    if (rnd(100) < 15) {
      MI.move(src, 1, -1, MI.arg);
      n_discards++;
      if (held_copies(r, it.key, it.arg, it.pokemon_id) != had_from - 1) BAD("a discard of 1 %s left the wrong count", it.key);
    } else {
      MI.move(src, qty, to, MI.arg);
      trail_add("manage: %d %s/%d from id %u to party %d (had %d)", qty, it.key, it.arg, (unsigned)it.pokemon_id, to, had_to);
      const int now_from = held_copies(r, it.key, it.arg, it.pokemon_id), now_to = held_copies(r, it.key, it.arg, to_id);
      const int moved = had_from - now_from;
      if (now_to - had_to != moved) BAD("a transfer of %s lost or made copies (%d left, %d arrived)", it.key, moved, now_to - had_to);
      if (matched > 0 && matched < max && moved != (qty < max - matched ? qty : max - matched))
        BAD("a transfer of %d %s onto a matching stack of %d (max %d) moved %d", qty, it.key, matched, max, moved);
      if (matched > 0 && matched >= max && moved) BAD("a transfer onto a full matching stack of %s moved %d", it.key, moved);
      if (!matched && moved != qty) BAD("a transfer of %d %s to a Pokemon without a matching item moved %d", qty, it.key, moved);
      if (moved) {
        n_transfers++;
        n_transfer_copies += moved;
        if (r->items[r->n_items - 1].pokemon_id != to_id || strcmp(r->items[r->n_items - 1].key, it.key))
          BAD("the transferred %s is not at the end of the list (addModifier)", it.key);
      } else {
        n_transfer_refused++;
        if (r->n_items != n_before) BAD("a refused transfer changed the item list");
      }
    }
  }
  void (*d)(void*) = MI.done;
  MI.move = NULL;
  MI.done = NULL;
  d(MI.arg);
}

void ball_menu_open(const int counts[BALL_TYPES], void (*on_pick)(int ball, void* arg), void* arg) {
  n_balls++;
  memcpy(W.ball_counts_copy, counts, sizeof W.ball_counts_copy);
  W.ball_pick = on_pick;
  W.ball_arg = arg;
}

/* the learn dialog: menus' learn_move_start shows a message, asks yes / no, takes the move to forget, shows a last
 * message and ends */
static const ps_learn_host* LH;
static int learn_forget_ally_only = -1;
static bool learn_decline_ally_only;
static void dlg_end_text_done(void* c) {
  (void)c;
  learn_forget_ally_only = -1;
  learn_decline_ally_only = false;
  LH->on_end(LH->host);
}
static void dlg_yes(void* c) {
  (void)c;
  int forget = (int)rnd(5) - 1;
  if (learn_forget_ally_only >= 0) forget = learn_forget_ally_only;
  LH->on_result(LH->host, forget);
  LH->show_text(LH->host, "learned or not", true, dlg_end_text_done, NULL);
}
static void dlg_no(void* c) {
  (void)c;
  LH->on_result(LH->host, -1);
  LH->show_text(LH->host, "not learned", true, dlg_end_text_done, NULL);
}
static void dlg_text_done(void* c) {
  (void)c;
  LH->confirm(LH->host, dlg_yes, dlg_no, NULL);
}
void ps_learn_move(const pr_battle* bt, int party_slot, int move, int trainer_id, const ps_learn_host* host) {
  (void)trainer_id;
  learn_forget_ally_only = -1;
  learn_decline_ally_only = !bt->double_battle && pr_moves[move].target == MOVE_TARGET_NEAR_ALLY;
  n_dialogs++;
  if (party_slot < 0 || party_slot >= bt->n_party[0]) BAD("learn dialog for slot %d of %d", party_slot, bt->n_party[0]);
  if (EVM.pending) {
    /* the dialog's slot is the battle place of the party member (party_order), not its party index */
    const gc_run* r = rs_run();
    for (int k = 0; k < r->n_party; k++) {
      if (r->party_order[k] != EVM.party_idx || k != party_slot) continue;
      for (int i = 0; i < EVM.n; i++)
        if (EVM.move[i] == (uint16_t)move && !EVM.offered[i]) {
          EVM.offered[i] = true;
          break;
        }
    }
  }
  /* In singles, replace an ally-only move when learning a move that can
   * target the user or opponent. Helping Hand with no ally spends no PP in
   * the pinned source and can otherwise leave both sides in a stalemate. */
  if (!bt->double_battle && party_slot >= 0 && party_slot < bt->n_party[0]
      && pr_moves[move].target != MOVE_TARGET_NEAR_ALLY) {
    const pr_pokemon* p = bt->party[0][party_slot];
    for (int i = 0; i < p->n_moves; i++)
      if (pr_moves[p->moves[i]].target == MOVE_TARGET_NEAR_ALLY) {
        learn_forget_ally_only = i;
        break;
      }
  }
  LH = host;
  host->show_text(host->host, "wants to learn a move", true, dlg_text_done, NULL);
}

/* ------------------------------------------------------------------ the fake player */

/* The fake player's better half: heal who needs it, revive the fainted, eat Rare Candies */
static int smart_option(int pick) {
  const gc_run* r = rs_run();
  if (!strncmp(W.opt_label[0], "Species_", 8)) {
    /* a party list (the Pokemon a reward is used on): the most hurt one that is alive */
    int best = pick;
    double worst = 2;
    for (int i = 0; i < W.opt_n && i < r->n_party; i++) {
      const pr_pokemon* p = &r->party[i].b;
      double f = p->stats[STAT_HP] ? (double)p->hp / p->stats[STAT_HP] : 1;
      if (f < worst) worst = f, best = i;
    }
    return best;
  }
  if (!strncmp(W.opt_label[0], "Move_", 5)) return pick;
  for (int i = 0; i < W.opt_n; i++)
    if (strstr(W.opt_label[i], "Revive") || strstr(W.opt_label[i], "Potion") || strstr(W.opt_label[i], "Rare Candy")) return i;
  return pick;
}

/* One additional directed run follows the unchanged seeded runs. Its strong
 * party exercises a real trainer victory; it does not replace any random case
 * or relax the music coverage floor. */
static bool trainer_music_fixture;
static int trainer_music_victories;
/* RUNTEST_CUSTOM=strong retains its existing wave-36 fixture. */
static void strong_cheat(void) {
  if (!trainer_music_fixture) {
    if (!custom_on || !custom_strong) return;
    cr_view v;
    cr_view_get(&v);
    if (!v.active || v.sched.state == CC_SCHED_NO_CANDIDATE) return;
  }
  gc_run* r = (gc_run*)rs_run();
  if (save_on && gc_run_can_save(r)) return;   /* the first turn is in the slot as it is: the slot check compares the two at every ask */
  if (trainer_music_fixture ? M.victories > trainer_music_victories : r->wave > 36) {
    for (int i = 0; i < r->n_party; i++) r->party[i].b.hp = r->party[i].b.hp > 1 ? 1 : r->party[i].b.hp;
    const gc_mon* f = gc_field_mon(r, 0);
    for(int field=0;field<2;field++){const pr_pokemon *p=r->bt.field[field];if(p&&W.present[screen_slot(field)])W.mon[screen_slot(field)].hp=p->hp;}
    return;
  }
  for (int i = 0; i < r->n_party; i++) {
    /* Healing a fainted off-field slot without a revival/summon phase creates
     * an impossible presentation state. Keep this strength fixture legal. */
    if(r->party[i].b.hp<=0)continue;
    if (r->party[i].b.level < 100) {
      r->party[i].b.level = 100;
      gc_mon_recalc(r, &r->party[i]);
    }
    r->party[i].b.hp = r->party[i].b.stats[0];
  }
  /* Fixture-only stat changes have no gameplay event: update both displayed allies. */
  for(int field=0;field<2;field++){
    const pr_pokemon *p=r->bt.field[field];int i=screen_slot(field);
    if(p&&W.present[i]){W.mon[i].level=p->level;W.mon[i].max_hp=p->stats[0];W.mon[i].hp=p->hp;}
  }
}

/* A custom run just ended: what the app does at its end (the defeat's report, the Nemesis if the faint hook named the finisher, the slot) */
static void custom_commit(void) {
  const cs_result res = cs_commit_defeat(co_report_get(), rs_custom_defeat());
  CU.commits++;
  if (res.outcome != CS_STORED && res.outcome != CS_REPLAYED) BAD("a custom run's report was not stored (outcome %d)", (int)res.outcome);
  if (res.outcome == CS_STORED && res.commit.record_id && res.commit.refusal == CC_SUPPORT_OK) CU.nemeses++;
  else if (rs_custom_defeat()) {
    CU.store_refused++;
    if (res.commit.refusal > 0 && res.commit.refusal < CC_REFUSE_COUNT_) CU.refusal[res.commit.refusal]++;
  }
  else CU.no_finisher++;
  cr_clear(0);
  const cc_meta* m = cs_meta();
  if (!m || cc_meta_validate(m) != CC_OK) BAD("the remembered enemies no longer validate after a run");
}

/* One thing the UI was waiting on is answered. False when nothing is pending. */
/* RUNTEST_LOCK: the Lock Capsule through the app's own reward-screen callbacks (run_screen.c) over the real game-core. On the first reward
 * screen of the process the player gets the capsule and presses Lock Rarities, then Reroll, then Lock Rarities again. Fails when
 * Lock Rarities rerolls or charges anything (the old wiring answered Reroll with the lock switch instead of a reroll), when the screen
 * does not say what game-core has, when the cursor does not stay on the button, when the price is not the upstream formula
 * (getRerollCost: 250 x ceil(wave / 10) x 2^rerollCount, or the options' tier values added up while the lock is on), when the
 * Reroll with the lock on does not charge the price that was on the screen, or when it changes a tier. */
static struct {
  bool enabled;
  int stage;
  double money, cost;
  int n_options, wave;
  int8_t tier[GC_MAX_OPTIONS];
  const char* key[GC_MAX_OPTIONS];
  bool upgraded;
} LOCK;

static double lock_expected_cost(const gc_screen* sc, bool locked, int reroll_count, int wave) {
  static const double tier_value[5] = {50, 125, 300, 750, 2000};
  double base = 250;
  if (locked) {
    base = 0;
    for (int i = 0; i < sc->n_options; i++) base += tier_value[sc->options[i].tier < 0 || sc->options[i].tier > 4 ? 0 : sc->options[i].tier];
  }
  return floor(ceil(wave / 10.0) * base * pow(2.0, reroll_count));
}

static void lock_keep(const gc_run* r, const gc_screen* sc) {
  LOCK.money = r->money;
  LOCK.cost = sc->reroll_cost;
  LOCK.n_options = sc->n_options;
  LOCK.upgraded = false;
  for (int i = 0; i < sc->n_options && i < GC_MAX_OPTIONS; i++) {
    LOCK.tier[i] = sc->options[i].tier;
    LOCK.key[i] = sc->options[i].key;
    if (sc->options[i].upgrade_count > 0) LOCK.upgraded = true;
  }
}

/* the screen is the one before the press: true when the fixture pressed a button (the driver does nothing else with this screen) */
static bool lock_fixture(const gc_screen* sc, const shop_ui_events* ev) {
  if (!LOCK.enabled || LOCK.stage >= 5 || sc->reroll_cost < 0 || sc->n_options < 1) return false;
  gc_run* r = (gc_run*)rs_run();
  const bool core_on = gc_run_lock_rarities(r);
  if (LOCK.stage > 0 && X.shop_args.lock_capsule_active != core_on)
    BAD("the reward screen says the lock is %s, game-core has it %s", X.shop_args.lock_capsule_active ? "on" : "off", core_on ? "on" : "off");
  switch (LOCK.stage) {
    case 0:
      if (core_on) BAD("a new run starts with the lock on");
      if (r->wave > 9) return false; /* the first screen only: the wave factor of the price below is 1 */
      if (r->money < 100000) r->money = 100000;
      gc_item_add(r, "LOCK_CAPSULE", -1, 0, 1);
      if (sc->reroll_cost != lock_expected_cost(sc, false, 0, r->wave))
        BAD("the first Reroll price is %.0f, upstream's is %.0f", sc->reroll_cost, lock_expected_cost(sc, false, 0, r->wave));
      lock_keep(r, sc);
      LOCK.wave = r->wave;
      LOCK.stage = 1;
      X.shop = false;
      ev->on_lock(ev->ctx);
      return true;
    case 1: { /* back from Lock Rarities, pressed once */
      if (!X.shop_args.has_lock_capsule || !core_on) BAD("Lock Rarities did not switch the lock on");
      if (!X.shop_args.focus_lock) BAD("the cursor does not stay on Lock Rarities");
      if (r->money != LOCK.money) BAD("Lock Rarities charged %.0f", LOCK.money - r->money);
      if (sc->n_options != LOCK.n_options) BAD("Lock Rarities changed the number of options");
      for (int i = 0; i < sc->n_options && i < LOCK.n_options; i++)
        if (sc->options[i].tier != LOCK.tier[i] || sc->options[i].key != LOCK.key[i]) BAD("Lock Rarities rerolled option %d", i);
      const double want = lock_expected_cost(sc, true, 0, LOCK.wave);
      if (sc->reroll_cost != want) BAD("the Reroll price with the lock on is %.0f, upstream's is %.0f", sc->reroll_cost, want);
      lock_keep(r, sc);
      LOCK.stage = 2;
      X.shop = false;
      ev->on_reroll(ev->ctx);
      return true;
    }
    case 2: { /* back from Reroll with the lock on */
      if (!core_on) BAD("a Reroll switched the lock off");
      if (r->money != LOCK.money - LOCK.cost) BAD("the Reroll with the lock on charged %.0f, the screen said %.0f", LOCK.money - r->money, LOCK.cost);
      if (sc->n_options != LOCK.n_options) BAD("the locked Reroll gave %d options, not %d", sc->n_options, LOCK.n_options);
      if (!LOCK.upgraded)
        for (int i = 0; i < sc->n_options && i < LOCK.n_options; i++)
          if (sc->options[i].tier < LOCK.tier[i] || (sc->options[i].upgrade_count == 0 && sc->options[i].tier != LOCK.tier[i]))
            BAD("the locked Reroll changed option %d from tier %d to %d", i, LOCK.tier[i], sc->options[i].tier);
      const double want = lock_expected_cost(sc, true, 1, LOCK.wave);
      if (sc->reroll_cost != want) BAD("the next Reroll price with the lock on is %.0f, upstream's is %.0f", sc->reroll_cost, want);
      lock_keep(r, sc);
      LOCK.stage = 3;
      X.shop = false;
      ev->on_lock(ev->ctx);
      return true;
    }
    case 3: { /* back from Lock Rarities, pressed again */
      if (core_on) BAD("Lock Rarities pressed again did not switch the lock off");
      if (!X.shop_args.focus_lock) BAD("the cursor does not stay on Lock Rarities (off)");
      if (r->money != LOCK.money) BAD("Lock Rarities (off) charged %.0f", LOCK.money - r->money);
      for (int i = 0; i < sc->n_options && i < LOCK.n_options; i++)
        if (sc->options[i].tier != LOCK.tier[i] || sc->options[i].key != LOCK.key[i]) BAD("Lock Rarities (off) rerolled option %d", i);
      const double want = lock_expected_cost(sc, false, 1, LOCK.wave);
      if (sc->reroll_cost != want) BAD("the Reroll price with the lock off is %.0f, upstream's is %.0f", sc->reroll_cost, want);
      LOCK.stage = 5;
      return false; /* done: the driver plays on */
    }
  }
  return false;
}

static bool step(void) {
  if (eggs_enabled) {
    /* the eggs of every run after the first (the first has its own, given before rs_start) */
    static int last_runs;
    const int runs_now = rs_stats_get()->runs;
    if (runs_now != last_runs) {
      if (last_runs) give_eggs();
      last_runs = runs_now;
    }
  }
  {
    static int last_refused;
    const int r = rs_stats_get()->refused;
    W.refused_streak = r != last_refused ? W.refused_streak + 1 : 0;
    last_refused = r;
  }
  if (W.playing) {
    void (*f)(void*) = W.play_done;
    void* a = W.play_arg;
    W.playing = false;
    W.play_done = NULL;
    if (f) f(a);
    return true;
  }
  if (T.fn) {
    void (*f)(void*) = T.fn;
    T.fn = NULL;
    f(T.arg);
    return true;
  }
  if (quit_on && X.shop && !W.menu_try && ++W.menu_asks % 7 == 0) W.menu_try = true;
  if (W.menu_try) {
    /* START: on the command menu through the battle screen's hook, on the reward screen through the reward host's */
    W.menu_try = false;
    if (W.asking && W.opts.on_menu) {
      W.opts.on_menu(W.command_arg);
      return true;
    }
    if (X.shop) {
      if (!X.menu) {
        BAD("the reward screen has no menu hook (START would do nothing)");
      } else {
        X.menu(X.menu_arg);
        return true;
      }
    }
  }
  if (check_done) {
    const gc_run* r=rs_run();
    if(FORM.enabled && FORM.stage==1) {
      if(check_run!=r || check_cursor!=0 || !check_form)BAD("Check Team opened with wrong run or cursor");
      FORM.stage=2;check_done=NULL;
      check_form(0,FORM.item,check_arg);
      return true;
    }
    if(FORM.enabled && FORM.stage==2) {
      if(check_run!=r || check_cursor!=0 || r->items[FORM.item].form_inactive==FORM.active
         || r->n_items!=FORM.count || r->money!=FORM.money
         || r->party[0].b.species!=FORM.species || r->party[0].b.form!=(FORM.active?1:FORM.form)
         || (!FORM.active && r->party[0].b.hp!=FORM.hp) || (FORM.active && check_form_events!=FORM.form_events+1)
         || memcmp(&r->screen,&FORM.screen,sizeof FORM.screen)
         || memcmp(&gc_int((gc_run*)r)->rq,&FORM.queue,sizeof FORM.queue)
         || memcmp(&r->bt.rng,&FORM.global,sizeof FORM.global)
         || memcmp(&r->bt.battle_rng,&FORM.battle,sizeof FORM.battle)
         || memcmp(&r->run.rng,&FORM.run_rng,sizeof FORM.run_rng))BAD("form action consumed reward or changed unrelated state");
      FORM.stage=3;
    }
    if (fusion_on) {
      if (!FO.op) BAD("Check Team has no fusion options in Classic (Fusion)");
      if (drive_check_ops()) return true;
    } else if (FO.op) BAD("Check Team has fusion options outside Classic (Fusion)");
    void (*done)(void*)=check_done;check_done=NULL;done(check_arg);return true;
  }
  if (g_scene_done) {
    void (*f)(void*) = g_scene_done;
    g_scene_done = NULL;
    f(NULL);
    return true;
  }
  if (FO.pc) {
    drive_pc();
    return true;
  }
  if (MI.done) {
    drive_manage_items();
    return true;
  }
  if (X.shop) {
    const gc_screen* sc = &X.screen;
    const shop_ui_events* ev = &X.shop_ev;
    {
      bool any = false;
      const gc_run* r = rs_run();
      for (int i = 0; i < r->n_items; i++)
        for (int p = 0; p < r->n_party; p++)
          if (r->items[i].pokemon_id && r->items[i].pokemon_id == r->party[p].b.id && !r->items[i].non_transferable &&
              !r->items[i].detached && r->items[i].stack > 0)
            any = true;
      if (any != X.shop_args.party_has_held_item) BAD("Manage Items shows %s, the party %s a transferable held item",
                                                      X.shop_args.party_has_held_item ? "up" : "not", any ? "has" : "has no");
    }
    if (lock_fixture(sc, ev)) return true;
    if(FORM.enabled && FORM.stage==0) {
      gc_run* r=(gc_run*)rs_run();
      int item=FORM.active?FORM_CHANGE_ITEM_MEWTWONITE_X:r->party[0].b.species==SPECIES_ID_VENUSAUR?FORM_CHANGE_ITEM_CHARIZARDITE_X:FORM_CHANGE_ITEM_VENUSAURITE;
      if(FORM.active && (r->party[0].b.species!=SPECIES_ID_MEWTWO || r->party[0].b.form))BAD("active form fixture needs original starter");
      /* Canonical constructor stock can exist on an ineligible species: the
       * native party-list proof retains Mew with every item. This fixture tests
       * the party action, independently of the reward's recipient filter. */
      FORM.item=r->n_items;gc_item_add(r,"FORM_CHANGE_ITEM",item,r->party[0].b.id,1);
      if(r->n_items!=FORM.item+1 || r->items[FORM.item].form_inactive)BAD("directed canonical form stock setup failed");
      r->items[FORM.item].form_inactive=FORM.active;FORM.form_events=check_form_events;
      FORM.screen=r->screen;FORM.queue=gc_int(r)->rq;FORM.money=r->money;FORM.count=r->n_items;
      FORM.species=r->party[0].b.species;FORM.form=r->party[0].b.form;FORM.hp=r->party[0].b.hp;
      FORM.global=r->bt.rng;FORM.battle=r->bt.battle_rng;FORM.run_rng=r->run.rng;
      FORM.stage=1;X.shop=false;
      if(!ev->on_check_team)BAD("reward screen has no Check Team callback");
      else ev->on_check_team(ev->ctx);
      return true;
    }
    if (X.shop_args.party_has_held_item && ev->on_manage_items && rnd(100) < 12) {
      X.shop = false;
      ev->on_manage_items(ev->ctx);
      return true;
    }
    if (fusion_on && ev->on_check_team && rnd(100) < 40) {
      X.shop = false;
      ev->on_check_team(ev->ctx);
      return true;
    }
    const int k = (int)rnd(100);
    X.shop = false; /* the driver closes it before it answers, as the real screen does */
    if (W.refused_streak >= 3 || (!sc->n_options && !sc->n_shop)) {
      ev->on_skip(ev->ctx);
    } else if (sc->n_options && k < 70) {
      int pick = (int)rnd((uint32_t)sc->n_options);
      if (rnd(100) < 80)
        for (int i = 0; i < sc->n_options; i++) {
          const char* key = sc->options[i].key;
          if (key && (strstr(key, "REVIVE") || strstr(key, "POTION") || strstr(key, "RARE_CANDY"))) {
            pick = i;
            break;
          }
        }
      ev->on_select_reward(ev->ctx, pick);
    } else if (sc->n_shop && k < 85) {
      ev->on_select_shop(ev->ctx, (int)rnd((uint32_t)sc->n_shop));
    } else if (k < 90) {
      ev->on_reroll(ev->ctx);
    } else {
      ev->on_skip(ev->ctx);
    }
    return true;
  }
  if (X.item_pick) {
    void (*f)(int, int, void*) = X.item_pick;
    X.item_pick = NULL;
    const gc_run* r = rs_run();
    int best = 0;
    double worst = 2;
    for (int i = 0; i < r->n_party; i++) {
      const pr_pokemon* p = &r->party[i].b;
      const double fr = p->stats[STAT_HP] ? (double)p->hp / p->stats[STAT_HP] : 1;
      if (fr < worst) worst = fr, best = i;
    }
    if (rnd(8) == 0)
      f(6, -1, X.item_arg); /* backs out: the driver shows the rewards again */
    else if (X.item_memory) {
      static pr_reward_memory_move rows[GC_MEMORY_MOVE_CAPACITY];
      int n=gc_memory_moves((gc_run*)r,best,rows,GC_MEMORY_MOVE_CAPACITY);
      if(n>0)f(best,(int)rnd(n),X.item_arg);else f(6,-1,X.item_arg);
    } else
      f(best, X.item_move ? (int)rnd(4) : -1, X.item_arg);
    return true;
  }
  if (FU.pick) {
    void (*f)(int, int, void*) = FU.pick;
    FU.pick = NULL;
    const gc_run* r = rs_run();
    int ok[PR_MAX_PARTY], n_ok = 0;
    for (int i = 0; i < r->n_party; i++)
      if (gc_fusion_pickable(r, i)) ok[n_ok++] = i;
    if (n_ok < 2 || rnd(8) == 0) {
      n_fuse_back++;
      f(6, -1, FU.arg); /* backs out: the driver shows the rewards again */
      return true;
    }
    const int a = (int)rnd((uint32_t)n_ok), b = (a + 1 + (int)rnd((uint32_t)(n_ok - 1))) % n_ok;
    const int keep = ok[a], donor = ok[b], before = r->n_party;
    const uint32_t keep_id = r->party[keep].b.id, donor_id = r->party[donor].b.id;
    const uint16_t donor_species = r->party[donor].b.species;
    f(keep, donor, FU.arg);
    r = rs_run();
    if (r->n_party != before - 1) BAD("DNA Splicers on two members the filter allowed left %d of %d in the party", r->n_party, before);
    bool kept = false;
    for (int i = 0; i < r->n_party; i++) {
      if (r->party[i].b.id == donor_id) BAD("the member that was fused in is still in the party");
      if (r->party[i].b.id == keep_id) {
        kept = true;
        if (r->party[i].b.fusion_species != donor_species) BAD("the member that stays has fusion species %d, the second member was %d", r->party[i].b.fusion_species, donor_species);
        if (r->party[i].b.fusion_species != g_preview.fusion_species || r->party[i].b.base_ability != g_preview.ability || r->party[i].b.passive != g_preview.passive)
          BAD("the fusion is not what its preview said (ability %d, said %d)", r->party[i].b.base_ability, g_preview.ability);
      }
    }
    if (!kept) BAD("the member that stays left the party");
    n_fusions++;
    return true;
  }
  if (X.biome) {
    X.biome = false;
    X.biome_ev.on_select(X.biome_ev.ctx, (int)rnd((uint32_t)X.n_biomes));
    return true;
  }
  if (CR.open) {
    catch_room_close();
    return true;
  }
  if (catch_room_look()) return true;
  if (W.confirm_done) {
    void (*f)(int, void*) = W.confirm_done;
    W.confirm_done = NULL;
    int yes;
    if (EVO.armed && EVO.choice == -1) {
      yes = (int)rnd(2);
      EVO.choice = yes;
    } else {
      yes = (int)rnd(3) != 0;
      if (learn_forget_ally_only >= 0) yes = 1;
      if (learn_decline_ally_only) yes = 0;
    }
    {
      /* RUNTEST_ASK_SWITCH: the "Will you switch?" question of the SWITCH battle style, never at a trainer's battle */
      const gc_run* cs = rs_run();
      if (cs->screen.kind == GC_SCREEN_CHECK_SWITCH) {
        if (cs->battle_type == BATTLE_TYPE_TRAINER) BAD("Will you switch? asked at a trainer's battle");
        if (!cfg_ask_switch) BAD("Will you switch? asked with the SET battle style");
        if (yes) n_switch_yes++; else n_switch_no++;
        if (cs->double_battle && cs->bt.engine == NULL && cs->eng.pick_phase >= 0 && cs->eng.pool[cs->eng.pick_phase].sw_field_index == 1) n_switch_second++;
      }
    }
    if (!strcmp(W.last_text, "battle:eggSkipPrompt")) {
      n_egg_prompts++;
      n_egg_yes += yes;
      if (egg_same(&egg_asked)) BAD("the Skip to Egg summary question was asked twice on one wave");
      egg_mark(&egg_asked);
      if (!yes) egg_mark(&egg_no);
    }
    const gc_run* scan_run = rs_run();
    /* the Safari Zone's own question (ScanIvsPhase after summonSafariPokemon): the actions screen is up behind it, a Pokemon at most once, never without a scanner */
    const bool safari_q = scan_run->screen.kind == GC_SCREEN_MYSTERY && scan_run->screen.me_stage == GC_ME_STAGE_SAFARI;
    bool scan = scanner_fixture && (scan_run->screen.kind == GC_SCREEN_COMMAND || safari_q);
    pr_rng scan_rng = scan_run->run.rng, scan_battle_rng = scan_run->bt.battle_rng;
    if (safari_q && scanner_fixture) { safari_rng_pending = true; safari_rng_run = scan_rng; safari_rng_battle = scan_battle_rng; }
    if (safari_q && !scanner_fixture && gc_item_stack(scan_run, "IV_SCANNER") == 0) BAD("the IV Scanner was offered in a Safari Zone without one");   /* (a long run can find one) */
    if (safari_q && scanner_fixture) {
      int remaining = -1;
      for (int k = 0; k < scan_run->screen.n_me_args; k++) if (!strcmp(scan_run->screen.me_args[k].name, "remainingCount")) remaining = (int)scan_run->screen.me_args[k].v;
      if (remaining < 1 || remaining > 3 || scan_run->n_enemy != 1) BAD("a Safari scan question with %d left and %d enemies", remaining, scan_run->n_enemy);
      for (int k = 0; k < n_safari_keys; k++)
        if (safari_keys[k].id == scan_run->enemy[0].b.id && safari_keys[k].wave == scan_run->wave && safari_keys[k].remaining == remaining)
          BAD("the Safari Pokemon with %d left on wave %d was asked about twice", remaining, scan_run->wave);
      if (n_safari_keys < 4096) safari_keys[n_safari_keys++] = (typeof(safari_keys[0])){scan_run->enemy[0].b.id, scan_run->wave, remaining};
      if (yes) n_safari_yes++; else n_safari_no++;
    } else if (scan) {
      if (scan_run->battle_type != BATTLE_TYPE_WILD) BAD("IV scanner prompted in a trainer/mystery battle");
      if (yes) n_scanner_yes++; else n_scanner_no++;
    }
    f(yes, W.confirm_arg);
    /* the Safari question is checked when the four actions are about to be answered (safari_actions_reached): a No goes on to them inside f() */
    if (scan && !safari_q && (memcmp(&scan_rng,&scan_run->run.rng,sizeof scan_rng) ||
                 memcmp(&scan_battle_rng,&scan_run->bt.battle_rng,sizeof scan_battle_rng)))
      BAD("IV scanner advanced a battle RNG stream");
    return true;
  }
  if (W.target_done) {
    void (*f)(int, void*) = W.target_done;
    W.target_done = NULL;
    int n = 0;
    for (int k = 0; k < 4; k++) n += W.target.ok[k];
    int pick = rnd(7) == 0 ? -2 : (int)rnd((uint32_t)n);
    (void)rnd(100); /* the roll for smart_option, which left a target pick as it was */
    int field = -1;
    for (int k = 0, i = 0; k < 4 && pick >= 0; k++)
      if (W.target.ok[k] && i++ == pick) field = k;
    f(field, W.target_arg);
    return true;
  }
  if (W.opt_done) {
    void (*f)(int, void*) = W.opt_done;
    W.opt_done = NULL;
    int pick = W.opt_cancel && rnd(7) == 0 ? -2 : (int)rnd((uint32_t)W.opt_n);
    if (rnd(100) < 80 && W.refused_streak < 3) pick = smart_option(pick);
    f(pick, W.opt_arg);
    return true;
  }
  if (W.ball_pick) {
    void (*f)(int, void*) = W.ball_pick;
    W.ball_pick = NULL;
    int avail[BALL_TYPES], n = 0;
    for (int i = 0; i < BALL_TYPES; i++)
      if (W.ball_counts_copy[i] > 0) avail[n++] = i;
    f(n && rnd(5) ? avail[rnd((uint32_t)n)] : -1, W.ball_arg);
    return true;
  }
  if (W.rel_open && pf_active()) {
    /* the full-party release list: pick a member (the options list, Release, the farewell), or back out to the question */
    n_party_full_swaps++;
    const int n = rs_run()->n_party;
    int slot = rnd(10) < 7 ? (int)rnd((uint32_t)n) : -1;
    /* the first list of a process always backs out (the roll above is still drawn): with few full-party catches in a short soak, 30% per list
     * left a 12% chance that no list ever did, and the coverage check below then failed on whichever stream a gameplay change happened to produce */
    if (!n_list_backs && n_party_full_swaps == 1) slot = -1;
    const int said = pf_farewells();
    REL.pick = slot;
    pf_release(slot);
    if (slot >= 0) {
      n_real_releases++;
      if (pf_farewells() != said + 1) BAD("the party screen said goodbye %d times for one release", pf_farewells() - said);
    } else {
      n_list_backs++;
      if (pf_farewells() != said) BAD("the party screen said goodbye after backing out");
    }
    return true;
  }
  if (W.party_pick) {
    void (*f)(int, int, void*) = W.party_pick;
    const pr_battle* bt = W.party_bt;
    W.party_pick = NULL;
    int ok[6], n = 0;
    if(W.party_mode==PS_REVIVAL_BLESSING) {
      /* The real party screen filters for fainted members and exposes Revive, not Send Out. */
      for(int i=0;i<bt->n_party[0];i++)if(bt->party[0][i]->hp<=0)ok[n++]=i;
      if(!n){BAD("Revival Blessing picker has no fainted member");return true;}
      f(ok[rnd((uint32_t)n)],PS_REVIVE_PICK,W.party_arg);
      return true;
    }
    for (int i = 0; i < bt->n_party[0]; i++)
      if (bt->party[0][i]->hp > 0 && !bt->party[0][i]->on_field) ok[n++] = i;
    if (W.party_mode == PS_SWITCH && rnd(6) == 0) f(6, PS_CANCEL, W.party_arg);
    else if (n && rnd(10)) f(ok[rnd((uint32_t)n)], PS_SEND_OUT, W.party_arg);
    else f((int)rnd((uint32_t)bt->n_party[0]), PS_SEND_OUT, W.party_arg); /* maybe not allowed: game-core refuses */
    return true;
  }
  if (W.asking) {
    W.asking = false;
    strong_cheat();
    bv_command c = {0, 0};
    const uint32_t x = rnd(100);
    const bv_command_opts* o = &W.opts;
    const gc_mon* cur = acting_mon(rs_run());
    if (cur && o->can_switch && cur->b.hp * 4 < cur->b.stats[STAT_HP] && rnd(100) < 60) c.command = 2;
    else if (x < 6 && o->can_ball) c.command = 1;
    else if (x < 14 && o->can_switch) c.command = 2;
    else if (x < 15 && o->can_run) c.command = 3;
    else {
      int ok[4], n = 0;
      for (int i = 0; i < 4; i++)
        if (o->move_ok[i]) ok[n++] = i;
      c.move_slot = o->struggle || !n ? 0 : ok[rnd((uint32_t)n)];
      /* the Tera button, when the screen offers it: a few turns Terastallize */
      c.tera = o->can_tera && rnd(100) < 25;
      if (n && !o->struggle && rnd(100) < 80) {
        const gc_mon* me = acting_mon(rs_run());
        int best = -1;
        for (int k = 0; me && k < n; k++) {
          int pw = pr_moves[PR_MOVES(&me->b)[ok[k]]].power;
          if (pw > best) best = pw, c.move_slot = ok[k];
        }
      }
    }
    W.on_command(c, W.command_arg);
    return true;
  }
  return false;
}

/* ------------------------------------------------------------------ system data (RUNTEST_SYS) */

static gc_system g_sys, g_sys_back; /* 724 KB each */

/* RUNTEST_EGGS=N: N eggs of the four tiers, due on the first three waves (hatch_waves 1, 2, 3, 1, ...), for every run (one that ends early leaves some) */
static void give_eggs(void) {
  const char* n = getenv("RUNTEST_EGGS");
  if (!eggs_enabled || !n) return;
  /* species with no prevolution: a hatch of an evolved species also raises the IVs of its unseen prevolutions in the dex (as upstream's updateSpeciesDexIvs does),
   * and the save drops a dex entry that is neither seen, caught nor ribboned: a latent game-core difference that the system data check below would report (Pichu,
   * from a Pikachu). Not this driver's to fix. */
  static const int SP[] = {4, 1, 7, 133, 129, 147, 252, 150, 152, 155, 158, 175};
  const int count = atoi(n);
  for (int i = 0; i < count && g_sys.n_eggs < GC_MAX_EGGS; i++) {
    gc_egg* e = &g_sys.eggs[g_sys.n_eggs++];
    memset(e, 0, sizeof *e);
    e->id = 1000u + (uint32_t)egg_given++;
    e->hatch_waves = 1 + i % 3;
    e->tier = (uint8_t)(i % 4);
    e->species = (uint16_t)SP[i % (int)(sizeof SP / sizeof *SP)];
    e->is_shiny = i % 5 == 4;
  }
}
static int n_sys_saves, caught_at_start;
static void unlock_all_starters(gc_system* sys) {
  gc_system_init_defaults(sys);
  for (int i = 0; i < gc_starter_cost_count; i++) {
    const uint16_t id = gc_starter_costs[i].id;
    sys->dex[id].caught_attr = gc_species_full_unlocks_data(id) | 1ull;
    sys->dex[id].seen_attr = sys->dex[id].caught_attr;
    sys->dex[id].nature_attr = 0x3FFFFFEu;
    sys->starters[id].ability_attr = 7;
    sys->starters[id].passive_attr = 3;
    for (int k = 0; k < 6; k++) sys->dex[id].ivs[k] = 15;
  }
}
/* the app's sysd_save, with a check instead of the SD card: the system data serialized and loaded back is the same */
static bool save_sys_check(void) {
  const size_t cap = 1024 * 1024;
  uint8_t* buf = malloc(cap);
  if (!buf) return false;
  const size_t n = gc_system_save(&g_sys, buf, cap);
  const char* why = NULL;
  if (!n) BAD("the system data could not be serialized");
  else if (!gc_system_load(&g_sys_back, buf, n, &why)) BAD("the system data did not load back: %s", why ? why : "?");
  else if (memcmp(&g_sys, &g_sys_back, sizeof g_sys)) {
    size_t at = 0;
    while (((const uint8_t*)&g_sys)[at] == ((const uint8_t*)&g_sys_back)[at]) at++;
    BAD("the system data loaded back is not the one that was saved (first difference at byte %zu of %zu)", at, sizeof g_sys);
    if (at >= offsetof(gc_system, eggs) && at < offsetof(gc_system, n_eggs)) {
      const int i = (int)((at - offsetof(gc_system, eggs)) / sizeof(gc_egg));
      const gc_egg *x = &g_sys.eggs[i], *y = &g_sys_back.eggs[i];
      BAD("egg %d of %d: id %u/%u waves %d/%d tier %d/%d species %d/%d src %d/%d vt %d/%d mv %d/%d shiny %d/%d ha %d/%d ts %llu/%llu", i, g_sys.n_eggs, x->id, y->id, x->hatch_waves, y->hatch_waves, x->tier, y->tier,
          x->species, y->species, x->source_type, y->source_type, x->variant_tier, y->variant_tier, x->egg_move_index, y->egg_move_index, x->is_shiny, y->is_shiny,
          x->override_hidden_ability, y->override_hidden_ability, (unsigned long long)x->timestamp_ms, (unsigned long long)y->timestamp_ms);
    }
  }
  free(buf);
  n_sys_saves++;
  return n > 0;
}

/* ------------------------------------------------------------------ the Run History, over real runs */

/* When a run has just ended the entry the app would write for it (rhist_record) must describe it: the result, the party as it ended, and for
 * a defeat what beat the player in the way upstream tells battles apart (wild Pokemon with a species and a level, a trainer with its name,
 * the rival). It must encode, decode and encode to the same bytes. */
static struct {
  long runs, wins, wild, wild_double, trainer, trainer_double, rival, none, mystery;
} HIST;

static void hist_check(const gc_run* r, bool cleared) {
  static rh_entry e, back;
  static uint8_t buf1[RH_ENTRY_MAX + 8], buf2[RH_ENTRY_MAX + 8];
  rhist_record(r, cleared, 1760000000, NULL, &e);
  HIST.runs++;
  if (e.victory != cleared || e.wave != r->wave || e.biome != r->biome || e.score != r->score || e.mode != r->run.mode) BAD("the history entry has the wrong result");
  if (e.n_party != (r->n_party < RH_PARTY ? r->n_party : RH_PARTY)) BAD("the history entry has %d party members, the run %d", e.n_party, r->n_party);
  for (int i = 0; i < e.n_party; i++) {
    const gc_mon* m = &r->party[r->party_order[i] >= 0 && r->party_order[i] < r->n_party ? r->party_order[i] : i];
    if (e.party[i].species != m->b.species || e.party[i].level != (uint32_t)m->b.level || e.party[i].n_moves != m->b.n_moves ||
        e.party[i].stats[0] != (uint32_t)m->b.stats[0] || e.party[i].fainted != (m->b.hp <= 0))
      BAD("the history entry's party member %d is not the run's", i);
    if (!e.party[i].species || e.party[i].level < 1) BAD("party member %d of the history entry has no species or level", i);
  }
  if (cleared) {
    HIST.wins++;
    if (e.defeat != RH_DEFEAT_NONE || e.n_enemy || e.trainer[0]) BAD("a win names what beat the player");
  } else {
    switch (e.defeat) {
      case RH_DEFEAT_WILD:
        HIST.wild++;
        HIST.wild_double += e.n_enemy == 2;
        HIST.mystery += r->battle_type == BATTLE_TYPE_MYSTERY_ENCOUNTER;
        if (e.n_enemy < 1 || e.n_enemy > RH_ENEMIES) BAD("a wild defeat with %d enemies", e.n_enemy);
        for (int i = 0; i < e.n_enemy; i++)
          if (!e.enemy[i].species || e.enemy[i].level < 1) BAD("wild enemy %d of the history entry has no species or level", i);
        if (r->trainer_type >= 0 && r->battle_type == BATTLE_TYPE_TRAINER) BAD("a trainer battle recorded as wild");
        break;
      case RH_DEFEAT_TRAINER:
      case RH_DEFEAT_RIVAL:
        if (e.defeat == RH_DEFEAT_RIVAL) HIST.rival++;
        else HIST.trainer++;
        HIST.trainer_double += e.trainer_double;
        if (r->trainer_type < 0) BAD("a trainer defeat with no trainer type");
        if ((e.defeat == RH_DEFEAT_RIVAL) != (r->trainer_type >= TRAINER_TYPE_RIVAL)) BAD("rival or not: type %d", r->trainer_type);
        if (e.defeat == RH_DEFEAT_TRAINER && !e.trainer[0]) BAD("a defeat by a trainer with no name (type %d)", r->trainer_type);
        if (e.n_enemy) BAD("a trainer defeat keeps wild enemies");
        break;
      default:
        HIST.none++;
        BAD("a game over that names nothing (battle type %d, trainer %d, %d enemies)", r->battle_type, r->trainer_type, r->n_enemy);
        break;
    }
  }
  const size_t n1 = rhist_encode(&e, 1, buf1, sizeof buf1);
  if (!n1) {
    BAD("the history entry does not encode");
    return;
  }
  if (rhist_decode(buf1, n1, &back, 1) != 1) {
    BAD("the history entry does not decode");
    return;
  }
  const size_t n2 = rhist_encode(&back, 1, buf2, sizeof buf2);
  if (n2 != n1 || memcmp(buf1, buf2, n1)) BAD("the history entry changes when it is written and read");
}

/* ------------------------------------------------------------------ the combat observer, over real runs */

/* The driver hands the observer every drain of every run. When a run has just ended its report must be there, describe that run, hold a
 * history custom-core accepts, and show that the real game-core events were all taken: nothing refused, dropped or lost. */
static bool g_run_resumed;   /* the run on screen was continued from its slot at some point */
static struct {
  long runs, ranges, batches, events, turns, faint_known, defeats, clears, resumed, empty_ranges, ignored, evicted, full_turns;
  long final_direct, final_unknown;
} OBS;

/* What a battle shows of progress: every party and enemy Pokemon's HP, status, PP and tag count. A battle in which nobody can change any of it is the upstream
 * softlock "only moves with no target left" (Helping Hand in a single battle is cancelled before PP is used, MovePhase.start, and Struggle comes only when
 * no move has PP): the port does the same, so the player walks away from the run, as a real one would. lorenzo chose this exemption 2026-12-15. */
static uint32_t stall_sig(const gc_run* r) {
  uint32_t h = 2166136261u;
  for (int side = 0; side < 2; side++) {
    const int n = side ? r->n_enemy : r->n_party;
    for (int i = 0; i < n; i++) {
      const pr_pokemon* q = side ? &r->enemy[i].b : &r->party[i].b;
      uint32_t v[12] = {(uint32_t)q->hp, q->status, q->n_tags, q->pp_used[0], q->pp_used[1], q->pp_used[2], q->pp_used[3],
                        q->transform_pp_used[0], q->transform_pp_used[1], q->transform_pp_used[2], q->transform_pp_used[3], (uint32_t)q->on_field};
      for (int k = 0; k < 12; k++) {
        h ^= v[k];
        h *= 16777619u;
      }
    }
  }
  return h;
}

static void obs_check(const gc_run* r, bool cleared) {
  const co_report* rep = co_report_get();
  if (!rep) {
    BAD("no combat report when the run ended");
    return;
  }
  const gc_faint_record* f=&r->last_faint[cleared?1:0];
  const bool terminal=f->observed && f->remaining==0 && f->wave==r->wave;
  if (rep->final_blow.observed != terminal) BAD("final-blow snapshot missing or stale");
  if (terminal) {
    const gc_faint_record* got=&rep->final_blow;
    if (got->direct!=f->direct || got->species!=f->species || got->form!=f->form || got->move!=f->move || got->source_side!=f->source_side || got->turn!=f->turn)
      BAD("report changed the engine's final-blow provenance");
    if (got->direct) OBS.final_direct++; else OBS.final_unknown++;
  }
  const co_stats* o = &rep->stats;
  if (rep->outcome != (cleared ? CC_OUT_CLEAR : CC_OUT_DEFEAT)) BAD("the combat report says outcome %d for a %s", rep->outcome, cleared ? "clear" : "game over");
  if (rep->wave != r->wave) BAD("the combat report says wave %u, the run ended on %d", (unsigned)rep->wave, r->wave);
  if (rep->biome != r->biome) BAD("the combat report says biome %d, the run ended in %d", (int)rep->biome, r->biome);
  if (cc_history_validate(&rep->history) != CC_OK) BAD("the combat report's history is not a valid cc_history");
  for (int t = 0; t < rep->history.n_turns; t++)
    if (cc_turn_validate(&rep->history.turns[t]) != CC_OK) BAD("turn %d of the combat report is not valid", t);
  if (o->rejected || o->unrepresentable || o->bad_range || o->unkeyed || o->skipped_drains || o->replayed_drains)
    BAD("the observer refused or lost real events: rejected %u, unrepresentable %u, bad range %u, unkeyed %u, skipped drains %u, replayed %u (last status %d)",
        o->rejected, o->unrepresentable, o->bad_range, o->unkeyed, o->skipped_drains, o->replayed_drains, o->last_status);
  if (o->loss_flagged || rep->untracked_loss) BAD("the observer flagged a loss in a real run (%u batches flagged)", o->loss_flagged);
  if (!o->drains || !o->ranges || !o->batches || !o->events_in) BAD("the observer saw nothing of the run (drains %u, ranges %u, events %u)", o->drains, o->ranges, o->events_in);
  if (o->ranges != o->batches + o->empty_ranges) BAD("%u battle ranges but %u batches and %u empty", o->ranges, o->batches, o->empty_ranges);
  if (rep->history.n_turns < 1) BAD("a finished run left no turn in the combat history");
  if (rep->began_mid != g_run_resumed) BAD("began_mid %d, the run was%s resumed", rep->began_mid, g_run_resumed ? "" : " not");
  if (!cleared && !rep->fallen_known) BAD("a game over with no last-fallen Pokemon in the combat history");
  if (cleared && rep->fallen_known) BAD("a clear names a Pokemon that fell last");
  OBS.runs++;
  OBS.ranges += o->ranges;
  OBS.batches += o->batches;
  OBS.events += o->events_in;
  OBS.turns += rep->history.n_turns;
  OBS.faint_known += rep->fallen_known;
  OBS.defeats += !cleared;
  OBS.clears += cleared;
  OBS.resumed += rep->began_mid;
  OBS.empty_ranges += o->empty_ranges;
  OBS.ignored += o->ignored;
  OBS.evicted += o->evicted;
  for (int t = 0; t < rep->history.n_turns; t++) OBS.full_turns += rep->history.turns[t].flags == 0;
}

/* ------------------------------------------------------------------ main */

/* app_flow.c's on_run_quit: the driver has stopped and faded; the app goes to the title (the main loop continues from the slot) */
static void quit_cb(void* arg) {
  (void)arg;
  n_quit_callbacks++;
  W.quit_now = true;
}

int main(int argc, char** argv) {
  /* the Pokerus starters change every three hours of real time and the bot picks its party by them: with the real clock, whether a
   * 300-run corpus reaches a wave-10 boss at all depended on the hour (2026-11-04 00:00-03:00 UTC had none, so main looked red).
   * 2026-11-03 12:00 UTC, the time those corpora were last green on */
  ss_clock_override_ms = 1793707200000ull;
  /* timed events (events_host.h): the app's runs ask the console's clock for open events, which would change every run's shiny rolls and
   * so the corpus with the date. No event is ever open here. */
  eh_use_fixed_clock(-1);
  if (getenv("RUNTEST_EVENTS")) eh_use_fixed_clock(1794884400LL);   /* RUNTEST_EVENTS: 2026-11-17 03:00, outside the one-hour events: Snowy Town, Lucky Catch, Sweet Tooth, Waiting Room and the day's own are open */
  int runs = argc > 1 ? atoi(argv[1]) : 20;
  int first = argc > 2 ? atoi(argv[2]) : 0;
  if (runs < 1) runs = 1;
  const int seeded_runs = runs;
  scanner_fixture = getenv("RUNTEST_SCANNER") != NULL;
  FORM.enabled = getenv("RUNTEST_FORM") != NULL;
  LOCK.enabled = getenv("RUNTEST_LOCK") != NULL;
  FORM.active = FORM.enabled && !strcmp(getenv("RUNTEST_FORM"),"active");
  verbose_bad = getenv("RUNTEST_VERBOSE") != NULL;
  rs32 = 2463534242u ^ (uint32_t)first * 2654435761u;
  rnd(1);

  rs_config cfg;
  memset(&cfg, 0, sizeof cfg);
  cfg_ask_switch = cfg.ask_switch = getenv("RUNTEST_ASK_SWITCH") != NULL;
  /* RUNTEST_DAILY: every run is a Daily Run (no starter select: gc_run_start_daily makes the party from the seed; the first run has the config's seed,
   * the stand-in's later ones a random one) */
  if (getenv("RUNTEST_DAILY")) cfg.mode = GAME_MODES_DAILY;
  cfg.entropy = (uint32_t)first * 7919u + 12345u;
  char seed[32];
  snprintf(seed, sizeof seed, "runtest%017d", first);
  cfg.seed = seed;
  const char* save_mode = getenv("RUNTEST_SAVE");
  save_on = save_mode && *save_mode;
  resume_on = save_on && !strcmp(save_mode, "resume");
  quit_on = save_on && !strcmp(save_mode, "quit");
  if (quit_on) {
    cfg.on_quit = quit_cb;
    cfg.quit_arg = NULL;
  }
  char save_dir[64] = "";
  if (save_on) {
    /* the saves go to a folder of their own (the SD card's path is relative here) */
    snprintf(save_dir, sizeof save_dir, "/tmp/runtest-saves-XXXXXX");
    if (!mkdtemp(save_dir) || chdir(save_dir) != 0 || mkdir("sdmc:", 0777) != 0 || !save_init()) {
      printf("FAILED: no folder for the saves\n");
      return 1;
    }
    cfg.save = true;
    cfg.slot = 0;
  }
  cfg.n_starters = FORM.active?1:0;
  if(FORM.active)cfg.starters[0]=SPECIES_ID_MEWTWO;
  const char* sys_mode = getenv("RUNTEST_SYS");
  const bool sys_on = sys_mode && *sys_mode;
  if (sys_on) {
    if (!strcmp(sys_mode, "all"))
      unlock_all_starters(&g_sys);
    else
      gc_system_init_defaults(&g_sys);
    cfg.sys = &g_sys;
    cfg.save_sys = save_sys_check;
    eggs_enabled = getenv("RUNTEST_EGGS") != NULL;
    if (getenv("RUNTEST_EGG_SKIP")) {
      gset_values v = *gset_get();
      v.egg_skip = atoi(getenv("RUNTEST_EGG_SKIP"));
      gset_set(&v);
    }
    for (int i = 0; i <= GC_MAX_SPECIES_ID; i++) caught_at_start += g_sys.dex[i].caught_attr != 0;
  }
  /* RUNTEST_DARBY (with RUNTEST_CUSTOM): the playtest hook forces D'Arby from wave 5 (rundriver "mystery=darby,5") so his table is played */
  if (getenv("RUNTEST_DARBY")) gc_debug_force_mystery(GC_ME_DARBY, 5);
  /* RUNTEST_JOBIN (with RUNTEST_CUSTOM): the same hook forces Jobin's beetle duel from wave 5 so the drum, the meters and his end poses are played */
  if (getenv("RUNTEST_JOBIN")) gc_debug_force_mystery(GC_ME_JOBIN, 5);
  /* RUNTEST_TONIO (with RUNTEST_CUSTOM): the same hook forces Tonio's Trattoria from wave 20 (his first wave) so the plates, the 1 HP waves and the boosts are played */
  if (getenv("RUNTEST_TONIO")) gc_debug_force_mystery(GC_ME_TONIO, 20);
  /* RUNTEST_SAFARI: the same hook forces the Safari Zone from wave 5 (rundriver "mystery=safariZone,5"), where the question for each Pokemon is checked */
  safari_forced = getenv("RUNTEST_SAFARI") != NULL;
  const char* me_mode = getenv("RUNTEST_ME");
  me_cycle = me_mode && !strcmp(me_mode, "cycle") && !safari_forced;
  if (me_mode && !me_cycle && !safari_forced) me_fixed = atoi(me_mode);
  int me_cycle_run = -1;
  if (safari_forced) { gc_debug_force_mystery(GC_ME_SAFARI_ZONE, 5); }
  me_fake_before_open = me_screen_reached;
  me_fake_talks = getenv("RUNTEST_ME_TEXT") != NULL;
  const char* custom_mode = getenv("RUNTEST_CUSTOM");
  custom_on = custom_mode && *custom_mode;
  custom_strong = custom_on && !strcmp(custom_mode, "strong");
  if (custom_on) {
    /* custom runs need the whole stack the app gives them: a folder, the custom store, profile transactions and the system data */
    if (!save_dir[0]) {
      snprintf(save_dir, sizeof save_dir, "/tmp/runtest-saves-XXXXXX");
      if (!mkdtemp(save_dir) || chdir(save_dir) != 0 || mkdir("sdmc:", 0777) != 0 || !save_init()) {
        printf("FAILED: no folder for the saves\n");
        return 1;
      }
    }
    cfg.custom = true;
    cfg.bizarre = true;
    cfg.save = true;
    cfg.slot = 0;
    gc_system* sys = sysd_get();
    unlock_all_starters(sys);
    cfg.sys = sys;
    cfg.save_sys = sysd_save;
    sysd_save();
    ptx_set_scene_seed("runtest-custom");
    ptx_boot();
    vouchers0 = sys->voucher_counts[GC_VOUCHER_REGULAR];
    co_set_uid_source(cs_begin_run);
    cr_settle_owed();
  }
  fusion_on = cfg.fusion = getenv("RUNTEST_FUSION") != NULL;
  FO.pc_left = -1;
  if (fusion_on) cfg.bizarre = false;
  SND.on_start = snd_start;
  themes = getenv("RUNTEST_THEMES") != NULL;
  SND.has = pack_has;
  give_eggs();
  rs_start(&cfg);

  const rs_stats* st = rs_stats_get();
  uint32_t digest = 0;
  int ended = 0, clears = 0, last_ended = 0, idle = 0, deadlock = 0, no_progress = 0, softlocks = 0, stable = 0;
  long run_events_base = 0, abandoned_events = 0;   /* GC_EV_BATTLE events the screen played before the current run began / in runs walked away from */
  uint32_t idle_sig = 0;
  long steps = 0, wave_sum = 0;
  int wave_hist[21] = {0};
  int last_waves = 0, last_nf = 0,last_shown=0;
  while (ended < runs) {
    if ((me_cycle || me_fixed >= 0) && me_cycle_run != ended) {
      me_cycle_run = ended;
      gc_debug_force_mystery(me_cycle ? ended % GC_ME_UPSTREAM_COUNT : me_fixed, 3);
    }
    if (W.quit_now) {
      /* Save and Quit, answered Yes: nothing may go on, and Continue must bring back what the slot holds (the save of the battle's start,
       * not the battle in progress) */
      W.quit_now = false;
      const int quits_before = st->quits;
      rsv_info slot;
      memset(&slot, 0, sizeof slot);
      if ((custom_on ? cr_inspect(0, &slot) : rsv_inspect(0, &slot)) != RSV_OK) BAD("Save and Quit with nothing in the slot: %s", slot.why);
      if (!quits_before) BAD("the driver did not count the quit");
      W.playing = W.asking = false;
      W.play_done = NULL;
      X.shop = X.biome = false;
      if (T.fn) BAD("a postponed step was left after the quit");
      char why[RSV_WHY_LEN] = "";
      if (rs_resume(&cfg, why) != RSV_OK) {
        BAD("could not continue from the slot after Save and Quit: %s", why);
        break;
      }
      rsv_info back;
      memset(&back, 0, sizeof back);
      rsv_summarize(rs_run(), &back);
      if (back.wave != slot.wave || back.score != slot.score || back.money != slot.money || back.n_party != slot.n_party ||
          memcmp(back.party, slot.party, sizeof(rsv_mon) * (size_t)slot.n_party))
        BAD("Continue after Save and Quit brought back wave %d, the slot held wave %d", back.wave, slot.wave);
      W.resumed = true;
      g_run_resumed = true;
      n_resumes++;
      continue;
    }
    if (W.resume_now) {
      /* quit to the title and Continue: what the player gets back must be the run that was saved */
      rsv_info saved;
      memset(&saved, 0, sizeof saved);
      rsv_summarize(rs_run(), &saved);
      W.resume_now = false;
      W.playing = W.asking = false;
      W.play_done = NULL;
      char why[RSV_WHY_LEN] = "";
      if (rs_resume(&cfg, why) != RSV_OK) {
        BAD("could not continue from the slot: %s", why);
        break;
      }
      rsv_info back;
      memset(&back, 0, sizeof back);
      rsv_summarize(rs_run(), &back);
      if (back.wave != saved.wave || back.score != saved.score || back.money != saved.money || back.n_party != saved.n_party ||
          memcmp(back.party, saved.party, sizeof(rsv_mon) * (size_t)saved.n_party))
        BAD("the run that came back (wave %d) is not the one that was saved (wave %d)", back.wave, saved.wave);
      W.resumed = true;
      g_run_resumed = true;
      n_resumes++;
      continue;
    }
    if (!step()) {
      deadlock = 1;
      break;
    }
    steps++;
    bgm_tick(16.0f);
    rel_check();
    evo_check();
    evo_move_check();
    if(st->shown_mismatch!=last_shown){
      last_shown=st->shown_mismatch;BAD("primary display identity needed an unrecorded replacement");
    }
    if (st->not_found != last_nf) {
      last_nf = st->not_found;
      BAD("a switch-in Pokemon was not found in the party");
    }
    if (st->game_overs + st->clears != last_ended) {
      const gc_run* r = rs_run();
      /* a run just ended (the driver is showing the game over): sample it */
      uint32_t h = 2166136261u;
      const uint32_t v[3] = {(uint32_t)r->wave, (uint32_t)r->score, (uint32_t)(st->game_overs + st->clears)};
      for (int i = 0; i < 3; i++) {
        h ^= v[i];
        h *= 16777619u;
      }
      digest ^= h;
      /* the music fades out at the end of a run (bgm_tick: a little time passes and the volume is below full) */
      bgm_tick(1.0f);
      if (SND.key[0] && SND.volume >= 1.0f) BAD("the music did not fade at the end of the run (volume %.4f)", SND.volume);
      M.run_end_fades++;
      wave_sum += r->wave;
      wave_hist[r->wave / 10 > 20 ? 20 : r->wave / 10]++;
      obs_check(r, st->clears != clears);
      hist_check(r, st->clears != clears);
      if (custom_on) custom_commit();
      g_run_resumed = false;
      ended++;
      run_events_base = st->events[GC_EV_BATTLE];
      if (ended == seeded_runs && seeded_runs >= 300 && !custom_on) {
        printf("completed %d unchanged seeded runs; adding one directed trainer-music run\n", seeded_runs);
        trainer_music_fixture = true;
        trainer_music_victories = M.victories;
        runs++; /* All requested random cases are already complete. */
      }
      clears = st->clears;
      last_ended = st->game_overs + st->clears;
      idle = 0;
    }
    if (st->waves != last_waves) {
      last_waves = st->waves;
      idle = 0;
    } else if (++idle <= 20000) {
      if (idle % 100 == 0) {
        const uint32_t sig = stall_sig(rs_run());
        stable = sig == idle_sig ? stable + 100 : 0;
        idle_sig = sig;
      }
    } else {
      if (stable >= 10000 && stall_sig(rs_run()) == idle_sig && rs_run()->battle_type == BATTLE_TYPE_TRAINER) {
        /* 20000 steps without a new wave and the last 10000 with every HP, status and PP as they were: the upstream no-target softlock (see stall_sig).
         * Only that is excused, and it is counted and printed; any other stall still fails */
        softlocks++;
        abandoned_events += st->events[GC_EV_BATTLE] - run_events_base;
        printf("no-target softlock in run %d wave %d (trainer battle, nothing changed in the last %d steps): run abandoned\n", st->runs, rs_run()->wave, stable);
        {
          /* a new run from the title, as a player who walks away would start one: rs_start zeroes the session's statistics, which go on counting */
          const rs_stats before = *st;
          give_eggs();
          rs_start(&cfg);
          rs_stats* live = (rs_stats*)st;
          _Static_assert(sizeof(rs_stats) % sizeof(int) == 0, "rs_stats is made of 4-byte counts");
          int* after = (int*)live;
          const int* was = (const int*)&before;
          for (size_t k = 0; k < sizeof before / sizeof(int); k++) after[k] += was[k];   /* every field is a 4-byte count: what the new run did so far adds to the old totals */
        }
        run_events_base = st->events[GC_EV_BATTLE];
        idle = stable = 0;
        last_waves = st->waves;
        continue;
      }
      no_progress = 1;
      break;
    }
    if (steps > 200000000L) break;
  }

  printf("%d runs (%d cleared), %ld steps, %d waves shown, digest %08x\n", ended, clears, steps, st->waves, digest);
  printf("average final wave %.1f; final wave:", ended ? (double)wave_sum / ended : 0.0);
  for (int i = 0; i <= 20; i++)
    if (wave_hist[i]) printf(" %d-%d:%d", i * 10, i * 10 + 9, wave_hist[i]);
  printf("\ncommands answered: %d fight, %d ball, %d switch, %d run; %d refused by game-core\n", st->fights, st->balls, st->switches,
         st->runs_tried, st->refused);
  printf("screens: command %d, switch %d, learn move %d, evolve %d, reward %d, biome %d, mystery %d, game over %d, clear %d\n",
         st->screens[GC_SCREEN_COMMAND], st->screens[GC_SCREEN_SWITCH], st->screens[GC_SCREEN_LEARN_MOVE],
         st->screens[GC_SCREEN_EVOLVE], st->screens[GC_SCREEN_REWARD], st->screens[GC_SCREEN_BIOME], st->screens[GC_SCREEN_MYSTERY],
         st->screens[GC_SCREEN_GAME_OVER], st->screens[GC_SCREEN_CLEAR]);
  printf("run history: %ld entries recorded: %ld wins, %ld defeats by wild Pokemon (%ld doubles, %ld in a mystery encounter), %ld by a trainer (%ld pairs), %ld by the rival, %ld naming nothing\n",
         HIST.runs, HIST.wins, HIST.wild, HIST.wild_double, HIST.mystery, HIST.trainer, HIST.trainer_double, HIST.rival, HIST.none);
  printf("fake screen: %d scenes, %d command prompts, %d option lists, %d party screens, %d ball lists, %d learn dialogs, %u screen events\n",
         n_scenes, n_ask, n_options, n_party_opens, n_balls, n_dialogs, st->bev);
  printf("catching: %d throws shown (%d held, %d broke free); full-party catches: %d release lists opened, %d members released through the party "
         "screen (%d farewells there, %d from game-core's events), %d let go, %d times backed out of the list; party checked after %d "
         "releases and %d let go (%d of them followed by a forced replacement of a fainted lead)\n",
         n_throw_ev, n_caught_ev, n_broke_ev, n_party_full_swaps, n_real_releases, pf_farewells(), n_bv_farewell, st->kept_out, n_list_backs,
         n_rel_checked, n_decl_checked, n_rel_replaced);
  printf("full-party catches looked at first: %d (the caught Pokemon's Summary, then the same question again; party, stats and random streams checked unchanged after each)\n", n_catch_looks);
  printf("trainer talks: %d before a fight (%d with a portrait in all), %d after a win, %d trainers slid back\n", n_talk_enc, n_talk_portrait,
         n_talk_win, n_trainer_show);
  if (n_talk_win != n_trainer_show) BAD("%d victory talks but %d trainers slid back", n_talk_win, n_trainer_show);
  if (!n_caught_ev || !n_broke_ev) BAD("a throw outcome never came up (held %d, broke free %d)", n_caught_ev, n_broke_ev);
  if (n_throw_ev != st->throws || n_caught_ev != st->catches) BAD("the driver counted %d throws (%d held), the screen saw %d (%d)", st->throws, st->catches, n_throw_ev, n_caught_ev);
  /* a Daily Run's party is three (its starters are the seed's) and the bot's runs end within a few waves, so none of them fills six: the full-party floors
   * are the other invocations' (the Classic and Endless runs start with up to six) */
  const bool daily_only = getenv("RUNTEST_DAILY") != NULL || fusion_on;   /* Classic (Fusion) asks about a full party its own way: its floors are below */
  if (!daily_only && !n_rel_checked) BAD("no full-party release reached");
  if (!daily_only && (!st->kept_out || !n_decl_checked)) BAD("no full-party catch was let go");
  if (!daily_only && !n_list_backs) BAD("backing out of the release list never came up");
  if (!fusion_on && (pf_farewells() != n_real_releases || pf_farewells() != st->releases)) BAD("%d farewells for %d releases", pf_farewells(), st->releases);
  if (!fusion_on && n_bv_farewell) BAD("game-core's farewell reached the screen %d times (the party screen already said it)", n_bv_farewell);
  if (REL.armed) BAD("a full-party question was left unanswered");
  if (CR.open || CR.looking) BAD("the Summary of a caught Pokemon was left open");
  /* about a third of the questions: a 10000-run invocation has hundreds (the Classic (Fusion) one asks its own way, tested in fusion_ui_test) */
  if (!daily_only && runs >= 2000 && !n_catch_looks) BAD("the Summary of a caught Pokemon was never looked at");
  printf("evolution: %d evolutions completed, %d cancelled; party species checked after %d evolutions and %d cancels; %d post-evolution moves checked (learned or offered)\n",
         st->evolves, st->cancels, n_evo_checked, n_cancel_checked, n_evo_moves_checked);
  if (EVO.armed) BAD("an evolution prompt was left unanswered");
  if (EVM.pending) BAD("an evolution's moves were left unchecked");
  if (st->evolves != n_evo_checked || st->cancels != n_cancel_checked)
    BAD("evolution count mismatch (driver %d / %d, checked %d / %d)", st->evolves, st->cancels, n_evo_checked, n_cancel_checked);
  /* Evolutions are rare in a random run (about 0.7 per 100 runs): the coverage floor needs the documented 1000 runs. Below that it is
   * reported as not checked, never skipped silently. */
  if (runs >= 1000) {
    if (st->evolves < 5) BAD("fewer than 5 evolutions completed (%d)", st->evolves);
    if (st->cancels < 5) BAD("fewer than 5 evolutions cancelled (%d)", st->cancels);
    if (n_evo_moves_checked < 3) BAD("fewer than 3 post-evolution moves learned or offered (%d)", n_evo_moves_checked);
  } else {
    printf("evolution coverage floor (5 evolved, 5 cancelled, 3 moves) NOT checked: it needs 1000+ runs, this one has %d\n", runs);
  }
  printf("final blows: %ld direct, %ld unattributed terminal faints\n",OBS.final_direct,OBS.final_unknown);
  printf("combat observer: %ld reports checked (%ld defeats, %ld clears, %ld from a resumed run), %ld batches, %ld observed events, %ld turns kept "
         "(%ld complete), %ld last-fallen named, %ld empty ranges, %ld HP-0 events ignored, %ld events evicted\n",
         OBS.runs, OBS.defeats, OBS.clears, OBS.resumed, OBS.batches, OBS.events, OBS.turns, OBS.full_turns, OBS.faint_known, OBS.empty_ranges,
         OBS.ignored, OBS.evicted);
  /* every GC_EV_BATTLE the screen played the observer took in at its drain, once (a run dropped and continued from its slot leaves its first
   * part out of the reports, so this holds for runs played through) */
  if (!resume_on && !quit_on && OBS.ranges + abandoned_events != st->events[GC_EV_BATTLE])
    BAD("the observer took in %ld battle ranges, the screen played %d (%ld of them in runs walked away from)", OBS.ranges, st->events[GC_EV_BATTLE], abandoned_events);
  if (OBS.runs != ended) BAD("%ld combat reports checked for %d runs", OBS.runs, ended);
  printf("reward screens: %d shops, %d item targets, %d biome maps\n", n_shops, n_item_opens, n_maps);
  if (fusion_on) {
    printf("Classic (Fusion): %d fuses, %d unfusions, %d reversals, %d backed out of; %d checked back on their screen; full-party catches: %d to the PC, %d members to the PC, "
           "%d released or let go; PC: %d visits, %d left, %d choices\n", n_ops[0], n_ops[1], n_ops[2], n_op_back, n_op_checks, n_catch_room[0], n_catch_room[1], n_catch_room[2], n_pc_fresh, n_pc_leaves, n_pc_ops);
    if (runs >= 300 && (!n_ops[0] || !n_ops[1] || !n_ops[2] || !n_op_back || !n_pc_fresh || !n_pc_ops)) BAD("a part of Classic (Fusion) was never used");
    /* a catch with a full party is rare (0 to 3 of a kind in 500 runs): only the long run has to see all three answers */
    if (runs >= 2000 && (!n_catch_room[0] || !n_catch_room[1] || !n_catch_room[2])) BAD("an answer to a catch with a full party was never given");
    /* the weak bot sees about one new biome in 50 runs, the strong one about three a run */
    if (custom_strong && runs >= 80 && (n_pc_fresh < 100 || n_pc_ops < 100)) BAD("the strong runs opened the PC %d times, %d choices", n_pc_fresh, n_pc_ops);
  } else if (n_ops[0] || n_pcs) BAD("Classic (Fusion) in another mode");
  if (n_fuse_scenes != n_fusions + n_op_scenes) BAD("%d fusion scenes for %d fusions", n_fuse_scenes, n_fusions + n_op_scenes);
  printf("DNA Splicers: %d party screens, %d fusions (%d previews, %d answered B first), %d backed out; %d evolutions of a fused member's fusion half, %d of them shown on the field\n", n_fuse_opens, n_fusions, n_previews, n_preview_back, n_fuse_back, n_evo_fusion, n_evo_half_shown);
  if (fusion_on && !n_foe_halves) BAD("no fused foe in the Field view");
  if (fusion_on && !custom_strong && runs >= 10000 && !n_evo_half_shown) BAD("no fusion whose second half evolved was shown as the new pair");
  if (scanner_fixture) {
    printf("IV scanner: %d accepted, %d declined, %d windows\n",n_scanner_yes,n_scanner_no,n_scanner_windows);
    if (!n_scanner_yes || !n_scanner_no || n_scanner_windows!=n_scanner_yes+n_safari_yes)
      BAD("IV scanner missing confirmation or window coverage");
    if (safari_forced) {
      printf("IV scanner in the Safari Zone: %d accepted, %d declined, %d windows, %d RNG checks at the four actions\n", n_safari_yes, n_safari_no, n_safari_windows, n_safari_rng_checks);
      if (!n_safari_yes || !n_safari_no || n_safari_windows != n_safari_yes || n_safari_rng_checks != n_safari_yes + n_safari_no) BAD("the Safari Zone's IV scanner question or window was not covered");
    }
  }
  printf("scenes: %d, of them %d next waves of the same biome (no fade, the player's platform stays)\n", n_scenes, n_seamless);
  if (!n_seamless && n_scenes > 50) BAD("no scene was a next wave of the same biome");
  printf("level ups: %d, of them %d with the stat window\n", n_level_ups, n_level_windows);
  printf("boss foes shown: %d, shield breaks shown: %d\n", n_boss_foes, n_boss_shields);
  printf("Tera icons shown: %d, taken away: %d\n", n_teras_shown, n_teras_cleared);
  if (n_dreams || n_dream_pairs) printf("Weird Dream: %d dreams played, %d pairs\n", n_dreams, n_dream_pairs);
  if (dream_pending) BAD("%d dream pairs handed over and never played", dream_pending);
  if (!n_boss_foes && n_scenes > 50) BAD("no boss was shown");
  printf("encounter fights that began as doubles in the encounter's single scene (Fiery Fallout): %d\n", n_me_doubles);
  printf("commands with the HUD row (wave, biome, money) as the run's: %d\n", n_hud_commands);
  printf("commands with the foe's item bar: %d; enemy items with no icon row: %d; items of a benched Pokemon kept off it: %d; bars that name their holders (doubles): %d\n", n_foe_bars, n_foe_hidden, n_foe_benched, n_foe_named_bars);
  printf("commands with the key item bar: %d; party trays: %d (%d fainted balls, %d in a party order that differs from storage)\n", n_key_bars,
         n_trays, n_fainted_balls, n_reordered_trays);
  if (LOCK.enabled) {
    printf("Lock Capsule: fixture stage %d of 5\n", LOCK.stage);
    if (LOCK.stage != 5) BAD("the Lock Capsule fixture did not finish (stage %d)", LOCK.stage);
  }
  if(FORM.enabled) {
    printf("Check Team: %d opens, directed form action stage %d\n",FORM.opens,FORM.stage);
    if(FORM.opens!=2 || FORM.stage!=3)BAD("Check Team form action/return was not exercised");
  }
  printf("Manage Items: opened %d, transfers %d (%d copies), refused %d, discards %d\n", n_manage, n_transfers,
         n_transfer_copies, n_transfer_refused, n_discards);
  if (!n_foe_bars && n_scenes > 50) BAD("no command showed the foe's items");
  if (!n_hud_commands && n_scenes > 50) BAD("no command had the HUD row fed");
  if (me_fixed == GC_ME_FIERY_FALLOUT && runs >= 20 && !n_me_doubles) BAD("Fiery Fallout forced %d times and its double fight never began in two columns", runs);
  if (!n_key_bars && n_scenes > 50) BAD("no command showed key items");
  if (!n_fainted_balls && n_scenes > 50) BAD("no party tray showed a fainted member");
  if (!n_reordered_trays && n_scenes > 50) BAD("no party tray was checked in a party order that differs from storage");
  if ((!n_manage || !n_transfers || !n_discards) && n_scenes > 50) BAD("Manage Items was never used (opened %d, transfers %d, discards %d)", n_manage, n_transfers, n_discards);
  if (n_level_windows < n_level_ups) BAD("%d level ups without the stat window", n_level_ups - n_level_windows);
  if (!n_level_ups && n_scenes > 50) BAD("no level up was shown");
  printf("music: %d scenes under upstream's track (%d with encounter music before the trainer's first send-out), %d commands under the battle's "
         "music, %d trainer victories under their victory music, %d run ends faded; %d track starts, %d different tracks heard\n",
         M.scenes, M.encounter_scenes, M.commands, M.victories, M.run_end_fades, M.starts, M.n_seen);
  printf("JoJo themes: %s, %d scenes under a character's theme\n", themes ? "in the pack" : "not in the pack", theme_scenes);
  if (themes && custom_strong && runs >= 100 && !theme_scenes) BAD("RUNTEST_THEMES: no JoJo fight played its theme");
  if (!themes && theme_scenes) BAD("%d scenes played a theme the pack does not have", theme_scenes);
  if (M.scenes != st->waves+st->mystery_trainers) BAD("%d scenes set up, the driver counted %d waves and %d same-wave mystery trainer scenes", M.scenes, st->waves,st->mystery_trainers);
  if(n_mystery_trainer_scenes<st->mystery_trainers)BAD("a mystery trainer scene was not rebuilt with trainer art");
  if (n_me_intro_calls != n_me_scenes - (me_scene_open ? 1 : 0)) BAD("%d encounter scenes, %d intro sprite calls", n_me_scenes, n_me_intro_calls);
  printf("encounter scenes: %d, each given its intro sprites on the platform\n", n_me_intro_calls);
  printf("D'Arby's table: %d deals, %d cards turned, %d cleared\n", n_darby_deals, n_darby_reveals, n_darby_clears);
  if (getenv("RUNTEST_DARBY") && custom_on && runs >= 10 && (!n_darby_deals || n_darby_reveals < 2 * n_darby_deals || !n_darby_clears)) BAD("D'Arby's table was not played through");
  printf("Jobin's team: %d fights after a catch, each drawn as him, %d tissue lines\n", n_jobin_punish_scenes, n_jobin_tissue);
  if (n_jobin_tissue != n_jobin_punish_scenes) BAD("%d fights of Jobin's team, %d of his tissue lines", n_jobin_punish_scenes, n_jobin_tissue);
  printf("Jobin's duel: %d started, %d meter moves, %d move animations (%d rounds his first), %d ended, %d by a Grip at 0 with %d faints\n", n_jobin_starts, n_jobin_sets, n_jobin_anims, n_jobin_his_first, n_jobin_ends, n_jobin_flips, n_jobin_faints);
  if (n_jobin_anims % 2) BAD("%d duel animations: a round without its pair", n_jobin_anims);
  if (n_jobin_faints != n_jobin_flips) BAD("%d duels decided by a Grip at 0, %d faints", n_jobin_flips, n_jobin_faints);
  if (me_fake_talks) {
    printf("encounter talk: %d intros, %d chosen options' texts, %d messages with page breaks, %d Part-Timer lines, %d ability questions\n", n_intro_talks, n_picked_talks, n_paged,
           n_tired_lines, n_ability_prompts);
    if (!n_intro_talks || !n_picked_talks || n_paged <= n_intro_talks || !n_tired_lines) BAD("the encounter talk was not played (or no game message had a page break)");
  }
  if (getenv("RUNTEST_TONIO") && custom_on) printf("Tonio's table: %d questions, %d menus after a meal, %d fed Pokemon seen at 1 HP; the wave after: %d came through, %d fainted\n", n_tonio_questions, n_tonio_menus, n_tonio_fed_seen, n_tonio_survived, n_tonio_fainted);
  if (getenv("RUNTEST_TONIO") && custom_on && runs >= 10 && (!n_tonio_questions || !n_tonio_menus || !n_tonio_fed_seen)) BAD("Tonio's meals were not played (no plate was eaten)");
  if (getenv("RUNTEST_TONIO") && custom_on && runs >= 10 && !n_tonio_survived) BAD("nobody came through the wave after Tonio's meal (the boosts were never given)");
  if (getenv("RUNTEST_JOBIN") && custom_on && runs >= 10 && (!n_jobin_starts || !n_jobin_sets || !n_jobin_anims)) BAD("Jobin's duel was not played (no move animations)");
  if (getenv("RUNTEST_JOBIN") && custom_on && runs >= 30 && !n_jobin_punish_scenes) BAD("nobody was caught cheating in %d runs: his team was not fought", runs);
  if (n_jobin_starts < n_jobin_ends || n_jobin_starts > n_jobin_ends + 1) BAD("%d duels started, %d ended", n_jobin_starts, n_jobin_ends);
  if(custom_strong&&runs>=200&&!st->mystery_trainers)BAD("no same-wave mystery trainer scene was exercised");
  printf("mystery trainers: %d same-wave scenes rebuilt with trainer art and encounter music\n",n_mystery_trainer_scenes);
  printf("victory music: %d trainer slide-backs checked against the beaten trainer's own track\n", M.slide_backs);
  /* Keep actual trainer victory/encounter coverage required. The additional
   * directed run supplies it even when every random team loses early. */
  if (trainer_music_fixture && M.victories <= trainer_music_victories)
    BAD("the additional directed run did not reach a trainer victory reward screen");
  if (runs >= 300) {
    if (!M.victories) BAD("no trainer victory reached the reward screen");
    if (!M.encounter_scenes) BAD("no trainer with encounter music came up");
  } else {
    printf("music coverage floor (a trainer victory, a trainer with encounter music) NOT checked: it needs 300+ runs, this one has %d\n", runs);
  }
  printf("player centred in a double: %d scenes began centred, %d moves to the centre at a turn's end, %d moves back to a column, %d commands asked centred\n",
         n_centred_scenes, n_centre_events, n_centre_back_events, n_centred_commands);
  if (save_on) {
    printf("saving: %d save points, %d written, %d failed, %d resumed from the slot; encounter questions: %d saved, %d resumed from the slot\n", W.expected_saves, st->saves,
           st->save_failed, n_resumes, n_me_saves, n_me_resumes);
    if (st->save_failed) BAD("%d saves failed", st->save_failed);
    if (st->saves != W.expected_saves) BAD("%d saves written for %d save points", st->saves, W.expected_saves);
    if (!W.expected_saves) BAD("no save points were reached");
    if (resume_on && !n_resumes) BAD("no run was resumed");
    if (me_cycle || me_fixed >= 0) {
      printf("encounters: %d kinds saved at their question, %d continued from it\n", __builtin_popcountll(me_types_saved), __builtin_popcountll(me_types_resumed));
      if (runs >= 300 && __builtin_popcountll(me_types_saved) < 20) BAD("only %d kinds of encounter were saved at their question", __builtin_popcountll(me_types_saved));
      if (runs >= 300 && resume_on && __builtin_popcountll(me_types_resumed) < 10) BAD("only %d kinds of encounter were continued from their question", __builtin_popcountll(me_types_resumed));
    }
    if (runs >= 100 && me_cycle && !n_me_saves) BAD("no encounter's first question was saved");
    if (runs >= 100 && me_cycle && resume_on && !n_me_resumes) BAD("no run was continued from an encounter's first question");
    if (quit_on) {
      printf("in-run menu: %d opened, %d Save and Quit answered Yes (%d continued from the slot), %d backed out of\n", n_menu_opened, n_menu_yes, n_resumes,
             n_menu_no);
      if (!n_menu_yes || !n_menu_no) BAD("the menu was not both quit and backed out of (%d / %d)", n_menu_yes, n_menu_no);
      if (st->quits != n_menu_yes || n_quit_callbacks != n_menu_yes || n_resumes != n_menu_yes)
        BAD("%d Yes answers, %d counted by the driver, %d app callbacks, %d resumes", n_menu_yes, st->quits, n_quit_callbacks, n_resumes);
    }
  }
  if (custom_on) {
    const cr_stats* cs = cr_stats_get();
    unsigned regular = sysd_get()->voucher_counts[GC_VOUCHER_REGULAR];
    const cc_meta* m = cs_meta();
    unsigned claimed = 0, stored = 0;
    for (unsigned i = 0; m && i < m->roster.count; i++) {
      claimed += m->roster.rec[i].life == CC_LIFE_REWARD_CLAIMED;
      stored += m->roster.rec[i].life == CC_LIFE_STORED;
    }
    printf("custom: %d runs ended and committed (%d Nemeses made, %d finishers the store refused, %d defeats with no reliable finisher); %u waves reported, %u windows; "
           "%u offers (%u accepted, %u declined), %u enemies built, %u refused; %u won, %u lost, %u vouchers claimed (%u in the wallet); roster %u (%u claimed, %u stored); "
           "%u runs resumed, %u candidates handed over, %u without; %u stopped for the card\n",
           CU.commits, CU.nemeses, CU.store_refused, CU.no_finisher, cs->waves, cs->windows, cs->offers, cs->accepts, cs->declines, cs->built, cs->refused, cs->wins,
           cs->losses, cs->claims, regular, m ? m->roster.count : 0, claimed, stored, cs->runs_resumed, cs->candidates, cs->candidates_none, cs->degraded);
    printf("custom: %u eligible trainer waves, %u JoJo trainers (%d intros, %d iconic lines played)\n", cs->jojo_waves, cs->jojo_fights, n_jojo_intro, n_jojo_talk);
    printf("custom: %d scenes of D'Arby's rematch\n", n_darby_rematches);
    if (n_jojo_intro != n_jojo_talk) BAD("%d Bizarre Foe intros but %d iconic lines", n_jojo_intro, n_jojo_talk);
    if (runs >= 200 && !n_jojo_talk) BAD("no JoJo trainer came up in %d custom runs", runs);
    printf("custom: finishers the store refused, by reason:");
    for (int k = 1; k < CC_REFUSE_COUNT_; k++)
      if (CU.refusal[k]) printf(" %s %d,", cc_refusal_str(k), CU.refusal[k]);
    printf("\n");
    if (CU.commits != ended) BAD("%d custom runs ended, %d committed", ended, CU.commits);
    /* the runs' own rewards (trainer vouchers) are in the wallet too: it holds at least the claims */
    if (regular - vouchers0 < cs->claims) BAD("%u vouchers claimed, %u more in the wallet", cs->claims, regular - vouchers0);
    if (cs->wins != cs->claims) BAD("%u rematches won, %u vouchers claimed", cs->wins, cs->claims);
    printf("custom: %d commands asked against a rematch enemy, none offering Run\n", n_rematch_cmds);
    if (custom_strong && runs >= 100 && !n_rematch_cmds) BAD("no command was asked against a rematch enemy");
    if (cs->offers != cs->accepts + cs->declines) BAD("%u offers, %u answers", cs->offers, cs->accepts + cs->declines);
    if (cs->built + cs->refused != cs->accepts) BAD("%u accepted, %u built or refused", cs->accepts, cs->built + cs->refused);
    if (cs->degraded) BAD("%u runs lost their rematch to a card that refused a write", cs->degraded);
    if (m && cc_meta_validate(m) != CC_OK) BAD("the remembered enemies do not validate");
    if (ptx_pending()) BAD("a transaction is left pending");
    printf("custom: %d offer intros showed the Nemesis; after the answer %d stayed (accepted) and %d went back for the wave's own enemy\n", n_offer_intros, n_offer_kept, n_offer_swapped);
    if ((unsigned)n_offer_intros != cs->offers) BAD("%u offers, %d intros that showed the Nemesis", cs->offers, n_offer_intros);
    if (custom_strong && runs >= 100) {
      if (!cs->offers) BAD("no rematch was offered");
      if (!cs->wins) BAD("no rematch was won");
      if (!n_offer_kept || !n_offer_swapped) BAD("the offer was not both taken (%d) and refused (%d) with the Nemesis on screen", n_offer_kept, n_offer_swapped);
    }
  }
  if (sys_on) {
    int caught = 0, seen = 0;
    for (int i = 0; i <= GC_MAX_SPECIES_ID; i++) {
      caught += g_sys.dex[i].caught_attr != 0;
      seen += g_sys.dex[i].seen_attr != 0;
    }
    if (save_on && !n_sys_saves) BAD("the system data was never saved");
    save_sys_check(); /* and once more at the end */
    printf("system data (%s): %d species caught at the start, %d at the end (%d seen); %d serialized and loaded back\n", sys_mode,
           caught_at_start, caught, seen, n_sys_saves);
    if (eggs_enabled) {
      const int skip = gset_egg_skip();
      printf("eggs (Egg Skip %s): %d given, %d hatched: %d one at a time, %d in %d summaries; %d Oh? lines, %d prompts (%d yes), %d pops\n", skip == GSET_EGG_NEVER ? "Never" : skip == GSET_EGG_ASK ? "Ask" : "Always",
             egg_given, (int)g_sys.stats.total_hatches, n_egg_each, n_egg_summary_hatches, n_egg_summary, n_egg_oh, n_egg_prompts, n_egg_yes, n_egg_pops);
      if (n_egg_each + n_egg_summary_hatches != (int)g_sys.stats.total_hatches) BAD("%d hatches were shown (%d + %d), %d happened", n_egg_each + n_egg_summary_hatches, n_egg_each, n_egg_summary_hatches, (int)g_sys.stats.total_hatches);
      if (n_egg_pops != n_egg_summary) BAD("%d summaries, %d pops", n_egg_summary, n_egg_pops);
      if (n_egg_summary_hatches < 2 * n_egg_summary) BAD("a summary of fewer than two hatches");
      if (skip == GSET_EGG_NEVER && (n_egg_summary || n_egg_prompts || n_egg_oh)) BAD("Never: %d summaries, %d prompts, %d Oh?", n_egg_summary, n_egg_prompts, n_egg_oh);
      if (skip == GSET_EGG_ALWAYS && (n_egg_prompts || n_egg_oh != n_egg_summary || (n_egg_summary && egg_summary_block_ms != 2000))) BAD("Always: %d prompts, %d Oh? for %d summaries, blocked %d ms", n_egg_prompts, n_egg_oh, n_egg_summary, egg_summary_block_ms);
      if (skip == GSET_EGG_ASK && (n_egg_oh != n_egg_prompts || n_egg_summary != n_egg_yes || (n_egg_summary && egg_summary_block_ms != 1000))) BAD("Ask: %d Oh?, %d prompts, %d yes, %d summaries, blocked %d ms", n_egg_oh, n_egg_prompts, n_egg_yes, n_egg_summary, egg_summary_block_ms);
      if (egg_given >= 2 && skip != GSET_EGG_NEVER && !n_egg_oh) BAD("no wave hatched two eggs: the flow was not exercised");
    }
  }
  printf("events handled: message %d, battle %d, wave %d, summon %d, recall %d, hp %d, exp %d, level up %d, learned %d, evolved %d, mystery %d\n",
         st->events[GC_EV_MESSAGE], st->events[GC_EV_BATTLE], st->events[GC_EV_WAVE], st->events[GC_EV_SUMMON], st->events[GC_EV_RECALL],
         st->events[GC_EV_HP], st->events[GC_EV_EXP], st->events[GC_EV_LEVEL_UP], st->events[GC_EV_MOVE_LEARNED], st->events[GC_EV_EVOLVED],
         st->events[GC_EV_MYSTERY]);
  printf("duplicate messages dropped %d; HP/status brought up to date at a command %d; switch-ins not found %d; screen/run mismatches %d; stuck %d; model violations %d\n",
         st->dup_dropped, st->hp_resynced, st->not_found, st->shown_mismatch, st->stuck, violations);
  if (n_intro_foe0_down) printf("loaded wild doubles begun with only the second foe standing: %d\n", n_intro_foe0_down);
  if (violations) printf("first violation: %s\n", first_violation);
  if (softlocks) printf("no-target softlocks walked away from: %d\n", softlocks);
  if (deadlock) printf("DEADLOCK: nothing was pending after %ld steps (run %d, wave %d)\n", steps, st->runs, rs_run()->wave);
  if (no_progress) printf("NO PROGRESS: no new wave in 20000 steps (wave %d)\n", rs_run()->wave);
  if(cfg_ask_switch){printf("will-you-switch answers: yes %d no %d, second Pokemon of a double battle %d\n",n_switch_yes,n_switch_no,n_switch_second);if(!n_switch_second)BAD("no double battle asked the second Pokemon");if(!n_switch_yes||!n_switch_no)BAD("the Will you switch? question was not answered both ways");}
  if(getenv("RUNTEST_EVENT_STORE")){printf("external event storage promotions %d\n",event_store_promotions);if(!event_store_promotions)BAD("external event storage was not exercised");}
  {
    int handled = 0;
    for (int i = 0; i < 16; i++) handled += st->screens[i];
    printf("candy bar: %u resets for %d runs started or loaded, %u releases for %d screens handled\n", n_candy_resets, st->runs, n_candy_releases, handled);
    if (n_candy_resets != (unsigned)st->runs) BAD("%u candy bar resets for %d runs started or loaded", n_candy_resets, st->runs);
    if (!handled || n_candy_releases < (unsigned)handled) BAD("%u candy bar releases for %d screens handled", n_candy_releases, handled);
    printf("time of day: %u settings for %u battle scenes set up\n", n_tod_sets, n_scene_begins);
    if (!n_scene_begins || n_tod_sets != n_scene_begins) BAD("%u time-of-day settings for %u battle scenes set up", n_tod_sets, n_scene_begins);
  }
  const bool fail = violations || st->not_found || st->shown_mismatch || st->stuck || deadlock || no_progress || ended < runs;
  printf(fail ? "FAILED\n" : "OK\n");
  if (save_dir[0]) {
    /* the temporary folder this run made */
    char cmd[128];
    if (chdir("/") == 0) {
      snprintf(cmd, sizeof cmd, "rm -rf %s", save_dir);
      if (system(cmd) != 0) printf("(could not remove %s)\n", save_dir);
    }
  }
  return fail ? 1 : 0;
}

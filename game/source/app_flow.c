/* The app's screen flow (see app_flow.h). */
#include "app_flow.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "capsule_screen.h"
#include "gacha_screen.h"
#include "profile_tx.h"
#include "combat_observer.h"
#include "custom_run.h"
#include "custom_store.h"
#include "game_settings.h"
#include "gc/run.h"
#include "halloffame.h"
#include "halloffame_screen.h"
#include "history_screen.h"
#include "i18n.h"
#include "name_entry.h"
#include "radar_screen.h"
#include "result_screen.h"
#include "run_history.h"
#include "achv_screen.h"
#include "egglist_screen.h"
#include "pokedex_screen.h"
#include "gamestats_screen.h"
#include "achv_toast.h"
#include "run_saves.h"
#include "run_settings.h"
#include "settings_screen.h"
#include "slot_screen.h"
#include "starter_data.h"
#include "starter_host.h"
#include "challenge_select.h"
#include "fusion_modifiers.h"
#include "ifpak.h"
#include "football_screen.h"
#include "system_data.h"
#include "title_screen.h"
#include "ui.h"
#include "ui_widgets.h"
#include "win_gains.h"

static struct {
  rs_config first;          /* the debug config, for the first New Game */
  bool first_used;
  uint32_t runs_started;
  rsv_info info[RSV_SLOTS]; /* what each slot holds, as of the last look */
  int slot;                 /* the slot the run on screen is saved into */
  result_args result;
  const co_report* kept;    /* the report whose custom store write failed: tried once more when the result screen is left */
  bool custom;              /* the run on screen (or about to start) has the rematch overlay (csession_<n>, custom_run.h): Classic and Bizarre runs */
  bool bizarre;             /* ... and it is a Classic (Bizarre) one: the JoJo trainers and the Pillar Men are on. Only read for a run about to start */
  bool fusion;               /* ... and a Classic (Fusion) one: free fusions and a PC. Only read for a run about to start */
  bool kind[RSV_SLOTS];     /* what each slot of the list holds: true = a custom run (csession_<n>), false = an ordinary one */
  rset_values settings;     /* the run settings screen's last values */
  gc_challenge_set challenges;  /* Challenge Mode: the challenge screen's last values (the screen opens on them again) */
  bool challenges_chosen;   /* ... and the player has confirmed them for the run about to start (cleared when the run settings start again) */
  uint8_t fusion_mods[FMM_COUNT];  /* Classic (Fusion): the Fusion Modifiers screen's last values */
  uint8_t bizarre_mods[FMM_COUNT]; /* Classic (Bizarre): the Bizarre Modifiers screen's */
  uint16_t lottery_drawn[2][SH_LOTTERY_PICKS]; /* either one: the Starter Lottery's draws that no run has begun with yet: kept, so there is no
                                                 * drawing again. [1]: drawn with No Cost Limit, which a limited team could not take */
  bool mods_chosen;         /* the modifiers screen of the run about to start is confirmed, as challenges_chosen */
  char note[CS_WHY_LEN + 64];
} A;

static void show_title(void);
static void show_radar(void);
static void show_gacha(void);
static void show_history(void);
static void show_hall_of_fame(void);
static void show_achievements(void);
static void show_gamestats(void);
static void show_egglist(void);
static void show_pokedex(void);
static void show_settings(void);
static void show_capsule_preview(int n);
static int g_capsule_preview; /* the debug preview's result count, 0 = none (survives app_start's reset) */
static void show_slots(slots_mode mode, int cursor);
static void on_run_end(int kind, void* arg);
static void on_run_quit(void* arg);

/* ------------------------------------------------------------------ the run */

/* The run about to start has a modifiers screen: Classic (Fusion) and Classic (Bizarre). Each keeps its own values */
static bool has_mods(void) { return (A.fusion || A.bizarre) && A.settings.mode == GAME_MODES_CLASSIC; }
static uint8_t* run_mods(void) { return A.bizarre ? A.bizarre_mods : A.fusion_mods; }
static bool no_cost_limit(void) { return has_mods() && run_mods()[GC_FM_NO_COST_LIMIT] && !run_mods()[GC_FM_HARD]; }

/* The config of the run about to start in `slot`. `fresh`: a new game, which takes the debug config the first time. */
static rs_config run_config(int slot, bool fresh) {
  rs_config c;
  memset(&c, 0, sizeof c);
  if (fresh && !A.first_used && !A.custom && A.settings.mode != GAME_MODES_DAILY) {
    c = A.first; /* seed and starters from rundriver.txt (an ordinary run's) */
    A.first_used = true;
  }
  c.custom = A.custom;
  c.bizarre = A.custom && A.bizarre;
  c.fusion = A.fusion && A.settings.mode == GAME_MODES_CLASSIC;
  if (has_mods()) memcpy(c.fusion_mods, run_mods(), sizeof c.fusion_mods);
  c.ask_switch = gset_ask_switch(); /* Settings' Battle Style: SWITCH (upstream's default) asks "Will you switch?" at a wild battle's start, SET does not */
  c.mode = A.settings.mode;
  if (c.mode == GAME_MODES_CHALLENGE) c.challenges = A.challenges;
  /* each run has its own randomness: the session's base, and when the player got here (frames since boot) */
  c.entropy = A.first.entropy ^ (A.runs_started * 0x9E3779B1u) ^ (ui_frame() * 2654435761u);
  A.runs_started++;
  c.save = true;
  c.slot = slot;
  c.on_end = on_run_end;
  c.on_quit = on_run_quit;
  /* the run reads and updates the system data (the dex, the starter unlocks), written with each save of the run. The species in
   * rundriver.txt are a developer's team and may not be unlocked: that run has none. */
  if (c.n_starters == 0) {
    c.sys = sysd_get();
    c.save_sys = sysd_save;
  }
  /* what a Classic win will give is the difference between the system data as it is now and as the win leaves it (win_gains.h) */
  wg_snapshot(c.sys);
  A.slot = slot;
  return c;
}

/* the file name of a slot: the ordinary run's or the custom run's */
static const char* slot_file(int slot, bool custom, char out[24]) {
  if (custom)
    snprintf(out, 24, CR_FILE_PREFIX "%d", slot);
  else
    rsv_slot_name(slot, out);
  return out;
}
static const char* slot_file_of(int slot, char out[24]) { return slot_file(slot, A.kind[slot], out); }

/* The five slots hold ordinary and custom-file runs alike (lorenzo, 2026-10-19: one Load Game, each run labelled with its mode). A slot
 * shows its ordinary run, else its custom-file one; both only exist from before the lists were one, and then the ordinary run shows and
 * the custom-file one comes back once that is deleted. Since the Bizarre mode (2026-11-15) the custom file is what every new Classic and
 * Bizarre run is saved in; the ordinary kind holds Endless runs and the Classic runs saved before that (no rematches for those). */
static void look(void) {
  static rsv_info custom[RSV_SLOTS];
  rsv_inspect_all(A.info);
  cr_inspect_all(custom);
  for (int i = 0; i < RSV_SLOTS; i++) {
    A.kind[i] = A.info[i].status == RSV_EMPTY && custom[i].status != RSV_EMPTY;
    if (A.kind[i]) A.info[i] = custom[i];
    A.info[i].custom = A.kind[i];
    char file[24];
    if (A.info[i].status == RSV_OK) rsv_name_get(slot_file_of(i, file), A.info[i].run_key, A.info[i].name);
  }
}

static void tell(const char* text) {
  look();
  slot_screen_refresh();
  slot_screen_message(text);
}

/* Loads the run in `slot` and shows it. When it can't, the slot list says why: after a Continue the list opens on the slot. */
static void load_slot(int slot, bool from_list) {
  look();
  A.custom = A.kind[slot];
  rs_config c = run_config(slot, false);
  char why[RSV_WHY_LEN];
  const rsv_status st = rs_resume(&c, why);
  if (st == RSV_OK) {
    if (A.custom) rsv_set_last_slot(slot); /* Continue's slot (an ordinary load sets it itself) */
    rsv_set_title_fusion(A.info[slot].fusion);
    return;
  }
  if (!from_list) {
    look();
    show_slots(SLOTS_LOAD, slot);
  }
  tell(st == RSV_EMPTY ? "There is no run in that slot." : why);
}

/* The run starts with `team` (NULL: a developer's team from rundriver.txt, no starter select). The slot's old run goes only now,
 * once the player has confirmed a team: backing out of the starter select leaves it as it was. */
static void start_new_run(int slot, const gc_starter* team, int n_team, bool from_starter_select) {
  /* the slot is one place for either kind of run: whatever it held goes */
  if (!(cr_clear(slot) && rsv_clear(slot))) {
    if (from_starter_select) show_slots(SLOTS_NEW, slot);
    tell("The old run in that slot could not be removed from the SD card.");
    return;
  }
  rs_config c = run_config(slot, true);
  if (team) {
    memcpy(c.team, team, (size_t)n_team * sizeof team[0]);
    c.n_team = n_team;
  }
  if (!rs_start(&c)) {
    if (from_starter_select) show_slots(SLOTS_NEW, slot);
    tell(A.custom && cr_error()[0] ? cr_error() : "The run could not be started.");
    return;
  }
  if (A.custom) rsv_set_last_slot(slot);
  rsv_set_title_fusion(c.fusion);
}

static bool lottery_on(void) { return has_mods() && run_mods()[FMM_LOTTERY]; }

static void on_starters_chosen(const gc_starter* team, int n, void* arg) {
  if (lottery_on()) memset(A.lottery_drawn[no_cost_limit()], 0, sizeof A.lottery_drawn[0]); /* the draw is used: the next run draws again */
  start_new_run((int)(long)arg, team, n, true);
}

static void new_run_in(int slot);

/* upstream's Exit on the starter select: back to the title; a Challenge Mode run goes back to the challenge screen (tryExit: SelectChallengePhase) */
static void on_starters_exit(void* arg) {
  if (A.settings.mode == GAME_MODES_CHALLENGE) {
    A.challenges_chosen = false;
    new_run_in((int)(long)arg);
    return;
  }
  if (has_mods()) {   /* Classic (Fusion) and (Bizarre): back to their modifiers, the same way */
    A.mods_chosen = false;
    new_run_in((int)(long)arg);
    return;
  }
  show_title();
}

/* the challenge screen's Start: the values are the run's; the starter select follows */
static void on_challenges_start(const gc_challenge_set* set, void* arg) {
  A.challenges = *set;
  A.challenges_chosen = true;
  new_run_in((int)(long)arg);
}

/* a modifiers screen's Start: the values are the run's; the starter select follows */
static void on_fusion_mods_start(const uint8_t values[FMM_COUNT], void* arg) {
  memcpy(run_mods(), values, sizeof A.fusion_mods);
  A.mods_chosen = true;
  new_run_in((int)(long)arg);
}

/* B on the challenge screen or a modifiers screen: back to the title */
static void on_challenges_back(void* arg) {
  (void)arg;
  show_title();
}

/* The custom file cannot be used: its reason is long ("... It is left as it is, and nothing is saved to it ..."), the message box holds two
 * lines, so the player gets the first sentence. */
static void tell_custom_unusable(const char* why) {
  char t[CR_WHY_LEN];
  snprintf(t, sizeof t, "%s", why && why[0] ? why : "The custom content file cannot be used.");
  for (char* p = t; *p; p++)
    if (*p == '.' && (p[1] == ' ' || p[1] == 0)) {
      p[1] = 0;
      break;
    }
  tell(t);
}

static void new_run_in(int slot) {
  char custom_note[CR_WHY_LEN + 64];
  custom_note[0] = 0;
  /* the first New Game of a session with a developer's team (rundriver.txt) is an ordinary run, as before the rematches were Classic's */
  if (A.custom && !A.first_used && A.first.n_starters > 0) A.custom = A.bizarre = A.fusion = false;
  if (A.custom) {
    char why[CR_WHY_LEN];
    if (!cr_usable(why)) {
      if (A.bizarre) { /* the Bizarre mode is the custom content: it does not start without its file */
        tell_custom_unusable(why);
        return;
      }
      /* a Classic run does not wait for the rematch file: it starts as an ordinary run, and says so */
      A.custom = false;
      snprintf(custom_note, sizeof custom_note, "No rematches in this run: the remembered-enemies file cannot be used.");
    }
  }
  /* the list never offers this: what can't be read is not overwritten */
  if (A.info[slot].status == RSV_INCOMPATIBLE) {
    tell("That slot holds a save this version can't read. It is not overwritten.");
    return;
  }
  /* a Daily Run has no starter select: its three starters come from the date's seed (TitlePhase.initDailyRun), so the slot is taken and the run starts */
  if (A.settings.mode == GAME_MODES_DAILY) {
    start_new_run(slot, NULL, 0, false);
    return;
  }
  /* a developer's team (rundriver.txt) starts the run without the starter select, as before it existed */
  if (!A.custom && !A.first_used && A.first.n_starters > 0) {
    start_new_run(slot, NULL, 0, false);
    return;
  }
  /* an unreadable system file is not repaired or overwritten: the player starts with the defaults, and is told */
  char why[SYSD_WHY_LEN], notice[SYSD_WHY_LEN + 96];
  const char* text = custom_note[0] ? custom_note : NULL;
  if (sysd_state(why) == SYSD_UNREADABLE) {
    snprintf(notice, sizeof notice, "%s The file is left as it is, and nothing is saved to it until it is removed.", why);
    text = notice;
  }
  /* Challenge Mode: the challenge screen first (SelectChallengePhase), then the starter select with its rules */
  if (A.settings.mode == GAME_MODES_CHALLENGE && !A.challenges_chosen) {
    const chsel_args ca = {.values=A.challenges,.on_start=on_challenges_start,.on_back=on_challenges_back,.arg=(void*)(long)slot};
    chsel_open(&ca);
    return;
  }
  /* Classic (Fusion) and (Bizarre): their modifiers first, then the starter select */
  if (has_mods() && !A.mods_chosen) {
    fmsel_args fa = {.pictures=A.fusion&&ifpak_open_default(),.bizarre=A.bizarre,.on_start=on_fusion_mods_start,.on_back=on_challenges_back,.arg=(void*)(long)slot};
    memcpy(fa.values, run_mods(), sizeof fa.values);
    fmsel_open(&fa);
    return;
  }
  const sh_events ev = {.on_start=on_starters_chosen,.on_exit=on_starters_exit,.arg=(void*)(long)slot,
                        .mode=A.settings.mode,.challenges=A.settings.mode==GAME_MODES_CHALLENGE?&A.challenges:NULL,
                        .lottery=lottery_on()?A.lottery_drawn[no_cost_limit()]:NULL,.no_cost_limit=no_cost_limit()};
  if (!sh_open(sysd_get(), text, &ev)) tell("There is no Pokemon to start with.");
}

static void on_result_done(void* arg) {
  (void)arg;
  /* the SD card refused the report at the run's end: one more try before it is gone (the store is idempotent by run, so a report
   * that did get written cannot be stored twice) */
  if (A.kept) {
    cs_commit_defeat(A.kept, rs_custom_defeat());
    A.kept = NULL;
  }
  show_title();
}

/* The run is over: its slot is cleared (upstream's tryClearSession) and the result screen takes over. */
static void on_run_end(int kind, void* arg) {
  (void)arg;
  memset(&A.result, 0, sizeof A.result);
  A.result.victory = kind == GC_SCREEN_CLEAR;
  rsv_summarize(rs_run(), &A.result.run);
  A.result.run.status = RSV_OK;
  A.result.run.bizarre = cr_ended_bizarre(); /* the run state does not say: the custom run did */
  A.result.report = co_report_get(); /* taken by the run driver as the run ended, before the slot is cleared below */
  A.result.on_done = on_result_done;
  /* the win's unlocks, vouchers and ribbons: game-core has already changed the system data as the run was cleared */
  /* a Bizarre win has no Ivy (lorenzo 2026-11-30): straight to the end card */
  A.result.ending = A.result.victory && (rs_run()->run.mode == GAME_MODES_CLASSIC || rs_run()->run.mode == GAME_MODES_CHALLENGE) && !cr_ended_bizarre();
  A.result.endless_ending = A.result.victory && (rs_run()->run.mode == GAME_MODES_ENDLESS || rs_run()->run.mode == GAME_MODES_SPLICED_ENDLESS);
  static wg_gains gains;
  A.result.gains = A.result.victory && wg_collect(rs_run()->sys, rs_run(), &gains) > 0 ? &gains : NULL;
  /* The custom store takes the report BEFORE the slot is cleared. If the app stops between the two, Continue reloads the save from the
   * start of the lost encounter and the player plays the wave again, with a stored report of the defeat they undid (and no Nemesis: the
   * app never inserts one). The other order would lose the report of a defeat that stood. A report is also only ever a post-mortem: the
   * worse outcome of the first order is a stale report, the worse outcome of the second is a missing one. */
  A.kept = NULL;
  A.note[0] = 0;
  if (A.result.report) {
    /* a custom run's defeat comes with the enemy the faint hook named (NULL for an ordinary run: cs_commit_defeat is cs_commit then) */
    const cs_result stored = cs_commit_defeat(A.result.report, rs_custom_defeat());
    if (stored.outcome == CS_WRITE_FAILED) A.kept = A.result.report;
    const char* note = cs_note(stored.outcome);
    if (stored.outcome == CS_FILE_UNUSABLE || stored.outcome == CS_NO_DURABLE_RUN) {
      char why[CS_WHY_LEN];
      if (cs_get_state(why) == CS_UNREADABLE) { /* the run had no durable uid because the file cannot be used: say why */
        snprintf(A.note, sizeof A.note, "%s", why);
        note = NULL;
      }
    }
    if (note) snprintf(A.note, sizeof A.note, "%s", note);
    else if (stored.outcome == CS_STORED && stored.commit.record_id)
      snprintf(A.note, sizeof A.note, "The enemy that beat you was remembered. It may challenge you again.");
    else if (A.custom && !A.result.victory && (note = cr_not_remembered_note(&stored, rs_custom_defeat() != NULL)) != NULL)
      /* a Custom Run's defeat that left the Radar as it was says why (a boss, a trainer's Pokemon, a fight that was not an attack...) */
      snprintf(A.note, sizeof A.note, "%s", note);
    A.result.note = A.note[0] ? A.note : NULL;
  }
  /* the run's line in the Run History (upstream's GameOverPhase: getRunHistoryEntry, saveRunHistory), with the name the player gave it. A
   * history that can't be written (or read, which it is then never overwritten for) does not stop the result screen: it says so. */
  {
    static rh_entry entry; /* not on the stack: an entry is nearly a kilobyte */
    char file[24], name[RSV_NAME_LEN];
    name[0] = 0;
    rsv_name_get(slot_file(A.slot, A.custom, file), A.result.run.run_key, name);
    rhist_record(rs_run(), A.result.victory, (int64_t)time(NULL), name, &entry);
    entry.bizarre = cr_ended_bizarre();
    if (!rhist_add(&entry, NULL)) {
      const char* msg = "The run could not be added to the Run History.";
      const size_t used = strlen(A.note);
      snprintf(A.note + used, sizeof A.note - used, "%s%s", used ? " " : "", msg);
      A.result.note = A.note;
    }
    /* a win also puts the team in the Hall of Fame (lorenzo 2026-12-26), which keeps it for good and with the fusions' pictures as they are drawn now */
    if (A.result.victory) {
      static hof_entry hall; /* not on the stack: a team is over a kilobyte */
      hof_record(rs_run(), (int64_t)time(NULL), name, &hall);
      hall.bizarre = cr_ended_bizarre();
      if (!hof_add(&hall, NULL)) {
        const char* msg = "The team could not be added to the Hall of Fame.";
        const size_t used = strlen(A.note);
        snprintf(A.note + used, sizeof A.note - used, "%s%s", used ? " " : "", msg);
        A.result.note = A.note;
      }
    }
  }
  if (A.custom)
    cr_clear(A.slot);
  else
    rsv_clear(A.slot);
  /* what the run won or caught (a Classic clear is recorded by game-core as the run ends) goes to the SD card now. A refusal is not
   * lost: the next save point of the next run writes it again. */
  if (rs_run()->sys) sysd_save();
  result_screen_open(&A.result);
}

/* Save and Quit from the in-run menu (run_menu.h): the run's slot holds the save of the battle's start, which is where Continue picks
 * it up again, and upstream's reset(true) brings the title. The cached system data upstream saves is what the battle's start wrote too,
 * so what the battle changed in memory and never wrote (a catch, the dex) is dropped: the next look at the system data reads the card. */
static void on_run_quit(void* arg) {
  (void)arg;
  sysd_reset();
  show_title();
}

/* ------------------------------------------------------------------ the slot list */

static slots_mode g_mode;

static void on_pick(int slot, void* arg) {
  (void)arg;
  if (g_mode == SLOTS_LOAD)
    load_slot(slot, true);
  else
    new_run_in(slot);
}

static void on_delete(int slot, void* arg) {
  (void)arg;
  if (!(A.kind[slot] ? cr_clear(slot) : rsv_clear(slot))) {
    tell("The run could not be deleted from the SD card.");
    return;
  }
  look();
  slot_screen_refresh();
}

/* Rename Run (upstream's RENAME_RUN): the name is typed on name_entry.h's screen and kept beside the slot's file (run_saves.h). An empty
 * name does nothing and counts as done, as upstream's renameSession does. */
static void on_renamed(const char* text, void* arg) {
  const int slot = (int)(long)arg;
  bool failed = false;
  if (text && text[0]) {
    char file[24];
    failed = !rsv_name_set(slot_file_of(slot, file), A.info[slot].run_key, text);
  }
  show_slots(SLOTS_LOAD, slot);
  if (failed) tell("The name could not be written to the SD card.");
}

static void on_rename(int slot, void* arg) {
  (void)arg;
  const name_entry_args a = {"menu:renameRun", "menu:runName", "menu:rename", "menu:cancel", RSV_NAME_MAX, on_renamed, (void*)(long)slot};
  name_entry_open(&a);
}

static void on_back(void* arg) {
  (void)arg;
  show_title();
}

static void show_slots(slots_mode mode, int cursor) {
  g_mode = mode;
  look();
  slot_screen_open(&(slots_args){mode, A.info, cursor, on_pick, on_delete, on_rename, on_back, NULL});
}

/* ------------------------------------------------------------------ the title */

/* The run settings' Start: the Mode picks the kind of run the slot list starts. Classic and Classic (Bizarre) are runs with the rematch overlay
 * (a Classic game mode underneath); Endless runs are ordinary. A custom file that cannot be used is said so for Bizarre, not guessed around
 * (the list opens all the same, and no Bizarre run starts from it); a Classic run starts without rematches (new_run_in). */
static void on_settings_start(const rset_values* v, void* arg) {
  (void)arg;
  A.settings = *v;
  const gc_system* sys=sysd_get();
  if(A.settings.mode==RSET_MODE_BIZARRE&&!gc_system_bizarre_unlocked(sys))A.settings.mode=GAME_MODES_CLASSIC;
  if((A.settings.mode==GAME_MODES_ENDLESS||A.settings.mode==GAME_MODES_CHALLENGE)&&(!sys||!sys->unlocks.endless_mode))A.settings.mode=GAME_MODES_CLASSIC;
  if(A.settings.mode==GAME_MODES_SPLICED_ENDLESS&&(!sys||!sys->unlocks.spliced_endless_mode))
    A.settings.mode=sys&&sys->unlocks.endless_mode?GAME_MODES_ENDLESS:GAME_MODES_CLASSIC;
  A.challenges_chosen = A.mods_chosen = false;
  A.bizarre = A.settings.mode == RSET_MODE_BIZARRE;
  A.fusion = A.settings.mode == RSET_MODE_FUSION;
  if (A.bizarre || A.fusion) A.settings.mode = GAME_MODES_CLASSIC;   /* the run underneath is a Classic one */
  A.custom = A.settings.mode == GAME_MODES_CLASSIC;
  show_slots(SLOTS_NEW, 0);
  char why[CR_WHY_LEN];
  if (A.bizarre && !cr_usable(why)) tell_custom_unusable(why);
}

static void on_football_exit(void *arg) { (void)arg;show_title(); }
static bool football_profile_save(void *arg) { (void)arg;return sysd_save(); }
static void show_football(void) {
  football_screen_args cfg={.profile=sysd_get(),.persistence=true,
    .entropy=A.first.entropy ^ (++A.runs_started*0x9e3779b1u) ^ ui_frame(),
    .on_exit=on_football_exit,.save_profile=football_profile_save,
    .profile_notice=sysd_state(NULL)==SYSD_UNREADABLE ?
      "The profile cannot be read. Default starters are used and profile changes will not be saved." : NULL};
  if (!football_screen_open(&cfg)) {
    static const char *const failed[]={"Football could not start. Check memory and starter unlocks."};
    ui_push_options(failed,1,true,NULL,NULL);
  }
}

static void on_title(title_choice c, void* arg) {
  (void)arg;
  switch (c) {
    case TITLE_CONTINUE: {
      const int last = rsv_last_slot();
      if (last >= 0) load_slot(last, false);
      break;
    }
    case TITLE_NEW_GAME: {
      A.settings = rset_load(); /* as the screen last left them (B keeps a changed speed too) */
      A.settings.speed = rset_speed_from_scale(ui_game_speed()); /* the speed in force: Y on a battle's screen changes it without the card */
      const gc_system* sys=sysd_get();
      const rset_args a = {.values=A.settings,.bizarre_unlocked=gc_system_bizarre_unlocked(sys),.endless_unlocked=sys&&sys->unlocks.endless_mode,
        .spliced_endless_unlocked=sys&&sys->unlocks.spliced_endless_mode,.on_start=on_settings_start};
      rset_open(&a);
      break;
    }
    case TITLE_LOAD_GAME:
      A.custom = A.bizarre = A.fusion = false;
      show_slots(SLOTS_LOAD, 0);
      break;
    case TITLE_HISTORY:
      show_history();
      break;
    case TITLE_HALL_OF_FAME:
      show_hall_of_fame();
      break;
    case TITLE_RADAR:
      show_radar();
      break;
    case TITLE_CAPSULE:
      show_gacha();
      break;
    case TITLE_FOOTBALL:
      show_football();
      break;
    case TITLE_ACHIEVEMENTS:
      show_achievements();
      break;
    case TITLE_STATS:
      show_gamestats();
      break;
    case TITLE_EGGLIST:
      show_egglist();
      break;
    case TITLE_POKEDEX:
      show_pokedex();
      break;
    case TITLE_SETTINGS:
      show_settings();
      break;
  }
}

/* ------------------------------------------------------------------ the Run History */

static void on_history_exit(void* arg) {
  (void)arg;
  show_title();
}

static void show_history(void) {
  const hist_args h = {rhist_load(), on_history_exit, NULL};
  history_screen_open(&h);
}

/* ------------------------------------------------------------------ the Hall of Fame */

static void on_hall_exit(void* arg) {
  (void)arg;
  show_title();
}

static void show_hall_of_fame(void) {
  const hof_args h = {hof_load(), on_hall_exit, NULL};
  halloffame_screen_open(&h);
}

/* ------------------------------------------------------------------ the Achievements */

static void on_achv_exit(void* arg) {
  (void)arg;
  show_title();
}

static void show_achievements(void) {
  /* the collection ones follow the Pokedex, which changes outside a run too (hatching): what is met now is given before the list shows */
  gc_achv_new fresh;
  if (gc_achv_evaluate(sysd_get(), "title", 0, &fresh) > 0) {
    sysd_save();
    /* each one is told with the bar, which stays over the list as it stays over every screen */
    for (int i = 0; i < fresh.n; i++) atoast_push_achv(fresh.id[i]);
  }
  const achv_args a = {sysd_get(), on_achv_exit, NULL};
  achv_screen_open(&a);
}

/* ------------------------------------------------------------------ the Game Stats */

static void on_gamestats_exit(void* arg) {
  (void)arg;
  show_title();
}

static void show_gamestats(void) {
  const gamestats_args a = {sysd_get(), sysd_play_seconds, on_gamestats_exit, NULL};
  gamestats_screen_open(&a);
}

/* ------------------------------------------------------------------ the Egg List */

static void on_egglist_exit(void* arg) {
  (void)arg;
  show_title();
}

/* how far local time is ahead of UTC at that moment: the same wall-clock fields read as local and as UTC, both through mktime (isdst off) */
static int egglist_tz_offset(uint64_t timestamp_ms) {
  const time_t t = (time_t)(timestamp_ms / 1000u);
  struct tm local, utc;
  if (!localtime_r(&t, &local) || !gmtime_r(&t, &utc)) return 0;
  local.tm_isdst = 0;
  utc.tm_isdst = 0;
  return (int)(mktime(&local) - mktime(&utc));
}

static void show_egglist(void) {
  const gc_system* sys = sysd_get();
  const egglist_args a = {sys->eggs, sys->n_eggs, egglist_tz_offset, on_egglist_exit, NULL};
  egglist_screen_open(&a);
}

/* ------------------------------------------------------------------ the Pokedex */

static void on_pokedex_exit(void* arg) {
  (void)arg;
  show_title();
}

static bool save_from_pokedex(void* arg) {
  (void)arg;
  return sysd_save();
}

static void show_pokedex(void) {
  const pokedex_args a = {sysd_get(), ss_has_pokerus, on_pokedex_exit, NULL, sysd_get(), save_from_pokedex};
  pokedex_screen_open(&a);
}

/* ------------------------------------------------------------------ Settings */

/* It opens over the title (an overlay), so leaving it is the title again: nothing to do on exit. */
static void show_settings(void) {
  const settings_args a = {NULL, NULL};
  settings_screen_open(&a);
}

/* ------------------------------------------------------------------ the Nemesis Radar */

static void on_radar_exit(void* arg) {
  (void)arg;
  show_title();
}

/* A read-only look at the custom file's roster. The app has no stored schedule yet (the live adapter keeps it), so none is passed. The
 * screen copies what it is given; nothing here writes, and an unusable file is shown with its reason and left as it is. */
static void show_radar(void) {
  char why[CS_WHY_LEN];
  why[0] = 0;
  const bool usable = cs_get_state(why) != CS_UNREADABLE;
  radar_args r;
  memset(&r, 0, sizeof r);
  r.meta = usable ? cs_meta() : NULL;
  r.why = why;
  r.on_exit = on_radar_exit;
  if (!radar_open(&r)) {
    /* a roster that does not validate cannot come out of cs_meta (the decoder checks it); say so rather than showing nothing */
    snprintf(why, sizeof why, "The remembered enemies could not be shown.");
    r.meta = NULL;
    radar_open(&r);
  }
}

/* ------------------------------------------------------------------ the capsule machine (task C09) */

static void on_gacha_exit(void* arg) {
  (void)arg;
  show_title();
}

/* The voucher-to-egg machines. Every purchase goes through profile_tx (one committed transaction, one immutable result); this screen
 * first finishes whatever a restart left unfinished or unshown (gacha_screen.h). */
static void show_gacha(void) {
  const gachas_args g = {on_gacha_exit, NULL, i18n_species_name};
  gacha_screen_open(&g);
}

/* ------------------------------------------------------------------ the capsule preview (debug) */

static cap_fixture g_capsule_fixture; /* the screen copies it when it opens */

static void on_capsule_exit(caps_exit how, void* arg) {
  (void)how;
  (void)arg;
  show_title();
}

static void show_capsule_preview(int n) {
  caps_args c;
  memset(&c, 0, sizeof c);
  if (!capsule_debug_fixture(n, &g_capsule_fixture)) {
    show_title();
    return;
  }
  c.fixture = &g_capsule_fixture;
  c.on_exit = on_capsule_exit;
  if (!capsule_screen_open(&c)) show_title();
}

void app_debug_capsule(int n) { g_capsule_preview = n >= 1 && n <= CAP_MAX ? n : 0; }

static void show_title(void) {
  A.custom = A.bizarre = A.fusion = false;
  look();
  int last = rsv_last_slot();
  /* Continue needs a file in the slot it would load; a slot that is gone (cleared, deleted by hand) is forgotten. An
   * unreadable file still counts: Continue then says why it can't load it. */
  if (last >= 0 && A.info[last].status == RSV_EMPTY) last = -1;
  title_args t;
  memset(&t, 0, sizeof t);
  t.can_continue = last >= 0;
  t.biome = last >= 0 && A.info[last].status == RSV_OK ? A.info[last].biome : -1;
  /* a card from before the file was kept: what Continue would load says it */
  const int fusion = rsv_title_fusion();
  t.fusion = fusion >= 0 ? fusion : last >= 0 && A.info[last].status == RSV_OK && A.info[last].fusion;
  t.on_choose = on_title;
  title_screen_open(&t);
}

void app_start(const rs_config* first_run) {
  memset(&A, 0, sizeof A);
  A.first = *first_run;
  A.settings = rset_load();
  ui_set_game_speed(rset_time_scale(A.settings.speed));
  cs_set_nonce(A.first.entropy); /* only used by a new custom file; an existing one keeps its own */
  co_set_uid_source(cs_begin_run);
  ptx_boot(); /* finishes a purchase or reward a crash left half applied, and stops the profile being saved over it (profile_tx.h) */
  cr_settle_owed(); /* the voucher of a rematch won just before a crash that never got to claim it (custom_run.h) */
  if (g_capsule_preview > 0)
    show_capsule_preview(g_capsule_preview);
  else
    show_title();
}

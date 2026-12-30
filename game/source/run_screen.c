/* The app's run driver (see run_screen.h). */
#include "run_screen.h"
#include "run_exp.h"
#include "me_pacing.h"
#include "run_foe_items.h"
#include "egg_hatch_screen.h"
#include "egsummary_feed.h"
#include "egsummary_screen.h"
#include "game_settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "ball_menu.h"
#include "bgm.h"
#include "gm_enum_names.h"
#include "gc/achv.h"
#include "gc/data.h"
#include "trainer_art.h"
#include "pr_data.h"
#include "battle_anim.h"
#include "battle_events.h"
#include "battle_event_store.h"
#include "battle_view.h"
#include "dream_anim.h"
#include "combat_observer.h"
#include "custom_run.h"
#include "events_host.h"
#include "achv_hooks.h"
#include "achv_toast.h"
#include "candy_bar.h"
#include "tod_widget.h"
#include "daily_clears.h"
#include "field_panel.h"
#include "up_achv_text.h"
#include "me_flow.h"
#include "gm_item_ui.h"
#include "i18n.h"
#include "menus.h"
#include "fusion_design.h"
#include "fusion_design_screen.h"
#include "fused_name.h"
#include "fusion_ops.h"
#include "fusion_preview.h"
#include "fusion_scene.h"
#include "pc_screen.h"
#include "party_screen.h"
#include "pr_enums.h"
#include "reward_host.h"
#include "run_history.h"
#include "run_menu.h"
#include "run_saves.h"
#include "run_text.h"
#include "shop_ui.h"
#include "starter_data.h"
#include "ui.h"
#include "ui_widgets.h"

extern int gc_item_stack(const gc_run *run, const char *key);

#define EV_CAP 400      /* screen events one game-core event can make */
#define CHUNK 150       /* battle_view queues at most 160 at a time */
/* battle-core rolls the three shake checks (attempt_capture_phase) and keeps only whether the ball held: the number of shakes
 * before a ball breaks free is not in its events. A ball that breaks free wobbles once (a stand-in: it can be 0, 1 or 2). */
#define BREAK_FREE_SHAKES 1
#define TXT_CAP 12
#define TXT_LEN 512  /* the longest encounter talk (A Trainer's Test intro, the Strong Stuff line) is over 320 bytes */

static struct {
  gc_run run;
  rs_config cfg;
  rs_stats st;
  int scan_wave, scan_next, scan_target;
  bool scan_enabled;
  bool scan_safari;             /* the scan in progress is the Safari Zone's: the Pokemon is run.enemy[0], and the driver goes on to the four actions */
  int safari_scanned;           /* wave * 8 + remainingCount of the last Safari Pokemon the scanner was offered for (-1: none this run) */
  int scan_stats[12];
  uint64_t rng;                 /* the stand-in team's */
  /* the events of the current drain, handled one by one (lazily: the screen must have played the
   * earlier ones before a later one is converted) */
  gc_event q[GC_MAX_EVENTS];
  bool skip[GC_MAX_EVENTS];
  int nq, qi;
  bool swap_prompt;             /* the drain has "swap or release" for a caught Pokemon */
  char switch_question[TXT_LEN];   /* the last "Will you switch?" the events carried (empty: none) */
  bool question_last;           /* ... and it is the last text the screen wrote: the Yes / No opens under it */
  bool return_to_check;
  int check_cursor;
  bool pc_open;                 /* the PC has been on screen since the last move to a new biome: it opens again where it was */
  bool release_drop;            /* the next drain follows a release picked on the party screen, which said goodbye itself */
  int ball;                     /* PokeballType of the ball the player just threw (the turn's first events start with its throw), -1 none */
  bool learn_drop;              /* the next drain starts with the learn dialog's own messages */
  bool swap_replaced;           /* a caught Pokemon replaced the one on the field: the screen must show the new one */
  /* what the battle screen shows */
  bool present[4];              /* a Pokemon of each side is out */
  int shown_ally;
  int ball_target;
  int shown;                    /* party index of the player's Pokemon on screen, -1 none */
  bool fade_done;               /* a fade is already at black (a new run): the next wave doesn't fade again */
  bool scene_up;                /* the battle screen has been set up since the run (or the load) began: wave_black has run */
  bool next_encounter;          /* this wave is the next one of the same biome: no fade, the enemy side slides in over the old one */
  int wave_ev;                  /* the WAVE event being shown */
  uint32_t drain_no;            /* drain() calls of this run, for the combat observer (one number per drain, never reused) */
  /* the screen events being played */
  bv_event ev[EV_CAP];
  char txt[TXT_CAP][TXT_LEN];
  int n_ev, ev_pos, n_txt;
  int refused_in_row;
  /* saving (cfg.save): game-core allows it from GC_EV_SAVE_POINT until the battle's first turn runs */
  bool save_due;                /* a SAVE_POINT came and the run has not been written since */
  bool save_failed_now;         /* the write that just ran failed */
  bool save_failed_told;        /* the player was told the SD card refused a write (told again after one succeeds) */
  int step_timer;               /* a postponed screen_step (ui_after id), 0 = none */
  int me_stage;                 /* the mystery encounter on screen: 0 not started, 1 intro said, 2 the choice's text is being said, 3 the question is up */
  gc_choice me_choice;          /* the choice waiting for that text to finish */
  /* a loaded run (rs_resume): game-core's load makes the wave and the player's summon but not the trainer's intro or the
   * foe's send-out (they were shown when the battle began, before the save) */
  bool resume_wave;             /* the next WAVE event is the loaded battle's */
  bool resume_foe;              /* the foe may be on the field in the run and not on the screen yet */
  bool offer_look;              /* the Nemesis on offer is on the enemy side of the screen (the run's enemy is still the ordinary one) */
  cs_defeat defeat;             /* a custom run's attributed defeat (rs_custom_defeat) */
  bool have_defeat;
} G = {.shown = -1, .ball = -1};

/* The enemy's party as it was when the player last answered (submit): a batch of events can end its battle and carry the run on to the next
 * wave (no reward screen after a trainer at every tenth wave), and by the time the screen plays the batch the run holds the next wave's
 * enemy; a switch-in in the last turn is then found here (battle_events.c, be_view.earlier_enemy_party). */
static pr_pokemon g_earlier_enemy[6];
static int g_n_earlier_enemy;

static int displayed_slot(int field){return (field%2)*2+(field>=2);}
static int shown_battler(int party){if(G.shown==party&&G.present[0])return 0;if(G.shown_ally==party&&G.present[2])return 1;return -1;}
static const gc_mon* command_mon(void){int field=G.run.screen.slot==1?1:0;const pr_pokemon *p=G.run.bt.field[field];
  for(int i=0;i<G.run.n_party;i++)if(&G.run.party[i].b==p)return &G.run.party[i];return NULL;}
static void pump(void* arg);
static void screen_step(void);
static bool save_point(void);
static void refresh_item_bars(void);
static bool scan_safari_ivs(void);

/* ------------------------------------------------------------------ helpers */

/* Everything the driver remembers about the scene on screen and the answer in flight: a new run, or a loaded one, starts
 * from nothing. */
static void reset_driver(void) {
  if (G.step_timer) ui_timer_cancel(G.step_timer);
  G.step_timer = 0;
  memset(G.present,0,sizeof G.present);
  G.shown = G.shown_ally = -1;
  G.fade_done = false;
  G.scene_up = false;
  G.wave_ev = 0;
  G.drain_no = 0;
  g_n_earlier_enemy = 0;   /* (a run's own: not one of the run before) */
  G.nq = G.qi = 0;
  G.n_ev = G.ev_pos = G.n_txt = 0;
  G.swap_prompt = G.learn_drop = G.swap_replaced = G.release_drop = G.pc_open = false;
  G.switch_question[0] = 0;
  G.question_last = false;
  G.return_to_check = false;
  G.ball = -1;
  G.refused_in_row = 0;
  G.save_due = G.save_failed_told = false;
  G.me_stage = 0;
  G.scan_safari = false;
  G.safari_scanned = -1;
  G.resume_wave = G.resume_foe = G.offer_look = false;
}

static bool msg_is(const gc_event* e, const char* key) {
  return e->kind == GC_EV_MESSAGE && e->msg.key && !strcmp(e->msg.key, key);
}

static int pidx_of(const pr_pokemon* p) {
  if (!p) return -1;
  const gc_mon* m = (const gc_mon*)p; /* pr_pokemon b is gc_mon's first member */
  if (m < G.run.party || m >= G.run.party + G.run.n_party) return -1;
  return (int)(m - G.run.party);
}

/* party index -> the party screen's slot (upstream's party order) */
static int slot_of(int party_index) {
  for (int k = 0; k < G.run.n_party; k++)
    if (G.run.party_order[k] == party_index) return k;
  return -1;
}

/* A party member as it was before the experience this drain still has to show (the run is ahead of the screen) */
static gc_mon before_exp(int idx) {
  return rs_exp_before_pending(&G.run.party[idx],idx,G.q+G.qi,G.nq-G.qi);
}

static float exp_ratio_cb(const pr_pokemon* p) {
  int i = pidx_of(p);
  if (i < 0) return 0.0f;
  const gc_mon m = before_exp(i);
  return (float)gc_exp_level_fraction(&m);
}

static int level_of_cb(const pr_pokemon* p) {
  int i = pidx_of(p);
  return i < 0 ? p->level : before_exp(i).b.level;
}

static uint32_t rnd(uint32_t n) {
  G.rng ^= G.rng << 13;
  G.rng ^= G.rng >> 7;
  G.rng ^= G.rng << 17;
  return n ? (uint32_t)(G.rng % n) : 0;
}

/* "RARE_CANDY" -> "Rare Candy" (stand-in for the reward's own name) */
static const char* pretty_key(const char* key, char* out, int n) {
  int j = 0;
  bool up = true;
  for (int i = 0; key && key[i] && j < n - 1; i++) {
    char c = key[i];
    if (c == '_') {
      out[j++] = ' ';
      up = true;
    } else {
      out[j++] = up ? c : (char)(c >= 'A' && c <= 'Z' ? c + 32 : c);
      up = false;
    }
  }
  out[j] = 0;
  return out;
}

/* game-core's reason for a refusal: an i18n key ("partyUiHandler:noEnergy") or a plain sentence */
static const char* why_text(const char* why, char* out, int n) {
  if (!why) why = "";
  const pr_msg *message=gc_run_refusal_message(&G.run);
  if(message && !strcmp(message->key,why)){be_format_message(message,out,(size_t)n);return out;}
  if (strchr(why, ':') && !strchr(why, ' ')) {
    char name[BV_NAME_BYTES] = "";
    if (G.run.n_party > 0) snprintf(name, sizeof name, "%s", G.run.party[0].b.nickname[0] ? G.run.party[0].b.nickname : i18n_species_name(G.run.party[0].b.species));
    return i18n_t(out, n, why, "pokemonName", name, NULL);
  }
  snprintf(out, (size_t)n, "%s", why);
  return out;
}

/* A line with the trainer's name in it ("X would like to battle!"). game-core's name is i18next nesting text
 * ("$t(trainerClasses:aceTrainer) $t(...)"): i18n resolves it when it is the value of an argument; when it comes out
 * unresolved the line says "The trainer". */
static const char* trainer_line(const char* key, int which, const char* mon, char* out, int n) {
  const char* name = G.run.trainer_names[which];
  i18n_t(out, n, key, "trainerName", name ? name : "", "pokemonName", mon ? mon : "", NULL);
  if (!name || strstr(out, "$t(")) i18n_t(out, n, key, "trainerName", "The trainer", "pokemonName", mon ? mon : "", NULL);
  return out;
}

/* ------------------------------------------------------------------ building screen events */

/* LevelUpPhase's prevStats and the stats it shows, for the GC_EV_LEVEL_UP at q[i]. The run's party is already past the whole
 * batch of events, so both are worked out again on a copy: at the level before (the event's c) and at the new level, and as the
 * species before an evolution that comes later in the batch. Pure stat formula (pr_calculate_stats), nothing in the run moves. */
static bool level_up_stats(int i, int out[12]) {
  const gc_event* e = &G.q[i];
  if (e->c < 1 || e->c >= e->b) return false;
  static pr_pokemon p; /* a big struct: off the 3DS stack */
  p = G.run.party[e->a].b;
  for (int j = i + 1; j < G.nq; j++)
    if (G.q[j].kind == GC_EV_EVOLVED && G.q[j].a == e->a) {
      p.species = (uint16_t)G.q[j].b;
      break;
    }
  p.level = e->c;
  pr_calculate_stats(&G.run.bt, &p);
  for (int s = 0; s < 6; s++) out[s] = p.stats[s];
  p.level = e->b;
  pr_calculate_stats(&G.run.bt, &p);
  for (int s = 0; s < 6; s++) out[6 + s] = p.stats[s];
  return true;
}

static bv_event* ev_new(void) { return G.n_ev < EV_CAP ? &G.ev[G.n_ev++] : NULL; }
static char* txt_new(void) { return G.txt[G.n_txt < TXT_CAP ? G.n_txt++ : TXT_CAP - 1]; }

static void put_msg(const char* text, bool prompt) {
  bv_event* e = ev_new();
  if (!e) return;
  char* t = txt_new();
  snprintf(t, TXT_LEN, "%s", text);
  *e = (bv_event){.type = BEV_MESSAGE, .battler = -1, .text = t, .prompt = prompt};
}

/* GC_EV_DIALOGUE as a BEV_DIALOGUE: the trainer's line (kind 0 before the fight, 1 after it), its speaker and, for a class with a
 * portrait (the rivals), the character atlas. The text is in its own buffer: a talk is longer than a message. */
static bool put_dialogue(const gc_event* d) {
  static char text[BV_DIALOGUE_TEXT], name[96], atlas[64];
  if (!d->msg.key) return false;
  i18n_t(text, sizeof text, d->msg.key, NULL);
  if (!text[0] || !strcmp(text, d->msg.key)) be_format_message(&d->msg, text, sizeof text);   /* a line of lorenzo's own encounters (Jobin's tissue line): compiled in, not in the pack (i18n_t gives the key back) */
  if (!text[0]) return false;
  /* the speaker comes with the event: a win on a wave with no reward screen has gone on to the next wave by now, and the run no longer
   * holds this trainer's names */
  const int which = d->c == 0 ? GC_TNAME_TITLED : GC_TNAME_SPEAKER;
  const char* speaker = d->msg.n_args > 0 ? d->msg.args[0].s : G.run.trainer_names[which];
  name[0] = 0;
  if (speaker) i18n_resolve(name, sizeof name, speaker);
  atlas[0] = 0;
  const gc_trainer_config* c = gc_trainer_config_of((int)d->a);
  const char* key = c && c->has_char_sprite ? gm_trainer_sprite_key((int)d->a, (int)d->b, 0) : NULL;
  if (key && *key) snprintf(atlas, sizeof atlas, "images/character/%s", key);
  bv_event* e = ev_new();
  if (!e) return false;
  *e = (bv_event){.type = BEV_DIALOGUE, .battler = -1, .text = text, .name = name, .atlas = atlas[0] ? atlas : NULL};
  return true;
}

/* EncounterPhase.displayFinalBossDialogue: the boss's speech counts the cycles, 5643853 + classicSessionsPlayed (an ordinal after it in English).
 * The app does not count the Classic runs played; the Run History's entries stand in (and this run, which is not in it yet). */
static void put_final_boss_encounter(void) {
  static char text[BV_DIALOGUE_TEXT], name[96];
  char count[32], with_ord[64], ord[16];
  const long n = 5643853L + rhist_count() + 1;
  be_group_digits(n, count, sizeof count);
  ord[0] = 0;
  if (!strcmp(i18n_language(), "en")) i18n_t(ord, sizeof ord, be_ordinal_key(n), NULL);
  snprintf(with_ord, sizeof with_ord, "%s%s", count, ord);
  i18n_t(text, sizeof text, "battleSpecDialogue:encounter", "cycleCount", with_ord, "cycleCountNoOrdinal", count, NULL);
  if (!text[0]) return;
  snprintf(name, sizeof name, "%s", i18n_species_name(SPECIES_ID_ETERNATUS));
  bv_event* e = ev_new();
  if (e) *e = (bv_event){.type = BEV_DIALOGUE, .battler = -1, .text = text, .name = name};
}

/* Weird Dream's cutscene text, held back for the play event of the dream that follows it (empty = none) */
static char dream_text[TXT_LEN];

static bool put_gc_msg(const pr_msg* m) {
  if (!m->key) return false; /* text not ported in battle-core: nothing to show */
  char* t = txt_new();
  be_format_message(m,t,TXT_LEN);
  if (!t[0]) return false;
  bv_event* e = ev_new();
  if (!e) return false;
  /* an encounter's line waits for a press as upstream's does; so does any text with "$", upstream's page break, since only a waiting
   * message is split into its pages (another prints the "$") */
  *e = (bv_event){.type = BEV_MESSAGE, .battler = -1, .text = t, .prompt = me_line_waits(m->key) || strchr(t, '$') != NULL};
  return true;
}

/* BEV_MUSIC: the final boss's second phase (initFinalBossPhaseTwo's fadeOutBgm(2000), QuietFormChangePhase.end's playBgm) */
static void phase_two_music(int a) {
  if (a == 0) bgm_on_final_boss_stage_one_down();
  else bgm_on_final_boss_phase_two(&G.run);
}

static void play_chunk(void) {
  bv_set_music_hook(phase_two_music);
  int n = G.n_ev - G.ev_pos;
  if (n > CHUNK) n = CHUNK;
  const int pos = G.ev_pos;
  G.ev_pos += n;
  G.st.bev += (uint32_t)n;
  /* the text box holds the last text written: is it the "Will you switch?" the Yes / No is about to open under? */
  for (int k = pos; k < pos + n; k++) {
    const bv_event* w = &G.ev[k];
    if (w->text && (w->type == BEV_MESSAGE || w->type == BEV_SUMMON || w->type == BEV_INTRO_WILD || w->type == BEV_DIALOGUE))
      G.question_last = G.switch_question[0] && w->type == BEV_MESSAGE && !strcmp(w->text, G.switch_question);
  }
  bv_play(&G.ev[pos], n, pump, NULL);
}

/* Shows one message, then goes on with the driver */
static void say_waiting(const char* text, bool prompt) {
  G.n_ev = G.ev_pos = G.n_txt = 0;
  put_msg(text, prompt);
  play_chunk();
}
/* a line of the app's own, which goes away by itself; one with page breaks waits for a press at each page */
static void say(const char* text) { say_waiting(text, strchr(text, '$') != NULL); }
/* an encounter's talk (its intro, the chosen option's text): upstream shows it with a prompt, so it is read at the player's pace */
static void say_talk(const char* text) { say_waiting(text, true); }

/* ------------------------------------------------------------------ events */

/* PartyUiHandler.getReleaseMessage's ten farewells (game-core's copy of what the party screen shows when a member is released) */
static bool is_farewell(const gc_event* e) {
  static const char* const KEYS[] = {"goodbye", "byebye", "farewell", "soLong", "thisIsWhereWePart",
                                     "illMissYou", "illNeverForgetYou", "untilWeMeetAgain", "sayonara", "smellYaLater"};
  if (e->kind != GC_EV_MESSAGE || !e->msg.key || strncmp(e->msg.key, "partyUiHandler:", 15)) return false;
  for (size_t i = 0; i < sizeof KEYS / sizeof *KEYS; i++)
    if (!strcmp(e->msg.key + 15, KEYS[i])) return true;
  return false;
}

/* A new run's first wave can have text ahead of its WAVE event: game-core sets the biome's weather before it queues the wave and says so
 * ("It started to snow!", the Town's weather on the days of the Snowy Town event). With no battle scene up yet the starter select is still
 * the screen, bv_play has nothing to play on (the battle screen is not on the stack until the wave's black), and the run never starts: the
 * starter select stays on screen and takes no button. Until the scene is up the text is said right after the WAVE event instead, when the
 * scene is there. Only text ahead of the WAVE, and only when nothing else is: the rotation keeps every other event where it is. */
static void say_text_after_wave_scene(void) {
  static gc_event hold; /* one event of the swaps: off the 3DS stack */
  if (G.scene_up || G.nq < 2) return;
  int n = 0;
  while (n < G.nq && G.q[n].kind == GC_EV_MESSAGE) n++;
  if (n == 0 || n >= G.nq || G.q[n].kind != GC_EV_WAVE) return;
  /* [text.. WAVE] -> [WAVE text..]: reverse the text, then reverse the whole run of them */
  for (int i = 0, j = n - 1; i < j; i++, j--) {
    hold = G.q[i];
    G.q[i] = G.q[j];
    G.q[j] = hold;
  }
  for (int i = 0, j = n; i < j; i++, j--) {
    hold = G.q[i];
    G.q[i] = G.q[j];
    G.q[j] = hold;
  }
}

/* the eggs of one wave (see "eggs: EggLapsePhase" below) */
static struct {
  int first, n; /* the batch: G.q[first .. first + n) are consecutive hatches */
  int each_end; /* hatches before this index play one at a time: the player said No, or there was no memory for the summary */
} EH;

static void drain(void) {
  G.nq = G.qi = 0;
  G.swap_prompt = false;
  EH.each_end = 0;
  memset(G.skip, 0, sizeof G.skip);
  while (G.nq < GC_MAX_EVENTS && gc_run_next_event(&G.run, &G.q[G.nq])) G.nq++;
  /* The combat history takes the raw events here, once per drain, before anything is converted or played: the screen's timing,
   * its redraws and its skips cannot count a turn twice or leave one out. */
  co_observe(++G.drain_no, G.q, G.nq, gc_run_battle_event_data(&G.run), G.run.n_battle_events, G.run.battle_events_overflow, G.run.ev_overflow);
  say_text_after_wave_scene();
  const gc_screen* s = gc_run_screen(&G.run);

  /* the learn dialog (menus' learn_move_start) shows what game-core says around its screen: drop
   * game-core's copies, both before the screen and after the answer */
  if (G.learn_drop) {
    G.learn_drop = false;
    for (int i = 0; i < G.nq; i++) {
      const gc_event* e = &G.q[i];
      if (msg_is(e, "battle:learnMoveNotLearned") || msg_is(e, "battle:countdownPoof") ||
          msg_is(e, "battle:learnMoveForgetSuccess") || msg_is(e, "battle:learnMoveAnd") ||
          e->kind == GC_EV_MOVE_LEARNED || (i > 0 && G.skip[i - 1] && G.q[i - 1].kind == GC_EV_MOVE_LEARNED && msg_is(e, "battle:learnMove"))) {
        G.skip[i] = true;
        continue;
      }
      break;
    }
  }
  const bool release_drop = G.release_drop;
  G.release_drop = false;
  for (int i = 0; i < G.nq; i++) {
    const gc_event* e = &G.q[i];
    /* the app's marker for the full-party question: no text of its own (the locale has no such key) */
    if (msg_is(e, "menu:swapOrRelease")) {
      G.swap_prompt = true;
      G.skip[i] = true;
    }
    /* the party screen already said goodbye when the member was picked (menus' do_release): once is enough */
    if (release_drop && is_farewell(e)) {
      G.skip[i] = true;
      G.st.dup_dropped++;
    }
    if (s->kind == GC_SCREEN_LEARN_MOVE && (msg_is(e, "battle:learnMovePrompt") || msg_is(e, "battle:learnMoveLimitReached")))
      G.skip[i] = true;
    /* a battle's send-out text is in battle-core's events and again as a game-core message right after them */
    if (e->kind == GC_EV_BATTLE) {
      for (int j = i + 1; j < G.nq && G.q[j].kind == GC_EV_MESSAGE; j++) {
        const char* k = G.q[j].msg.key;
        if (!k || (strcmp(k, "battle:playerGo") && strcmp(k, "battle:trainerSendOut"))) continue;
        for (int b = 0; b < e->b; b++) {
          const pr_event* be = &gc_run_battle_event_data(&G.run)[e->a + b];
          if (be->type == PR_EV_TEXT && be->msg.key && !strcmp(be->msg.key, k)) {
            G.skip[j] = true;
            G.st.dup_dropped++;
            break;
          }
        }
      }
    }
  }
}

/* The turn's events are the battle as it stands only when the run stopped right after them */
static bool settled_after(int i) {
  const gc_screen* s = gc_run_screen(&G.run);
  if (s->kind != GC_SCREEN_COMMAND && s->kind != GC_SCREEN_SWITCH) return false;
  for (int j = i + 1; j < G.nq; j++) {
    int k = G.q[j].kind;
    if (k == GC_EV_BATTLE || k == GC_EV_WAVE || k == GC_EV_EXP || k == GC_EV_SUMMON || k == GC_EV_RECALL) return false;
  }
  return true;
}

/* be_mon asks which variant a fused Pokemon's other half is: the run keeps it beside the Pokemon (gc_mon), not in battle-core's */
static bool fusion_shine_of(uint32_t id, bool* shiny, int* variant) {
  for (int i = 0; i < G.run.n_party; i++)
    if (G.run.party[i].b.id == id) {
      *shiny = G.run.party[i].fusion_shiny;
      *variant = G.run.party[i].fusion_variant;
      return true;
    }
  for (int i = 0; i < G.run.n_enemy; i++)
    if (G.run.enemy[i].b.id == id) {
      *shiny = G.run.enemy[i].fusion_shiny;
      *variant = G.run.enemy[i].fusion_variant;
      return true;
    }
  return false;
}

static bv_mon make_mon(const gc_mon* m, bool player) {
  bv_mon out;
  be_mon(&G.run.bt, &m->b, &out);
  out.pokeball = m->pokeball;
  if (player) out.exp_ratio = (float)gc_exp_level_fraction(m);
  return out;
}

static void field_sprites(void) {
  static me_intro_sprite me_sp[ME_MAX_INTRO];
  bv_me_intro(me_sp, me_flow_field_sprites(&G.run, me_sp, ME_MAX_INTRO));
}

static void preload_moves(void) {
  for (int i = 0; i < G.run.n_party; i++)
    for (int k = 0; k < PR_N_MOVES(&G.run.party[i].b); k++) ba_preload_move(PR_MOVES(&G.run.party[i].b)[k]);
  for (int i = 0; i < G.run.n_enemy; i++)
    for (int k = 0; k < PR_N_MOVES(&G.run.enemy[i].b); k++) ba_preload_move(PR_MOVES(&G.run.enemy[i].b)[k]);
}

/* The Pokemon a custom rematch's intro shows on the enemy side: what accepting would build, so the player sees who is asking. It is only a
 * look: the wave's own enemy stays the run's until the answer. It takes the ordinary enemy's level, id and IVs (as game-core's build does) with
 * the record's species, form, gender, shininess and ability, and its stats worked out again for that species. False when nothing is on offer. */
static bool offer_look(bv_mon* out) {
  gc_custom_enemy spec;
  if (G.run.n_enemy < 1 || !cr_offer_enemy(&spec)) return false;
  static pr_pokemon p;   /* big: off the 3DS stack */
  p = G.run.enemy[0].b;
  p.species = spec.species;
  p.form = spec.form;
  p.gender = spec.gender;
  p.shiny = spec.shiny;
  p.variant = 0;
  p.fusion_species = 0;
  p.fusion_form = 0;
  p.base_ability = p.ability = spec.ability;
  pr_calculate_stats(&G.run.bt, &p);
  be_mon(&G.run.bt, &p, out);
  return out->species > 0;
}

/* At black: the new wave's scene, and the intro events (already in G.ev up to the call) */
static void wave_black(void* arg) {
  (void)arg;
  G.scene_up = true; /* bv_begin below puts the battle screen up (nothing between can play events) */
  const gc_event* w = &G.q[G.wave_ev];
  /* A trainer chosen inside a mystery encounter starts on the same wave. Its
   * TRAINER event owns a fresh scene; its fields are not wave/biome metadata. */
  const gc_event mid_wave={.kind=GC_EV_WAVE,.a=G.run.wave,.b=G.run.biome,.c=G.run.battle_type};
  if(w->kind==GC_EV_TRAINER)w=&mid_wave;
  const bool trainer = w->c == BATTLE_TYPE_TRAINER;
  const bool mystery = w->c == BATTLE_TYPE_MYSTERY_ENCOUNTER;
  /* A normal or loaded trainer wave already owns its TRAINER event. Only an
   * event without that wave owner starts the extra mystery battle scene. */
  if(trainer&&G.q[G.wave_ev].kind==GC_EV_WAVE)
    for(int j=G.wave_ev+1;j<G.nq&&j<=G.wave_ev+5;j++)
      if(G.q[j].kind==GC_EV_TRAINER){G.skip[j]=true;break;}

  /* a custom rematch is on offer: the ordinary enemy in the run is about to be replaced (or kept). The intro shows the Nemesis that is
   * asking, as a wild Pokemon is shown; after the answer it stays (accepted: it is the enemy) or goes back and the wave's own comes out
   * (settle_offer_look). Without a look to show nobody is on the enemy side until the answer. */
  const bool offer = G.cfg.custom && gc_run_screen(&G.run)->kind == GC_SCREEN_CUSTOM_OFFER;
  static bv_mon nemesis;
  const bool looking = offer && offer_look(&nemesis);
  G.offer_look = looking;
  const bool loaded = G.resume_wave;
  G.resume_wave = false;
  img_drop_prefix("images/pokemon/");
  img_drop_prefix("images/trainer/");
  if (!G.next_encounter) img_drop_prefix("images/arenas/"); /* the same biome's platforms are still on screen, sliding out */
  ba_drop_moves();
  bgm_on_wave(&G.run, (int)w->a, (int)w->b, (int)w->c); /* at black: the music starts here, never while something moves */
  ps_set_run(&G.run); /* the summary's ID No. and where each Pokemon was met */

  bv_setup s;
  memset(&s, 0, sizeof s);
  s.biome = w->b;
  s.trainer = trainer;
  if (trainer) for (int k=0;k<2;k++) {
    const char* key=gm_trainer_sprite_key(G.run.trainer_type,G.run.trainer_variant,k);
    if (key && *key) snprintf(s.trainer_keys[k],sizeof s.trainer_keys[k],"images/trainer/%s",key);
  }
  /* a JoJo trainer of a custom run (custom_run.h): his own sprite, a single one. Without the file in the SD pack the ordinary trainer's
   * sprite stays, so the fight still shows somebody. */
  const cc_jojo_char* jojo = trainer && G.cfg.custom ? cr_jojo_foe(&G.run) : NULL;
  if (jojo) {
    char key[64];
    snprintf(key, sizeof key, "images/trainer/custom/%s", jojo->id);
    if (img_has(key)) {
      snprintf(s.trainer_keys[0], sizeof s.trainer_keys[0], "%s", key);
      s.trainer_keys[1][0] = 0;   /* his art is the one sprite, a pair's too (Prosciutto & Pesci's double battle): no partner key */
    }
    snprintf(s.trainer_name, sizeof s.trainer_name, "%s", jojo->name);
    if (jojo->line2) snprintf(s.trainer_line2, sizeof s.trainer_line2, "%s", jojo->line2);
    /* Pucci's stand (PR_CUSTOM_PASSIVE_MADE_IN_HEAVEN): a battle reloaded after his first or second faint shows the stage he reached */
    int heaven_faints = 0;
    bool heaven = false;
    for (int k = 0; k < G.run.n_enemy; k++) {
      if (G.run.enemy[k].b.custom_passive == PR_CUSTOM_PASSIVE_MADE_IN_HEAVEN) heaven = true;
      if (G.run.enemy[k].b.hp <= 0) heaven_faints++;
    }
    if (heaven) s.heaven = heaven_faints >= PR_MADE_IN_HEAVEN_FAINTS ? 2 : heaven_faints;
  }
  /* D'Arby's rematch (game-core gc_darby.c): his own battle sprite, else his encounter sprite */
  if (trainer && gc_darby_rematch_battle(&G.run)) {
    const char* key = img_has("images/trainer/custom/darby_battle") ? "images/trainer/custom/darby_battle" : "images/trainer/custom/darby";
    if (img_has(key)) snprintf(s.trainer_keys[0], sizeof s.trainer_keys[0], "%s", key);
    s.trainer_keys[1][0] = 0;
    snprintf(s.trainer_name, sizeof s.trainer_name, "%s", "D'Arby");
  }
  /* Jobin's team (the fight after he catches the player cheating, gc_jobin.c): his battle sprite, else his encounter sprite, alone, named Jobin */
  if (trainer && gc_jobin_punish_battle(&G.run)) {
    const char* key = img_has("images/trainer/custom/jobin_battle") ? "images/trainer/custom/jobin_battle" : "images/trainer/custom/jobin";
    if (img_has(key)) snprintf(s.trainer_keys[0], sizeof s.trainer_keys[0], "%s", key);
    s.trainer_keys[1][0] = 0;
    snprintf(s.trainer_name, sizeof s.trainer_name, "%s", "Jobin");
  }
  /* When only the old right ally survives, the next encounter promotes it to
   * the lead. Carry its already-visible sprite into slot 0 rather than duplicating
   * it or waiting for a SummonPhase that native correctly does not run. */
  int primary=pidx_of(G.run.bt.field[0]);
  if(G.present[2]&&G.shown_ally>=0&&G.shown_ally==primary&&(!G.present[0]||G.shown!=primary)){
    s.player=*bv_mon_of(1);s.player_present=true;s.next_encounter=G.next_encounter;
    G.shown=G.shown_ally;G.present[0]=true;G.present[2]=false;G.shown_ally=-1;
  }else if (G.present[0] && G.shown >= 0) {
    s.player = *bv_mon_of(BV_PLAYER);
    s.player_present = true;
    s.next_encounter = G.next_encounter;
  } else if (G.run.n_party > 0) {
    s.player = make_mon(&G.run.party[G.run.party_order[0]], true);
  }
  if (!trainer && !mystery && !offer && G.run.n_enemy > 0 && (!loaded||(G.run.bt.field[2]&&G.run.bt.field[2]->on_field&&G.run.bt.field[2]->hp>0))) s.enemy = make_mon(&G.run.enemy[0], false);
  else if (looking) s.enemy = nemesis;
  s.doubles=G.run.double_battle;
  if(G.run.double_battle&&G.present[2]&&G.shown_ally>=0){s.player_ally=*bv_mon_of(1);s.player_ally_present=true;}
  /* a double with only one Pokemon of the player's that can fight: no partner to stand beside, so it stands in the centre with the single
   * battle's box (the same count battle-core's start uses: no ToggleDoublePositionPhase(true) and no second summon below two) */
  if(G.run.double_battle){
    int able=0;
    for(int i=0;i<G.run.n_party;i++)if(G.run.party[i].b.hp>0)able++;
    s.player_centred=able<2;
  }
  if(!trainer&&!mystery&&!offer&&G.run.double_battle&&G.run.n_enemy>1&&(!loaded||(G.run.bt.field[3]&&G.run.bt.field[3]->on_field&&G.run.bt.field[3]->hp>0)))s.enemy_ally=make_mon(&G.run.enemy[1],false);
  bv_begin(&s);
  fp_new_battle();   /* the Field view forgets which moves the last foes were seen to use */
  tod_set(pr_run_get_time_of_day((int)w->b,(int)w->a,G.run.wave_cycle_offset));   /* EncounterPhase: the time of day of the wave that begins, for the Field view's widget */
  if (mystery && G.run.battle_type == BATTLE_TYPE_MYSTERY_ENCOUNTER && !G.run.me_battle) field_sprites();   /* the encounter's own sprites on the platform */
  /* after the Pokemon's sprites, which need texture memory in big pieces: the preload is only a guess at what will play */
  preload_moves();
  refresh_item_bars();
  G.present[0] = s.player_present;
  G.present[1] = !trainer && !mystery && (!offer || looking) && s.enemy.species > 0;
  G.present[2]=s.player_ally_present;G.present[3]=s.enemy_ally.species>0;
  if(!G.present[2])G.shown_ally=-1;
  if (!G.present[0]) G.shown = -1;

  /* the intro: arenas slide in, then the encounter's message */
  G.n_ev = G.ev_pos = G.n_txt = 0;
  bv_event* e = ev_new();
  char* t = txt_new();
  t[0] = 0;
  const gc_event* dialogue = NULL;
  bool boss = false;
  if (offer) {
    snprintf(t, TXT_LEN, "The %s that beat you wants a rematch!", i18n_species_name(cr_offer_species()));
  } else if (trainer || mystery) {
    /* the trainer's own line comes before the encounter text: the intro slides in with no message, the talk plays, and then
     * "X would like to battle!" */
    for (int j = G.wave_ev + 1; trainer && !dialogue && j < G.nq && j <= G.wave_ev + 5; j++) {
      if (G.q[j].kind == GC_EV_DIALOGUE && G.q[j].c == 0 && !G.skip[j]) {
        if (!jojo) dialogue = &G.q[j];   /* a JoJo trainer speaks his own line below, not his class's */
        G.skip[j] = true;
      }
    }
    /* the first game-core message after the wave is the encounter text ("X would like to battle!") */
    for (int j = G.wave_ev + 1; j < G.nq && j <= G.wave_ev + 5; j++) {
      if (G.q[j].kind == GC_EV_MESSAGE && !G.skip[j]) {
        if (G.q[j].msg.key) be_format_message(&G.q[j].msg,t,TXT_LEN);
        G.skip[j] = true;
        break;
      }
    }
    /* a loaded battle has no encounter message in the run's events: it is made here */
    if (trainer && loaded && !t[0]) trainer_line("battle:trainerAppeared", GC_TNAME_TITLED, NULL, t, TXT_LEN);
    if (mystery && !t[0]) snprintf(t, TXT_LEN, "A strange encounter!");
    if (jojo) snprintf(t, TXT_LEN, "A Bizarre Foe appears!");   /* lorenzo's intro for the JoJo trainers, also when the battle was loaded */
  } else {
    for (int j = G.wave_ev + 1; j < G.nq && j <= G.wave_ev + 5; j++)
      if (G.q[j].kind == GC_EV_MESSAGE && (msg_is(&G.q[j], "battle:singleWildAppeared")||msg_is(&G.q[j],"battle:multiWildAppeared"))) {
        G.skip[j] = true; /* the intro shows it */
        break;
      }
    /* the Classic final boss: "Foe Eternatus appeared!" and its speech (EncounterPhase.displayFinalBossDialogue), not the wild line */
    boss = G.run.n_enemy > 0 && pr_run_is_battle_classic_final_boss(&G.run.run, G.run.wave);
    if (boss) {
      char foe[96];
      i18n_t(foe, sizeof foe, "battle:foePokemonWithAffix", "pokemonName", i18n_species_name(G.run.enemy[0].b.species), NULL);
      i18n_t(t, TXT_LEN, "battle:bossAppeared", "bossName", foe, NULL);
    }
  }
  if (dialogue && put_dialogue(dialogue)) {
    /* INTRO b=1: the slide only; the message follows the talk */
    *e = (bv_event){.type = BEV_INTRO_WILD, .battler = BV_ENEMY, .a = 1, .b = 1};
    if (t[0]) {
      bv_event* m = ev_new();
      if (m) *m = (bv_event){.type = BEV_MESSAGE, .battler = -1, .text = t};
    }
  } else if (boss) {
    /* the platforms slide in with the boss still a silhouette and the message, then the speech, then the boss shows itself (b = 2, b = 3) */
    *e = (bv_event){.type = BEV_INTRO_WILD, .battler = BV_ENEMY, .a = 0, .b = 2, .text = t};
    put_final_boss_encounter();
    bv_event* r = ev_new();
    if (r) *r = (bv_event){.type = BEV_INTRO_WILD, .battler = BV_ENEMY, .a = 0, .b = 3};
  } else {
    *e = (bv_event){.type = BEV_INTRO_WILD, .battler = BV_ENEMY, .a = trainer || mystery || (offer && !looking) ? 1 : 0, .b = looking ? 4 : 0, .text = t};
    if (jojo) { /* then his iconic line, in the name box (BEV_DIALOGUE, no portrait) */
      bv_event* d = ev_new();
      if (d) *d = (bv_event){.type = BEV_DIALOGUE, .battler = -1, .text = jojo->line, .name = jojo->name};
    }
  }
  play_chunk();
}

static void begin_wave(int i) {
  G.wave_ev = i;
  G.st.waves++;
  /* The next wave of the same biome with the lead on the field (upstream's NextEncounterPhase) doesn't fade: the enemy platform and
   * the new enemy slide in over the old ones and the player's side stays. A new biome, a new run and a loaded one still go through
   * black. */
  G.next_encounter = !G.fade_done && ui_depth() > 0 && G.present[0] && G.shown >= 0 && bv_biome() == (int)G.q[i].b;
  if (G.next_encounter || G.fade_done || ui_depth() == 0) {
    G.fade_done = false;
    wave_black(NULL);
  } else {
    const gc_event* w = &G.q[i];
    bgm_on_wave_coming(&G.run, (int)w->a, (int)w->b, (int)w->c); /* the old music goes down with the screen */
    ui_fade(250, 100, 250, wave_black, NULL);
  }
}

/* The Pokemon on the field, synced into the screen's copy: moves and PP (the fight menu reads them there),
 * name and level */
static void sync_primary_shown(void) {
  const gc_mon* me = gc_field_mon(&G.run, 0);
  bv_mon* shown = bv_mon_of(BV_PLAYER);
  if (!me || !G.present[0]) return;
  const int idx = (int)(me - G.run.party);
  if (idx != G.shown) {
    G.st.shown_mismatch++;
    return;
  }
  bv_mon m;
  be_mon(&G.run.bt, &me->b, &m);
  shown->level = m.level;
  shown->max_hp = m.max_hp;
  shown->n_moves = m.n_moves;
  for (int i = 0; i < 4; i++) {
    shown->moves[i] = m.moves[i];
    shown->pp_left[i] = m.pp_left[i];
    shown->pp_max[i] = m.pp_max[i];
    shown->move_power[i]=m.move_power[i];
  }
  snprintf(shown->name, sizeof shown->name, "%s", m.name);
  shown->n_types = m.n_types;
  for (int i = 0; i < 3; i++) shown->types[i] = m.types[i];
}

static void sync_shown(void){
  sync_primary_shown();
  for(int k=0;k<4;k++)if(G.run.bt.field[k]&&G.present[displayed_slot(k)])
    memcpy(bv_mon_of(k)->stat_stages,G.run.bt.field[k]->stat_stages,sizeof bv_mon_of(k)->stat_stages);
  const gc_mon *m=NULL;for(int i=0;i<G.run.n_party;i++)if(&G.run.party[i].b==G.run.bt.field[1])m=&G.run.party[i];
  if(m&&G.present[2]){bv_mon live=make_mon(m,true),*shown=bv_mon_of(1);shown->level=live.level;shown->n_moves=live.n_moves;
    memcpy(shown->moves,live.moves,sizeof shown->moves);memcpy(shown->pp_left,live.pp_left,sizeof shown->pp_left);memcpy(shown->pp_max,live.pp_max,sizeof shown->pp_max);memcpy(shown->move_power,live.move_power,sizeof shown->move_power);
    memcpy(shown->stat_stages,live.stat_stages,sizeof shown->stat_stages);shown->n_types=live.n_types;memcpy(shown->types,live.types,sizeof shown->types);}
}

/* An encounter's fight that is a double (Fiery Fallout) starts in the encounter's single scene: two columns before its summons (its foes' first,
 * so this is asked at every summon and battle event: once the scene is a double nothing more happens) */
static void me_fight_double(void) {
  if (!G.run.me_battle || !G.run.double_battle || bv_doubles()) return;
  int able = 0;
  for (int k = 0; k < G.run.n_party; k++)
    if (G.run.party[k].b.hp > 0) able++;
  bv_make_double(able < 2);
}

/* Converts and starts the events of one game-core event. True when something is playing (the driver
 * goes on when it ends), false to go straight on to the next event. */
/* ---- eggs: EggLapsePhase (src/phases/egg-lapse-phase.ts) ---- */

/* Two or more eggs hatching on one wave: with Egg Skip Ask the player is asked ("Oh?", "N Eggs are ready to hatch.\nSkip to Egg summary?"), with Always the
 * summary comes at once, and a Yes (or Always) shows every one of them in the Egg Summary instead of one hatch screen each. NEVER IS NOT UPSTREAM'S: the phase
 * has no case for Never (with two or more eggs it seems to end nothing; read, not run), so each hatch plays here, as with a single egg. */
static void eh_each(int i) {
  egg_hatch_open(&G.q[i], pump, NULL);
}

/* B on the summary: it fades out, and the driver goes on once it is gone. The summary has UI_FADE, so a plain ui_pop returns before it has left: pump ran
 * on (the reward screen was put on the stack at once) and the pop at black took the reward screen off, leaving the summary, which no longer answers, on top. */
static void eh_summary_left(void* arg) {
  (void)arg;
  ui_pop_then(pump, NULL);
}

static void eh_summary(int block_ms) {
  esm_hatch* h = malloc((size_t)EH.n * sizeof *h);   /* the screen copies them: not kept (about 150 bytes each, a hundred at most) */
  if (!h) {
    EH.each_end = EH.first + EH.n;
    eh_each(EH.first);
    return;
  }
  for (int k = 0; k < EH.n; k++) esf_hatch_of(&G.q[EH.first + k], G.run.sys, &h[k]);
  for (int k = 1; k < EH.n; k++) G.skip[EH.first + k] = true;   /* the driver goes on after the batch */
  /* The summary opens over the battle, whose move animation sheets are still in texture memory (up to 25 MB, preload_moves), and it needs a sheet of icons for
   * each generation among the hatches (9, and 9 more for shiny ones). When one of those cannot be loaded the image cache can free other icon sheets but never
   * these (the same gap as the blue Tentacruel, #447). Nothing plays between the hatches and the next wave's preload: give the room back. Not shown to have been
   * the cause of the missing icon lorenzo saw on 2026-12-30 (no console data). */
  ba_release_graphics();
  const egsummary_args a = {h, EH.n, block_ms, eh_summary_left, NULL, true};
  egsummary_screen_open(&a);
  free(h);
}

static void eh_answered(int yes, void* arg) {
  (void)arg;
  if (yes == 1) {
    eh_summary(1000);
    return;
  }
  EH.each_end = EH.first + EH.n;   /* No and B */
  eh_each(EH.first);
}

static void eh_asked(void* arg) {
  (void)arg;
  ui_push_confirm(eh_answered, NULL);
}

/* one message, then `done` (the driver goes on later, with pump: what is said here is not played again then) */
static void eh_say(const char* text, void (*done)(void*)) {
  G.n_ev = G.ev_pos = G.n_txt = 0;
  put_msg(text, false);
  G.ev_pos = G.n_ev;
  G.st.bev++;
  bv_play(&G.ev[0], 1, done, NULL);
}

static void eh_oh_said(void* arg) {
  (void)arg;
  if (gset_egg_skip() == GSET_EGG_ALWAYS) {
    eh_summary(2000);
    return;
  }
  char num[16], text[TXT_LEN];
  snprintf(num, sizeof num, "%d", EH.n);
  /* the pack holds the question only as plural forms (eggSkipPrompt_one / _other...), so without "count" no form is found and the key's tail is shown */
  i18n_t(text, sizeof text, "battle:eggSkipPrompt", "eggsToHatch", num, "count", num, NULL);
  eh_say(text, eh_asked);
}

static bool egg_hatch_event(int i) {
  int n = 0;
  while (i + n < G.nq && G.q[i + n].kind == GC_EV_EGG_HATCH && !G.skip[i + n]) n++;
  if (i < EH.each_end || n < 2 || !G.run.sys || gset_egg_skip() == GSET_EGG_NEVER) {
    eh_each(i);
    return true;
  }
  EH.first = i;
  EH.n = n;
  char text[TXT_LEN];
  i18n_t(text, sizeof text, "battle:eggHatching", NULL);
  eh_say(text, eh_oh_said);
  return true;
}

static bool handle_event(int i) {
  const gc_event* e = &G.q[i];
  if(e->kind<GC_EV_COUNT)G.st.events[e->kind]++;
  G.n_ev = G.ev_pos = G.n_txt = 0;
  switch (e->kind) {
    case GC_EV_EGG_HATCH:
      return egg_hatch_event(i);
    case GC_EV_MESSAGE:
      if (msg_is(e, "mysteryEncounters/weirdDream:option.1.cutscene") && i + 1 < G.nq && G.q[i + 1].kind == GC_EV_DREAM) {
        /* the text starts with the transformations and waits for a button while they go on (showEncounterText is not awaited until they end):
         * the dream's play event carries it */
        be_format_message(&e->msg, dream_text, sizeof dream_text);
        break;
      }
      if (msg_is(e, "battle:trainerDefeated")) bgm_on_trainer_defeated((int)e->a, e->b != 0); /* TrainerVictoryPhase.start: the beaten trainer's music */
      /* D'Arby's table: his first line deals the two face-down cards (he slides off), each reveal line turns its card over */
      if (msg_is(e, "mysteryEncounters/darby:line.1") || msg_is(e, "mysteryEncounters/darby:line.2")) {
        int idx, species, form;
        if (gc_darby_table(&G.run, &idx, &species, &form)) {
          bv_mon mine, his;
          memset(&his, 0, sizeof his);
          mine = idx >= 0 && idx < G.run.n_party ? make_mon(&G.run.party[idx], true) : his;
          his.species = species;
          his.form = form;
          bv_darby_deal(&mine, &his);
        }
      }
      if (msg_is(e, "mysteryEncounters/darby:reveal.player")) bv_darby_reveal(0);
      if (msg_is(e, "mysteryEncounters/darby:reveal.darby")) bv_darby_reveal(1);
      /* D'Arby on the platform after the callout (lorenzo 2026-11-17): his Stand beside him when the player loses (the souls are taken, or a false
       * call), collapsed when the player wins (a straight win, or a caught cheat) */
      {
        const bool lost = msg_is(e, "mysteryEncounters/darby:result.soulTaken") || msg_is(e, "mysteryEncounters/darby:result.falseCall");
        const bool won = msg_is(e, "mysteryEncounters/darby:result.win") || msg_is(e, "mysteryEncounters/darby:result.caught");
        if (lost || won) { bv_darby_clear(); me_flow_set_darby_pose(won ? 2 : 1); field_sprites(); }   /* the cards go, he slides back in */
      }
      if (put_gc_msg(&e->msg) && e->prompt) G.ev[G.n_ev - 1].prompt = true;
      break;

    case GC_EV_DIALOGUE:
      /* the encounter line is played by wave_black (it skips it); this is the victory one: showEnemyTrainer, then the talk */
      if (e->c == 1 && !(G.cfg.custom && cr_jojo_foe(&G.run))) {   /* a JoJo trainer has no class talk */
        *ev_new() = (bv_event){.type = BEV_TRAINER_SHOW, .battler = -1};
        put_dialogue(e);
      }
      break;

    case GC_EV_TRAINER:
      if(G.run.me_battle&&G.run.battle_type==BATTLE_TYPE_TRAINER) {
        G.st.mystery_trainers++;
        G.wave_ev=i;G.next_encounter=false;G.resume_wave=false;
        bgm_on_wave_coming(&G.run,G.run.wave,G.run.biome,BATTLE_TYPE_TRAINER);
        if(G.fade_done||ui_depth()==0){G.fade_done=false;wave_black(NULL);}
        else ui_fade(250,100,250,wave_black,NULL);
        return true;
      }
      break;

    case GC_EV_WAVE:
      me_flow_set_darby_pose(0);   /* a new wave: D'Arby sits at his table again (the pose is only for his result lines) */
      me_flow_set_jobin_pose(0);
      begin_wave(i);
      return true;

    case GC_EV_BATTLE: {
      me_fight_double();
      be_view v;
      memset(&v, 0, sizeof v);
      v.mon[0] = *bv_mon_of(BV_PLAYER);
      v.mon[1] = *bv_mon_of(BV_ENEMY);
      v.present[0] = G.present[0];
      v.present[1] = G.present[1];
      v.mon[2]=*bv_mon_of(1);v.mon[3]=*bv_mon_of(3);
      v.present[2]=G.present[2];v.present[3]=G.present[3];
      v.exp_ratio = exp_ratio_cb;
      v.level_of = level_of_cb;
      v.centred = bv_player_centred();
      const pr_pokemon* enemy_ptr[6];
      for (int k = 0; k < G.run.n_enemy && k < 6; k++) enemy_ptr[k] = &G.run.enemy[k].b;
      v.enemy_party = enemy_ptr;
      v.n_enemy_party = G.run.n_enemy < 6 ? G.run.n_enemy : 6;
      const pr_pokemon* earlier_ptr[6];
      for (int k = 0; k < g_n_earlier_enemy; k++) earlier_ptr[k] = &g_earlier_enemy[k];
      v.earlier_enemy_party = earlier_ptr;
      v.n_earlier_enemy_party = g_n_earlier_enemy;
      if (G.ball >= 0 && (G.present[1]||G.present[3])) {
        /* the ball is thrown first in the turn (commands other than FIGHT go first). Whether it holds is the run's: battle-core
         * shows "Gotcha!" only for a catch. How many shakes a ball that breaks free made is not in the events (see
         * BREAK_FREE_SHAKES) */
        bool caught = false;
        for (int k = 0; k < e->b; k++) {
          const pr_event* be = &gc_run_battle_event_data(&G.run)[e->a + k];
          if (be->type == PR_EV_TEXT && be->msg.key && !strcmp(be->msg.key, "battle:pokemonCaught")) caught = true;
        }
        bv_event* t = ev_new();
        *t = (bv_event){.type = BEV_CATCH, .battler = G.ball_target, .a = G.ball, .b = caught ? 3 : BREAK_FREE_SHAKES, .caught = caught};
        G.st.throws++;
        if (caught) G.st.catches++;
      }
      G.ball = -1;
      const pr_event* batch = &gc_run_battle_event_data(&G.run)[e->a];
      G.n_ev += be_convert_events(&G.run.bt, batch, e->b, settled_after(i), &v, G.ev + G.n_ev, EV_CAP - G.n_ev);
      /* CheckSwitchPhase's question: kept, so the Yes / No can be opened under it even when later text (the biome's weather) was written
       * after it (lorenzo, 2026-11-15: "it started to snow   Yes / No") */
      for (int k = 0; k < e->b; k++) {
        const pr_event* be = &batch[k];
        if (be->type == PR_EV_TEXT && be->msg.key && !strcmp(be->msg.key, "battle:switchQuestion")) {
          be_format_message(&be->msg, G.switch_question, sizeof G.switch_question);
          G.question_last = false;
        }
      }
      G.present[0] = v.present[0];
      G.present[1] = v.present[1];
      G.present[2]=v.present[2];G.present[3]=v.present[3];
      /* a trainer sends out its first Pokemon (battle-core's start of the battle): Battle.started, and the encounter music gives way to the
       * battle music. Here, before the events play: upstream's doSummon plays the music, then the send-out. */
      for (int k = 0; k < G.n_ev; k++)
        if (G.ev[k].type == BEV_SUMMON && G.ev[k].battler == BV_ENEMY) {
          bgm_on_foe_sent_out(&G.run);
          break;
        }
      if (v.sent[0]) G.shown = pidx_of(v.sent[0]);
      if(v.sent[2])G.shown_ally=pidx_of(v.sent[2]);
      G.st.not_found += v.not_found;
      break;
    }

    case GC_EV_SUMMON:
    case GC_EV_RECALL: {
      me_fight_double();
      const int side=e->a,field=side*2+(e->c==1?1:0),index=displayed_slot(field);
      int *shown=field==1?&G.shown_ally:&G.shown;
      const bool recall=e->kind==GC_EV_RECALL;
      if(recall){
        if(G.present[index]){*ev_new()=(bv_event){.type=BEV_WITHDRAW,.battler=field};G.present[index]=false;if(!side)*shown=-1;}
        break;
      }
      if(G.present[index]){
        if(side||*shown==e->b)break;
        *ev_new()=(bv_event){.type=BEV_WITHDRAW,.battler=field};G.present[index]=false;
      }
      static bv_mon sent;
      const gc_mon* m = side == 0 ? &G.run.party[e->b] : &G.run.enemy[e->b];
      sent = make_mon(m, side == 0);
      if(e->summon_snapshot){sent.hp=e->summon_hp;sent.max_hp=e->summon_max_hp;sent.status=e->summon_status;}
      /* the send-out text follows the summon in game-core's events */
      char* text = NULL;
      if (i + 1 < G.nq && (msg_is(&G.q[i + 1], "battle:playerGo") || msg_is(&G.q[i + 1], "battle:trainerSendOut"))) {
        text = txt_new();
        be_format_message(&G.q[i+1].msg,text,TXT_LEN);
        G.skip[i + 1] = true;
      }
      if (side == 1 && text) put_msg(text, false);
      *ev_new() = (bv_event){.type = BEV_SUMMON, .battler = field, .mon = &sent, .text = side ? NULL : text};
      G.present[index] = true;
      if (side == 0) *shown = e->b;
      break;
    }

    case GC_EV_HP: {
      int field=shown_battler(e->b);if(e->a!=0||field<0)break;
      bv_mon* sh = bv_mon_of(field);
      /* a Vitamin or a Mint changes the maximum HP and game-core only says the new HP: the bar's maximum follows the Pokemon */
      const int max_hp = G.run.party[e->b].b.stats[STAT_HP];
      if (max_hp > 0 && max_hp != sh->max_hp) {
        *ev_new() = (bv_event){.type = BEV_MAX_HP, .battler = field, .a = max_hp};
        sh->max_hp = max_hp;
      }
      /* the event's HP was worked out against the maximum of its moment: a Minior in its Core form (299) healed at a battle's end whose form is back
       * to Meteor (259) by the time the screen plays it, so the bar's maximum (the Pokemon's now) is its ceiling */
      const int hp_to = max_hp > 0 && e->c > max_hp ? max_hp : e->c;
      if (hp_to > sh->hp)
        *ev_new() = (bv_event){.type = BEV_HEAL, .battler = field, .a = hp_to};
      else if (hp_to < sh->hp)
        *ev_new() = (bv_event){.type = BEV_DAMAGE, .battler = field, .a = hp_to, .b = HIT_RESULT_INDIRECT};
      break;
    }

    case GC_EV_EXP: {
      int field=shown_battler(e->a);if(field<0)break;
      /* a level up follows: its event runs the bar to full and starts the next level */
      if (i + 1 < G.nq && G.q[i + 1].kind == GC_EV_LEVEL_UP && G.q[i + 1].a == e->a) break;
      *ev_new() = (bv_event){.type = BEV_EXP, .battler = field, .a = (int)(gc_exp_level_fraction(&G.run.party[e->a]) * 1000)};
      break;
    }

    case GC_EV_LEVEL_UP: {
      if (e->a < 0 || e->a >= G.run.n_party) break;
      int field=shown_battler(e->a);
      if(field>=0) {
        bool last = true;
        for (int j = i + 1; j < G.nq; j++)
          if (G.q[j].kind == GC_EV_LEVEL_UP && G.q[j].a == e->a) last = false;
        static bv_mon after;
        after = make_mon(&G.run.party[e->a], true);
        /* the HP of the level-up itself: the rest of the turn (a hit on the Pokemon, a Transform's snapshot) can have moved the run's HP by now */
        if (e->hp > 0) after.hp = e->hp < after.max_hp ? e->hp : after.max_hp;
        *ev_new() = (bv_event){.type = BEV_EXP, .battler = field, .a = last ? (int)(after.exp_ratio * 1000) : 0,
                               .b = e->b, .mon = &after};
      }
      /* LevelUpPhase: "X grew to Lv. N!" with the fanfare, then the stat window (prevStats against the new stats), for any
       * party member */
      if (i + 1 < G.nq && msg_is(&G.q[i + 1], "battle:levelUp")) {
        static int stats[12];
        char* t = txt_new();
        be_format_message(&G.q[i+1].msg,t,TXT_LEN);
        G.skip[i + 1] = true;
        const bool ok = level_up_stats(i, stats);
        *ev_new() = (bv_event){.type = BEV_LEVEL_UP, .battler = -1, .text = t, .stats = ok ? stats : NULL};
      }
      break;
    }

    case GC_EV_EVOLVED: {
      int field=shown_battler(e->a);
      if(field>=0) {
        const pr_pokemon* p = &G.run.party[e->a].b;
        static bv_mon m; /* the view copies it when the events are handed over */
        be_mon(&G.run.bt, p, &m);
        *ev_new() = (bv_event){.type = BEV_FORM_CHANGE, .battler = field, .a = p->species, .b = p->form, .mon = &m};
        bv_mon* sh = bv_mon_of(field);
        snprintf(sh->name, sizeof sh->name, "%s", m.name);
        sh->max_hp = m.max_hp;
        /* the new species' stats move the HP with the maximum */
        if (m.hp > sh->hp)
          *ev_new() = (bv_event){.type = BEV_HEAL, .battler = field, .a = m.hp};
        else if (m.hp < sh->hp)
          *ev_new() = (bv_event){.type = BEV_DAMAGE, .battler = field, .a = m.hp, .b = HIT_RESULT_INDIRECT};
      }
      break;
    }

    case GC_EV_DREAM: {
      /* Weird Dream: the pairs of one dream arrive together; the last one starts the show. The new Pokemon's data are read from the run's
       * party, which is already past the whole batch. The bv_mon storage outlives the event (bv_play copies it): a dream has at most six */
      static bv_mon dream_mons[DA_MAX];
      static int dream_n;
      if (e->a < 0 || e->a >= G.run.n_party) break;
      bv_mon* nm = &dream_mons[dream_n++ % DA_MAX];
      be_mon(&G.run.bt, &G.run.party[e->a].b, nm);
      *ev_new() = (bv_event){.type = BEV_DREAM_ADD, .battler = -1, .a = e->b, .b = e->c, .c = e->hp, .mon = nm};
      if (i + 1 >= G.nq || G.q[i + 1].kind != GC_EV_DREAM) {
        char* t = txt_new();
        snprintf(t, TXT_LEN, "%s", dream_text);
        dream_text[0] = 0;
        *ev_new() = (bv_event){.type = BEV_DREAM_PLAY, .battler = -1, .text = t[0] ? t : NULL, .prompt = true};
      }
      break;
    }

    case GC_EV_JOBIN: {
      /* Jobin's beetle duel (game-core gc_jobin.c): the drum with the two beetles and the meters; a = your Grip, b = his, c = the Suspicion */
      const int what = e->hp & 255, extra = e->hp >> 8;
      gc_jobin_view v;
      if (what == GC_JOBIN_HUD_START && gc_jobin_view_get(&G.run, &v)) {
        bv_mon mine, his;
        memset(&mine, 0, sizeof mine);
        memset(&his, 0, sizeof his);
        mine.species = v.you_species;
        mine.form = v.you_form;
        mine.shiny = v.you_shiny != 0;
        mine.variant = v.you_variant;
        his.species = v.jobin_species;
        snprintf(mine.name, sizeof mine.name, "%s", i18n_species_name(mine.species));
        snprintf(his.name, sizeof his.name, "%s", i18n_species_name(his.species));
        if (v.you_index >= 0 && v.you_index < G.run.n_party) mine = make_mon(&G.run.party[v.you_index], true);   /* an own beetle: its own name */
        bv_jobin_start(&mine, &his, e->a, e->b, e->c);
      } else if (what == GC_JOBIN_HUD_UPDATE) {
        bv_jobin_set(e->a, e->b, e->c);
      } else if (what == GC_JOBIN_HUD_MOVES) {
        /* the round's two moves, one after the other in the order game-core gives (by the move, lorenzo 2026-11-23), before the bars move: a = your
         * move's id, b = his (0: none), c = 1 when his plays first */
        const int ids[2] = {e->a, e->b};
        for (int j = 0; j < 2; j++) {
          const int k = e->c ? 1 - j : j;
          if (ids[k] <= 0) continue;
          ba_preload_move(ids[k]);   /* reads the SD card: the first time only (the animation is kept until the wave ends) */
          bv_event* ev = ev_new();
          if (ev) *ev = (bv_event){.type = BEV_MOVE_ANIM, .battler = k == 0 ? 0 : 2, .target = k == 0 ? 2 : 0, .a = ids[k], .b = BA_MOVE};
        }
      } else if (what == GC_JOBIN_HUD_FAINT) {
        /* the beetle whose Grip ran out faints as in a battle (lorenzo 2026-11-23): extra = 0 yours, 1 his */
        bv_event* ev = ev_new();
        if (ev) *ev = (bv_event){.type = BEV_JOBIN_FAINT, .a = extra == 1 ? 1 : 0};
      } else if (what == GC_JOBIN_HUD_TELEGRAPH) {
        /* the Speed King has no sprite (lorenzo 2026-11-23): the telegraph line says it */
      } else if (what == GC_JOBIN_HUD_END) {
        bv_jobin_set(e->a, e->b, e->c);
        bv_jobin_end();
        me_flow_set_jobin_pose(extra);   /* 1 victorious, 2 defeated, 0 caught (his ordinary sprite) */
        field_sprites();
      }
      break;
    }

    case GC_EV_MYSTERY: /* the encounter's own intro is said when its screen comes (mystery_screen) */
      me_flow_set_darby_pose(0);
      me_flow_set_jobin_pose(0);
      break;

    case GC_EV_SAVE_POINT:
      /* nothing to show; the run is written when the scene is up and the command is about to be asked (save_point) */
      G.save_due = G.cfg.save;
      break;

    default: /* TRAINER, BIOME, TURN, MONEY, MOVE_LEARNED: nothing to show (the messages say it) */
      break;
  }
  if (G.n_ev == 0) return false;
  play_chunk();
  return true;
}

/* ------------------------------------------------------------------ the driver */

static void pump(void* arg) {
  (void)arg;
  for (;;) {
    if (G.ev_pos < G.n_ev) {
      play_chunk();
      return;
    }
    if (G.qi < G.nq) {
      const int i = G.qi++;
      if (G.skip[i]) {
        continue;
      }
      if (handle_event(i)) return;
      continue;
    }
    screen_step();
    return;
  }
}

/* Gives game-core the player's answer and takes in the events it queued (the driver goes on with pump). A refusal is
 * told to the player, who then answers again. */
static void write_save(void);

static bool submit(const gc_choice* c) {
  const char* why = NULL;
  /* the first turn ends the save point: a save postponed until now is written before the answer goes in. Only the answer to a COMMAND
   * screen ends it: the questions before the first command ("Will you switch?" at a wild battle, and the party screen a Yes opens) are
   * answered with the save still due, and the command screen that follows writes it (save_point). Dropping it at those answers lost
   * the save of every wild battle once the SWITCH battle style was on (a run loaded 3-5 waves back, at the last trainer's battle). */
  if (G.save_due) {
    if (gc_run_can_save(&G.run)) {
      write_save();
      G.save_due = false;
    } else if (G.run.screen.kind == GC_SCREEN_COMMAND) {
      G.save_due = false;
    }
  }
  g_n_earlier_enemy = G.run.n_enemy < 6 ? G.run.n_enemy : 6;
  for (int k = 0; k < g_n_earlier_enemy; k++) g_earlier_enemy[k] = G.run.enemy[k].b;
  if (gc_run_choose(&G.run, c, &why)) {
    G.refused_in_row = 0;
    if (c->kind == GC_CH_BALL) ach_on_ball();
    drain();
    return true;
  }
  char buf[200];
  G.st.refused++;
  G.refused_in_row++;
  if (why && !strcmp(why, "modifierSelectUiHandler:notEnoughMoney")) ui_play_error();   /* upstream's own answer to a pick the player cannot pay */
  say(why_text(why, buf, sizeof buf)); /* the player answers again; a person is never locked out */
  return false;
}

static bool answer(const gc_choice* c) {
  if (!submit(c)) return false;
  pump(NULL);
  return true;
}

/* ---- commands ---- */

static char g_reason[4][160];
static void on_command(bv_command c, void* arg);

/* The screen shows the Pokemon the run has on the field. A caught Pokemon that replaces the one out leaves the screen
 * behind game-core's field: bring them together before the command is asked. True when events are playing. */
/* A loaded battle's foe: a trainer's or an encounter's Pokemon is on the field in the run and was never sent out on the
 * screen (a wild one is there from the intro). True when events are playing. */
static bool send_out_foe(void) {
  G.n_ev = G.ev_pos = G.n_txt = 0;
  static bv_mon sent[2];
  for(int field=2;field<4;field++){
    const pr_pokemon *p=G.run.bt.field[field];int index=displayed_slot(field);
    if(!p||!p->on_field||p->hp<=0||G.present[index])continue;
    be_mon(&G.run.bt,p,&sent[field-2]);
    if(G.run.battle_type==BATTLE_TYPE_TRAINER){char *t=txt_new();trainer_line("battle:trainerSendOut",field==3?GC_TNAME_PARTNER:GC_TNAME_TRAINER,sent[field-2].name,t,TXT_LEN);put_msg(t,false);bgm_on_foe_sent_out(&G.run);}
    *ev_new()=(bv_event){.type=BEV_SUMMON,.battler=field,.mon=&sent[field-2]};G.present[index]=true;
  }
  if(!G.n_ev)return false;play_chunk();return true;
}

/* Whether the look on screen is no longer the one this Pokemon has: a disguise taken, lost or changed with no battle event the
 * screen saw. `live` is the look it has now. The same species with another gender or form counts too: the last party member
 * a Zorua copies can change to another Hoppip (a catch, a fusion, the order) without the species ever differing. */
static bool illusion_look_stale(const pr_battle *bt, const pr_pokemon *p, const bv_mon *shown, bv_mon *live) {
  const bool disguised = p->illusion.active || shown->illusion;
  if (shown->species != pr_shown_form(bt, p)->species) {
    if (!(disguised || shown->species == pr_pokemon_form(p)->species || shown->species == pr_apparent_form(p, true)->species)) return false;
    be_mon(bt, p, live);
    return true;
  }
  if (!disguised) return false;
  be_mon(bt, p, live);
  return shown->form != live->form || shown->gender != live->gender;
}

/* the look of `live` on top of what `shown` has: only the look changes, HP and status catch up after */
static void restyle_look(bv_mon *look, const bv_mon *shown, const bv_mon *live) {
  *look = *shown;
  look->illusion = live->illusion; look->species = live->species; look->form = live->form;
  look->gender = live->gender; look->female = live->female; look->sprite_scale = live->sprite_scale;
  look->n_types = live->n_types;
  memcpy(look->types, live->types, sizeof look->types);
  memcpy(look->name, live->name, sizeof look->name);
}

/* Classic (Fusion): a fusion, an unfusion or a reversal can leave the same species in front with another half, shine or form.
 * A disguised Pokemon too: after an unfusion its disguise can be the very species the fusion showed (make_mon draws the disguise) */
static bool fused_look_stale(const gc_mon *m, const bv_mon *shown) {
  if (!G.run.fm.on) return false;
  const bv_mon live = make_mon(m, true);
  return live.species != shown->species || live.fusion_species != shown->fusion_species || live.fusion_form != shown->fusion_form || live.form != shown->form || live.gender != shown->gender
         || live.shiny != shown->shiny || live.variant != shown->variant;
}

/* the player's right-hand Pokemon in a double, on the field and able to fight */
static const gc_mon *field_ally(void) {
  const pr_pokemon *p = G.run.bt.field[1];
  for (int i = 0; p && i < G.run.n_party; i++)
    if (&G.run.party[i].b == p) return p->on_field && p->hp > 0 ? &G.run.party[i] : NULL;
  return NULL;
}

static bool resync_field(void) {
  const gc_mon *ally = field_ally();
  if (ally && G.present[2] && fused_look_stale(ally, bv_mon_of(1))) {
    static bv_mon again;
    again = make_mon(ally, true);
    G.n_ev = G.ev_pos = G.n_txt = 0;
    *ev_new() = (bv_event){.type = BEV_WITHDRAW, .battler = 1};
    *ev_new() = (bv_event){.type = BEV_SUMMON, .battler = 1, .mon = &again};
    play_chunk();
    return true;
  }
  /* Illusion can begin/end between waves without a move event, on either
   * secondary slot as well as on the lead. Preserve bars while replacing the look. */
  for(int field=1;field<4;field++){
    pr_pokemon *p=G.run.bt.field[field];bv_mon *shown=bv_mon_of(field);
    if(!p||!p->on_field||p->hp<=0||!G.present[displayed_slot(field)]||!(G.run.bt.deviations&PR_DEV_ILLUSION))continue;
    static bv_mon look;bv_mon live;
    if(illusion_look_stale(&G.run.bt,p,shown,&live)){
      restyle_look(&look,shown,&live);
      G.n_ev=G.ev_pos=G.n_txt=0;*ev_new()=(bv_event){.type=BEV_ILLUSION,.battler=field,.mon=&look};play_chunk();return true;
    }
  }
  const gc_mon* me = gc_field_mon(&G.run, 0);
  if (!me||me->b.hp<=0||!me->b.on_field) return false;
  if (G.resume_foe) {
    G.resume_foe = false;
    if (send_out_foe()) return true;
  }
  const int idx = (int)(me - G.run.party);
  if ((G.run.bt.deviations & PR_DEV_ILLUSION) && G.present[0] && G.shown == idx) {
    /* PR_DEV_ILLUSION: the same Pokemon showing its real look while it has a disguise, or the other way round (a
     * disguise taken or lost with no battle event the screen saw, such as at a battle's start): the look catches up */
    static bv_mon look;
    bv_mon live;
    if (illusion_look_stale(&G.run.bt, &me->b, bv_mon_of(BV_PLAYER), &live)) {
      restyle_look(&look, bv_mon_of(BV_PLAYER), &live);
      G.n_ev = G.ev_pos = G.n_txt = 0;
      *ev_new() = (bv_event){.type = BEV_ILLUSION, .battler = BV_PLAYER, .a = 0, .mon = &look};
      play_chunk();
      return true;
    }
  }
  const bool same = G.present[0] && G.shown == idx && bv_mon_of(BV_PLAYER)->species == pr_shown_form(&G.run.bt, &me->b)->species;
  const bool restyled = same && fused_look_stale(me, bv_mon_of(BV_PLAYER));
  if (same && !restyled) {
    /* the same Pokemon: its HP and status are what the run says (battle-core doesn't make an event for every change, e.g.
     * a Disguise that busts as the battle ends; the converter catches up only while the battle goes on) */
    G.n_ev = G.ev_pos = G.n_txt = 0;
    for (int side = 0; side < 2; side++) {
      const gc_mon* m = gc_field_mon(&G.run, side);
      const bv_mon* sh = bv_mon_of(side ? BV_ENEMY : BV_PLAYER);
      if (!m || !G.present[side] || sh->species != pr_shown_form(&G.run.bt, &m->b)->species) continue;
      const int battler = side ? BV_ENEMY : BV_PLAYER;
      if (m->b.stats[STAT_HP] > 0 && m->b.stats[STAT_HP] != sh->max_hp)
        *ev_new() = (bv_event){.type = BEV_MAX_HP, .battler = battler, .a = m->b.stats[STAT_HP]};
      if (m->b.hp > sh->hp)
        *ev_new() = (bv_event){.type = BEV_HEAL, .battler = battler, .a = m->b.hp};
      else if (m->b.hp < sh->hp)
        *ev_new() = (bv_event){.type = BEV_DAMAGE, .battler = battler, .a = m->b.hp, .b = HIT_RESULT_INDIRECT};
      if (m->b.status != sh->status) *ev_new() = (bv_event){.type = BEV_STATUS, .battler = battler, .a = m->b.status};
    }
    if (!G.n_ev) return false;
    G.st.hp_resynced++;
    play_chunk();
    return true;
  }
  if (G.swap_replaced)
    G.swap_replaced = false;
  else if (!restyled)
    G.st.shown_mismatch++;
  G.n_ev = G.ev_pos = G.n_txt = 0;
  if (G.present[0]) *ev_new() = (bv_event){.type = BEV_WITHDRAW, .battler = BV_PLAYER};
  static bv_mon sent;
  sent = make_mon(me, true);
  *ev_new() = (bv_event){.type = BEV_SUMMON, .battler = BV_PLAYER, .mon = &sent};
  G.present[0] = true;
  G.shown = idx;
  play_chunk();
  return true;
}

/* ---- the in-run menu: START on the command menu or the reward screen ---- */

/* Save and Quit, confirmed. Upstream saves the cached session and system data (what the battle's start wrote) and resets to the title;
 * this run was written at its save point (write_save), so nothing more is written: the run is dropped and the app takes over at black.
 * The system data the battle changed in memory but did not write goes with the battle (the app reads it again). */
static void quit_at_black(void* arg) {
  (void)arg;
  rh_close(); /* the reward screen may be open under the menu: the app's next screen replaces the battle, so nothing may stay above it */
  if (G.cfg.custom) cr_end();
  if (G.cfg.on_quit) G.cfg.on_quit(G.cfg.quit_arg);
}

static void on_menu_quit(void* arg) {
  (void)arg;
  if (G.step_timer) ui_timer_cancel(G.step_timer);
  G.step_timer = 0;
  G.save_due = false;
  G.st.quits++;
  ui_fade(250, 100, 250, quit_at_black, NULL);
}

static void open_run_menu(void* arg) {
  (void)arg;
  if (run_menu_is_open() || !G.cfg.on_quit) return;
  /* a run that is not written anywhere (no save slot) would be lost by quitting: the menu says so as it does for a failed write */
  const runmenu_args a = {.turn = G.run.bt.turn, .unsaved = !G.cfg.save || G.save_failed_told, .on_quit = on_menu_quit};
  run_menu_open(&a);
}

/* The enemy side's items for the bottom screen's bar (those of the Pokemon on the field, and the tokens: run_foe_items.h), in modifierSortFunc's
 * first key (the holder's id, tokens first), then by English name (the port has no class names for its second key) */
static int foe_items(bv_item* out, int cap) {
  static const gc_item* pick[BV_MAX_FOE_ITEMS];
  static const gm_item_ui* ui[BV_MAX_FOE_ITEMS];
  int n = 0;
  for (int i = 0; i < G.run.n_enemy_items && i < GC_MAX_ITEMS && n < cap && n < BV_MAX_FOE_ITEMS; i++) {
    const gc_item* it = &G.run.enemy_items[i];
    if (!it->key || it->stack <= 0 || !rs_foe_item_shown(&G.run, it)) continue;   /* a benched Pokemon's items are not on the bar */
    const gm_item_ui* u = gm_item_ui_find(it->key, it->arg);
    if (!u) u = gm_item_ui_find(it->key, -1);
    if (!u) continue; /* nothing to draw it with */
    int k = n++;
    pick[k] = it;
    ui[k] = u;
    while (k > 0 && (pick[k - 1]->pokemon_id > pick[k]->pokemon_id ||
                     (pick[k - 1]->pokemon_id == pick[k]->pokemon_id && strcmp(ui[k - 1]->name, ui[k]->name) > 0))) {
      const gc_item* t = pick[k - 1];
      pick[k - 1] = pick[k];
      pick[k] = t;
      const gm_item_ui* tu = ui[k - 1];
      ui[k - 1] = ui[k];
      ui[k] = tu;
      k--;
    }
  }
  for (int i = 0; i < n; i++) {
    out[i] = (bv_item){ui[i]->icon, (int)pick[i]->stack, ui[i]->name, ui[i]->dynamic ? NULL : ui[i]->desc};
    /* a double battle: the foe that holds it, as it looks on the field (a disguise shows its disguise's icon) */
    const pr_pokemon* holder = rs_foe_item_mark(&G.run, pick[i]);
    if (holder) {
      bv_mon look;
      be_mon(&G.run.bt, holder, &look);
      out[i].holder = (bv_holder){look.species, look.form, look.gender, look.variant, look.shiny,
                                  look.fusion_species, look.fusion_form, look.fusion_gender, look.fusion_variant, look.fusion_shiny};
    }
  }
  return n;
}

/* The player's own items that no Pokemon holds (Mega Bracelet, Dynamax Band, Tera Orb, Exp. Share, Amulet Coin...), by English name:
 * the second item bar */
static int key_items(bv_item* out, int cap) {
  int n = 0;
  for (int i = 0; i < G.run.n_items && i < GC_MAX_ITEMS && n < cap; i++) {
    const gc_item* it = &G.run.items[i];
    if (!it->key || it->stack <= 0 || it->pokemon_id || it->detached) continue;
    const gm_item_ui* u = gm_item_ui_find(it->key, it->arg);
    if (!u) u = gm_item_ui_find(it->key, -1);
    if (!u) continue;
    int k = n++;
    out[k] = (bv_item){u->icon, (int)it->stack, u->name, u->dynamic ? NULL : u->desc};
    while (k > 0 && strcmp(out[k - 1].name, out[k].name) > 0) {
      const bv_item t = out[k - 1];
      out[k - 1] = out[k];
      out[k] = t;
      k--;
    }
  }
  return n;
}

static void refresh_item_bars(void){
  static bv_item foes[BV_MAX_FOE_ITEMS],keys[BV_MAX_FOE_ITEMS];
  int nf=foe_items(foes,BV_MAX_FOE_ITEMS),nk=key_items(keys,BV_MAX_FOE_ITEMS);
  bv_set_item_bars(foes,nf,keys,nk,gc_party_luck(&G.run));
  /* the bottom screen's HUD row: wave, biome and money (upstream's top-right texts) */
  char biome[48],money[32];
  bv_set_hud((int)G.run.wave,rt_biome_name(G.run.biome,biome,sizeof biome),rt_money((double)G.run.money,money,sizeof money));
  /* the Field view's panel: the arena as it stands now (weather, terrain, tags; the events of a turn have not all played when this runs mid-turn: the panel
   * is a copy taken each time the screen settles, field_panel.h), and the foes on the field, named as the player sees them (a disguise shows its disguise's name) */
  char foe_name[2][BV_NAME_BYTES]={"",""};
  int foe_half[2][2]={{0,0},{0,0}};
  for(int i=0;i<2;i++){
    const pr_pokemon* p=G.run.bt.field[2+i];
    if(!p||!p->on_field||p->hp<=0)continue;
    bv_mon look;
    be_mon(&G.run.bt,p,&look);
    snprintf(foe_name[i],sizeof foe_name[i],"%s",look.name);
    foe_half[i][0]=look.species;foe_half[i][1]=look.illusion?p->illusion.fusion_species:look.fusion_species;
  }
  fp_snapshot(&G.run.bt,foe_name[0],foe_name[1]);
  for(int i=0;i<2;i++)fp_set_halves(i,foe_half[i][0],foe_half[i][1]);
}

static void ask(void) {
  const gc_screen* s = gc_run_screen(&G.run);
  G.ball = -1;
  sync_shown();
  bv_command_opts o;
  memset(&o, 0, sizeof o);
  o.command_slot=s->slot;
  o.can_undo=s->can_undo;
  o.party_luck = gc_party_luck(&G.run);
  o.can_ball = s->can_ball;
  o.can_switch = s->can_switch;
  o.can_run = s->can_run;
  o.struggle = s->struggle;
  o.can_tera = s->can_tera;
  o.tera_type = s->tera_type;
  o.on_menu = G.cfg.on_quit ? open_run_menu : NULL;
  static bv_item foe[BV_MAX_FOE_ITEMS];
  o.n_foe_items = foe_items(foe, BV_MAX_FOE_ITEMS);
  o.foe_items = foe;
  static bv_item keys[BV_MAX_FOE_ITEMS];
  o.n_key_items = key_items(keys, BV_MAX_FOE_ITEMS);
  o.key_items = keys;
  o.has_party_balls = true;
  for (int i = 0; i < 6; i++) {
    /* the tray lists the party in upstream's party order, which a switch in battle changes */
    const int idx = i < G.run.n_party && G.run.party_order[i] >= 0 && G.run.party_order[i] < G.run.n_party ? G.run.party_order[i] : i;
    o.party_balls[i] = i >= G.run.n_party ? BV_BALL_EMPTY : G.run.party[idx].b.hp > 0 ? BV_BALL_ALIVE : BV_BALL_FAINTED;
  }
  const gc_mon* me = command_mon();
  for (int i = 0; i < 4; i++) {
    o.move_ok[i] = s->move_ok[i];
    if (!s->move_ok[i] && s->move_why[i] && me && i < PR_N_MOVES(&me->b)) {
      char name[BV_NAME_BYTES];   /* the nickname, unless it is hidden by a disguise (the Pokemon is named as the battle view names it) */
      snprintf(name, sizeof name, "%s", me->b.nickname[0] && !pr_shows_illusion(&G.run.bt, &me->b) ? me->b.nickname : i18n_species_name(me->b.species));
      i18n_t(g_reason[i], sizeof g_reason[i], s->move_why[i], "moveName", i18n_move_name(PR_MOVES(&me->b)[i]),
             "pokemonNameWithAffix", name, "pokemonName", name, NULL);
      o.move_why[i] = g_reason[i];
    }
  }
  bv_ask_command(&o, on_command, NULL);
}

static void ask_cb(void* arg) {
  (void)arg;
  screen_step();
}

static void on_switch_pick(int slot, int option, void* arg) {
  (void)arg;
  if (option != PS_SEND_OUT && option != PS_CANCEL) return;
  ps_close();
  if (option == PS_CANCEL || slot < 0 || slot >= G.run.n_party) {
    ask_cb(NULL);
    return;
  }
  gc_choice c = {.kind = GC_CH_POKEMON, .a = G.run.party_order[slot]};
  if (answer(&c)) G.st.switches++;
}

static void on_ball_pick(int ball, void* arg) {
  (void)arg;
  if (ball < 0) {
    ask_cb(NULL);
    return;
  }
  gc_choice c = {.kind = GC_CH_BALL, .a = (int16_t)ball};
  G.ball = ball;
  G.ball_target=G.run.bt.field[2]&&G.run.bt.field[2]->hp>0&&G.run.bt.field[2]->on_field&&!G.run.bt.field[2]->switch_out_status?2:3;
  if (answer(&c))
    G.st.balls++;
  else
    G.ball = -1; /* refused (the player was told why): nothing was thrown */
}

static void on_command(bv_command c, void* arg) {
  (void)arg;
  gc_choice ch;
  memset(&ch, 0, sizeof ch);
  switch (c.command) {
    case 4:
      ch.kind=GC_CH_CANCEL;answer(&ch);break;
    case 0:
      ch.kind = GC_CH_FIGHT;
      ch.a = (int16_t)c.move_slot;
      ch.b = -1;
      ch.c = (int16_t)(c.tera ? 1 : 0); /* 1 = Terastallize (game-core: gc_can_tera_command) */
      if (answer(&ch)) G.st.fights++;
      break;
    case 1: {
      int counts[BALL_TYPES];
      for (int i = 0; i < BALL_TYPES; i++) counts[i] = G.run.pokeballs[i];
      ball_menu_open(counts, on_ball_pick, NULL);
      break;
    }
    case 2:
      ps_open(&G.run.bt, PS_SWITCH, on_switch_pick, NULL);
      break;
    default:
      ch.kind = GC_CH_RUN;
      if (answer(&ch)) G.st.runs_tried++;
      break;
  }
}

/* ---- the Pokemon to send in (after a faint, or a move that switches out; or which to release for a catch) ---- */

static void ask_release(void);

/* Answers the switch screen with party index `a` (-1: nobody: the full-party question's No, or backing out of a switch) */
static void finish_pick_to(int a, int leave) {
  const bool swap = G.swap_prompt;
  gc_choice c = {.kind = GC_CH_PICK, .a = (int16_t)a, .b = (int16_t)leave};
  G.release_drop = swap && a >= 0 && !G.run.fm.on; /* Classic (Fusion) asks in fusion_ops, which says no goodbye */
  if (!submit(&c)) {
    G.release_drop = false;
    return;
  }
  if (swap) {
    if (a >= 0)
      G.st.releases++;
    else if (a != GC_PICK_TO_PC)
      G.st.kept_out++;
  }
  if (swap && a >= 0 && a == G.shown) {
    /* the caught Pokemon took the place of the one on the field: the screen's copy is gone */
    G.swap_replaced = true;
  }
  pump(NULL);
}

static void finish_pick(int a) { finish_pick_to(a, GC_LEAVE_RELEASE); }

static void on_send_pick(int slot, int option, void* arg) {
  (void)arg;
  if (option != PS_SEND_OUT && option != PS_RELEASE_PICK && option != PS_REVIVE_PICK && option != PS_CANCEL) return;
  const gc_screen* s = gc_run_screen(&G.run);
  if (G.swap_prompt && option == PS_CANCEL) {
    /* backing out of the release list goes back to the question (upstream's promptRelease) */
    ps_close();
    ask_release();
    return;
  }
  int a = -1;
  if ((option == PS_SEND_OUT || option == PS_RELEASE_PICK || option == PS_REVIVE_PICK) && slot >= 0 && slot < G.run.n_party) a = G.run.party_order[slot];
  else if (!s->can_skip) return; /* no cancelling a faint switch */
  ps_close();
  finish_pick(a);
}

/* "Your party is full. Release a Pokemon to make room for X?" is on screen (game-core's message): Summary looks at the caught Pokemon (the question
 * comes back after it), Yes picks who goes, No lets the caught Pokemon go */
static void looked(void* arg) {
  (void)arg;
  ask_release();
}

static void on_release_answer(int answer, void* arg) {
  (void)arg;
  if (answer == CATCH_ROOM_SUMMARY) {
    const int caught = G.run.screen.party;
    if (caught >= 0 && caught < G.run.n_enemy) {
      ps_open_summary(&G.run, &G.run.enemy[caught], looked, NULL);
      return;
    }
    ask_release();   /* nothing to look at: the question again */
    return;
  }
  if (answer == CATCH_ROOM_YES) {
    ps_open(&G.run.bt, PS_RELEASE, on_send_pick, NULL);
    return;
  }
  finish_pick(-1);
}

/* Classic (Fusion): the caught Pokemon, or the member it takes the place of, can go to the PC */
static void on_catch_room(int who, int leave, void* arg) {
  (void)arg;
  if (who == GC_SPLIT_NOBODY) ask_release();   /* no way round the question: letting it go is one of the answers */
  else if (who == GC_SPLIT_SECOND) finish_pick_to(leave == GC_LEAVE_PC ? GC_PICK_TO_PC : -1, 0);
  else finish_pick_to(who, leave);
}

static void ask_release(void) {
  if (!G.run.fm.on) {
    ui_push_catch_room(on_release_answer, NULL);
    return;
  }
  char name[96];
  const gc_mon* m = &G.run.enemy[G.run.screen.party];
  mon_display_name(name, sizeof name, m->b.species, m->b.fusion_species, NULL);
  fop_make_room(&G.run, name, m, on_catch_room, NULL);
}

static void open_switch(const gc_screen* s) {
  if (G.swap_prompt)
    ask_release();
  else
    ps_open(&G.run.bt, s->revival_blessing ? PS_REVIVAL_BLESSING : s->can_skip ? PS_SWITCH : PS_FAINT_SWITCH, on_send_pick, NULL);
}

/* ---- learning a move: menus' own dialog, with the battle's message box and yes/no ---- */

static struct {
  void (*yes)(void*);
  void (*no)(void*);
  void* ctx;
} LC;

static void lh_show(void* host, const char* text, bool prompt, void (*done)(void*), void* done_ctx) {
  (void)host;
  G.n_ev = G.ev_pos = G.n_txt = 0;
  put_msg(text, prompt);
  G.st.bev++;
  bv_play(&G.ev[0], 1, done, done_ctx);
}

static void lh_answered(int yes, void* arg) {
  (void)arg;
  void (*f)(void*) = yes ? LC.yes : LC.no;
  if (f) f(LC.ctx);
}

static void lh_confirm(void* host, void (*yes)(void*), void (*no)(void*), void* ctx) {
  (void)host;
  LC.yes = yes;
  LC.no = no;
  LC.ctx = ctx;
  ui_push_confirm(lh_answered, NULL);
}

static void lh_result(void* host, int slot) {
  (void)host;
  gc_choice c = {.kind = GC_CH_FORGET, .a = (int16_t)slot};
  const char* why = NULL;
  G.learn_drop = true;
  if (!gc_run_choose(&G.run, &c, &why)) {
    G.learn_drop = false;
    G.st.refused++;
    G.st.stuck++;
    return;
  }
  drain();
}

static void lh_end(void* host) {
  (void)host;
  pump(NULL);
}

static void open_learn(const gc_screen* s) {
  static const ps_learn_host host = {lh_show, lh_confirm, lh_result, lh_end, NULL};
  const int slot = slot_of(s->party);
  ps_learn_move(&G.run.bt, slot < 0 ? 0 : slot, s->move, G.run.trainer_id, &host);
}

/* ---- evolution: "What? X is evolving!" -> confirm prompt -> "X stopped evolving." / "Congratulations! X evolved into Y!" ----
 * Upstream evolution scene text sequence (evolution-phase.ts / evolution-scene-ui-handler.ts):
 * 1. "What? X is evolving!" (i18n key "menu:evolving"): queued by game-core at evolution start and played via BEV_MESSAGE.
 * 2. Evolution prompt (ui_push_confirm): asks the player to proceed or cancel (B button).
 * 3. On cancel (B button / No): answer GC_CH_CANCEL -> game-core queues "menu:stoppedEvolving" ("X stopped evolving."), played via BEV_MESSAGE.
 * 4. On success (Yes): answer GC_CH_EVOLVE -> game-core evolves member, emits GC_EV_EVOLVED, and queues "menu:evolutionDone"
 *    ("Congratulations! Your X evolved into Y!"), played via BEV_MESSAGE. Any post-evolution move learned goes to GC_SCREEN_LEARN_MOVE.
 */

static void on_evolve_answer(int yes, void* arg) {
  (void)arg;
  gc_choice c;
  memset(&c, 0, sizeof c);
  if (yes == 1) {
    c.kind = GC_CH_EVOLVE;
    if (answer(&c)) G.st.evolves++;
  } else {
    c.kind = GC_CH_CANCEL;
    c.a = 0;
    if (answer(&c)) G.st.cancels++;
  }
}

static void open_evolve(const gc_screen* s) {
  (void)s;
  ui_push_confirm(on_evolve_answer, NULL);
}

/* ---- rewards: shop_ui ---- */

static gc_choice rc;          /* current pending choice */

static void open_shop_ui(void);

static void on_item_target_picked(int slot, int move_slot, void* arg) {
  ps_close();
  if (slot < 0 || slot >= G.run.n_party) {
    open_shop_ui();
    return;
  }
  rc.b = (int16_t)slot;
  rc.c = (int16_t)move_slot;
  answer(&rc);
}

/* DNA Splicers: the party screen's SPLICE mode gives the member that stays and the member that goes (party[] indexes, slot 6 when
 * backed out), and game-core fuses them. The second one leaves the party, so the storage closes over its place: the indexes the
 * screen keeps for the Pokemon on show follow the Pokemon, and the one that went is no longer on show. */
static int shown_id(int index) { return index >= 0 && index < G.run.n_party ? (int)G.run.party[index].b.id : 0; }
static int shown_index(int id) {
  for (int i = 0; id && i < G.run.n_party; i++)
    if ((int)G.run.party[i].b.id == id) return i;
  return -1;
}

/* The party screen's Unsplice (Splice and Check Team): game-core drops the fusion half; the screen shows the run again */
static void on_unsplice(int party, void* arg) {
  (void)arg;
  gc_choice c = {0};
  c.kind = GC_CH_UNFUSE;
  c.a = (int16_t)party;
  const char* why = NULL;
  gc_run_choose(&G.run, &c, &why);
}

/* A choice that can move the party around: the indexes the screen keeps for the Pokemon on show follow the Pokemon, and one that has left the party
 * goes back into its ball. False: refused, the player is being told. The driver goes on with pump. */
static bool submit_party(const gc_choice* c) {
  const int id[2] = {G.present[0] ? shown_id(G.shown) : 0, G.present[2] ? shown_id(G.shown_ally) : 0};
  if (!submit(c)) return false;
  int* const shown[2] = {&G.shown, &G.shown_ally};
  G.n_ev = G.ev_pos = G.n_txt = 0;
  for (int k = 0; k < 2; k++) {
    if (!id[k]) continue;
    *shown[k] = shown_index(id[k]);
    if (*shown[k] >= 0) continue;
    *ev_new() = (bv_event){.type = BEV_WITHDRAW, .battler = k};
    G.present[2 * k] = false;
  }
  G.swap_replaced = true; /* the species on show may be another one now: resync_field shows it */
  return true;
}

static void open_fusion_pick(void);
static void on_design_chosen(bool changed, void* arg) {
  (void)changed, (void)arg;
  pump(NULL);
}
/* Right after a fusion: the pair's Infinite Fusion picture is chosen when it has one (fusion_design.h) */
static menu_mon look_of(const gc_mon* g) {
  return (menu_mon){.species = g->b.species, .form = g->b.form, .gender = g->b.gender, .shiny = g->b.shiny, .variant = g->variant,
                    .fusion = g->b.fusion_species != 0, .fusion_species = g->b.fusion_species, .fusion_form = g->b.fusion_form,
                    .fusion_gender = g->b.fusion_gender, .fusion_shiny = g->fusion_shiny, .fusion_variant = g->fusion_variant};
}
static bool ask_fusion_design(int party) {
  if (party < 0) return false;
  const menu_mon m = look_of(&G.run.party[party]);
  return fdes_has_choice(&m) && fusion_design_open(&m, on_design_chosen, NULL);
}

/* A fusion on screen: the two as they are before the choice is made (scene_before), then, once game-core has done it, the scene (fusion_scene.h, when its
 * optional pictures are there), the design when the pair has one, and the run goes on */
static struct { menu_mon first, second; int id; } FS;
static void scene_before(int keep, int donor) {
  FS.id = 0;
  if (keep < 0 || keep >= G.run.n_party || donor < 0 || donor >= G.run.n_party) return;
  FS.first = look_of(&G.run.party[keep]);
  FS.second = look_of(&G.run.party[donor]);
  FS.id = shown_id(keep);
}
static void after_fusion_scene(void* arg) {
  (void)arg;
  if (!ask_fusion_design(shown_index(FS.id))) pump(NULL);
}
static void show_fusion(void) {
  const int at = shown_index(FS.id);
  if (at >= 0) {
    const gc_mon* g = &G.run.party[at];
    const menu_mon fused = look_of(g);
    char name[96];
    fused_mon_name(name, sizeof name, g->b.species, g->b.fusion_species);
    if (fusion_scene_open(&FS.first, &FS.second, &fused, name, after_fusion_scene, NULL)) return;
  }
  after_fusion_scene(NULL);
}

/* Classic (Fusion): a choice made on Check Team or in the PC. The screen it came from is closed; game-core's next screen opens it again */
static void do_fusion_choice(const gc_choice* c) {
  const int id = c->a >= 0 && (c->kind == GC_CH_FUSE || c->kind == GC_CH_SPLIT || c->kind == GC_CH_REVERSE) ? shown_id(c->a) : 0;
  if (c->kind == GC_CH_FUSE) scene_before(c->a, c->b);
  if (!submit_party(c)) return;
  const int at = shown_index(id);
  G.check_cursor = at < 0 ? 0 : at;
  if (c->kind == GC_CH_FUSE) {
    show_fusion();
    return;
  }
  if (c->kind != GC_CH_SPLIT && ask_fusion_design(at)) return;
  pump(NULL);
}
static void on_check_op_done(const gc_choice* c, void* arg) {
  (void)arg;
  if (!c) {
    ps_resume();
    return;
  }
  const gc_choice choice = *c;
  ps_close();
  G.return_to_check = true;
  do_fusion_choice(&choice);
}
static void on_check_op(int party, ps_op op, void* arg) {
  (op == PS_OP_FUSE ? fop_fuse : op == PS_OP_UNFUSE ? fop_unfuse : fop_reverse)(&G.run, party, on_check_op_done, arg);
}

/* The PC after a move to a new biome. NULL: two members traded places, which game-core has done already */
static void on_pc_choice(const gc_choice* c, void* arg) {
  (void)arg;
  if (!c) {
    drain();
    pump(NULL);
    return;
  }
  const gc_choice choice = *c;
  if (choice.kind == GC_CH_SKIP) G.pc_open = false;
  do_fusion_choice(&choice);
}
static void open_pc(void) {
  const bool fresh = !G.pc_open;
  G.pc_open = true;
  pc_open(&G.run, fresh, on_pc_choice, NULL);
}

/* The preview's answer: A does the fusion, B asks for the two members again */
static void on_fusion_previewed(bool go, void* arg) {
  (void)arg;
  ps_close();
  if (!go) {
    open_fusion_pick();
    return;
  }
  const int lead = shown_id(G.shown), ally = shown_id(G.shown_ally);
  scene_before(rc.b, rc.c);
  if (!submit(&rc)) return; /* refused: told, and the reward screen comes back */
  G.shown = shown_index(lead);
  G.shown_ally = shown_index(ally);
  if (G.shown < 0) G.present[0] = false;
  if (G.shown_ally < 0) G.present[2] = false;
  show_fusion();
}

static void on_fusion_picked(int keep, int donor, void* arg) {
  (void)arg;
  if (keep < 0 || keep >= G.run.n_party || donor < 0 || donor >= G.run.n_party || keep == donor) {
    ps_close();
    open_shop_ui();
    return;
  }
  rc.b = (int16_t)keep;
  rc.c = (int16_t)donor;
  /* a pair game-core refuses has no preview: submit tells why, as before */
  if (!fusion_preview_open(&G.run, keep, donor, on_fusion_previewed, NULL)) on_fusion_previewed(true, NULL);
}

static void open_fusion_pick(void) {
  if (!G.run.fm.on) ps_set_unsplice(on_unsplice, NULL);
  ps_open_fusion(&G.run, on_fusion_picked, NULL);
}

static void prompt_item_target(const gc_offer* offer) {
  if (offer->target == GC_TARGET_FUSE) {
    open_fusion_pick();
    return;
  }
  ps_open_reward(&G.run,offer->key,offer->target==GC_TARGET_MOVE,offer->arg,on_item_target_picked,NULL);
}

static void on_shop_select_reward(void* ctx, int option_idx) {
  (void)ctx;
  const gc_screen* s = gc_run_screen(&G.run);
  if (option_idx < 0 || option_idx >= s->n_options) return;
  memset(&rc, 0, sizeof rc);
  rc.kind = GC_CH_REWARD;
  rc.a = (int16_t)option_idx;
  rc.b = rc.c = -1;
  const gc_offer* offer = &s->options[option_idx];
  rh_close();
  if (offer->target != GC_TARGET_NONE) {
    prompt_item_target(offer);
  } else {
    answer(&rc);
  }
}

static void on_shop_select_shop(void* ctx, int shop_idx) {
  (void)ctx;
  const gc_screen* s = gc_run_screen(&G.run);
  if (shop_idx < 0 || shop_idx >= s->n_shop) return;
  memset(&rc, 0, sizeof rc);
  rc.kind = GC_CH_SHOP;
  rc.a = (int16_t)shop_idx;
  rc.b = rc.c = -1;
  const gc_offer* offer = &s->shop[shop_idx];
  rh_close();
  if (offer->target != GC_TARGET_NONE) {
    prompt_item_target(offer);
  } else {
    answer(&rc);
  }
}

static void on_shop_reroll(void* ctx) {
  (void)ctx;
  rh_close();
  memset(&rc, 0, sizeof rc);
  rc.kind = GC_CH_REROLL;
  answer(&rc);
}

/* Lock Rarities: only game-core's switch (toggleRerollLock). The screen comes back with the new Reroll price and the button
 * still under the cursor; nothing is rerolled or paid until Reroll is pressed. */
static bool shop_focus_lock;
static void on_shop_lock(void* ctx) {
  (void)ctx;
  rh_close();
  memset(&rc, 0, sizeof rc);
  rc.kind = GC_CH_LOCK_RARITIES;
  shop_focus_lock = true;
  answer(&rc);
}

static void on_shop_skip(void* ctx) {
  (void)ctx;
  rh_close();
  memset(&rc, 0, sizeof rc);
  rc.kind = GC_CH_SKIP;
  answer(&rc);
}

/* Manage Items: each transfer or discard goes to game-core at once and the party screen shows the run again; backing out shows the
 * same reward screen again (resetModifierSelect). A refused transfer (the target's stack is full) changes nothing, as upstream. */
static void on_manage_move(int item_src, int count, int to, void* arg) {
  (void)arg;
  gc_choice c = {0};
  c.kind = to < 0 ? GC_CH_DISCARD : GC_CH_TRANSFER;
  c.a = (int16_t)to;
  c.b = (int16_t)item_src;
  c.c = (int16_t)count;
  const char* why = NULL;
  /* its events (a moved vitamin's new maximum HP) wait in game-core's queue until the screen closes */
  gc_run_choose(&G.run, &c, &why);
}

static void on_manage_done(void* arg) {
  (void)arg;
  ps_close();
  drain();
  pump(NULL); /* the events, then the same reward screen again */
}

static void on_shop_manage_items(void* ctx) {
  (void)ctx;
  rh_close();
  ps_open_transfer(&G.run, on_manage_move, on_manage_done, NULL);
}

/* Check Team remains in the same reward selection after mechanical form events. */
static void open_check_team(void);
static void on_check_form(int party, int item, void* arg) {
  (void)arg;
  ps_close();G.check_cursor=party;G.return_to_check=true;
  const char* why=NULL;
  if (!gc_form_item_toggle(&G.run,party,item,&why)) {
    char reason[192];say(why_text(why,reason,sizeof reason));return;
  }
  drain();pump(NULL);
}
static void on_check_pause(int party, bool paused, void* arg) {
  (void)arg;
  if (party>=0 && party<G.run.n_party) G.run.party[party].pause_evolutions=paused;
}
static void on_check_done(void* arg) {
  (void)arg;ps_close();G.return_to_check=false;open_shop_ui();
}
static void open_check_team(void) {
  if (G.run.fm.on) ps_set_fusion_ops(on_check_op,NULL); /* its Unfuse gives both back: no Unsplice */
  else ps_set_unsplice(on_unsplice,NULL);
  ps_open_check(&G.run,G.check_cursor,on_check_form,on_check_pause,on_check_done,NULL);
}
static void on_shop_check_team(void* ctx) {
  (void)ctx;rh_close();G.check_cursor=0;open_check_team();
}

static bool party_has_held_item(void) {
  for (int i = 0; i < G.run.n_items; i++) {
    const gc_item* it = &G.run.items[i];
    if (it->detached || it->non_transferable || it->stack <= 0) continue;
    for (int p = 0; p < G.run.n_party; p++)
      if (it->pokemon_id && it->pokemon_id == G.run.party[p].b.id) return true;
  }
  return false;
}

static int calc_party_luck(void) { return gc_party_luck(&G.run); }

static void open_shop_ui(void) {
  const gc_screen* s = gc_run_screen(&G.run);
  shop_ui_args args;
  memset(&args, 0, sizeof args);
  args.screen = s;
  args.player_money = G.run.money;
  args.has_lock_capsule = gc_item_stack(&G.run, "LOCK_CAPSULE") > 0;
  args.lock_capsule_active = gc_run_lock_rarities(&G.run);
  args.focus_lock = shop_focus_lock;
  shop_focus_lock = false;
  args.party_luck = calc_party_luck();
  args.party_has_held_item = party_has_held_item();
  args.wave = G.run.wave;
  rt_biome_name(G.run.biome, args.location, sizeof args.location);
  /* what the money items grant now: MoneyRewardPhase's amount at their multipliers (Nugget 1, Big Nugget 2.5, Relic Gold 10)
   * with the Amulet Coins' bonus, which is what upstream's description for them shows */
  {
    static const double mult[3] = {1.0, 2.5, 10.0};
    int stacks[8], n = 0;
    for (int i = 0; i < G.run.n_items && n < 8; i++)
      if (!strcmp(G.run.items[i].key, "AMULET_COIN")) stacks[n++] = G.run.items[i].stack;
    for (int k = 0; k < 3; k++) args.money_item_amount[k] = pr_run_get_money_reward(G.run.wave, mult[k], stacks, n, false);
  }

  static const shop_ui_events ev = {
    on_shop_select_reward,
    on_shop_select_shop,
    on_shop_reroll,
    on_shop_skip,
    on_shop_manage_items,
    NULL,
    on_shop_check_team,
    on_shop_lock
  };

  rh_set_menu(G.cfg.on_quit ? open_run_menu : NULL, NULL);
  rh_open_shop(&args, &ev);
}

/* ---- biome: biome_map ---- */

static void on_biome_map_select(void* ctx, int option) {
  (void)ctx;
  rh_close();
  gc_choice c = {.kind = GC_CH_BIOME, .a = (int16_t)(option < 0 ? 0 : option)};
  answer(&c);
}

static void open_biome_map(void) {
  const gc_screen* s = gc_run_screen(&G.run);
  biome_map_args ba = {s->biomes, s->n_biomes};
  biome_map_events be = {on_biome_map_select, NULL};
  rh_open_biome_map(&ba, &be);
}

/* ---- a mystery encounter: its intro, the question (me_flow), the "selected" text, then the choice ---- */

/* the stand-in for an encounter the question cannot be built for: the first option that can be taken, with the first healthy Pokemon */
static void mystery_auto(void) {
  const gc_screen* s = gc_run_screen(&G.run);
  gc_choice c = {.kind = GC_CH_MYSTERY};
  for (int i = 0; i < s->n_options && i < 8; i++)
    if (s->option_ok[i]) {
      c.a = (int16_t)i;
      break;
    }
  for (int i = 0; i < G.run.n_party; i++)
    if (G.run.party[i].b.hp > 0) {
      c.b = (int16_t)i;
      break;
    }
  answer(&c);
}

static void on_mystery_choice(const me_choice* ch, void* arg) {
  (void)arg;
  G.me_choice = (gc_choice){.kind = GC_CH_MYSTERY, .a = (int16_t)ch->option, .b = (int16_t)ch->b, .c = (int16_t)ch->c};
  if (ch->selected[0]) {
    G.me_stage = 2;
    say_talk(ch->selected); /* the driver goes on (screen_step) when it has been read */
    return;
  }
  G.me_stage = 0;
  answer(&G.me_choice);
}

static void mystery_screen(void) {
  if (G.me_stage == 3) return; /* the question is up */
  if (G.me_stage == 2) {
    G.me_stage = 0;
    answer(&G.me_choice);
    return;
  }
  if (G.me_stage == 0) {
    static char intro[2 * 1200];
    bgm_on_mystery(G.run.mystery_type);   /* withOnVisualsStart: the encounter's own track, where it has one */
    me_flow_intro(&G.run, intro, sizeof intro);
    G.me_stage = 1;
    if (intro[0]) {
      say_talk(intro);
      return;
    }
  }
  if (!save_point()) return;   /* upstream saves at an encounter's start: the question is the run's save point (written once the scene and the intro are still, then this step comes again) */
  if (G.run.screen.me_stage == GC_ME_STAGE_SAFARI && scan_safari_ivs()) return;   /* the scan, then the four actions (this step comes again) */
  G.me_stage = 3;
  if (!me_flow_open(&G.run, on_mystery_choice, NULL)) {
    G.me_stage = 0;
    mystery_auto();
  }
}

/* ---- a custom rematch: the offer (the intro of the wave already said who wants it) ---- */

/* After the answer: the Nemesis the intro showed is the run's enemy (accepted and built) or it is not (declined, or game-core kept the ordinary
 * enemy). If not, it goes back to its ball and the run's enemy comes out, before game-core's own "A wild X appeared!" is read. */
static void settle_offer_look(void) {
  if (!G.offer_look) return;
  G.offer_look = false;
  if (!G.present[1]) return;
  const bool have = G.run.n_enemy > 0;
  /* an accepted rematch is compared in the look game-core built it in (species, form, gender): the battle's start (already run) can have
   * changed it since (Schooling, Imposter, Illusion), and the queued events play that change on the Nemesis the intro showed */
  cr_built_look built;
  const bool built_look = cr_take_built_look(&built);
  static bv_mon sent;
  if (have) {
    sent = make_mon(&G.run.enemy[0], false);
    const bv_mon* shown = bv_mon_of(BV_ENEMY);
    const int species = built_look ? built.species : sent.species;
    const int form = built_look ? built.form : sent.form;
    const int gender = built_look ? built.gender : sent.gender;
    if (shown->species == species && shown->form == form && shown->gender == gender && shown->shiny == sent.shiny &&
        shown->variant == sent.variant && shown->fusion_species == sent.fusion_species)
      return;
  }
  G.n_ev = G.ev_pos = G.n_txt = 0;
  *ev_new() = (bv_event){.type = BEV_WITHDRAW, .battler = BV_ENEMY};
  G.present[1] = false;
  if (have) {
    *ev_new() = (bv_event){.type = BEV_SUMMON, .battler = BV_ENEMY, .mon = &sent};
    G.present[1] = true;
  }
}

static void on_offer_answer(int yes, void* arg) {
  (void)arg;
  G.resume_foe = true;   /* an enemy the screen does not show yet comes out with the command menu */
  gc_choice c = {.kind = GC_CH_CONFIRM, .a = yes == 1 ? 1 : 0};   /* No and B decline */
  if (!submit(&c)) return;
  settle_offer_look();
  pump(NULL);
}

static void offer_asked(void* arg) {
  (void)arg;
  ui_push_confirm(on_offer_answer, NULL);
}

static void open_custom_offer(void) {
  G.n_ev = G.ev_pos = G.n_txt = 0;
  put_msg("Fight it?", false);
  G.st.bev++;
  bv_play(&G.ev[0], 1, offer_asked, NULL);
}

/* ---- the run ends ---- */

static bool new_run(bool from_black);

static void restart_black(void* arg) {
  (void)arg;
  new_run(true);
}

static void restart(void* arg) {
  (void)arg;
  ui_fade(250, 100, 250, restart_black, NULL);
}

static void end_run(int kind) {
  char text[96];
  if (G.step_timer) ui_timer_cancel(G.step_timer);
  G.step_timer = 0;
  G.save_due = false;
  /* the combat history's report is taken now, while the run is whole and before the app clears the slot or starts another */
  co_finish_run(kind == GC_SCREEN_CLEAR, &G.run);
  /* a custom run settles its rematch and names the enemy that finished the party, from the same moment: the run is whole */
  G.have_defeat = G.cfg.custom && cr_on_run_end(&G.run, kind, &G.defeat);
  if (G.cfg.custom) cr_end();
  if (kind == GC_SCREEN_CLEAR)
    G.st.clears++;
  else
    G.st.game_overs++;
  bgm_on_run_end(kind == GC_SCREEN_CLEAR);
  if (G.cfg.on_end) {
    /* the app takes the run from here (the result screen); the run stays readable through rs_run() until it starts another */
    G.cfg.on_end(kind, G.cfg.end_arg);
    return;
  }
  /* no app around (the host test): a message, then a new run */
  if (kind == GC_SCREEN_CLEAR)
    i18n_t(text, sizeof text, "battle:congratulations", NULL);
  else
    snprintf(text, sizeof text, "Game over at wave %d. A new run begins.", (int)G.run.wave);
  G.n_ev = G.ev_pos = G.n_txt = 0;
  put_msg(text, true);
  G.st.bev++;
  bv_play(&G.ev[0], 1, restart, NULL);
}

/* ---- saving ---- */

/* Writes the run into the slot, and the system data it updated (the species it caught) beside it. A refusal of either is counted;
 * save_point tells the player. */
static void write_save(void) {
  bool ok = (G.cfg.custom ? cr_save(G.cfg.slot, &G.run) : rsv_save(G.cfg.slot, &G.run)) == RSV_SAVED;
  if (G.cfg.sys && G.cfg.save_sys && !G.cfg.save_sys()) ok = false;
  if (ok) {
    G.st.saves++;
    G.save_failed_told = false;
  } else {
    G.st.save_failed++;
    G.save_failed_now = true;
  }
}

static void step_later(void* arg) {
  (void)arg;
  G.step_timer = 0;
  screen_step();
}

/* At the COMMAND screen of a battle's first turn, once the scene is up: saves if the run is at a save point. The SD card is
 * slow, so it is never written while something moves: with a fade or events playing, the step waits and comes back. False when
 * the caller must stop (waiting, or a message is on its way and the driver goes on after it). */
static bool save_point(void) {
  if (!G.save_due) return true;
  if (!gc_run_can_save(&G.run)) {
    G.save_due = false;
    return true;
  }
  if (ui_busy() || bv_playing()) {
    G.step_timer = ui_after(50, step_later, NULL);
    if (G.step_timer) return false;
    return true; /* no timer free: submit() writes it before the first turn */
  }
  G.save_due = false;
  G.save_failed_now = false;
  write_save();
  if (G.save_failed_now && !G.save_failed_told) {
    G.save_failed_told = true;
    say("The game could not be saved to the SD card. It will try again at the next battle.");
    return false;
  }
  return true;
}

static void open_custom_offer(void);

/* ScanIvsPhase is presentation only: do not answer or advance the battle command. */
static void scan_done(void* arg) {
  (void)arg;
  G.scan_safari = false;
  G.n_ev = G.ev_pos = G.n_txt = 0;
  pump(NULL);
}

static void scan_answered(int yes, void* arg) {
  (void)arg;
  if (!yes) { scan_done(NULL); return; }
  const pr_pokemon* p = G.scan_safari ? (G.run.n_enemy > 0 ? &G.run.enemy[0].b : NULL) : G.run.bt.field[G.scan_target];
  if (!p) { scan_done(NULL); return; }
  uint16_t root = gc_species_root_id(p->species);
  for (int s = 0; s < 6; s++) {
    G.scan_stats[s] = p->ivs[s];
    G.scan_stats[6+s] = G.run.sys && root <= GC_MAX_SPECIES_ID ? G.run.sys->dex[root].ivs[s] : 0;
  }
  G.n_ev = G.ev_pos = G.n_txt = 0;
  *ev_new() = (bv_event){.type=BEV_IVS,.battler=G.scan_target,.stats=G.scan_stats};
  G.st.bev++;
  bv_play(G.ev,G.n_ev,scan_done,NULL);
}

static void scan_confirm(void* arg) { (void)arg; ui_push_confirm(scan_answered,NULL); }

static bool scan_wild_ivs(void) {
  if (G.scan_wave != G.run.wave) {
    G.scan_wave = G.run.wave;
    G.scan_next = 0;
    G.scan_enabled = G.run.battle_type == BATTLE_TYPE_WILD && gc_item_stack(&G.run,"IV_SCANNER") > 0;
  }
  if (!G.scan_enabled) return false;
  while (G.scan_next < 2) {
    const int target = 2 + G.scan_next++;
    const pr_pokemon* p = G.run.bt.field[target];
    if (!p || p->hp <= 0 || !p->on_field) continue;
    G.scan_target = target;
    G.n_ev = G.ev_pos = G.n_txt = 0;
    pr_msg question = pr_msg1("battle:ivScannerUseQuestion",pr_arg_pokemon(&G.run.bt,"pokemonName",p));
    put_gc_msg(&question);
    G.st.bev++;
    bv_play(G.ev,G.n_ev,scan_confirm,NULL);
    return true;
  }
  return false;
}

/* The Safari Zone: summonSafariPokemon pushes a ScanIvsPhase for the Pokemon it summoned when the player owns an IV Scanner, so the question and the
 * assessment come before the four actions. The Pokemon is run.enemy[0] (a Safari is a MYSTERY screen, nobody is on the battle's field), and each of the
 * three is asked about once: bait, mud and a ball that broke free show the same Pokemon again. Presentation only, as the wild scan: no command, no RNG. */
static bool scan_safari_ivs(void) {
  const gc_screen* s = gc_run_screen(&G.run);
  int remaining = -1;
  for (int i = 0; i < s->n_me_args; i++)
    if (!strcmp(s->me_args[i].name, "remainingCount")) remaining = (int)s->me_args[i].v;
  if (remaining < 0 || G.run.n_enemy < 1) return false;
  const int key = G.run.wave * 8 + remaining;
  if (key == G.safari_scanned) return false;
  G.safari_scanned = key;
  if (gc_item_stack(&G.run, "IV_SCANNER") <= 0) return false;
  G.scan_safari = true;
  G.scan_target = 2;   /* the enemy's slot: the assessment window does not read it, the host test checks it */
  G.n_ev = G.ev_pos = G.n_txt = 0;
  pr_msg question = pr_msg1("battle:ivScannerUseQuestion", pr_arg_pokemon(&G.run.bt, "pokemonName", &G.run.enemy[0].b));
  put_gc_msg(&question);
  G.st.bev++;
  bv_play(G.ev, G.n_ev, scan_confirm, NULL);
  return true;
}

/* CheckSwitchPhase: the question is in the events just played; Yes opens the party screen (a SWITCH screen), No (or B) goes on */
static void on_check_switch_answer(int yes, void* arg) {
  (void)arg;
  gc_choice c = {.kind = GC_CH_CONFIRM, .a = yes == 1 ? 1 : 0};
  answer(&c);
}

/* GC_SCREEN_TARGET: the battle screen's own target choice (the field flashes the pointed Pokemon, TargetSelectUiHandler) */
static void on_target(int field,void *arg){
  (void)arg;gc_choice c={.kind=field<0?GC_CH_CANCEL:GC_CH_TARGET,.a=(int16_t)field};answer(&c);
}
static void ask_target(void){
  const gc_screen *s=gc_run_screen(&G.run);
  bv_target_opts o;memset(&o,0,sizeof o);
  for(int f=0;f<4;f++)o.ok[f]=s->target_ok[f];
  o.slot=s->slot;
  const int move=G.run.bt.commands[s->slot&1].move;
  o.title=move>0&&move<PR_MOVE_COUNT?i18n_move_name(move):NULL;
  bv_ask_target(&o,on_target,NULL);
}


/* the bar of an unlock the hooks queued (achv_hooks.h): a custom achievement by its id, one of upstream's as GC_ACHV_COUNT + its index, with its points as upstream's
 * AchvBar shows them, for the full 10 s (only the custom ones are brisk) */
static void push_achv_toast(int id) {
  if (id < GC_ACHV_COUNT) {
    atoast_push_achv(id);
    return;
  }
  upachv_text t;
  if (!upachv_text_of(id - GC_ACHV_COUNT, &t)) return;
  const tv_info info = {t.title, t.desc, t.score, t.icon, t.tier};
  atoast_push(&info, false);
}
static void screen_step(void) {
  candybar_release();   /* the events of the step have played: the candy it gave slides in (candy_bar.h) */
  refresh_item_bars();
  const gc_screen* s = gc_run_screen(&G.run);
  if (G.cfg.custom) {
    /* a rematch won with this screen's events behind it is written first (custom_run.c), and anything it has to tell the player is told
     * before the screen is handled */
    cr_on_screen(&G.run, s->kind);
    const char* note = cr_take_message();
    if (note) {
      say(note);
      return;
    }
  }
  /* achievements: a JoJo challenger beaten, a wave reached, a run won; what they unlock goes to the achievement bar (upstream's AchvBar slides in
   * over the screen, with no text box and no input), and the screen is handled as it was */
  {
    const cc_jojo_char* foe = G.cfg.custom ? cr_jojo_foe(&G.run) : NULL;
    if (s->kind == GC_SCREEN_CLEAR) dc_won(&G.run);   /* a Daily Run won: its seed is on the list of the ones that count (upstream's offlineNewClear) */
    if (ach_on_screen(&G.run, s->kind, foe ? (int)(foe - cc_jojo_chars) : -1, G.cfg.custom && cr_bizarre()) && G.cfg.save_sys) G.cfg.save_sys();
    for (int id = ach_take_unlock(); id >= 0; id = ach_take_unlock()) push_achv_toast(id);
  }
  if (s->kind == GC_SCREEN_CHECK_SWITCH && G.switch_question[0] && !G.question_last) {
    /* other text (the weather the biome set) came after the question: say it again, so the Yes / No is not under another line */
    G.n_ev = G.ev_pos = G.n_txt = 0;
    put_msg(G.switch_question, false);
    if (G.n_ev) G.ev[G.n_ev - 1].a = 1;   /* callbackDelay 1 ms: the Yes / No comes up at once, as after upstream's showText */
    play_chunk();
    return;
  }
  G.st.screens[s->kind & 15]++;
  switch (s->kind) {
    case GC_SCREEN_TARGET:ask_target();break;
    case GC_SCREEN_CHECK_SWITCH:
      ui_push_confirm(on_check_switch_answer, NULL);
      break;
    case GC_SCREEN_COMMAND:
      if (scan_wild_ivs()) break;
      if (!save_point()) break;
      if (!resync_field()) ask();
      break;
    case GC_SCREEN_SWITCH:
      open_switch(s);
      break;
    case GC_SCREEN_LEARN_MOVE:
      open_learn(s);
      break;
    case GC_SCREEN_EVOLVE:
      open_evolve(s);
      break;
    case GC_SCREEN_REWARD:
      if (G.return_to_check) { G.return_to_check=false;open_check_team(); }
      else open_shop_ui();
      break;
    case GC_SCREEN_BIOME:
      open_biome_map();
      break;
    case GC_SCREEN_PC:
      open_pc();
      break;
    case GC_SCREEN_MYSTERY:
      mystery_screen();
      break;
    case GC_SCREEN_CUSTOM_OFFER:
      open_custom_offer();
      break;
    case GC_SCREEN_GAME_OVER:
    case GC_SCREEN_CLEAR:
      end_run(s->kind);
      break;
    default:
      G.st.stuck++;
      break;
  }
}

/* ---- a new run ---- */

/* a random team within the cost budget, from every species with a starter cost (game-core's own rule). With system data on the
 * run, from the species it lets the player pick, each with the defaults the starter select screen would give it. */
static int random_team(gc_starter* out) {
  const int mode=G.cfg.custom?GAME_MODES_CLASSIC:G.cfg.mode;
  double budget = gc_starter_budget(mode);
  int n = 0;
  const gc_system* sys = G.run.sys;
  if (sys) {
    const int first = (int)rnd(PR_SPECIES_COUNT);
    for (int k = 0; k < PR_SPECIES_COUNT && n < 6 && budget > 0; k++) {
      const pr_species* sp = &pr_species_table[(first + k) % PR_SPECIES_COUNT];
      gc_starter s;
      double cost = 0;
      if (!ss_starter(sys, (uint16_t)sp->id, &s) || !gc_starter_is_available(sys, &s, &cost, NULL) || cost > budget) continue;
      out[n++] = s;
      budget -= cost;
    }
    return n;
  }
  for (int tries = 0; tries < 400 && n < 6 && budget > 0; tries++) {
    const pr_species* sp = &pr_species_table[rnd(PR_SPECIES_COUNT)];
    const int cost = gc_starter_cost(sp->id);
    if (cost <= 0 || cost > budget) continue;
    bool dup = false;
    for (int k = 0; k < n; k++) dup |= out[k].species == sp->id;
    if (dup) continue;
    gc_starter* s = &out[n++];
    memset(s, 0, sizeof *s);
    s->species = (uint16_t)sp->id;
    s->ability_index = (uint8_t)rnd(2);
    s->nature = (uint8_t)rnd(25);
    s->female = sp->male_permille >= 0 && (int)rnd(1000) >= sp->male_permille;
    s->tera_type = -1;
    for (int i = 0; i < 6; i++) s->ivs[i] = (uint8_t)rnd(32);
    budget -= cost;
  }
  return n;
}

/* The seed of a Daily Run today: the console's date (its clock reads as the wall-clock fields: the 3DS keeps local time, so this is the date the
 * player sees, where upstream's is the UTC date), through game-core's gc_daily_seed. */
static void daily_today(char out[17]) {
  const time_t t = time(NULL);
  struct tm tm;
  memset(&tm, 0, sizeof tm);
  if (t == (time_t)-1 || !localtime_r(&t, &tm)) {
    tm.tm_year = 70;
    tm.tm_mon = 0;
    tm.tm_mday = 1;
  }
  gc_daily_seed(tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, out);
}

/* from_black: a fade is at black now (the wave comes up without fading again) */
static bool new_run(bool from_black) {
  G.st.runs++;
  candybar_reset();   /* the candy bar and the candies held (candy_bar.h): the last run's are forgotten */
  reset_driver();
  co_begin_run(false);
  G.fade_done = from_black;
  G.rng = 0x9E3779B97F4A7C15ull ^ ((uint64_t)G.cfg.entropy * 0xD1B54A32D192ED03ull) ^ ((uint64_t)G.st.runs * 0x2545F4914F6CDD1Dull);
  rnd(1);
  const int mode=G.cfg.custom?GAME_MODES_CLASSIC:(G.cfg.mode>=GAME_MODES_CLASSIC&&G.cfg.mode<=GAME_MODES_SPLICED_ENDLESS?G.cfg.mode:
                 G.cfg.mode==GAME_MODES_CHALLENGE||G.cfg.mode==GAME_MODES_DAILY?G.cfg.mode:GAME_MODES_CLASSIC);
  /* a Daily Run's seed is its date's (TitlePhase.initDailyRun offline: btoa of the day); a config's own seed (the host test's) wins, and only the first run
   * of a session has one: the runs the driver makes by itself with no app around (rs_config.on_end NULL) take a random seed like the other modes */
  char daily_seed[17];
  const char* seed = G.st.runs == 1 ? G.cfg.seed : NULL;
  if (mode == GAME_MODES_DAILY && !seed && G.st.runs == 1) {
    daily_today(daily_seed);
    seed = daily_seed;
  }
  gc_run_new(&G.run, mode, seed, G.cfg.entropy + (uint32_t)G.st.runs);
  G.run.sys = G.cfg.sys;
  if (mode == GAME_MODES_CHALLENGE) {
    /* the challenges before the starters: they decide which starters are allowed and what they become */
    const char* cwhy = NULL;
    if (!gc_run_set_challenges(&G.run, &G.cfg.challenges, &cwhy)) {
      G.st.stuck++;
      return false;
    }
  }
  eh_install(&G.run);   /* timed events: before the starters, the first wave's shiny roll asks the clock */
  G.run.ask_switch = G.cfg.ask_switch;   /* before the starters: the first wave's start is what asks */
  ach_reset();
  ach_watch(G.run.sys);   /* upstream's achievements the profile has now: what the run unlocks is told */
  dc_begin(&G.run);       /* a Daily Run's seed already on the list of the ones won: its win counts for nothing again */
  G.have_defeat = false;
  if (G.cfg.custom) {
    /* the run's identity, its schedule and the hooks, before the starters (the first wave is reported to them) */
    if (!cr_begin(&G.run, G.cfg.entropy + (uint32_t)G.st.runs, G.cfg.bizarre)) {
      G.st.stuck++;
      return false;
    }
  } else {
    cr_end();
  }
  bes_bind(&G.run);
  gc_starter team[6];
  int n = 0;
  if (mode == GAME_MODES_DAILY) {
    /* no starter select: the three starters, their held items and the starting biome come from the seed (game-core's gc_run_start_daily) */
    const char* dwhy = NULL;
    if (!gc_run_start_daily(&G.run, &dwhy)) {
      G.st.stuck++;
      return false;
    }
    drain();
    pump(NULL);
    return true;
  }
  if (G.st.runs == 1 && G.cfg.n_team > 0) {
    for (; n < G.cfg.n_team && n < 6; n++) team[n] = G.cfg.team[n];
  } else if (G.st.runs == 1 && G.cfg.n_starters > 0) {
    for (; n < G.cfg.n_starters && n < 6; n++) {
      memset(&team[n], 0, sizeof team[n]);
      team[n].species = (uint16_t)G.cfg.starters[n];
      team[n].tera_type = -1;
      for (int i = 0; i < 6; i++) team[n].ivs[i] = 20;
    }
  } else {
    n = random_team(team);
  }
  const char* why = NULL;
  if ((G.cfg.fusion && !gc_run_set_fusion_mode(&G.run, &why))
      || ((G.cfg.fusion || G.cfg.bizarre) && !gc_run_set_fusion_mods(&G.run, G.cfg.fusion_mods, &why))) {
    G.st.stuck++;
    return false;
  }
  if (!n || !gc_run_set_starters(&G.run, team, n, &why)) {
    G.st.stuck++;
    return false;
  }
  drain();
  pump(NULL);
  return true;
}

/* bgm.h: the JoJo trainer of the battle, for his theme */
static const char* jojo_music_id(const gc_run* run) {
  const cc_jojo_char* j = G.cfg.custom ? cr_jojo_foe(run) : NULL;
  return j ? j->id : NULL;
}

bool rs_start(const rs_config* cfg) {
  bgm_set_foe_source(jojo_music_id);
  be_set_fusion_shine(fusion_shine_of);
  gc_set_fusion_art(fdes_custom_art);
  memset(&G.st, 0, sizeof G.st);
  G.cfg = *cfg;
  return new_run(false);
}

rsv_status rs_resume(const rs_config* cfg, char why[RSV_WHY_LEN]) {
  bgm_set_foe_source(jojo_music_id);
  be_set_fusion_shine(fusion_shine_of);
  gc_set_fusion_art(fdes_custom_art);
  G.cfg = *cfg; /* the stats go on counting: a resume is not a new session */
  reset_driver();
  G.have_defeat = false;
  if (!cfg->custom) cr_end();
  const rsv_status st = cfg->custom ? cr_load(cfg->slot, &G.run, why) : rsv_load(cfg->slot, &G.run, why);
  if (st != RSV_OK) return st; /* G.run is not usable: the caller must not drive it */
  bes_bind(&G.run);
  G.run.sys = cfg->sys; /* a saved run holds no system data: it takes the player's */
  gc_stats_run_loaded(G.run.sys, G.run.money); /* upstream's highestMoney is only ever raised when a session is loaded */
  eh_install(&G.run);   /* timed events: game-core does not save the source */
  G.run.ask_switch = cfg->ask_switch;
  ach_reset_loaded();
  ach_watch(G.run.sys);
  dc_begin(&G.run);
  /* observation starts here: the battles before the save were not seen (a custom run's save carries the turns it had kept) */
  if (cfg->custom)
    cr_begin_observer();
  else
    co_begin_run(true);
  G.st.runs++;
  candybar_reset();
  G.st.loads++;
  G.resume_wave = G.resume_foe = true;
  G.rng = 0x9E3779B97F4A7C15ull ^ ((uint64_t)G.cfg.entropy * 0xD1B54A32D192ED03ull);
  rnd(1);
  drain();
  /* the loaded run's own save point is the file it came from: not written again until the next battle */
  for (int i = 0; i < G.nq; i++)
    if (G.q[i].kind == GC_EV_SAVE_POINT) G.skip[i] = true;
  pump(NULL);
  return RSV_OK;
}

const cs_defeat* rs_custom_defeat(void) { return G.have_defeat ? &G.defeat : NULL; }
const rs_stats* rs_stats_get(void) { return &G.st; }
const gc_run* rs_run(void) { return &G.run; }

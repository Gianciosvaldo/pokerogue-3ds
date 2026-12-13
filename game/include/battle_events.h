/*
 * battle_events: battle-core's turn events (pr/events.h) as battle screen events (battle_view.h).
 *
 *   TEXT          -> a message, rendered by pr_msg_format from the locale files in data.pak
 *                    (messages battle-core has no key for yet are skipped)
 *   DIALOGUE      -> a prompted dialogue with the frozen species speaker's name
 *   MOVE_ANIM     -> the move animation (a stand-in lunge until the animation interpreter)
 *   DAMAGE / HP   -> the hit and the HP bar, to the HP in the event's field snapshot
 *   STAT_STAGES   -> one stat stage event per stat changed
 *   ABILITY_SHOW  -> the ability bar
 *   FAINT         -> the faint
 *   SWITCH_OUT/IN -> withdraw / send out (the new Pokemon from the party)
 * Status icons follow each event's field snapshot. Anything the events didn't show (battle-core
 * doesn't emit every event yet) is caught up at the end from the battle itself: HP bars move to
 * the final HP, and a Pokemon at 0 HP faints.
 */
#ifndef GM_BATTLE_EVENTS_H
#define GM_BATTLE_EVENTS_H

#include "battle_view.h"
#include "pr/battle.h"
#include "pr/engine.h"
#include "pr/text.h"

/* The text source for pr_msg_format: locales/<language>/<file>.json from data.pak, falling back
 * to English as upstream's i18next does. */
const pr_text_source* be_text_source(void);
void be_format_message(const pr_msg *msg,char *out,size_t size);
/* The final boss's encounter speech counts the cycles: count.toLocaleString() (en-US grouping: "5,643,854") and the English ordinal suffix's
 * key by the plural rules (1st, 2nd, 3rd, 4th, 11th, 12th, 13th, 21st...) */
void be_group_digits(long n,char *out,size_t size);
const char *be_ordinal_key(long n);

/* A battle-core Pokemon as the screen shows it. */
void be_mon(const pr_battle* bt, const pr_pokemon* p, bv_mon* out);
/* The run keeps whether a fusion half is shiny (and which variant) outside pr_pokemon: the app gives be_mon a way to ask by Pokemon id */
void be_set_fusion_shine(bool (*lookup)(uint32_t pokemon_id, bool* shiny, int* variant));

/* What the screen shows of both sides before some events: the Pokemon as bv_mon_of gives them, and
 * whether each is on the field. be_convert_events leaves the presence as the events made it. */
typedef struct {
  bv_mon mon[4];                              /* primary player/enemy, then secondary player/enemy */
  bool present[4];
  float (*exp_ratio)(const pr_pokemon* p);    /* the EXP bar of a player's Pokemon being sent out (NULL = empty) */
  int (*level_of)(const pr_pokemon* p);       /* its level when it is sent out (NULL = its level now; the run may have gone on
                                               * past the events: experience, level ups) */
  int not_found;                              /* out: switch-ins whose Pokemon couldn't be found in the party */
  const pr_pokemon* const* enemy_party;       /* the enemy's party for a switch-in when bt no longer has it (the battle ended
                                               * in the same events): NULL = none */
  int n_enemy_party;
  const pr_pokemon* const* earlier_enemy_party;  /* the enemy's party as it stood before these events, for an enemy switch-in whose Pokemon is
                                               * in neither of the above: the battle ended in the same events and the run went on to the next
                                               * wave's enemy (no reward screen between, as at every tenth wave), so bt and the run hold that
                                               * one now. Only for a Pokemon with a known id. NULL = none */
  int n_earlier_enemy_party;
  const pr_pokemon* sent[4];                  /* out: the last Pokemon sent out on each side (NULL: none, or not found) */
  bool centred;                               /* the screen shows the player's side in the centre column, the single battle's layout (bv_player_centred):
                                               * a double in which only one of the player's Pokemon can fight. In and out: the events leave it as they
                                               * make it (PR_EV_FIELD_CENTER -> BEV_PLAYER_CENTRE) */
} be_view;

/* Converts battle-core events (a turn's, or the rest of one after a switch) into screen events, at most
 * max. `view` is the screen before the events. `bt` is where a switched-in Pokemon is looked up; with
 * `settled` it is also the battle as it stands once the events have happened, and what they left out
 * (HP, status, a faint) is caught up from it. Not settled (the run went on past the events: a victory,
 * experience, the next wave) the events alone are shown. Returns the number of screen events. Texts live
 * in static storage until the next call (bv_play copies them). */
int be_convert_events(const pr_battle* bt, const pr_event* events, int n_events, bool settled, be_view* view,
                      bv_event* out, int max);

/* The events of the turn that just ran (e->events), both Pokemon on the field and settled. */
int be_convert(const pr_battle* bt, const pr_engine* e, const bv_mon* shown_player, const bv_mon* shown_enemy,
               bv_event* out, int max);

#endif

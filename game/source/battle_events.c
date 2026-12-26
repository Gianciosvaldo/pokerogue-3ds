/* battle-core's events as battle screen events (see battle_events.h). */
#include "battle_events.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "battle_anim.h"
#include "custom_texts.h"
#include "fused_name.h"
#include "i18n.h"
#include "me_pacing.h"
#include "pak.h"
#include "pr/events.h"
#include "pr_enums.h"

/* ------------------------------------------------------------------ text source */

#define LOC_MAX 48
static struct {
  char lang[16], file[64]; /* "mystery-encounters/the-expert-pokemon-breeder-dialogue" is 54 */
  char* text; /* NULL = missing */
  size_t len;
} g_loc[LOC_MAX];
static int g_nloc;

static const char* loc_file(const char* lang, const char* file, size_t* len) {
  for (int i = 0; i < g_nloc; i++)
    if (!strcmp(g_loc[i].lang, lang) && !strcmp(g_loc[i].file, file)) return *len = g_loc[i].len, g_loc[i].text;
  char key[128];
  snprintf(key, sizeof key, "locales/%s/%s.json", lang, file);
  size_t n = 0;
  char* t = pak_read(key, &n);
  if (g_nloc == LOC_MAX) { /* full: drop the oldest */
    free(g_loc[0].text);
    memmove(&g_loc[0], &g_loc[1], sizeof g_loc[0] * (LOC_MAX - 1));
    g_nloc--;
  }
  snprintf(g_loc[g_nloc].lang, sizeof g_loc[g_nloc].lang, "%s", lang);
  snprintf(g_loc[g_nloc].file, sizeof g_loc[g_nloc].file, "%s", file);
  g_loc[g_nloc].text = t;
  g_loc[g_nloc].len = n;
  g_nloc++;
  *len = n;
  return t;
}

static const char* text_get(void* ctx, const char* file, int fallback, size_t* len) {
  (void)ctx;
  /* lorenzo's own encounters have no file in the pack: their text is compiled in and is the same in every language */
  const char* own = custom_text_file(file, len);
  if (own) return fallback == 0 ? own : NULL;
  /* upstream fallbackLng: es-419 -> es-ES -> en; everything else -> en */
  const char* lang = i18n_language();
  const char* chain[3];
  int n = 0;
  chain[n++] = lang;
  if (!strcmp(lang, "es-419")) chain[n++] = "es-ES";
  if (strcmp(lang, "en")) chain[n++] = "en";
  if (fallback < 0 || fallback >= n) return NULL;
  const char *json = loc_file(chain[fallback], file, len);
  /* NULL means the fallback chain ended to pr_msg_format. A missing pack file
   * is an empty language entry, so later languages still get their turn. */
  if (!json) { *len = 2; return "{}"; }
  return json;
}

const pr_text_source* be_text_source(void) {
  static pr_text_source src = {text_get, NULL, NULL};
  src.lang = i18n_language();
  return &src;
}

void be_format_message(const pr_msg *msg,char *out,size_t size){
  pr_msg display=*msg;
  for(int i=0;i<display.n_args;i++)if(display.args[i].kind==PR_ARG_MOVE)display.args[i].v|=PR_MSG_MOVE_BARE;
  pr_msg_format(&display,be_text_source(),out,size);
}


/* ------------------------------------------------------------------ Pokemon */

static bool (*fusion_shine)(uint32_t pokemon_id, bool* shiny, int* variant);

void be_set_fusion_shine(bool (*lookup)(uint32_t pokemon_id, bool* shiny, int* variant)) { fusion_shine = lookup; }

_Static_assert(BV_NAME_BYTES >= PR_NICKNAME_BYTES, "a nickname fits the view's name");

/* The nickname of the party member with this identity on a side ("" = none): the real Pokemon behind a disguise that ends */
static const char* nickname_of(const pr_battle* bt, int side, uint32_t pokemon_id) {
  for (int i = 0; i < bt->n_party[side] && i < PR_MAX_PARTY; i++)
    if (bt->party[side][i] && bt->party[side][i]->id == pokemon_id) return bt->party[side][i]->nickname;
  return "";
}

void be_mon(const pr_battle* bt, const pr_pokemon* p, bv_mon* m) {
  memset(m, 0, sizeof *m);
  /* PR_DEV_ILLUSION: a disguised Pokemon looks, is named and is typed as its disguise */
  const bool look = pr_shows_illusion(bt, p);
  m->pokemon_id=p->id;m->identity_known=true;
  m->illusion=look;
  const pr_form* form = pr_shown_form(bt, p);
  m->species = form->species;
  m->form = form->form_index;
  m->gender = look ? pr_apparent_gender(p, true) : pr_get_gender(p);
  m->female = m->gender == 1;
  m->shiny = p->shiny;
  m->variant = p->variant;
  if (p->fusion_species && !look) {
    m->fusion_species = p->fusion_species;
    m->fusion_form = p->fusion_form;
    m->fusion_gender = p->fusion_gender;
    if (fusion_shine) fusion_shine(p->id, &m->fusion_shiny, &m->fusion_variant);
  }
  m->sprite_scale = (float)pr_get_sprite_scale(p);
  /* the nickname, else a fusion named as both halves (upstream getNameToRender); a disguise shows the disguise's halves and hides the nickname */
  mon_display_name(m->name, sizeof m->name, form->species, look ? p->illusion.fusion_species : p->fusion_species, look ? NULL : p->nickname);
  m->level = p->level;
  m->hp = p->hp;
  m->max_hp = p->stats[STAT_HP];
  m->status = p->status;
  int8_t types[PR_MAX_TYPES];
  int n = pr_get_types(p, types, look ? PR_TYPES_USE_ILLUSION : 0);
  for (int i = 0; i < n && i < 3; i++) m->types[m->n_types++] = types[i];
  for (int i = 0; i < PR_N_MOVES(p) && i < 4; i++) {
    int base = pr_moves[PR_MOVES(p)[i]].pp;
    int step = base / 5 < 1 ? 1 : base / 5;
    int max = PR_MAX_PP(p)[i] > 0 ? PR_MAX_PP(p)[i] : base + PR_PP_UP(p)[i] * step;
    m->moves[i] = PR_MOVES(p)[i];
    const int move=m->moves[i];m->move_power[i]=pr_moves[move].power;
    if(bt&&(move==MOVE_ID_ROLLOUT||move==MOVE_ID_ICE_BALL||move==MOVE_ID_FURY_CUTTER||move==MOVE_ID_ECHOED_VOICE)){
      /* The native multiplier skips the in-flight entry. Add that entry on
       * copies to preview the next use, without touching gameplay state/RNG. */
      static pr_battle preview;static pr_pokemon candidate;
      preview=*bt;candidate=*p;
      pr_push_move_history(&candidate,(pr_turn_move){.move=move,.result=MOVE_RESULT_SUCCESS});
      double power=pr_moves[move].power;
      pr_apply_variable_power(&preview,&candidate,NULL,move,&power);
      m->move_power[i]=(int)power;
    }
    m->pp_max[i] = max;
    m->pp_left[i] = max - PR_PP_USED(p)[i];
  }
  m->n_moves = PR_N_MOVES(p);
  m->boss = p->is_boss;
  m->terastallized = p->terastallized;
  m->tera_type = pr_get_tera_type(p);
  m->boss_segments = p->boss_segments;
  m->boss_segment_index = p->boss_segment_index;
  for (int i = 0; i < 7; i++) m->stat_stages[i] = p->stat_stages[i];
}

/* ------------------------------------------------------------------ events */

static int view_slot(int battler){return (battler%2)*2+(battler>=2);}

#define TXT_MAX 64
static char g_txt[TXT_MAX][256];
static char ability_actor_names[PR_MAX_EVENTS][64];

typedef struct {
  int species, form;
  int hp, status;
  bool fainted, present, visible, substitute;
  int max_hp;
  int shield;                /* bossSegmentIndex the screen shows */
  bool tera;                 /* the Tera icon the screen shows */
  int fusion_species, fusion_form;   /* the fusion's second Pokemon as the screen shows it (0: not a fusion) */
} seen_t;

/* Switch snapshots identify the actual Pokemon, even if its form and party
 * position changed later in the batch. Older synthetic snapshots use the
 * legacy appearance lookup below. */
static const pr_pokemon* be_switched_in(const pr_pokemon* const* party, int n, const pr_pokemon* on_field, const pr_event_field* f) {
  if (!f->species) return NULL;
  if (f->pokemon_id_known) {
    for (int k = 0; k < n; k++)
      if (party[k] && party[k]->id == f->pokemon_id) return party[k];
    return on_field && on_field->id == f->pokemon_id ? on_field : NULL;
  }
  if (f->party_slot >= 0 && f->party_slot < n) {
    const pr_pokemon* p = party[f->party_slot];
    if (p && p->species == f->species && p->form == f->form && (f->max_hp <= 0 || p->stats[STAT_HP] == f->max_hp))
      return p;
    /* PR_DEV_ILLUSION: the snapshot showed its disguise, which looks like another party member; the slot is the one
     * (the disguise may have ended later in the same events) */
    if (p && (p->illusion.active || p->ability == ABILITY_ID_ILLUSION || p->passive == ABILITY_ID_ILLUSION)
        && (f->max_hp <= 0 || p->stats[STAT_HP] == f->max_hp))
      return p;
  }
  const pr_pokemon *same_hp = NULL, *same = NULL;
  for (int k = 0; k < n; k++) {
    const pr_pokemon* p = party[k];
    if (!p || p->species != f->species || p->form != f->form) continue;
    if (!same || p == on_field) same = p;
    if (f->max_hp > 0 && p->stats[STAT_HP] == f->max_hp && (!same_hp || p == on_field)) same_hp = p;
  }
  if (same_hp || same) return same_hp ? same_hp : same;
  /* its species or form changed since (it evolved or changed form later in the same events): the slot */
  if (f->party_slot >= 0 && f->party_slot < n) return party[f->party_slot];
  return NULL;
}

/* PR_DEV_ILLUSION: the look a field snapshot shows (a disguise starting or ending), on the screen's copy */
static void look_of(bv_mon* mon, const bv_mon* was, const pr_event_field* f) {
  *mon = *was;
  mon->species = f->species;
  mon->form = f->form;
  mon->gender = f->gender;
  mon->female = mon->gender == 1;
  mon->sprite_scale = f->sprite_scale;
  mon->n_types = f->n_types;
  for (int k = 0; k < 3; k++) mon->types[k] = f->types[k];
  snprintf(mon->name, sizeof mon->name, "%s", i18n_species_name(mon->species));
}

void be_group_digits(long n,char *out,size_t size){
  char raw[32];
  snprintf(raw,sizeof raw,"%ld",n<0?-n:n);
  const size_t len=strlen(raw);
  size_t o=0;
  if(n<0&&o+1<size)out[o++]='-';
  for(size_t i=0;i<len&&o+1<size;i++){
    if(i>0&&(len-i)%3==0&&o+1<size)out[o++]=',';
    if(o+1<size)out[o++]=raw[i];
  }
  if(size)out[o]=0;
}

const char *be_ordinal_key(long n){
  const long m10=n%10,m100=n%100;
  if(m10==1&&m100!=11)return "battleSpecDialogue:key_ordinal_one";
  if(m10==2&&m100!=12)return "battleSpecDialogue:key_ordinal_two";
  if(m10==3&&m100!=13)return "battleSpecDialogue:key_ordinal_few";
  return "battleSpecDialogue:key_ordinal_other";
}

int be_convert_events(const pr_battle* bt, const pr_event* events, int n_events, bool settled, be_view* view,
                      bv_event* out, int max) {
  int n = 0, nt = 0;
  const char* go_text = NULL;
  seen_t seen[4] = {{0}};
  bv_mon current[4];
  for(int k=0;k<4;k++){
    int i=view_slot(k);view->sent[i]=NULL;current[i]=view->mon[i];
    const bv_mon *m=&view->mon[i];
    seen[k]=(seen_t){m->species,m->form,m->hp,m->status,!view->present[i],view->present[i],!m->hidden,m->substitute,m->max_hp,m->boss_segment_index,m->terastallized,m->fusion_species,m->fusion_form};
  }
  enum { SENT_MAX = 16 };
  static bv_mon sent[SENT_MAX];
  int n_sent = 0;
#define PUT(...)                                    \
  do {                                              \
    if (n < max) out[n++] = (bv_event){__VA_ARGS__}; \
  } while (0)

  bool music_pending = false;   /* the final boss's Eternamax music, played once the change's message is read */
  int music_from = 0;
  /* The player's lone Pokemon goes to the centre (and its info box becomes the single battle's) when the turn is over, not at the faint
   * that left it alone (lorenzo, 2026-11-15; upstream moves it at once, right after the FaintPhase). A partner coming back before the
   * turn ends cancels it, and the way back to two columns is not held. */
  bool shown_centred = view->centred, centre_at_end = false;
  for (int i = 0; i < n_events; i++) {
    const pr_event* ev = &events[i];
    int b = ev->battler;
    if (music_pending && i > music_from && events[i - 1].type == PR_EV_TEXT) {
      PUT(.type = BEV_MUSIC, .battler = -1, .a = 1);
      music_pending = false;
    }
    if(ev->type==PR_EV_FIELD_SWAP){
      bool already=current[0].identity_known&&ev->field[0].pokemon_id_known&&current[0].pokemon_id==ev->field[0].pokemon_id;
      if(!already){
      seen_t seen_tmp=seen[0];seen[0]=seen[1];seen[1]=seen_tmp;
      bv_mon tmp=current[0];current[0]=current[2];current[2]=tmp;
      PUT(.type=BEV_FIELD_SWAP,.battler=1,.target=0);
      }
      for(int k=0;k<2;k++)view->sent[view_slot(k)]=be_switched_in((const pr_pokemon*const*)bt->party[0],bt->n_party[0],bt->field[k],&ev->field[k]);
    }
    bool single = b>=0&&b<4; /* all four native battler slots */
    /* In the air or underground: the snapshot after this event says whether the Pokemon is still in
     * sight, and the change came before the event (the tag goes at MOVE_EFFECT, before the hit's
     * animation; "X flew up high!" follows the hiding). A switch or a faint changes it their own way. */
    if (ev->type != PR_EV_SWITCH_OUT && ev->type != PR_EV_SWITCH_IN && ev->type != PR_EV_FAINT) {
      for (int k = 0; k < 4; k++) {
        /* a Pokemon sent out later in these events (dragged out by Roar, Whirlwind...) already shows in the
         * snapshots: that is a replacement, not a form change */
        bool replaced = false;
        for (int j = i + 1; j < n_events && !replaced; j++)
          replaced = events[j].type == PR_EV_SWITCH_IN && events[j].battler == k;
        if (!replaced && seen[k].present && !seen[k].fainted && ev->field[k].species && !ev->field[k].fainted) {
          if (ev->field[k].visible != seen[k].visible) {
            PUT(.type = BEV_VISIBLE, .battler = k, .a = ev->field[k].visible);
            seen[k].visible = ev->field[k].visible;
          }
          /* a hit broke one of a boss's shields (Pokemon.damage clears them before the damage is shown) */
          if (ev->field[k].boss_segments && ev->field[k].boss_segment_index < seen[k].shield) {
            PUT(.type = BEV_BOSS_SHIELD, .battler = k, .a = ev->field[k].boss_segment_index);
            seen[k].shield = ev->field[k].boss_segment_index;
            /* Transform and Illusion redraws copy this actor later in the batch. */
            current[view_slot(k)].boss_segment_index = (uint8_t)seen[k].shield;
          }
          /* TeraPhase.end (isTerastallized, then updateInfo) happens after its animation, so the snapshots from the next event on
           * carry it; the battle's end clears it again */
          if (ev->field[k].terastallized != seen[k].tera) {
            PUT(.type = BEV_TERA, .battler = k, .a = ev->field[k].terastallized ? ev->field[k].tera_type : -1);
            seen[k].tera = ev->field[k].terastallized;
            current[view_slot(k)].terastallized = seen[k].tera;
            current[view_slot(k)].tera_type = ev->field[k].tera_type;
          }
          /* the maximum changed (a form with other base stats: Zygarde, Morpeko): the bar's numbers follow */
          if (ev->field[k].max_hp > 0 && ev->field[k].max_hp != seen[k].max_hp) {
            PUT(.type = BEV_MAX_HP, .battler = k, .a = ev->field[k].max_hp);
            seen[k].max_hp = ev->field[k].max_hp;
          }
            /* a Transform or a disguise ending (PR_DEV_ILLUSION) redraws the whole look below, not just the form */
            bool transforming = (ev->type == PR_EV_TRANSFORM || ev->type == PR_EV_ILLUSION_BREAK) && b == k;
            for (int j = i + 1; j < n_events && !transforming; j++)
              transforming = (events[j].type == PR_EV_TRANSFORM || events[j].type == PR_EV_ILLUSION_BREAK) && events[j].battler == k;
            if (!transforming && ev->field[k].species != seen[k].species && (bt->deviations & PR_DEV_ILLUSION) && n_sent < SENT_MAX) {
            /* another species without a Transform: a disguise (it took one at the battle's start) */
            bv_mon* mon = &sent[n_sent++];
            look_of(mon, &current[view_slot(k)], &ev->field[k]);
            mon->illusion=true;
            mon->hp = seen[k].hp; mon->max_hp = seen[k].max_hp; mon->status = seen[k].status;
            PUT(.type = BEV_ILLUSION, .battler = k, .a = 0, .mon = mon);
            seen[k].species = mon->species;
            seen[k].form = mon->form;
            current[view_slot(k)] = *mon;
          } else if (!transforming && (ev->field[k].species != seen[k].species || ev->field[k].form != seen[k].form)) {
            /* initFinalBossPhaseTwo: the music fades out and the first stage's dialogue is read, then the form changes and (at the end of
             * the change's phase) the Eternamax music starts. battle-core leaves these presentation parts to the screen */
            const bool phase_two = k >= 2 && bt->wave_index == 200 && (bt->game_mode == GAME_MODES_CLASSIC || bt->game_mode == GAME_MODES_CHALLENGE) &&
                seen[k].species == SPECIES_ID_ETERNATUS && seen[k].form == 0 && ev->field[k].form > 0;
            if (phase_two && nt + 1 < TXT_MAX) {
              pr_msg first = pr_msg0("battleSpecDialogue:firstStageWin");
              PUT(.type = BEV_MUSIC, .battler = -1, .a = 0);
              be_format_message(&first, g_txt[nt], sizeof g_txt[nt]);
              snprintf(g_txt[nt + 1], sizeof g_txt[nt + 1], "%s", i18n_species_name(SPECIES_ID_ETERNATUS));
              PUT(.type = BEV_DIALOGUE, .battler = k, .a = SPECIES_ID_ETERNATUS, .text = g_txt[nt], .name = g_txt[nt + 1]);
              nt += 2;
              music_pending = true;
              music_from = i;
            }
            /* target 1: QuietFormChangePhase's white tween (the Eternamax change of the final boss) */
            PUT(.type = BEV_FORM_CHANGE, .battler = k, .target = phase_two ? 1 : 0, .a = ev->field[k].species, .b = ev->field[k].form, .c = ev->field[k].gender + 2);
            seen[k].species = ev->field[k].species;
            seen[k].form = ev->field[k].form;
          }
        }
      }
    }
    switch (ev->type) {
      case PR_EV_ILLUSION_BREAK: {
        /* the disguise ends: the real Pokemon's look, name and types, with the Transform sound as breakIllusion plays */
        if (!single || !seen[b].present || n_sent >= SENT_MAX) break;
        bv_mon* mon = &sent[n_sent++];
        look_of(mon, &current[view_slot(b)], &ev->field[b]);
        mon->illusion=false;
        if (ev->field[b].pokemon_id_known) {   /* the real Pokemon is named by its nickname again */
          const char* nick = nickname_of(bt, b >= 2, ev->field[b].pokemon_id);
          if (nick[0]) snprintf(mon->name, sizeof mon->name, "%s", nick);
        }
        mon->hp = seen[b].hp; mon->max_hp = seen[b].max_hp; mon->status = seen[b].status;   /* the bar as the screen has it */
        PUT(.type = BEV_ILLUSION, .battler = b, .a = 1, .mon = mon);
        seen[b].species = mon->species;
        seen[b].form = mon->form;
        current[view_slot(b)] = *mon;
        break;
      }
      case PR_EV_TRANSFORM: {
        if (!single || !seen[b].present || n_sent >= SENT_MAX) break;
        bv_mon* mon = &sent[n_sent++];
        *mon = current[view_slot(b)];
        mon->species = ev->field[b].species;
        mon->form = ev->field[b].form;
        mon->gender = ev->transform.gender;
        mon->female = mon->gender == 1;
        mon->sprite_scale = ev->transform.sprite_scale;
        mon->hp = ev->field[b].hp;
        mon->max_hp = ev->field[b].max_hp;
        mon->status = ev->field[b].status;
        mon->substitute = ev->field[b].substitute;
        mon->hidden = !ev->field[b].visible;
        mon->n_types = ev->transform.n_types;
        for (int k = 0; k < 3; k++) mon->types[k] = ev->transform.types[k];
        mon->n_moves = ev->transform.n_moves;
        for (int k = 0; k < 4; k++) {
          mon->moves[k] = ev->transform.moves[k];
          mon->pp_max[k] = ev->transform.pp_max[k];
          mon->pp_left[k] = ev->transform.pp_left[k];
        }
        memcpy(mon->stat_stages, ev->transform.stat_stages, sizeof mon->stat_stages);
        PUT(.type = BEV_TRANSFORM, .battler = b, .a = ev->value, .mon = mon);
        seen[b].species = mon->species;
        seen[b].form = mon->form;
        current[view_slot(b)] = *mon;
        break;
      }
      case PR_EV_DIALOGUE:
        if (!ev->msg.key || nt + 1 >= TXT_MAX) break;
        be_format_message(&ev->msg, g_txt[nt], sizeof g_txt[nt]);
        /* Freeze the base species name too: later events can change forms,
         * replace the field slot, or reuse the localization scratch buffer. */
        snprintf(g_txt[nt + 1], sizeof g_txt[nt + 1], "%s", i18n_species_name(ev->id));
        PUT(.type = BEV_DIALOGUE, .battler = b, .a = ev->id, .text = g_txt[nt], .name = g_txt[nt + 1]);
        nt += 2;
        break;
      case PR_EV_TEXT:
        if (!ev->msg.key || nt >= TXT_MAX) break;
        be_format_message(&ev->msg,g_txt[nt],sizeof g_txt[nt]);
        if (i + 1 < n_events && events[i + 1].type == PR_EV_SWITCH_IN && events[i + 1].battler >= 0 &&
            events[i + 1].battler < 2) {
          /* "Go! X!": SwitchSummonPhase shows it while the ball is thrown, so the summon shows it */
          go_text = g_txt[nt++];
          break;
        }
        /* value = callbackDelay, id = prompt (0 = upstream's defaults: an encounter's boss line is queueEncounterMessage's, which waits) */
        PUT(.type = BEV_MESSAGE, .battler = -1, .text = g_txt[nt], .a = ev->value, .prompt = ev->id == 1 || me_line_waits(ev->msg.key));
        nt++;
        break;
      case PR_EV_SHINY_SPARKLE:
        if(single&&seen[b].present)PUT(.type=BEV_SHINY_SPARKLE,.battler=b);
        break;
      case PR_EV_DOUBLE_START:
        /* the final boss' second phase: the player's side goes to two columns before the ally is sent out */
        PUT(.type=BEV_DOUBLES,.battler=-1);
        break;
      case PR_EV_FIELD_CENTER:
        if (ev->id == 1) {
          /* SummonPhase.summon's own position, before the send-out: at once (the Pokemon is not there yet) and not held */
          centre_at_end = false;
          if ((ev->value != 0) != shown_centred) {
            PUT(.type = BEV_PLAYER_CENTRE, .battler = -1, .a = ev->value != 0, .b = 1);
            shown_centred = ev->value != 0;
          }
        } else if (ev->value) {
          if (!shown_centred) centre_at_end = true;   /* held until the events end */
        } else {
          centre_at_end = false;
          if (shown_centred) {
            PUT(.type = BEV_PLAYER_CENTRE, .battler = -1, .a = 0);
            shown_centred = false;
          }
        }
        break;
      case PR_EV_MOVE_ANIM:
      case PR_EV_CHARGE_ANIM:
      case PR_EV_COMMON_ANIM:
        /* (a weather or terrain animation on a Pokemon that has just fainted has nobody to play on) */
        if (single && seen[b].present)
          PUT(.type = BEV_MOVE_ANIM, .battler = b, .target = ev->target, .a = ev->id,
              .b = ev->type == PR_EV_MOVE_ANIM ? BA_MOVE : ev->type == PR_EV_CHARGE_ANIM ? BA_CHARGE : BA_COMMON);
        /* TeraPhase plays the TERASTALLIZE animation and only then sets isTerastallized, so this event's own snapshot still shows
         * false: the icon comes with the end of the animation */
        if (single && seen[b].present && ev->type == PR_EV_COMMON_ANIM && ev->id == COMMON_ANIM_TERASTALLIZE && !seen[b].tera) {
          PUT(.type = BEV_TERA, .battler = b, .a = ev->field[b].tera_type);
          seen[b].tera = true;
          current[view_slot(b)].terastallized = true;
          current[view_slot(b)].tera_type = ev->field[b].tera_type;
        }
        break;
      case PR_EV_DAMAGE:
        if (!single || !seen[b].present) break;
        PUT(.type = BEV_DAMAGE, .battler = b, .a = ev->field[b].hp, .b = ev->id);
        seen[b].hp = ev->field[b].hp;
        break;
      case PR_EV_HP:
        if (!single) break;
        PUT(.type = BEV_HEAL, .battler = b, .a = ev->field[b].hp);
        seen[b].hp = ev->field[b].hp;
        break;
      case PR_EV_STAT_STAGES:
        if (!single) break;
        for (int s = STAT_ATK; s <= STAT_EVA; s++)
          /* the stages the stat really moved (Fell Stinger +3, Swords Dance +2), not just the direction */
          if (ev->value & (1 << s) && ev->stat_stages_applied[s - 1])
            PUT(.type = BEV_STAT_STAGES, .battler = b, .a = s, .b = ev->stat_stages_applied[s - 1]);
        break;
      case PR_EV_ABILITY_SHOW:
        if(single){
          const char *name=current[view_slot(b)].name;
          if(!*name||current[view_slot(b)].species!=ev->field[b].species)name=i18n_species_name(ev->field[b].species);
          /* An ability can react after its owner fled or was recalled. Capture
           * the actor now; showing this overlay must not put its sprite back. */
          if(i<PR_MAX_EVENTS&&ev->field[b].species>0){
            snprintf(ability_actor_names[i],sizeof ability_actor_names[i],"%s",name);
            PUT(.type=BEV_ABILITY,.battler=b,.a=ev->id,.b=ev->value,.text=ability_actor_names[i]);
          }else PUT(.type=BEV_ABILITY,.battler=b,.a=ev->id,.b=ev->value);
        }
        break;
      case PR_EV_MADE_IN_HEAVEN:
        PUT(.type = BEV_HEAVEN, .battler = b, .a = ev->value);
        break;
      case PR_EV_THE_WORLD:
        if (ev->value != 2) { PUT(.type = BEV_WORLD, .battler = b, .a = ev->value); break; }
        /* a player's Pokemon that chose a move, in DIO's stopped time (lorenzo's JoJo content; the line is ours) */
        if (b < 0 || b > 3 || nt >= TXT_MAX) break;
        {
          const char *name = current[view_slot(b)].name;
          if (!*name) name = i18n_species_name(ev->field[b].species);
          snprintf(g_txt[nt], sizeof g_txt[nt], "%s is frozen in time and can't move!", name);
          PUT(.type = BEV_MESSAGE, .battler = -1, .text = g_txt[nt]);
          nt++;
        }
        break;
      case PR_EV_OVER_HEAVEN:   /* DIO Over Heaven (lorenzo's JoJo content): battle_view says his line and goes to two foe columns */
        PUT(.type = BEV_OVER_HEAVEN, .battler = b);
        break;
      case PR_EV_PERFECT_BEING:   /* Kars (lorenzo's JoJo content); battle_view words the lines */
        if (ev->value >= 1 && ev->value <= 3) PUT(.type = BEV_PERFECT, .battler = b, .a = ev->value);
        break;
      case PR_EV_FAINT:
        if (!single || seen[b].fainted) break;
        /* the damage that made it faint isn't always an event of its own (Disguise busting): drain the bar */
        if (seen[b].hp > 0) {
          PUT(.type = BEV_DAMAGE, .battler = b, .a = 0, .b = HIT_RESULT_INDIRECT);
          seen[b].hp = 0;
        }
        PUT(.type = BEV_FAINT, .battler = b);
        seen[b].fainted = true;
        seen[b].present = false;
        break;
      case PR_EV_SWITCH_OUT:
        if (!single || !seen[b].present) break;
        /* A damaging forced exit applies leaveField before the move's DAMAGE
         * event. Drain its already-updated HP before withdrawing the sprite. */
        if(ev->field[b].hp<seen[b].hp){PUT(.type=BEV_DAMAGE,.battler=b,.a=ev->field[b].hp,.b=HIT_RESULT_INDIRECT);seen[b].hp=ev->field[b].hp;}
        PUT(.type = BEV_WITHDRAW, .battler = b);
        seen[b].present = false;
        break;
      case PR_EV_SWITCH_IN: {
        if (!single) break;
        const int side = b >= 2;
        /* value is the field slot; the Pokemon is found from the snapshot (species, form, max HP), as the
         * party may have been reordered by later switches in the same batch */
        /* (once the battle is over, the run keeps the enemy's party itself) */
        const pr_pokemon* const* party = (const pr_pokemon* const*)bt->party[side];
        int n_party = bt->n_party[side];
        if (side && !n_party && view->enemy_party) {
          party = view->enemy_party;
          n_party = view->n_enemy_party;
        }
        /* (a turn can send out two Pokemon on one side: a switch and then a drag-out; each keeps its own data) */
        bv_mon* sm = &sent[n_sent++ % SENT_MAX];
        const pr_pokemon* p = be_switched_in(party, n_party, bt->field[b], &ev->field[b]);
        /* the enemy of the wave that ended in these events is gone from bt and the run (the next wave's has taken its place): by its id */
        if (!p && side && ev->field[b].pokemon_id_known && view->earlier_enemy_party)
          p = be_switched_in(view->earlier_enemy_party, view->n_earlier_enemy_party, NULL, &ev->field[b]);
        view->sent[view_slot(b)] = p;
        if (p) {
          be_mon(bt, p, &(*sm));
          if (!side && view->exp_ratio) (*sm).exp_ratio = view->exp_ratio(p);
          if (!side && view->level_of) (*sm).level = view->level_of(p);
          if ((*sm).species != ev->field[b].species || (*sm).form != ev->field[b].form) {
            /* it changed after being sent out (the events that follow show that): send it out as it was */
            (*sm).pokemon_id=ev->field[b].pokemon_id;(*sm).identity_known=ev->field[b].pokemon_id_known;
          (*sm).species = ev->field[b].species;
            (*sm).form = ev->field[b].form;
            if (!(p->nickname[0] && !pr_shows_illusion(bt, p))) snprintf((*sm).name, sizeof (*sm).name, "%s", i18n_species_name(ev->field[b].species));   /* a nickname stays through a form change */
          }
        } else {
          memset(&(*sm), 0, sizeof (*sm));
          (*sm).pokemon_id=ev->field[b].pokemon_id;(*sm).identity_known=ev->field[b].pokemon_id_known;
          (*sm).species = ev->field[b].species;
          (*sm).form = ev->field[b].form;
          snprintf((*sm).name, sizeof (*sm).name, "%s", i18n_species_name(ev->field[b].species));
          (*sm).level = 1;
          (*sm).gender = -1;
          view->not_found++;
        }
        (*sm).hp = ev->field[b].hp;
        if (ev->field[b].max_hp > 0) (*sm).max_hp = ev->field[b].max_hp;
        (*sm).status = ev->field[b].status;
        (*sm).boss_segments = ev->field[b].boss_segments;
        (*sm).boss_segment_index = ev->field[b].boss_segment_index;
        (*sm).gender = ev->field[b].gender;
        (*sm).female = (*sm).gender == 1;
        (*sm).variant = ev->field[b].variant;
        (*sm).sprite_scale = ev->field[b].sprite_scale;
        (*sm).terastallized = ev->field[b].terastallized;   /* sent out already Terastallized (it stays so until the battle ends) */
        (*sm).tera_type = ev->field[b].tera_type;
        (*sm).n_types = ev->field[b].n_types;
        for (int k = 0; k < 3; k++) (*sm).types[k] = ev->field[b].types[k];
        current[view_slot(b)] = *sm;
        /* a Pokemon dragged out (Roar, Whirlwind, Dragon Tail) has no SWITCH_OUT: the one on the field leaves */
        if (seen[b].present) PUT(.type = BEV_WITHDRAW, .battler = b);
        PUT(.type = BEV_SUMMON, .battler = b, .mon = &(*sm), .text = go_text);
        go_text = NULL;
        seen[b] = (seen_t){ev->field[b].species, ev->field[b].form, ev->field[b].hp, ev->field[b].status, false, true, true, ev->field[b].substitute, sm->max_hp, sm->boss_segment_index, ev->field[b].terastallized, sm->fusion_species, sm->fusion_form};
        break;
      }
      case PR_EV_POKEMON_ANIM:
        /* the Substitute doll's animations (Commander's aren't drawn yet) */
        if (single && ev->id <= POKEMON_ANIM_TYPE_SUBSTITUTE_REMOVE) {
          PUT(.type = BEV_POKEMON_ANIM, .battler = b, .a = ev->id);
          seen[b].substitute = ev->id != POKEMON_ANIM_TYPE_SUBSTITUTE_REMOVE;
        }
        break;
      default: /* ABILITY_HIDE: not drawn yet */
        break;
    }
    /* status icons follow the snapshot */
    for (int k = 0; k < 4; k++)
      if (seen[k].present && ev->field[k].species && ev->field[k].status != seen[k].status) {
        PUT(.type = BEV_STATUS, .battler = k, .a = ev->field[k].status);
        seen[k].status = ev->field[k].status;
      }
  }

  /* catch up on what the events didn't show, from the battle as it stands once the events have
   * happened (not when the run went on after them: a victory, the experience, the next wave) */
  for (int k = 0; k < 4 && settled; k++) {
    const pr_pokemon* p = bt->field[k];
    if (!p || !seen[k].present) continue;
    if (p->hp > 0 && p->stats[STAT_HP] > 0 && p->stats[STAT_HP] != seen[k].max_hp) PUT(.type = BEV_MAX_HP, .battler = k, .a = p->stats[STAT_HP]);
    if (p->boss_segments && p->boss_segment_index < seen[k].shield) {
      PUT(.type = BEV_BOSS_SHIELD, .battler = k, .a = p->boss_segment_index);
      seen[k].shield = p->boss_segment_index;
      current[view_slot(k)].boss_segment_index = (uint8_t)seen[k].shield;
    }
    if (p->hp < seen[k].hp) PUT(.type = BEV_DAMAGE, .battler = k, .a = p->hp, .b = HIT_RESULT_INDIRECT);
    else if (p->hp > seen[k].hp) PUT(.type = BEV_HEAL, .battler = k, .a = p->hp);
    if (p->status != seen[k].status) PUT(.type = BEV_STATUS, .battler = k, .a = p->status);
    /* A party-choice pause may hand control back before FaintPhase. The final
     * boss must stay visible for its pending dialogue (or first-form faint
     * cancellation); its explicit FAINT event owns the eventual disappearance. */
    bool final_boss_pending = k >= 2 && p->on_field && bt->wave_index == 200 &&
        (bt->game_mode == GAME_MODES_CLASSIC || bt->game_mode == GAME_MODES_CHALLENGE);
    if (p->hp <= 0 && !seen[k].fainted && !final_boss_pending) {
      /* The faint the screen shows now is the faint it has shown: when a pause (a Wimp Out switch prompt) comes between the
       * killing hit and battle-core's FAINT event, that event arrives in the next batch and must find the Pokemon gone */
      PUT(.type = BEV_FAINT, .battler = k);
      seen[k].fainted = true;
      seen[k].present = false;
    }
    /* a doll gone without its animation (SubstituteTag.onRemove while the Pokemon was in focus) */
    if (seen[k].substitute && !pr_get_battler_tag(p, BATTLER_TAG_TYPE_SUBSTITUTE))
      PUT(.type = BEV_POKEMON_ANIM, .battler = k, .a = -1);
    const pr_form* form = pr_shown_form(bt, p);
    if (p->hp > 0 && form->species != seen[k].species && (bt->deviations & PR_DEV_ILLUSION) && n_sent < SENT_MAX) {
      /* another species: a disguise started or ended (PR_DEV_ILLUSION), the whole look follows */
      bv_mon* mon = &sent[n_sent++];
      bv_mon live;
      be_mon(bt, p, &live);
      *mon = current[view_slot(k)];
      mon->species = live.species; mon->form = live.form; mon->gender = live.gender; mon->female = live.female;
      mon->sprite_scale = live.sprite_scale; mon->n_types = live.n_types;
      memcpy(mon->types, live.types, sizeof mon->types);
      memcpy(mon->name, live.name, sizeof mon->name);
      mon->hp = seen[k].hp; mon->max_hp = seen[k].max_hp; mon->status = seen[k].status;   /* the bar as the screen has it */
      PUT(.type = BEV_ILLUSION, .battler = k, .a = 0, .mon = mon);
      seen[k].species = form->species;
      seen[k].form = form->form_index;
    } else if (p->hp > 0 && (form->species != seen[k].species || form->form_index != seen[k].form)) {
      {
        bv_mon live;
        be_mon(bt, p, &live);
        PUT(.type = BEV_FORM_CHANGE, .battler = k, .a = form->species, .b = form->form_index, .c = live.gender + 2);   /* the look it shows: a disguise's gender too */
      }
      seen[k].species = form->species;
      seen[k].form = form->form_index;
    }
    /* The second Pokemon of a fusion changed form (PR_DEV_FUSION_ABILITIES: Schooling, Forecast, Zen Mode, Shields Down... land on
     * fusion_form): the snapshots in the events hold the first Pokemon's species and form only, so no event told the screen. It hears of it
     * here, with the look the Pokemon has now (the colours of the second one's form, and Infinite Fusion's picture of the pair only while both
     * are in their first form). Only the same second Pokemon in another form: a disguise (PR_DEV_ILLUSION) or an evolution is not this. */
    if (p->hp > 0 && p->fusion_species && !pr_shows_illusion(bt, p) && n_sent < SENT_MAX) {
      bv_mon live;
      be_mon(bt, p, &live);
      if (live.fusion_species && live.fusion_species == seen[k].fusion_species && live.fusion_form != seen[k].fusion_form) {
        bv_mon* mon = &sent[n_sent++];
        *mon = current[view_slot(k)];
        mon->species = live.species; mon->form = live.form;
        mon->gender = live.gender; mon->female = live.female;
        mon->fusion_form = live.fusion_form;
        mon->n_types = live.n_types;
        memcpy(mon->types, live.types, sizeof mon->types);
        mon->sprite_scale = live.sprite_scale;
        mon->max_hp = seen[k].max_hp;   /* the bar as the screen has it (a changed maximum is its own event above) */
        mon->hp = seen[k].hp;
        mon->status = seen[k].status;
        PUT(.type = BEV_FORM_CHANGE, .battler = k, .a = mon->species, .b = mon->form, .c = mon->gender + 2, .mon = mon);
        seen[k].fusion_form = live.fusion_form;
        current[view_slot(k)] = *mon;
      }
    }
  }
  if (centre_at_end && !shown_centred) {
    PUT(.type = BEV_PLAYER_CENTRE, .battler = -1, .a = 1);
    shown_centred = true;
  }
  view->centred = shown_centred;
  if (music_pending) PUT(.type = BEV_MUSIC, .battler = -1, .a = 1);
#undef PUT
  for(int k=0;k<4;k++)view->present[view_slot(k)]=seen[k].present;
  return n;
}

int be_convert(const pr_battle* bt, const pr_engine* e, const bv_mon* shown_player, const bv_mon* shown_enemy,
               bv_event* out, int max) {
  be_view view = {{*shown_player, *shown_enemy}, {true, true}, NULL, 0};
  return be_convert_events(bt, e->events, e->n_events, true, &view, out, max);
}

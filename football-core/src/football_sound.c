#include "football_sound.h"
#include <math.h>
#include <string.h>
/* Read-only: nothing here writes to the match. Sounds come from three kinds of change between two looks:
 *  - state edges: the snap (SET to PLAY), the ball leaving a hand or a foot (flying turns on), the end of the match;
 *  - new fx records (the engine already stamps every tackle, sack, catch, ... with the step it happened on, so a record is
 *    new when its slot holds another kind or step than last look; the ring is cleared with the next play);
 *  - a new dead ball (`snaps` counts them): what the rules and the event say it was. */
static bool home_actor(unsigned actor){return actor<11;}
/* A recording has one length, so a pass is told by which of three it is nearest: the engine's passes fly 0.25 to 1.33 s (median 0.70, measured over
 * 1,212 passes of every pass play), and the sounds are rendered for 0.45, 0.75 and 1.1 s. */
static FootballSound throw_sound(float flight_time){return flight_time<.6f?FB_SND_THROW_SHORT:flight_time<.9f?FB_SND_THROW:FB_SND_THROW_LONG;}
void football_sound_reset(FootballSoundWatch *w,const FootballLive *m)
{
    if(!w)return;
    memset(w,0,sizeof *w);
    if(!m)return;
    w->seen=true;w->flying=m->flying;w->ended=m->phase==FB_LIVE_END;
    w->phase=(uint8_t)m->phase;w->offense=m->rules.offense;w->quarter=m->rules.quarter;w->snaps=m->snaps;
    w->score[0]=m->rules.score[0];w->score[1]=m->rules.score[1];
    for(unsigned i=0;i<FB_FX_COUNT;++i){w->fx_kind[i]=m->fx[i].kind;w->fx_step[i]=m->fx[i].step;}
}
/* The crowd answers with a cheer, an "oooh" or an "aww", and (as in his game's crowd) not twice in a row: a kind that just sounded is quiet for 1.1 s
 * (cheers) or 0.8 s (the others) of match time. A big cheer and the end of the game are always heard. Returns whether it was told. */
enum { CHEER_KIND,OOH_KIND,AWW_KIND };
static bool crowd_kind_free(const FootballSoundWatch *w,unsigned kind,uint32_t step)
{
    unsigned window=kind==CHEER_KIND?66:48; /* match steps are 1/60 s */
    return !w->react_at[kind] || step<w->react_at[kind]-1 || step-(w->react_at[kind]-1)>=window;
}
/* The match step a new dead ball happened on, however late the frame that sees it: the engine counts the dead ball's time from zero (dead_time) while
 * its steps go on, so a frame of 100 ms and one of 17 ms tell the same step, and the crowd's hush of 1.1 s ends at the same moment of the match. */
static uint32_t dead_step(const FootballLive *m)
{
    uint32_t back=m->phase==FB_LIVE_DEAD?(uint32_t)lroundf(m->dead_time*60.0f):0;
    return m->steps>=back?m->steps-back:0;
}
static FootballSound fx_sound(const FootballFx *f,FootballSound *then)
{
    *then=FB_SND_NONE;
    switch(f->kind){
    case FB_FX_JUKE:return FB_SND_JUKE;
    case FB_FX_DIVE:return FB_SND_DIVE;
    case FB_FX_TACKLE:return FB_SND_TACKLE;
    case FB_FX_SACK:return FB_SND_SACK;
    case FB_FX_FUMBLE:return FB_SND_FUMBLE;
    case FB_FX_CATCH:return FB_SND_CATCH;
    case FB_FX_INCOMPLETE:return FB_SND_INCOMPLETE;
    case FB_FX_INTERCEPTION:*then=home_actor(f->actor)?FB_SND_TURNOVER_GAIN:FB_SND_TURNOVER_LOSS;return FB_SND_INTERCEPTION;
    case FB_FX_TOUCHDOWN:return home_actor(f->actor)?FB_SND_TOUCHDOWN_FOR:FB_SND_TOUCHDOWN_AGAINST;
    default:return FB_SND_NONE;
    }
}
unsigned football_sound_scan(FootballSoundWatch *w,const FootballLive *m,FootballSound out[FB_SOUND_MAX])
{
    if(!w || !m || !out)return 0;
    if(!w->seen){football_sound_reset(w,m);return 0;}
    unsigned n=0;
#define PUSH(s) do{if(n<FB_SOUND_MAX && (s)!=FB_SND_NONE)out[n++]=(s);}while(0)
    /* The crowd's reaction to a moment, when its kind is not still sounding: CROWD_KIND for the kind, the sound(s) it makes. */
#define REACT(kind,step,s) do{if(crowd_kind_free(w,kind,step)){w->react_at[kind]=(step)+1;PUSH(s);}}while(0)
#define BIG_CHEER(step) do{w->react_at[CHEER_KIND]=(step)+1;PUSH(FB_SND_CROWD_CHEER_BIG);PUSH(FB_SND_CROWD_CHEER_LOW);}while(0)
    /* The snap of a scrimmage play (a kick makes its own sound when the ball leaves the foot). */
    if(w->phase!=FB_LIVE_PLAY && m->phase==FB_LIVE_PLAY && !m->special && !m->turnover)PUSH(FB_SND_SNAP);
    /* The ball leaves the passer's hand or the kicker's foot. */
    if(!w->flying && m->flying){
        switch(m->special){
        case FB_SPECIAL_NONE:PUSH(throw_sound(m->flight_time));break;
        case FB_SPECIAL_PUNT:PUSH(FB_SND_PUNT);break;
        case FB_SPECIAL_KICKOFF:PUSH(FB_SND_KICKOFF);break;
        default:PUSH(FB_SND_KICK);break; /* a field goal or an extra point */
        }
    }
    /* New fx records, oldest first (ring order breaks a tie within one step). */
    unsigned fresh[FB_FX_COUNT],count=0;
    for(unsigned i=0;i<FB_FX_COUNT;++i){
        if(m->fx[i].kind && (m->fx[i].kind!=w->fx_kind[i] || m->fx[i].step!=w->fx_step[i]))fresh[count++]=i;
        w->fx_kind[i]=m->fx[i].kind;w->fx_step[i]=m->fx[i].step;
    }
    for(unsigned a=1;a<count;++a){unsigned v=fresh[a],b=a;while(b>0 && m->fx[fresh[b-1]].step>m->fx[v].step){fresh[b]=fresh[b-1];--b;}fresh[b]=v;}
    for(unsigned i=0;i<count;++i){
        const FootballFx *f=&m->fx[fresh[i]];FootballSound then;FootballSound s=fx_sound(f,&then);PUSH(s);PUSH(then);
        /* The crowd's part, told for the human's side: the touchdown for it, a sack it made or took, a pass that fell short (its own, or one it
         * broke up), a ball on the ground. */
        switch(f->kind){
        case FB_FX_TOUCHDOWN:if(home_actor(f->actor))BIG_CHEER(f->step);break;
        case FB_FX_SACK:if(home_actor(f->actor))REACT(CHEER_KIND,f->step,FB_SND_CROWD_CHEER);else REACT(AWW_KIND,f->step,FB_SND_CROWD_AWW);break;
        case FB_FX_INCOMPLETE:if(home_actor(f->actor))REACT(OOH_KIND,f->step,FB_SND_CROWD_OOH);else REACT(CHEER_KIND,f->step,FB_SND_CROWD_CHEER);break;
        case FB_FX_FUMBLE:REACT(OOH_KIND,f->step,FB_SND_CROWD_OOH);break;
        default:break;
        }
    }
    /* A new dead ball. */
    if(m->snaps!=w->snaps){
        const FootballRuleEvents *last=&m->rules.last;
        bool gain_home=m->rules.score[FB_HOME]>w->score[FB_HOME],gain_away=m->rules.score[FB_AWAY]>w->score[FB_AWAY];
        uint32_t at=dead_step(m);
        switch(m->event){
        case FB_EVENT_FIELD_GOAL:case FB_EVENT_EXTRA_POINT:case FB_EVENT_TWO_POINT:case FB_EVENT_SAFETY:
            PUSH(gain_home?FB_SND_SCORE_FOR:gain_away?FB_SND_SCORE_AGAINST:FB_SND_NONE);if(gain_home)REACT(CHEER_KIND,at,FB_SND_CROWD_CHEER);break;
        case FB_EVENT_FIELD_GOAL_MISSED:case FB_EVENT_EXTRA_POINT_MISSED:case FB_EVENT_TWO_POINT_FAILED:PUSH(FB_SND_NO_GOOD);REACT(OOH_KIND,at,FB_SND_CROWD_OOH);break;
        case FB_EVENT_BLOCKED:PUSH(FB_SND_BLOCKED);break;
        case FB_EVENT_MUFF:PUSH(FB_SND_MUFF);REACT(OOH_KIND,at,FB_SND_CROWD_OOH);break;
        case FB_EVENT_FAIR_CATCH:PUSH(FB_SND_CATCH);break;
        default:break;
        }
        /* A first down for the human; a ball lost on downs or to a fumble, told by who has it now. */
        if(m->event==FB_EVENT_NONE && last->first_down && m->rules.offense==FB_HOME){PUSH(FB_SND_FIRST_DOWN);REACT(CHEER_KIND,at,FB_SND_CROWD_CHEER);}
        if((m->event==FB_EVENT_NONE || m->event==FB_EVENT_FUMBLE) && last->turnover)PUSH(m->rules.offense==FB_HOME?FB_SND_TURNOVER_GAIN:FB_SND_TURNOVER_LOSS);
        if(last->quarter_end && !m->rules.finished)PUSH(FB_SND_PERIOD_END);
    }
    /* The final whistle, once. */
    if(m->phase==FB_LIVE_END && !w->ended){
        bool won=m->rules.winner==FB_HOME;PUSH(won?FB_SND_WIN:FB_SND_LOSS);
        if(won)BIG_CHEER(m->steps);else{w->react_at[AWW_KIND]=m->steps+1;PUSH(FB_SND_CROWD_AWW);}
        w->ended=true;
    }
#undef BIG_CHEER
#undef REACT
#undef PUSH
    w->flying=m->flying;w->phase=(uint8_t)m->phase;w->offense=m->rules.offense;w->quarter=m->rules.quarter;w->snaps=m->snaps;
    w->score[0]=m->rules.score[0];w->score[1]=m->rules.score[1];
    return n;
}
/* own: lorenzo's sound (sd-builder/extra-audio/se/football/<name>.wav, packed by the SD builder as audio/se/football/<name>); upstream: the pack's
 * sound each one used before he had his own, still played when the card was built without them. A sound with no recipe of his yet has no own. */
typedef struct{const char *own,*upstream;float volume,rate_lo,rate_hi;}SoundKeys; /* volume and rate bounds: 0 = 1.0 */
/* The crowd's levels. His bank's samples are normalized to about 0.85, and his game plays a reaction at (react volume) x 0.5 for a cheer or 0.42 for an
 * ooh or aww, through a master gain of 0.74; every football sound here gets the same +6 dB (x2.0) his mixer lacks, so a sample is played at his volume x
 * 1.48. His mixer also has a limiter and the console's DSP has none: his horn or whistle and a big cheer together would add up past full scale, so a
 * crowd sound is played at 0.6 of that (a peak of the loudest pair, measured on the files, stays near 1.0 where it would be 1.4). One number to change
 * if the crowd turns out too quiet or too loud on a console. */
#define CROWD_HEADROOM 0.6f
#define CROWD(his_volume) ((his_volume)*1.48f*CROWD_HEADROOM)
#define CHEER_SMALL CROWD(0.3f)  /* his react("cheer", 0.6): the plays that are good news but not big (mine: 0.6) */
#define CHEER_BIG CROWD(0.5f)    /* his react("cheer", 1.0), the "big" cheer; the deeper one under it is 0.7 of it, at rate 0.86..0.94 (his) */
#define CHEER_LOW CROWD(0.35f)
#define OOH_AWW CROWD(0.42f)     /* his react("ooh" or "aww", 1.0) */
static const SoundKeys KEYS[FB_SND_COUNT]={
    [FB_SND_SNAP]={"se/football/snap","se/hit_weak"},
    [FB_SND_THROW_SHORT]={"se/football/throw_short","se/pb_throw"},
    [FB_SND_THROW]={"se/football/throw_medium","se/pb_throw"},
    [FB_SND_THROW_LONG]={"se/football/throw_long","se/pb_throw"},
    [FB_SND_KICK]={"se/football/kick_field_goal","se/hit_strong"},
    [FB_SND_PUNT]={"se/football/kick_punt","se/hit_strong"},
    [FB_SND_KICKOFF]={"se/football/kick_off","se/hit_strong"},
    [FB_SND_CATCH]={"se/football/catch","se/pb_catch"},
    [FB_SND_INCOMPLETE]={"se/football/incomplete","se/pb_bounce_1"},
    [FB_SND_JUKE]={"se/football/juke","se/pb_move"},
    [FB_SND_DIVE]={"se/football/dive","se/pb_move"},
    [FB_SND_TACKLE]={"se/football/tackle","se/hit"},
    [FB_SND_SACK]={"se/football/hit_big","se/hit_strong"},
    [FB_SND_FUMBLE]={"se/football/loose_ball","se/hit_strong"},
    [FB_SND_INTERCEPTION]={"se/football/interception","se/pb_lock"},
    [FB_SND_BLOCKED]={"se/football/hit_big","se/hit_strong"},
    [FB_SND_MUFF]={"se/football/loose_ball","se/pb_bounce_1"},
    /* His stadium: the horn for a touchdown and (lower, shorter) for the end of a quarter, the referee's whistles for the end of the game (each is his
     * recipe over his bank's whistle or horn); the crowd answers with his bank's cheer, ooh and aww. A score against and a turnover are the crowd's
     * "aww" and "cheer" themselves. Which sound goes with which event is the choice of whoever wrote this table, not his. */
    [FB_SND_TOUCHDOWN_FOR]={"se/football/horn","se/level_up_fanfare"},
    [FB_SND_TOUCHDOWN_AGAINST]={"se/football/crowd_aww","se/stat_down",OOH_AWW,.94f,1.06f},
    [FB_SND_SCORE_FOR]={"se/football/score","se/level_up"},
    [FB_SND_SCORE_AGAINST]={"se/football/crowd_aww","se/stat_down",OOH_AWW,.94f,1.06f},
    [FB_SND_NO_GOOD]={"se/football/no_good","ui/error"},
    [FB_SND_FIRST_DOWN]={"se/football/first_down","se/stat_up"},
    [FB_SND_TURNOVER_GAIN]={"se/football/crowd_cheer","se/stat_up",CHEER_BIG,.94f,1.06f},
    [FB_SND_TURNOVER_LOSS]={"se/football/crowd_aww","se/stat_down",OOH_AWW,.94f,1.06f},
    [FB_SND_PERIOD_END]={"se/football/horn_quarter","ui/menu_open"},
    [FB_SND_WIN]={"se/football/whistle_final","se/achv"},
    [FB_SND_LOSS]={"se/football/whistle_final","se/faint"},
    /* the crowd's reactions have nothing upstream to fall back on: a card built without them has no crowd */
    [FB_SND_CROWD_CHEER]={"se/football/crowd_cheer",NULL,CHEER_SMALL,.94f,1.06f},
    [FB_SND_CROWD_CHEER_BIG]={"se/football/crowd_cheer",NULL,CHEER_BIG,.94f,1.06f},
    [FB_SND_CROWD_CHEER_LOW]={"se/football/crowd_cheer",NULL,CHEER_LOW,.86f,.94f},
    [FB_SND_CROWD_OOH]={"se/football/crowd_ooh",NULL,OOH_AWW,.94f,1.06f},
    [FB_SND_CROWD_AWW]={"se/football/crowd_aww",NULL,OOH_AWW,.94f,1.06f},
    [FB_SND_UI_MOVE]={"se/football/ui_move","ui/select"},
    [FB_SND_UI_CHOOSE]={"se/football/ui_choose","ui/select"},
    [FB_SND_UI_BACK]={"se/football/ui_back","ui/select"},
    [FB_SND_UI_ERROR]={"se/football/ui_error","ui/error"},
    [FB_SND_UI_LOCK]={"se/football/ui_lock","ui/select"},
    [FB_SND_UI_PAUSE]={"se/football/ui_pause",NULL},
    [FB_SND_UI_RESUME]={"se/football/ui_resume",NULL},
};
const char *football_sound_key(FootballSound s)
{
    if((unsigned)s>=FB_SND_COUNT)return NULL;
    return KEYS[s].own?KEYS[s].own:KEYS[s].upstream;
}
const char *football_sound_fallback_key(FootballSound s)
{
    if((unsigned)s>=FB_SND_COUNT)return NULL;
    return KEYS[s].own?KEYS[s].upstream:NULL;
}
float football_sound_volume(FootballSound s)
{
    return (unsigned)s<FB_SND_COUNT && KEYS[s].volume>0?KEYS[s].volume:1.0f;
}
float football_sound_rate(FootballSound s,float r)
{
    if((unsigned)s>=FB_SND_COUNT || KEYS[s].rate_lo<=0 || KEYS[s].rate_hi<=0)return 1.0f;
    if(!(r>0))r=0; /* also catches NaN */
    if(r>1)r=1;
    return KEYS[s].rate_lo+(KEYS[s].rate_hi-KEYS[s].rate_lo)*r;
}

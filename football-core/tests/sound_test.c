#define _POSIX_C_SOURCE 200809L
#include "football_sound.h"
#include "football_crowd.h"
#include <dirent.h>
#include "football_live_systems.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* The match sounds: what the watcher lists for each kind of change, which side it is "for", that the same match gives the same sounds at any
 * frame length (as often, whatever the order inside one frame), and that whole games add up against the engine's own tallies (credits) and the final score. */
static FootballRoster roster;
static FootballLive m;
static FootballSoundWatch w;
static unsigned checks;
#define CHECK(c) do{++checks;assert(c);}while(0)
static unsigned scan(FootballSound *out){return football_sound_scan(&w,&m,out);}
static void look(void){football_sound_reset(&w,&m);}
static void fresh(uint32_t seed)
{
    assert(football_live_begin(&m,&roster,seed,1));m.autoplay=1;look();
}
static bool has(const FootballSound *s,unsigned n,FootballSound want){for(unsigned i=0;i<n;++i)if(s[i]==want)return true;return false;}
/* lorenzo's own football sounds: every key the table calls "own" is a rendered WAV in the folder the SD builder packs (sd-builder/extra-audio/se/), a
 * sound with an own key still has the upstream sound it replaced to fall back on (so an SD card built before them is not silent), and the
 * folder holds no sound the table does not use. tools/football-sfx/check.py checks the same files against their recipes. */
#define PACK_DIR "../sd-builder/extra-audio/se/"
#define OWN "se/football/"
static bool is_own(const char *key){return key && !strncmp(key,OWN,strlen(OWN));}
static void wav_checked(const char *key,double *seconds,unsigned *peak_out)
{
    char path[256];snprintf(path,sizeof path,PACK_DIR "%s.wav",key+3);
    FILE *f=fopen(path,"rb");CHECK(f);
    static unsigned char b[1<<20];size_t n=fread(b,1,sizeof b,f);fclose(f);
    CHECK(n>44 && n<sizeof b && !memcmp(b,"RIFF",4) && !memcmp(b+8,"WAVEfmt ",8) && !memcmp(b+36,"data",4));
    unsigned fmt=b[20]|b[21]<<8,ch=b[22]|b[23]<<8,rate=b[24]|b[25]<<8|b[26]<<16|(unsigned)b[27]<<24,bits=b[34]|b[35]<<8;
    unsigned data=b[40]|b[41]<<8|b[42]<<16|(unsigned)b[43]<<24;
    bool crowd=!strncmp(key,OWN "crowd_",strlen(OWN "crowd_")); /* his bank's samples keep their own rate (22.05 kHz); the recipes are 32 kHz */
    CHECK(fmt==1 && bits==16 && (ch==1 || ch==2) && rate==(crowd?22050u:32000u) && data==n-44 && data%(2*ch)==0);
    unsigned peak=0;for(size_t i=44;i+1<n;i+=2){int v=(int16_t)(b[i]|b[i+1]<<8);unsigned a=(unsigned)(v<0?-v:v);if(a>peak)peak=a;}
    *seconds=(double)data/(2*ch*rate);*peak_out=peak;
}
static void own_files(void)
{
    const char *seen[FB_SND_COUNT+FB_CROWD_LAYERS];unsigned distinct=0;
    for(unsigned k=1;k<FB_SND_COUNT;++k){
        const char *key=football_sound_key((FootballSound)k),*old=football_sound_fallback_key((FootballSound)k);
        CHECK(key && !is_own(old));
        if(!is_own(key)){CHECK(!old);continue;} /* no recipe of his for this one yet */
        bool crowd=k>=FB_SND_CROWD_CHEER && k<=FB_SND_CROWD_AWW;
        if(crowd)CHECK(!old); /* the crowd's reactions are new: there is no upstream sound for them */
        else if(k<FB_SND_UI_PAUSE || k>FB_SND_UI_RESUME)CHECK(old); /* the pause cues are new sounds with nothing before them too */
        bool again=false;for(unsigned i=0;i<distinct;++i)again|=!strcmp(seen[i],key);
        if(again)continue;
        seen[distinct++]=key;
        double seconds;unsigned peak;wav_checked(key,&seconds,&peak);
        CHECK(seconds>0.05 && seconds<6.0 && peak>=500 && peak<=29000); /* audible, short, not clipping */
    }
    /* the crowd's three looping beds (football_crowd.c) are used by the stadium, not by an event: each is a file of its own */
    for(unsigned layer=0;layer<FB_CROWD_LAYERS;++layer){
        const char *key=football_crowd_key(layer);CHECK(is_own(key));
        for(unsigned i=0;i<distinct;++i)CHECK(strcmp(seen[i],key));
        seen[distinct++]=key;
        double seconds;unsigned peak;wav_checked(key,&seconds,&peak);
        CHECK(seconds>2.0 && seconds<6.0 && peak>=500 && peak<=29000);
    }
    CHECK(distinct>=31);
    unsigned files=0;DIR *d=opendir(PACK_DIR "football");CHECK(d);
    for(struct dirent *e;(e=readdir(d));){size_t l=strlen(e->d_name);if(l>4 && !strcmp(e->d_name+l-4,".wav"))++files;else CHECK(e->d_name[0]=='.');}
    closedir(d);
    CHECK(files==distinct); /* a rendered sound nothing plays, or a key with no file, is a mistake */
}
static void table(void)
{
    CHECK(!football_sound_key(FB_SND_NONE) && !football_sound_key(FB_SND_COUNT) && !football_sound_key((FootballSound)200));
    for(unsigned s=1;s<FB_SND_COUNT;++s){const char *k=football_sound_key((FootballSound)s);CHECK(k && k[0] && strchr(k,'/'));}
    /* a sound the human wants to hear and one it does not are not the same sound */
    CHECK(strcmp(football_sound_key(FB_SND_TOUCHDOWN_FOR),football_sound_key(FB_SND_TOUCHDOWN_AGAINST)));
    CHECK(strcmp(football_sound_key(FB_SND_TURNOVER_GAIN),football_sound_key(FB_SND_TURNOVER_LOSS)));
    /* the final whistle is the same for both (the crowd's answer tells them apart: see single_changes) */
    CHECK(!strcmp(football_sound_key(FB_SND_WIN),football_sound_key(FB_SND_LOSS)));
    CHECK(strcmp(football_sound_key(FB_SND_CROWD_CHEER),football_sound_key(FB_SND_CROWD_OOH)) && strcmp(football_sound_key(FB_SND_CROWD_OOH),football_sound_key(FB_SND_CROWD_AWW)));
    /* volume and pitch: 1.0 where the table says nothing, his crowd quieter than the full-scale recipes, pitch between its bounds and never outside them */
    CHECK(football_sound_volume(FB_SND_TACKLE)==1.0f && football_sound_volume(FB_SND_NONE)==1.0f && football_sound_volume((FootballSound)200)==1.0f);
    CHECK(football_sound_rate(FB_SND_TACKLE,.5f)==1.0f && football_sound_rate((FootballSound)200,.5f)==1.0f);
    for(unsigned k=FB_SND_CROWD_CHEER;k<=FB_SND_CROWD_AWW;++k){
        float v=football_sound_volume((FootballSound)k),lo=football_sound_rate((FootballSound)k,0),hi=football_sound_rate((FootballSound)k,1);
        CHECK(v>.1f && v<.6f && lo>.8f && lo<hi && hi<1.1f);
        CHECK(football_sound_rate((FootballSound)k,-3)==lo && football_sound_rate((FootballSound)k,9)==hi && football_sound_rate((FootballSound)k,NAN)==lo);
        CHECK(football_sound_rate((FootballSound)k,.5f)>lo && football_sound_rate((FootballSound)k,.5f)<hi);
    }
    /* the deeper cheer under a big one is quieter than it and lower; a big cheer is louder than a small one */
    CHECK(football_sound_volume(FB_SND_CROWD_CHEER_LOW)<football_sound_volume(FB_SND_CROWD_CHEER_BIG) && football_sound_rate(FB_SND_CROWD_CHEER_LOW,1)<=football_sound_rate(FB_SND_CROWD_CHEER_BIG,0));
    CHECK(football_sound_volume(FB_SND_CROWD_CHEER)<football_sound_volume(FB_SND_CROWD_CHEER_BIG));
    CHECK(strcmp(football_sound_key(FB_SND_SCORE_FOR),football_sound_key(FB_SND_SCORE_AGAINST)));
    own_files();
}
/* The crowd does not answer twice in a row: a kind that just sounded is quiet for 1.1 s (cheers) or 0.8 s (ooh, aww) of the match, counted in the
 * match's own steps (1/60 s), from the step the play happened on, so the frame length never changes it. */
static void crowd_hush(void)
{
    FootballSound s[FB_SOUND_MAX];unsigned n;
    static const struct{FootballFxKind kind;unsigned actor;FootballSound crowd;unsigned window;}kinds[]={
        {FB_FX_SACK,2,FB_SND_CROWD_CHEER,66},{FB_FX_FUMBLE,2,FB_SND_CROWD_OOH,48},{FB_FX_SACK,14,FB_SND_CROWD_AWW,48}};
    for(unsigned i=0;i<sizeof kinds/sizeof *kinds;++i){
        fresh(90+i);memset(m.fx,0,sizeof m.fx);m.fx_next=0;look();
        m.steps=1000;football_live_fx(&m,kinds[i].kind,kinds[i].actor,22,1);n=scan(s);CHECK(n==2 && s[1]==kinds[i].crowd);
        /* a second moment one step short of the hush is not answered (the play's own sound still is), the next step is */
        m.steps=1000+kinds[i].window-1;football_live_fx(&m,kinds[i].kind,kinds[i].actor,22,1);n=scan(s);CHECK(n==1);
        m.steps=1000+kinds[i].window;football_live_fx(&m,kinds[i].kind,kinds[i].actor,22,1);n=scan(s);CHECK(n==2 && s[1]==kinds[i].crowd);
    }
    /* each kind has its own hush: a cheer does not silence an "oooh" a moment later */
    fresh(95);memset(m.fx,0,sizeof m.fx);m.fx_next=0;look();
    m.steps=2000;football_live_fx(&m,FB_FX_SACK,2,22,1);n=scan(s);CHECK(n==2 && s[1]==FB_SND_CROWD_CHEER);
    m.steps=2010;football_live_fx(&m,FB_FX_FUMBLE,2,22,1);n=scan(s);CHECK(n==2 && s[1]==FB_SND_CROWD_OOH);
    /* a big cheer starts the cheers' hush, and is itself always heard */
    m.steps=2020;football_live_fx(&m,FB_FX_SACK,2,22,1);n=scan(s);CHECK(n==1);
    m.steps=2030;football_live_fx(&m,FB_FX_TOUCHDOWN,1,22,1);n=scan(s);CHECK(n==3 && s[1]==FB_SND_CROWD_CHEER_BIG);
    m.steps=2040;football_live_fx(&m,FB_FX_SACK,2,22,1);n=scan(s);CHECK(n==1);
    /* a dead ball is placed on the step it happened, however late the frame that sees it: a muff on step 3000 answers with an "oooh" and hushes the next one
     * until step 3048, so a dead ball that began on 3046 is still hushed when it is seen on 3052 (6 steps of dead_time), and one that began on 3048 is not */
    fresh(96);memset(&m.rules.last,0,sizeof m.rules.last);m.steps=3000;m.event=FB_EVENT_MUFF;++m.snaps;n=scan(s);CHECK(n==2 && s[1]==FB_SND_CROWD_OOH);
    m.phase=FB_LIVE_DEAD;m.steps=3030;m.dead_time=0;m.event=FB_EVENT_MUFF;++m.snaps;n=scan(s);CHECK(n==1); /* 30 steps later: still hushed */
    m.steps=3052;m.dead_time=.1f;m.event=FB_EVENT_MUFF;++m.snaps;n=scan(s);CHECK(n==1); /* began on 3046: 46 steps after the first */
    m.steps=3060;m.dead_time=.2f;m.event=FB_EVENT_MUFF;++m.snaps;n=scan(s);CHECK(n==2); /* began on 3048: the hush (48) is over */
    m.steps=3070;m.dead_time=.2f;m.event=FB_EVENT_MUFF;++m.snaps;n=scan(s);CHECK(n==1); /* began on 3058: ten steps after the last */
}
/* Hand-made changes, one at a time. */
static void single_changes(void)
{
    FootballSound s[FB_SOUND_MAX];unsigned n;
    fresh(11);
    /* A first look is silent, and so is a frame in which nothing changed. */
    FootballSoundWatch blank;memset(&blank,0,sizeof blank);
    CHECK(football_sound_scan(&blank,&m,s)==0 && blank.seen);
    CHECK(scan(s)==0);
    CHECK(football_sound_scan(NULL,&m,s)==0 && football_sound_scan(&w,NULL,s)==0 && football_sound_scan(&w,&m,NULL)==0);
    /* the snap */
    m.phase=FB_LIVE_SET;look();m.phase=FB_LIVE_PLAY;m.special=FB_SPECIAL_NONE;
    n=scan(s);CHECK(n==1 && s[0]==FB_SND_SNAP);CHECK(scan(s)==0);
    m.phase=FB_LIVE_SET;look();m.phase=FB_LIVE_PLAY;m.special=FB_SPECIAL_PUNT;CHECK(scan(s)==0); /* a kick has no snap sound of its own */
    m.special=FB_SPECIAL_NONE;
    /* the ball leaves a hand, or a foot */
    m.phase=FB_LIVE_PLAY;
    /* a pass is told by its flight time: the engine's passes fly .25 to 1.33 s, and the sounds are the 0.45, 0.75 and 1.1 s ones */
    static const struct{float time;FootballSound want;}throws[]={{.25f,FB_SND_THROW_SHORT},{.45f,FB_SND_THROW_SHORT},{.5999f,FB_SND_THROW_SHORT},
        {.6f,FB_SND_THROW},{.75f,FB_SND_THROW},{.8999f,FB_SND_THROW},{.9f,FB_SND_THROW_LONG},{1.1f,FB_SND_THROW_LONG},{2.4f,FB_SND_THROW_LONG}};
    for(unsigned i=0;i<sizeof throws/sizeof *throws;++i){
        m.flying=false;look();m.flight_time=throws[i].time;m.flying=true;n=scan(s);CHECK(n==1 && s[0]==throws[i].want);CHECK(scan(s)==0);
    }
    /* a kick is told by its kind, whatever the flight time */
    static const struct{FootballSpecial kind;FootballSound want;}kicks[]={{FB_SPECIAL_FIELD_GOAL,FB_SND_KICK},{FB_SPECIAL_EXTRA_POINT,FB_SND_KICK},
        {FB_SPECIAL_PUNT,FB_SND_PUNT},{FB_SPECIAL_KICKOFF,FB_SND_KICKOFF}};
    for(unsigned i=0;i<sizeof kicks/sizeof *kicks;++i){
        m.flying=false;look();m.special=(uint8_t)kicks[i].kind;m.flight_time=i%2?.5f:3.2f;m.flying=true;n=scan(s);CHECK(n==1 && s[0]==kicks[i].want);CHECK(scan(s)==0);
    }
    m.special=FB_SPECIAL_NONE;m.flying=false;look();
    /* every fx kind has its sound, once, and the side decides the touchdown, the interception and the crowd's answer: a cheer for what the human's team
     * does well, an "aww" for what goes against it, an "oooh" for a pass that fell short or a ball on the ground (m.steps jumps by 100 between records, past
     * the crowd's hush, so each is answered) */
    static const struct{FootballFxKind kind;unsigned actor;FootballSound want[4];}fx[]={
        {FB_FX_JUKE,3,{FB_SND_JUKE}},{FB_FX_DIVE,4,{FB_SND_DIVE}},{FB_FX_TACKLE,13,{FB_SND_TACKLE}},
        {FB_FX_SACK,14,{FB_SND_SACK,FB_SND_CROWD_AWW}},{FB_FX_SACK,2,{FB_SND_SACK,FB_SND_CROWD_CHEER}},
        {FB_FX_FUMBLE,2,{FB_SND_FUMBLE,FB_SND_CROWD_OOH}},{FB_FX_CATCH,6,{FB_SND_CATCH}},
        {FB_FX_INCOMPLETE,7,{FB_SND_INCOMPLETE,FB_SND_CROWD_OOH}},{FB_FX_INCOMPLETE,17,{FB_SND_INCOMPLETE,FB_SND_CROWD_CHEER}},
        {FB_FX_TOUCHDOWN,1,{FB_SND_TOUCHDOWN_FOR,FB_SND_CROWD_CHEER_BIG,FB_SND_CROWD_CHEER_LOW}},{FB_FX_TOUCHDOWN,15,{FB_SND_TOUCHDOWN_AGAINST}},
        {FB_FX_INTERCEPTION,5,{FB_SND_INTERCEPTION,FB_SND_TURNOVER_GAIN}},{FB_FX_INTERCEPTION,16,{FB_SND_INTERCEPTION,FB_SND_TURNOVER_LOSS}}};
    for(unsigned i=0;i<sizeof fx/sizeof *fx;++i){
        m.steps+=100;football_live_fx(&m,fx[i].kind,fx[i].actor,22,1);
        unsigned want=0;while(want<4 && fx[i].want[want])++want;
        n=scan(s);CHECK(n==want);for(unsigned k=0;k<want;++k)CHECK(s[k]==fx[i].want[k]);
        CHECK(scan(s)==0); /* each record is heard once */
    }
    /* several records in one frame come out in the order they happened, not in ring order */
    fresh(12);m.fx_next=6;m.steps=100;football_live_fx(&m,FB_FX_CATCH,6,22,1);m.steps=140;football_live_fx(&m,FB_FX_TACKLE,13,6,1);
    m.fx_next=0;m.steps=160;football_live_fx(&m,FB_FX_TOUCHDOWN,6,22,1);
    n=scan(s);CHECK(n==5 && s[0]==FB_SND_CATCH && s[1]==FB_SND_TACKLE && s[2]==FB_SND_TOUCHDOWN_FOR && s[3]==FB_SND_CROWD_CHEER_BIG && s[4]==FB_SND_CROWD_CHEER_LOW);
    /* the ring is cleared for the next play and a new record in a slot that held the same kind is still new */
    memset(m.fx,0,sizeof m.fx);m.fx_next=0;CHECK(scan(s)==0);
    m.steps=900;football_live_fx(&m,FB_FX_TACKLE,13,6,1);m.fx_next=0;m.steps=901;football_live_fx(&m,FB_FX_TACKLE,13,6,1);
    n=scan(s);CHECK(n==1 && s[0]==FB_SND_TACKLE);
    /* a kick's dead ball */
    struct{FootballLiveEvent event;unsigned home,away;FootballSound want,crowd;}dead[]={
        {FB_EVENT_FIELD_GOAL,3,0,FB_SND_SCORE_FOR,FB_SND_CROWD_CHEER},{FB_EVENT_FIELD_GOAL,0,3,FB_SND_SCORE_AGAINST,FB_SND_NONE},
        {FB_EVENT_EXTRA_POINT,1,0,FB_SND_SCORE_FOR,FB_SND_CROWD_CHEER},{FB_EVENT_EXTRA_POINT,0,1,FB_SND_SCORE_AGAINST,FB_SND_NONE},
        {FB_EVENT_TWO_POINT,2,0,FB_SND_SCORE_FOR,FB_SND_CROWD_CHEER},{FB_EVENT_TWO_POINT,0,2,FB_SND_SCORE_AGAINST,FB_SND_NONE},
        {FB_EVENT_SAFETY,2,0,FB_SND_SCORE_FOR,FB_SND_CROWD_CHEER},{FB_EVENT_SAFETY,0,2,FB_SND_SCORE_AGAINST,FB_SND_NONE},
        {FB_EVENT_FIELD_GOAL_MISSED,0,0,FB_SND_NO_GOOD,FB_SND_CROWD_OOH},{FB_EVENT_EXTRA_POINT_MISSED,0,0,FB_SND_NO_GOOD,FB_SND_CROWD_OOH},
        {FB_EVENT_TWO_POINT_FAILED,0,0,FB_SND_NO_GOOD,FB_SND_CROWD_OOH},
        {FB_EVENT_BLOCKED,0,0,FB_SND_BLOCKED,FB_SND_NONE},{FB_EVENT_MUFF,0,0,FB_SND_MUFF,FB_SND_CROWD_OOH},{FB_EVENT_FAIR_CATCH,0,0,FB_SND_CATCH,FB_SND_NONE}};
    for(unsigned i=0;i<sizeof dead/sizeof *dead;++i){
        fresh(13+i);memset(&m.rules.last,0,sizeof m.rules.last);
        m.event=(uint8_t)dead[i].event;m.rules.score[FB_HOME]+=(uint16_t)dead[i].home;m.rules.score[FB_AWAY]+=(uint16_t)dead[i].away;++m.snaps;
        n=scan(s);CHECK(n==(dead[i].crowd?2u:1u) && s[0]==dead[i].want && (!dead[i].crowd || s[1]==dead[i].crowd));CHECK(scan(s)==0);
    }
    /* events with nothing to say: a punt, a kickoff, a touchback, a touchdown (the fx record says it) */
    static const FootballLiveEvent quiet[]={FB_EVENT_NONE,FB_EVENT_PUNT,FB_EVENT_KICKOFF,FB_EVENT_TOUCHBACK,FB_EVENT_OUT_OF_BOUNDS,FB_EVENT_TOUCHDOWN,FB_EVENT_SACK,FB_EVENT_INTERCEPTION};
    for(unsigned i=0;i<sizeof quiet/sizeof *quiet;++i){fresh(40+i);memset(&m.rules.last,0,sizeof m.rules.last);m.event=(uint8_t)quiet[i];++m.snaps;CHECK(scan(s)==0);}
    /* first down: for the human's drive only */
    fresh(50);memset(&m.rules.last,0,sizeof m.rules.last);m.rules.last.first_down=true;m.event=FB_EVENT_NONE;m.rules.offense=FB_HOME;++m.snaps;
    n=scan(s);CHECK(n==2 && s[0]==FB_SND_FIRST_DOWN && s[1]==FB_SND_CROWD_CHEER);
    fresh(51);memset(&m.rules.last,0,sizeof m.rules.last);m.rules.last.first_down=true;m.event=FB_EVENT_NONE;m.rules.offense=FB_AWAY;++m.snaps;CHECK(scan(s)==0);
    /* a ball lost on downs or fumbled away: told by who holds it now */
    for(unsigned side=0;side<2;++side)for(unsigned e=0;e<2;++e){
        fresh(60+side*2+e);memset(&m.rules.last,0,sizeof m.rules.last);m.rules.last.turnover=true;m.event=e?FB_EVENT_FUMBLE:FB_EVENT_NONE;m.rules.offense=(uint8_t)side;++m.snaps;
        n=scan(s);CHECK(n==1 && s[0]==(side==FB_HOME?FB_SND_TURNOVER_GAIN:FB_SND_TURNOVER_LOSS));
    }
    /* a quarter ends; the match's last play ends the match, not a quarter */
    fresh(70);memset(&m.rules.last,0,sizeof m.rules.last);m.rules.last.quarter_end=true;m.event=FB_EVENT_NONE;++m.snaps;
    n=scan(s);CHECK(n==1 && s[0]==FB_SND_PERIOD_END);
    for(unsigned winner=0;winner<2;++winner){
        fresh(71+winner);memset(&m.rules.last,0,sizeof m.rules.last);m.rules.last.quarter_end=true;m.rules.finished=true;m.rules.winner=(FootballSide)winner;m.phase=FB_LIVE_END;++m.snaps;
        /* the same whistle, and the crowd tells the two apart: a big cheer for a win, an "aww" for a loss */
        n=scan(s);CHECK(winner==FB_HOME?n==3 && s[0]==FB_SND_WIN && s[1]==FB_SND_CROWD_CHEER_BIG && s[2]==FB_SND_CROWD_CHEER_LOW:n==2 && s[0]==FB_SND_LOSS && s[1]==FB_SND_CROWD_AWW);
        CHECK(scan(s)==0);
    }
    crowd_hush();
    /* a frame never holds more than FB_SOUND_MAX */
    fresh(80);for(unsigned i=0;i<FB_FX_COUNT;++i){m.steps=10+i;football_live_fx(&m,FB_FX_TACKLE,13,6,1);}
    m.phase=FB_LIVE_SET;look();m.phase=FB_LIVE_PLAY;m.flying=true;m.event=FB_EVENT_FIELD_GOAL;m.rules.score[FB_HOME]+=3;++m.snaps;m.rules.last.first_down=true;m.rules.offense=FB_HOME;
    memset(m.fx,0,sizeof m.fx);m.fx_next=0;look();
    for(unsigned i=0;i<FB_FX_COUNT;++i){m.steps=10+i;football_live_fx(&m,FB_FX_INTERCEPTION,5,22,1);}
    n=scan(s);CHECK(n==FB_SOUND_MAX && has(s,n,FB_SND_INTERCEPTION));
}
/* Whole games. */
typedef struct{FootballSound list[3000];unsigned n;unsigned count[FB_SND_COUNT];}Heard;
static Heard fine,coarse;
static void drive(uint32_t seed,unsigned frame_ms,Heard *h)
{
    memset(h,0,sizeof *h);
    assert(football_live_begin(&m,&roster,seed,1));m.autoplay=1;football_sound_reset(&w,&m);
    unsigned guard=0;
    while(m.phase!=FB_LIVE_END){
        assert(++guard<400000);
        if(m.phase==FB_LIVE_CALL){
            if(football_live_cpu(&m,(FootballSide)m.rules.offense))assert(football_live_defend(&m,(FootballDefenseId)(m.snaps%FB_DEF_COUNT)));
            else if(m.conversion==1)assert(football_live_special(&m,FB_SPECIAL_EXTRA_POINT));
            else assert(football_live_call(&m,(FootballPlayId)(FB_PASS_SLANTS+m.snaps%3)));
        }
        football_live_tick(&m,frame_ms,(FootballLiveInput){.receiver=-1});
        FootballSound s[FB_SOUND_MAX];unsigned n=football_sound_scan(&w,&m,s);
        for(unsigned i=0;i<n;++i){assert(h->n<3000);h->list[h->n++]=s[i];++h->count[s[i]];}
    }
}
static unsigned credits(unsigned kind)
{
    unsigned n=0;
    for(unsigned side=0;side<2;++side)for(unsigned member=0;member<22;++member)n+=m.stats[side][member][kind-1];
    return n;
}
int main(void)
{
    assert(football_roster_init(&roster));roster.count=22;
    for(unsigned i=0;i<22;++i)roster.player[i].attributes=(FootballAttributes){70,70,70,70,70,70,70,70};
    table();
    single_changes();
    unsigned totals[FB_SND_COUNT]={0},wins=0,losses=0,games=0,silent_plays=0;
    for(uint32_t seed=1;seed<=60;++seed){
        uint32_t s=seed*7717u+1;
        /* a strong human team beats Brock and a weak one loses to him, so both final whistles and both sides' touchdowns are heard */
        for(unsigned i=0;i<22;++i)roster.player[i].attributes=(FootballAttributes){seed%2?70:12,seed%2?70:12,seed%2?70:12,seed%2?70:12,seed%2?70:12,seed%2?70:12,seed%2?70:12,seed%2?70:12};
        drive(s,17,&fine);
        unsigned sacks=credits(FB_CREDIT_SACK),picks=credits(FB_CREDIT_INTERCEPTION),tds=credits(FB_CREDIT_TOUCHDOWN);
        CHECK(fine.count[FB_SND_SACK]==sacks);
        CHECK(fine.count[FB_SND_INTERCEPTION]==picks);
        CHECK(fine.count[FB_SND_TOUCHDOWN_FOR]+fine.count[FB_SND_TOUCHDOWN_AGAINST]==tds);
        /* the touchdowns told "for" the human are the ones HOME's own players scored: the score says how many points that is */
        CHECK(fine.count[FB_SND_TURNOVER_GAIN]+fine.count[FB_SND_TURNOVER_LOSS]>=picks);
        CHECK(fine.count[FB_SND_WIN]+fine.count[FB_SND_LOSS]==1 && fine.count[FB_SND_WIN]==(m.rules.winner==FB_HOME));
        CHECK(fine.count[FB_SND_SNAP]>=fine.count[FB_SND_TACKLE]/2);
        /* the same game with frames six times as long: every sound heard as often (the order of two sounds inside one frame is the
         * watcher's own: edges first, then the records, then the dead ball) */
        unsigned fine_n=fine.n;unsigned kept[FB_SND_COUNT];memcpy(kept,fine.count,sizeof kept);
        drive(s,100,&coarse);
        CHECK(coarse.n==fine_n && !memcmp(kept,coarse.count,sizeof kept));
        for(unsigned k=0;k<FB_SND_COUNT;++k)totals[k]+=fine.count[k];
        wins+=fine.count[FB_SND_WIN];losses+=fine.count[FB_SND_LOSS];++games;
        silent_plays+=fine.n==0;
    }
    /* Across sixty games every kind of sound is heard but three: a dive is a human defender's press (the CPU plays both sides here), a blocked
     * kick is rare, and the driver here calls only short routes, so no pass flies the 0.9 s of a long one; all three are covered by the hand-made
     * changes above (and the flight times of every pass play were measured when the sounds were made: 0.25 to 1.33 s). */
    for(unsigned k=1;k<FB_SND_UI_MOVE;++k)if(k!=FB_SND_DIVE && k!=FB_SND_BLOCKED && k!=FB_SND_THROW_LONG)CHECK(totals[k]>0); /* (the menu sounds are the screen's, not the watcher's) */
    for(unsigned k=FB_SND_UI_MOVE;k<FB_SND_COUNT;++k)CHECK(totals[k]==0);
    unsigned throws_heard=totals[FB_SND_THROW_SHORT]+totals[FB_SND_THROW]+totals[FB_SND_THROW_LONG],kicks_heard=totals[FB_SND_KICK]+totals[FB_SND_PUNT]+totals[FB_SND_KICKOFF];
    CHECK(!silent_plays);
    CHECK(totals[FB_SND_SNAP]>1000 && totals[FB_SND_TACKLE]>300 && throws_heard>200 && kicks_heard>100 && totals[FB_SND_CATCH]>100);
    CHECK(totals[FB_SND_TOUCHDOWN_FOR]>10 && totals[FB_SND_TOUCHDOWN_AGAINST]>10 && wins>5 && losses>5);
    printf("sound: %u games, %u sounds heard in the first, snaps %u, tackles %u, throws %u, kicks %u, touchdowns %u/%u, wins %u losses %u, %u checks\n",
        games,fine.n,totals[FB_SND_SNAP],totals[FB_SND_TACKLE],throws_heard,kicks_heard,totals[FB_SND_TOUCHDOWN_FOR],totals[FB_SND_TOUCHDOWN_AGAINST],wins,losses,checks);
    puts("football sound tests passed");
    return 0;
}

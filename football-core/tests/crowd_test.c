#define _POSIX_C_SOURCE 200809L
#include "football_crowd.h"
#include "football_live_systems.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* The stadium's looping crowd (football_crowd.c): that the port follows lorenzo's own Crowd class number for number, that the volumes it hands the
 * looping voices stay in range and breathe, fade and mute as designed, what the match tells it (situation and sounds), whole games through it, and the
 * three loop files. The numbers of his model are checked against his class itself (tests/crowd_reference.txt, made by tools/football-sfx/crowd-reference.mjs
 * from recipes/audio-crowd.js); the numbers that are mine (the pushes, the base, the drive, the mute) are checked for what they must do, not for a value. */
static unsigned checks;
#define CHECK(c) do{++checks;if(!(c)){fprintf(stderr,"crowd_test: line %d: %s\n",__LINE__,#c);abort();}}while(0)
static bool near(double a,double b,double eps){return fabs(a-b)<=eps;}

/* ---- his model, tick by tick ---- */
typedef struct{char name[16];double t;char kind[8];double a,b;}Call;
typedef struct{char name[16];unsigned n;double t,ex,imp,imp_tau;int q[3];double g[3];}Tick;
static Call calls[64];static unsigned ncalls;
static Tick ticks[2000];static unsigned nticks;
static void load_reference(void)
{
    FILE *f=fopen("tests/crowd_reference.txt","r");CHECK(f);
    char line[512];
    while(fgets(line,sizeof line,f)){
        if(line[0]=='#')continue;
        if(!strncmp(line,"call ",5)){
            Call *c=&calls[ncalls];memset(c,0,sizeof *c);
            int got=sscanf(line,"call %15s %lf %7s %lf %lf",c->name,&c->t,c->kind,&c->a,&c->b);
            CHECK(got==4 || got==5);CHECK(++ncalls<64);continue;
        }
        Tick *t=&ticks[nticks];
        int got=sscanf(line,"%15s %u %lf %lf %lf %lf %d %d %d %lf %lf %lf",t->name,&t->n,&t->t,&t->ex,&t->imp,&t->imp_tau,&t->q[0],&t->q[1],&t->q[2],&t->g[0],&t->g[1],&t->g[2]);
        CHECK(got==12);CHECK(++nticks<2000);
    }
    fclose(f);
    CHECK(ncalls==25 && nticks==1380);
}
static void tell(FootballCrowd *c,const Call *k)
{
    if(!strcmp(k->kind,"pump"))football_crowd_pump(c,k->a,k->b);
    else if(!strcmp(k->kind,"base"))c->base=k->a;
    else{CHECK(!strcmp(k->kind,"drive"));c->drive=k->a;}
}
/* Runs one scenario at `substeps` steps per reference tick (15 Hz) and hands each reference tick to `check`. */
static void run_scenario(const char *name,unsigned substeps,void (*check)(const FootballCrowd *,const Tick *,unsigned sub))
{
    FootballCrowd c;football_crowd_start(&c);
    unsigned next=0,seen=0;
    for(unsigned i=0;i<nticks;++i){
        const Tick *t=&ticks[i];if(strcmp(t->name,name))continue;
        ++seen;
        /* what is told at a tick is told before its first step, as in the reference */
        while(next<ncalls && (strcmp(calls[next].name,name) || calls[next].t<=t->t+1e-9)){
            if(!strcmp(calls[next].name,name))tell(&c,&calls[next]);
            ++next;
        }
        for(unsigned s=0;s<substeps;++s){
            football_crowd_step(&c,1.0/15/substeps);
            if(s+1==substeps)check(&c,t,substeps);
        }
    }
    CHECK(seen>=150);
}
static unsigned compared;
static void exact(const FootballCrowd *c,const Tick *t,unsigned sub)
{
    (void)sub;++compared;
    CHECK(near(c->ex,t->ex,2e-6));CHECK(near(c->imp,t->imp,2e-6));CHECK(near(c->imp_tau,t->imp_tau,6e-4));
    for(unsigned i=0;i<3;++i){CHECK(c->step[i]==t->q[i]);CHECK(near(c->gain[i],t->g[i],2e-6));}
}
/* Steps four times as often: the model is the same up to the moment a 1 dB step is crossed, so the excitement agrees closely and a layer's level within 2 dB. */
static void finer(const FootballCrowd *c,const Tick *t,unsigned sub)
{
    (void)sub;++compared;
    CHECK(near(c->ex,t->ex,0.03));CHECK(near(c->imp,t->imp,0.03));
    for(unsigned i=0;i<3;++i)CHECK((c->step[i]>-99 && t->q[i]>-99 && abs(c->step[i]-t->q[i])<=2) || near(c->want[i],t->q[i]==-99?0:pow(10,t->q[i]/20.0),0.02)); /* within 2 dB, or (near silence, where a dB is a tiny level) within 0.02 */
}
static void reference(void)
{
    load_reference();
    static const char *const names[]={"quiet","touchdown","drive","stacked","murmur"};
    for(unsigned i=0;i<5;++i)run_scenario(names[i],1,exact);
    CHECK(compared==1380);
    unsigned before=compared;
    for(unsigned i=0;i<5;++i)run_scenario(names[i],4,finer);
    CHECK(compared-before==1380);
}

/* ---- the levels handed to the looping voices ---- */
static const double HIS_LOUDEST[3]={0.3,0.55,0.32}; /* the most each layer's curve gives (murmur 0.3 at its peak, roar 0.55, claps 0.32) */
static void ranges(void)
{
    /* never outside 0..the loudest level a layer can have (a step up to 0.6 dB over its curve, the breathing's 1.195, his scale to the 3DS and the headroom) */
    FootballCrowd c;football_crowd_start(&c);
    uint32_t r=12345;
    for(unsigned n=0;n<60000;++n){
        r=r*1664525u+1013904223u;
        unsigned roll=(r>>8)%400;
        if(roll==0)football_crowd_pump(&c,((r>>16)%200)/100.0,0.5+((r>>20)%30)/10.0);
        else if(roll==1)c.base=((r>>12)%100)/60.0;
        else if(roll==2)c.drive=((r>>12)%100)/200.0;
        else if(roll==3)football_crowd_muffle(&c,(r>>10)&1);
        football_crowd_step(&c,(r&1)?1.0/60:1.0/30);
        for(unsigned i=0;i<3;++i){
            CHECK(isfinite(c.volume[i]) && c.volume[i]>=0);
            CHECK(c.volume[i]<=HIS_LOUDEST[i]*1.072*1.195*1.48*0.6+1e-6);
        }
        CHECK(c.ex>=0 && c.ex<=1.7+1e-9);CHECK(c.imp>=0 && c.imp<=1.6+1e-9);
    }
}
static void fade_breath_mute(void)
{
    /* a quiet crowd starts silent and fades in over about a second and a half (his 0.4 s time constant) */
    FootballCrowd c;football_crowd_start(&c);
    CHECK(c.volume[0]==0 && c.volume[1]==0 && c.volume[2]==0);
    CHECK(!football_crowd_done(&c)); /* a crowd that has not begun to fade in is not a finished one */
    double v[400];
    for(unsigned n=0;n<400;++n){
        football_crowd_step(&c,1.0/60);v[n]=c.volume[FB_CROWD_MURMUR];
        CHECK(near(c.fade,1-exp(-(double)(n+1)/60.0/0.4),1e-9)); /* his fade-in: a time constant of 0.4 s */
    }
    CHECK(v[0]==0 && v[2]>0 && v[2]<v[20] && v[20]<v[40] && v[40]<v[300]); /* the first step has nothing to follow yet */
    /* the breathing: with the excitement steady, the volume over the layer's own gain is the three waves times the fade, and not constant */
    FootballCrowd s;football_crowd_start(&s);
    double lo=9,hi=0;
    for(unsigned n=1;n<=60*60;++n){
        football_crowd_step(&s,1.0/60);
        double t=n/60.0;
        if(t<20)continue; /* the layer has settled on its step by now: ex is 0.2 and nothing moves it */
        double want=1;
        want+=0.1*sin(2*3.14159265358979323846*0.113*(t-0.4))+0.06*sin(2*3.14159265358979323846*0.339*(t-1.1))+0.035*sin(2*3.14159265358979323846*0.83*(t-1.7));
        double ratio=s.volume[FB_CROWD_MURMUR]/s.gain[FB_CROWD_MURMUR]/(1.48*0.6*(1-exp(-t/0.4)));
        CHECK(near(ratio,want,2e-4));
        if(ratio<lo)lo=ratio;
        if(ratio>hi)hi=ratio;
    }
    CHECK(hi-lo>0.15 && lo>0.8 && hi<1.2); /* it breathes by about +-10% to +-19%, never to silence */
    /* the pause menu: the same crowd goes to a third and comes back */
    FootballCrowd a,b;football_crowd_start(&a);football_crowd_start(&b);
    for(unsigned n=0;n<600;++n){football_crowd_step(&a,1.0/60);football_crowd_step(&b,1.0/60);}
    football_crowd_muffle(&b,true);
    for(unsigned n=0;n<120;++n){football_crowd_step(&a,1.0/60);football_crowd_step(&b,1.0/60);}
    for(unsigned i=0;i<3;++i)if(a.volume[i]>0)CHECK(near(b.volume[i]/a.volume[i],0.35,0.01));
    football_crowd_muffle(&b,false);
    for(unsigned n=0;n<120;++n){football_crowd_step(&a,1.0/60);football_crowd_step(&b,1.0/60);}
    for(unsigned i=0;i<3;++i)if(a.volume[i]>0)CHECK(near(b.volume[i]/a.volume[i],1.0,0.01));
    /* the muffling is quick (it is a pause menu): most of the way in a third of a second */
    FootballCrowd q;football_crowd_start(&q);for(unsigned n=0;n<600;++n)football_crowd_step(&q,1.0/60);
    double full=q.volume[0];football_crowd_muffle(&q,true);for(unsigned n=0;n<20;++n)football_crowd_step(&q,1.0/60);
    CHECK(q.volume[0]<full*0.5);
    /* the end: fading out over a few seconds, then done; never done before it was told to stop */
    FootballCrowd e;football_crowd_start(&e);
    for(unsigned n=0;n<600;++n){football_crowd_step(&e,1.0/60);CHECK(!football_crowd_done(&e));}
    football_crowd_stop(&e);
    CHECK(!football_crowd_done(&e));
    unsigned steps=0;double last=e.volume[FB_CROWD_MURMUR];
    while(!football_crowd_done(&e)){football_crowd_step(&e,1.0/60);++steps;CHECK(steps<60*30);if(steps%30==0){CHECK(e.volume[FB_CROWD_MURMUR]<=last);last=e.volume[FB_CROWD_MURMUR];}}
    CHECK(steps>60*2 && steps<60*10);
    for(unsigned i=0;i<3;++i)CHECK(e.volume[i]<0.01);
    /* safe on nothing, and on a time that is not a time */
    football_crowd_start(NULL);football_crowd_pump(NULL,1,1);football_crowd_step(NULL,1);football_crowd_muffle(NULL,true);football_crowd_stop(NULL);football_crowd_hear(NULL,FB_SND_WIN);football_crowd_situation(NULL,NULL);
    CHECK(football_crowd_done(NULL));
    FootballCrowd z;football_crowd_start(&z);football_crowd_step(&z,0.5);
    FootballCrowd before=z;
    football_crowd_step(&z,0);football_crowd_step(&z,-1);football_crowd_step(&z,NAN);football_crowd_step(&z,INFINITY);
    CHECK(!memcmp(&z,&before,sizeof z));
    football_crowd_pump(&z,NAN,1);football_crowd_pump(&z,1,0);football_crowd_pump(&z,1,NAN);CHECK(!memcmp(&z,&before,sizeof z));
    football_crowd_step(&z,100); /* a long frame counts as half a second */
    FootballCrowd y=before;football_crowd_step(&y,0.5);CHECK(!memcmp(&z,&y,sizeof z));
}

/* ---- what the crowd is told ---- */
static double ex_after(const FootballSound *sounds,unsigned n,double seconds)
{
    FootballCrowd c;football_crowd_start(&c);
    for(unsigned i=0;i<120;++i)football_crowd_step(&c,1.0/60);
    for(unsigned i=0;i<n;++i)football_crowd_hear(&c,sounds[i]);
    double top=0;
    for(unsigned i=0;i<(unsigned)(seconds*60);++i){football_crowd_step(&c,1.0/60);if(c.ex>top)top=c.ex;}
    return top;
}
static void hearing(void)
{
    FootballSound td[]={FB_SND_TOUCHDOWN_FOR,FB_SND_CROWD_CHEER_BIG,FB_SND_CROWD_CHEER_LOW},fd[]={FB_SND_FIRST_DOWN,FB_SND_CROWD_CHEER};
    FootballSound against[]={FB_SND_TOUCHDOWN_AGAINST,FB_SND_CROWD_AWW},win[]={FB_SND_WIN,FB_SND_CROWD_CHEER_BIG,FB_SND_CROWD_CHEER_LOW};
    FootballSound ui[]={FB_SND_UI_MOVE,FB_SND_UI_CHOOSE,FB_SND_TACKLE,FB_SND_SNAP,FB_SND_THROW,FB_SND_KICK,FB_SND_NONE,(FootballSound)200};
    double quiet=ex_after(NULL,0,3);
    double t_td=ex_after(td,3,3),t_fd=ex_after(fd,2,3),t_against=ex_after(against,2,3),t_win=ex_after(win,3,3);
    CHECK(near(quiet,0.2,1e-9));
    /* a touchdown for the home side is the biggest moment; a first down is a smaller one; a score against hardly stirs the crowd; the sounds of the play
     * itself (a tackle, a snap, a menu) do nothing */
    CHECK(t_td>1.15 && t_win>t_td && t_td>t_fd+0.5 && t_fd>quiet+0.2 && t_against<t_fd && t_against>=quiet);
    CHECK(near(ex_after(ui,8,3),quiet,1e-9));
    /* it dies down after: from the top of a touchdown to near the base in ten seconds */
    FootballCrowd c;football_crowd_start(&c);for(unsigned i=0;i<120;++i)football_crowd_step(&c,1.0/60);
    for(unsigned i=0;i<3;++i)football_crowd_hear(&c,td[i]);
    for(unsigned i=0;i<60;++i)football_crowd_step(&c,1.0/60);
    CHECK(c.ex>0.9);
    for(unsigned i=0;i<60*12;++i)football_crowd_step(&c,1.0/60);
    CHECK(c.ex<0.4);
    /* every layer is heard in a touchdown: the roar and the clapping come in with the excitement and go with it */
    FootballCrowd d;football_crowd_start(&d);for(unsigned i=0;i<120;++i)football_crowd_step(&d,1.0/60);
    CHECK(d.volume[FB_CROWD_ROAR]==0 && d.volume[FB_CROWD_CLAPS]==0 && d.volume[FB_CROWD_MURMUR]>0);
    for(unsigned i=0;i<3;++i)football_crowd_hear(&d,td[i]);
    for(unsigned i=0;i<60;++i)football_crowd_step(&d,1.0/60);
    CHECK(d.volume[FB_CROWD_ROAR]>d.volume[FB_CROWD_MURMUR] && d.volume[FB_CROWD_CLAPS]>0);
    /* a second touchdown does not push past his caps */
    for(unsigned k=0;k<10;++k)for(unsigned i=0;i<3;++i)football_crowd_hear(&d,td[i]);
    CHECK(d.imp<=1.6+1e-9);
    for(unsigned i=0;i<60;++i)football_crowd_step(&d,1.0/60);
    CHECK(d.ex<=1.7+1e-9);
}

/* ---- what the crowd reads from the match ---- */
static FootballRoster roster;
static FootballLive m;
static void situation(void)
{
    assert(football_live_begin(&m,&roster,3,1));
    FootballCrowd c;football_crowd_start(&c);
    football_crowd_situation(&c,&m);
    double plain=c.base;
    CHECK(c.base>=0.2 && c.base<0.35 && c.drive==0); /* the start of a match: calm */
    m.phase=FB_LIVE_SET;m.rules.quarter=1;m.rules.down=1;m.rules.ball=25;m.flying=false;m.rules.score[0]=m.rules.score[1]=0;
    m.rules.offense=FB_AWAY;football_crowd_situation(&c,&m);double away=c.base;
    m.rules.offense=FB_HOME;football_crowd_situation(&c,&m);double home=c.base;
    CHECK(home>away && near(away,0.2,1e-9));                       /* the home crowd is louder with the ball */
    m.rules.down=3;football_crowd_situation(&c,&m);CHECK(c.base>home);   /* a third down matters */
    m.rules.down=1;m.rules.quarter=4;m.rules.score[0]=14;m.rules.score[1]=10;football_crowd_situation(&c,&m);CHECK(c.base>home); /* a close fourth quarter */
    m.rules.score[0]=40;football_crowd_situation(&c,&m);CHECK(near(c.base,home,1e-9));                                              /* a blowout is not */
    m.rules.score[0]=10;m.rules.score[1]=40;football_crowd_situation(&c,&m);CHECK(near(c.base,home,1e-9));
    m.rules.quarter=2;m.rules.score[0]=m.rules.score[1]=3;football_crowd_situation(&c,&m);CHECK(near(c.base,home,1e-9));            /* the second quarter is not */
    /* the live play drives it: the ball in the air, a drive inside the 20 (either side's); nothing between plays */
    m.phase=FB_LIVE_PLAY;m.flying=false;m.rules.ball=40;football_crowd_situation(&c,&m);CHECK(c.drive==0);
    m.flying=true;football_crowd_situation(&c,&m);double air=c.drive;CHECK(air>0);
    m.flying=false;m.rules.ball=85;football_crowd_situation(&c,&m);double zone=c.drive;CHECK(zone>air);
    m.flying=true;football_crowd_situation(&c,&m);CHECK(c.drive>zone && near(c.drive,air+zone,1e-9));
    m.rules.offense=FB_AWAY;football_crowd_situation(&c,&m);CHECK(near(c.drive,air+zone,1e-9));
    m.rules.ball=79;football_crowd_situation(&c,&m);CHECK(near(c.drive,air,1e-9));
    m.phase=FB_LIVE_DEAD;m.rules.ball=90;football_crowd_situation(&c,&m);CHECK(c.drive==0);
    m.phase=FB_LIVE_CALL;football_crowd_situation(&c,&m);CHECK(c.drive==0);
    /* the whole sum stays inside his target cap even at the top: base + drive + a full impulse */
    m.phase=FB_LIVE_PLAY;m.flying=true;m.rules.ball=99;m.rules.down=4;m.rules.quarter=4;m.rules.offense=FB_HOME;m.rules.score[0]=m.rules.score[1]=7;
    football_crowd_situation(&c,&m);CHECK(c.base+c.drive<1.0);
    /* the end of the match: nothing left to wait for */
    m.phase=FB_LIVE_END;football_crowd_situation(&c,&m);CHECK(c.base==0 && c.drive==0);
    football_crowd_situation(&c,NULL);(void)plain;
}

/* ---- whole games through the watcher, the crowd and the volumes ---- */
static FootballSoundWatch w;
static void games(void)
{
    unsigned loud_games=0,tds=0,td_checked=0,quiet_frames=0,frames=0,played=0;
    double top_all=0;
    for(uint32_t seed=1;seed<=24;++seed){
        for(unsigned i=0;i<22;++i)roster.player[i].attributes=(FootballAttributes){seed%2?70:12,seed%2?70:12,seed%2?70:12,seed%2?70:12,seed%2?70:12,seed%2?70:12,seed%2?70:12,seed%2?70:12};
        assert(football_live_begin(&m,&roster,seed*7717u+1,1));m.autoplay=1;football_sound_reset(&w,&m);
        FootballCrowd c;football_crowd_start(&c);
        double top=0;unsigned guard=0;double td_at=-1;
        unsigned frame_ms=seed%2?17:50;
        while(m.phase!=FB_LIVE_END){
            assert(++guard<400000);
            if(m.phase==FB_LIVE_CALL){
                if(football_live_cpu(&m,(FootballSide)m.rules.offense))assert(football_live_defend(&m,(FootballDefenseId)(m.snaps%FB_DEF_COUNT)));
                else if(m.conversion==1)assert(football_live_special(&m,FB_SPECIAL_EXTRA_POINT));
                else assert(football_live_call(&m,(FootballPlayId)(FB_PASS_SLANTS+m.snaps%3)));
            }
            football_live_tick(&m,frame_ms,(FootballLiveInput){.receiver=-1});
            FootballSound s[FB_SOUND_MAX];unsigned n=football_sound_scan(&w,&m,s);
            football_crowd_situation(&c,&m);
            for(unsigned i=0;i<n;++i){football_crowd_hear(&c,s[i]);if(s[i]==FB_SND_TOUCHDOWN_FOR){++tds;td_at=0;}}
            football_crowd_step(&c,frame_ms/1000.0);
            if(td_at>=0){td_at+=frame_ms/1000.0;if(td_at>=0.6){CHECK(c.ex>1.0 && c.volume[FB_CROWD_ROAR]>c.volume[FB_CROWD_MURMUR]);++td_checked;td_at=-1;}}
            for(unsigned i=0;i<3;++i)CHECK(isfinite(c.volume[i]) && c.volume[i]>=0 && c.volume[i]<=0.7);
            if(c.ex>top)top=c.ex;
            ++frames;quiet_frames+=c.ex<0.5;
        }
        if(top>1.2)++loud_games;
        if(top>top_all)top_all=top;
        ++played;
    }
    /* the crowd is calm most of the time and roars at the big moments: across 24 games it is below 0.5 for more than half of the frames, and 0.6 s after
     * a home touchdown it is above 1.0 every time (at 17 ms and at 50 ms frames alike) */
    CHECK(played==24 && frames>100000);
    CHECK(quiet_frames*2>frames);
    CHECK(tds>=10 && td_checked*10>=tds*8); /* a touchdown in a match's last 0.6 s, or one followed by another inside 0.6 s, is not looked at */
    CHECK(loud_games>=8 && top_all<=1.7+1e-9);
    printf("crowd_test: %u games, %u frames, calm (ex < 0.5) %.0f%% of them, %u touchdowns for the home side (%u looked at), %u games above ex 1.2, highest ex %.2f\n",played,frames,100.0*quiet_frames/frames,tds,td_checked,loud_games,top_all);
}

/* ---- the three loop files: stereo, 22.05 kHz, the same length as each other's pair, silent at both ends so the DSP's wrap has nothing to click on ---- */
static void loop_files(void)
{
    static const double seconds[3]={4.4,4.4,3.0};
    for(unsigned layer=0;layer<3;++layer){
        char path[256];snprintf(path,sizeof path,"../sd-builder/extra-audio/%s.wav",football_crowd_key(layer));
        FILE *f=fopen(path,"rb");CHECK(f);
        static unsigned char b[1<<20];size_t n=fread(b,1,sizeof b,f);fclose(f);CHECK(n>44 && n<sizeof b);
        unsigned ch=b[22]|b[23]<<8,rate=b[24]|b[25]<<8|b[26]<<16|(unsigned)b[27]<<24;
        CHECK(ch==2 && rate==22050 && !memcmp(b+36,"data",4));
        unsigned frames=(unsigned)(n-44)/4;
        CHECK(near(frames/22050.0,seconds[layer],0.01));
        const int16_t *p=(const int16_t *)(b+44);
        CHECK(p[0]==0 && p[1]==0 && p[2*(frames-1)]==0 && p[2*(frames-1)+1]==0);
        /* the beds are wide: the two sides are not the same signal (his layers pan two copies apart) */
        double both=0,diff=0;for(unsigned i=0;i<frames;++i){double l=p[2*i],r=p[2*i+1];both+=l*l+r*r;diff+=(l-r)*(l-r);}
        CHECK(diff>0.05*both);
    }
}
int main(void)
{
    assert(football_roster_init(&roster));roster.count=22;
    for(unsigned i=0;i<22;++i)roster.player[i].attributes=(FootballAttributes){70,70,70,70,70,70,70,70};
    reference();
    ranges();
    fade_breath_mute();
    hearing();
    situation();
    games();
    loop_files();
    printf("crowd_test: %u checks\n",checks);
    return 0;
}

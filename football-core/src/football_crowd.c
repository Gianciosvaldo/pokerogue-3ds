#include "football_crowd.h"
#include <math.h>
#include <string.h>
/* See football_crowd.h for what is his and what is mine. */
#define PI 3.14159265358979323846
/* The 3DS level: his layer gains are for a mixer with a limiter at master 0.74; every football sound here gets the same +6 dB (x2.0) his mixer lacks
 * (x1.48 together, as football_sound.c's crowd reactions), and the loops sit under the horn and the reactions, which the DSP only adds up: see
 * FB_CROWD_HEADROOM. */
#define HIS_TO_3DS 1.48
#define FB_CROWD_HEADROOM 0.6
#define MUFFLED 0.35        /* mine: the pause menu's level (his is a low-pass at 520 Hz) */
#define MUFFLE_TAU 0.1
#define FADE_IN_TAU 0.4     /* his */
#define FADE_OUT_TAU 0.8    /* mine */
#define UNSET 127
static double clampd(double v,double a,double b){return v>=a?(v<=b?v:b):a;}
static double smooth(double a,double b,double x){double u=clampd((x-a)/(b-a),0,1);return u*u*(3-2*u);}
void football_crowd_start(FootballCrowd *c)
{
    if(!c)return;
    memset(c,0,sizeof *c);
    c->ex=0.2;c->base=0.2;c->imp_tau=1.6;
    c->fade_to=1;c->fade_tau=FADE_IN_TAU;c->mute=c->mute_to=1;
    for(unsigned i=0;i<FB_CROWD_LAYERS;++i){c->step[i]=UNSET;c->tau[i]=0.35;}
}
void football_crowd_pump(FootballCrowd *c,double amount,double tau)
{
    if(!c || !isfinite(amount) || !isfinite(tau) || tau<=0)return;
    c->imp=fmin(1.6,c->imp+amount);
    c->imp_tau=fmax(tau,c->imp>0.9?tau:1.2);
}
/* MINE. The base is how much the moment matters before anything happens: the home crowd is a little louder with the ball, a third or fourth down and a
 * close fourth quarter matter more. The drive is the live play: a ball in the air, and a drive inside the 20 (either side's). */
void football_crowd_situation(FootballCrowd *c,const FootballLive *m)
{
    if(!c || !m)return;
    double base=0.20,drive=0;
    if(m->phase!=FB_LIVE_END){
        if(m->rules.offense==FB_HOME)base+=0.05;
        if(m->rules.down>=3)base+=0.05;
        int lead=(int)m->rules.score[FB_HOME]-(int)m->rules.score[FB_AWAY];
        if(m->rules.quarter>=4 && lead>=-8 && lead<=8)base+=0.06;
        if(m->phase==FB_LIVE_PLAY){
            if(m->flying)drive+=0.12;
            if(m->rules.ball>=80)drive+=0.18;
        }
    }else base=0;
    c->base=base;c->drive=drive;
}
/* MINE: how hard each moment pushes the excitement (his pump(amount, tau)); a moment with a cheer of its own (the crowd sounds) is not counted twice by
 * the sound of the play, so the touchdown and the final whistle get theirs from the big cheer that goes with them. */
void football_crowd_hear(FootballCrowd *c,FootballSound sound)
{
    switch(sound){
    case FB_SND_CROWD_CHEER_BIG:football_crowd_pump(c,1.2,2.6);break;   /* a touchdown for the home side, the game won */
    case FB_SND_CROWD_CHEER:football_crowd_pump(c,0.35,1.3);break;       /* a score, a first down, a sack, a broken-up pass */
    case FB_SND_TURNOVER_GAIN:football_crowd_pump(c,0.7,1.8);break;
    case FB_SND_SCORE_FOR:football_crowd_pump(c,0.45,1.6);break;
    case FB_SND_FIRST_DOWN:football_crowd_pump(c,0.2,1.2);break;
    case FB_SND_CROWD_OOH:football_crowd_pump(c,0.25,1.0);break;
    case FB_SND_INTERCEPTION:case FB_SND_FUMBLE:football_crowd_pump(c,0.25,1.0);break;
    case FB_SND_BLOCKED:case FB_SND_SACK:football_crowd_pump(c,0.15,1.0);break;
    case FB_SND_TOUCHDOWN_AGAINST:case FB_SND_SCORE_AGAINST:football_crowd_pump(c,0.15,1.2);break; /* a groan, not a roar */
    case FB_SND_PERIOD_END:football_crowd_pump(c,0.2,1.4);break;
    case FB_SND_WIN:football_crowd_pump(c,0.4,2.0);break;
    default:break;
    }
}
/* His breathing: three slow waves that add to one level of 1 (1 +- 0.195 at most). Each starts where his started it, a moment after the crowd (his
 * oscillators start at a random time in the first two seconds; these three moments are fixed). */
static double breath(double t)
{
    static const double hz[3]={0.113,0.339,0.83},depth[3]={0.1,0.06,0.035},start[3]={0.4,1.1,1.7};
    double v=1;
    for(unsigned i=0;i<3;++i)if(t>=start[i])v+=depth[i]*sin(2*PI*hz[i]*(t-start[i]));
    return v;
}
static double follow(double v,double to,double tau,double dt){return tau>0?to+(v-to)*exp(-dt/tau):to;}
void football_crowd_step(FootballCrowd *c,double dt)
{
    if(!c || !isfinite(dt) || dt<=0)return;
    if(dt>0.5)dt=0.5;
    /* the layers follow the steps set on the last step (an audio parameter's setTargetAtTime) */
    for(unsigned i=0;i<FB_CROWD_LAYERS;++i)c->gain[i]=follow(c->gain[i],c->want[i],c->tau[i],dt);
    /* his update() */
    c->imp*=exp(-dt/c->imp_tau);
    if(c->imp<0.3)c->imp_tau=1.6;
    double target=clampd(c->base+c->drive+c->imp,0,1.7);
    c->ex+=(target-c->ex)*(1-exp(-dt/(target>c->ex?0.12:0.7)));
    double e=c->ex;bool up=target>e;
    const double level[FB_CROWD_LAYERS]={
        (0.2+0.1*fmin(1,e))*(1-0.45*smooth(0.7,1.4,e)), /* murmur */
        0.55*smooth(0.28,1.35,e),                       /* roar */
        0.32*smooth(0.55,1.15,e)};                      /* claps (his clapMul is 1) */
    for(unsigned i=0;i<FB_CROWD_LAYERS;++i){
        int q=level[i]<0.003?-99:(int)floor(20*log10(level[i])+0.5); /* JS Math.round: halves go up */
        if(c->step[i]==q)continue;
        c->step[i]=(int8_t)q;
        c->want[i]=q==-99?0:pow(10,q/20.0);
        c->tau[i]=up?0.08:0.35;
    }
    /* what is mine: the master level and the 3DS scale */
    c->time+=dt;
    c->fade=follow(c->fade,c->fade_to,c->fade_tau,dt);
    c->mute=follow(c->mute,c->mute_to,MUFFLE_TAU,dt);
    double k=breath(c->time)*c->fade*c->mute*HIS_TO_3DS*FB_CROWD_HEADROOM;
    for(unsigned i=0;i<FB_CROWD_LAYERS;++i)c->volume[i]=(float)(c->gain[i]*k);
}
void football_crowd_muffle(FootballCrowd *c,bool on){if(c)c->mute_to=on?MUFFLED:1;}
void football_crowd_stop(FootballCrowd *c){if(c){c->stopping=true;c->fade_to=0;c->fade_tau=FADE_OUT_TAU;}}
bool football_crowd_done(const FootballCrowd *c){return !c || (c->stopping && c->fade<0.003);}
const char *football_crowd_key(unsigned layer)
{
    static const char *const keys[FB_CROWD_LAYERS]={"se/football/crowd_murmur","se/football/crowd_roar","se/football/crowd_claps"};
    return layer<FB_CROWD_LAYERS?keys[layer]:NULL;
}

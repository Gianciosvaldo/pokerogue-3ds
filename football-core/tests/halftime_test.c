#include "football_live_systems.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
/* Halftime (football_live.h, FootballHalftime). Armed, the match waits once at the half, with nothing moving, until the human goes on, and the lineup
 * given then is the one the second half is played with; unarmed (every other test) nothing changes. tests/halftime_plant.sh breaks each part in turn. */
static FootballRoster roster;
static FootballLive m;
static FootballLiveInput idle(void){return (FootballLiveInput){.receiver=-1};}
static void begin(uint32_t seed)
{
    assert(football_live_begin(&m,&roster,seed,1));
    m.phase=FB_LIVE_CALL;m.special=FB_SPECIAL_NONE;
}
static void tick(unsigned frames,FootballLiveInput input){for(unsigned i=0;i<frames;++i)football_live_tick(&m,17,input);}
/* One step of a game the CPU plays for both sides (the human's calls too, as in match_lines_test). */
static void play_step(void)
{
    if(m.phase==FB_LIVE_CALL)assert(football_live_defend(&m,FB_DEF_MAN));
    football_live_tick(&m,16,idle());
}
typedef struct { uint8_t score[2];unsigned snaps;uint32_t rng;unsigned long lines; } Final;
static unsigned long checksum(const FootballLine lines[2][22]){const unsigned char *p=(const unsigned char *)lines;unsigned long h=1469598103UL;for(unsigned i=0;i<sizeof(FootballLine)*2*22;++i)h=(h^p[i])*16777619UL;return h;}
static Final final_of(void){return (Final){{m.rules.score[0],m.rules.score[1]},m.snaps,m.rng,checksum(m.lines)};}
/* The match from the start to the half: armed, it stops there. Returns the steps it took. */
static unsigned to_half(uint32_t seed)
{
    begin(seed);m.autoplay=1;football_live_halftime_arm(&m);assert(m.halftime==FB_HALFTIME_ARMED);
    unsigned guard=0;
    while(m.halftime!=FB_HALFTIME_WAITING){assert(++guard<300000 && m.phase!=FB_LIVE_END);play_step();}
    return guard;
}
static void whole_game(bool wait_at_half,unsigned *waits)
{
    unsigned guard=0;*waits=0;
    while(m.phase!=FB_LIVE_END){
        assert(++guard<300000);
        if(m.halftime==FB_HALFTIME_WAITING){++*waits;assert(wait_at_half && football_live_halftime_continue(&m,NULL));}
        play_step();
    }
}
/* The offense scores a touchdown on a run from the 3 (as kickoff_test does), with the clock set so that the play ends the first half. */
static void touchdown_at_half(uint32_t seed)
{
    begin(seed);m.rules.offense=FB_HOME;m.rules.ball=97;m.rules.down=1;m.rules.first_down_at=100;m.rules.quarter=2;m.rules.seconds_left=1;
    football_live_halftime_arm(&m);
    assert(football_live_call(&m,FB_RUN_DIVE));
    unsigned guard=0;
    while(m.phase!=FB_LIVE_PLAY){assert(++guard<400);football_live_tick(&m,16,(FootballLiveInput){.pressed=FB_LIVE_ACTION,.receiver=-1});}
    float goal_x=110.5f,best_y=m.actors[m.carrier].y,best=-1;
    for(float y=3;y<=50.5f;y+=1){
        float near=99;
        for(unsigned q=11;q<22;++q){float dx=goal_x-m.actors[q].x,dy=y-m.actors[q].y,d=dx*dx+dy*dy;if(d<near)near=d;}
        if(near>best){best=near;best_y=y;}
    }
    m.actors[m.carrier].x=goal_x;m.actors[m.carrier].y=best_y;
    tick(2,idle());
}
int main(void)
{
    assert(football_roster_init(&roster));roster.count=22;
    for(unsigned i=0;i<22;++i)roster.player[i].attributes=(FootballAttributes){(uint8_t)(45+(i*7)%40),(uint8_t)(50+(i*11)%40),(uint8_t)(48+(i*5)%40),(uint8_t)(52+(i*13)%40),(uint8_t)(46+(i*3)%40),(uint8_t)(55+(i*9)%35),(uint8_t)(50+(i*17)%35),(uint8_t)(49+(i*19)%35)};

    /* The state: a new match is OFF; arming at the first or second quarter waits for the half, in the third or later there is nothing to wait for; it goes on only from the wait. */
    {
        begin(3);assert(m.halftime==FB_HALFTIME_OFF && !football_live_halftime_waiting(&m));
        football_live_halftime_arm(&m);assert(m.halftime==FB_HALFTIME_ARMED);
        m.rules.quarter=2;football_live_halftime_arm(&m);assert(m.halftime==FB_HALFTIME_ARMED);
        m.rules.quarter=3;football_live_halftime_arm(&m);assert(m.halftime==FB_HALFTIME_DONE);
        m.rules.quarter=5;m.halftime=FB_HALFTIME_OFF;football_live_halftime_arm(&m);assert(m.halftime==FB_HALFTIME_DONE);
        football_live_halftime_arm(NULL);assert(!football_live_halftime_waiting(NULL) && !football_live_halftime_continue(NULL,NULL));
        for(unsigned state=0;state<4;++state){if(state==FB_HALFTIME_WAITING)continue;m.halftime=(uint8_t)state;assert(!football_live_halftime_continue(&m,NULL) && m.halftime==state && !football_live_halftime_waiting(&m));}
    }

    /* Whole games. Unarmed, a match plays straight through. Armed, it waits once, at the half, and the match that follows is the same as if it had not waited: the same score, the same
     * number of plays, the same random state, the same lines (the wait draws nothing and plays nothing). */
    unsigned long waited_steps=0;
    for(uint32_t seed=1;seed<=40;++seed){
        unsigned waits=0;
        begin(seed);m.autoplay=1;whole_game(false,&waits);assert(waits==0 && m.phase==FB_LIVE_END && m.halftime==FB_HALFTIME_OFF);
        const Final plain=final_of();
        waited_steps+=to_half(seed);
        /* At the wait: the third quarter is on the clock, nothing is owed, the ball is dead and the kickoff is next. */
        assert(m.phase==FB_LIVE_DEAD && m.rules.quarter==3 && m.rules.seconds_left==FB_QUARTER_SECONDS && m.after==FB_AFTER_KICKOFF && m.conversion==0 && football_live_halftime_waiting(&m));
        /* Nothing moves while it waits: the rules, the dead-ball clock, the plays and the random state stay as they were, however long it is. */
        {
            const FootballRules rules=m.rules;const float dead=m.dead_time;const unsigned snaps=m.snaps;const uint32_t rng=m.rng,steps=m.steps;
            FootballLine lines[2][22];memcpy(lines,m.lines,sizeof lines);
            football_live_tick(&m,17,(FootballLiveInput){.pressed=FB_LIVE_ACTION|FB_LIVE_UNDO|FB_LIVE_JUKE|FB_LIVE_SWITCH,.receiver=2,.x=1,.y=1});
            tick(400,idle());
            assert(!memcmp(&rules,&m.rules,sizeof rules) && m.dead_time==dead && m.snaps==snaps && m.rng==rng && m.phase==FB_LIVE_DEAD && m.after==FB_AFTER_KICKOFF && m.steps>steps && !memcmp(lines,m.lines,sizeof lines) && m.halftime==FB_HALFTIME_WAITING);
        }
        whole_game(true,&waits);assert(waits==1 && m.phase==FB_LIVE_END && m.halftime==FB_HALFTIME_DONE);
        const Final armed=final_of();
        assert(armed.score[0]==plain.score[0] && armed.score[1]==plain.score[1] && armed.snaps==plain.snaps && armed.rng==plain.rng && armed.lines==plain.lines);
    }
    assert(waited_steps>0);

    /* A touchdown on the last play of the half: its try is played first, and only after the try's dead ball does the match wait. */
    for(uint32_t seed=1;seed<=20;++seed){
        touchdown_at_half(seed);
        assert(m.phase==FB_LIVE_DEAD && m.event==FB_EVENT_TOUCHDOWN && m.rules.quarter==3 && m.after==FB_AFTER_CONVERSION && m.rules.score[FB_HOME]==6 && m.halftime==FB_HALFTIME_ARMED);
        unsigned guard=0;
        while(m.phase==FB_LIVE_DEAD){assert(++guard<400);tick(1,idle());}
        assert(m.phase==FB_LIVE_CALL && m.conversion==1 && m.halftime==FB_HALFTIME_ARMED && !football_live_halftime_waiting(&m)); /* the try, not the wait */
        assert(football_live_special(&m,FB_SPECIAL_EXTRA_POINT));
        guard=0;
        while(m.phase!=FB_LIVE_DEAD){assert(++guard<6000);football_live_tick(&m,16,(FootballLiveInput){.pressed=m.phase==FB_LIVE_SET?FB_LIVE_ACTION:0u,.receiver=-1});}
        assert(m.conversion==0 && m.after==FB_AFTER_KICKOFF && m.rules.quarter==3 && m.halftime==FB_HALFTIME_ARMED);
        guard=0;
        while(m.halftime!=FB_HALFTIME_WAITING){assert(++guard<400 && m.phase==FB_LIVE_DEAD);tick(1,idle());}
        assert(m.phase==FB_LIVE_DEAD && m.after==FB_AFTER_KICKOFF && m.rules.score[FB_HOME]>=6);
        assert(football_live_halftime_continue(&m,NULL));
        assert(m.phase==FB_LIVE_SET && m.special==FB_SPECIAL_KICKOFF && m.halftime==FB_HALFTIME_DONE && m.after==FB_AFTER_NONE); /* the second half's kickoff, set up at once */
    }

    /* A match picked up in the second half has no half to wait for, and one with a late clock plays on to the end. */
    {
        begin(7);m.autoplay=1;m.rules.quarter=4;m.rules.seconds_left=30;football_live_halftime_arm(&m);assert(m.halftime==FB_HALFTIME_DONE);
        unsigned waits=0;whole_game(false,&waits);assert(waits==0 && m.phase==FB_LIVE_END);
    }

    /* The lineup given at the wait is the one the second half is played with: each slot's Pokemon on the field, each one's line and attributes where they were (by member). */
    for(uint32_t seed=1;seed<=12;++seed){
        to_half(seed);
        FootballLine lines[2][22];FootballAttributes units[2][22];memcpy(lines,m.lines,sizeof lines);memcpy(units,m.units,sizeof units);
        uint8_t old[22],lineup[22];memcpy(old,m.lineup[FB_HOME],22);memcpy(lineup,old,22);
        uint8_t away[22];memcpy(away,m.lineup[FB_AWAY],22);
        /* a bad lineup changes nothing: a repeat, a member past the 22, a short of one (a 255) */
        uint8_t bad[22];memcpy(bad,old,22);bad[3]=bad[4];assert(!football_live_halftime_continue(&m,bad) && m.halftime==FB_HALFTIME_WAITING && !memcmp(m.lineup[FB_HOME],old,22));
        memcpy(bad,old,22);bad[21]=22;assert(!football_live_halftime_continue(&m,bad) && m.halftime==FB_HALFTIME_WAITING && !memcmp(m.lineup[FB_HOME],old,22));
        memcpy(bad,old,22);bad[0]=255;assert(!football_live_halftime_continue(&m,bad) && m.halftime==FB_HALFTIME_WAITING && !memcmp(m.lineup[FB_HOME],old,22));
        /* swap the quarterback with a defensive end, a receiver with a safety, and two linemen */
        const unsigned a=seed%11,b=11+(seed*3)%11,c=(seed+4)%11,d=11+(seed*5+2)%11;
        uint8_t t=lineup[a];lineup[a]=lineup[b];lineup[b]=t;t=lineup[c];lineup[c]=lineup[d];lineup[d]=t;
        assert(football_live_halftime_continue(&m,lineup) && m.halftime==FB_HALFTIME_DONE && !memcmp(m.lineup[FB_HOME],lineup,22) && !memcmp(m.lineup[FB_AWAY],away,22));
        assert(!football_live_halftime_continue(&m,lineup) && !football_live_halftime_continue(&m,NULL)); /* only once */
        assert(m.phase==FB_LIVE_SET && m.special==FB_SPECIAL_KICKOFF && m.rules.quarter==3);
        const unsigned off=m.rules.offense;
        for(unsigned i=0;i<11;++i){
            /* the human's actors are the first eleven; the unit on the field is the offense's slots 0..10 or the defense's 11..21 */
            const unsigned home_actor=0,slot=off==FB_HOME?i:11+i;
            assert(m.actors[home_actor+i].home && m.actors[home_actor+i].roster==lineup[slot]);
            assert(m.actors[11+i].roster==m.lineup[FB_AWAY][off==FB_HOME?11+i:i]);
        }
        assert(!memcmp(lines,m.lines,sizeof lines) && !memcmp(units,m.units,sizeof units));
        /* and the half is played out, the lines still counting for the same Pokemon */
        unsigned waits=0;whole_game(false,&waits);assert(waits==0 && m.phase==FB_LIVE_END && m.halftime==FB_HALFTIME_DONE);
        for(unsigned i=0;i<22;++i){assert(m.lines[FB_HOME][i].carries>=lines[FB_HOME][i].carries && m.lines[FB_HOME][i].tackles>=lines[FB_HOME][i].tackles);}
    }

    printf("football halftime: arming, the wait (nothing moves, 40 games identical to unarmed ones), the try before the wait, a late pick-up and the second half's lineup passed\n");
    return 0;
}

#include "football_live_systems.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
/* Film Study (lorenzo 2026-12-18): a drive remembers the Run and Pass calls of the team with the ball; the third call of a kind is one stack, the
 * fourth two, the fifth and later three, and each stack makes the other team's eleven 8% better at speed, agility, tackling and hands for that
 * snap. These tests pin the ladder, where a drive starts and ends, the bonus itself on the actors (both ways), the undo, the screen's trends,
 * that nothing draws a random number, and, over many snaps, that three stacks really cost the offense yards. */
static FootballRoster roster;
static FootballLive m;
static unsigned checks;
#define CHECK(c) do{++checks;assert(c);}while(0)
static const FootballPlayId RUNS[3]={FB_RUN_INSIDE_ZONE,FB_RUN_POWER,FB_RUN_DIVE};
static const FootballPlayId PASSES[3]={FB_PASS_SLANTS,FB_PASS_CURLS,FB_PASS_STICK};
static void begin(FootballLive *x,uint32_t seed,FootballSide offense)
{
    assert(football_live_begin(x,&roster,seed,1));
    for(unsigned side_=0;side_<2;++side_)for(unsigned n_=0;n_<22;++n_)x->ability[side_][n_]=0; /* no summoners: these tests are about something else, weather has its own */
    x->autoplay=0;x->rules.offense=(uint8_t)offense;x->rules.down=1;x->rules.ball=40;x->rules.first_down_at=50;x->rules.quarter=2;x->rules.seconds_left=600;
    x->phase=FB_LIVE_CALL;
}
/* Make a call as if the last play had ended in the same drive; the stacks the snap carries. */
static unsigned call(FootballLive *x,FootballPlayId id)
{
    x->phase=FB_LIVE_CALL;
    const unsigned expected=football_live_film_stacks(x,football_playbook_get(id)->type);
    CHECK(football_live_call(x,id));
    CHECK(x->film_stacks==expected); /* the screen's question and the snap's answer agree */
    return x->film_stacks;
}
/* The numbers lorenzo approved on 2026-12-18 are written out here on purpose: retuning them means changing this test too. */
static unsigned boosted(unsigned v,unsigned stacks){const float r=floorf(v*(100.f+8.f*stacks)/100.f+.5f);return r>99.f?99:(unsigned)r;}
static void ladder(FootballSide offense)
{
    begin(&m,11,offense);
    /* Run, Run: not a habit yet. Third: one stack. Then two, three, and the cap holds. */
    static const unsigned run_stacks[7]={0,0,1,2,3,3,3};
    for(unsigned n=0;n<7;++n)CHECK(call(&m,RUNS[n%3])==run_stacks[n]);
    CHECK(m.film.calls[FB_FILM_RUN]==7 && m.film.calls[FB_FILM_PASS]==0);
    /* Passes in between have a count of their own: the first two are free even after seven runs. */
    CHECK(call(&m,PASSES[0])==0 && call(&m,PASSES[1])==0 && call(&m,PASSES[2])==1 && call(&m,RUNS[0])==3);
    /* Interleaved from a fresh drive: R P R P R P, the third of each is the first stack. */
    begin(&m,12,offense);
    static const unsigned mixed[6]={0,0,0,0,1,1};
    for(unsigned n=0;n<6;++n)CHECK(call(&m,n%2?PASSES[n/2]:RUNS[n/2])==mixed[n]);
}
static void drive_boundaries(void)
{
    /* The ball changes hands: the new drive starts clean, and so does the old team's next one. */
    begin(&m,21,FB_HOME);
    call(&m,RUNS[0]);call(&m,RUNS[1]);CHECK(call(&m,RUNS[2])==1);
    m.rules.offense=FB_AWAY;CHECK(football_live_film_stacks(&m,FB_PLAY_RUN)==0);
    CHECK(call(&m,RUNS[0])==0 && m.film.side==FB_AWAY && m.film.calls[FB_FILM_RUN]==1);
    m.rules.offense=FB_HOME;CHECK(call(&m,RUNS[0])==0 && m.film.side==FB_HOME && m.film.calls[FB_FILM_RUN]==1);
    /* Half time. */
    begin(&m,22,FB_HOME);m.rules.quarter=2;
    call(&m,PASSES[0]);call(&m,PASSES[1]);CHECK(call(&m,PASSES[2])==1);
    m.rules.quarter=3;CHECK(football_live_film_stacks(&m,FB_PLAY_PASS)==0 && call(&m,PASSES[0])==0 && m.film.half==1);
    /* A kick ends the drive, whoever takes it. */
    begin(&m,23,FB_HOME);
    call(&m,RUNS[0]);call(&m,RUNS[1]);CHECK(call(&m,RUNS[2])==1);
    m.phase=FB_LIVE_CALL;CHECK(football_live_special(&m,FB_SPECIAL_PUNT));
    CHECK(!m.film.live && m.film_stacks==0 && football_live_film_stacks(&m,FB_PLAY_RUN)==0);
    CHECK(call(&m,RUNS[0])==0 && m.film.calls[FB_FILM_RUN]==1);
    /* The two-point play is not part of a drive: no stack for it, nothing added. */
    begin(&m,24,FB_HOME);
    call(&m,RUNS[0]);call(&m,RUNS[1]);call(&m,RUNS[2]);
    FootballFilm before=m.film;m.conversion=2;m.phase=FB_LIVE_CALL;
    CHECK(football_live_call(&m,RUNS[0]) && m.film_stacks==0 && !memcmp(&before,&m.film,sizeof before));
    m.conversion=0;
    /* A try that is still to be chosen refuses a call, as before. */
    m.conversion=1;m.phase=FB_LIVE_CALL;CHECK(!football_live_call(&m,RUNS[0]));m.conversion=0;
}
static void bonus_on_actors(FootballSide offense)
{
    for(unsigned stacks=0;stacks<=3;++stacks){
        begin(&m,31+stacks,offense);
        /* One member at the ceiling and one near it, to see the 99 hold. */
        const unsigned def_side=1-offense;
        m.units[def_side][m.lineup[def_side][11]].spd=99;m.units[def_side][m.lineup[def_side][12]].cth=95;
        for(unsigned n=0;n<2+stacks && n<5;++n)call(&m,RUNS[n%3]);
        if(stacks)CHECK(m.film_stacks==stacks);else CHECK(m.film_stacks==0);
        const unsigned off=offense==FB_HOME?0:11,def=11-off;
        for(unsigned i=0;i<11;++i){
            const FootballAttributes *u=&m.units[def_side][m.lineup[def_side][i+11]],*d=&m.actors[def+i].attributes;
            CHECK(d->spd==boosted(u->spd,stacks) && d->agi==boosted(u->agi,stacks) && d->tak==boosted(u->tak,stacks) && d->cth==boosted(u->cth,stacks));
            /* the rest of a defender, and every attacker, are untouched */
            CHECK(d->str==u->str && d->sta==u->sta && d->thp==u->thp && d->tha==u->tha);
            const FootballAttributes *o=&m.units[offense][m.lineup[offense][i]],*a=&m.actors[off+i].attributes;
            CHECK(!memcmp(o,a,sizeof *o));
        }
        if(stacks)CHECK(m.actors[def].attributes.spd==99);
    }
    /* A kick is no read: after a habit, a punt lines up with the plain attributes. */
    begin(&m,40,offense);
    call(&m,RUNS[0]);call(&m,RUNS[1]);call(&m,RUNS[2]);call(&m,RUNS[0]);
    m.phase=FB_LIVE_CALL;CHECK(football_live_special(&m,FB_SPECIAL_PUNT) && m.film_stacks==0);
    const unsigned def=offense==FB_HOME?11:0;
    for(unsigned i=0;i<11;++i){
        const FootballAttributes *u=&m.units[1-offense][m.lineup[1-offense][i+11]];
        /* the kicking formation moves people about, so look the player up by his roster slot */
        for(unsigned k=0;k<22;++k)if(m.actors[k].roster==m.lineup[1-offense][i+11] && (k>=def && k<def+11))CHECK(!memcmp(&m.actors[k].attributes,u,sizeof *u));
    }
}
/* The formation of a kick never takes the bonus, whatever film_stacks holds. */
static void kick_ignores_stacks(void)
{
    begin(&m,45,FB_HOME);
    m.phase=FB_LIVE_CALL;CHECK(football_live_special(&m,FB_SPECIAL_PUNT));
    FootballLive copy=m;copy.film_stacks=3;football_live_film_apply(&copy,11);
    CHECK(!memcmp(copy.actors,m.actors,sizeof m.actors));
}
static void undo_takes_it_back(void)
{
    begin(&m,51,FB_HOME);
    call(&m,RUNS[0]);call(&m,RUNS[1]);
    m.phase=FB_LIVE_CALL;const FootballFilm before=m.film;
    /* the human's call is the third run: one stack, and the tally has it */
    CHECK(football_live_call(&m,RUNS[2]) && m.film_stacks==1 && m.film.calls[FB_FILM_RUN]==3);
    FootballLive first=m;
    CHECK(football_live_undo(&m));
    CHECK(m.film_stacks==0 && !memcmp(&m.film,&before,sizeof before));
    for(unsigned i=0;i<11;++i)CHECK(!memcmp(&m.actors[11+i].attributes,&m.units[FB_AWAY][m.lineup[FB_AWAY][i+11]],sizeof(FootballAttributes)));
    /* made again, even as another call: the same stacks, and one more call in the tally, not two */
    CHECK(football_live_call(&m,RUNS[2]) && m.film_stacks==1 && !memcmp(&m.film,&first.film,sizeof m.film) && !memcmp(m.actors,first.actors,sizeof m.actors));
    CHECK(football_live_undo(&m) && football_live_call(&m,PASSES[0]) && m.film_stacks==0 && m.film.calls[FB_FILM_RUN]==2 && m.film.calls[FB_FILM_PASS]==1);
    /* a kick can be taken back too */
    m.phase=FB_LIVE_CALL;m.film=before;
    CHECK(football_live_special(&m,FB_SPECIAL_PUNT) && !m.film.live && football_live_undo(&m) && !memcmp(&m.film,&before,sizeof before));
}
static void mirror_the_human_defends(void)
{
    /* The human is HOME. When the trainer has the ball, the human's call is the defense, and the human's eleven are the ones that read. */
    begin(&m,61,FB_AWAY);
    unsigned stacked=0;
    for(unsigned n=0;n<8;++n){
        m.phase=FB_LIVE_CALL;
        const FootballDefenseId d=(FootballDefenseId)(n%FB_DEF_COUNT);
        FootballLive peek=m;
        CHECK(football_live_defend(&m,d) && m.defense==d);
        const FootballPlayDefinition *p=football_playbook_get(m.play);
        CHECK(p && m.film.side==FB_AWAY);
        /* the stacks are those of the category the trainer called, from the calls before it */
        unsigned prior=peek.film.live && peek.film.side==FB_AWAY?peek.film.calls[p->type==FB_PLAY_PASS]:0;
        CHECK(m.film_stacks==(prior<2?0u:(prior-1>3?3u:prior-1)));
        for(unsigned i=0;i<11;++i){
            const FootballAttributes *base=&m.units[FB_HOME][m.lineup[FB_HOME][i+11]],*got=&m.actors[i].attributes;
            CHECK(got->spd==boosted(base->spd,m.film_stacks) && got->cth==boosted(base->cth,m.film_stacks));
        }
        stacked+=m.film_stacks>0;
    }
    CHECK(stacked>0); /* eight calls from the trainer by two kinds: somebody is read */
}
static void trends(void)
{
    /* Defense calls fall into Man, Zone and Blitz. */
    CHECK(football_live_film_scheme(FB_DEF_MAN)==FB_FILM_MAN && football_live_film_scheme(FB_DEF_COVER1_ROBBER)==FB_FILM_MAN);
    CHECK(football_live_film_scheme(FB_DEF_ZONE)==FB_FILM_ZONE && football_live_film_scheme(FB_DEF_COVER3)==FB_FILM_ZONE && football_live_film_scheme(FB_DEF_COVER4)==FB_FILM_ZONE);
    CHECK(football_live_film_scheme(FB_DEF_BLITZ)==FB_FILM_BLITZ && football_live_film_scheme(FB_DEF_ZONE_BLITZ)==FB_FILM_BLITZ && football_live_film_scheme(FB_DEF_COVER0)==FB_FILM_BLITZ);
    /* The human defends: his scheme is logged with each of the trainer's calls. */
    begin(&m,71,FB_AWAY);
    static const FootballDefenseId schemes[4]={FB_DEF_MAN,FB_DEF_COVER3,FB_DEF_ZONE_BLITZ,FB_DEF_COVER1_ROBBER};
    for(unsigned n=0;n<4;++n){m.phase=FB_LIVE_CALL;CHECK(football_live_defend(&m,schemes[n]));}
    uint8_t kinds[FB_FILM_PIPS+4];
    CHECK(football_live_film_defense_trend(&m,kinds,sizeof kinds)==4);
    CHECK(kinds[0]==FB_FILM_MAN && kinds[1]==FB_FILM_ZONE && kinds[2]==FB_FILM_BLITZ && kinds[3]==FB_FILM_MAN);
    CHECK(football_live_film_offense_trend(&m,kinds,sizeof kinds)==4);
    for(unsigned n=0;n<4;++n)CHECK(kinds[n]<=FB_FILM_PASS);
    /* Oldest first, the latest FB_FILM_PIPS when there are more, and never more than asked for. */
    begin(&m,72,FB_HOME);
    static const FootballPlayId script[11]={FB_RUN_DIVE,FB_PASS_SLANTS,FB_PASS_CURLS,FB_RUN_POWER,FB_RUN_DRAW,FB_PASS_STICK,FB_PASS_MESH,FB_RUN_TOSS,FB_PASS_FLOOD,FB_PASS_SMASH,FB_RUN_COUNTER};
    for(unsigned n=0;n<11;++n)call(&m,script[n]);
    CHECK(football_live_film_offense_trend(&m,kinds,sizeof kinds)==FB_FILM_PIPS);
    for(unsigned n=0;n<FB_FILM_PIPS;++n)CHECK(kinds[n]==(football_playbook_get(script[n+3])->type==FB_PLAY_PASS?FB_FILM_PASS:FB_FILM_RUN));
    CHECK(football_live_film_offense_trend(&m,kinds,3)==3 && kinds[2]==FB_FILM_RUN /* Counter */ && kinds[1]==FB_FILM_PASS /* Smash */);
    CHECK(football_live_film_offense_trend(&m,kinds,0)==0 && football_live_film_offense_trend(&m,NULL,3)==0);
    CHECK(m.film.calls[FB_FILM_RUN]==5 && m.film.calls[FB_FILM_PASS]==6); /* the count goes on past the pips */
    /* Not this possession's: nothing to show. */
    m.rules.offense=FB_AWAY;CHECK(football_live_film_offense_trend(&m,kinds,8)==0 && football_live_film_defense_trend(&m,kinds,8)==0);
    m.rules.offense=FB_HOME;m.rules.quarter=3;CHECK(football_live_film_offense_trend(&m,kinds,8)==0);
}
static void draws_no_random_number(void)
{
    begin(&m,81,FB_HOME);
    for(unsigned n=0;n<6;++n){
        m.phase=FB_LIVE_CALL;const uint32_t rng=m.rng;
        FootballLive copy=m;
        football_live_film_note(&copy,RUNS[n%3],true);
        CHECK(copy.rng==rng);
        football_live_film_note(&copy,RUNS[n%3],false);CHECK(copy.rng==rng && copy.film_stacks==0);
        football_live_call(&m,RUNS[n%3]);
    }
    /* A tally that has stacks and one that has none leave the match on the same random stream with the same defense and the same attackers:
     * only the eleven defenders' four numbers differ. */
    begin(&m,82,FB_HOME);FootballLive plain=m;
    m.film=(FootballFilm){.live=true,.side=FB_HOME,.half=0,.calls={4,0}};
    plain.film=(FootballFilm){.live=true,.side=FB_HOME,.half=0,.calls={0,0}};
    CHECK(football_live_call(&m,RUNS[0]) && football_live_call(&plain,RUNS[0]) && m.film_stacks==3 && plain.film_stacks==0);
    CHECK(m.rng==plain.rng && m.defense==plain.defense && !memcmp(m.actors,plain.actors,11*sizeof m.actors[0]) && memcmp(m.actors+11,plain.actors+11,11*sizeof m.actors[0]));
}
/* Over many snaps: a defense that has seen the call three times costs the offense yards. 1st and 10 at midfield, the same play each time, the
 * tally set up by hand so the only difference between the two runs is the stacks. */
static double mean_yards(bool passes,unsigned calls_before,unsigned seeds,unsigned *n_out)
{
    double yards=0;unsigned n=0;
    for(unsigned seed=0;seed<seeds;++seed)for(unsigned id=0;id<FB_PLAY_COUNT;++id){
        const FootballPlayDefinition *p=football_playbook_get((FootballPlayId)id);
        if((p->type==FB_PLAY_PASS)!=passes)continue;
        assert(football_live_begin(&m,&roster,1+seed*7717u,1));
        for(unsigned side_=0;side_<2;++side_)for(unsigned n_=0;n_<22;++n_)m.ability[side_][n_]=0; /* no summoners: these tests are about something else, weather has its own */
        for(unsigned i=0;i<22;++i)m.units[0][i]=m.units[1][i]; /* a mirror match: equal teams */
        m.autoplay=1;m.rules.offense=FB_HOME;m.rules.down=1;m.rules.ball=50;m.rules.first_down_at=60;m.rules.quarter=2;m.rules.seconds_left=600;
        m.rng^=id*2654435761u;if(!m.rng)m.rng=1;
        m.film=(FootballFilm){.live=true,.side=FB_HOME,.half=0,.calls={0,0}};m.film.calls[passes?FB_FILM_PASS:FB_FILM_RUN]=(uint8_t)calls_before;
        assert(football_live_call(&m,(FootballPlayId)id));
        unsigned before=m.snaps,guard=0;
        while(m.snaps==before){football_live_tick(&m,16,(FootballLiveInput){.receiver=-1});assert(++guard<100000);}
        yards+=(m.result.kind==FB_RESULT_RUN || m.result.kind==FB_RESULT_COMPLETE || m.result.kind==FB_RESULT_SACK)?m.result.yards:0;
        ++n;
    }
    *n_out=n;return yards/n;
}
static void costs_yards(void)
{
    unsigned n,n2;
    const double run_plain=mean_yards(false,1,120,&n),run_read=mean_yards(false,4,120,&n2); /* the 2nd call of its kind: no stack; the 5th: three */
    const double pass_plain=mean_yards(true,1,120,&n),pass_read=mean_yards(true,4,120,&n2);
    printf("film: run %.2f -> %.2f yd, pass %.2f -> %.2f yd per snap with three stacks (%u snaps each)\n",run_plain,run_read,pass_plain,pass_read,n2);
    CHECK(run_plain-run_read>.4 && pass_plain-pass_read>.6);
    /* A tally with nothing in it and one with a single call give the same yards: one call is no habit, and nothing else about the tally matters. */
    unsigned n3;const double run_none=mean_yards(false,0,120,&n3);
    CHECK(fabs(run_none-run_plain)<1e-9);
}
int main(void)
{
    assert(football_roster_init(&roster));roster.count=22;
    for(unsigned i=0;i<22;++i)roster.player[i].attributes=(FootballAttributes){60,60,60,60,60,60,60,60};
    CHECK(FB_FILM_BONUS_PERCENT==8 && FB_FILM_STACK_MAX==3 && FB_FILM_PIPS==8);
    ladder(FB_HOME);ladder(FB_AWAY);
    drive_boundaries();
    bonus_on_actors(FB_HOME);bonus_on_actors(FB_AWAY);
    kick_ignores_stacks();
    undo_takes_it_back();
    mirror_the_human_defends();
    trends();
    draws_no_random_number();
    costs_yards();
    printf("film study tests passed (%u checks)\n",checks);
    return 0;
}

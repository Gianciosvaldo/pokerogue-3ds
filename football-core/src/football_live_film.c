#include "football_live_systems.h"
#include <math.h>
#include <string.h>
/* Film Study (lorenzo 2026-12-18): see FootballFilm in football_live.h for the rules and football-core/LIVE.md for the numbers behind them.
 * Nothing here draws a random number, so a seed replays the same game with or without anyone looking at the tally. */
static unsigned half_of(const FootballLive *m){return m->rules.quarter>=3?1u:0u;}
/* True when the tally is the one of the drive being played: the team with the ball began it, in this half. */
static bool current(const FootballLive *m)
{
    const FootballFilm *f=&m->film;
    return f->live && f->side==m->rules.offense && f->half==half_of(m);
}
void football_live_film_reset(FootballLive *m)
{
    if(!m)return;
    memset(&m->film,0,sizeof m->film);m->film_stacks=0;
}
unsigned football_live_film_scheme(FootballDefenseId id)
{
    if(football_defense_is_blitz(id))return FB_FILM_BLITZ;
    return football_defense_is_zone(id)?FB_FILM_ZONE:FB_FILM_MAN;
}
unsigned football_live_film_stacks(const FootballLive *m,FootballPlayType category)
{
    if(!m || !current(m) || (unsigned)category>FB_FILM_PASS)return 0;
    /* The first two calls of a kind are not a habit yet; from the third on, every earlier call after the first is a stack. */
    const unsigned before=m->film.calls[category];
    if(before<2)return 0;
    return before-1>FB_FILM_STACK_MAX?FB_FILM_STACK_MAX:before-1;
}
static void push(uint8_t *pips,uint8_t *n,unsigned kind)
{
    if(*n==FB_FILM_PIPS){memmove(pips,pips+1,FB_FILM_PIPS-1);--*n;}
    pips[(*n)++]=(uint8_t)kind;
}
/* A scrimmage call has been made (the defense is already chosen): start the drive's tally when this is a new one, work out the stacks the
 * defense carries into the snap, and add the call. The try after a touchdown is not part of a drive. */
void football_live_film_note(FootballLive *m,FootballPlayId play,bool counts)
{
    const FootballPlayDefinition *p=football_playbook_get(play);
    m->film_stacks=0;
    if(!counts || !p)return;
    if(!current(m)){
        memset(&m->film,0,sizeof m->film);
        m->film.live=true;m->film.side=m->rules.offense;m->film.half=(uint8_t)half_of(m);
    }
    const unsigned category=p->type==FB_PLAY_PASS?FB_FILM_PASS:FB_FILM_RUN;
    m->film_stacks=(uint8_t)football_live_film_stacks(m,(FootballPlayType)category);
    if(m->film.calls[category]<255)++m->film.calls[category];
    push(m->film.off,&m->film.off_n,category);
    push(m->film.def,&m->film.def_n,football_live_film_scheme(m->defense));
}
/* The bonus itself: this snap's defenders, each stack FB_FILM_BONUS_PERCENT better at the four things a read helps with (getting there, turning,
 * the tackle and the hands), at most 99 like every attribute. */
void football_live_film_apply(FootballLive *m,unsigned defense_base)
{
    if(!m->film_stacks || m->special)return;
    const float percent=100.f+FB_FILM_BONUS_PERCENT*m->film_stacks;
    for(unsigned i=0;i<11;++i){
        FootballAttributes *a=&m->actors[defense_base+i].attributes;
        uint8_t *field[4]={&a->spd,&a->agi,&a->tak,&a->cth};
        for(unsigned k=0;k<4;++k){const float v=floorf(*field[k]*percent/100.f+.5f);*field[k]=(uint8_t)(v>99.f?99.f:v);}
    }
}
/* The latest `max` of the `n` kept calls, oldest of them first. */
static unsigned latest(const uint8_t *pips,unsigned n,uint8_t *kinds,unsigned max)
{
    const unsigned count=n<max?n:max;
    memcpy(kinds,pips+(n-count),count);
    return count;
}
unsigned football_live_film_offense_trend(const FootballLive *m,uint8_t *kinds,unsigned max)
{
    if(!m || !kinds || !max || !current(m))return 0;
    return latest(m->film.off,m->film.off_n,kinds,max);
}
unsigned football_live_film_defense_trend(const FootballLive *m,uint8_t *kinds,unsigned max)
{
    if(!m || !kinds || !max || !current(m))return 0;
    return latest(m->film.def,m->film.def_n,kinds,max);
}

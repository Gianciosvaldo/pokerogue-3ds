#include "football_career.h"
#include "football_weather.h"
#include <stdlib.h>
#include <string.h>
typedef struct { unsigned char *p;size_t n,cap;bool read,ok;unsigned version; } Stream;
static uint32_t crc(const unsigned char *p,size_t n){uint32_t v=~0u;while(n--){v^=*p++;for(unsigned i=0;i<8;++i)v=(v>>1)^(0xedb88320u & (0u-(v&1)));}return ~v;}
static uint32_t number(Stream *s,uint32_t v,uint32_t max)
{
    if(!s->ok || s->n>s->cap || s->cap-s->n<4){s->ok=false;return 0;}
    if(s->read){v=0;for(unsigned i=0;i<4;++i)v|=(uint32_t)s->p[s->n+i]<<(8*i);}else for(unsigned i=0;i<4;++i)s->p[s->n+i]=(unsigned char)(v>>(8*i));
    s->n+=4;if(v>max){s->ok=false;return 0;}return v;
}
#define N(x,max) do{(x)=number(s,(uint32_t)(x),max);}while(0)
static void state(Stream *s,FootballCareer *c)
{
    N(c->phase,FB_CAREER_END);N(c->round,FB_CAREER_ROUNDS);N(c->wins,FB_CAREER_ROUNDS);N(c->wallet,20000 /* thirteen wins of FB_CAREER_WIN_PAY come to 17875 */);N(c->seed,UINT32_MAX);
    unsigned mega=(unsigned)(c->mega+1);N(mega,22);c->mega=(int)mega-1;
    N(c->roster.count,22);unsigned cost=(unsigned)(c->roster.cost*1000+.5);N(cost,FB_ROSTER_BUDGET*1000);c->roster.cost=cost/1000.0;
    unsigned seen=0;
    for(unsigned i=0;i<c->roster.count;++i){
        N(c->roster.lineup[i],21);N(c->roster.speed[i],20);N(c->roster.strength[i],20);N(c->roster.mega_item[i],INT16_MAX);
        if(seen&(1u<<c->roster.lineup[i]))s->ok=false;
        seen|=1u<<c->roster.lineup[i];
        size_t length=0;
        if(!s->read){
            gc_football_new(c->scratch,NULL,"live-save",c->seed+i);c->scratch->party[0]=c->roster.mon[i];c->scratch->n_party=1;c->scratch->party_order[0]=0;c->scratch->screen.kind=GC_SCREEN_NONE;
            if(s->cap-s->n>=4)length=gc_football_roster_save(c->scratch,s->p+s->n+4,s->cap-s->n-4);
        }
        unsigned packet=number(s,(uint32_t)length,65536);
        if(!packet || packet>s->cap-s->n){s->ok=false;return;}
        if(s->read){if(!gc_football_roster_load(c->scratch,NULL,s->p+s->n,packet) || c->scratch->n_party!=1){s->ok=false;return;}c->roster.mon[i]=c->scratch->party[0];}
        s->n+=packet;
    }
    for(unsigned i=0;i<3;++i){N(c->prices[i],1000);N(c->sold[i],1);}
    unsigned target=(unsigned)(c->stone_target+1);N(target,22);c->stone_target=(int)target-1;N(c->stone_item,INT16_MAX);
    if(s->version>=2){
        /* The evolution items on sale (an older save has none). */
        N(c->evo_count,FB_SHOP_EVO_MAX);
        for(unsigned i=0;i<c->evo_count;++i){
            const FootballEvoOffer o=c->evo[i];unsigned member=o.member,item=o.item,st=o.state,species=o.species,price=o.price;
            N(member,21);N(item,255);N(st,FB_EVO_VOID);N(species,UINT16_MAX);N(price,5000);
            if(!item || !species || !price)s->ok=false;
            /* Only a read changes the offer: a save that fails leaves the career as it was. */
            if(s->read)c->evo[i]=(FootballEvoOffer){.member=(uint8_t)member,.item=(uint8_t)item,.state=(uint8_t)st,.species=(uint16_t)species,.price=(uint16_t)price};
        }
    }
    if(s->version>=3){
        /* The second mega stone offer (an older save has one at most). */
        N(c->prices[3],1000);N(c->sold[3],1);
        unsigned target2=(unsigned)(c->stone2_target+1);N(target2,22);c->stone2_target=(int)target2-1;N(c->stone2_item,INT16_MAX);
    }
    /* The other vitamins (version 4): their boosts, how many of each were bought this round, and the price of the new ones. A save before that
     * has bought a Carbos or Protein at most once (its sold flag) and never the others. */
    static const unsigned vitamin_offers[6]={0,1,4,5,6,7};
    if(s->version>=4){
        for(unsigned i=0;i<c->roster.count;++i){N(c->roster.stamina[i],FB_BOOST_MAX);N(c->roster.tackling[i],FB_BOOST_MAX);N(c->roster.accuracy[i],FB_BOOST_MAX);N(c->roster.catching[i],FB_BOOST_MAX);}
        for(unsigned k=0;k<6;++k)N(c->bought[vitamin_offers[k]],FB_VITAMIN_LIMIT);
        for(unsigned k=2;k<6;++k)N(c->prices[vitamin_offers[k]],1000);
    }else{
        c->bought[0]=c->sold[0];c->bought[1]=c->sold[1];
        for(unsigned k=2;k<6;++k)c->prices[vitamin_offers[k]]=c->prices[0];
    }
    {   /* The three vitamins of a shop are in all, not of each kind: a save with more is not one this game made. */
        unsigned total=0;for(unsigned k=0;k<6;++k)total+=c->bought[vitamin_offers[k]];
        if(total>FB_VITAMIN_LIMIT)s->ok=false;
        for(unsigned k=0;k<6;++k)c->sold[vitamin_offers[k]]=total>=FB_VITAMIN_LIMIT;
    }
    if(c->phase==FB_CAREER_MATCH){
        FootballLive *m=&c->live;FootballRules *r=&m->rules;
        N(m->rng,UINT32_MAX);N(m->snaps,4096);
        N(r->score[0],10000);N(r->score[1],10000);N(r->seconds_left,120);N(r->quarter,5);N(r->offense,1);N(r->down,4);N(r->ball,99);N(r->first_down_at,100);N(r->overtime_drives,7);N(r->tiebreak_side,1);
        if(!m->rng || !r->quarter || !r->down || !r->ball || r->first_down_at<=r->ball || (r->quarter<5 && !r->seconds_left))s->ok=false;
        for(unsigned team=0;team<2;++team)for(unsigned i=0;i<22;++i){
            uint8_t *a=(uint8_t *)&m->units[team][i];for(unsigned k=0;k<sizeof(FootballAttributes);++k){N(a[k],99);if(!a[k])s->ok=false;}
            m->lineup[team][i]=team?(uint8_t)i:c->roster.lineup[i];
        }
        for(unsigned i=0;i<22;++i){N(m->away_species[i],UINT16_MAX);N(m->away_form[i],255);
            if(s->read){bool found=false;for(unsigned j=0;j<PR_FORM_COUNT;++j)if(pr_forms[j].species==m->away_species[i] && pr_forms[j].form_index==m->away_form[i])found=true;if(!found)s->ok=false;}
        }
        if(s->version>=5){
            /* The field (version 5): what is in force and who has used their ability; an older save has none. */
            FootballField *f=&m->field;N(f->weather,FB_WEATHER_COUNT-1);N(f->terrain,FB_TERRAIN_COUNT-1);N(f->locked,1);N(f->half,2);N(f->weather_side,1);N(f->terrain_side,1);
            N(f->used[0],0x3fffffu);N(f->used[1],0x3fffffu);
            if((f->locked && !f->weather) || ((f->weather || f->terrain)!=(f->half!=0)))s->ok=false;
        }
        if(s->version>=6){
            /* The stat lines of the human's eleven and bench (version 6), by member; the yards are saved from 0 so every word is unsigned. The opponent's are not saved, and an older save has none. */
#define LINE_COUNT(f) N(l->f,UINT16_MAX);
#define LINE_YARDS(f) {unsigned v=(unsigned)((int)l->f+32768);N(v,UINT16_MAX);l->f=(int16_t)((int)v-32768);}
            for(unsigned i=0;i<22;++i){
                FootballLine *l=&m->lines[FB_HOME][i];
                FB_LINE_COUNT_FIELDS(LINE_COUNT) FB_LINE_YARD_FIELDS(LINE_YARDS)
                /* A catch, an interception and a sack are each one of the throws, a tackle behind the line one of the tackles, and a made kick one of the tries. */
                if(l->pass_cmp+l->pass_int>l->pass_att || l->tackles_loss>l->tackles || l->fg_made>l->fg_att || l->xp_made>l->xp_att)s->ok=false;
            }
#undef LINE_COUNT
#undef LINE_YARDS
        }
        r->td_points=6;m->phase=FB_LIVE_CALL;m->pending_receiver=-1;c->seen_snaps=m->snaps;
        if(s->read){
            /* Setting up the formation draws from the match RNG (run lane, CPU scheme); a resumed match must continue from the saved stream. */
            uint32_t rng=m->rng;
            if(!football_live_call(m,FB_PASS_SLANTS))s->ok=false;
            m->rng=rng;m->phase=FB_LIVE_CALL;
            football_live_film_reset(m); /* the call above only set the picture up: a resumed drive starts with a clean tally */
        }
    }
}
#undef N
bool football_career_save_ready(const FootballCareer *c)
{
    return c && c->scratch && c->roster.count==22 && (c->phase==FB_CAREER_LINEUP || c->phase==FB_CAREER_READY || c->phase==FB_CAREER_SHOP || c->phase==FB_CAREER_END || (c->phase==FB_CAREER_MATCH && c->live.phase==FB_LIVE_CALL && !c->live.conversion));
}
size_t football_career_save(FootballCareer *c,void *buffer,size_t capacity)
{
    if(!football_career_save_ready(c) || !buffer || capacity<4096 || capacity>FB_CAREER_SAVE_MAX)return 0;
    Stream s={buffer,20,capacity,false,true,6};state(&s,c);if(!s.ok)return 0;
    Stream header={buffer,8,20,false,true,6};number(&header,6,6);number(&header,(uint32_t)s.n,FB_CAREER_SAVE_MAX);number(&header,crc((unsigned char *)buffer+20,s.n-20),UINT32_MAX);memcpy(buffer,"PRFBLIVE",8);c->scratch->sys=c->profile;return s.n;
}
bool football_career_load(FootballCareer *c,gc_run *scratch,gc_system *profile,const void *buffer,size_t length)
{
    if(!c || !scratch || !profile || !buffer || length<20 || length>FB_CAREER_SAVE_MAX || memcmp(buffer,"PRFBLIVE",8))return false;
    Stream s={(unsigned char *)buffer,8,length,true,true,0};unsigned version=number(&s,0,6),size=number(&s,0,FB_CAREER_SAVE_MAX),sum=number(&s,0,UINT32_MAX);
    if(!s.ok || version<1 || version>6 || size!=length || sum!=crc((const unsigned char *)buffer+20,length-20))return false;
    FootballCareer *copy=calloc(1,sizeof *copy);if(!copy)return false;
    s.version=version;bool valid=football_career_new(copy,scratch,NULL,1);state(&s,copy);
    valid=valid && s.ok && s.n==length && copy->round>0 && copy->seed && football_career_save_ready(copy) && copy->wins<=copy->round;
    if((copy->phase==FB_CAREER_READY || copy->phase==FB_CAREER_LINEUP || copy->phase==FB_CAREER_MATCH) && copy->wins+1!=copy->round)valid=false;
    if(copy->phase==FB_CAREER_SHOP && copy->wins!=copy->round)valid=false;
    for(unsigned i=0;valid && i<22;++i){
        if(!football_roster_refresh(&copy->roster,i))valid=false;
        gc_starter original;
        if(profile && !football_roster_starter(profile,copy->roster.mon[i].met_species,&original))valid=false;
        if(copy->roster.mega_item[i]){gc_football_new(scratch,NULL,"check-mega",1);scratch->party[0]=copy->roster.mon[i];scratch->n_party=1;if(!gc_football_mega_form(scratch,0,copy->roster.mega_item[i]))valid=false;}
    }
    if(valid && copy->mega>=0 && !copy->roster.mega_item[copy->mega])valid=false;
    if(valid && copy->phase==FB_CAREER_MATCH){
        /* Each member's ability is worked out again from the roster, the opponent's forms and the round's seed (the same seed football_career_start gave the match). */
        football_weather_prepare(&copy->live,&copy->roster,copy->seed+copy->round*104729u);
        if(copy->mega>=0){
            gc_football_new(scratch,NULL,"match-mega",1);scratch->party[0]=copy->roster.mon[copy->mega];scratch->n_party=1;
            const pr_form *mega_form=gc_football_mega_form(scratch,0,copy->roster.mega_item[copy->mega]);
            if(!mega_form)valid=false;else football_weather_set_form(&copy->live,FB_HOME,(unsigned)copy->mega,mega_form->type1,mega_form->type2,mega_form->ability1);
        }
    }
    for(unsigned offer=2;valid && offer<2+FB_SHOP_STONES;++offer){
        const int target=football_career_stone_target(copy,offer);
        if(target<0)continue;
        gc_football_new(scratch,NULL,"check-offer",1);scratch->party[0]=copy->roster.mon[target];scratch->n_party=1;
        if(!gc_football_mega_form(scratch,0,football_career_stone_item(copy,offer)))valid=false;
    }
    if(valid && copy->stone_target>=0 && copy->stone_target==copy->stone2_target)valid=false; /* two different holders */
    /* An evolution offer exists only in the shop, and holds only while its member can still use the item. */
    if(valid && copy->phase!=FB_CAREER_SHOP && copy->evo_count)valid=false;
    if(valid){
        copy->profile=profile;
        for(unsigned i=0;valid && i<copy->evo_count;++i)if(copy->evo[i].state==FB_EVO_OFFER && !football_career_evo_valid(copy,&copy->evo[i]))valid=false;
    }
    if(valid){copy->profile=profile;*c=*copy;scratch->sys=profile;}
    free(copy);return valid;
}

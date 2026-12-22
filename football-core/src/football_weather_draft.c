#include "football_weather_draft.h"
#include "gc/data.h"
#include <stdio.h>
#include <string.h>
unsigned football_draft_abilities(const gc_system *profile,unsigned species,uint8_t slots[3],uint16_t abilities[3])
{
    unsigned n=0;
    for(unsigned slot=0;slot<3;++slot){
        gc_starter starter;
        if(!football_roster_starter_slot(profile,species,slot,&starter))continue;
        const unsigned ability=football_weather_slot_ability(species,0,slot);
        bool seen=!ability;
        for(unsigned i=0;i<n;++i)seen|=abilities[i]==ability;
        if(seen)continue;
        slots[n]=(uint8_t)slot;abilities[n]=(uint16_t)ability;++n;
    }
    return n;
}
static unsigned role_of(unsigned ability){return football_weather_ability_role(ability,NULL,0,NULL,0);}
/* The ability a form brings in `slot`, or with `passive` its passive when that does more: the role, the ability, and whether it is the passive. */
static unsigned best_of(unsigned species,unsigned form,unsigned slot,bool passive,unsigned *ability,bool *is_passive)
{
    unsigned id=football_weather_slot_ability(species,form,slot),role=role_of(id);*is_passive=false;
    if(passive){ /* the passive shows only when it does more than the ability does; one that sets a condition is the top role, so it stays (as in the match) */
        const unsigned other=football_weather_form_passive(species,form),other_role=role_of(other);
        if(other_role>role){id=other;role=other_role;*is_passive=true;}
    }
    *ability=id;return role;
}
/* What the forms `species` evolves into bring in `slot`: the best role, the first found (a depth-first walk of the evolution table, never deeper than four). */
static void later(unsigned species,unsigned slot,bool passive,unsigned depth,FootballWeatherNote *out)
{
    if(depth>=4)return;
    for(int i=0;i<gc_species_evo_count;++i){
        if(gc_species_evos[i].id!=species)continue;
        for(unsigned k=0;k<gc_species_evos[i].n;++k){
            const gc_evo *e=&gc_evo_data[gc_species_evos[i].start+k];
            unsigned ability;bool is_passive;
            const unsigned role=best_of(e->species,e->evo_form>0?(unsigned)e->evo_form:0,slot,passive,&ability,&is_passive);
            if(role>out->later){out->later=(uint8_t)role;out->later_ability=(uint16_t)ability;out->later_species=e->species;out->later_passive=is_passive;}
            later(e->species,slot,passive,depth+1,out);
        }
    }
}
void football_weather_draft_note(unsigned species,unsigned slot,bool passive,FootballWeatherNote *out)
{
    if(!out)return;
    memset(out,0,sizeof *out);
    unsigned ability;bool is_passive;
    out->now=(uint8_t)best_of(species,0,slot,passive,&ability,&is_passive);out->now_ability=(uint16_t)ability;out->now_passive=is_passive;
    later(species,slot,passive,0,out);
}
void football_weather_draft_summary(const gc_system *profile,unsigned species,FootballWeatherNote *out)
{
    if(!out)return;
    memset(out,0,sizeof *out);
    uint8_t slots[3];uint16_t abilities[3];const unsigned n=football_draft_abilities(profile,species,slots,abilities);
    const bool passive=football_roster_passive_on(profile,species);
    for(unsigned i=0;i<n;++i){
        FootballWeatherNote note;football_weather_draft_note(species,slots[i],passive,&note);
        if(note.now>out->now){out->now=note.now;out->now_ability=note.now_ability;out->now_passive=note.now_passive;}
        if(note.later>out->later){out->later=note.later;out->later_ability=note.later_ability;out->later_species=note.later_species;out->later_passive=note.later_passive;}
    }
}
static int8_t clamp8(int v){return (int8_t)(v<-127?-127:v>127?127:v);}
unsigned football_weather_draft_effects(const FootballAttributes *base,int type1,int type2,unsigned ability,unsigned passive,FootballDraftEffect out[FB_DRAFT_EFFECT_MAX])
{
    if(!base || !out)return 0;
    unsigned n=0;
    for(unsigned c=1;c<FB_WEATHER_COUNT+FB_TERRAIN_COUNT-1;++c){
        const bool weather=c<FB_WEATHER_COUNT;const unsigned value=weather?c:c-(FB_WEATHER_COUNT-1);
        FootballAttributes now;football_weather_preview(base,type1,type2,ability,passive,weather?value:0,weather?0:value,&now);
        const int d[8]={(int)now.spd-base->spd,(int)now.agi-base->agi,(int)now.str-base->str,(int)now.tak-base->tak,(int)now.sta-base->sta,(int)now.thp-base->thp,(int)now.tha-base->tha,(int)now.cth-base->cth};
        bool changed=false;for(unsigned i=0;i<8;++i)changed|=d[i]!=0;
        if(!changed)continue;
        FootballDraftEffect *e=&out[n++];e->kind=weather?1:2;e->value=(uint8_t)value;
        for(unsigned i=0;i<8;++i)e->delta[i]=clamp8(d[i]);
    }
    return n;
}
const char *football_weather_draft_effect_name(const FootballDraftEffect *effect)
{
    if(!effect)return "";
    return effect->kind==1?football_weather_name(effect->value):effect->kind==2?football_terrain_name(effect->value):"";
}
/* "All -5" or "All -6 to -12" for attributes [from, to) that all changed the same way (`skip`, when below `to`, is left out), the smaller change first. */
static void group(FootballDraftDelta *out,const char *name,const int8_t *delta,unsigned from,unsigned to,unsigned skip)
{
    int lo=127,hi=0,sign=0;
    for(unsigned i=from;i<to;++i){
        if(i==skip)continue;
        const int a=delta[i]<0?-delta[i]:delta[i];if(a<lo)lo=a;if(a>hi)hi=a;if(!sign)sign=delta[i]<0?-1:1;
    }
    if(lo==hi)snprintf(out->text,sizeof out->text,"%s %+d",name,sign*lo);else snprintf(out->text,sizeof out->text,"%s %+d to %+d",name,sign*lo,sign*hi);
    out->sign=(int8_t)sign;
}
static bool one_way(const int8_t *delta,unsigned from,unsigned to)
{
    for(unsigned i=from;i<to;++i)if(!delta[i] || (delta[i]<0)!=(delta[from]<0))return false;
    return true;
}
static int magnitude(int8_t d){return d<0?-d:d;}
static void alone(FootballDraftDelta *out,unsigned k,int8_t delta)
{
    static const char *const labels[8]={"SPD","AGI","STR","TAK","STA","THP","THA","CTH"};
    snprintf(out->text,sizeof out->text,"%s %+d",labels[k],delta);out->sign=delta<0?-1:1;
}
/* An attribute that stands out of a group of five by at least this many points is told on its own (a speed ability among a Ground type's +15%). */
enum { STANDS_OUT=3 };
unsigned football_weather_draft_deltas(const FootballDraftEffect *effect,FootballDraftDelta out[8])
{
    if(!effect || !out)return 0;
    unsigned n=0,from=0,skip=8;
    if(one_way(effect->delta,0,8)){group(&out[0],"All",effect->delta,0,8,8);return 1;}
    /* All eight changed and five or more by the same amount: the few that differ one by one, then the rest as one ("SPD +7, Others -5") */
    {
        bool every=true;for(unsigned i=0;i<8;++i)every&=effect->delta[i]!=0;
        int common=0;unsigned most=0;
        for(unsigned i=0;i<8 && every;++i){unsigned c=0;for(unsigned k=0;k<8;++k)c+=effect->delta[k]==effect->delta[i];if(c>most){most=c;common=effect->delta[i];}}
        if(every && most>=5){
            for(unsigned i=0;i<8;++i)if(effect->delta[i]!=common)alone(&out[n++],i,effect->delta[i]);
            snprintf(out[n].text,sizeof out[n].text,"Others %+d",common);out[n].sign=common<0?-1:1;
            return n+1;
        }
    }
    if(one_way(effect->delta,0,5)){
        unsigned top=0;for(unsigned k=1;k<5;++k)if(magnitude(effect->delta[k])>magnitude(effect->delta[top]))top=k;
        int second=0;for(unsigned k=0;k<5;++k)if(k!=top && magnitude(effect->delta[k])>second)second=magnitude(effect->delta[k]);
        if(magnitude(effect->delta[top])-second>=STANDS_OUT){alone(&out[n++],top,effect->delta[top]);skip=top;}
        group(&out[n++],skip<8?"Other physical":"Physical",effect->delta,0,5,skip);from=5;
    }
    for(unsigned i=from;i<8;++i){
        if(!effect->delta[i])continue;
        alone(&out[n++],i,effect->delta[i]);
    }
    return n;
}

#include "football_weather_draft.h"
#include "gc/data.h"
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
/* What the forms `species` evolves into bring in `slot`: the best role, the first found (a depth-first walk of the evolution table, never deeper than four). */
static void later(unsigned species,unsigned slot,unsigned depth,FootballWeatherNote *out)
{
    if(depth>=4)return;
    for(int i=0;i<gc_species_evo_count;++i){
        if(gc_species_evos[i].id!=species)continue;
        for(unsigned k=0;k<gc_species_evos[i].n;++k){
            const gc_evo *e=&gc_evo_data[gc_species_evos[i].start+k];
            const unsigned ability=football_weather_slot_ability(e->species,e->evo_form>0?(unsigned)e->evo_form:0,slot),role=role_of(ability);
            if(role>out->later){out->later=(uint8_t)role;out->later_ability=(uint16_t)ability;out->later_species=e->species;}
            later(e->species,slot,depth+1,out);
        }
    }
}
void football_weather_draft_note(unsigned species,unsigned slot,FootballWeatherNote *out)
{
    if(!out)return;
    memset(out,0,sizeof *out);
    const unsigned ability=football_weather_slot_ability(species,0,slot);
    out->now=(uint8_t)role_of(ability);out->now_ability=(uint16_t)ability;
    later(species,slot,0,out);
}
void football_weather_draft_summary(const gc_system *profile,unsigned species,FootballWeatherNote *out)
{
    if(!out)return;
    memset(out,0,sizeof *out);
    uint8_t slots[3];uint16_t abilities[3];const unsigned n=football_draft_abilities(profile,species,slots,abilities);
    for(unsigned i=0;i<n;++i){
        FootballWeatherNote note;football_weather_draft_note(species,slots[i],&note);
        if(note.now>out->now){out->now=note.now;out->now_ability=note.now_ability;}
        if(note.later>out->later){out->later=note.later;out->later_ability=note.later_ability;out->later_species=note.later_species;}
    }
}

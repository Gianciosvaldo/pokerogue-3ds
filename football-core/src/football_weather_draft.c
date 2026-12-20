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

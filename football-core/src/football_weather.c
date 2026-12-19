#include "football_weather.h"
#include "football_live_systems.h"
#include "pr_enums.h"
const char *football_weather_name(unsigned weather)
{
    static const char *const names[FB_WEATHER_COUNT]={"Clear","Harsh sunlight","Rain","Sandstorm","Strong winds"};
    return weather<FB_WEATHER_COUNT?names[weather]:"";
}
const char *football_terrain_name(unsigned terrain)
{
    static const char *const names[FB_TERRAIN_COUNT]={"None","Electric Terrain","Grassy Terrain","Misty Terrain","Psychic Terrain"};
    return terrain<FB_TERRAIN_COUNT?names[terrain]:"";
}
bool football_field_ability(unsigned ability,FootballFieldOption *out)
{
    FootballFieldOption o={.ability=(uint16_t)ability};
    switch(ability){
    case ABILITY_ID_DRIZZLE:o.action=FB_FIELD_SET_WEATHER;o.value=FB_WEATHER_RAIN;break;
    case ABILITY_ID_DROUGHT:case ABILITY_ID_ORICHALCUM_PULSE:o.action=FB_FIELD_SET_WEATHER;o.value=FB_WEATHER_SUN;break;
    case ABILITY_ID_SAND_STREAM:case ABILITY_ID_SAND_SPIT:o.action=FB_FIELD_SET_WEATHER;o.value=FB_WEATHER_SAND;break;
    case ABILITY_ID_DESOLATE_LAND:o.action=FB_FIELD_SET_WEATHER;o.value=FB_WEATHER_SUN;o.locked=1;break;
    case ABILITY_ID_PRIMORDIAL_SEA:o.action=FB_FIELD_SET_WEATHER;o.value=FB_WEATHER_RAIN;o.locked=1;break;
    case ABILITY_ID_DELTA_STREAM:o.action=FB_FIELD_SET_WEATHER;o.value=FB_WEATHER_WINDS;o.locked=1;break;
    case ABILITY_ID_ELECTRIC_SURGE:case ABILITY_ID_HADRON_ENGINE:o.action=FB_FIELD_SET_TERRAIN;o.value=FB_TERRAIN_ELECTRIC;break;
    case ABILITY_ID_GRASSY_SURGE:case ABILITY_ID_SEED_SOWER:o.action=FB_FIELD_SET_TERRAIN;o.value=FB_TERRAIN_GRASSY;break;
    case ABILITY_ID_MISTY_SURGE:o.action=FB_FIELD_SET_TERRAIN;o.value=FB_TERRAIN_MISTY;break;
    case ABILITY_ID_PSYCHIC_SURGE:o.action=FB_FIELD_SET_TERRAIN;o.value=FB_TERRAIN_PSYCHIC;break;
    case ABILITY_ID_CLOUD_NINE:case ABILITY_ID_AIR_LOCK:o.action=FB_FIELD_CLEAR_WEATHER;break;
    default:return false;
    }
    if(out)*out=o;
    return true;
}
static uint32_t mix(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;}
static const pr_form *find_form(unsigned species,unsigned form)
{
    for(unsigned j=0;j<PR_FORM_COUNT;++j)if(pr_forms[j].species==species && pr_forms[j].form_index==form)return &pr_forms[j];
    return NULL;
}
void football_weather_prepare(FootballLive *m,const FootballRoster *r,uint32_t seed)
{
    if(!m || !r)return;
    for(unsigned i=0;i<22;++i){
        const pr_form *f=find_form(r->mon[i].b.species,r->mon[i].b.form);
        unsigned slot=r->mon[i].ability_index;
        m->ability[FB_HOME][i]=!f?0:slot==2 && f->ability_hidden?f->ability_hidden:slot>=1 && f->ability2?f->ability2:f->ability1;
        /* The opponent's Pokemon have no slot of their own: one of the form's distinct abilities, by a hash of the seed. */
        f=find_form(m->away_species[i],m->away_form[i]);
        uint16_t list[3];unsigned n=0;
        if(f){
            const uint16_t all[3]={f->ability1,f->ability2,f->ability_hidden};
            for(unsigned k=0;k<3;++k){bool seen=!all[k];for(unsigned j=0;j<n;++j)seen|=list[j]==all[k];if(!seen)list[n++]=all[k];}
        }
        m->ability[FB_AWAY][i]=n?list[mix(seed^((i+1)*0x9E3779B1u))%n]:0;
    }
}
void football_weather_set_ability(FootballLive *m,unsigned side,unsigned member,unsigned ability)
{
    if(m && side<2 && member<22)m->ability[side][member]=(uint16_t)ability;
}
unsigned football_weather_half(const FootballLive *m){return m && m->rules.quarter>=3?2:1;}
void football_weather_expire(FootballLive *m)
{
    FootballField *f=&m->field;
    if((f->weather || f->terrain) && f->half!=football_weather_half(m)){f->weather=FB_WEATHER_CLEAR;f->terrain=FB_TERRAIN_NONE;f->locked=0;f->half=0;}
}
unsigned football_weather_options(const FootballLive *m,unsigned side,FootballFieldOption out[22])
{
    if(!m || side>1 || !out)return 0;
    const FootballField *f=&m->field;unsigned n=0;
    for(unsigned i=0;i<22;++i){
        FootballFieldOption o;
        if((f->used[side]>>i)&1u || !football_field_ability(m->ability[side][i],&o))continue;
        o.member=(uint8_t)i;
        if(o.action==FB_FIELD_SET_WEATHER && (f->locked || f->weather==o.value))continue;
        if(o.action==FB_FIELD_SET_TERRAIN && f->terrain==o.value)continue;
        if(o.action==FB_FIELD_CLEAR_WEATHER && (!f->weather || f->locked))continue;
        out[n++]=o;
    }
    return n;
}
bool football_weather_choose(FootballLive *m,unsigned side,int member)
{
    if(!m || side>1)return false;
    if(member<0){m->field.pending[side]=0;return true;}
    FootballFieldOption o[22];unsigned n=football_weather_options(m,side,o);
    for(unsigned i=0;i<n;++i)if(o[i].member==member){m->field.pending[side]=(uint8_t)(member+1);return true;}
    return false;
}
/* The CPU uses a summoner when nothing of that kind is in force, or when the other team set what is. It sets a weather before a terrain, never
 * clears one, and never reads what the human picked. */
static unsigned cpu_pick(const FootballLive *m,unsigned side)
{
    const FootballField *f=&m->field;FootballFieldOption o[22];unsigned n=football_weather_options(m,side,o);
    for(unsigned i=0;i<n;++i)if(o[i].action==FB_FIELD_SET_WEATHER && (!f->weather || f->weather_side!=side))return o[i].member+1u;
    for(unsigned i=0;i<n;++i)if(o[i].action==FB_FIELD_SET_TERRAIN && (!f->terrain || f->terrain_side!=side))return o[i].member+1u;
    return 0;
}
typedef struct { uint8_t side;FootballFieldOption o; } Act;
/* One kind of condition: the acts that try to set it this play. The slowest summoner's stays (a locked weather beats an unlocked one), the
 * others are announced first; a tie goes by the match's random stream. */
static void resolve(FootballLive *m,Act *acts,unsigned n,bool weather)
{
    Act mine[2];unsigned k=0;
    for(unsigned i=0;i<n;++i)if((acts[i].o.action!=FB_FIELD_SET_TERRAIN)==weather)mine[k++]=acts[i];
    if(!k)return;
    FootballField *f=&m->field;
    unsigned win=0;
    if(k==2){
        bool locked0=mine[0].o.locked,locked1=mine[1].o.locked;
        unsigned s0=m->units[mine[0].side][mine[0].o.member].spd,s1=m->units[mine[1].side][mine[1].o.member].spd;
        if(locked0!=locked1)win=locked0?0:1;
        else if(s0!=s1)win=s0<s1?0:1;
        else win=football_live_random(m)&1;
    }
    for(unsigned i=0;i<k;++i)f->used[mine[i].side]|=1u<<mine[i].o.member;
    for(unsigned i=0;i<k;++i){
        const unsigned who=k==2 && i==0?1-win:k==2?win:0; /* the overridden one is announced first, the one that stays last */
        const Act *a=&mine[who];
        f->note[f->notes++]=(FootballFieldNote){a->side,a->o.member,a->o.action,a->o.value,(uint8_t)(who==win)};
    }
    const Act *w=&mine[win];
    if(weather){
        f->weather=w->o.action==FB_FIELD_CLEAR_WEATHER?FB_WEATHER_CLEAR:w->o.value;
        f->locked=w->o.action==FB_FIELD_CLEAR_WEATHER?0:w->o.locked;f->weather_side=w->side;
    }else{f->terrain=w->o.value;f->terrain_side=w->side;}
    f->half=(uint8_t)(f->weather || f->terrain?football_weather_half(m):0);
}
void football_weather_commit(FootballLive *m)
{
    if(!m)return;
    FootballField *f=&m->field;f->notes=0;
    for(unsigned side=0;side<2;++side)if(football_live_cpu(m,(FootballSide)side))f->pending[side]=(uint8_t)cpu_pick(m,side);
    Act acts[2];unsigned n=0;
    for(unsigned side=0;side<2;++side){
        if(!f->pending[side])continue;
        FootballFieldOption o[22];unsigned count=football_weather_options(m,side,o);
        for(unsigned i=0;i<count;++i)if(o[i].member+1u==f->pending[side]){acts[n++]=(Act){(uint8_t)side,o[i]};break;}
    }
    f->pending[0]=f->pending[1]=0;
    resolve(m,acts,n,true);resolve(m,acts,n,false);
}

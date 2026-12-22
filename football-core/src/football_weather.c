#include "football_weather.h"
#include "football_live_systems.h"
#include "pr_enums.h"
#include "pr/battle.h"
#include "pr/ability_randomizer.h"
#include <math.h>
#include <stdio.h>
const char *football_weather_name(unsigned weather)
{
    static const char *const names[FB_WEATHER_COUNT]={"Clear","Harsh sunlight","Rain","Sandstorm","Snow","Strong winds"};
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
    case ABILITY_ID_SNOW_WARNING:o.action=FB_FIELD_SET_WEATHER;o.value=FB_WEATHER_SNOW;break;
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
unsigned football_weather_slot_ability(unsigned species,unsigned form,unsigned slot)
{
    const pr_form *f=find_form(species,form);
    return !f?0:slot==2 && f->ability_hidden?f->ability_hidden:slot>=1 && f->ability2?f->ability2:f->ability1;
}
unsigned football_weather_form_passive(unsigned species,unsigned form)
{
    const pr_form *f=find_form(species,form);
    return f?pr_species_passive(f->species,f->passive):0;
}
void football_weather_prepare(FootballLive *m,const FootballRoster *r,uint32_t seed)
{
    if(!m || !r)return;
    for(unsigned i=0;i<22;++i){
        const pr_form *f=find_form(r->mon[i].b.species,r->mon[i].b.form);
        unsigned slot=r->mon[i].ability_index;
        m->ability[FB_HOME][i]=(uint16_t)football_weather_slot_ability(r->mon[i].b.species,r->mon[i].b.form,slot);
        m->passive[FB_HOME][i]=r->mon[i].b.passive_flag?pr_get_passive_ability(&r->mon[i].b):0;
        m->type[FB_HOME][i][0]=f?f->type1:-1;m->type[FB_HOME][i][1]=f?f->type2:-1;
        /* The opponent's Pokemon have no slot of their own: one of the form's distinct abilities, by a hash of the seed. */
        f=find_form(m->away_species[i],m->away_form[i]);
        uint16_t list[3];unsigned n=0;
        if(f){
            const uint16_t all[3]={f->ability1,f->ability2,f->ability_hidden};
            for(unsigned k=0;k<3;++k){bool seen=!all[k];for(unsigned j=0;j<n;++j)seen|=list[j]==all[k];if(!seen)list[n++]=all[k];}
        }
        m->ability[FB_AWAY][i]=n?list[mix(seed^((i+1)*0x9E3779B1u))%n]:0;
        m->passive[FB_AWAY][i]=0; /* the opponent's Pokemon have none */
        m->type[FB_AWAY][i][0]=f?f->type1:-1;m->type[FB_AWAY][i][1]=f?f->type2:-1;
    }
}
void football_weather_set_ability(FootballLive *m,unsigned side,unsigned member,unsigned ability)
{
    if(m && side<2 && member<22)m->ability[side][member]=(uint16_t)ability;
}
void football_weather_set_form(FootballLive *m,unsigned side,unsigned member,int type1,int type2,unsigned ability)
{
    if(!m || side>1 || member>=22)return;
    m->type[side][member][0]=(int8_t)type1;m->type[side][member][1]=(int8_t)type2;m->ability[side][member]=(uint16_t)ability;
}
unsigned football_weather_half(const FootballLive *m){return m && m->rules.quarter>=3?2:1;}
void football_weather_expire(FootballLive *m)
{
    FootballField *f=&m->field;
    if((f->weather || f->terrain) && f->half!=football_weather_half(m)){f->weather=FB_WEATHER_CLEAR;f->terrain=FB_TERRAIN_NONE;f->locked=0;f->half=0;}
}
bool football_weather_summoner(const FootballLive *m,unsigned side,unsigned member,FootballFieldOption *out)
{
    if(!m || side>1 || member>=22)return false;
    FootballFieldOption o;
    if(football_field_ability(m->ability[side][member],&o)){if(out)*out=o;return true;}
    if(m->passive[side][member] && football_field_ability(m->passive[side][member],&o)){o.passive=1;if(out)*out=o;return true;}
    return false;
}
unsigned football_weather_options(const FootballLive *m,unsigned side,FootballFieldOption out[22])
{
    if(!m || side>1 || !out)return 0;
    const FootballField *f=&m->field;unsigned n=0;
    for(unsigned i=0;i<22;++i){
        FootballFieldOption o;
        if((f->used[side]>>i)&1u || !football_weather_summoner(m,side,i,&o))continue;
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

/* ---- What the conditions do. Every number is in the tuning table (football_weather.h); the ones marked "his" are lorenzo's, the others are mine
 * and were set by playing whole games with and without the condition (tests/weather_tune.c). ---- */
FootballWeatherTuning football_weather_tuning={
    .speed_ability=20,                         /* mine */
    .heal_ability=15,                          /* his */
    .sun_water_points=5,.rain_fire_points=5,   /* his */
    .sun_scatter=.20f,.deep_yards=20,          /* scatter mine ("10-15%" is his), deep mine */
    .rain_fumble=30,.rain_contested_drop=6,.rain_fg_yards=5, /* mine */
    .sand_penalty=20,.sand_bonus=15,           /* penalty mine, bonus his */
    .snow_ice=20,.snow_others_speed=5,         /* his */
    .winds_flying_speed=20,                    /* his */
    .winds_pass_scale=.5f,.winds_pass_extra=.40f,.winds_punt_yards=8,.winds_kick_points=20, /* mine */
    .grassy=15,.electric_all=5,.electric_type=15,.misty_points=5,.misty_dragon=20,.psychic=30, /* his */
    .lightning_per_mille=70,.paralysis=.5f,.overcharge=1.3f, /* his */
    .best_ability=20,                          /* his choice (card, 2026-12-20): the same size as the speed abilities */
    .sand_ability=20                           /* his choice (card, 2026-12-22): Sand Veil and Sand Force, the same size again */
};
enum { A_SPD,A_AGI,A_STR,A_TAK,A_STA,A_THP,A_THA,A_CTH,A_COUNT };
typedef struct { float mul[A_COUNT],add[A_COUNT]; } Mods;
static uint8_t *attr(FootballAttributes *a,unsigned k)
{
    uint8_t *f[A_COUNT]={&a->spd,&a->agi,&a->str,&a->tak,&a->sta,&a->thp,&a->tha,&a->cth};
    return f[k];
}
/* Who a condition touches: types, ability and passive (what the effects below read of a Pokemon) and its attributes before any condition. A match member is one of these,
 * and so is a species the draft is showing (football_weather_preview). */
typedef struct { int8_t type[2];uint16_t ability,passive;FootballAttributes base; } Who;
static Who who_of(const FootballLive *m,unsigned side,unsigned member)
{
    Who w={{m->type[side][member][0],m->type[side][member][1]},m->ability[side][member],m->passive[side][member],m->units[side][member]};
    return w;
}
static bool is_type(const Who *w,int type){return w->type[0]==type || w->type[1]==type;}
/* The ability or the passive: a passive does what the same ability does. */
static bool has_ability(const Who *w,unsigned ability){return w->ability==ability || w->passive==ability;}
/* A terrain only touches the feet on the ground: not Flying types, not Levitate. */
static bool grounded(const Who *w)
{
    return !is_type(w,POKEMON_TYPE_FLYING) && !has_ability(w,ABILITY_ID_LEVITATE);
}
static void percent(Mods *x,unsigned k,float p){x->mul[k]*=1+p/100;}
static void points(Mods *x,unsigned k,float p){x->add[k]+=p;}
static void all_percent(Mods *x,float p){for(unsigned k=0;k<A_COUNT;++k)percent(x,k,p);}
static void all_points(Mods *x,float p){for(unsigned k=0;k<A_COUNT;++k)points(x,k,p);}
/* Abilities that already stand against the sun's heat: a Water type that has one keeps its stats. */
static bool sun_proof(const Who *w)
{
    static const uint16_t list[]={ABILITY_ID_CHLOROPHYLL,ABILITY_ID_SOLAR_POWER,ABILITY_ID_LEAF_GUARD,ABILITY_ID_FLOWER_GIFT,
        ABILITY_ID_HEATPROOF,ABILITY_ID_THICK_FAT,ABILITY_ID_WELL_BAKED_BODY};
    for(unsigned i=0;i<sizeof list/sizeof *list;++i)if(has_ability(w,list[i]))return true;
    return false;
}
/* The attribute a Pokemon is best at (the first of them on a tie), for Protosynthesis and Quark Drive. */
static unsigned best_attribute(const Who *w)
{
    FootballAttributes base=w->base;unsigned best=A_SPD;
    for(unsigned k=A_AGI;k<A_COUNT;++k)if(*attr(&base,k)>*attr(&base,best))best=k;
    return best;
}
static void weather_mods(unsigned weather,const Who *w,Mods *x)
{
    const FootballWeatherTuning *t=&football_weather_tuning;
    switch(weather){
    case FB_WEATHER_SUN:
        if(is_type(w,POKEMON_TYPE_WATER) && !is_type(w,POKEMON_TYPE_FIRE) && !sun_proof(w))all_points(x,-t->sun_water_points);
        if(has_ability(w,ABILITY_ID_CHLOROPHYLL))percent(x,A_SPD,t->speed_ability);
        if(has_ability(w,ABILITY_ID_STEAM_ENGINE))percent(x,A_SPD,t->speed_ability);
        if(has_ability(w,ABILITY_ID_PROTOSYNTHESIS))percent(x,best_attribute(w),t->best_ability);
        if(has_ability(w,ABILITY_ID_DRY_SKIN)){percent(x,A_TAK,-t->heal_ability);percent(x,A_STA,-t->heal_ability);}
        break;
    case FB_WEATHER_RAIN:
        if(is_type(w,POKEMON_TYPE_FIRE) && !is_type(w,POKEMON_TYPE_WATER))all_points(x,-t->rain_fire_points);
        if(has_ability(w,ABILITY_ID_SWIFT_SWIM))percent(x,A_SPD,t->speed_ability);
        if(has_ability(w,ABILITY_ID_STEAM_ENGINE))percent(x,A_SPD,t->speed_ability);
        if(has_ability(w,ABILITY_ID_RAIN_DISH) || has_ability(w,ABILITY_ID_DRY_SKIN)){percent(x,A_TAK,t->heal_ability);percent(x,A_STA,t->heal_ability);}
        break;
    case FB_WEATHER_SAND:
        if(is_type(w,POKEMON_TYPE_GROUND) || is_type(w,POKEMON_TYPE_ROCK)){
            for(unsigned k=A_SPD;k<=A_STA;++k)percent(x,k,t->sand_bonus);
        }else if(!is_type(w,POKEMON_TYPE_STEEL)){percent(x,A_CTH,-t->sand_penalty);percent(x,A_TAK,-t->sand_penalty);percent(x,A_THA,-t->sand_penalty);}
        if(has_ability(w,ABILITY_ID_SAND_RUSH))percent(x,A_SPD,t->speed_ability);
        if(has_ability(w,ABILITY_ID_SAND_VEIL))percent(x,A_AGI,t->sand_ability);
        if(has_ability(w,ABILITY_ID_SAND_FORCE))percent(x,A_STR,t->sand_ability);
        break;
    case FB_WEATHER_SNOW:
        if(is_type(w,POKEMON_TYPE_ICE)){percent(x,A_TAK,t->snow_ice);percent(x,A_STA,t->snow_ice);}
        else percent(x,A_SPD,-t->snow_others_speed);
        if(has_ability(w,ABILITY_ID_SLUSH_RUSH))percent(x,A_SPD,t->speed_ability);
        if(has_ability(w,ABILITY_ID_ICE_BODY)){percent(x,A_TAK,t->heal_ability);percent(x,A_STA,t->heal_ability);}
        break;
    case FB_WEATHER_WINDS:
        if(is_type(w,POKEMON_TYPE_FLYING))percent(x,A_SPD,t->winds_flying_speed);
        break;
    default:break;
    }
}
static void terrain_mods(unsigned terrain,const Who *w,Mods *x)
{
    const FootballWeatherTuning *t=&football_weather_tuning;
    /* Quark Drive answers to the terrain being up, not to the feet being on it */
    if(terrain==FB_TERRAIN_ELECTRIC && has_ability(w,ABILITY_ID_QUARK_DRIVE))percent(x,best_attribute(w),t->best_ability);
    if(!terrain || !grounded(w))return;
    switch(terrain){
    case FB_TERRAIN_GRASSY:percent(x,A_SPD,is_type(w,POKEMON_TYPE_GRASS)?t->grassy:-t->grassy);break;
    case FB_TERRAIN_ELECTRIC:{
        const float p=is_type(w,POKEMON_TYPE_ELECTRIC)?t->electric_type:t->electric_all;
        percent(x,A_SPD,p);percent(x,A_AGI,p);
        if(has_ability(w,ABILITY_ID_SURGE_SURFER))percent(x,A_SPD,t->speed_ability);
        break;}
    case FB_TERRAIN_MISTY:
        if(is_type(w,POKEMON_TYPE_FAIRY))all_points(x,t->misty_points);
        if(is_type(w,POKEMON_TYPE_DRAGON))all_percent(x,-t->misty_dragon);
        break;
    case FB_TERRAIN_PSYCHIC:
        if(is_type(w,POKEMON_TYPE_PSYCHIC)){percent(x,A_CTH,t->psychic);percent(x,A_THA,t->psychic);}
        break;
    default:break;
    }
}
/* The attributes a Pokemon has under a weather and a terrain. */
static void conditioned(unsigned weather,unsigned terrain,const Who *w,FootballAttributes *out)
{
    *out=w->base;
    if(!weather && !terrain)return;
    Mods x;for(unsigned k=0;k<A_COUNT;++k){x.mul[k]=1;x.add[k]=0;}
    weather_mods(weather,w,&x);terrain_mods(terrain,w,&x);
    for(unsigned k=0;k<A_COUNT;++k){
        uint8_t *v=attr(out,k);
        float f=floorf(*v*x.mul[k]+.5f)+x.add[k];
        *v=(uint8_t)(f<1?1:f>99?99:f);
    }
}
void football_weather_attributes(const FootballLive *m,unsigned side,unsigned member,FootballAttributes *out)
{
    if(!m || !out || side>1 || member>=22)return;
    const Who w=who_of(m,side,member);
    conditioned(m->field.weather,m->field.terrain,&w,out);
}
void football_weather_preview(const FootballAttributes *base,int type1,int type2,unsigned ability,unsigned passive,unsigned weather,unsigned terrain,FootballAttributes *out)
{
    if(!base || !out)return;
    const Who w={{(int8_t)type1,(int8_t)type2},(uint16_t)ability,(uint16_t)passive,*base};
    conditioned(weather,terrain,&w,out);
}
int football_weather_actor_trend(const FootballLive *m,unsigned actor)
{
    if(!m || actor>=22 || (!m->field.weather && !m->field.terrain))return 0;
    const unsigned side=actor<11?FB_HOME:FB_AWAY,member=m->actors[actor].roster;
    if(member>=22)return 0;
    FootballAttributes now;football_weather_attributes(m,side,member,&now);
    FootballAttributes base=m->units[side][member];int sum=0;
    for(unsigned k=0;k<A_COUNT;++k)sum+=(int)*attr(&now,k)-(int)*attr(&base,k);
    return sum>0?1:sum<0?-1:0;
}
void football_weather_apply(FootballLive *m)
{
    m->zap_at=-1;m->zap_actor=22;m->zap_kind=0;
    if(!m->field.weather && !m->field.terrain)return;
    for(unsigned i=0;i<22;++i){
        FootballLiveActor *a=&m->actors[i];
        football_weather_attributes(m,a->home?FB_HOME:FB_AWAY,a->roster,&a->attributes);
    }
}
/* ---- Lightning ---- */
void football_weather_snap(FootballLive *m)
{
    m->zap_at=-1;
    if(m->field.weather!=FB_WEATHER_RAIN || m->special)return;
    const FootballWeatherTuning *t=&football_weather_tuning;
    if(football_live_random(m)%1000<(unsigned)t->lightning_per_mille)m->zap_at=.5f+(football_live_random(m)%1000)/1000.0f;
}
void football_weather_step(FootballLive *m)
{
    if(m->zap_at<0 || m->zap_actor<22 || m->special || m->flying || m->elapsed<m->zap_at || m->carrier>=22)return;
    FootballLiveActor *a=&m->actors[m->carrier];
    const unsigned side=a->home?FB_HOME:FB_AWAY;
    const Who who=who_of(m,side,a->roster);
    const bool charged=is_type(&who,POKEMON_TYPE_ELECTRIC) || has_ability(&who,ABILITY_ID_LIGHTNING_ROD) || has_ability(&who,ABILITY_ID_VOLT_ABSORB);
    a->zap=charged?2:1;m->zap_actor=m->carrier;m->zap_kind=a->zap;
}
float football_weather_zap_scale(unsigned zap)
{
    return zap==1?football_weather_tuning.paralysis:zap==2?football_weather_tuning.overcharge:1.0f;
}
/* ---- The ball and the kicks ---- */
static bool slick(const FootballLive *m,const FootballLiveActor *a)
{
    const Who who=who_of(m,a->home?FB_HOME:FB_AWAY,a->roster);
    return m->field.weather==FB_WEATHER_RAIN && !is_type(&who,POKEMON_TYPE_WATER);
}
float football_weather_pass_error(const FootballLive *m,const FootballLiveActor *qb,float range,float error)
{
    const FootballWeatherTuning *t=&football_weather_tuning;
    if(range<t->deep_yards)return error;
    const Who who=who_of(m,qb->home?FB_HOME:FB_AWAY,qb->roster);
    if(m->field.weather==FB_WEATHER_SUN && !is_type(&who,POKEMON_TYPE_FIRE))error+=range*t->sun_scatter;
    if(m->field.weather==FB_WEATHER_WINDS)error=error*(1+t->winds_pass_scale)+range*t->winds_pass_extra;
    return error;
}
unsigned football_weather_fumble(const FootballLive *m,const FootballLiveActor *carrier)
{
    return slick(m,carrier)?(unsigned)football_weather_tuning.rain_fumble:8u;
}
unsigned football_weather_contested_drop(const FootballLive *m,const FootballLiveActor *receiver)
{
    return slick(m,receiver)?(unsigned)football_weather_tuning.rain_contested_drop:0u;
}
float football_weather_fg_yards(const FootballLive *m,const FootballLiveActor *kicker)
{
    return slick(m,kicker)?football_weather_tuning.rain_fg_yards:0;
}
float football_weather_goal_swing(FootballLive *m)
{
    if(m->field.weather!=FB_WEATHER_WINDS)return 0;
    return ((int)(football_live_random(m)%2001)-1000)/1000.0f*football_weather_tuning.winds_kick_points;
}
float football_weather_punt_swing(FootballLive *m)
{
    if(m->field.weather!=FB_WEATHER_WINDS)return 0;
    return ((int)(football_live_random(m)%2001)-1000)/1000.0f*football_weather_tuning.winds_punt_yards;
}

/* ---- What an ability brings to the field, for the draft ---- */
unsigned football_weather_ability_role(unsigned ability,char *phrase,size_t psize,char *tag,size_t tsize)
{
    static const char *const weather_tag[FB_WEATHER_COUNT]={"","Sun","Rain","Sand","Snow","Wind"};
    static const char *const terrain_tag[FB_TERRAIN_COUNT]={"","Electric","Grassy","Misty","Psychic"};
    static const struct { uint16_t ability;const char *phrase,*tag; } uses[]={
        {ABILITY_ID_SWIFT_SWIM,"Faster in Rain","Rain"},{ABILITY_ID_CHLOROPHYLL,"Faster in Harsh sunlight","Sun"},{ABILITY_ID_SAND_RUSH,"Faster in a Sandstorm","Sand"},
        {ABILITY_ID_STEAM_ENGINE,"Faster in Rain and sun","Rain"},{ABILITY_ID_SAND_VEIL,"Elusive in a Sandstorm","Sand"},{ABILITY_ID_SAND_FORCE,"Stronger in a Sandstorm","Sand"},
        {ABILITY_ID_SLUSH_RUSH,"Faster in Snow","Snow"},{ABILITY_ID_SURGE_SURFER,"Faster on Electric Terrain","Electric"},
        {ABILITY_ID_RAIN_DISH,"Tougher in Rain","Rain"},{ABILITY_ID_DRY_SKIN,"Tougher in Rain, weaker in sun","Rain"},{ABILITY_ID_ICE_BODY,"Tougher in Snow","Snow"},
        {ABILITY_ID_SOLAR_POWER,"Shrugs off the sun","Sun"},{ABILITY_ID_LEAF_GUARD,"Shrugs off the sun","Sun"},{ABILITY_ID_FLOWER_GIFT,"Shrugs off the sun","Sun"},
        {ABILITY_ID_HEATPROOF,"Shrugs off the sun","Sun"},{ABILITY_ID_THICK_FAT,"Shrugs off the sun","Sun"},{ABILITY_ID_WELL_BAKED_BODY,"Shrugs off the sun","Sun"},
        {ABILITY_ID_PROTOSYNTHESIS,"Best attribute up in Harsh sunlight","Sun"},{ABILITY_ID_QUARK_DRIVE,"Best attribute up on Electric Terrain","Electric"},
        {ABILITY_ID_LEVITATE,"Ignores every terrain","Terrain"},{ABILITY_ID_LIGHTNING_ROD,"Charged by lightning","Rain"},{ABILITY_ID_VOLT_ABSORB,"Charged by lightning","Rain"}
    };
    const char *p="",*t="";unsigned role=FB_ROLE_NONE;char buffer[48];
    FootballFieldOption o;
    if(football_field_ability(ability,&o)){
        if(o.action==FB_FIELD_CLEAR_WEATHER){role=FB_ROLE_CLEARS;p="Clears the weather";t="Clear";}
        else{
            role=FB_ROLE_SETS;
            snprintf(buffer,sizeof buffer,"Sets %s",o.action==FB_FIELD_SET_WEATHER?football_weather_name(o.value):football_terrain_name(o.value));p=buffer;
            t=o.action==FB_FIELD_SET_WEATHER?(o.value<FB_WEATHER_COUNT?weather_tag[o.value]:""):(o.value<FB_TERRAIN_COUNT?terrain_tag[o.value]:"");
        }
    }else for(unsigned i=0;i<sizeof uses/sizeof *uses;++i)if(uses[i].ability==ability){role=FB_ROLE_USES;p=uses[i].phrase;t=uses[i].tag;break;}
    if(phrase && psize)snprintf(phrase,psize,"%s",p);
    if(tag && tsize)snprintf(tag,tsize,"%s",t);
    return role;
}

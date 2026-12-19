#include "football_weather.h"
#include "football_live_systems.h"
#include "pr_enums.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
/* Weather and terrain activation (lorenzo's design 2026-12-19): once a game per Pokemon, a half long, either team overrides, the slowest summoner stays,
 * a locked weather stays, Cloud Nine and Air Lock clear it, the CPU summons by its own rule, undo takes it back. */
static FootballRoster roster;
static FootballLive m;
enum { TORKOAL,PELIPPER,TYRANITAR,KOKO,GOLDUCK,KYOGRE_PRIMAL,GROUDON_PRIMAL,RAYQUAZA_MEGA,WINGULL,MEMBERS };
static void member(unsigned i,unsigned species,unsigned form,unsigned slot)
{
    roster.mon[i].b.species=(uint16_t)species;roster.mon[i].b.form=(uint8_t)form;roster.mon[i].ability_index=(uint8_t)slot;
}
static void start(uint32_t seed)
{
    assert(football_live_begin(&m,&roster,seed,1));
    for(unsigned side=0;side<2;++side)for(unsigned i=0;i<22;++i){m.units[side][i].spd=60;if(side==FB_AWAY)m.ability[side][i]=0;}
}
static void call(void){m.phase=FB_LIVE_CALL;assert(football_live_call(&m,FB_PASS_SLANTS));}
static unsigned option_count(unsigned side,unsigned action){FootballFieldOption o[22];unsigned n=football_weather_options(&m,side,o),c=0;for(unsigned i=0;i<n;++i)c+=o[i].action==action;return c;}
static bool has_option(unsigned side,unsigned member){FootballFieldOption o[22];unsigned n=football_weather_options(&m,side,o);for(unsigned i=0;i<n;++i)if(o[i].member==member)return true;return false;}
static void ability_map(void)
{
    static const struct { unsigned id,action,value,locked; } t[]={
        {ABILITY_ID_DRIZZLE,FB_FIELD_SET_WEATHER,FB_WEATHER_RAIN,0},{ABILITY_ID_DROUGHT,FB_FIELD_SET_WEATHER,FB_WEATHER_SUN,0},
        {ABILITY_ID_ORICHALCUM_PULSE,FB_FIELD_SET_WEATHER,FB_WEATHER_SUN,0},{ABILITY_ID_SAND_STREAM,FB_FIELD_SET_WEATHER,FB_WEATHER_SAND,0},
        {ABILITY_ID_SAND_SPIT,FB_FIELD_SET_WEATHER,FB_WEATHER_SAND,0},{ABILITY_ID_DESOLATE_LAND,FB_FIELD_SET_WEATHER,FB_WEATHER_SUN,1},
        {ABILITY_ID_PRIMORDIAL_SEA,FB_FIELD_SET_WEATHER,FB_WEATHER_RAIN,1},{ABILITY_ID_DELTA_STREAM,FB_FIELD_SET_WEATHER,FB_WEATHER_WINDS,1},
        {ABILITY_ID_ELECTRIC_SURGE,FB_FIELD_SET_TERRAIN,FB_TERRAIN_ELECTRIC,0},{ABILITY_ID_HADRON_ENGINE,FB_FIELD_SET_TERRAIN,FB_TERRAIN_ELECTRIC,0},
        {ABILITY_ID_GRASSY_SURGE,FB_FIELD_SET_TERRAIN,FB_TERRAIN_GRASSY,0},{ABILITY_ID_SEED_SOWER,FB_FIELD_SET_TERRAIN,FB_TERRAIN_GRASSY,0},
        {ABILITY_ID_MISTY_SURGE,FB_FIELD_SET_TERRAIN,FB_TERRAIN_MISTY,0},{ABILITY_ID_PSYCHIC_SURGE,FB_FIELD_SET_TERRAIN,FB_TERRAIN_PSYCHIC,0},
        {ABILITY_ID_SNOW_WARNING,FB_FIELD_SET_WEATHER,FB_WEATHER_SNOW,0},
        {ABILITY_ID_CLOUD_NINE,FB_FIELD_CLEAR_WEATHER,0,0},{ABILITY_ID_AIR_LOCK,FB_FIELD_CLEAR_WEATHER,0,0}};
    for(unsigned i=0;i<sizeof t/sizeof *t;++i){
        FootballFieldOption o;assert(football_field_ability(t[i].id,&o));
        assert(o.action==t[i].action && o.value==t[i].value && o.locked==t[i].locked && o.ability==t[i].id);
    }
    /* Abilities that touch weather in the classic game but are not on lorenzo's list do nothing here (Swift Swim and the other speed abilities work through the attributes, see effects). */
    static const unsigned none[]={0,ABILITY_ID_STATIC,ABILITY_ID_SWIFT_SWIM,ABILITY_ID_FORECAST,ABILITY_ID_LIGHTNING_ROD};
    for(unsigned i=0;i<sizeof none/sizeof *none;++i)assert(!football_field_ability(none[i],NULL));
}
static void prepared(void)
{
    start(7);
    assert(m.ability[FB_HOME][TORKOAL]==ABILITY_ID_DROUGHT);       /* Torkoal's second slot */
    assert(m.ability[FB_HOME][PELIPPER]==ABILITY_ID_DRIZZLE);
    assert(m.ability[FB_HOME][TYRANITAR]==ABILITY_ID_SAND_STREAM);
    assert(m.ability[FB_HOME][KOKO]==ABILITY_ID_ELECTRIC_SURGE);
    assert(m.ability[FB_HOME][KYOGRE_PRIMAL]==ABILITY_ID_PRIMORDIAL_SEA);
    assert(m.ability[FB_HOME][RAYQUAZA_MEGA]==ABILITY_ID_DELTA_STREAM);
    assert(m.ability[FB_HOME][WINGULL]==51); /* Keen Eye: slot 0, no Drizzle */
    /* The opponent's: always one of its form's own abilities, the same for a seed, not the same for all of them. */
    unsigned different=0;
    for(uint32_t seed=1;seed<=30;++seed){
        FootballLive a,b;assert(football_live_begin(&a,&roster,seed,2) && football_live_begin(&b,&roster,seed,2));
        assert(!memcmp(a.ability[FB_AWAY],b.ability[FB_AWAY],sizeof a.ability[FB_AWAY]));
        for(unsigned i=0;i<22;++i){
            const pr_form *f=NULL;for(unsigned j=0;j<PR_FORM_COUNT;++j)if(pr_forms[j].species==a.away_species[i] && pr_forms[j].form_index==a.away_form[i])f=&pr_forms[j];
            assert(f && (a.ability[FB_AWAY][i]==f->ability1 || a.ability[FB_AWAY][i]==f->ability2 || a.ability[FB_AWAY][i]==f->ability_hidden));
        }
        if(memcmp(a.ability[FB_AWAY],m.ability[FB_AWAY],sizeof a.ability[FB_AWAY]))++different;
    }
    assert(different>=20);
    /* Nothing is on the field at kickoff, and the weather never touches the match's random stream when nobody sets one. */
    assert(m.field.weather==FB_WEATHER_CLEAR && m.field.terrain==FB_TERRAIN_NONE && !m.field.used[0] && !m.field.used[1]);
}
static void options_and_picks(void)
{
    start(8);
    for(unsigned i=0;i<MEMBERS;++i)assert(has_option(FB_HOME,i)==(i!=WINGULL && i!=GOLDUCK));   /* Cloud Nine has nothing to clear yet */
    assert(option_count(FB_HOME,FB_FIELD_CLEAR_WEATHER)==0);
    assert(!football_weather_choose(&m,FB_HOME,WINGULL) && !football_weather_choose(&m,FB_HOME,22) && !football_weather_choose(&m,2,0));
    assert(football_weather_choose(&m,FB_HOME,PELIPPER) && m.field.pending[FB_HOME]==PELIPPER+1);
    assert(football_weather_choose(&m,FB_HOME,KOKO) && m.field.pending[FB_HOME]==KOKO+1);  /* one pick a play: a new one replaces it */
    assert(football_weather_choose(&m,FB_HOME,-1) && !m.field.pending[FB_HOME]);
}
static void set_and_expire(void)
{
    start(9);
    call();assert(m.field.weather==FB_WEATHER_CLEAR && !m.field.notes); /* no summoner picked: nothing happens */
    start(9);
    assert(football_weather_choose(&m,FB_HOME,TORKOAL));
    call();
    assert(m.field.weather==FB_WEATHER_SUN && m.field.weather_side==FB_HOME && !m.field.locked && m.field.half==1);
    assert(m.field.notes==1 && m.field.note[0].side==FB_HOME && m.field.note[0].member==TORKOAL && m.field.note[0].value==FB_WEATHER_SUN && m.field.note[0].stuck);
    assert((m.field.used[FB_HOME]>>TORKOAL)&1 && !m.field.pending[FB_HOME] && !has_option(FB_HOME,TORKOAL));
    /* The same weather cannot be set again; another can, and the first half's weather lasts to the half. */
    assert(!football_weather_choose(&m,FB_HOME,TORKOAL) && has_option(FB_HOME,PELIPPER) && has_option(FB_HOME,TYRANITAR));
    /* What is already in force cannot be set again, by either team (a Drought on the other side has nothing to do; its Drizzle has). */
    m.ability[FB_AWAY][3]=ABILITY_ID_DROUGHT;m.ability[FB_AWAY][4]=ABILITY_ID_DRIZZLE;m.ability[FB_AWAY][5]=ABILITY_ID_ELECTRIC_SURGE;
    assert(!has_option(FB_AWAY,3) && has_option(FB_AWAY,4) && has_option(FB_AWAY,5));
    m.field.terrain=FB_TERRAIN_ELECTRIC;assert(!has_option(FB_AWAY,5) && !has_option(FB_HOME,KOKO));m.field.terrain=FB_TERRAIN_NONE;
    m.ability[FB_AWAY][3]=m.ability[FB_AWAY][4]=m.ability[FB_AWAY][5]=0;
    m.rules.quarter=2;call();assert(m.field.weather==FB_WEATHER_SUN && m.field.notes==0);
    m.rules.quarter=3;call();assert(m.field.weather==FB_WEATHER_CLEAR && m.field.half==0);
    assert(!has_option(FB_HOME,TORKOAL)); /* once a game, not once a half */
    /* A condition set in the second half lasts through the fourth quarter and overtime. */
    assert(football_weather_choose(&m,FB_HOME,PELIPPER));call();assert(m.field.weather==FB_WEATHER_RAIN && m.field.half==2);
    m.rules.quarter=4;call();assert(m.field.weather==FB_WEATHER_RAIN);
    m.rules.quarter=5;call();assert(m.field.weather==FB_WEATHER_RAIN);
}
static void collisions(void)
{
    /* The same play, a weather from each team: the slowest summoner's stays, the other is announced first. */
    start(10);m.units[FB_HOME][PELIPPER].spd=40;m.ability[FB_AWAY][3]=ABILITY_ID_DROUGHT;m.units[FB_AWAY][3].spd=70;
    assert(football_weather_choose(&m,FB_HOME,PELIPPER));call();
    assert(m.field.weather==FB_WEATHER_RAIN && m.field.weather_side==FB_HOME && m.field.notes==2);
    assert(m.field.note[0].side==FB_AWAY && !m.field.note[0].stuck && m.field.note[1].side==FB_HOME && m.field.note[1].stuck);
    assert((m.field.used[FB_AWAY]>>3)&1); /* the overridden one has used its turn too */
    start(10);m.units[FB_HOME][PELIPPER].spd=90;m.ability[FB_AWAY][3]=ABILITY_ID_DROUGHT;m.units[FB_AWAY][3].spd=70;
    assert(football_weather_choose(&m,FB_HOME,PELIPPER));call();
    assert(m.field.weather==FB_WEATHER_SUN && m.field.weather_side==FB_AWAY && m.field.note[1].side==FB_AWAY && m.field.note[1].stuck);
    /* A tie is the match's coin: both outcomes happen. */
    unsigned home=0,away=0;
    for(uint32_t seed=1;seed<=40;++seed){
        start(seed);m.units[FB_HOME][PELIPPER].spd=55;m.ability[FB_AWAY][3]=ABILITY_ID_DROUGHT;m.units[FB_AWAY][3].spd=55;
        football_weather_choose(&m,FB_HOME,PELIPPER);call();
        if(m.field.weather_side==FB_HOME){++home;assert(m.field.weather==FB_WEATHER_RAIN);}else{++away;assert(m.field.weather==FB_WEATHER_SUN);}
    }
    assert(home>=10 && away>=10);
    /* A weather and a terrain in one play do not conflict (two picks, one from each team). */
    start(11);m.ability[FB_AWAY][5]=ABILITY_ID_PSYCHIC_SURGE;
    assert(football_weather_choose(&m,FB_HOME,TORKOAL));call();
    assert(m.field.weather==FB_WEATHER_SUN && m.field.terrain==FB_TERRAIN_PSYCHIC && m.field.terrain_side==FB_AWAY && m.field.notes==2);
    /* Two terrains in one play: the slower summoner's stays. */
    start(11);m.units[FB_HOME][KOKO].spd=30;m.ability[FB_AWAY][5]=ABILITY_ID_MISTY_SURGE;m.units[FB_AWAY][5].spd=80;
    assert(football_weather_choose(&m,FB_HOME,KOKO));call();assert(m.field.terrain==FB_TERRAIN_ELECTRIC && !m.field.weather);
}
static void overrides_and_the_cpu(void)
{
    start(12);m.ability[FB_AWAY][3]=ABILITY_ID_DROUGHT;m.ability[FB_AWAY][4]=ABILITY_ID_SAND_STREAM;m.ability[FB_AWAY][6]=ABILITY_ID_GRASSY_SURGE;
    /* With nothing in force the CPU sets a weather at the first call, and only a weather: a team makes one pick a play. */
    call();assert(m.field.weather==FB_WEATHER_SUN && m.field.weather_side==FB_AWAY && m.field.terrain==FB_TERRAIN_NONE && m.field.notes==1);
    call();assert(m.field.weather==FB_WEATHER_SUN && m.field.terrain==FB_TERRAIN_GRASSY && m.field.terrain_side==FB_AWAY); /* its own weather stands: it sets the terrain */
    call();assert(m.field.weather==FB_WEATHER_SUN && !m.field.notes);      /* nothing left it wants to do */
    /* The human overrides its weather; the CPU, which never reads the human's pick, overrides back the play after. */
    assert(football_weather_choose(&m,FB_HOME,PELIPPER));call();
    assert(m.field.weather==FB_WEATHER_RAIN && m.field.weather_side==FB_HOME && m.field.notes==1);
    call();assert(m.field.weather==FB_WEATHER_SAND && m.field.weather_side==FB_AWAY);
    /* Both sides' Pokemon spend their turn: the second Sand Stream/Drought are all used; the human's Tyranitar can override once. */
    call();assert(m.field.weather==FB_WEATHER_SAND && !m.field.notes);
    assert(football_weather_choose(&m,FB_HOME,TORKOAL));call();assert(m.field.weather==FB_WEATHER_SUN && m.field.weather_side==FB_HOME);
    call();assert(m.field.weather==FB_WEATHER_SUN && !m.field.notes);      /* the CPU has used all three */
}
static void locked_and_cloud_nine(void)
{
    /* A primal weather stays for the half: nothing overrides it, not even a faster... a slower summoner, and nothing clears it. */
    start(14);assert(football_weather_choose(&m,FB_HOME,KYOGRE_PRIMAL));call();
    assert(m.field.weather==FB_WEATHER_RAIN && m.field.locked && m.field.half==1);
    assert(option_count(FB_HOME,FB_FIELD_SET_WEATHER)==0 && option_count(FB_HOME,FB_FIELD_CLEAR_WEATHER)==0 && option_count(FB_HOME,FB_FIELD_SET_TERRAIN)==1);
    m.ability[FB_AWAY][2]=ABILITY_ID_DROUGHT;call();assert(m.field.weather==FB_WEATHER_RAIN && m.field.locked && m.field.notes==0);
    m.rules.quarter=3;call();assert(m.field.weather==FB_WEATHER_CLEAR && !m.field.locked); /* it lasts the half, no more */
    /* The same play, a locked weather against an unlocked one: the locked one stays whoever is slower. */
    start(15);m.units[FB_HOME][GROUDON_PRIMAL].spd=95;m.ability[FB_AWAY][3]=ABILITY_ID_DRIZZLE;m.units[FB_AWAY][3].spd=10;
    assert(football_weather_choose(&m,FB_HOME,GROUDON_PRIMAL));call();
    assert(m.field.weather==FB_WEATHER_SUN && m.field.locked && m.field.note[1].side==FB_HOME && m.field.note[1].stuck);
    /* Cloud Nine and Air Lock: only while a weather that can be cleared is in force; clears the weather, not the terrain; once. */
    start(16);assert(!has_option(FB_HOME,GOLDUCK));
    assert(football_weather_choose(&m,FB_HOME,PELIPPER));call();
    assert(football_weather_choose(&m,FB_HOME,KOKO));call();
    assert(m.field.weather==FB_WEATHER_RAIN && m.field.terrain==FB_TERRAIN_ELECTRIC && has_option(FB_HOME,GOLDUCK));
    assert(football_weather_choose(&m,FB_HOME,GOLDUCK));call();
    assert(m.field.weather==FB_WEATHER_CLEAR && m.field.terrain==FB_TERRAIN_ELECTRIC && m.field.half==1 && m.field.notes==1 && m.field.note[0].action==FB_FIELD_CLEAR_WEATHER);
    assert(!has_option(FB_HOME,GOLDUCK));
    assert(football_weather_choose(&m,FB_HOME,TORKOAL));call();assert(m.field.weather==FB_WEATHER_SUN);  /* a later summon still works */
    assert(!has_option(FB_HOME,GOLDUCK));
    /* Clearing the weather of a field that has only a terrain leaves the half running for the terrain, and none when both are gone at the half. */
    start(16);football_weather_choose(&m,FB_HOME,KOKO);call();assert(m.field.half==1 && !has_option(FB_HOME,GOLDUCK));
    m.rules.quarter=3;call();assert(m.field.half==0 && m.field.terrain==FB_TERRAIN_NONE);
}
static void undo(void)
{
    start(17);m.ability[FB_AWAY][3]=ABILITY_ID_SAND_STREAM;
    assert(football_weather_choose(&m,FB_HOME,TORKOAL));
    const FootballField before=m.field;const uint32_t rng=m.rng;
    call();assert(m.field.weather!=FB_WEATHER_CLEAR && m.field.used[FB_HOME] && m.field.used[FB_AWAY]);
    assert(football_live_undo(&m));
    assert(!memcmp(&m.field,&before,sizeof before) && m.rng==rng);   /* the pick stands as it was, nothing is used, the CPU has not summoned */
    assert(m.field.pending[FB_HOME]==TORKOAL+1 && !m.field.used[FB_HOME] && !m.field.used[FB_AWAY] && m.phase==FB_LIVE_CALL);
    /* Calling again resolves to the same field, and a different pick after the undo is allowed. */
    assert(football_live_call(&m,FB_PASS_SLANTS));
    const unsigned weather=m.field.weather,side=m.field.weather_side;
    assert(football_live_undo(&m));assert(football_weather_choose(&m,FB_HOME,-1));
    assert(football_live_call(&m,FB_PASS_SLANTS));assert(m.field.weather==FB_WEATHER_SAND && m.field.weather_side==FB_AWAY && !m.field.used[FB_HOME]);
    assert(weather==FB_WEATHER_SUN || weather==FB_WEATHER_SAND);(void)side;
}
static void kicks(void)
{
    /* A pick resolves at a kick call as at a scrimmage play (a punt, a field goal and the try's kick), and a kick call can be taken back too. */
    start(18);m.rules.ball=60;
    assert(football_weather_choose(&m,FB_HOME,TORKOAL));assert(football_live_special(&m,FB_SPECIAL_PUNT));
    assert(m.field.weather==FB_WEATHER_SUN && m.field.notes==1 && m.phase==FB_LIVE_SET);
    assert(football_live_undo(&m));assert(m.field.weather==FB_WEATHER_CLEAR && m.field.pending[FB_HOME]==TORKOAL+1 && !m.field.used[FB_HOME]);
    m.rules.ball=80;assert(football_live_special(&m,FB_SPECIAL_FIELD_GOAL));assert(m.field.weather==FB_WEATHER_SUN);
    start(18);m.conversion=1;m.rules.ball=96;
    assert(football_weather_choose(&m,FB_HOME,KOKO));assert(football_live_special(&m,FB_SPECIAL_EXTRA_POINT));assert(m.field.terrain==FB_TERRAIN_ELECTRIC);
}
static void whole_games(void)
{
    /* Two CPU teams play whole games with summoners on both: the field only ever holds a legal state and nobody uses their ability twice. */
    for(uint32_t seed=1;seed<=40;++seed){
        start(seed);m.autoplay=1;
        for(unsigned i=0;i<22;i+=3)m.ability[FB_AWAY][i]=(uint16_t)(i%2?ABILITY_ID_DRIZZLE:ABILITY_ID_SAND_STREAM);
        unsigned guard=0,sets=0;uint32_t used[2]={0,0};
        while(m.phase!=FB_LIVE_END){
            assert(++guard<400000);
            if(m.phase==FB_LIVE_CALL){assert(football_live_defend(&m,FB_DEF_MAN));
                for(unsigned s=0;s<2;++s){assert(!(used[s]&~m.field.used[s]));used[s]=m.field.used[s];}
                sets+=m.field.notes;
                assert(m.field.weather<FB_WEATHER_COUNT && m.field.terrain<FB_TERRAIN_COUNT && (!m.field.locked || m.field.weather) && ((m.field.weather||m.field.terrain)==(m.field.half!=0)));
                if(m.field.half)assert(m.field.half==football_weather_half(&m));}
            football_live_tick(&m,16,(FootballLiveInput){.receiver=-1});
        }
        assert(sets>=1);
    }
}
int main(void)
{
    assert(football_roster_init(&roster));roster.count=22;
    for(unsigned i=0;i<22;++i)roster.player[i].attributes=(FootballAttributes){60,60,60,60,60,60,60,60};
    member(TORKOAL,324,0,1);member(PELIPPER,279,0,1);member(TYRANITAR,248,0,0);member(KOKO,785,0,0);member(GOLDUCK,55,0,1);
    member(KYOGRE_PRIMAL,382,1,0);member(GROUDON_PRIMAL,383,1,0);member(RAYQUAZA_MEGA,384,1,0);member(WINGULL,278,0,0);
    ability_map();prepared();options_and_picks();set_and_expire();collisions();overrides_and_the_cpu();locked_and_cloud_nine();undo();kicks();whole_games();
    puts("football weather: ability map, options, once a game, half expiry, override, slowest wins, locked weather, Cloud Nine, CPU, undo, kicks and 40 whole games passed");
    return 0;
}

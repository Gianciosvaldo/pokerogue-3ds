#include "football_weather.h"
#include "football_live_systems.h"
#include "pr_enums.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
/* What weather and terrain do (lorenzo's design 2026-12-19 and his answers of the morning after; the numbers are pinned here, so a change to one in
 * football_weather.c has to change a line below on purpose): the attributes of each type and ability, grounded for terrain, the lightning, the
 * slick ball, the field goal, the scatter of a deep pass and the wind. Nothing in force leaves a match as it was. */
static FootballRoster roster;
static FootballLive m;
static const FootballAttributes SIXTY={60,60,60,60,60,60,60,60};
static void start(uint32_t seed)
{
    assert(football_live_begin(&m,&roster,seed,1));
    for(unsigned side=0;side<2;++side)for(unsigned i=0;i<22;++i){
        m.units[side][i]=SIXTY;m.type[side][i][0]=m.type[side][i][1]=-1;m.ability[side][i]=0;m.passive[side][i]=0;
    }
}
static void set(unsigned side,unsigned i,int t1,int t2,unsigned ability){football_weather_set_form(&m,side,i,t1,t2,ability);}
static void field(unsigned weather,unsigned terrain)
{
    m.field.weather=(uint8_t)weather;m.field.terrain=(uint8_t)terrain;m.field.locked=0;m.field.half=(uint8_t)(weather||terrain?football_weather_half(&m):0);
}
static FootballAttributes of(unsigned side,unsigned i){FootballAttributes a;football_weather_attributes(&m,side,i,&a);return a;}
/* spd agi str tak sta thp tha cth */
static void is(FootballAttributes a,unsigned spd,unsigned agi,unsigned str,unsigned tak,unsigned sta,unsigned thp,unsigned tha,unsigned cth)
{
    if(a.spd!=spd || a.agi!=agi || a.str!=str || a.tak!=tak || a.sta!=sta || a.thp!=thp || a.tha!=tha || a.cth!=cth){
        fprintf(stderr,"got %u %u %u %u %u %u %u %u, wanted %u %u %u %u %u %u %u %u\n",a.spd,a.agi,a.str,a.tak,a.sta,a.thp,a.tha,a.cth,spd,agi,str,tak,sta,thp,tha,cth);
        assert(!"attributes");
    }
}
#define SAME is(of(0,0),60,60,60,60,60,60,60,60)
static void clear_leaves_everything(void)
{
    start(3);
    for(unsigned t=0;t<18;++t){set(0,0,t,-1,ABILITY_ID_SWIFT_SWIM);SAME;}
    field(FB_WEATHER_CLEAR,FB_TERRAIN_NONE);
    for(unsigned side=0;side<2;++side)for(unsigned i=0;i<22;++i){FootballAttributes a=of(side,i);assert(!memcmp(&a,&SIXTY,sizeof a));}
    football_weather_attributes(&m,0,0,NULL);football_weather_attributes(&m,2,0,&(FootballAttributes){0});football_weather_attributes(NULL,0,0,&(FootballAttributes){0});
}
static void sun(void)
{
    start(3);field(FB_WEATHER_SUN,0);
    set(0,0,POKEMON_TYPE_WATER,-1,0);is(of(0,0),55,55,55,55,55,55,55,55);          /* Water: 5 points off each of the eight */
    set(0,0,POKEMON_TYPE_WATER,POKEMON_TYPE_FLYING,0);is(of(0,0),55,55,55,55,55,55,55,55);
    set(0,0,POKEMON_TYPE_WATER,POKEMON_TYPE_FIRE,0);SAME;                         /* part Fire (Volcanion): no */
    set(0,0,POKEMON_TYPE_FIRE,-1,0);SAME;set(0,0,POKEMON_TYPE_GRASS,-1,0);SAME;
    set(0,0,POKEMON_TYPE_WATER,-1,ABILITY_ID_THICK_FAT);SAME;                     /* an ability that stands against the heat: no */
    set(0,0,POKEMON_TYPE_WATER,-1,ABILITY_ID_HEATPROOF);SAME;
    set(0,0,POKEMON_TYPE_WATER,-1,ABILITY_ID_WATER_VEIL);is(of(0,0),55,55,55,55,55,55,55,55);
    set(0,0,POKEMON_TYPE_WATER,-1,ABILITY_ID_FLASH_FIRE);is(of(0,0),55,55,55,55,55,55,55,55);     /* Flash Fire is nothing to the sun (his card, 2026-12-20) */
    /* Protosynthesis: +20% on the best attribute (the first of them on a tie), and nothing else */
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_PROTOSYNTHESIS);is(of(0,0),72,60,60,60,60,60,60,60);
    m.units[0][0]=(FootballAttributes){40,50,60,70,45,75,55,45};is(of(0,0),40,50,60,70,45,90,55,45);   /* the best is thp: 75 * 1.2 */
    m.units[0][0]=(FootballAttributes){40,50,60,70,45,70,55,45};is(of(0,0),40,50,60,84,45,70,55,45);   /* a tie keeps the first, tackling */
    set(0,0,POKEMON_TYPE_WATER,POKEMON_TYPE_DRAGON,ABILITY_ID_PROTOSYNTHESIS);                         /* Walking Wake: Water, so 5 points off, then the boost */
    m.units[0][0]=(FootballAttributes){40,50,60,70,45,75,55,45};is(of(0,0),35,45,55,65,40,85,50,40);   /* 75 * 1.2 - 5 */
    m.units[0][0]=(FootballAttributes){99,60,60,60,60,60,60,60};set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_PROTOSYNTHESIS);assert(of(0,0).spd==99);   /* never above 99 */
    m.units[0][0]=SIXTY;
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_QUARK_DRIVE);SAME;                   /* Quark Drive is for the terrain */
    set(0,0,POKEMON_TYPE_GRASS,-1,ABILITY_ID_CHLOROPHYLL);is(of(0,0),72,60,60,60,60,60,60,60);
    /* Steam Engine answers to water and fire hits in the base game, so it is +20% speed in the rain and in the sun (his card, 2026-12-22) */
    set(0,0,POKEMON_TYPE_ROCK,-1,ABILITY_ID_STEAM_ENGINE);is(of(0,0),72,60,60,60,60,60,60,60);
    set(0,0,POKEMON_TYPE_ROCK,POKEMON_TYPE_FIRE,ABILITY_ID_STEAM_ENGINE);is(of(0,0),72,60,60,60,60,60,60,60);
    set(0,0,POKEMON_TYPE_WATER,-1,ABILITY_ID_STEAM_ENGINE);is(of(0,0),67,55,55,55,55,55,55,55);      /* a Water type still loses its 5 points: 72 - 5 */
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_SAND_VEIL);SAME;set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_SAND_FORCE);SAME;   /* the sand abilities are for the sand */
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_DRY_SKIN);is(of(0,0),60,60,60,51,51,60,60,60); /* Dry Skin loses 15% of tackling and stamina */
    m.units[0][0].spd=3;m.units[0][0].cth=99;set(0,0,POKEMON_TYPE_WATER,-1,0);
    FootballAttributes a=of(0,0);assert(a.spd==1 && a.cth==94);                     /* never below 1 */
    set(1,3,POKEMON_TYPE_WATER,-1,0);m.units[1][3].tak=40;assert(of(1,3).tak==35);  /* both teams */
}
static void rain(void)
{
    start(3);field(FB_WEATHER_RAIN,0);
    set(0,0,POKEMON_TYPE_FIRE,-1,0);is(of(0,0),55,55,55,55,55,55,55,55);
    set(0,0,POKEMON_TYPE_FIRE,POKEMON_TYPE_WATER,0);SAME;
    set(0,0,POKEMON_TYPE_WATER,-1,0);SAME;                                         /* no Water speed boost, as he decided */
    set(0,0,POKEMON_TYPE_WATER,-1,ABILITY_ID_SWIFT_SWIM);is(of(0,0),72,60,60,60,60,60,60,60);
    set(0,0,POKEMON_TYPE_ROCK,-1,ABILITY_ID_STEAM_ENGINE);is(of(0,0),72,60,60,60,60,60,60,60);        /* Steam Engine: the water hit, +20% speed */
    set(0,0,POKEMON_TYPE_ROCK,POKEMON_TYPE_FIRE,ABILITY_ID_STEAM_ENGINE);is(of(0,0),67,55,55,55,55,55,55,55); /* Carkol and Coalossal: 72 - 5, the Fire type's loss stays */
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_SAND_VEIL);SAME;set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_SAND_FORCE);SAME;
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_RAIN_DISH);is(of(0,0),60,60,60,69,69,60,60,60);
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_DRY_SKIN);is(of(0,0),60,60,60,69,69,60,60,60);
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_CHLOROPHYLL);SAME;                   /* only in its own weather */
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_PROTOSYNTHESIS);SAME;
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_QUARK_DRIVE);SAME;
    m.units[0][0].tak=90;set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_RAIN_DISH);assert(of(0,0).tak==99);
}
static void sand(void)
{
    start(3);field(FB_WEATHER_SAND,0);
    set(0,0,POKEMON_TYPE_GROUND,-1,0);is(of(0,0),69,69,69,69,69,60,60,60);        /* the five physical attributes +15% */
    set(0,0,POKEMON_TYPE_ROCK,POKEMON_TYPE_WATER,0);is(of(0,0),69,69,69,69,69,60,60,60);
    set(0,0,POKEMON_TYPE_STEEL,-1,0);SAME;                                         /* Steel is left alone */
    set(0,0,POKEMON_TYPE_NORMAL,-1,0);is(of(0,0),60,60,60,48,60,60,48,48);        /* everybody else: catching, tackling and throwing accuracy -20% */
    set(0,0,POKEMON_TYPE_GROUND,POKEMON_TYPE_STEEL,0);is(of(0,0),69,69,69,69,69,60,60,60);
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_SAND_RUSH);is(of(0,0),72,60,60,48,60,60,48,48);
    /* Sand Veil (evasion) is +20% agility and Sand Force (power) +20% strength, on top of the type's own (his card, 2026-12-22) */
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_SAND_VEIL);is(of(0,0),60,72,60,48,60,60,48,48);
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_SAND_FORCE);is(of(0,0),60,60,72,48,60,60,48,48);
    set(0,0,POKEMON_TYPE_GROUND,-1,ABILITY_ID_SAND_VEIL);is(of(0,0),69,83,69,69,69,60,60,60);          /* 60 * 1.15 * 1.2 = 82.8 */
    set(0,0,POKEMON_TYPE_GROUND,POKEMON_TYPE_STEEL,ABILITY_ID_SAND_FORCE);is(of(0,0),69,69,83,69,69,60,60,60);
    set(0,0,POKEMON_TYPE_WATER,-1,ABILITY_ID_SAND_FORCE);is(of(0,0),60,60,72,48,60,60,48,48);          /* every holder, whatever its type */
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_STEAM_ENGINE);is(of(0,0),60,60,60,48,60,60,48,48);        /* Steam Engine is not for the sand */
    m.units[0][0].agi=90;set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_SAND_VEIL);assert(of(0,0).agi==99);  /* never above 99 */
}
static void snow(void)
{
    start(3);field(FB_WEATHER_SNOW,0);
    set(0,0,POKEMON_TYPE_ICE,-1,0);is(of(0,0),60,60,60,72,72,60,60,60);          /* Ice: tackling and stamina +20%, speed untouched */
    set(0,0,POKEMON_TYPE_ICE,POKEMON_TYPE_WATER,0);is(of(0,0),60,60,60,72,72,60,60,60);
    set(0,0,POKEMON_TYPE_NORMAL,-1,0);is(of(0,0),57,60,60,60,60,60,60,60);       /* everybody else: speed -5% */
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_SLUSH_RUSH);is(of(0,0),68,60,60,60,60,60,60,60); /* 60 * .95 * 1.2 = 68.4 */
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_STEAM_ENGINE);is(of(0,0),57,60,60,60,60,60,60,60);
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_SAND_VEIL);is(of(0,0),57,60,60,60,60,60,60,60);
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_SAND_FORCE);is(of(0,0),57,60,60,60,60,60,60,60);
    set(0,0,POKEMON_TYPE_ICE,-1,ABILITY_ID_ICE_BODY);is(of(0,0),60,60,60,83,83,60,60,60);     /* 60 * 1.2 * 1.15 = 82.8 */
}
static void winds(void)
{
    start(3);field(FB_WEATHER_WINDS,0);
    set(0,0,POKEMON_TYPE_FLYING,-1,0);is(of(0,0),72,60,60,60,60,60,60,60);
    set(0,0,POKEMON_TYPE_NORMAL,POKEMON_TYPE_FLYING,0);is(of(0,0),72,60,60,60,60,60,60,60);
    set(0,0,POKEMON_TYPE_NORMAL,-1,0);SAME;set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_LEVITATE);SAME;
}
static void terrains(void)
{
    start(3);
    field(0,FB_TERRAIN_GRASSY);
    set(0,0,POKEMON_TYPE_GRASS,-1,0);is(of(0,0),69,60,60,60,60,60,60,60);        /* Grass +15% speed */
    set(0,0,POKEMON_TYPE_NORMAL,-1,0);is(of(0,0),51,60,60,60,60,60,60,60);       /* the rest of the grounded -15% */
    set(0,0,POKEMON_TYPE_GRASS,POKEMON_TYPE_FLYING,0);SAME;                       /* not grounded: untouched, even a Grass type */
    set(0,0,POKEMON_TYPE_NORMAL,POKEMON_TYPE_FLYING,0);SAME;
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_LEVITATE);SAME;
    set(0,0,POKEMON_TYPE_PSYCHIC,-1,ABILITY_ID_LEVITATE);SAME;
    field(0,FB_TERRAIN_ELECTRIC);
    set(0,0,POKEMON_TYPE_NORMAL,-1,0);is(of(0,0),63,63,60,60,60,60,60,60);       /* everybody grounded: speed and agility +5% */
    set(0,0,POKEMON_TYPE_ELECTRIC,-1,0);is(of(0,0),69,69,60,60,60,60,60,60);     /* Electric types: +15% instead */
    set(0,0,POKEMON_TYPE_ELECTRIC,POKEMON_TYPE_FLYING,0);SAME;
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_SURGE_SURFER);is(of(0,0),76,63,60,60,60,60,60,60); /* 60 * 1.05 * 1.2 = 75.6 */
    /* Quark Drive: +20% on the best attribute while the terrain is up, grounded or not (Iron Jugulis flies) */
    m.units[0][0]=(FootballAttributes){40,52,60,70,45,75,55,45};
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_QUARK_DRIVE);is(of(0,0),42,55,60,70,45,90,55,45);   /* speed and agility +5%, thp 75 * 1.2 */
    set(0,0,POKEMON_TYPE_DARK,POKEMON_TYPE_FLYING,ABILITY_ID_QUARK_DRIVE);is(of(0,0),40,52,60,70,45,90,55,45);
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_PROTOSYNTHESIS);is(of(0,0),42,55,60,70,45,75,55,45);   /* not its terrain */
    m.units[0][0]=SIXTY;
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_LEVITATE);SAME;
    field(0,FB_TERRAIN_GRASSY);set(0,0,POKEMON_TYPE_GRASS,POKEMON_TYPE_FLYING,ABILITY_ID_QUARK_DRIVE);SAME;   /* only the Electric one */
    field(0,FB_TERRAIN_MISTY);
    set(0,0,POKEMON_TYPE_FAIRY,-1,0);is(of(0,0),65,65,65,65,65,65,65,65);        /* Fairy: a flat 5 points on every attribute */
    set(0,0,POKEMON_TYPE_DRAGON,-1,0);is(of(0,0),48,48,48,48,48,48,48,48);       /* a grounded Dragon: -20% on every one */
    set(0,0,POKEMON_TYPE_DRAGON,POKEMON_TYPE_FLYING,0);SAME;                      /* Dragonite flies over it */
    set(0,0,POKEMON_TYPE_FAIRY,POKEMON_TYPE_FLYING,0);SAME;
    set(0,0,POKEMON_TYPE_NORMAL,-1,0);SAME;
    field(0,FB_TERRAIN_PSYCHIC);
    set(0,0,POKEMON_TYPE_PSYCHIC,-1,0);is(of(0,0),60,60,60,60,60,60,78,78);       /* catching and throwing accuracy +30% */
    set(0,0,POKEMON_TYPE_PSYCHIC,POKEMON_TYPE_FLYING,0);SAME;
    set(0,0,POKEMON_TYPE_NORMAL,-1,0);SAME;
    /* A weather and a terrain stack. */
    field(FB_WEATHER_SNOW,FB_TERRAIN_GRASSY);
    set(0,0,POKEMON_TYPE_GRASS,POKEMON_TYPE_ICE,0);is(of(0,0),69,60,60,72,72,60,60,60);
    set(0,0,POKEMON_TYPE_NORMAL,-1,0);is(of(0,0),48,60,60,60,60,60,60,60);        /* 60 * .95 * .85 = 48.45 */
}
static unsigned actor_of(unsigned side,unsigned member)
{
    for(unsigned i=0;i<22;++i)if(m.actors[i].home==(side==FB_HOME) && m.actors[i].roster==member)return i;
    assert(!"every member of the lineup is on the field");return 22;
}
static void formation(void)
{
    /* The snap's 22 carry the changed attributes, of both teams, wherever they line up: with the ball HOME's members 0..10 are on the field and the
     * AWAY team's 11..21. Film Study's read comes on top of the defense. */
    start(5);m.rules.offense=FB_HOME;
    set(FB_HOME,2,POKEMON_TYPE_WATER,-1,0);set(FB_AWAY,13,POKEMON_TYPE_ROCK,-1,0);set(FB_HOME,4,POKEMON_TYPE_GRASS,-1,ABILITY_ID_CHLOROPHYLL);set(FB_AWAY,14,POKEMON_TYPE_WATER,-1,0);
    field(FB_WEATHER_SUN,0);m.field.locked=1;
    m.phase=FB_LIVE_CALL;assert(football_live_call(&m,FB_PASS_SLANTS));
    const FootballLiveActor *w=&m.actors[actor_of(FB_HOME,2)],*r=&m.actors[actor_of(FB_AWAY,13)],*c=&m.actors[actor_of(FB_HOME,4)],*n=&m.actors[actor_of(FB_AWAY,15)],*aw=&m.actors[actor_of(FB_AWAY,14)];
    is(w->attributes,55,55,55,55,55,55,55,55);
    assert(r->attributes.spd==60 && r->attributes.cth==60);                       /* Rock in the sun: nothing */
    assert(c->attributes.spd==72 && n->attributes.spd==60);
    assert(aw->attributes.cth==55);                                               /* the other team's Water type too */
    assert(football_weather_actor_trend(&m,actor_of(FB_HOME,2))==-1 && football_weather_actor_trend(&m,actor_of(FB_HOME,4))==1 && football_weather_actor_trend(&m,actor_of(FB_AWAY,15))==0);
    assert(football_weather_actor_trend(&m,actor_of(FB_AWAY,14))==-1 && football_weather_actor_trend(&m,22)==0 && football_weather_actor_trend(NULL,0)==0);
    /* With nothing in force nobody is changed and nobody is marked. */
    start(5);m.rules.offense=FB_HOME;set(FB_HOME,2,POKEMON_TYPE_WATER,-1,0);field(0,0);
    m.phase=FB_LIVE_CALL;assert(football_live_call(&m,FB_PASS_SLANTS));assert(m.actors[actor_of(FB_HOME,2)].attributes.spd==60);
    assert(football_weather_actor_trend(&m,actor_of(FB_HOME,2))==0);
    /* A condition set by a summoner works the same as one set by hand, from the snap that follows the call. */
    start(5);m.rules.offense=FB_HOME;set(FB_HOME,2,POKEMON_TYPE_WATER,-1,0);set(FB_HOME,5,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_DROUGHT);
    m.phase=FB_LIVE_CALL;assert(football_weather_choose(&m,FB_HOME,5));assert(football_live_call(&m,FB_PASS_SLANTS));
    assert(m.field.weather==FB_WEATHER_SUN && m.actors[actor_of(FB_HOME,2)].attributes.spd==55);
}
static void lightning(void)
{
    start(9);
    /* About 7% of the plays in rain, none in anything else, and the strike comes in the first second and a half or so. */
    unsigned strikes=0;float early=9,late=0;
    field(FB_WEATHER_RAIN,0);
    for(unsigned n=0;n<20000;++n){m.special=0;football_weather_snap(&m);if(m.zap_at>=0){strikes++;if(m.zap_at<early)early=m.zap_at;if(m.zap_at>late)late=m.zap_at;}}
    assert(strikes>1200 && strikes<1600 && early>=.5f && late<1.5f);
    for(unsigned w=0;w<FB_WEATHER_COUNT;++w){
        if(w==FB_WEATHER_RAIN)continue;
        field(w,0);for(unsigned n=0;n<2000;++n){m.special=0;football_weather_snap(&m);assert(m.zap_at<0);}
    }
    field(FB_WEATHER_RAIN,0);for(unsigned n=0;n<2000;++n){m.special=FB_SPECIAL_PUNT;football_weather_snap(&m);assert(m.zap_at<0);}   /* never on a kick */
    m.special=0;
    /* Whoever holds the ball when it strikes: slowed to half, or overcharged to 1.3x if Electric, Lightning Rod or Volt Absorb. */
    struct { int t1;unsigned ability;unsigned want; } cases[]={
        {POKEMON_TYPE_NORMAL,0,1},{POKEMON_TYPE_WATER,0,1},{POKEMON_TYPE_GROUND,0,1},{POKEMON_TYPE_ELECTRIC,0,2},{POKEMON_TYPE_FLYING,ABILITY_ID_LIGHTNING_ROD,2},
        {POKEMON_TYPE_NORMAL,ABILITY_ID_VOLT_ABSORB,2},{POKEMON_TYPE_NORMAL,ABILITY_ID_MOTOR_DRIVE,1}};
    for(unsigned k=0;k<sizeof cases/sizeof *cases;++k){
        start(9);field(FB_WEATHER_RAIN,0);
        m.phase=FB_LIVE_PLAY;m.special=0;m.flying=false;m.carrier=3;m.actors[3].home=true;m.actors[3].roster=7;m.actors[3].zap=0;
        set(FB_HOME,7,cases[k].t1,-1,cases[k].ability);
        m.zap_at=.8f;m.zap_actor=22;m.zap_kind=0;
        m.elapsed=.5f;football_weather_step(&m);assert(m.zap_actor==22 && m.actors[3].zap==0);       /* not yet */
        m.elapsed=.9f;m.flying=true;football_weather_step(&m);assert(m.zap_actor==22);                  /* the ball is in the air: it waits for the catch */
        m.flying=false;football_weather_step(&m);
        assert(m.zap_actor==3 && m.zap_kind==cases[k].want && m.actors[3].zap==cases[k].want);
        const unsigned first=m.actors[3].zap;m.carrier=4;m.actors[4].home=true;football_weather_step(&m);assert(m.actors[4].zap==0 && m.actors[3].zap==first); /* once a play */
    }
    /* ... a passive is read like the ability (Lightning Rod as a passive overcharges, Motor Drive does not) */
    for(unsigned k=0;k<3;++k){
        static const unsigned passive[3]={ABILITY_ID_LIGHTNING_ROD,ABILITY_ID_MOTOR_DRIVE,ABILITY_ID_VOLT_ABSORB};
        start(9);field(FB_WEATHER_RAIN,0);
        m.phase=FB_LIVE_PLAY;m.special=0;m.flying=false;m.carrier=3;m.actors[3].home=true;m.actors[3].roster=7;m.actors[3].zap=0;
        set(FB_HOME,7,POKEMON_TYPE_NORMAL,-1,0);m.passive[FB_HOME][7]=passive[k];
        m.zap_at=.8f;m.zap_actor=22;m.zap_kind=0;m.elapsed=.9f;football_weather_step(&m);
        assert(m.zap_actor==3 && m.zap_kind==(k==1?1u:2u) && m.actors[3].zap==(k==1?1u:2u));
    }
    start(9);field(FB_WEATHER_RAIN,0);m.special=0;m.zap_at=-1;m.zap_actor=22;m.elapsed=5;football_weather_step(&m);assert(m.zap_actor==22);
    /* The speed itself. */
    assert(football_weather_zap_scale(0)==1.0f && fabsf(football_weather_zap_scale(1)-.5f)<1e-6f && fabsf(football_weather_zap_scale(2)-1.3f)<1e-6f);
    float top[3]={0};
    for(unsigned z=0;z<3;++z){
        FootballLiveActor a={.attributes=SIXTY};a.zap=(uint8_t)z;
        for(unsigned n=0;n<400;++n)football_live_move(&a,1,0,false);
        top[z]=a.vx;
    }
    assert(fabsf(top[0]-7.0f)<.05f && fabsf(top[1]-3.5f)<.05f && fabsf(top[2]-9.1f)<.05f);
}
static void slick_ball(void)
{
    start(4);
    FootballLiveActor a={.home=true,.roster=1};set(FB_HOME,1,POKEMON_TYPE_NORMAL,-1,0);
    assert(football_weather_fumble(&m,&a)==8 && football_weather_contested_drop(&m,&a)==0 && football_weather_fg_yards(&m,&a)==0);
    field(FB_WEATHER_RAIN,0);
    assert(football_weather_fumble(&m,&a)==30 && football_weather_contested_drop(&m,&a)==6 && football_weather_fg_yards(&m,&a)==5);
    set(FB_HOME,1,POKEMON_TYPE_WATER,POKEMON_TYPE_FLYING,0);                             /* Water types are unaffected */
    assert(football_weather_fumble(&m,&a)==8 && football_weather_contested_drop(&m,&a)==0 && football_weather_fg_yards(&m,&a)==0);
    FootballLiveActor b={.home=false,.roster=1};set(FB_AWAY,1,POKEMON_TYPE_FIRE,-1,0);
    assert(football_weather_fumble(&m,&b)==30);                                         /* the other team's players slip too */
    for(unsigned w=0;w<FB_WEATHER_COUNT;++w)if(w!=FB_WEATHER_RAIN){field(w,FB_TERRAIN_GRASSY);assert(football_weather_fumble(&m,&b)==8 && football_weather_contested_drop(&m,&b)==0 && football_weather_fg_yards(&m,&b)==0);}
    /* The field goal: the same kick counts 5 yards longer in rain, and the range is that much shorter. */
    start(4);m.phase=FB_LIVE_CALL;m.rules.offense=FB_HOME;m.rules.ball=55;                /* 62 yards, the longest */
    assert(football_live_fg_distance(&m)==62 && football_live_special_allowed(&m,FB_SPECIAL_FIELD_GOAL));
    unsigned clear_chance=football_live_fg_chance(&m);m.rules.ball=70;unsigned short_clear=football_live_fg_chance(&m);m.rules.ball=55;
    field(FB_WEATHER_RAIN,0);
    assert(!football_live_special_allowed(&m,FB_SPECIAL_FIELD_GOAL) && football_live_fg_chance(&m)<clear_chance);
    m.rules.ball=70;assert(football_live_special_allowed(&m,FB_SPECIAL_FIELD_GOAL) && football_live_fg_chance(&m)<short_clear);
    m.rules.ball=59;assert(football_live_fg_distance(&m)==58 && !football_live_special_allowed(&m,FB_SPECIAL_FIELD_GOAL));   /* 58 yards: 57 is the longest in rain */
    m.rules.ball=60;assert(football_live_fg_distance(&m)==57 && football_live_special_allowed(&m,FB_SPECIAL_FIELD_GOAL));
    m.rules.ball=55;set(FB_HOME,m.actors[0].roster,POKEMON_TYPE_WATER,-1,0);m.actors[0].home=true;
    assert(football_live_special_allowed(&m,FB_SPECIAL_FIELD_GOAL) && football_live_fg_chance(&m)==clear_chance);
    /* The extra point is not a field goal: rain leaves it. */
    start(4);m.phase=FB_LIVE_CALL;m.rules.offense=FB_HOME;unsigned xp=football_live_extra_point_chance(&m);field(FB_WEATHER_RAIN,0);assert(football_live_extra_point_chance(&m)==xp);
}
static void deep_passes(void)
{
    start(4);FootballLiveActor qb={.home=true,.roster=0};set(FB_HOME,0,POKEMON_TYPE_NORMAL,-1,0);
    const float e=.7f;
    assert(football_weather_pass_error(&m,&qb,30,e)==e);
    field(FB_WEATHER_SUN,0);
    assert(football_weather_pass_error(&m,&qb,19.9f,e)==e);                              /* a short pass is the same in the sun */
    assert(fabsf(football_weather_pass_error(&m,&qb,30,e)-(e+6))<1e-4f);                  /* 0.20 yards of scatter for each yard thrown */
    set(FB_HOME,0,POKEMON_TYPE_FIRE,POKEMON_TYPE_FLYING,0);assert(football_weather_pass_error(&m,&qb,30,e)==e);      /* a Fire QB is not bothered */
    set(FB_HOME,0,POKEMON_TYPE_NORMAL,-1,0);
    field(FB_WEATHER_RAIN,0);assert(football_weather_pass_error(&m,&qb,30,e)==e);
    field(FB_WEATHER_WINDS,0);
    assert(football_weather_pass_error(&m,&qb,19.9f,e)==e);
    assert(fabsf(football_weather_pass_error(&m,&qb,30,e)-(e*1.5f+12))<1e-4f);
    set(FB_HOME,0,POKEMON_TYPE_FIRE,-1,0);assert(football_weather_pass_error(&m,&qb,30,e)>e*1.5f+11);                  /* wind does not care about Fire */
}
static void wind_on_kicks(void)
{
    start(4);
    uint32_t before=m.rng;
    for(unsigned w=0;w<FB_WEATHER_COUNT;++w){
        if(w==FB_WEATHER_WINDS)continue;
        field(w,FB_TERRAIN_ELECTRIC);assert(football_weather_goal_swing(&m)==0 && football_weather_punt_swing(&m)==0 && m.rng==before);   /* no draw outside the wind */
    }
    field(FB_WEATHER_WINDS,0);
    float lo=99,hi=-99,plo=99,phi=-99;
    for(unsigned n=0;n<2000;++n){float g=football_weather_goal_swing(&m),p=football_weather_punt_swing(&m);if(g<lo)lo=g;if(g>hi)hi=g;if(p<plo)plo=p;if(p>phi)phi=p;}
    assert(lo<-19 && hi>19 && lo>=-20 && hi<=20 && plo<-7.5f && phi>7.5f && plo>=-8 && phi<=8 && m.rng!=before);
}
/* Whole games with one condition in force the whole time: they finish, replay the same, and a condition that changes nothing for these players
 * (no types, no abilities) leaves every game exactly as it was without it. */
typedef struct { unsigned scrimmage,fumbles,zapped,zap_flags_ok; } Count;
static uint32_t whole_games(unsigned weather,unsigned terrain,unsigned games,Count *count)
{
    uint32_t signature=0;
    for(unsigned g=0;g<games;++g){
        start(100+g);m.autoplay=1;unsigned guard=0;
        while(m.phase!=FB_LIVE_END){
            assert(++guard<400000);
            if(m.phase==FB_LIVE_CALL){field(weather,terrain);m.field.locked=1;assert(football_live_defend(&m,FB_DEF_MAN));}
            const unsigned before=m.snaps;
            football_live_tick(&m,16,(FootballLiveInput){.receiver=-1});
            if(m.snaps==before)continue;
            signature=signature*31u+(uint32_t)(m.result.kind*7+m.result.yards+100)+m.rules.ball+m.rules.seconds_left;
            if(count && !m.special){
                count->scrimmage++;
                count->fumbles+=m.result.kind==FB_RESULT_FUMBLE || m.result.kind==FB_RESULT_FUMBLE_RECOVERED;
                if(m.zap_actor<22){count->zapped++;count->zap_flags_ok+=m.actors[m.zap_actor].zap==m.zap_kind && m.zap_kind>=1 && m.zap_kind<=2;}
            }
        }
        signature=signature*131u+m.rules.score[0]*17u+m.rules.score[1];
    }
    return signature;
}
static void whole(void)
{
    const uint32_t clear=whole_games(0,0,12,NULL);
    assert(whole_games(0,0,12,NULL)==clear);
    assert(whole_games(0,FB_TERRAIN_PSYCHIC,12,NULL)==clear);                            /* nobody here is Psychic: nothing changes */
    assert(whole_games(0,FB_TERRAIN_MISTY,12,NULL)==clear && whole_games(0,FB_TERRAIN_GRASSY,12,NULL)!=clear);
    for(unsigned w=1;w<FB_WEATHER_COUNT;++w){
        const uint32_t a=whole_games(w,0,12,NULL);
        assert(a==whole_games(w,0,12,NULL) && a!=clear);                                 /* each plays differently, and the same way each time */
    }
    /* In rain the ball is dropped more often: fumbles at least double (30 per mille a tackle against 8), and the lightning strikes about 7% of the
     * plays, each leaving a zapped carrier. 60 games each. */
    Count dry={0},wet={0};
    whole_games(0,0,60,&dry);whole_games(FB_WEATHER_RAIN,0,60,&wet);
    assert(dry.scrimmage>3000 && wet.scrimmage>3000 && dry.zapped==0);
    assert(wet.fumbles>=2*dry.fumbles+10);
    const float rate=(float)wet.zapped/wet.scrimmage;
    assert(rate>.045f && rate<.085f && wet.zap_flags_ok==wet.zapped);
}
/* One pass, set up by hand: HOME has the ball, the snap is taken and the first receiver is thrown to. */
static void tick(unsigned pressed,int receiver){football_live_tick(&m,17,(FootballLiveInput){.pressed=pressed,.receiver=receiver});}
static void pass_setup(uint32_t seed,unsigned weather)
{
    start(seed);m.rules.offense=FB_HOME;field(weather,0);m.field.locked=1;
    m.phase=FB_LIVE_CALL;assert(football_live_call(&m,FB_PASS_SLANTS));
    tick(FB_LIVE_ACTION,-1);assert(m.phase==FB_LIVE_PLAY && !m.flying);
}
/* Where a throw to a receiver 30 yards down the field, standing still, comes down: the mean miss in yards. */
static float scatter(unsigned weather,int t1,int t2)
{
    double sum=0;unsigned n=0;
    for(uint32_t seed=1;seed<=240;++seed){
        pass_setup(seed,weather);
        set(FB_HOME,0,t1,t2,0);                                                         /* the QB is member 0 */
        FootballLiveActor *r=&m.actors[2];r->x=m.los+30;r->y=26;r->vx=r->vy=0;
        tick(0,0);assert(m.flying && m.thrown && m.target==2);
        sum+=hypot(m.to_x-(m.los+30),m.to_y-26);n++;
    }
    return (float)(sum/n);
}
static void throws(void)
{
    const float clear=scatter(0,POKEMON_TYPE_NORMAL,-1);
    assert(clear>.6f && clear<1.6f);
    assert(scatter(FB_WEATHER_RAIN,POKEMON_TYPE_NORMAL,-1)<1.6f);
    assert(scatter(FB_WEATHER_SUN,POKEMON_TYPE_NORMAL,-1)>4.0f);                          /* about 35 yards through the air: 7 yards more error, half of it on average */
    assert(scatter(FB_WEATHER_SUN,POKEMON_TYPE_FIRE,-1)<1.6f);
    assert(scatter(FB_WEATHER_WINDS,POKEMON_TYPE_NORMAL,-1)>8.0f);
}
/* A ball coming down between a receiver and a defender: the share of them caught. */
static float caught(unsigned weather,int receiver_type)
{
    unsigned yes=0;const unsigned trials=4000;
    for(uint32_t seed=1;seed<=trials;++seed){
        pass_setup(seed,weather);
        set(FB_HOME,2,receiver_type,-1,0);
        tick(0,0);assert(m.flying && m.target==2);
        for(unsigned i=0;i<22;++i){m.actors[i].x=118;m.actors[i].y=2+i;m.actors[i].vx=m.actors[i].vy=0;}
        m.actors[2].x=m.to_x-1;m.actors[2].y=m.to_y;m.actors[11].x=m.to_x+1;m.actors[11].y=m.to_y;
        m.flight=m.flight_time;
        tick(0,-1);
        yes+=m.caught && m.phase==FB_LIVE_PLAY && m.carrier==2;
    }
    return (float)yes/trials;
}
static void catches(void)
{
    const float dry=caught(0,POKEMON_TYPE_NORMAL),wet=caught(FB_WEATHER_RAIN,POKEMON_TYPE_NORMAL),water=caught(FB_WEATHER_RAIN,POKEMON_TYPE_WATER);
    assert(dry>.45f && dry<.70f);
    assert(wet<dry-.025f && wet>dry-.09f);                                                /* slightly more drops on a contested ball */
    assert(fabsf(water-dry)<.025f);                                                        /* a Water type holds on */
}
/* Kicks in the wind: a short field goal's chance moves either way, a punt's length swings. */
static void kick(unsigned weather,unsigned special,float *make,float *spread)
{
    unsigned good=0,n=0;double sum=0,sq=0;
    for(uint32_t seed=1;seed<=600;++seed){
        start(seed);m.autoplay=1;m.rules.offense=FB_HOME;field(weather,0);m.field.locked=1;m.rules.ball=special==FB_SPECIAL_FIELD_GOAL?96:40;
        m.phase=FB_LIVE_CALL;assert(football_live_special(&m,(FootballSpecial)special));
        for(unsigned t=0;t<3000 && m.stage!=FB_STAGE_FLIGHT;++t)tick(0,-1);
        assert(m.stage==FB_STAGE_FLIGHT);
        if(special==FB_SPECIAL_FIELD_GOAL){good+=m.kick_good;}else{sum+=m.kick_yards;sq+=(double)m.kick_yards*m.kick_yards;}
        n++;
    }
    *make=(float)good/n;*spread=n?(float)sqrt(sq/n-(sum/n)*(sum/n)):0;
}
static void kicks(void)
{
    float make_clear,make_wind,make_rain,spread_clear,spread_wind,spread_rain,unused;
    kick(0,FB_SPECIAL_FIELD_GOAL,&make_clear,&unused);kick(FB_WEATHER_WINDS,FB_SPECIAL_FIELD_GOAL,&make_wind,&unused);kick(FB_WEATHER_RAIN,FB_SPECIAL_FIELD_GOAL,&make_rain,&unused);
    assert(make_clear>.95f && make_wind<make_clear-.03f && make_rain<make_clear-.02f);   /* the wind costs a short kick a few points on average */
    kick(0,FB_SPECIAL_PUNT,&unused,&spread_clear);kick(FB_WEATHER_WINDS,FB_SPECIAL_PUNT,&unused,&spread_wind);kick(FB_WEATHER_RAIN,FB_SPECIAL_PUNT,&unused,&spread_rain);
    assert(spread_clear>1.0f && spread_wind>spread_clear*1.6f && spread_rain<spread_clear*1.2f);      /* a punt is much harder to judge */
}
/* A passive does what the same ability does (lorenzo 2026-12-20): in sun, rain, sand, snow and on terrain, and the ability and the passive never add up twice. */
static void passives(void)
{
    start(3);
    field(FB_WEATHER_RAIN,0);
    set(0,0,POKEMON_TYPE_NORMAL,-1,0);m.passive[0][0]=ABILITY_ID_SWIFT_SWIM;is(of(0,0),72,60,60,60,60,60,60,60);
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_SWIFT_SWIM);is(of(0,0),72,60,60,60,60,60,60,60);                   /* both: once, not twice */
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_SWIFT_SWIM);m.passive[0][0]=0;is(of(0,0),72,60,60,60,60,60,60,60);
    m.passive[0][0]=ABILITY_ID_RAIN_DISH;set(0,0,POKEMON_TYPE_NORMAL,-1,0);is(of(0,0),60,60,60,69,69,60,60,60);
    m.passive[0][0]=ABILITY_ID_DRY_SKIN;is(of(0,0),60,60,60,69,69,60,60,60);
    field(FB_WEATHER_SUN,0);
    m.passive[0][0]=ABILITY_ID_CHLOROPHYLL;is(of(0,0),72,60,60,60,60,60,60,60);
    m.passive[0][0]=ABILITY_ID_DRY_SKIN;is(of(0,0),60,60,60,51,51,60,60,60);
    m.passive[0][0]=ABILITY_ID_PROTOSYNTHESIS;is(of(0,0),72,60,60,60,60,60,60,60);
    set(0,0,POKEMON_TYPE_WATER,-1,0);m.passive[0][0]=ABILITY_ID_THICK_FAT;SAME;                                   /* a sun-proof passive keeps a Water type's stats */
    m.passive[0][0]=0;is(of(0,0),55,55,55,55,55,55,55,55);
    m.passive[0][0]=ABILITY_ID_STEAM_ENGINE;is(of(0,0),67,55,55,55,55,55,55,55);                                  /* a Water type in the sun: 72 - 5 */
    field(FB_WEATHER_RAIN,0);is(of(0,0),72,60,60,60,60,60,60,60);
    field(FB_WEATHER_SAND,0);set(0,0,POKEMON_TYPE_NORMAL,-1,0);m.passive[0][0]=ABILITY_ID_SAND_RUSH;is(of(0,0),72,60,60,48,60,60,48,48);
    m.passive[0][0]=ABILITY_ID_SAND_VEIL;is(of(0,0),60,72,60,48,60,60,48,48);
    m.passive[0][0]=ABILITY_ID_SAND_FORCE;is(of(0,0),60,60,72,48,60,60,48,48);
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_SAND_FORCE);is(of(0,0),60,60,72,48,60,60,48,48);                   /* both: once, not twice */
    set(0,0,POKEMON_TYPE_NORMAL,-1,0);m.passive[0][0]=ABILITY_ID_SAND_RUSH;
    field(FB_WEATHER_SNOW,0);m.passive[0][0]=ABILITY_ID_SLUSH_RUSH;is(of(0,0),68,60,60,60,60,60,60,60);          /* 60 * .95 * 1.2 */
    m.passive[0][0]=ABILITY_ID_ICE_BODY;is(of(0,0),57,60,60,69,69,60,60,60);
    /* Terrain: Surge Surfer and Quark Drive as passives, and Levitate as a passive keeps the feet off it. */
    field(FB_WEATHER_CLEAR,FB_TERRAIN_ELECTRIC);set(0,0,POKEMON_TYPE_NORMAL,-1,0);m.passive[0][0]=ABILITY_ID_SURGE_SURFER;is(of(0,0),76,63,60,60,60,60,60,60);
    m.passive[0][0]=ABILITY_ID_QUARK_DRIVE;is(of(0,0),76,63,60,60,60,60,60,60);                                  /* 60 * 1.05 * 1.2 = 75.6, the best (spd, first of a tie) */
    m.passive[0][0]=ABILITY_ID_LEVITATE;SAME;
    set(0,0,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_LEVITATE);m.passive[0][0]=0;SAME;
    field(FB_WEATHER_CLEAR,FB_TERRAIN_GRASSY);set(0,0,POKEMON_TYPE_NORMAL,-1,0);m.passive[0][0]=0;is(of(0,0),51,60,60,60,60,60,60,60);
    m.passive[0][0]=ABILITY_ID_LEVITATE;SAME;
    /* The opponent's passive slot is read the same way (the match never fills it, but a test or a later feature may) */
    field(FB_WEATHER_RAIN,0);m.passive[1][2]=ABILITY_ID_SWIFT_SWIM;assert(of(1,2).spd==72 && of(1,3).spd==60);
}
int main(void)
{
    assert(football_roster_init(&roster));roster.count=22;
    for(unsigned i=0;i<22;++i)roster.player[i].attributes=SIXTY;
    clear_leaves_everything();sun();rain();passives();sand();snow();winds();terrains();formation();lightning();slick_ball();deep_passes();wind_on_kicks();throws();catches();kicks();whole();
    puts("football weather effects: attributes by type and ability, grounded terrain, lightning, slick ball, field goals, deep passes, wind, thrown and caught balls, kicks and whole games passed");
    return 0;
}

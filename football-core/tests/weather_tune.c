#include "football_weather.h"
#include "football_live_systems.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* The tool the weather and terrain numbers were set with (`make -C football-core weather-tune`; not part of `make test`). It plays whole games, the
 * AI against itself on mirrored attributes (all 60, like ai_test), with one condition forced for the whole match, and prints how the match changes
 * against the same seeds in clear weather. A number in FootballWeatherTuning that he or I want to change is changed here first and read off. */
static FootballRoster roster;
static FootballLive m;
typedef struct {
    unsigned games,snaps,att,comp,inc,intc,sack,fumbles,deep_att,deep_comp,fg_att,fg_good,xp_att,xp_good,punts,scrimmage,zapped,runs;
    double points,punt_yards,rush_yards,pass_yards,lead;unsigned home_wins;
} R;
static R play_with(unsigned weather,unsigned terrain,unsigned home_ability,unsigned first,unsigned games)
{
    R r={0};
    for(unsigned g=0;g<games;++g){
        assert(football_live_begin(&m,&roster,first+g,1));
        /* Mirror match: same attributes on both sides, and no types or abilities, so only the condition itself moves the numbers. */
        for(unsigned i=0;i<22;++i){
            m.units[0][i]=m.units[1][i];
            for(unsigned s=0;s<2;++s){m.type[s][i][0]=m.type[s][i][1]=-1;m.ability[s][i]=(uint16_t)(s==FB_HOME?home_ability:0);}
        }
        m.autoplay=1;unsigned guard=0;
        while(m.phase!=FB_LIVE_END){
            assert(++guard<400000);
            if(m.phase==FB_LIVE_CALL){
                m.field.weather=(uint8_t)weather;m.field.terrain=(uint8_t)terrain;m.field.locked=1;
                m.field.half=(uint8_t)(weather||terrain?football_weather_half(&m):0);
                assert(football_live_defend(&m,FB_DEF_MAN));
            }
            const unsigned before=m.snaps;const FootballPlayDefinition *p=football_playbook_get(m.play);
            football_live_tick(&m,16,(FootballLiveInput){.receiver=-1});
            if(m.snaps==before)continue;
            r.snaps++;
            if(m.special==FB_SPECIAL_FIELD_GOAL){r.fg_att++;r.fg_good+=m.event==FB_EVENT_FIELD_GOAL;continue;}
            if(m.special==FB_SPECIAL_EXTRA_POINT){r.xp_att++;r.xp_good+=m.event==FB_EVENT_EXTRA_POINT;continue;}
            if(m.special==FB_SPECIAL_PUNT){r.punts++;r.punt_yards+=m.kick_yards;continue;}
            if(m.special)continue;
            r.scrimmage++;r.zapped+=m.zap_actor<22;
            const float air=hypotf(m.to_x-m.from_x,m.to_y-m.from_y);
            const bool deep=p && p->type==FB_PLAY_PASS && air>=football_weather_tuning.deep_yards;
            switch(m.result.kind){
            case FB_RESULT_RUN:r.runs++;r.rush_yards+=m.result.yards;break;
            case FB_RESULT_COMPLETE:r.att++;r.comp++;r.pass_yards+=m.result.yards;if(deep){r.deep_att++;r.deep_comp++;}break;
            case FB_RESULT_INCOMPLETE:r.att++;r.inc++;if(deep)r.deep_att++;break;
            case FB_RESULT_INTERCEPTION:r.att++;r.intc++;if(deep)r.deep_att++;break;
            case FB_RESULT_SACK:r.sack++;break;
            case FB_RESULT_FUMBLE:case FB_RESULT_FUMBLE_RECOVERED:r.fumbles++;break;
            default:break;
            }
        }
        r.games++;r.points+=m.rules.score[0]+m.rules.score[1];
        r.lead+=(double)m.rules.score[FB_HOME]-m.rules.score[FB_AWAY];r.home_wins+=m.rules.score[FB_HOME]>m.rules.score[FB_AWAY];
    }
    return r;
}
static R play(unsigned weather,unsigned terrain,unsigned first,unsigned games){return play_with(weather,terrain,0,first,games);}
static void row(const char *label,const R *r,const R *base)
{
    const double g=r->games;
    printf("%-34s pts %5.1f | att %4.1f comp %4.1f%% deep %3.0f%% (%4.1f/g) int %4.2f sack %4.2f | fumbles %4.2f | FG %3.0f%% (%4.1f/g) XP %3.0f%% | punt %4.1f | rush %4.2f pass %4.2f | zap %4.1f%% | home lead %+5.1f wins %3.0f%%\n",
        label,r->points/g,r->att/g,100.0*r->comp/(r->att?r->att:1),r->deep_att?100.0*r->deep_comp/r->deep_att:0,r->deep_att/g,r->intc/g,r->sack/g,r->fumbles/g,
        r->fg_att?100.0*r->fg_good/r->fg_att:0,r->fg_att/g,r->xp_att?100.0*r->xp_good/r->xp_att:0,r->punts?r->punt_yards/r->punts:0,
        r->runs?r->rush_yards/r->runs:0,r->comp?r->pass_yards/r->comp:0,r->scrimmage?100.0*r->zapped/r->scrimmage:0,r->lead/g,100.0*r->home_wins/g);
    (void)base;
}
int main(int argc,char **argv)
{
    const unsigned games=argc>1?(unsigned)atoi(argv[1]):300;
    assert(football_roster_init(&roster));roster.count=22;
    for(unsigned i=0;i<22;++i)roster.player[i].attributes=(FootballAttributes){60,60,60,60,60,60,60,60};
    FootballWeatherTuning *t=&football_weather_tuning;
    const FootballWeatherTuning defaults=*t;
    printf("%u games per row, seeds 1..%u, mirrored attributes of 60\n",games,games);
    R clear=play(FB_WEATHER_CLEAR,FB_TERRAIN_NONE,1,games);row("clear",&clear,&clear);
    static const struct { const char *name;unsigned weather,terrain; } cond[]={
        {"rain",FB_WEATHER_RAIN,0},{"harsh sunlight",FB_WEATHER_SUN,0},{"sandstorm",FB_WEATHER_SAND,0},{"snow",FB_WEATHER_SNOW,0},{"strong winds",FB_WEATHER_WINDS,0},
        {"electric terrain",0,FB_TERRAIN_ELECTRIC},{"grassy terrain",0,FB_TERRAIN_GRASSY},{"misty terrain",0,FB_TERRAIN_MISTY},{"psychic terrain",0,FB_TERRAIN_PSYCHIC}};
    if(argc<=3)for(unsigned i=0;i<sizeof cond/sizeof *cond;++i){R r=play(cond[i].weather,cond[i].terrain,1,games);row(cond[i].name,&r,&clear);}
    /* A sweep of one number at a time: argv[2] names it, the rest are the values. */
    if(argc>3 && !strcmp(argv[2],"speed_ability")){
        /* One team has the ability (Swift Swim in rain, Chlorophyll in sun, Sand Rush in sand, Slush Rush in snow, Surge Surfer on electric terrain), the other not. */
        static const struct { const char *name;unsigned weather,terrain,ability; } pairs[]={{"Swift Swim, rain",FB_WEATHER_RAIN,0,33},{"Chlorophyll, sun",FB_WEATHER_SUN,0,34},{"Sand Rush, sand",FB_WEATHER_SAND,0,146},{"Slush Rush, snow",FB_WEATHER_SNOW,0,202},{"Surge Surfer, electric",0,FB_TERRAIN_ELECTRIC,207}};
        for(int k=3;k<argc;++k){
            t->speed_ability=(float)atof(argv[k]);
            for(unsigned i=0;i<sizeof pairs/sizeof *pairs;++i){
                char label[64];snprintf(label,sizeof label,"speed %s %s",argv[k],pairs[i].name);
                R r=play_with(pairs[i].weather,pairs[i].terrain,pairs[i].ability,1,games);row(label,&r,&clear);
            }
        }
        *t=defaults;return 0;
    }
    if(argc>3){
        struct { const char *name;float *field;unsigned weather; } sweep[]={
            {"sun_scatter",&t->sun_scatter,FB_WEATHER_SUN},{"rain_fumble",&t->rain_fumble,FB_WEATHER_RAIN},{"rain_contested_drop",&t->rain_contested_drop,FB_WEATHER_RAIN},
            {"rain_fg_yards",&t->rain_fg_yards,FB_WEATHER_RAIN},{"sand_penalty",&t->sand_penalty,FB_WEATHER_SAND},{"winds_pass_extra",&t->winds_pass_extra,FB_WEATHER_WINDS},
            {"winds_pass_scale",&t->winds_pass_scale,FB_WEATHER_WINDS},{"winds_punt_yards",&t->winds_punt_yards,FB_WEATHER_WINDS},{"winds_kick_points",&t->winds_kick_points,FB_WEATHER_WINDS},
            {"lightning_per_mille",&t->lightning_per_mille,FB_WEATHER_RAIN}};
        for(unsigned i=0;i<sizeof sweep/sizeof *sweep;++i){
            if(strcmp(sweep[i].name,argv[2]))continue;
            for(int k=3;k<argc;++k){
                *sweep[i].field=(float)atof(argv[k]);
                char label[64];snprintf(label,sizeof label,"%s=%s",sweep[i].name,argv[k]);
                R r=play(sweep[i].weather,0,1,games);row(label,&r,&clear);
            }
        }
        *t=defaults;
    }
    return 0;
}

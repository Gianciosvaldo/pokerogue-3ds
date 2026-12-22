#include "football_weather_draft.h"
#include "pr_enums.h"
#include "football_profile_fixture.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
/* The draft's side of weather (lorenzo 2026-12-19): which abilities a species can be drafted with, what each does on the field, and what the forms it evolves into bring. */
static gc_system profile;
static unsigned checks;
#define CHECK(x) do{++checks;assert(x);}while(0)
static void roles(void)
{
    char phrase[48],tag[16];
    static const struct { unsigned ability,role;const char *phrase,*tag; } t[]={
        {ABILITY_ID_DRIZZLE,FB_ROLE_SETS,"Sets Rain","Rain"},{ABILITY_ID_DROUGHT,FB_ROLE_SETS,"Sets Harsh sunlight","Sun"},
        {ABILITY_ID_ORICHALCUM_PULSE,FB_ROLE_SETS,"Sets Harsh sunlight","Sun"},{ABILITY_ID_SAND_STREAM,FB_ROLE_SETS,"Sets Sandstorm","Sand"},
        {ABILITY_ID_SNOW_WARNING,FB_ROLE_SETS,"Sets Snow","Snow"},{ABILITY_ID_DELTA_STREAM,FB_ROLE_SETS,"Sets Strong winds","Wind"},
        {ABILITY_ID_ELECTRIC_SURGE,FB_ROLE_SETS,"Sets Electric Terrain","Electric"},{ABILITY_ID_GRASSY_SURGE,FB_ROLE_SETS,"Sets Grassy Terrain","Grassy"},
        {ABILITY_ID_MISTY_SURGE,FB_ROLE_SETS,"Sets Misty Terrain","Misty"},{ABILITY_ID_PSYCHIC_SURGE,FB_ROLE_SETS,"Sets Psychic Terrain","Psychic"},
        {ABILITY_ID_CLOUD_NINE,FB_ROLE_CLEARS,"Clears the weather","Clear"},{ABILITY_ID_AIR_LOCK,FB_ROLE_CLEARS,"Clears the weather","Clear"},
        {ABILITY_ID_SWIFT_SWIM,FB_ROLE_USES,"Faster in Rain","Rain"},{ABILITY_ID_SAND_RUSH,FB_ROLE_USES,"Faster in a Sandstorm","Sand"},
        {ABILITY_ID_STEAM_ENGINE,FB_ROLE_USES,"Faster in Rain and sun","Rain"},{ABILITY_ID_SAND_VEIL,FB_ROLE_USES,"Elusive in a Sandstorm","Sand"},{ABILITY_ID_SAND_FORCE,FB_ROLE_USES,"Stronger in a Sandstorm","Sand"},
        {ABILITY_ID_SLUSH_RUSH,FB_ROLE_USES,"Faster in Snow","Snow"},{ABILITY_ID_CHLOROPHYLL,FB_ROLE_USES,"Faster in Harsh sunlight","Sun"},
        {ABILITY_ID_SURGE_SURFER,FB_ROLE_USES,"Faster on Electric Terrain","Electric"},{ABILITY_ID_RAIN_DISH,FB_ROLE_USES,"Tougher in Rain","Rain"},
        {ABILITY_ID_ICE_BODY,FB_ROLE_USES,"Tougher in Snow","Snow"},{ABILITY_ID_SOLAR_POWER,FB_ROLE_USES,"Shrugs off the sun","Sun"},{ABILITY_ID_PROTOSYNTHESIS,FB_ROLE_USES,"Best attribute up in Harsh sunlight","Sun"},
        {ABILITY_ID_QUARK_DRIVE,FB_ROLE_USES,"Best attribute up on Electric Terrain","Electric"},{ABILITY_ID_FLASH_FIRE,FB_ROLE_NONE,"",""},
        {ABILITY_ID_LEVITATE,FB_ROLE_USES,"Ignores every terrain","Terrain"},{ABILITY_ID_LIGHTNING_ROD,FB_ROLE_USES,"Charged by lightning","Rain"},
        {ABILITY_ID_STATIC,FB_ROLE_NONE,"",""},{0,FB_ROLE_NONE,"",""}};
    for(unsigned i=0;i<sizeof t/sizeof *t;++i){
        CHECK(football_weather_ability_role(t[i].ability,phrase,sizeof phrase,tag,sizeof tag)==t[i].role);
        CHECK(!strcmp(phrase,t[i].phrase) && !strcmp(tag,t[i].tag));
        CHECK(football_weather_ability_role(t[i].ability,NULL,0,NULL,0)==t[i].role);   /* the text is optional */
    }
    /* A small buffer cuts the text and still ends it. */
    char small[6];CHECK(football_weather_ability_role(ABILITY_ID_DRIZZLE,small,sizeof small,NULL,0)==FB_ROLE_SETS && !strcmp(small,"Sets "));
    /* Every ability the field can use as a summoner or a clearer is told apart from the others, for every id. */
    unsigned sets=0,clears=0;
    for(unsigned id=0;id<1000;++id){
        FootballFieldOption o;const bool field=football_field_ability(id,&o);
        const unsigned role=football_weather_ability_role(id,NULL,0,NULL,0);
        CHECK(field==(role==FB_ROLE_SETS || role==FB_ROLE_CLEARS));
        if(field){CHECK(role==(o.action==FB_FIELD_CLEAR_WEATHER?FB_ROLE_CLEARS:FB_ROLE_SETS));sets+=role==FB_ROLE_SETS;clears+=role==FB_ROLE_CLEARS;}
    }
    CHECK(sets==15 && clears==2);
}
static void drafted(void)
{
    uint8_t slots[3];uint16_t abilities[3];
    /* Everything unlocked: Wingull has its first and second ability and the hidden one. */
    unsigned n=football_draft_abilities(&profile,SPECIES_ID_WINGULL,slots,abilities);
    CHECK(n>=2 && n<=3 && slots[0]==0 && slots[1]==1 && abilities[0]==ABILITY_ID_KEEN_EYE && abilities[0]!=abilities[1]);
    for(unsigned i=0;i<n;++i)CHECK(abilities[i]==football_weather_slot_ability(SPECIES_ID_WINGULL,0,slots[i]));
    /* Only what the profile has unlocked, and an ability once. */
    gc_system narrow=profile;narrow.starters[SPECIES_ID_WINGULL].ability_attr=2;
    n=football_draft_abilities(&narrow,SPECIES_ID_WINGULL,slots,abilities);CHECK(n==1 && slots[0]==1);
    narrow.starters[SPECIES_ID_WINGULL].ability_attr=0;CHECK(football_draft_abilities(&narrow,SPECIES_ID_WINGULL,slots,abilities)==0);
    /* A species the profile has not caught, one that evolves from another, and a bad id cannot be drafted. */
    gc_system locked;gc_system_init_defaults(&locked);
    CHECK(football_draft_abilities(&locked,SPECIES_ID_WINGULL,slots,abilities)==0);
    CHECK(football_draft_abilities(&profile,SPECIES_ID_PELIPPER,slots,abilities)==0);
    CHECK(football_draft_abilities(&profile,0xffff,slots,abilities)==0);
    CHECK(football_draft_abilities(NULL,SPECIES_ID_WINGULL,slots,abilities)==0);
    /* The starter of a slot: the slot asked for, never another one. */
    gc_starter s;
    for(unsigned slot=0;slot<3;++slot){
        narrow=profile;narrow.starters[SPECIES_ID_WINGULL].ability_attr=1u<<slot;
        CHECK(football_roster_starter_slot(&narrow,SPECIES_ID_WINGULL,slot,&s) && s.ability_index==slot && s.species==SPECIES_ID_WINGULL);
        for(unsigned other=0;other<3;++other)if(other!=slot)CHECK(!football_roster_starter_slot(&narrow,SPECIES_ID_WINGULL,other,&s));
        CHECK(football_roster_starter(&narrow,SPECIES_ID_WINGULL,&s) && s.ability_index==slot);   /* the old call finds it */
    }
    narrow=profile;narrow.starters[SPECIES_ID_WINGULL].ability_attr=0xf;   /* a fourth bit set in the profile is not a fourth ability */
    CHECK(!football_roster_starter_slot(&narrow,SPECIES_ID_WINGULL,3,&s) && !football_roster_starter_slot(&profile,SPECIES_ID_WINGULL,256,&s) && !football_roster_starter_slot(&profile,SPECIES_ID_WINGULL,0,NULL));
    CHECK(football_roster_starter(&profile,SPECIES_ID_WINGULL,&s) && s.ability_index==0);        /* first ability first, as before */
}
static void notes(void)
{
    FootballWeatherNote note;
    /* Torkoal brings Drought from its second slot now, and nothing later (it does not evolve). */
    football_weather_draft_note(SPECIES_ID_TORKOAL,1,false,&note);
    CHECK(note.now==FB_ROLE_SETS && note.now_ability==ABILITY_ID_DROUGHT && note.later==0 && note.later_species==0);
    /* Wingull: nothing now in its first slot, and Pelipper's Drizzle only from the second slot on (the slot is kept when it evolves). */
    football_weather_draft_note(SPECIES_ID_WINGULL,0,false,&note);CHECK(note.now==FB_ROLE_NONE && note.later==FB_ROLE_NONE);
    football_weather_draft_note(SPECIES_ID_WINGULL,1,false,&note);
    CHECK(note.now==FB_ROLE_NONE && note.later==FB_ROLE_SETS && note.later_ability==ABILITY_ID_DRIZZLE && note.later_species==SPECIES_ID_PELIPPER);
    /* Larvitar: Tyranitar is two evolutions away. */
    football_weather_draft_note(SPECIES_ID_LARVITAR,0,false,&note);
    CHECK(note.now==FB_ROLE_NONE && note.later==FB_ROLE_SETS && note.later_ability==ABILITY_ID_SAND_STREAM && note.later_species==SPECIES_ID_TYRANITAR);
    /* Snover: Abomasnow's Snow Warning in the first slot. */
    football_weather_draft_note(SPECIES_ID_SNOVER,0,false,&note);CHECK(note.later==FB_ROLE_SETS && note.later_species==SPECIES_ID_ABOMASNOW);
    CHECK(note.later_ability==ABILITY_ID_SNOW_WARNING);
    /* Poliwag's hidden ability is Swift Swim (it does something in rain) and Politoed's, in the same slot, Drizzle: both are told. */
    football_weather_draft_note(SPECIES_ID_POLIWAG,2,false,&note);
    CHECK(note.now==FB_ROLE_USES && note.now_ability==ABILITY_ID_SWIFT_SWIM && note.later==FB_ROLE_SETS && note.later_ability==ABILITY_ID_DRIZZLE && note.later_species==SPECIES_ID_POLITOED);
    /* Nothing at all: Rattata. NULL is safe. */
    football_weather_draft_note(SPECIES_ID_RATTATA,0,false,&note);CHECK(note.now==0 && note.later==0 && note.now_ability!=0);
    football_weather_draft_note(SPECIES_ID_RATTATA,0,false,NULL);
}
static void summary(void)
{
    FootballWeatherNote note;
    /* The summary reads every ability the profile allows: the second slot of Wingull is enough. */
    football_weather_draft_summary(&profile,SPECIES_ID_WINGULL,&note);
    CHECK(note.later==FB_ROLE_SETS && note.later_species==SPECIES_ID_PELIPPER && note.now==FB_ROLE_USES && note.now_ability==ABILITY_ID_RAIN_DISH);   /* its hidden ability */
    gc_system narrow=profile;narrow.starters[SPECIES_ID_WINGULL].ability_attr=1;
    football_weather_draft_summary(&narrow,SPECIES_ID_WINGULL,&note);CHECK(note.later==FB_ROLE_NONE && note.now==FB_ROLE_NONE);
    football_weather_draft_summary(&profile,SPECIES_ID_TORKOAL,&note);CHECK(note.now==FB_ROLE_SETS && note.now_ability==ABILITY_ID_DROUGHT);
    football_weather_draft_summary(&profile,SPECIES_ID_RATTATA,&note);CHECK(note.now==0 && note.later==0);
    gc_system locked;gc_system_init_defaults(&locked);
    football_weather_draft_summary(&locked,SPECIES_ID_TORKOAL,&note);CHECK(note.now==0 && note.later==0);
    football_weather_draft_summary(&profile,SPECIES_ID_TORKOAL,NULL);
    /* Across everything a profile can draft: the walk ends, and a species that sets a weather itself is told so. */
    unsigned drafted=0,sets_now=0,sets_later=0;
    for(int i=0;i<gc_starter_cost_count;++i){
        const unsigned id=gc_starter_costs[i].id;if(id>GC_MAX_SPECIES_ID)continue;
        uint8_t slots[3];uint16_t abilities[3];
        const unsigned n=football_draft_abilities(&profile,id,slots,abilities);
        if(!n)continue;
        ++drafted;football_weather_draft_summary(&profile,id,&note);
        sets_now+=note.now==FB_ROLE_SETS;sets_later+=note.later==FB_ROLE_SETS;
        CHECK(note.now<=FB_ROLE_SETS && note.later<=FB_ROLE_SETS);
        for(unsigned a=0;a<n;++a)for(unsigned b=a+1;b<n;++b)CHECK(abilities[a]!=abilities[b] && slots[a]<slots[b]);   /* an ability once, its first slot, in order */
        if(note.later)CHECK(note.later_species!=0 && note.later_species!=id);
    }
    CHECK(drafted>400 && sets_now>=10 && sets_later>=10);
    printf("draft: %u species, %u set a condition now, %u later\n",drafted,sets_now,sets_later);
}
/* The pick reaches the match: a Wingull drafted with its second ability is a Pelipper with Drizzle once it has evolved, the first one is not (the slot is kept). */
static void reaches_the_match(void)
{
    static FootballRoster roster;static gc_run scratch;static FootballLive match;
    for(unsigned slot=0;slot<2;++slot){
        gc_starter s;const char *why=NULL;
        CHECK(football_roster_init(&roster) && football_roster_starter_slot(&profile,SPECIES_ID_WINGULL,slot,&s));
        gc_football_new(&scratch,NULL,"draft",1);
        CHECK(football_roster_add(&roster,&scratch,&s,&profile,&why) && roster.count==1 && roster.mon[0].ability_index==slot);
        roster.count=22;for(unsigned i=0;i<22;++i)roster.player[i].attributes=(FootballAttributes){60,60,60,60,60,60,60,60};
        roster.mon[0].b.species=SPECIES_ID_PELIPPER;   /* it evolved */
        CHECK(football_live_begin(&match,&roster,7,1));
        CHECK(match.ability[FB_HOME][0]==(slot?ABILITY_ID_DRIZZLE:ABILITY_ID_KEEN_EYE));
        FootballFieldOption options[22];const unsigned n=football_weather_options(&match,FB_HOME,options);
        unsigned sets=0;for(unsigned i=0;i<n;++i)sets+=options[i].member==0;
        CHECK(sets==(slot?1u:0u));   /* only the second slot can summon */
    }
}

/* The passive (lorenzo 2026-12-20: Regieleki's Electric Surge is its passive and it could not use it): on when the profile has it unlocked (lorenzo 2026-12-21: enabled or not; Classic also asks for the enabled bit, football has no toggle for it)
 * has it; the drafted Pokemon carries it; a member offers its ability when that sets or clears something, else its passive; a mega keeps it; the opponent has none. */
static void passives(void)
{
    gc_starter s;FootballWeatherNote note;
    /* The profile's bits: 1 unlocked, 2 enabled; unlocked is what counts. */
    for(unsigned bits=0;bits<4;++bits){
        gc_system p=profile;p.starters[SPECIES_ID_REGIELEKI].passive_attr=bits;
        CHECK(football_roster_passive_on(&p,SPECIES_ID_REGIELEKI)==((bits&1u)!=0));
        for(unsigned slot=0;slot<3;++slot)if(football_roster_starter_slot(&p,SPECIES_ID_REGIELEKI,slot,&s))CHECK(s.passive==((bits&1u)!=0) && s.species==SPECIES_ID_REGIELEKI);
        CHECK(football_roster_starter(&p,SPECIES_ID_REGIELEKI,&s) && s.passive==((bits&1u)!=0));
    }
    CHECK(!football_roster_passive_on(NULL,SPECIES_ID_REGIELEKI) && !football_roster_passive_on(&profile,0xffff) && !football_roster_passive_on(&profile,SPECIES_ID_RATTATA));
    CHECK(football_weather_form_passive(SPECIES_ID_REGIELEKI,0)==ABILITY_ID_ELECTRIC_SURGE && football_weather_form_passive(0xffff,0)==0);
    /* The draft's notes: Regieleki's own ability (Transistor) does nothing, its passive sets a terrain. */
    football_weather_draft_note(SPECIES_ID_REGIELEKI,0,false,&note);CHECK(note.now==FB_ROLE_NONE && !note.now_passive && note.now_ability==ABILITY_ID_TRANSISTOR);
    football_weather_draft_note(SPECIES_ID_REGIELEKI,0,true,&note);
    CHECK(note.now==FB_ROLE_SETS && note.now_passive==1 && note.now_ability==ABILITY_ID_ELECTRIC_SURGE && note.later==0 && !note.later_passive);
    gc_system p=profile;
    football_weather_draft_summary(&p,SPECIES_ID_REGIELEKI,&note);CHECK(note.now==FB_ROLE_NONE);                   /* not unlocked: nothing */
    p.starters[SPECIES_ID_REGIELEKI].passive_attr=2;football_weather_draft_summary(&p,SPECIES_ID_REGIELEKI,&note);CHECK(note.now==FB_ROLE_NONE);   /* enabled bit alone (never unlocked): nothing */
    p.starters[SPECIES_ID_REGIELEKI].passive_attr=1;football_weather_draft_summary(&p,SPECIES_ID_REGIELEKI,&note);CHECK(note.now==FB_ROLE_SETS && note.now_passive);   /* unlocked, not enabled: counts */
    p.starters[SPECIES_ID_REGIELEKI].passive_attr=3;football_weather_draft_summary(&p,SPECIES_ID_REGIELEKI,&note);
    CHECK(note.now==FB_ROLE_SETS && note.now_passive && note.now_ability==ABILITY_ID_ELECTRIC_SURGE);
    /* An ability that sets something beats the passive (Wingull's second slot is Pelipper's Drizzle; Pelipper's passive is Swift Swim). */
    football_weather_draft_note(SPECIES_ID_WINGULL,1,true,&note);
    CHECK(note.later==FB_ROLE_SETS && note.later_ability==ABILITY_ID_DRIZZLE && !note.later_passive && note.later_species==SPECIES_ID_PELIPPER);
    /* ... and the first slot, Keen Eye, does nothing, so the passive shows: what Pelipper does in rain. */
    football_weather_draft_note(SPECIES_ID_WINGULL,0,true,&note);
    CHECK(note.now==FB_ROLE_NONE && note.later==FB_ROLE_USES && note.later_passive==1 && note.later_ability==ABILITY_ID_SWIFT_SWIM && note.later_species==SPECIES_ID_PELIPPER);
    football_weather_draft_note(SPECIES_ID_WINGULL,0,false,&note);CHECK(note.later==FB_ROLE_NONE && !note.later_passive);
    /* A passive that does nothing for the weather is not shown (Rattata's, Wingull's Water Absorb), and nothing is flagged as one. */
    football_weather_draft_note(SPECIES_ID_RATTATA,0,true,&note);
    CHECK(note.now==0 && note.later==0 && !note.now_passive && !note.later_passive && note.now_ability==football_weather_slot_ability(SPECIES_ID_RATTATA,0,0));
    /* The summary says it too: Wingull's first ability alone does nothing, what Pelipper's passive does in rain is what shows (and only with the passive on). */
    {
        gc_system only=profile;only.starters[SPECIES_ID_WINGULL].ability_attr=1;only.starters[SPECIES_ID_WINGULL].passive_attr=3;
        football_weather_draft_summary(&only,SPECIES_ID_WINGULL,&note);
        CHECK(note.now==FB_ROLE_NONE && !note.now_passive && note.later==FB_ROLE_USES && note.later_passive==1 && note.later_ability==ABILITY_ID_SWIFT_SWIM && note.later_species==SPECIES_ID_PELIPPER);
        only.starters[SPECIES_ID_WINGULL].passive_attr=1;football_weather_draft_summary(&only,SPECIES_ID_WINGULL,&note);CHECK(note.later==FB_ROLE_USES && note.later_passive==1);   /* unlocked alone is enough */
        only.starters[SPECIES_ID_WINGULL].passive_attr=0;football_weather_draft_summary(&only,SPECIES_ID_WINGULL,&note);CHECK(note.later==FB_ROLE_NONE && !note.later_passive);
    }
    /* The match: the roster mon's passive_flag decides, the opponent has none. */
    static FootballRoster roster;static gc_run scratch;static FootballLive match;
    for(unsigned on=0;on<2;++on){
        gc_system q=profile;q.starters[SPECIES_ID_REGIELEKI].passive_attr=on?1:0;
        const char *why=NULL;
        CHECK(football_roster_init(&roster) && football_roster_starter_slot(&q,SPECIES_ID_REGIELEKI,0,&s));
        gc_football_new(&scratch,NULL,"draft",1);
        CHECK(football_roster_add(&roster,&scratch,&s,&q,&why) && roster.count==1 && roster.mon[0].b.passive_flag==(on==1));
        roster.count=22;for(unsigned i=0;i<22;++i)roster.player[i].attributes=(FootballAttributes){60,60,60,60,60,60,60,60};
        CHECK(football_live_begin(&match,&roster,7,1));
        CHECK(match.ability[FB_HOME][0]==ABILITY_ID_TRANSISTOR && match.passive[FB_HOME][0]==(on?ABILITY_ID_ELECTRIC_SURGE:0));
        for(unsigned i=0;i<22;++i)CHECK(match.passive[FB_AWAY][i]==0 && (i==0 || match.passive[FB_HOME][i]==0));
        FootballFieldOption options[22],one;
        const unsigned n=football_weather_options(&match,FB_HOME,options);unsigned found=0;
        for(unsigned i=0;i<n;++i)if(options[i].member==0){
            ++found;CHECK(options[i].passive==1 && options[i].ability==ABILITY_ID_ELECTRIC_SURGE && options[i].action==FB_FIELD_SET_TERRAIN && options[i].value==FB_TERRAIN_ELECTRIC);
        }
        CHECK(found==(on?1u:0u) && football_weather_summoner(&match,FB_HOME,0,&one)==(on==1));
        CHECK(!football_weather_summoner(&match,FB_AWAY,0,NULL) || match.ability[FB_AWAY][0]);   /* the opponent's own ability only */
        if(on){ /* armed, committed, and the terrain is up for the half (the opponent has none to answer it) */
            CHECK(football_weather_choose(&match,FB_HOME,0));
            for(unsigned i=0;i<22;++i)match.ability[FB_AWAY][i]=0;
            football_weather_commit(&match);
            CHECK(match.field.terrain==FB_TERRAIN_ELECTRIC && match.field.notes==1 && match.field.note[0].member==0 && (match.field.used[FB_HOME]&1u));
            CHECK(football_weather_options(&match,FB_HOME,options)==0 || options[0].member!=0);   /* once a game */
        }
    }
    /* What a member offers: the ability when it sets or clears something (whatever the passive), else the passive. */
    FootballFieldOption one;
    match.ability[FB_HOME][3]=ABILITY_ID_CLOUD_NINE;match.passive[FB_HOME][3]=ABILITY_ID_DRIZZLE;
    CHECK(football_weather_summoner(&match,FB_HOME,3,&one) && one.action==FB_FIELD_CLEAR_WEATHER && !one.passive && one.ability==ABILITY_ID_CLOUD_NINE);
    match.ability[FB_HOME][3]=ABILITY_ID_DROUGHT;match.passive[FB_HOME][3]=ABILITY_ID_SAND_STREAM;
    CHECK(football_weather_summoner(&match,FB_HOME,3,&one) && one.value==FB_WEATHER_SUN && !one.passive && one.ability==ABILITY_ID_DROUGHT);
    match.ability[FB_HOME][3]=ABILITY_ID_SWIFT_SWIM;match.passive[FB_HOME][3]=ABILITY_ID_SAND_STREAM;
    CHECK(football_weather_summoner(&match,FB_HOME,3,&one) && one.value==FB_WEATHER_SAND && one.passive==1 && one.ability==ABILITY_ID_SAND_STREAM);
    match.ability[FB_HOME][3]=ABILITY_ID_SWIFT_SWIM;match.passive[FB_HOME][3]=ABILITY_ID_SWIFT_SWIM;
    CHECK(!football_weather_summoner(&match,FB_HOME,3,&one) && !football_weather_summoner(&match,FB_HOME,22,&one) && !football_weather_summoner(&match,2,3,&one) && !football_weather_summoner(NULL,FB_HOME,3,&one));
    match.ability[FB_HOME][3]=0;match.passive[FB_HOME][3]=0;
    /* Mega: the member's passive stays when the form changes (only the form's ability and types are set). */
    match.passive[FB_HOME][0]=ABILITY_ID_ELECTRIC_SURGE;football_weather_set_form(&match,FB_HOME,0,POKEMON_TYPE_FIRE,-1,ABILITY_ID_LEVITATE);
    CHECK(match.passive[FB_HOME][0]==ABILITY_ID_ELECTRIC_SURGE && match.ability[FB_HOME][0]==ABILITY_ID_LEVITATE);
}
/* The attribute changes the draft lists for a species (lorenzo 2026-12-21): the same numbers as the match's own weather_attributes, only for the conditions that change something. */
static const FootballDraftEffect *effect_of(const FootballDraftEffect *list,unsigned n,unsigned kind,unsigned value)
{
    for(unsigned i=0;i<n;++i)if(list[i].kind==kind && list[i].value==value)return &list[i];
    return NULL;
}
static void effects(void)
{
    const FootballAttributes base={60,60,60,60,60,60,60,60};FootballDraftEffect e[FB_DRAFT_EFFECT_MAX];
    CHECK(football_weather_draft_effects(NULL,0,-1,0,0,e)==0 && football_weather_draft_effects(&base,0,-1,0,0,NULL)==0);
    CHECK(!strcmp(football_weather_draft_effect_name(NULL),"") && FB_DRAFT_EFFECT_MAX==9);
    /* A plain Normal type: the sand takes tackling, throw accuracy and catching, the snow a little speed, the Electric Terrain speed and agility, the Grassy Terrain more speed; no sun or rain. */
    unsigned n=football_weather_draft_effects(&base,POKEMON_TYPE_NORMAL,-1,0,0,e);
    CHECK(n==4 && !effect_of(e,n,1,FB_WEATHER_SUN) && !effect_of(e,n,1,FB_WEATHER_RAIN));
    const FootballDraftEffect *sand=effect_of(e,n,1,FB_WEATHER_SAND);
    CHECK(sand && sand->delta[3]<0 && sand->delta[6]<0 && sand->delta[7]<0 && !sand->delta[0] && !sand->delta[2] && !strcmp(football_weather_draft_effect_name(sand),"Sandstorm"));
    CHECK(effect_of(e,n,1,FB_WEATHER_SNOW)->delta[0]<0 && effect_of(e,n,2,FB_TERRAIN_ELECTRIC)->delta[0]>0 && effect_of(e,n,2,FB_TERRAIN_GRASSY)->delta[0]<0);
    CHECK(!strcmp(football_weather_draft_effect_name(effect_of(e,n,2,FB_TERRAIN_GRASSY)),"Grassy Terrain"));
    /* Rock and Ground gain in the sand, in every physical attribute; Water loses in the sun and Fire in the rain (5 points in each); Ice gains tackling and stamina in the snow. */
    n=football_weather_draft_effects(&base,POKEMON_TYPE_ROCK,POKEMON_TYPE_GROUND,0,0,e);sand=effect_of(e,n,1,FB_WEATHER_SAND);
    CHECK(sand && sand->delta[0]>0 && sand->delta[2]>0 && sand->delta[3]>0 && sand->delta[4]>0 && !sand->delta[6] && !sand->delta[7]);
    n=football_weather_draft_effects(&base,POKEMON_TYPE_WATER,-1,0,0,e);
    CHECK(effect_of(e,n,1,FB_WEATHER_SUN) && effect_of(e,n,1,FB_WEATHER_SUN)->delta[0]==-5 && effect_of(e,n,1,FB_WEATHER_SUN)->delta[7]==-5 && !effect_of(e,n,1,FB_WEATHER_RAIN));
    n=football_weather_draft_effects(&base,POKEMON_TYPE_FIRE,-1,0,0,e);
    CHECK(effect_of(e,n,1,FB_WEATHER_RAIN) && effect_of(e,n,1,FB_WEATHER_RAIN)->delta[4]==-5 && !effect_of(e,n,1,FB_WEATHER_SUN));
    n=football_weather_draft_effects(&base,POKEMON_TYPE_ICE,-1,0,0,e);
    CHECK(effect_of(e,n,1,FB_WEATHER_SNOW)->delta[3]>0 && effect_of(e,n,1,FB_WEATHER_SNOW)->delta[4]>0 && !effect_of(e,n,1,FB_WEATHER_SNOW)->delta[0]);
    /* Flying is unaffected by the terrains and gains speed in the winds; Fairy gains 5 in every attribute in the Misty Terrain, a Dragon loses; Psychic gains accuracy in its own. */
    n=football_weather_draft_effects(&base,POKEMON_TYPE_FLYING,-1,0,0,e);
    CHECK(!effect_of(e,n,2,FB_TERRAIN_ELECTRIC) && !effect_of(e,n,2,FB_TERRAIN_GRASSY) && effect_of(e,n,1,FB_WEATHER_WINDS)->delta[0]>0);
    n=football_weather_draft_effects(&base,POKEMON_TYPE_FAIRY,-1,0,0,e);
    CHECK(effect_of(e,n,2,FB_TERRAIN_MISTY) && effect_of(e,n,2,FB_TERRAIN_MISTY)->delta[0]==5 && effect_of(e,n,2,FB_TERRAIN_MISTY)->delta[7]==5);
    n=football_weather_draft_effects(&base,POKEMON_TYPE_DRAGON,-1,0,0,e);CHECK(effect_of(e,n,2,FB_TERRAIN_MISTY)->delta[0]<0 && effect_of(e,n,2,FB_TERRAIN_MISTY)->delta[5]<0);
    n=football_weather_draft_effects(&base,POKEMON_TYPE_PSYCHIC,-1,0,0,e);CHECK(effect_of(e,n,2,FB_TERRAIN_PSYCHIC)->delta[6]>0 && effect_of(e,n,2,FB_TERRAIN_PSYCHIC)->delta[7]>0);
    /* An ability and a passive count: Swift Swim is speed in the rain, Protosynthesis its best attribute (the first of a tie) in the sun, Levitate keeps the terrains off. */
    n=football_weather_draft_effects(&base,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_SWIFT_SWIM,0,e);CHECK(effect_of(e,n,1,FB_WEATHER_RAIN) && effect_of(e,n,1,FB_WEATHER_RAIN)->delta[0]>0);
    n=football_weather_draft_effects(&base,POKEMON_TYPE_NORMAL,-1,0,ABILITY_ID_SWIFT_SWIM,e);CHECK(effect_of(e,n,1,FB_WEATHER_RAIN) && effect_of(e,n,1,FB_WEATHER_RAIN)->delta[0]>0); /* its passive */
    n=football_weather_draft_effects(&base,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_PROTOSYNTHESIS,0,e);CHECK(effect_of(e,n,1,FB_WEATHER_SUN) && effect_of(e,n,1,FB_WEATHER_SUN)->delta[0]>0);
    n=football_weather_draft_effects(&base,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_LEVITATE,0,e);CHECK(!effect_of(e,n,2,FB_TERRAIN_ELECTRIC) && !effect_of(e,n,2,FB_TERRAIN_GRASSY));
    /* Steam Engine (Rolycoly, Carkol, Coalossal) is speed in the rain and in the sun; Sand Veil agility and Sand Force strength in the sand; each on top of the type's own. */
    {
        const FootballAttributes mixed={60,50,55,45,50,40,35,45};FootballDraftDelta d[8];
        n=football_weather_draft_effects(&mixed,POKEMON_TYPE_ROCK,-1,ABILITY_ID_STEAM_ENGINE,0,e);
        CHECK(effect_of(e,n,1,FB_WEATHER_RAIN) && effect_of(e,n,1,FB_WEATHER_RAIN)->delta[0]==12 && effect_of(e,n,1,FB_WEATHER_SUN) && effect_of(e,n,1,FB_WEATHER_SUN)->delta[0]==12);
        CHECK(football_weather_draft_deltas(effect_of(e,n,1,FB_WEATHER_SUN),d)==1 && !strcmp(d[0].text,"SPD +12"));
        n=football_weather_draft_effects(&mixed,POKEMON_TYPE_ROCK,POKEMON_TYPE_FIRE,ABILITY_ID_STEAM_ENGINE,0,e);
        CHECK(football_weather_draft_deltas(effect_of(e,n,1,FB_WEATHER_RAIN),d)==2 && !strcmp(d[0].text,"SPD +7") && !strcmp(d[1].text,"Others -5")); /* 12 - 5, and the Fire type's -5 */
        CHECK(football_weather_draft_deltas(effect_of(e,n,1,FB_WEATHER_SUN),d)==1 && !strcmp(d[0].text,"SPD +12"));
        n=football_weather_draft_effects(&mixed,POKEMON_TYPE_GROUND,POKEMON_TYPE_STEEL,ABILITY_ID_SAND_RUSH,0,e); /* Excadrill: 60 * 1.15 * 1.2 = 83 */
        CHECK(football_weather_draft_deltas(effect_of(e,n,1,FB_WEATHER_SAND),d)==2 && !strcmp(d[0].text,"SPD +23") && !strcmp(d[1].text,"Other physical +7 to +8"));
        n=football_weather_draft_effects(&mixed,POKEMON_TYPE_GROUND,-1,ABILITY_ID_SAND_VEIL,0,e);   /* Sandslash: agility 50 * 1.15 * 1.2 = 69 */
        CHECK(football_weather_draft_deltas(effect_of(e,n,1,FB_WEATHER_SAND),d)==2 && !strcmp(d[0].text,"AGI +19") && !strcmp(d[1].text,"Other physical +7 to +9"));
        n=football_weather_draft_effects(&mixed,POKEMON_TYPE_GROUND,-1,ABILITY_ID_SAND_FORCE,0,e);  /* Hippowdon: strength 55 * 1.15 * 1.2 = 76 */
        CHECK(football_weather_draft_deltas(effect_of(e,n,1,FB_WEATHER_SAND),d)==2 && !strcmp(d[0].text,"STR +21") && !strcmp(d[1].text,"Other physical +7 to +9"));
        n=football_weather_draft_effects(&mixed,POKEMON_TYPE_NORMAL,-1,ABILITY_ID_SAND_VEIL,0,e);   /* a Normal type: +10 agility beside the sand's -9 -7 -9 */
        CHECK(football_weather_draft_deltas(effect_of(e,n,1,FB_WEATHER_SAND),d)==4 && !strcmp(d[0].text,"AGI +10") && !strcmp(d[1].text,"TAK -9"));
        n=football_weather_draft_effects(&mixed,POKEMON_TYPE_NORMAL,-1,0,ABILITY_ID_SAND_FORCE,e);  /* a passive does the same */
        CHECK(effect_of(e,n,1,FB_WEATHER_SAND)->delta[2]==11);
    }
    /* Every entry is a condition that changes something, at most once each, and the list is the match's own numbers: each delta is what football_weather_preview gives. */
    for(unsigned t=0;t<18;++t){
        FootballAttributes mixed={80,45,70,30,55,90,20,65};
        n=football_weather_draft_effects(&mixed,(int)t,t==POKEMON_TYPE_NORMAL?-1:POKEMON_TYPE_NORMAL,0,0,e);CHECK(n<=FB_DRAFT_EFFECT_MAX);
        for(unsigned i=0;i<n;++i){
            bool nonzero=false;for(unsigned k=0;k<8;++k)nonzero|=e[i].delta[k]!=0;CHECK(nonzero && (e[i].kind==1 || e[i].kind==2));
            for(unsigned j=i+1;j<n;++j)CHECK(e[i].kind!=e[j].kind || e[i].value!=e[j].value);
            FootballAttributes got;football_weather_preview(&mixed,(int)t,t==POKEMON_TYPE_NORMAL?-1:POKEMON_TYPE_NORMAL,0,0,e[i].kind==1?e[i].value:0,e[i].kind==2?e[i].value:0,&got);
            CHECK(got.spd-mixed.spd==e[i].delta[0] && got.agi-mixed.agi==e[i].delta[1] && got.str-mixed.str==e[i].delta[2] && got.tak-mixed.tak==e[i].delta[3]);
            CHECK(got.sta-mixed.sta==e[i].delta[4] && got.thp-mixed.thp==e[i].delta[5] && got.tha-mixed.tha==e[i].delta[6] && got.cth-mixed.cth==e[i].delta[7]);
        }
    }
}
/* The pieces an effect is told in: one attribute alone, the groups, the ranges. */
static void deltas(void)
{
    FootballDraftDelta d[8];FootballDraftEffect e={1,FB_WEATHER_SAND,{0}};
    CHECK(football_weather_draft_deltas(NULL,d)==0 && football_weather_draft_deltas(&e,NULL)==0 && football_weather_draft_deltas(&e,d)==0);
    e.delta[3]=-12;e.delta[6]=-12;e.delta[7]=-12;
    CHECK(football_weather_draft_deltas(&e,d)==3 && !strcmp(d[0].text,"TAK -12") && !strcmp(d[1].text,"THA -12") && !strcmp(d[2].text,"CTH -12") && d[0].sign==-1 && d[2].sign==-1);
    memset(&e,0,sizeof e);
    for(unsigned i=0;i<8;++i){e.delta[i]=-5;}
    CHECK(football_weather_draft_deltas(&e,d)==1 && !strcmp(d[0].text,"All -5") && d[0].sign==-1);
    for(unsigned i=0;i<8;++i){e.delta[i]=(int8_t)(5+i);}
    CHECK(football_weather_draft_deltas(&e,d)==1 && !strcmp(d[0].text,"All +5 to +12") && d[0].sign==1);
    for(unsigned i=0;i<8;++i){e.delta[i]=(int8_t)-(int)(6+(i%3)*3);}
    CHECK(football_weather_draft_deltas(&e,d)==1 && !strcmp(d[0].text,"All -6 to -12") && d[0].sign==-1); /* the smaller change first */
    memset(&e,0,sizeof e);
    for(unsigned i=0;i<5;++i){e.delta[i]=(int8_t)(4+i);}
    CHECK(football_weather_draft_deltas(&e,d)==1 && !strcmp(d[0].text,"Physical +4 to +8") && d[0].sign==1);
    for(unsigned i=0;i<5;++i){e.delta[i]=9;}
    e.delta[6]=-3;
    CHECK(football_weather_draft_deltas(&e,d)==2 && !strcmp(d[0].text,"Physical +9") && !strcmp(d[1].text,"THA -3") && d[1].sign==-1);
    e.delta[2]=-1; /* not all the same way: the five are told one by one */
    CHECK(football_weather_draft_deltas(&e,d)==6 && !strcmp(d[0].text,"SPD +9") && !strcmp(d[2].text,"STR -1") && d[2].sign==-1 && !strcmp(d[5].text,"THA -3"));
    memset(&e,0,sizeof e);e.delta[0]=12;e.delta[1]=0;
    CHECK(football_weather_draft_deltas(&e,d)==1 && !strcmp(d[0].text,"SPD +12") && d[0].sign==1);
    e.delta[1]=3;e.delta[2]=3;e.delta[3]=3;e.delta[4]=3; /* five the same way */
    CHECK(football_weather_draft_deltas(&e,d)==2 && !strcmp(d[0].text,"SPD +12") && !strcmp(d[1].text,"Other physical +3") && d[0].sign==1 && d[1].sign==1); /* speed stands out by 9 */
    e.delta[5]=-2;e.delta[6]=-2;e.delta[7]=-2; /* eight, but not one way: speed alone, the other four, and the three */
    CHECK(football_weather_draft_deltas(&e,d)==5 && !strcmp(d[0].text,"SPD +12") && !strcmp(d[1].text,"Other physical +3") && !strcmp(d[2].text,"THP -2") && !strcmp(d[4].text,"CTH -2"));
    memset(&e,0,sizeof e);for(unsigned i=0;i<7;++i){e.delta[i]=-5;} /* seven the same way and the eighth nothing: not "All" */
    CHECK(football_weather_draft_deltas(&e,d)==3 && !strcmp(d[0].text,"Physical -5") && !strcmp(d[1].text,"THP -5") && !strcmp(d[2].text,"THA -5"));
    memset(&e,0,sizeof e);for(unsigned i=0;i<4;++i){e.delta[i]=2;} /* four of the five, the fifth nothing: one by one, no group */
    CHECK(football_weather_draft_deltas(&e,d)==4 && !strcmp(d[0].text,"SPD +2") && !strcmp(d[3].text,"TAK +2"));
    /* One of the five that stands out by three points or more is told alone and first, whichever it is and whichever way; two points is not enough. */
    memset(&e,0,sizeof e);e.delta[0]=8;for(unsigned i=1;i<5;++i){e.delta[i]=5;}
    CHECK(football_weather_draft_deltas(&e,d)==2 && !strcmp(d[0].text,"SPD +8") && !strcmp(d[1].text,"Other physical +5"));
    e.delta[0]=7;CHECK(football_weather_draft_deltas(&e,d)==1 && !strcmp(d[0].text,"Physical +5 to +7"));
    memset(&e,0,sizeof e);e.delta[0]=5;e.delta[1]=6;e.delta[2]=14;e.delta[3]=5;e.delta[4]=6;
    CHECK(football_weather_draft_deltas(&e,d)==2 && !strcmp(d[0].text,"STR +14") && !strcmp(d[1].text,"Other physical +5 to +6") && d[1].sign==1);
    memset(&e,0,sizeof e);e.delta[0]=-14;for(unsigned i=1;i<5;++i){e.delta[i]=-5;}
    CHECK(football_weather_draft_deltas(&e,d)==2 && !strcmp(d[0].text,"SPD -14") && d[0].sign==-1 && !strcmp(d[1].text,"Other physical -5") && d[1].sign==-1);
    memset(&e,0,sizeof e);for(unsigned i=0;i<5;++i){e.delta[i]=-5;}e.delta[3]=-14; /* a loss stands out by its size, wherever it is */
    CHECK(football_weather_draft_deltas(&e,d)==2 && !strcmp(d[0].text,"TAK -14") && !strcmp(d[1].text,"Other physical -5"));
    memset(&e,0,sizeof e);e.delta[0]=-14;for(unsigned i=1;i<5;++i){e.delta[i]=-5;}
    e.delta[5]=-2; /* the three of the other kind still follow */
    CHECK(football_weather_draft_deltas(&e,d)==3 && !strcmp(d[2].text,"THP -2"));
    /* All eight changed and five or more the same: the odd ones alone, the rest as "Others". Seven the same way and one nothing is not that. */
    memset(&e,0,sizeof e);e.delta[0]=7;for(unsigned i=1;i<8;++i){e.delta[i]=-5;}
    CHECK(football_weather_draft_deltas(&e,d)==2 && !strcmp(d[0].text,"SPD +7") && d[0].sign==1 && !strcmp(d[1].text,"Others -5") && d[1].sign==-1);
    for(unsigned i=0;i<8;++i){e.delta[i]=-5;}e.delta[2]=4;
    CHECK(football_weather_draft_deltas(&e,d)==2 && !strcmp(d[0].text,"STR +4") && !strcmp(d[1].text,"Others -5"));
    for(unsigned i=0;i<8;++i){e.delta[i]=-5;}e.delta[5]=2;e.delta[6]=3;e.delta[7]=4;
    CHECK(football_weather_draft_deltas(&e,d)==4 && !strcmp(d[0].text,"THP +2") && !strcmp(d[2].text,"CTH +4") && !strcmp(d[3].text,"Others -5"));
    for(unsigned i=0;i<4;++i){e.delta[i]=-5;}for(unsigned i=4;i<8;++i){e.delta[i]=3;} /* four and four: no "Others", one by one */
    CHECK(football_weather_draft_deltas(&e,d)==8 && !strcmp(d[0].text,"SPD -5") && !strcmp(d[7].text,"CTH +3"));
    for(unsigned i=0;i<8;++i){e.delta[i]=-5;}e.delta[7]=0;e.delta[0]=7; /* a seventh that did not change: not "Others" */
    CHECK(football_weather_draft_deltas(&e,d)==7 && !strcmp(d[0].text,"SPD +7") && !strcmp(d[6].text,"THA -5"));
}
int main(void)
{
    football_test_unlock_all(&profile);
    roles();drafted();notes();summary();reaches_the_match();passives();effects();deltas();
    printf("weather-draft-test: %u checks passed\n",checks);
    return 0;
}

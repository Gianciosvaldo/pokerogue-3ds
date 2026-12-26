#include "football_career.h"
#include "football_weather.h"
#include "gc/data.h"
#include "pr_enums.h"
#include "football_profile_fixture.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
/* The field in a checkpoint (save version 5): what is in force and who has used their ability come back, abilities are worked out again from the roster and the
 * round's seed, a bad field is refused, and a version 4 save (no field) still loads with an empty one. */
static FootballCareer career,loaded;
static gc_run scratch,other;
static gc_system profile;
static unsigned char bytes[FB_CAREER_SAVE_MAX];
static uint32_t crc(const unsigned char *p,size_t n){uint32_t v=~0u;while(n--){v^=*p++;for(unsigned i=0;i<8;++i)v=(v>>1)^(0xedb88320u & (0u-(v&1)));}return ~v;}
static void put32(unsigned offset,uint32_t value){for(unsigned i=0;i<4;++i)bytes[offset+i]=(unsigned char)(value>>(8*i));}
static uint32_t get32(unsigned offset){return bytes[offset]|bytes[offset+1]<<8|bytes[offset+2]<<16|(uint32_t)bytes[offset+3]<<24;}
static void refresh(size_t n){put32(16,crc(bytes+20,n-20));}
/* The eight words of the field in the stream, found by their values (they are unique enough in a save). */
static long field_offset(size_t n,const uint32_t w[8])
{
    for(size_t at=20;at+32<=n;at+=4){bool same=true;for(unsigned i=0;i<8 && same;++i)same=get32((unsigned)at+i*4)==w[i];if(same)return (long)at;}
    return -1;
}
int main(void)
{
    football_test_unlock_all(&profile);
    assert(football_career_new(&career,&scratch,&profile,7));
    for(int i=0;i<gc_starter_cost_count && career.roster.count<22;++i){if(gc_starter_costs[i].cost>1)continue;gc_starter s={.species=gc_starter_costs[i].id,.tera_type=-1};football_roster_add(&career.roster,&scratch,&s,&profile,NULL);}
    assert(career.roster.count==22);football_roster_autofill(&career.roster);career.phase=FB_CAREER_READY;
    assert(football_career_start(&career));
    /* The abilities are the roster's own (home) and one of the form's (away). */
    for(unsigned i=0;i<22;++i){
        const pr_form *f=NULL;for(unsigned j=0;j<PR_FORM_COUNT;++j)if(pr_forms[j].species==career.roster.mon[i].b.species && pr_forms[j].form_index==career.roster.mon[i].b.form)f=&pr_forms[j];
        assert(f && (career.live.ability[FB_HOME][i]==f->ability1 || career.live.ability[FB_HOME][i]==f->ability2 || career.live.ability[FB_HOME][i]==f->ability_hidden));
    }
    FootballField *f=&career.live.field;
    /* A save in the second half with rain from the away team and its Pokemon used. */
    career.live.rules.quarter=3;f->weather=FB_WEATHER_SAND;f->terrain=FB_TERRAIN_MISTY;f->locked=1;f->half=2;f->weather_side=FB_AWAY;f->terrain_side=FB_HOME;f->used[FB_HOME]=0x2a5;f->used[FB_AWAY]=0x10001;
    size_t n=football_career_save(&career,bytes,sizeof bytes);assert(n);
    assert(football_career_load(&loaded,&other,&profile,bytes,n));
    const FootballField *g=&loaded.live.field;
    assert(g->weather==FB_WEATHER_SAND && g->terrain==FB_TERRAIN_MISTY && g->locked==1 && g->half==2 && g->weather_side==FB_AWAY && g->terrain_side==FB_HOME && g->used[FB_HOME]==0x2a5 && g->used[FB_AWAY]==0x10001);
    assert(!g->pending[0] && !g->pending[1] && !g->notes);
    assert(!memcmp(career.live.ability,loaded.live.ability,sizeof career.live.ability));   /* worked out again, the same */
    assert(career.live.type[FB_HOME][0][0]>=0 && career.live.type[FB_AWAY][0][0]>=0 && !memcmp(career.live.type,loaded.live.type,sizeof career.live.type));   /* and so are the types */
    /* A save that cannot be real is refused, with the checksum made valid again. */
    const uint32_t words[8]={FB_WEATHER_SAND,FB_TERRAIN_MISTY,1,2,FB_AWAY,FB_HOME,0x2a5,0x10001};
    long at=field_offset(n,words);assert(at>0);
    static const struct { unsigned word;uint32_t value; } bad[]={{0,FB_WEATHER_COUNT},{1,FB_TERRAIN_COUNT},{2,2},{3,3},{4,2},{5,2},{6,0x400000},{7,0x400000},{0,0},{3,0}};
    for(unsigned i=0;i<sizeof bad/sizeof *bad;++i){
        unsigned char copy[FB_CAREER_SAVE_MAX];memcpy(copy,bytes,n);
        put32((unsigned)at+bad[i].word*4,bad[i].value);refresh(n);
        if(i==8){put32((unsigned)at+8,1);refresh(n);}   /* weather none but locked */
        assert(!football_career_load(&loaded,&other,&profile,bytes,n));
        memcpy(bytes,copy,n);
    }
    assert(football_career_load(&loaded,&other,&profile,bytes,n));
    /* A version 4 save has no field and no stat lines: take the eight words and the lines out, say version 4. It loads with an empty field and the same abilities. */
    memmove(bytes+at,bytes+at+32,n-(size_t)at-32);n-=32;n-=22*(sizeof(FootballLine)/sizeof(uint16_t))*4;put32(8,4); /* the stat lines (version 6) are the last words of the stream */
    put32(12,(uint32_t)n);refresh(n);
    assert(football_career_load(&loaded,&other,&profile,bytes,n));
    assert(!loaded.live.field.weather && !loaded.live.field.terrain && !loaded.live.field.half && !loaded.live.field.used[0] && !loaded.live.field.used[1]);
    assert(!memcmp(career.live.ability,loaded.live.ability,sizeof career.live.ability) && !memcmp(career.live.type,loaded.live.type,sizeof career.live.type));
    /* A passive comes back with the roster: Regieleki drafted with its passive on is a Pokemon with Electric Surge after a save, with no weather save field of its own. */
    {
        static FootballCareer with,back;static gc_run scratch2,other2;static gc_system on;
        on=profile;on.starters[SPECIES_ID_REGIELEKI].passive_attr=1;
        assert(football_career_new(&with,&scratch2,&on,7));
        gc_starter r;assert(football_roster_starter_slot(&on,SPECIES_ID_REGIELEKI,0,&r) && r.passive);
        assert(football_roster_add(&with.roster,&scratch2,&r,&on,NULL));
        for(int i=0;i<gc_starter_cost_count && with.roster.count<22;++i){if(gc_starter_costs[i].cost>1)continue;gc_starter s={.species=gc_starter_costs[i].id,.tera_type=-1};football_roster_add(&with.roster,&scratch2,&s,&on,NULL);}
        assert(with.roster.count==22);football_roster_autofill(&with.roster);with.phase=FB_CAREER_READY;
        assert(football_career_start(&with));
        assert(with.roster.mon[0].b.passive_flag && with.live.passive[FB_HOME][0]==ABILITY_ID_ELECTRIC_SURGE);
        for(unsigned i=1;i<22;++i)assert(!with.live.passive[FB_HOME][i] && !with.live.passive[FB_AWAY][i]);
        size_t k=football_career_save(&with,bytes,sizeof bytes);assert(k);
        assert(football_career_load(&back,&other2,&on,bytes,k));
        assert(back.roster.mon[0].b.passive_flag && !memcmp(with.live.passive,back.live.passive,sizeof with.live.passive) && back.live.passive[FB_HOME][0]==ABILITY_ID_ELECTRIC_SURGE);
        FootballFieldOption o[22];unsigned count=football_weather_options(&back.live,FB_HOME,o),found=0;
        for(unsigned i=0;i<count;++i)found+=o[i].member==0 && o[i].passive;
        assert(found==1);
    }
    puts("football weather save: field, used mask and abilities, passives and types round-trip, bad fields refused, a version 4 save still loads");
    return 0;
}

/* The draft's filter and sort (football_draft_list.c) over a small hand-made catalog, so each rule is one line: what passes, in what order, and what the "Filter (n)" button counts. */
#include "football_draft_list.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
enum { N=8 };
static FootballDraftEntry all[N]={
    {1,"Bulbasaur",1.0f,FB_LB,1,0,12,3,0,{30,30,30,30,30,30,30,30}},
    {4,"Charmander",1.0f,FB_RB,1,0,9,-1,0,{50,40,30,20,30,30,30,30}},
    {7,"Squirtle",1.0f,FB_LB,1,0,10,-1,2,{40,30,30,40,30,30,30,30}},
    {25,"Pikachu",2.0f,FB_WR,1,0,13,-1,0,{60,70,10,10,20,20,30,40}},
    {150,"Mewtwo",9.0f,FB_QB,1,2,14,-1,0,{70,50,50,50,50,90,95,40}},
    {251,"Celebi",5.0f,FB_TE_S,2,4,14,12,2,{50,50,30,30,50,50,50,50}},
    {373,"Salamence",7.5f,FB_RB,3,0,16,2,0,{60,50,80,60,70,40,40,30}},
    {1008,"Miraidon",8.0f,FB_QB,9,1,13,16,0,{90,60,60,40,60,60,60,50}}
};
static uint16_t out[N];
static bool has(unsigned count,unsigned species){for(unsigned i=0;i<count;++i)if(all[out[i]].species==species)return true;return false;}
int main(void)
{
    FootballDraftFilter f;football_draft_filter_reset(&f);
    assert(football_draft_filter_active(&f)==0);
    /* the default: everything, by number */
    unsigned n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==N);
    for(unsigned i=1;i<n;++i)assert(all[out[i-1]].species<all[out[i]].species);
    /* a position */
    f.positions=1u<<FB_QB;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==2 && has(n,150) && has(n,1008));assert(football_draft_filter_active(&f)==1);
    f.positions=(1u<<FB_QB)|(1u<<FB_RB);n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==4 && has(n,4) && has(n,373));
    football_draft_filter_reset(&f);
    /* a type fits either of the two: Celebi is Psychic and Grass, Salamence Dragon and Flying */
    f.types=1u<<12;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==2 && has(n,1) && has(n,251));
    f.types=1u<<2;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==1 && has(n,373));
    all[0].type2=17;f.types=1u<<17;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==1 && has(n,1));all[0].type2=-1; /* the last type counts too, and only as the second */
    all[0].type1=17;f.types=1u<<17;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==1 && has(n,1));all[0].type1=12;
    f.types=1u<<17;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==0);
    football_draft_filter_reset(&f);
    /* generation and rarity */
    f.generations=1u<<8;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==1 && has(n,1008));
    football_draft_filter_reset(&f);f.generations=(1u<<0)|(1u<<1);n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==6 && !has(n,373) && !has(n,1008));
    football_draft_filter_reset(&f);f.rarity=2|4|8;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==3 && has(n,150) && has(n,251) && has(n,1008)); /* sub-legendary, legendary, mythical */
    f.rarity=1;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==5 && !has(n,150));
    f.rarity=2;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==1 && has(n,1008)); /* each rarity is its own bit */
    f.rarity=4;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==1 && has(n,150));
    f.rarity=8;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==1 && has(n,251));
    football_draft_filter_reset(&f);
    /* what it does to the weather: roles 2 set, 1 use */
    f.weather=FB_DRAFT_WEATHER_SETS;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==2 && has(n,7) && has(n,251));
    f.weather=FB_DRAFT_WEATHER_USES;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==0);
    all[3].role=1;f.weather=FB_DRAFT_WEATHER_SETS;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==2 && !has(n,25)); /* a user is not a setter */
    f.weather=FB_DRAFT_WEATHER_USES;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==1 && has(n,25));
    f.weather=FB_DRAFT_WEATHER_EITHER;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==3);
    all[3].role=0;football_draft_filter_reset(&f);
    /* picked ones can be hidden; the points left leave out what does not fit, but never what is already picked */
    uint8_t picked[N]={0};picked[0]=1;picked[4]=1;
    n=football_draft_apply(all,N,&f,picked,55,out);assert(n==N);
    f.picked=FB_DRAFT_PICKED_HIDE;n=football_draft_apply(all,N,&f,picked,55,out);assert(n==6 && !has(n,1) && !has(n,150));
    football_draft_filter_reset(&f);f.affordable=1;
    n=football_draft_apply(all,N,&f,picked,3.0,out);assert(n==5 && has(n,1) && has(n,150) && has(n,4) && has(n,7) && has(n,25) && !has(n,251) && !has(n,373) && !has(n,1008));
    n=football_draft_apply(all,N,&f,picked,7.5,out);assert(has(n,373) && !has(n,1008)); /* 7.5 fits 7.5 */
    n=football_draft_apply(all,N,&f,picked,7.4,out);assert(!has(n,373)); /* and 7.5 does not fit 7.4 */
    football_draft_filter_reset(&f);
    /* sorts: by cost with ties by number, descending flips the key but ties stay by number */
    f.sort=FB_DRAFT_SORT_COST;n=football_draft_apply(all,N,&f,NULL,55,out);
    assert(all[out[0]].species==1 && all[out[1]].species==4 && all[out[2]].species==7 && all[out[3]].species==25 && all[out[7]].species==150);
    f.descending=1;n=football_draft_apply(all,N,&f,NULL,55,out);assert(all[out[0]].species==150 && all[out[1]].species==1008 && all[out[5]].species==1 && all[out[6]].species==4 && all[out[7]].species==7);
    football_draft_filter_reset(&f);f.sort=FB_DRAFT_SORT_NAME;n=football_draft_apply(all,N,&f,NULL,55,out);
    assert(!strcmp(all[out[0]].name,"Bulbasaur") && !strcmp(all[out[1]].name,"Celebi") && !strcmp(all[out[7]].name,"Squirtle"));
    f.sort=FB_DRAFT_SORT_SPD;f.descending=1;n=football_draft_apply(all,N,&f,NULL,55,out);assert(all[out[0]].species==1008 && all[out[1]].species==150 && all[out[2]].species==25 && all[out[3]].species==373);
    f.sort=FB_DRAFT_SORT_THA;n=football_draft_apply(all,N,&f,NULL,55,out);assert(all[out[0]].species==150);
    /* each attribute sorts by its own column (best first) */
    f.sort=FB_DRAFT_SORT_AGI;n=football_draft_apply(all,N,&f,NULL,55,out);assert(all[out[0]].species==25);
    f.sort=FB_DRAFT_SORT_STR;n=football_draft_apply(all,N,&f,NULL,55,out);assert(all[out[0]].species==373 && all[out[1]].species==1008);
    f.sort=FB_DRAFT_SORT_TAK;n=football_draft_apply(all,N,&f,NULL,55,out);assert(all[out[0]].species==373 && all[out[1]].species==150);
    f.sort=FB_DRAFT_SORT_STA;n=football_draft_apply(all,N,&f,NULL,55,out);assert(all[out[0]].species==373);
    f.sort=FB_DRAFT_SORT_THP;n=football_draft_apply(all,N,&f,NULL,55,out);assert(all[out[0]].species==150);
    f.sort=FB_DRAFT_SORT_CTH;n=football_draft_apply(all,N,&f,NULL,55,out);assert(all[out[0]].species==251 && all[out[1]].species==1008);
    for(unsigned s=FB_DRAFT_SORT_SPD;s<FB_DRAFT_SORT_COUNT;++s){f.sort=s;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==N);}
    /* a species with no name sorts first by name, not into a crash */
    const char *kept=all[3].name;all[3].name=NULL;football_draft_filter_reset(&f);f.sort=FB_DRAFT_SORT_NAME;n=football_draft_apply(all,N,&f,NULL,55,out);assert(n==N && all[out[0]].species==25);all[3].name=kept;
    /* the button counts the columns that differ from the default; the sort and its order are not columns of the filter */
    football_draft_filter_reset(&f);assert(football_draft_filter_active(&f)==0);
    f.sort=FB_DRAFT_SORT_COST;f.descending=1;assert(football_draft_filter_active(&f)==0);
    f.positions=1;assert(football_draft_filter_active(&f)==1);f.positions=FB_DRAFT_POSITIONS_ALL;f.sort=FB_DRAFT_SORT_NUMBER;f.descending=1;assert(football_draft_filter_active(&f)==0);
    f.positions=1;f.types=1;f.generations=1;f.rarity=1;f.weather=1;f.picked=1;f.affordable=1;assert(football_draft_filter_active(&f)==7);
    /* nothing passes: an empty list, not a crash */
    football_draft_filter_reset(&f);f.positions=0;assert(football_draft_apply(all,N,&f,NULL,55,out)==0);
    assert(football_draft_apply(NULL,N,&f,NULL,55,out)==0 && !football_draft_fits(NULL,&f,false,1) && football_draft_filter_active(NULL)==0);
    for(unsigned s=0;s<FB_DRAFT_SORT_COUNT;++s){assert(strcmp(football_draft_sort_name(s),"?"));}
    assert(!strcmp(football_draft_sort_name(99),"?"));
    assert(!strcmp(football_draft_sort_name(FB_DRAFT_SORT_THP),"Throw power") && !strcmp(football_draft_sort_name(FB_DRAFT_SORT_THA),"Throw accuracy") && !strcmp(football_draft_sort_name(FB_DRAFT_SORT_CTH),"Catching"));
    assert(!strcmp(football_draft_weather_name(FB_DRAFT_WEATHER_SETS),"Sets or clears a condition") && !strcmp(football_draft_weather_name(FB_DRAFT_WEATHER_USES),"Uses a condition"));
    assert(!strcmp(football_draft_weather_name(FB_DRAFT_WEATHER_ANY),"Any") && !strcmp(football_draft_weather_name(FB_DRAFT_WEATHER_EITHER),"Sets, clears or uses one") && !strcmp(football_draft_weather_name(9),"?"));
    puts("football draft list: filter columns, either type, rarity, weather role, picked, points left, every sort and the filter count passed");
    return 0;
}

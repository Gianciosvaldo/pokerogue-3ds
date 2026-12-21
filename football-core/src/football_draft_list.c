#include "football_draft_list.h"
#include <string.h>
void football_draft_filter_reset(FootballDraftFilter *f)
{
    if(!f)return;
    memset(f,0,sizeof *f);
    f->positions=FB_DRAFT_POSITIONS_ALL;f->types=FB_DRAFT_TYPES_ALL;f->generations=FB_DRAFT_GENERATIONS_ALL;f->rarity=FB_DRAFT_RARITY_ALL;
    f->weather=FB_DRAFT_WEATHER_ANY;f->picked=FB_DRAFT_PICKED_SHOW;f->affordable=0;f->sort=FB_DRAFT_SORT_NUMBER;f->descending=0;
}
unsigned football_draft_filter_active(const FootballDraftFilter *f)
{
    if(!f)return 0;
    unsigned n=0;
    n+=f->positions!=FB_DRAFT_POSITIONS_ALL;n+=f->types!=FB_DRAFT_TYPES_ALL;n+=f->generations!=FB_DRAFT_GENERATIONS_ALL;n+=f->rarity!=FB_DRAFT_RARITY_ALL;
    n+=f->weather!=FB_DRAFT_WEATHER_ANY;n+=f->picked!=FB_DRAFT_PICKED_SHOW;n+=f->affordable!=0;
    return n;
}
const char *football_draft_sort_name(unsigned sort)
{
    static const char *const names[FB_DRAFT_SORT_COUNT]={"Number","Cost","Name","Speed","Agility","Strength","Tackling","Stamina","Throw power","Throw accuracy","Catching"};
    return sort<FB_DRAFT_SORT_COUNT?names[sort]:"?";
}
const char *football_draft_weather_name(unsigned weather)
{
    static const char *const names[]={"Any","Sets or clears a condition","Uses a condition","Sets, clears or uses one"};
    return weather<4?names[weather]:"?";
}
static unsigned rarity_bit(unsigned rarity){return rarity==1?2u:rarity==2?4u:rarity==4?8u:1u;}
bool football_draft_fits(const FootballDraftEntry *e,const FootballDraftFilter *f,bool picked,double left)
{
    if(!e || !f)return false;
    if(!((f->positions>>e->position)&1u))return false;
    const bool t1=e->type1>=0 && e->type1<18 && ((f->types>>e->type1)&1u),t2=e->type2>=0 && e->type2<18 && ((f->types>>e->type2)&1u);
    if(!t1 && !t2)return false;
    if(e->generation<1 || e->generation>9 || !((f->generations>>(e->generation-1))&1u))return false;
    if(!(f->rarity&rarity_bit(e->rarity)))return false;
    switch(f->weather){
    case FB_DRAFT_WEATHER_SETS:if(e->role<2)return false;break;
    case FB_DRAFT_WEATHER_USES:if(e->role!=1)return false;break;
    case FB_DRAFT_WEATHER_EITHER:if(!e->role)return false;break;
    default:break;
    }
    if(f->picked==FB_DRAFT_PICKED_HIDE && picked)return false;
    if(f->affordable && !picked && (double)e->cost>left+1e-6)return false;
    return true;
}
static unsigned sort_value(const FootballDraftEntry *e,unsigned sort)
{
    const FootballAttributes *a=&e->attributes;
    switch(sort){
    case FB_DRAFT_SORT_SPD:return a->spd;case FB_DRAFT_SORT_AGI:return a->agi;case FB_DRAFT_SORT_STR:return a->str;case FB_DRAFT_SORT_TAK:return a->tak;
    case FB_DRAFT_SORT_STA:return a->sta;case FB_DRAFT_SORT_THP:return a->thp;case FB_DRAFT_SORT_THA:return a->tha;case FB_DRAFT_SORT_CTH:return a->cth;
    default:return 0;
    }
}
/* a before b? A tie in the key goes by the species' number, so a sort is stable and the same every time. */
static bool before(const FootballDraftEntry *a,const FootballDraftEntry *b,const FootballDraftFilter *f)
{
    int c=0;
    switch(f->sort){
    case FB_DRAFT_SORT_NUMBER:c=a->species<b->species?-1:a->species>b->species;break;
    case FB_DRAFT_SORT_COST:c=a->cost<b->cost?-1:a->cost>b->cost;break;
    case FB_DRAFT_SORT_NAME:{const char *x=a->name?a->name:"",*y=b->name?b->name:"";c=strcmp(x,y);c=c<0?-1:c>0;break;}
    default:{unsigned x=sort_value(a,f->sort),y=sort_value(b,f->sort);c=x<y?-1:x>y;break;}
    }
    if(f->descending)c=-c;
    if(c)return c<0;
    return a->species<b->species;
}
unsigned football_draft_apply(const FootballDraftEntry *all,unsigned n,const FootballDraftFilter *f,const uint8_t *picked,double left,uint16_t *out)
{
    if(!all || !f || !out)return 0;
    unsigned count=0;
    for(unsigned i=0;i<n;++i){
        if(!football_draft_fits(&all[i],f,picked && picked[i],left))continue;
        /* insertion into the sorted list: n is a few hundred, and the list is rebuilt only when the filter changes */
        unsigned at=count;
        while(at>0 && before(&all[i],&all[out[at-1]],f)){out[at]=out[at-1];--at;}
        out[at]=(uint16_t)i;++count;
    }
    return count;
}

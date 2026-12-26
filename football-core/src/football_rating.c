#include "football_rating.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
/* The one place the grades are decided (see football_rating.h). Change a number here and nothing else: the screen and the tests read it through the functions. */

/* Points in tenths: what each thing a Pokemon did is worth. */
enum {
    P_PASS_YARD_DIV=2,        /* a passing yard is .05 point: 20 yards a point */
    P_PASS_TD=40, P_PASS_INT=-40, P_SACKED=-10,
    P_COMPLETION=3, P_INCOMPLETION=-2,
    P_RUSH_YARD=1,            /* a rushing or receiving yard is .1 point */
    P_RUSH_TD=60, P_FUMBLE=-30,
    P_REC_YARD=1, P_REC_TD=60, P_CATCH=5,
    P_RETURN_YARD_DIV=2,      /* a return yard is .05 point */
    P_RETURN_TD=60,
    P_FG_MADE=30, P_FG_MISSED=-20, P_XP_MADE=10, P_XP_MISSED=-20, P_PUNT_YARD_DIV=4,
    P_BLOCK_WON=1, P_BLOCK_LOST=-1,
    P_TACKLE=10, P_TACKLE_LOSS=15, P_SACK=30, P_INT=60, P_PASS_DEFENDED=20, P_FORCED_FUMBLE=40, P_DEF_TD=60, P_RUSH_WON=1
};
/* What the points of Pokemon in each group were in matches the CPU played against itself (all thirteen opponents): the value at 0, 5, 10 ... 100 percent of them, so
 * 0 is the worst match anybody had and 20 the best. make -C football-core rating-calibrate prints this table; tests/rating_test.c checks it still fits the engine. */
enum { QUANTILES=21 };
static const int16_t usual[FB_GROUP_COUNT][QUANTILES]={
    {-104,-15,19,46,61,76,97,117,146,177,214,245,275,304,331,357,386,414,448,497,678}, /* QB, 600 matches */
    {-63,-24,-14,-6,2,7,16,24,33,41,52,61,76,94,124,151,184,215,262,340,657}, /* RB, 600 matches */
    {-43,-6,2,8,12,17,21,26,30,34,38,44,51,60,80,123,151,191,259,355,738}, /* RECEIVER, 2400 matches */
    {-75,-42,-33,-28,-22,-18,-13,-9,-5,0,4,8,14,19,23,29,36,43,51,62,104}, /* OL, 3000 matches */
    {-18,1,10,16,22,26,32,37,43,49,56,64,72,82,94,108,128,152,185,235,504}, /* DL, 2400 matches */
    {-13,1,8,12,16,20,22,27,31,34,39,42,48,54,60,68,78,87,101,126,306}, /* LB, 1800 matches */
    {-16,3,8,11,14,17,20,23,26,29,31,35,38,43,47,52,61,69,83,107,223}, /* CB, 1200 matches */
    {-22,11,16,20,24,27,31,35,38,41,44,48,52,57,62,69,77,87,101,139,389}, /* S, 1200 matches */
};
/* The standing (tenths of a percent) each grade begins at: E, D, C, B, A, S; lower is F. */
static const int cut[FB_GRADE_COUNT-1]={50,150,350,650,850,950};
FootballGroup football_rating_group(unsigned slot)
{
    return slot==0?FB_GROUP_QB:slot==1?FB_GROUP_RB:slot<6?FB_GROUP_RECEIVER:slot<11?FB_GROUP_OL:slot<15?FB_GROUP_DL:slot<18?FB_GROUP_LB:slot<20?FB_GROUP_CB:FB_GROUP_S;
}
int football_rating_points(const FootballLine *l)
{
    if(!l)return 0;
    long p=0;
    p+=l->pass_yds/P_PASS_YARD_DIV+(long)l->pass_td*P_PASS_TD+(long)l->pass_int*P_PASS_INT+(long)l->sacked*P_SACKED;
    p+=(long)l->pass_cmp*P_COMPLETION+(long)(l->pass_att-l->pass_cmp)*P_INCOMPLETION;
    p+=(long)l->rush_yds*P_RUSH_YARD+(long)l->rush_td*P_RUSH_TD+(long)l->fumbles*P_FUMBLE;
    p+=(long)l->rec_yds*P_REC_YARD+(long)l->rec_td*P_REC_TD+(long)l->catches*P_CATCH;
    p+=l->ret_yds/P_RETURN_YARD_DIV+(long)l->ret_td*P_RETURN_TD;
    p+=(long)l->fg_made*P_FG_MADE+(long)(l->fg_att-l->fg_made)*P_FG_MISSED+(long)l->xp_made*P_XP_MADE+(long)(l->xp_att-l->xp_made)*P_XP_MISSED+l->punt_yds/P_PUNT_YARD_DIV;
    p+=(long)l->blocks_won*P_BLOCK_WON+(long)l->blocks_lost*P_BLOCK_LOST;
    p+=(long)l->tackles*P_TACKLE+(long)l->tackles_loss*P_TACKLE_LOSS+(long)l->sacks*P_SACK+(long)l->ints*P_INT+(long)l->pass_defended*P_PASS_DEFENDED;
    p+=(long)l->forced_fumbles*P_FORCED_FUMBLE+(long)l->def_td*P_DEF_TD+(long)l->rushes_won*P_RUSH_WON;
    return (int)(p<-30000?-30000:p>30000?30000:p);
}
int football_rating_place(const int16_t quantiles[21],int points)
{
    if(points<quantiles[0])return 0;
    if(points>quantiles[QUANTILES-1])return 1000;
    /* Matches the table has seen many times over (a receiver with no catches) share a stretch of it: the middle of that stretch. */
    int first=-1,last=-1;
    for(int i=0;i<QUANTILES;++i)if(quantiles[i]==points){if(first<0)first=i;last=i;}
    if(first>=0)return (first+last)*25;
    for(int i=0;i+1<QUANTILES;++i)
        if(quantiles[i]<points && points<quantiles[i+1])return i*50+(int)(50L*(points-quantiles[i])/(quantiles[i+1]-quantiles[i]));
    return 500;
}
int football_rating_standing(FootballGroup group,int points)
{
    return football_rating_place(usual[(unsigned)group<FB_GROUP_COUNT?group:FB_GROUP_QB],points);
}
FootballGrade football_rating_grade(int standing)
{
    unsigned g=FB_GRADE_F;
    for(unsigned i=0;i<FB_GRADE_COUNT-1;++i)if(standing>=cut[i])g=i+1;
    return (FootballGrade)g;
}
const char *football_grade_letter(FootballGrade grade)
{
    static const char *const letters[FB_GRADE_COUNT]={"F","E","D","C","B","A","S"};
    return (unsigned)grade<FB_GRADE_COUNT?letters[grade]:"F";
}
static unsigned touchdowns(const FootballLine *l){return (unsigned)l->rush_td+l->rec_td+l->def_td+l->ret_td;}
unsigned football_rating_unit(const FootballLive *m,FootballSide side,FootballUnit unit,FootballRatingRow rows[11],unsigned *best)
{
    if(!m || !rows || (unsigned)side>1 || (unsigned)unit>1)return 0;
    unsigned top=0;
    for(unsigned i=0;i<11;++i){
        const unsigned slot=(unit==FB_UNIT_DEFENSE?11u:0u)+i,member=m->lineup[side][slot];
        FootballRatingRow *r=&rows[i];
        r->slot=(uint8_t)slot;r->member=(uint8_t)member;r->group=(uint8_t)football_rating_group(slot);
        const FootballLine *l=member<22?&m->lines[side][member]:NULL;
        r->points=(int16_t)football_rating_points(l);
        r->standing=(int16_t)football_rating_standing((FootballGroup)r->group,r->points);
        r->grade=(uint8_t)football_rating_grade(r->standing);
        if(i && l){
            const FootballLine *b=&m->lines[side][rows[top].member<22?rows[top].member:0];
            if(r->standing>rows[top].standing || (r->standing==rows[top].standing && touchdowns(l)>touchdowns(b)))top=i;
        }
    }
    if(best)*best=top;
    return 11;
}
/* The text so far: a piece is added (after a space) only while all of it fits, and once one does not fit nothing after it is added, so a short space shows the front of
 * the text and never a later figure without the one before it. */
typedef struct { char *out;size_t capacity;int full; } Text;
static void add(Text *t,const char *format,...) __attribute__((format(printf,2,3)));
static void add(Text *t,const char *format,...)
{
    char piece[48];va_list args;va_start(args,format);vsnprintf(piece,sizeof piece,format,args);va_end(args);
    const size_t n=strlen(t->out),k=strlen(piece);
    if(t->full || !k)return;
    if(n+(n?1:0)+k+1>t->capacity){t->full=1;return;}
    if(n)t->out[n]=' ';
    memcpy(t->out+n+(n?1:0),piece,k+1);
}
void football_rating_summary(const FootballLine *l,FootballGroup group,char *out,size_t capacity)
{
    if(!out || !capacity)return;
    out[0]=0;
    if(!l)return;
    Text t={out,capacity,0};
    /* What the position does first, then whatever else he did, as long as it fits. */
    const unsigned scored=l->rush_td+l->rec_td+l->ret_td+l->def_td;
    switch(group){
    case FB_GROUP_QB:
        add(&t,"%u/%u",l->pass_cmp,l->pass_att);add(&t,"%dy",l->pass_yds);
        if(l->pass_td)add(&t,"%uTD",l->pass_td);
        if(l->pass_int)add(&t,"%uINT",l->pass_int);
        if(l->carries)add(&t,"%u CAR %dy",l->carries,l->rush_yds);
        if(l->fg_att)add(&t,"FG %u/%u",l->fg_made,l->fg_att);
        if(l->punts)add(&t,"%u PUNTS",l->punts);
        if(l->sacked)add(&t,"%u SACKED",l->sacked);
        break;
    case FB_GROUP_RB:case FB_GROUP_RECEIVER:
        if(group==FB_GROUP_RB || l->carries)add(&t,"%u CAR %dy",l->carries,l->rush_yds);
        add(&t,"%u REC %dy",l->catches,l->rec_yds);
        if(scored)add(&t,"%uTD",scored);
        if(l->returns)add(&t,"%u RET %dy",l->returns,l->ret_yds);
        if(l->fumbles)add(&t,"%u FUM",l->fumbles);
        break;
    case FB_GROUP_OL:
        add(&t,"%u-%u BLOCKS",l->blocks_won,l->blocks_lost);
        if(l->carries)add(&t,"%u CAR %dy",l->carries,l->rush_yds);
        if(l->tackles)add(&t,"%u TKL",l->tackles);
        break;
    default:  /* the defense: DL, LB, CB, S */
        add(&t,"%u TKL",l->tackles);
        if(l->sacks)add(&t,"%u SCK",l->sacks);
        if(l->tackles_loss)add(&t,"%u TFL",l->tackles_loss);
        if(l->ints)add(&t,"%u INT",l->ints);
        if(l->pass_defended)add(&t,"%u PD",l->pass_defended);
        if(l->forced_fumbles)add(&t,"%u FF",l->forced_fumbles);
        if(l->def_td || l->ret_td)add(&t,"%uTD",(unsigned)l->def_td+l->ret_td);
        if(l->rushes_won && group==FB_GROUP_DL)add(&t,"%u RUSH",l->rushes_won);
        if(l->returns)add(&t,"%u RET %dy",l->returns,l->ret_yds);
        break;
    }
}

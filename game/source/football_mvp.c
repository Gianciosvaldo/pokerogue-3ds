#include "football_mvp.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "football_menu.h"
#include "football_roster.h"
#include "ui.h"
#include "ui_widgets.h"
/* Where everything stands. The top screen (400 x 240): the title bar, then one window with the eleven rows of the table, 16 px apart, each with the same columns. */
enum {
    TOP_TITLE_Y=6,TOP_TITLE_H=28,
    TABLE_X=10,TABLE_Y=38,TABLE_W=380,TABLE_H=194,
    ROW_X=16,ROW_W=368,ROW_Y=47,ROW_PITCH=16,
    COL_CURSOR=24,COL_SLOT=34,COL_NAME=68,COL_FIGURES=170,COL_GRADE=376,   /* x of each column; the grade is right-aligned at COL_GRADE */
    SLOT_W=32,NAME_W=96,FIGURES_W=140,GRADE_W=22,MVP_RIGHT=336
};
/* The bottom screen (320 x 240): the title bar (football_menu_head), the card, a row of two buttons, the hint bar's two buttons. */
enum {
    CARD_X=4,CARD_Y=32,CARD_W=312,CARD_H=144,
    PLATFORM_X=70,PLATFORM_Y=146,SPRITE_X=70,SPRITE_Y=98,SPRITE_ROOM=92,   /* the platform and the picture's middle: the same for every Pokemon */
    TEXT_X=140,TEXT_W=168,
    STEP_Y=180,STEP_H=26,STEP_W=152,STEP_RIGHT_X=164
};
static const char *const group_names[FB_GROUP_COUNT]={"QB","RB","WR/TE","OL","DL","LB","CB","S"};
/* The grade's colour: gold for the best, green, plain white for the middle, orange and red below. */
static text_style grade_style(unsigned grade)
{
    switch(grade){
    case FB_GRADE_S:return TS_SUMMARY_GOLD;
    case FB_GRADE_A:return TS_SUMMARY_GREEN;
    case FB_GRADE_D:return TS_STATS_LABEL;
    case FB_GRADE_E:case FB_GRADE_F:return TS_SUMMARY_RED;
    default:return TS_WINDOW;
    }
}
void football_mvp_fill(FootballMvp *v,const FootballLive *m,unsigned round,const char *(*name)(unsigned member))
{
    memset(v,0,sizeof *v);
    if(!m)return;
    v->round=round;v->score[0]=m->rules.score[0];v->score[1]=m->rules.score[1];
    for(unsigned u=0;u<MVP_UNITS;++u){
        unsigned best=0;
        if(football_rating_unit(m,FB_HOME,(FootballUnit)u,v->rows[u],&best)!=MVP_ROWS)continue;
        v->best[u]=best;
        for(unsigned i=0;i<MVP_ROWS;++i){
            const FootballRatingRow *r=&v->rows[u][i];
            const char *who=name && r->member<22?name(r->member):NULL;
            snprintf(v->name[u][i],sizeof v->name[u][i],"%s",who?who:"");
            football_rating_summary(r->member<22?&m->lines[FB_HOME][r->member]:NULL,(FootballGroup)r->group,v->figures[u][i],sizeof v->figures[u][i]);
        }
    }
    v->cursor=v->best[0];
}
void football_mvp_move(FootballMvp *v,int delta){v->cursor=(v->cursor+MVP_ROWS+(delta<0?MVP_ROWS-1:delta>0?1:0))%MVP_ROWS;}
void football_mvp_unit(FootballMvp *v,unsigned unit){v->unit=unit%MVP_UNITS;v->cursor=v->best[v->unit];}
const FootballRatingRow *football_mvp_row(const FootballMvp *v){return &v->rows[v->unit%MVP_UNITS][v->cursor%MVP_ROWS];}
void football_mvp_draw_top(const FootballMvp *v)
{
    char line[48];
    const unsigned u=v->unit%MVP_UNITS;
    football_menu_top_bg(v->round);
    football_menu_panel(TABLE_X,TOP_TITLE_Y,TABLE_W,TOP_TITLE_H);
    football_menu_text(TS_WINDOW,FM_PX_BODY,24,TOP_TITLE_Y+FM_TEXT_PAD,170,u?"Defense":"Offense");
    snprintf(line,sizeof line,"Home %u - %u Away",v->score[0],v->score[1]);
    football_menu_text_right(TS_MONEY,FM_PX_BODY,376,TOP_TITLE_Y+FM_TEXT_PAD,190,line);
    football_menu_panel(TABLE_X,TABLE_Y,TABLE_W,TABLE_H);
    for(unsigned i=0;i<MVP_ROWS;++i){
        const FootballRatingRow *r=&v->rows[u][i];
        const float y=ROW_Y+i*ROW_PITCH;
        /* every other row a little lighter, a thin dark line between rows; the row on the cursor lighter still, with the cursor arrow */
        if(i%2==0)rr_rect(ROW_X,y,ROW_W,ROW_PITCH,RR_RGBA(255,255,255,16));
        rr_rect(ROW_X,y+ROW_PITCH-1,ROW_W,1,RR_RGBA(0,0,0,48));
        if(i==v->cursor){rr_rect(ROW_X,y,ROW_W,ROW_PITCH-1,RR_RGBA(255,255,255,34));ui_cursor(COL_CURSOR-4,y+ROW_PITCH/2-1);}
        football_menu_text(TS_STATS_LABEL,FM_PX_BODY,COL_SLOT,y+1,SLOT_W,football_slot_names[r->slot%22]);
        football_menu_text(TS_WINDOW,FM_PX_BODY,COL_NAME,y+1,NAME_W,v->name[u][i]);
        football_menu_pixel(COL_FIGURES,y+4,FIGURES_W,0,v->figures[u][i]);
        if(i==v->best[u])football_menu_pixel_right(MVP_RIGHT,y+4,28,FM_GOLD,"MVP");
        football_menu_text_right(grade_style(r->grade),FM_PX_BODY,COL_GRADE,y+1,GRADE_W,football_grade_letter((FootballGrade)r->grade));
    }
}
void football_mvp_draw_bottom(const FootballMvp *v,const rr_frame *front)
{
    char line[96];
    const unsigned u=v->unit%MVP_UNITS;
    const FootballRatingRow *r=football_mvp_row(v);
    football_menu_bottom();
    football_menu_head(u?"Defense MVP":"Offense MVP",v->name[u][v->best[u]]);
    football_menu_panel(CARD_X,CARD_Y,CARD_W,CARD_H);
    ui_platform("plains",PLATFORM_X,PLATFORM_Y);
    if(front && front->src_w && front->src_h){
        const float scale=fminf(SPRITE_ROOM/(float)front->src_w,SPRITE_ROOM/(float)front->src_h);
        const rr_draw_opts opts={.origin_x=.5f,.origin_y=.5f,.scale_x=scale,.scale_y=scale,.tint=RR_RGBA(255,255,255,255)};
        rr_draw(front,SPRITE_X,SPRITE_Y,&opts);
    }
    football_menu_text(TS_WINDOW,FM_PX_BODY,TEXT_X,CARD_Y+9,TEXT_W,v->name[u][v->cursor%MVP_ROWS]);
    football_menu_text(TS_STATS_LABEL,FM_PX_BODY,TEXT_X,CARD_Y+30,44,football_slot_names[r->slot%22]);
    if(v->cursor==v->best[u])football_menu_text(TS_SUMMARY_GOLD,FM_PX_BODY,TEXT_X+48,CARD_Y+30,60,"MVP");
    /* the grade in a small window of its own, and what it says beside it */
    football_menu_panel(TEXT_X,CARD_Y+54,44,28);
    football_menu_text_center(grade_style(r->grade),FM_PX_BODY,TEXT_X+22,CARD_Y+54+FM_TEXT_PAD,36,football_grade_letter((FootballGrade)r->grade));
    snprintf(line,sizeof line,"Better than %d%% of %s matches",r->standing/10,group_names[r->group%FB_GROUP_COUNT]);
    football_menu_pixel_wrap(TEXT_X+52,CARD_Y+58,TEXT_W-52,2,FM_GOLD,line);
    football_menu_pixel_wrap(TEXT_X,CARD_Y+92,TEXT_W,4,0,v->figures[u][v->cursor%MVP_ROWS]);
    football_menu_button(CARD_X,STEP_Y,STEP_W,STEP_H,"< previous",false,true);
    football_menu_button(STEP_RIGHT_X,STEP_Y,STEP_W,STEP_H,"next >",false,true);
    football_menu_button(FM_FOOT_X,FM_FOOT_Y,152,FM_FOOT_H,"B: back",false,true);
    football_menu_button(FM_FOOT_X+160,FM_FOOT_Y,152,FM_FOOT_H,u?"A: continue":"A: defense",true,true);
}
FootballMvpHit football_mvp_hit(float x,float y)
{
    if(!isfinite(x) || !isfinite(y))return MVP_HIT_NONE;
    if(y>=STEP_Y && y<STEP_Y+STEP_H)return x>=CARD_X && x<CARD_X+STEP_W?MVP_HIT_PREVIOUS:x>=STEP_RIGHT_X && x<STEP_RIGHT_X+STEP_W?MVP_HIT_NEXT:MVP_HIT_NONE;
    if(y>=FM_FOOT_Y && y<FM_FOOT_Y+FM_FOOT_H)return x>=FM_FOOT_X && x<FM_FOOT_X+152?MVP_HIT_BACK:x>=FM_FOOT_X+160 && x<FM_FOOT_X+312?MVP_HIT_MAIN:MVP_HIT_NONE;
    return MVP_HIT_NONE;
}

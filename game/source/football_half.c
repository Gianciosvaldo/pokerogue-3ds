#include "football_half.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "football_menu.h"
#include "ui.h"
#include "ui_widgets.h"
/* The top screen (400 x 240): the banner, then one window: a heading, six striped rows (what the team did in the first half) and, under them, who kicks off. */
enum {
    TITLE_X=10,TITLE_Y=6,TITLE_W=380,TITLE_H=28,
    TABLE_X=10,TABLE_Y=38,TABLE_W=380,TABLE_H=194,
    HEAD_Y=44,ROW_X=16,ROW_W=368,ROW_Y=62,ROW_PITCH=24,
    COL_LABEL=24,COL_VALUE=128,LABEL_W=96,VALUE_W=248,KICK_Y=210
};
/* The bottom screen (320 x 240): the title bar, a window that says what the choice is, the two buttons, the hint bar. */
enum {
    NOTE_X=4,NOTE_Y=32,NOTE_W=312,NOTE_H=44,NOTE_PAD=8,
    BUTTON_X=4,BUTTON_W=312,BUTTON_H=48,CHANGE_Y=88,CONTINUE_Y=144
};
void football_half_fill(FootballHalf *h,const FootballLive *m,unsigned round)
{
    memset(h,0,sizeof *h);
    h->cursor=1;
    if(!m)return;
    h->round=round;h->score[0]=m->rules.score[0];h->score[1]=m->rules.score[1];h->kicker=m->after_side==FB_AWAY?FB_AWAY:FB_HOME;
    long pass_att=0,pass_cmp=0,pass_yds=0,pass_td=0,pass_int=0,carries=0,rush_yds=0,rush_td=0,catches=0,rec_yds=0,rec_td=0,tackles=0,sacks=0,ints=0,fg_att=0,fg_made=0,xp_att=0,xp_made=0,punts=0,fumbles=0;
    for(unsigned i=0;i<22;++i){
        const FootballLine *l=&m->lines[FB_HOME][i];
        pass_att+=l->pass_att;pass_cmp+=l->pass_cmp;pass_yds+=l->pass_yds;pass_td+=l->pass_td;pass_int+=l->pass_int;carries+=l->carries;rush_yds+=l->rush_yds;rush_td+=l->rush_td;
        catches+=l->catches;rec_yds+=l->rec_yds;rec_td+=l->rec_td;tackles+=l->tackles;sacks+=l->sacks;ints+=l->ints;fg_att+=l->fg_att;fg_made+=l->fg_made;xp_att+=l->xp_att;xp_made+=l->xp_made;punts+=l->punts;fumbles+=l->fumbles;
    }
    /* the rows, short words so that the longest line fits its column */
    snprintf(h->label[0],sizeof h->label[0],"Passing");snprintf(h->value[0],sizeof h->value[0],"%ld/%ld  %ld yds  %ld TD  %ld INT",pass_cmp,pass_att,pass_yds,pass_td,pass_int);
    snprintf(h->label[1],sizeof h->label[1],"Rushing");snprintf(h->value[1],sizeof h->value[1],"%ld car  %ld yds  %ld TD",carries,rush_yds,rush_td);
    snprintf(h->label[2],sizeof h->label[2],"Receiving");snprintf(h->value[2],sizeof h->value[2],"%ld rec  %ld yds  %ld TD",catches,rec_yds,rec_td);
    snprintf(h->label[3],sizeof h->label[3],"Defense");snprintf(h->value[3],sizeof h->value[3],"%ld tkl  %ld sck  %ld INT",tackles,sacks,ints);
    snprintf(h->label[4],sizeof h->label[4],"Kicking");snprintf(h->value[4],sizeof h->value[4],"FG %ld/%ld  XP %ld/%ld  Punts %ld",fg_made,fg_att,xp_made,xp_att,punts);
    snprintf(h->label[5],sizeof h->label[5],"Giveaways");snprintf(h->value[5],sizeof h->value[5],"%ld INT  %ld FUM",pass_int,fumbles);
}
void football_half_move(FootballHalf *h){h->cursor^=1u;}
void football_half_draw_top(const FootballHalf *h)
{
    char line[48];
    football_menu_top_bg(h->round);
    football_menu_panel(TITLE_X,TITLE_Y,TITLE_W,TITLE_H);
    football_menu_text(TS_WINDOW,FM_PX_BODY,24,TITLE_Y+FM_TEXT_PAD,170,"Halftime");
    snprintf(line,sizeof line,"Home %u - %u Away",h->score[0],h->score[1]);
    football_menu_text_right(TS_MONEY,FM_PX_BODY,376,TITLE_Y+FM_TEXT_PAD,190,line);
    football_menu_panel(TABLE_X,TABLE_Y,TABLE_W,TABLE_H);
    football_menu_text(TS_STATS_LABEL,FM_PX_BODY,COL_LABEL,HEAD_Y,200,"First half");
    for(unsigned i=0;i<HALF_ROWS;++i){
        const float y=ROW_Y+i*ROW_PITCH;
        if(i%2==0)rr_rect(ROW_X,y,ROW_W,ROW_PITCH,RR_RGBA(255,255,255,16)); /* every other row a little lighter, a thin dark line between rows, as the grade pages */
        rr_rect(ROW_X,y+ROW_PITCH-1,ROW_W,1,RR_RGBA(0,0,0,48));
        football_menu_text(TS_STATS_LABEL,FM_PX_BODY,COL_LABEL,y+5,LABEL_W,h->label[i]);
        football_menu_text(TS_WINDOW,FM_PX_BODY,COL_VALUE,y+5,VALUE_W,h->value[i]);
    }
    football_menu_text(TS_SUMMARY_GOLD,FM_PX_BODY,COL_LABEL,KICK_Y,TABLE_W-32,h->kicker==FB_HOME?"You kick off the second half":"The opponent kicks off the second half");
}
void football_half_draw_bottom(const FootballHalf *h)
{
    football_menu_bottom();
    football_menu_head("Halftime",NULL);
    football_menu_panel(NOTE_X,NOTE_Y,NOTE_W,NOTE_H);
    football_menu_pixel_wrap(NOTE_X+NOTE_PAD,NOTE_Y+NOTE_PAD,NOTE_W-2*NOTE_PAD,5,0,"CHOOSE WHICH POKEMON PLAYS EACH POSITION IN THE SECOND HALF, OR GO STRAIGHT ON. A POKEMON KEEPS ITS STAT LINE WHEREVER IT PLAYS.");
    football_menu_button(BUTTON_X,CHANGE_Y,BUTTON_W,BUTTON_H,"Change positions",h->cursor==0,true);
    football_menu_button(BUTTON_X,CONTINUE_Y,BUTTON_W,BUTTON_H,"Second half",h->cursor==1,true);
    football_menu_foot("A: select");
}
FootballHalfHit football_half_hit(float x,float y)
{
    if(!isfinite(x) || !isfinite(y) || x<BUTTON_X || x>=BUTTON_X+BUTTON_W)return HALF_HIT_NONE;
    if(y>=CHANGE_Y && y<CHANGE_Y+BUTTON_H)return HALF_HIT_CHANGE;
    if(y>=CONTINUE_Y && y<CONTINUE_Y+BUTTON_H)return HALF_HIT_CONTINUE;
    return HALF_HIT_NONE;
}

#include "football_menu.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "field_border.h"
#include "ui.h"
#include "ui_widgets.h"
#define TEAL RR_RGBA(0x00,0x68,0x60,255)
#define YELLOW RR_RGBA(0xf8,0xe8,0x58,255)
/* The pixel font's size, in canvas px (ui_text.c: TS_INSTRUCTIONS_TEXT is 48, 8 logical). */
enum { PIXEL_PX=48 };
static rr_color shadow_of(rr_color c)
{
    /* the game's text shadows are a darker tone of the same colour: the gold, green and red it uses have their own */
    if(c==FM_GOLD)return RR_RGBA(0xa0,0xa0,0x60,255);
    if(c==FM_GREEN)return RR_RGBA(0x30,0x68,0x50,255);
    if(c==FM_RED)return RR_RGBA(0x80,0x20,0x20,255);
    if(c==FM_GREY)return RR_RGBA(0x63,0x63,0x63,255);
    if(c==FM_ORANGE)return RR_RGBA(0xc0,0x78,0x00,255);
    if(c==FM_PINK)return RR_RGBA(0xf8,0x30,0x18,255);
    return RR_RGBA(0x70,0x70,0x70,255);
}
/* `s` cut to max_w at the pixel font's size, ending in ".." when it had to be cut; out holds the text to draw. */
static void pixel_fit(const char *s,float max_w,char *out,size_t size)
{
    snprintf(out,size,"%s",s?s:"");
    if(max_w<=0){out[0]=0;return;}
    size_t n=strlen(out);
    if(text_line_width(TS_INSTRUCTIONS_TEXT,PIXEL_PX,out,-1)<=max_w)return;
    while(n>0){
        --n;out[n]=0;
        char cut[160];snprintf(cut,sizeof cut,"%.157s..",out);
        if(text_line_width(TS_INSTRUCTIONS_TEXT,PIXEL_PX,cut,-1)<=max_w){snprintf(out,size,"%s",cut);return;}
    }
    out[0]=0;
}
static float pixel(float x,float y,float max_w,rr_color color,const char *s,float origin_x)
{
    if(!s || !s[0])return 0;
    char fit[160];pixel_fit(s,max_w,fit,sizeof fit);
    if(!fit[0])return 0;
    text_opts o=text_defaults();o.font_px=PIXEL_PX;o.origin_x=origin_x;
    if(color){o.color=color;o.shadow=shadow_of(color);}
    return text_draw(TS_INSTRUCTIONS_TEXT,x,y,fit,&o);
}
float football_menu_pixel(float x,float y,float max_w,rr_color color,const char *s){return pixel(x,y,max_w,color,s,0);}
float football_menu_pixel_right(float right,float y,float max_w,rr_color color,const char *s){return pixel(right,y,max_w,color,s,1);}
float football_menu_pixel_center(float center,float y,float max_w,rr_color color,const char *s){return pixel(center,y,max_w,color,s,.5f);}
float football_menu_pixel_width(const char *s){return s && s[0]?text_line_width(TS_INSTRUCTIONS_TEXT,PIXEL_PX,s,-1):0;}
void football_menu_pixel_wrap(float x,float y,float w,int max_lines,rr_color color,const char *s)
{
    if(!s || !s[0])return;
    text_opts o=text_defaults();o.font_px=PIXEL_PX;o.wrap_w=w;o.max_lines=max_lines;
    if(color){o.color=color;o.shadow=shadow_of(color);}
    text_draw(TS_INSTRUCTIONS_TEXT,x,y,s,&o);
}
/* The game's emerald font is readable on a console from 14 logical px (84 canvas) up; smaller it is not (lorenzo's playtests of the Summary and Field view screens). Text that does not
 * fit at the size asked steps down to 84 and no further; below that, or when the size asked is already below it, the game's own pixel font (8 logical px, readable) takes over in the
 * same colour, cut with ".." when it still does not fit. */
enum { READABLE_PX=84 };
static rr_color pixel_color_of(text_style style)
{
    switch(style){
    case TS_SUMMARY_GOLD:case TS_MONEY:case TS_MONEY_WINDOW:return FM_GOLD;
    case TS_SUMMARY_GREEN:return FM_GREEN;
    case TS_SUMMARY_RED:return FM_RED;
    case TS_SUMMARY_GRAY:case TS_SHADOW_TEXT:return FM_GREY;
    case TS_STATS_LABEL:return FM_ORANGE;
    case TS_SETTINGS_SELECTED:return FM_PINK;
    default:return 0;
    }
}
static float small_y(int px){return (float)(px>6*8?px/6-8:0)*.5f;} /* the smaller font sits in the middle of the line the asked size would have taken */
static float place(text_style style,int px,float x,float y,float max_w,const char *s,float origin_x)
{
    if(!s || !s[0])return 0;
    for(int p=px;p>=READABLE_PX;p-=6){
        if(text_line_width(style,p,s,-1)>max_w)continue;
        text_opts o=text_defaults();o.font_px=p;o.origin_x=origin_x;
        return text_draw(style,x,y,s,&o);
    }
    return pixel(x,y+small_y(px),max_w,pixel_color_of(style),s,origin_x);
}
float football_menu_text(text_style style,int px,float x,float y,float max_w,const char *s){return place(style,px,x,y,max_w,s,0);}
float football_menu_text_right(text_style style,int px,float right,float y,float max_w,const char *s){return place(style,px,right,y,max_w,s,1);}
float football_menu_text_center(text_style style,int px,float center,float y,float max_w,const char *s){return place(style,px,center,y,max_w,s,.5f);}
void football_menu_wrap(text_style style,int px,float x,float y,float w,int max_lines,const char *s)
{
    if(!s || !s[0])return;
    if(px<READABLE_PX){football_menu_pixel_wrap(x,y+small_y(px),w,max_lines,pixel_color_of(style),s);return;}
    text_opts o=text_defaults();o.font_px=px;o.wrap_w=w;o.max_lines=max_lines;
    text_draw(style,x,y,s,&o);
}
void football_menu_panel(float x,float y,float w,float h){ui_window(x,y,w,h,WIN_NORMAL);}
void football_menu_select(float x,float y,float w,float h)
{
    rr_rect(x-2,y-2,w+4,2,YELLOW);rr_rect(x-2,y+h,w+4,2,YELLOW);rr_rect(x-2,y,2,h,YELLOW);rr_rect(x+w,y,2,h,YELLOW);
}
void football_menu_bottom(void){rr_rect(0,0,320,240,TEAL);}
static const char *head_left,*head_right;
void football_menu_head_override(const char *left,const char *right){head_left=left;head_right=right;}
void football_menu_head(const char *left,const char *right)
{
    if(head_left){left=head_left;right=head_right;}
    ui_window(FM_HEAD_X,FM_HEAD_Y,FM_HEAD_W,FM_HEAD_H,WIN_NORMAL);
    float used=0;
    if(right && right[0])used=football_menu_text_right(TS_MONEY,FM_PX_BODY,FM_HEAD_X+FM_HEAD_W-12,FM_HEAD_Y+FM_TEXT_PAD,150,right);
    football_menu_text(TS_WINDOW,FM_PX_BODY,FM_HEAD_X+12,FM_HEAD_Y+FM_TEXT_PAD,FM_HEAD_W-36-used,left);
}
void football_menu_list(const FootballMenuRow *rows,unsigned count,int selected,unsigned first,unsigned total)
{
    ui_window(FM_LIST_X,FM_LIST_Y,FM_LIST_W,FM_LIST_H,WIN_NORMAL);
    if(!rows)count=0;
    if(count>FM_ROWS)count=FM_ROWS;
    const float right=FM_LIST_X+FM_LIST_W-(total>count?20:14),left=FM_LIST_X+FM_LABEL_X;
    for(unsigned i=0;i<count;++i){
        const FootballMenuRow *r=&rows[i];float y=FM_LIST_Y+FM_LIST_PAD+i*FM_ROW_PITCH;
        float used=0,start=left+r->indent;
        if(r->value && r->value[0])used=football_menu_text_right(r->value_style?r->value_style:TS_WINDOW,FM_PX_BODY,right,y,100,r->value)+10;
        if(r->tag && r->tag[0]){football_menu_text(TS_STATS_LABEL,FM_PX_BODY,start,y,FM_TAG_W-4,r->tag);start+=FM_TAG_W;}
        football_menu_text(r->dim?TS_SHADOW_TEXT:TS_WINDOW,FM_PX_BODY,start,y,right-start-used,r->label);
    }
    if(selected>=0 && (unsigned)selected<count)ui_cursor(FM_LIST_X+12,FM_LIST_Y+FM_LIST_PAD+8+selected*FM_ROW_PITCH);
    if(total>count && count){
        /* The option list's scroll bar: a 3 px trough inside the right edge, and a thumb for the rows in view. */
        const float bx=FM_LIST_X+FM_LIST_W-12,by=FM_LIST_Y+5,bh=FM_LIST_H-10;
        float th=bh*count/total;if(th<4)th=4;
        float span=(float)(total-count),at=first>total-count?span:(float)first;
        rr_rect(bx,by,3,bh,RR_RGBA(0x30,0x30,0x30,160));
        rr_rect(bx,by+(bh-th)*(span>0?at/span:0),3,th,RR_RGBA(0xf8,0xf8,0xf8,255));
    }
}
void football_menu_foot(const char *text)
{
    ui_window(FM_FOOT_X,FM_FOOT_Y,FM_FOOT_W,FM_FOOT_H,WIN_NORMAL);
    football_menu_text(TS_WINDOW,FM_PX_SMALL,FM_FOOT_X+12,FM_FOOT_Y+FM_TEXT_PAD+1,FM_FOOT_W-24,text);
}
void football_menu_button(float x,float y,float w,float h,const char *label,bool selected,bool enabled)
{
    ui_window(x,y,w,h,WIN_NORMAL);
    if(selected)football_menu_select(x,y,w,h);
    football_menu_text_center(enabled?TS_WINDOW:TS_SHADOW_TEXT,FM_PX_BODY,x+w*.5f,y+(h-14)*.5f,w-16,label);
}
void football_menu_bar(float x,float y,float w,float h,unsigned value,unsigned max)
{
    rr_rect(x,y,w,h,RR_RGBA(0x30,0x30,0x30,255));
    if(!max)return;
    if(value>max)value=max;
    float fill=(w-2)*value/max;
    rr_color c=value*3>=max*2?RR_RGBA(0x78,0xc8,0x50,255):value*3>=max?RR_RGBA(0xe8,0xe8,0xa8,255):RR_RGBA(0xf8,0x58,0x58,255);
    rr_rect(x+1,y+1,fill,h-2,c);
}
int football_menu_row_at(float x,float y)
{
    if(!isfinite(x) || !isfinite(y) || x<FM_LIST_X || x>=FM_LIST_X+FM_LIST_W)return -1;
    float top=FM_LIST_Y+FM_LIST_PAD-2;
    if(y<top)return -1;
    int row=(int)((y-top)/FM_ROW_PITCH);
    return row<FM_ROWS?row:-1;
}
void football_menu_top_bg(unsigned round)
{
    /* One arena for each round of the playoffs, the last the loftiest; any that the pack lacks falls back to the next, then to plain teal. */
    static const char *const arenas[]={"plains","grass","forest","metropolis","mountain","power_plant","space"};
    const unsigned n=sizeof arenas/sizeof arenas[0],base=round?round-1:0;
    char key[64];const char *found=NULL;
    for(unsigned i=0;i<n && !found;++i){
        snprintf(key,sizeof key,"images/arenas/%s_bg",arenas[(base+i)%n]);
        if(img_has(key))found=arenas[(base+i)%n];
    }
    if(ui_space(UI_PHYS_TOP))rr_rect(0,0,400,240,found?RR_RGBA(0,0,0,255):TEAL);
    if(!found)return;
    snprintf(key,sizeof key,"images/arenas/%s_bg",found);
    if(ui_space(UI_FIELD))img_draw(key,NULL,0,0,0,0);
    if(ui_space(UI_PHYS_TOP))field_border_draw(key);
}

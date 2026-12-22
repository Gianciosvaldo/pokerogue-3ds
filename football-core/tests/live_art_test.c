#include "football_live_art.h"
#include "football_live_fx.h"
#include "football_live_systems.h"
#include "menu_fakes.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static FootballCareer career;
static FootballRenderer renderer;
static rr_frame frame={.src_w=64,.src_h=64,.w=64,.h=64};
static unsigned drawn;
static bool mirror[22];
static unsigned named;
const char *football_live_art_species(unsigned species){(void)species;named++;return "PORYGON2";} /* a name that ends in a digit: it is not a number */
static unsigned priced;
unsigned football_live_art_candy_milli(const FootballCareer *c,unsigned member,unsigned points){(void)c;++priced;return member<22?points*100u:0u;}
void C2D_TextBufClear(C2D_TextBuf b){assert(b);}
/* The yard numbers are painted on the turf: every all-digit white text is drawn behind the banner's window (z .85), and nothing but them is; the HUD's own numbers are gold. */
#define GOLD_TEXT C2D_Color32(232,232,168,255)
#define WHITE_TEXT C2D_Color32(248,248,248,255)
static char parsed[64];static unsigned field_numbers,numbers_over_banner,words_under_banner,gold_not_number;
/* every text of the frames since texts_n was last cleared, with where, how large and in what colour it was drawn */
static char seen[128][64];static float seen_x[128],seen_y[128],seen_z[128],seen_scale[128];static u32 seen_color[128];static unsigned texts_n;
/* a text is only parsed (to be measured, like the probe of how wide a space is) or parsed and drawn: seen[] holds what was drawn */
void C2D_TextParse(C2D_Text *t,C2D_TextBuf b,const char *s){(void)t;assert(b && s);snprintf(parsed,sizeof parsed,"%s",s);}
void C2D_TextOptimize(C2D_Text *t){(void)t;}
/* a letter (and a space) is 16.25 px at scale 1; a line is 28 px tall */
void C2D_TextGetDimensions(const C2D_Text *t,float sx,float sy,float *w,float *h){(void)t;assert(w && h && sx>0 && sy>0);*w=(float)strlen(parsed)*16.25f*sx;*h=28*sy;}
void C2D_DrawText(const C2D_Text *t,unsigned flags,float x,float y,float z,float sx,float sy,u32 color)
{
    (void)t;(void)flags;(void)sy;
    if(texts_n<128){snprintf(seen[texts_n],sizeof seen[0],"%s",parsed);seen_x[texts_n]=x;seen_y[texts_n]=y;seen_z[texts_n]=z;seen_scale[texts_n]=sx;seen_color[texts_n]=color;++texts_n;}
    bool digits=strlen(parsed)>=2;for(const char *p=parsed;*p;++p)if(*p<'0' || *p>'9')digits=false; /* two digits: a yard number, not a target's 1-5 */
    if(digits && z<.85f)++field_numbers;
    if(digits && z>=.85f && color!=GOLD_TEXT)++numbers_over_banner;
    if(!digits && z<.85f)++words_under_banner;
    if(color==GOLD_TEXT){for(const char *p=parsed;*p;++p)if(!strchr("0123456789:./+-",*p))++gold_not_number;} /* gold is for numbers */
}
static unsigned rects,line_rects;
/* the game's grey window and the old navy and gold: nothing in the HUD's depths (.7 and up) is navy or the old gold, the scoreboard is one grey window */
static unsigned old_hud_rects,hud_fill_rects,hud_outline_rects,hud_edge_rects,hud_line_rects;
/* the scoreboard's window (depths .8 to .803): its rectangles by colour (outline, edge, line, fill), the first two of each */
static struct {float x,y,w,h,z;} win[4][2];static unsigned win_n[4];
/* the bases of the players: the rectangles at depth .10 (the shadow under each), by colour */
static unsigned tint_rects,glare_rects,particle_rects,flash_rects,bolt_rects;static float particle_x,particle_y;static unsigned flash_alpha;
/* The terrain is on the ground: a tint at depth .035 and specks at .0355 (under the field's lines at .04 and up and the players' bases at .10); the extents of what was drawn there. */
static unsigned ground_tint_rects,ground_speck_rects;static float ground_x,ground_y,ground_left,ground_top,ground_right,ground_bottom;static u32 ground_color;
static float speck_left,speck_top,speck_right,speck_bottom;
/* Depth is tested on the console: a rectangle drawn after one of a greater depth is hidden where that one is. So the terrain (at .035) is submitted before anything above it in a frame;
 * a frame starts with the window's outline at depth 0. */
static bool above_ground_seen;
static unsigned base_dark,base_green,base_red,base_other;static float base_w_dark,base_w_green,base_h_dark,base_h_green;
static bool capture;static float cap_x0,cap_y0,cap_x1,cap_y1; /* the extent of the rectangles drawn while a card is being drawn */
/* The engine records these (football_live_fx); the art only reads them, so the test writes them itself. */
static void put_fx(FootballLive *m,unsigned kind,unsigned actor,unsigned other,int side){m->fx[m->fx_next]=(FootballFx){(uint8_t)kind,(uint8_t)actor,(uint8_t)other,(int8_t)side,m->steps,m->actors[actor].x,m->actors[actor].y};m->fx_next=(uint8_t)((m->fx_next+1)%FB_FX_COUNT);}
bool C2D_DrawRectSolid(float x,float y,float z,float w,float h,u32 color){
    if(z<.0001f && x==0 && y==44 && w==400 && h==196)above_ground_seen=false;
    if(z>.0356f)above_ground_seen=true;
    if(z>.0345f && z<.0365f)assert(!above_ground_seen && "the terrain is submitted before anything of a greater depth");
    if(z>.0995f && z<.1005f){
        if(color==C2D_Color32(15,50,23,220)){++base_dark;base_w_dark=w;base_h_dark=h;}
        else if(color==C2D_Color32(86,226,110,240)){++base_green;base_w_green=w;base_h_green=h;}
        else if(color==C2D_Color32(238,70,70,240))++base_red;
        else ++base_other;
    }
    if(z>.0349f && z<.0351f){++ground_tint_rects;ground_color=color;ground_left=x;ground_top=y;ground_right=x+w;ground_bottom=y+h;}
    if(z>.0354f && z<.0356f){++ground_speck_rects;ground_x+=x;ground_y+=y;speck_left=fminf(speck_left,x);speck_top=fminf(speck_top,y);speck_right=fmaxf(speck_right,x+w);speck_bottom=fmaxf(speck_bottom,y+h);}
    if(z>.0345f && z<.0365f && !(z>.0349f && z<.0351f) && !(z>.0354f && z<.0356f))assert(!"nothing else lives at the terrain's depths");
    if(z>.4395f && z<.4405f)++tint_rects;
    if(z>.4495f && z<.4505f)++glare_rects;
    if(z>.4595f && z<.4605f){++particle_rects;particle_x+=x;particle_y+=y;assert(x>=0 && x+w<=400.01f && y>=44 && y+h<=240.01f);}
    if(z>.5495f && z<.5505f){++flash_rects;flash_alpha=color>>24;}
    if(z>.5595f && z<.5605f)++bolt_rects;
    if(z>=.69f){
        const unsigned alpha_free=color&0xffffffu;
        if(alpha_free==C2D_Color32(20,26,46,0) || alpha_free==C2D_Color32(255,210,63,0))++old_hud_rects;
        if(alpha_free==C2D_Color32(65,65,65,0))++hud_fill_rects;
        if(alpha_free==C2D_Color32(24,24,24,0))++hud_outline_rects;
        if(alpha_free==C2D_Color32(178,178,178,0))++hud_edge_rects;
        if(alpha_free==C2D_Color32(48,48,48,0))++hud_line_rects;
        if(z>.795f && z<.81f){
            const unsigned k=alpha_free==C2D_Color32(24,24,24,0)?0u:alpha_free==C2D_Color32(178,178,178,0)?1u:alpha_free==C2D_Color32(48,48,48,0)?2u:alpha_free==C2D_Color32(65,65,65,0)?3u:4u;
            assert(k<4); /* nothing else lives at the scoreboard's depths */
            if(win_n[k]<2){win[k][win_n[k]].x=x;win[k][win_n[k]].y=y;win[k][win_n[k]].w=w;win[k][win_n[k]].h=h;win[k][win_n[k]].z=z;++win_n[k];}
        }
    }
    line_rects+=z>.0595f && z<.0655f;assert(isfinite(w) && w>0 && isfinite(h) && h>0 && isfinite(x) && isfinite(y));++rects;
    if(capture){cap_x0=fminf(cap_x0,x);cap_y0=fminf(cap_y0,y);cap_x1=fmaxf(cap_x1,x+w);cap_y1=fmaxf(cap_y1,y+h);}return true;}
const rr_frame *football_render_front_frame(const FootballRenderer *r,unsigned slot,uint32_t ms){(void)r;(void)ms;assert(slot<22);return &frame;}
static float last_angle,last_sx=1,last_sy=1,last_x,last_y;
bool football_render_draw_sprite_pose(const rr_frame *f,float x,float y,float scale,bool flip,float sx,float sy,float angle){assert(f && scale>0 && sx>0 && sy>0 && isfinite(x) && isfinite(y) && isfinite(angle) && drawn<22);mirror[drawn++]=flip;last_x=x;last_y=y;last_sx=sx;last_sy=sy;last_angle=angle;return true;}
/* the pieces of a line drawn one after the other: a, b, c, d in a row among the texts seen since texts_n was cleared */
static bool has_runs(const char *a,const char *b,const char *c,const char *d)
{
    for(unsigned i=0;i+3<texts_n && i+3<128;++i)if(!strcmp(seen[i],a) && !strcmp(seen[i+1],b) && !strcmp(seen[i+2],c) && !strcmp(seen[i+3],d))return true;
    return false;
}
static bool has_text(const char *s,u32 color)
{
    for(unsigned i=0;i<texts_n && i<128;++i)if(!strcmp(seen[i],s) && seen_color[i]==color)return true;
    return false;
}
int main(void)
{
    renderer.text=&renderer;FootballCamera camera={.x=60,.y=26,.ready=true};
    FootballLive *m=&career.live;m->snap_offense=FB_HOME;m->rules.offense=FB_HOME;m->rules.first_down_at=50;
    /* Same y fixes painter order so the submission index is the actor index. */
    for(unsigned i=0;i<22;++i){m->actors[i].x=60;m->actors[i].y=26;m->actors[i].facing=1;}
    m->actors[2].x=65;m->actors[2].facing=-1;m->actors[0].vx=-4;m->carrier=0;
    football_live_art_top(&renderer,&career,&camera,0);
    assert(drawn==22 && mirror[0] && !mirror[2] && mirror[3]); /* left-native sheet mirrors ONLY to look right */
    drawn=0;m->actors[2].facing=1;m->actors[3].facing=-1;
    football_live_art_top(&renderer,&career,&camera,0);assert(mirror[0] && mirror[2] && !mirror[3]);
    /* Kick plays: the landing marker, the fair-catch hint and every dead-ball banner draw without degenerate rectangles. */
    drawn=0;m->special=FB_SPECIAL_PUNT;m->stage=FB_STAGE_FLIGHT;m->kick_side=FB_AWAY;m->to_x=70;m->to_y=26;m->phase=FB_LIVE_PLAY;
    football_live_art_top(&renderer,&career,&camera,0);
    drawn=0;m->special=FB_SPECIAL_KICKOFF;m->stage=FB_STAGE_FLIGHT;m->kick_side=FB_HOME;m->phase=FB_LIVE_PLAY;football_live_art_top(&renderer,&career,&camera,0);
    m->special=FB_SPECIAL_FIELD_GOAL;m->stage=FB_STAGE_SNAP;
    for(unsigned event=FB_EVENT_NONE;event<=FB_EVENT_KICKOFF;++event){
        for(unsigned returned=0;returned<2;++returned){drawn=0;m->phase=FB_LIVE_DEAD;m->event=(uint8_t)event;m->kick_yards=47;m->return_yards=(int16_t)(returned?23:0);football_live_art_top(&renderer,&career,&camera,0);}
    }
    /* The yard numbers sit under the banner and the HUD; a dead ball shows its banner, and no player target number, over the field. */
    m->phase=FB_LIVE_PLAY;m->special=FB_SPECIAL_NONE;m->event=FB_EVENT_NONE;field_numbers=numbers_over_banner=words_under_banner=0;
    camera.x=60;camera.y=14;drawn=0;football_live_art_top(&renderer,&career,&camera,0);assert(field_numbers>=2 && !numbers_over_banner && !words_under_banner);
    /* Nobody is going for a first down on an interception's run-back: its line is not drawn. */
    {unsigned with_line;rects=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);with_line=rects;
     m->turnover=true;rects=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);assert(rects+1==with_line);m->turnover=false;}
    for(unsigned event=FB_EVENT_TOUCHDOWN;event<=FB_EVENT_KICKOFF;++event){
        m->phase=FB_LIVE_DEAD;m->event=(uint8_t)event;m->return_yards=23;field_numbers=numbers_over_banner=words_under_banner=0;
        drawn=0;football_live_art_top(&renderer,&career,&camera,0);assert(field_numbers>=2 && !numbers_over_banner && !words_under_banner);
    }
    m->phase=FB_LIVE_PLAY;m->event=FB_EVENT_NONE;m->special=FB_SPECIAL_FIELD_GOAL;
    /* The headline names every kick, and the try is labelled before and during its play. */
    assert(!strcmp(football_live_art_special_name(FB_SPECIAL_KICKOFF),"KICKOFF") && !strcmp(football_live_art_special_name(FB_SPECIAL_EXTRA_POINT),"EXTRA POINT") && !strcmp(football_live_art_special_name(FB_SPECIAL_NONE),"GO FOR TWO"));
    m->special=FB_SPECIAL_NONE;m->phase=FB_LIVE_CALL;m->event=FB_EVENT_NONE;
    career.round=3;
    for(unsigned conversion=1;conversion<=2;++conversion){drawn=0;m->conversion=(uint8_t)conversion;texts_n=0;football_live_art_top(&renderer,&career,&camera,0);assert(has_runs("ROUND","3","/","13"));}
    m->conversion=0;texts_n=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);assert(has_runs("ROUND","3","/","13")); /* the playoff is 13 matches, not the old 7 */
    m->special=FB_SPECIAL_PUNT;texts_n=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);assert(has_runs("ROUND","3","/","13"));m->special=FB_SPECIAL_NONE;
    /* A credited play adds the species line under the banner; a credit for the other side or none adds nothing. */
    m->phase=FB_LIVE_DEAD;m->event=FB_EVENT_INTERCEPTION;named=0;drawn=0;m->credit_count=0;football_live_art_top(&renderer,&career,&camera,0);assert(!named);
    m->credit_count=1;m->credits[0]=(FootballCredit){FB_AWAY,3,FB_CREDIT_INTERCEPTION};drawn=0;football_live_art_top(&renderer,&career,&camera,0);assert(!named);
    for(unsigned kind=FB_CREDIT_SACK;kind<=FB_CREDIT_TOUCHDOWN;++kind){m->credits[0]=(FootballCredit){FB_HOME,3,(uint8_t)kind};named=0;priced=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);assert(named==1 && priced==1);}
    m->credits[0].member=22;named=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);assert(!named);
    m->credit_count=0;
    /* The conditions in force are named at the right of the scoreboard's second line, and a notice before the snap sits in the banner's frame, whatever its length. */
    {
        static const char *const weather[FB_WEATHER_COUNT]={"","SUN","RAIN","SAND","SNOW","WINDS"};
        static const char *const terrain[FB_TERRAIN_COUNT]={"","ELECTRIC","GRASSY","MISTY","PSYCHIC"};
        m->phase=FB_LIVE_CALL;m->event=FB_EVENT_NONE;m->special=FB_SPECIAL_NONE;m->conversion=0;
        for(unsigned w=0;w<FB_WEATHER_COUNT;++w)for(unsigned t=0;t<FB_TERRAIN_COUNT;++t){
            char want[40];if(w && t)snprintf(want,sizeof want,"%s + %s",weather[w],terrain[t]);else snprintf(want,sizeof want,"%s",w?weather[w]:terrain[t]);
            renderer.weather=(uint8_t)w;renderer.terrain=(uint8_t)t;texts_n=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);
            unsigned found=0;
            for(unsigned i=0;i<texts_n;++i)if(want[0] && !strcmp(seen[i],want)){++found;assert(fabsf(seen_x[i]+(float)strlen(want)*6.5f-392)<.01f && seen_scale[i]>.39f && seen_scale[i]<.41f && seen_x[i]>=150 && seen_color[i]==WHITE_TEXT && seen_y[i]==24);}
            assert(found==(want[0]?1u:0u));
            /* nothing else in the frame is a condition's name */
            for(unsigned i=0;i<texts_n;++i)for(unsigned k=1;k<FB_WEATHER_COUNT;++k)assert(strcmp(seen[i],weather[k]) || !strcmp(seen[i],want));
        }
        renderer.weather=renderer.terrain=0;
        /* A summon message stands in the scoreboard's place: one centred line in the same window, the score, the situation and the tag gone, and no second window over the field. */
        m->rules.offense=FB_AWAY; /* (the human's offense would add the five receiver numbers) */
        renderer.message="Pelipper summoned the rain";texts_n=0;hud_fill_rects=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);
        {
            unsigned at=128,times=0;for(unsigned i=0;i<texts_n && i<128;++i){assert(strcmp(seen[i],"HOME") && strcmp(seen[i],"ROUND") && strcmp(seen[i],"RAIN"));if(!strcmp(seen[i],renderer.message)){at=i;++times;}}
            const float width=(float)strlen(renderer.message)*16.25f*.6f;
            assert(at<128 && times==1 /* measured first, drawn once */ && hud_fill_rects==1 && seen_color[at]==WHITE_TEXT && fabsf(seen_scale[at]-.6f)<.001f && fabsf(seen_x[at]+width/2-200)<.01f && fabsf(seen_y[at]-(44-30*.6f)/2)<.01f && seen_z[at]>=.9f);
        }
        {
            const char *longest="Opposing Tapu Koko charged the field with electricity";
            renderer.message=longest;texts_n=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);
            unsigned at=128;for(unsigned i=0;i<texts_n && i<128;++i)if(!strcmp(seen[i],longest))at=i;
            const float width=(float)strlen(longest)*16.25f*seen_scale[at<128?at:0]; /* shrunk to fit the window, with room each side of it */
            assert(at<128 && seen_scale[at]<.6f && width<=368.01f && seen_x[at]>=16-.01f && seen_x[at]+width<=384.01f && fabsf(seen_x[at]+width/2-200)<.01f);
        }
        renderer.message="";texts_n=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);assert(has_runs("ROUND","3","/","13"));renderer.message=NULL; /* nothing to say: the score */
        texts_n=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);assert(has_runs("ROUND","3","/","13") && has_text("HOME",WHITE_TEXT));
        /* The plain dead-ball results take the scoreboard's place too (a punt, a kickoff, a kick, a catch): their words white, their yards gold, the score gone. The four big moments keep a
         * banner over the field, and the score stays. */
        {
            static const struct {unsigned event;bool big;} results[]={{FB_EVENT_PUNT,false},{FB_EVENT_KICKOFF,false},{FB_EVENT_FIELD_GOAL,false},{FB_EVENT_FIELD_GOAL_MISSED,false},{FB_EVENT_EXTRA_POINT,false},
                {FB_EVENT_TWO_POINT,false},{FB_EVENT_FAIR_CATCH,false},{FB_EVENT_TOUCHBACK,false},{FB_EVENT_OUT_OF_BOUNDS,false},{FB_EVENT_MUFF,false},{FB_EVENT_BLOCKED,false},{FB_EVENT_SAFETY,false},
                {FB_EVENT_TOUCHDOWN,true},{FB_EVENT_INTERCEPTION,true},{FB_EVENT_SACK,true},{FB_EVENT_FUMBLE,true}};
            m->phase=FB_LIVE_DEAD;m->special=FB_SPECIAL_NONE;m->kick_yards=45;m->return_yards=12;m->credit_count=0;
            for(unsigned k=0;k<sizeof results/sizeof *results;++k){
                m->event=(uint8_t)results[k].event;texts_n=0;hud_fill_rects=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);
                bool score=false;for(unsigned i=0;i<texts_n && i<128;++i)score|=!strcmp(seen[i],"HOME");
                assert(score==results[k].big && hud_fill_rects==(results[k].big?2u:1u)); /* a big moment: the score and a banner window; a plain one: the scoreboard only */
            }
            m->event=FB_EVENT_PUNT;texts_n=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0); /* "PUNT  45 YDS   RETURN 12" */
            {
                unsigned punt=128,yards=128,words=128,back=128;
                for(unsigned i=0;i<texts_n && i<128;++i){if(!strcmp(seen[i],"PUNT"))punt=i;if(!strcmp(seen[i],"45"))yards=i;if(!strcmp(seen[i],"YDS   RETURN"))words=i;if(!strcmp(seen[i],"12") && seen_z[i]>=.9f)back=i;}
                assert(punt<128 && yards<128 && words<128 && back<128 && seen_color[punt]==WHITE_TEXT && seen_color[yards]==GOLD_TEXT && seen_color[words]==WHITE_TEXT && seen_color[back]==GOLD_TEXT);
                assert(fabsf(seen_x[punt]-(200-24*16.25f*.6f/2))<.01f && fabsf(seen_y[punt]-(44-30*.6f)/2)<.01f && fabsf(seen_x[back]-seen_x[punt]-22*16.25f*.6f)<.01f); /* centred, and the last number where the line ends */
            }
            m->return_yards=0;m->event=FB_EVENT_KICKOFF;texts_n=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);
            {unsigned yards=128;for(unsigned i=0;i<texts_n && i<128;++i)if(!strcmp(seen[i],"45"))yards=i;assert(yards<128 && seen_color[yards]==GOLD_TEXT && seen_x[yards]>100);}
            m->event=FB_EVENT_NONE;m->phase=FB_LIVE_CALL;m->rules.offense=FB_HOME;
        }
        capture=false;
    }
    /* The scoreboard, the banner, the candy line and the labels are the game's grey window with white words and gold numbers (lorenzo 2026-12-21: the navy and gold did not match
     * PokeRogue): one window for the scoreboard, a line drawn in pieces each from where the last ended, a number gold and a word white, and never a name's digit gold. */
    {
        m->phase=FB_LIVE_CALL;m->event=FB_EVENT_NONE;m->special=FB_SPECIAL_NONE;m->conversion=0;m->credit_count=0;m->rules.offense=FB_AWAY;
        m->rules.score[0]=7;m->rules.score[1]=3;m->rules.quarter=2;m->rules.seconds_left=75;m->rules.down=3;renderer.weather=renderer.terrain=0;
        hud_fill_rects=hud_outline_rects=hud_edge_rects=hud_line_rects=0;memset(win_n,0,sizeof win_n);texts_n=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);
        assert(hud_fill_rects==1 && hud_outline_rects==2 && hud_edge_rects==1 && hud_line_rects==1); /* the scoreboard is a window and nothing else is */
        /* the window of the game's skin across the top of the screen: a dark outline with its corners cut, a light edge, a thin dark line, the grey fill, each in front of the one before and all behind the words */
        assert(win_n[0]==2 && win_n[1]==1 && win_n[2]==1 && win_n[3]==1);
        assert(win[0][0].x==1 && win[0][0].y==0 && win[0][0].w==398 && win[0][0].h==44 && win[0][1].x==0 && win[0][1].y==1 && win[0][1].w==400 && win[0][1].h==42);
        assert(win[1][0].x==1 && win[1][0].y==1 && win[1][0].w==398 && win[1][0].h==42 && win[2][0].x==3 && win[2][0].y==3 && win[2][0].w==394 && win[2][0].h==38);
        assert(win[3][0].x==4 && win[3][0].y==4 && win[3][0].w==392 && win[3][0].h==36);
        assert(win[0][0].z<win[1][0].z && win[1][0].z<win[2][0].z && win[2][0].z<win[3][0].z && win[3][0].z<.9f);
        const struct {const char *text;u32 color;unsigned index;} score[]={{"HOME",WHITE_TEXT,0},{"07",GOLD_TEXT,5},{"AWAY",WHITE_TEXT,10},{"03",GOLD_TEXT,15},{"Q",WHITE_TEXT,22},{"2",GOLD_TEXT,23},{"1:15",GOLD_TEXT,26}};
        /* "HOME 07   AWAY 03     Q2  1:15" (the pieces start at its characters 0, 5, 10, 15, 22, 23 and 26): in this stub a letter and a space are 16.25 px at scale 1, so a piece starts 16.25 * .53 px for every character before it, and no more or less */
        unsigned at=0;
        for(unsigned i=0;i<sizeof score/sizeof *score;++i){
            while(at<texts_n && at<128 && strcmp(seen[at],score[i].text))++at;
            assert(at<texts_n && at<128 && seen_color[at]==score[i].color && fabsf(seen_x[at]-(12+16.25f*.53f*(float)score[i].index))<.01f && fabsf(seen_scale[at]-.53f)<.001f && seen_y[at]==4 && seen_z[at]>win[3][0].z);
            ++at;
        }
        {char down[8];snprintf(down,sizeof down,"%u",(unsigned)football_rules_distance(&m->rules));
         assert(has_text("<<<  DOWN",WHITE_TEXT) && has_text("3",GOLD_TEXT) && has_text("/",WHITE_TEXT) && has_text(down,GOLD_TEXT) && has_text("YD",WHITE_TEXT) && has_text("13",GOLD_TEXT));}
        /* a banner: its words white, its number gold, the number starting where the words (and the three spaces) end */
        m->phase=FB_LIVE_DEAD;m->event=FB_EVENT_INTERCEPTION;m->return_yards=23;texts_n=0;hud_fill_rects=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);
        assert(hud_fill_rects==2); /* the scoreboard's window and the banner's */
        {
            unsigned words=128,num=128;for(unsigned i=0;i<texts_n && i<128;++i){if(!strcmp(seen[i],"INTERCEPTION!   RETURN"))words=i;if(!strcmp(seen[i],"23"))num=i;}
            assert(words<128 && num<128 && seen_color[words]==WHITE_TEXT && seen_color[num]==GOLD_TEXT && fabsf(seen_x[num]-seen_x[words]-16.25f*.8f*23)<.01f);
        }
        /* the species candy line: the name is white even when it ends in a digit, the amount gold, the word after it white */
        m->credit_count=1;m->credits[0]=(FootballCredit){FB_HOME,3,FB_CREDIT_TOUCHDOWN};texts_n=0;hud_fill_rects=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);
        assert(hud_fill_rects==3); /* and the candy line's */
        {
            unsigned name=128,amount=128,word=128;for(unsigned i=0;i<texts_n && i<128;++i){if(!strcmp(seen[i],"PORYGON2"))name=i;if(seen[i][0]=='+')amount=i;if(!strcmp(seen[i],"CANDY"))word=i;}
            assert(name<128 && amount<128 && word<128 && name+1==amount && amount+1==word && seen_color[name]==WHITE_TEXT && seen_color[amount]==GOLD_TEXT && seen_color[word]==WHITE_TEXT);
            /* each starts where the one before it ends: the name (8 letters) and two spaces, the amount and one space */
            assert(fabsf(seen_x[amount]-seen_x[name]-(8+2)*16.25f*.45f)<.01f && fabsf(seen_x[word]-seen_x[amount]-((float)strlen(seen[amount])+1)*16.25f*.45f)<.01f);
        }
        m->credit_count=0;
        /* the fair-catch hint is white in its own small window */
        m->phase=FB_LIVE_PLAY;m->event=FB_EVENT_NONE;m->special=FB_SPECIAL_PUNT;m->stage=FB_STAGE_FLIGHT;m->kick_side=FB_AWAY;m->to_x=70;m->to_y=26;texts_n=0;drawn=0;
        hud_fill_rects=0;football_live_art_top(&renderer,&career,&camera,0);assert(has_text("A: FAIR CATCH",WHITE_TEXT) && hud_fill_rects==2);
        /* a hyphen is not a sign: "TWO-POINT" is one white piece */
        m->special=FB_SPECIAL_NONE;m->phase=FB_LIVE_DEAD;m->event=FB_EVENT_TWO_POINT;texts_n=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);
        assert(has_text("TWO-POINT CONVERSION GOOD",WHITE_TEXT));
        /* the situation line is under the score, smaller, in the same window */
        m->phase=FB_LIVE_CALL;m->event=FB_EVENT_NONE;texts_n=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);
        {unsigned round=128;for(unsigned i=0;i<texts_n && i<128;++i)if(!strcmp(seen[i],"ROUND"))round=i;assert(round<128 && seen_y[round]==24 && fabsf(seen_scale[round]-.40f)<.001f && seen_z[round]>win[3][0].z);}
        /* a player the lightning struck wears his word in a small window (the scoreboard's and his are the only two), and the receivers' numbers in gold in five more */
        m->actors[3].zap=1;texts_n=0;hud_fill_rects=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);assert(hud_fill_rects==2 && has_text("PARALYZED",C2D_Color32(250,215,60,255)));
        m->actors[3].zap=0;m->rules.offense=FB_HOME;texts_n=0;hud_fill_rects=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);
        assert(hud_fill_rects==6 && has_text("4",GOLD_TEXT) && has_text("5",GOLD_TEXT));
        m->rules.score[0]=m->rules.score[1]=0;m->rules.quarter=0;m->rules.seconds_left=0;m->rules.down=0;
    }
    /* A player's base: the turf's dark shadow, or green when the conditions help him before the snap and red when they hurt him (and a little larger). */
    {
        m->phase=FB_LIVE_SET;m->event=FB_EVENT_NONE;m->special=FB_SPECIAL_NONE;
        memset(renderer.base,0,sizeof renderer.base);base_dark=base_green=base_red=base_other=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);
        assert(base_dark==22 && !base_green && !base_red && !base_other);
        renderer.base[0]=1;renderer.base[5]=1;renderer.base[7]=-1;base_dark=base_green=base_red=base_other=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);
        assert(base_dark==19 && base_green==2 && base_red==1 && !base_other && base_w_green==base_w_dark+4 && base_h_green==6 && base_h_dark==4);
        memset(renderer.base,0,sizeof renderer.base);
    }
    /* Weather and terrain over the field: a tint of its hue and a bounded number of small moving things, only what the renderer is told to show; lightning is a flash,
     * a bolt to the player it struck and a word over him. */
    {
        m->phase=FB_LIVE_PLAY;m->event=FB_EVENT_NONE;m->special=FB_SPECIAL_NONE;m->zap_actor=22;for(unsigned i=0;i<22;++i)m->actors[i].zap=0;
        renderer.weather=renderer.terrain=0;renderer.flash=0;
        tint_rects=glare_rects=particle_rects=flash_rects=bolt_rects=0;rects=0;drawn=0;football_live_art_top(&renderer,&career,&camera,5000);
        const unsigned clear_rects=rects;assert(!tint_rects && !glare_rects && !particle_rects && !flash_rects && !bolt_rects);
        #define RESET_COUNTS() do{tint_rects=glare_rects=particle_rects=flash_rects=bolt_rects=0;ground_tint_rects=ground_speck_rects=0;particle_x=particle_y=ground_x=ground_y=0;speck_left=speck_top=1e9f;speck_right=speck_bottom=-1e9f;rects=0;drawn=0;}while(0)
        /* where the pitch is on the screen (the 100 yards between the goal lines by 53.3, cut to the window under the scoreboard: the end zones are not tinted) */
        #define PITCH_LEFT fmaxf(0,football_camera_x(&camera,10))
        #define PITCH_TOP fmaxf(44,football_camera_y(&camera,0))
        #define PITCH_RIGHT fminf(400,football_camera_x(&camera,110))
        #define PITCH_BOTTOM fminf(240,football_camera_y(&camera,53.333f))
        for(unsigned w=1;w<FB_WEATHER_COUNT+FB_TERRAIN_COUNT-1;++w){
            const bool is_weather=w<FB_WEATHER_COUNT;renderer.weather=(uint8_t)(is_weather?w:0);renderer.terrain=(uint8_t)(is_weather?0:w-FB_WEATHER_COUNT+1);
            RESET_COUNTS();football_live_art_top(&renderer,&career,&camera,5000);
            if(is_weather){ /* weather is over everything: a tint at .44, its glare or particles, never more than 40 rectangles, nothing on the ground */
                assert(tint_rects==1 && !flash_rects && !bolt_rects && !ground_tint_rects && !ground_speck_rects && rects>clear_rects && rects<=clear_rects+1+3+36);
                assert(particle_rects<=36 && (renderer.weather==FB_WEATHER_SUN?particle_rects==0 && glare_rects==3:!glare_rects && particle_rects>=6));
            }else{ /* a terrain is on the ground: one tint over the pitch and up to 14 specks inside it, nothing at the weather's depths */
                assert(!tint_rects && !glare_rects && !particle_rects && !flash_rects && !bolt_rects);
                assert(ground_tint_rects==1 && ground_speck_rects>=6 && ground_speck_rects<=14 && rects>clear_rects && rects<=clear_rects+1+14);
                assert(fabsf(ground_left-PITCH_LEFT)<.01f && fabsf(ground_top-PITCH_TOP)<.01f && fabsf(ground_right-PITCH_RIGHT)<.01f && fabsf(ground_bottom-PITCH_BOTTOM)<.01f);
                assert(speck_left>=PITCH_LEFT-.01f && speck_top>=PITCH_TOP-.01f && speck_right<=PITCH_RIGHT+.01f && speck_bottom<=PITCH_BOTTOM+.01f);
            }
            const float x_then=is_weather?particle_x:ground_x,y_then=is_weather?particle_y:ground_y;
            RESET_COUNTS();football_live_art_top(&renderer,&career,&camera,5000);
            assert(is_weather?particle_x==x_then && particle_y==y_then:ground_x==x_then && ground_y==y_then); /* the same moment, the same picture */
            if(renderer.weather!=FB_WEATHER_SUN){RESET_COUNTS();football_live_art_top(&renderer,&career,&camera,5600);assert(is_weather?particle_x!=x_then || particle_y!=y_then:ground_x!=x_then || ground_y!=y_then);} /* and it moves */
        }
        /* Misty Terrain is pink on the turf (a pale pink greys the green into fog), Psychic purple: the tint colours are pinned. */
        renderer.weather=0;renderer.terrain=FB_TERRAIN_MISTY;RESET_COUNTS();football_live_art_top(&renderer,&career,&camera,5000);assert(ground_color==C2D_Color32(255,90,180,150));
        renderer.terrain=FB_TERRAIN_PSYCHIC;RESET_COUNTS();football_live_art_top(&renderer,&career,&camera,5000);assert(ground_color==C2D_Color32(200,60,240,140));
        renderer.terrain=FB_TERRAIN_ELECTRIC;RESET_COUNTS();football_live_art_top(&renderer,&career,&camera,5000);assert(ground_color==C2D_Color32(255,230,40,110));
        renderer.terrain=FB_TERRAIN_GRASSY;RESET_COUNTS();football_live_art_top(&renderer,&career,&camera,5000);assert(ground_color==C2D_Color32(70,210,80,70));
        /* the pitch follows the camera: the specks stay on it wherever the field ends (the far end line, the near one, the middle) */
        {
            const FootballCamera saved=camera;
            for(unsigned k=0;k<5;++k){
                camera.x=k*30.0f;camera.y=20.0f+(float)k*7.0f;renderer.terrain=FB_TERRAIN_MISTY;RESET_COUNTS();football_live_art_top(&renderer,&career,&camera,5000);
                assert(ground_tint_rects==1 && fabsf(ground_left-PITCH_LEFT)<.01f && fabsf(ground_right-PITCH_RIGHT)<.01f && fabsf(ground_top-PITCH_TOP)<.01f && fabsf(ground_bottom-PITCH_BOTTOM)<.01f);
                assert(!ground_speck_rects || (speck_left>=PITCH_LEFT-.01f && speck_top>=PITCH_TOP-.01f && speck_right<=PITCH_RIGHT+.01f && speck_bottom<=PITCH_BOTTOM+.01f));
            }
            camera=saved;
        }
        renderer.weather=FB_WEATHER_RAIN;renderer.terrain=FB_TERRAIN_GRASSY;RESET_COUNTS();football_live_art_top(&renderer,&career,&camera,5000);assert(tint_rects==1 && ground_tint_rects==1 && particle_rects<=36 && ground_speck_rects<=14); /* both at once, each at its own depth */
        renderer.weather=renderer.terrain=0;
        /* lightning: nothing without a strike; with one, the flash fades with the renderer's number, the bolt goes down to the struck player, a word stays over him */
        m->zap_actor=22;renderer.flash=1;flash_rects=bolt_rects=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);assert(!flash_rects && !bolt_rects);
        m->zap_actor=3;m->actors[3].zap=1;renderer.flash=1;flash_rects=bolt_rects=0;texts_n=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);
        assert(flash_rects==1 && bolt_rects==10 && flash_alpha==190);
        renderer.flash=.5f;flash_rects=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);assert(flash_rects==1 && flash_alpha>=94 && flash_alpha<=96); /* it fades with the number */
        renderer.flash=1;
        {bool word=false;for(unsigned i=0;i<texts_n;++i)word|=!strcmp(seen[i],"PARALYZED");assert(word);}
        renderer.flash=0;flash_rects=bolt_rects=0;texts_n=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);assert(!flash_rects && !bolt_rects);
        {bool word=false;for(unsigned i=0;i<texts_n;++i)word|=!strcmp(seen[i],"PARALYZED");assert(word);} /* the word stays after the flash */
        m->actors[3].zap=2;texts_n=0;drawn=0;football_live_art_top(&renderer,&career,&camera,0);
        {bool word=false,old=false;for(unsigned i=0;i<texts_n;++i){word|=!strcmp(seen[i],"OVERCHARGED");old|=!strcmp(seen[i],"PARALYZED");}assert(word && !old);}
        m->actors[3].zap=0;m->zap_actor=22;
    }
    unsigned worst=0;
    /* Motion: no moment recorded draws the plain scene; every kind of moment stays inside sane bounds all through its life. */
    memset(m->fx,0,sizeof m->fx);m->fx_next=0;m->phase=FB_LIVE_PLAY;m->event=FB_EVENT_NONE;m->steps=1000;
    {FootballFxPose p=football_live_fx_pose(m,3);assert(p.dx==0 && p.dy==0 && p.angle==0 && p.sx==1 && p.sy==1);}
    float sx,sy;football_live_fx_shake(m,&sx,&sy);assert(sx==0 && sy==0 && football_live_fx_banner_scale(m)==1);
    drawn=0;rects=0;football_live_art_top(&renderer,&career,&camera,0);unsigned plain=rects;assert(last_angle==0 && last_sx==1 && last_sy==1);
    for(unsigned kind=FB_FX_JUKE;kind<=FB_FX_INCOMPLETE;++kind){
        for(int side=-1;side<=1;side+=2){
            memset(m->fx,0,sizeof m->fx);m->fx_next=0;
            m->steps=2000;put_fx(m,kind,2,16,side); /* actor 2 (home) acts, 16 (away) is on the receiving end */
            m->actors[3].x=m->actors[2].x+4;m->actors[3].y=m->actors[2].y; /* a teammate close by */
            m->actors[4].x=m->actors[2].x+40;                                 /* one far away */
            bool moved=false,flashed=false,shook=false,popped=false;unsigned most=0;
            for(unsigned step=0;step<=200;++step){
                m->steps=2000+step;
                for(unsigned who=0;who<22;++who){
                    FootballFxPose p=football_live_fx_pose(m,who);
                    assert(isfinite(p.dx) && isfinite(p.dy) && isfinite(p.angle) && p.dx>-20 && p.dx<20 && p.dy>-24 && p.dy<8 && fabsf(p.angle)<1.6f && p.sx>.7f && p.sx<1.3f && p.sy>.7f && p.sy<1.3f);
                    moved|=p.dx!=0 || p.dy!=0 || p.angle!=0;
                    if(who==4 && kind==FB_FX_TOUCHDOWN)assert(p.dy==0); /* too far from the scorer to celebrate */
                    if(who>=5 && who!=16 && kind!=FB_FX_TOUCHDOWN)assert(p.dx==0 && p.dy==0 && p.angle==0); /* only the people involved move */
                }
                football_live_fx_shake(m,&sx,&sy);assert(isfinite(sx) && isfinite(sy) && fabsf(sx)<=8 && fabsf(sy)<=8);shook|=sx!=0 || sy!=0;
                float pop=football_live_fx_banner_scale(m);assert(pop>=1 && pop<=1.56f);popped|=pop>1;
                drawn=0;rects=0;football_live_art_top(&renderer,&career,&camera,0);
                assert(rects<plain+200); /* a bounded number of extra rectangles */
                flashed|=rects>plain;if(rects>plain+most)most=rects-plain;
            }
            assert(moved && flashed); /* every moment moves someone and draws something */
            if(most>worst)worst=most;
            if(kind==FB_FX_TOUCHDOWN)assert(shook && popped && most>30); /* confetti, flash */
            if(kind==FB_FX_SACK || kind==FB_FX_INTERCEPTION)assert(shook && popped);
            /* A moment that has not happened yet, or is long over, changes nothing. */
            m->steps=1999;{FootballFxPose p=football_live_fx_pose(m,2);assert(p.dx==0 && p.dy==0 && p.angle==0);}
            m->steps=2000+400;drawn=0;rects=0;football_live_art_top(&renderer,&career,&camera,0);
            if(kind!=FB_FX_TACKLE && kind!=FB_FX_SACK && kind!=FB_FX_DIVE)assert(football_live_fx_pose(m,2).dy==0);
        }
    }
    /* An incomplete pass: the ball hops twice where it came down, smaller each time, and then lies still; nothing else lifts it. */
    {
        memset(m->fx,0,sizeof m->fx);m->fx_next=0;assert(football_live_fx_ball_lift(m)==0);
        m->steps=2000;put_fx(m,FB_FX_INCOMPLETE,2,16,1);
        float peaks[2]={0,0};unsigned bounces=0;bool was_air=false;
        for(unsigned step=0;step<=60;++step){
            m->steps=2000+step;float lift=football_live_fx_ball_lift(m);assert(isfinite(lift) && lift>=0 && lift<=7.01f);
            if(step>=30)assert(lift<.001f);
            if(lift>.05f && !was_air){++bounces;}
            was_air=lift>.05f;
            if(bounces>=1 && bounces<=2 && lift>peaks[bounces-1])peaks[bounces-1]=lift;
        }
        assert(bounces==2 && peaks[0]>peaks[1] && peaks[1]>0);
        m->steps=1999;assert(football_live_fx_ball_lift(m)==0);m->steps=2005;
        football_live_fx_ball_lift(NULL);
        memset(m->fx,0,sizeof m->fx);m->fx_next=0;
    }
    /* Same moment, same picture: nothing depends on frame times. */
    memset(m->fx,0,sizeof m->fx);m->fx_next=0;m->steps=3000;put_fx(m,FB_FX_TOUCHDOWN,2,22,1);m->steps=3020;
    drawn=0;rects=0;football_live_art_top(&renderer,&career,&camera,0);unsigned first=rects;FootballFxPose a=football_live_fx_pose(m,3);
    drawn=0;rects=0;football_live_art_top(&renderer,&career,&camera,17);assert(rects==first);FootballFxPose b=football_live_fx_pose(m,3);assert(a.dy==b.dy && a.angle==b.angle && a.dy!=0);
    assert(!football_live_fx_pose(NULL,0).dy && football_live_fx_pose(m,22).dy==0);football_live_fx_shake(NULL,&sx,&sy);assert(sx==0 && sy==0);football_live_fx_shake(m,NULL,NULL);
    memset(m->fx,0,sizeof m->fx);m->phase=FB_LIVE_CALL;
    /* The playcall cards on the bottom screen: one classic window each with its name inside, the diagram within the card, and the yellow
     * frame (four rectangles) on the chosen one only. */
    {
        const float x=10,y=40,w=145,h=80;unsigned cards=0;
        for(unsigned kind=0;kind<3;++kind){
            unsigned count=kind==0?FB_PLAY_COUNT:kind==1?FB_DEF_COUNT:FB_SPECIAL_KICKOFF+1;
            for(unsigned id=0;id<count;++id)for(unsigned pick=0;pick<2;++pick)for(unsigned enabled=0;enabled<2;++enabled){
                if(kind!=2 && !enabled)continue;
                fake_begin(RR_BOTTOM);assert(ui_space(UI_PHYS_BOTTOM));capture=true;cap_x0=cap_y0=1e9f;cap_x1=cap_y1=-1e9f;const unsigned depth_rects=rects;
                if(kind==0)football_live_art_card(&renderer,(FootballPlayId)id,x,y,w,h,pick);
                else if(kind==1)football_live_art_defense_card(&renderer,(FootballDefenseId)id,x,y,w,h,pick);
                else football_live_art_special_card(&renderer,(FootballSpecial)id,id==FB_SPECIAL_FIELD_GOAL?"58 yd: out of range":"45 yd   62% to make it",x,y,w,h,pick,enabled);
                capture=false;
                assert(fake.window_count==1 && fake.windows[0].x==x && fake.windows[0].y==y && fake.windows[0].w==w && fake.windows[0].h==h);
                const unsigned frame=(pick && enabled)?4u:0u;
                assert(rects==depth_rects && fake.rect_count>frame && fake.text_count>=1); /* the diagram is classic-UI rectangles (depth 0), so a window over the card covers it */
                fake_check(); /* the name (and the detail) inside the window, clear of each other */
                for(unsigned r=frame;r<fake.rect_count;++r)assert(fake.rects[r].x>=x && fake.rects[r].y>=y && fake.rects[r].x+fake.rects[r].w<=x+w && fake.rects[r].y+fake.rects[r].h<=y+h); /* the diagram stays in the card */
                /* Film Study's READ tag sits in the card's bottom left corner (football_live_screen.c: 40 x 14, 6 px in and 24 px up from the
                 * bottom): no play's diagram, and no name, reaches into it. */
                if(kind==0)for(unsigned r=frame;r<fake.rect_count;++r){
                    const FakeRect *q=&fake.rects[r];
                    const bool apart=q->x+q->w<=x+6 || q->x>=x+6+40 || q->y+q->h<=y+h-24 || q->y>=y+h-24+14;
                    if(!apart)fprintf(stderr,"card %u: a diagram rectangle at %.0f,%.0f %.0fx%.0f is under the READ tag\n",id,q->x,q->y,q->w,q->h);
                    assert(apart);
                }
                if(kind==0)for(unsigned t=0;t<fake.text_count;++t)assert(fake.texts[t].box.y+fake.texts[t].box.h<=y+h-24+.01f);
                ++cards;
            }
        }
        assert(cards>40);
        football_live_art_card(NULL,FB_RUN_DRAW,x,y,w,h,false);football_live_art_card(&renderer,FB_PLAY_COUNT,x,y,w,h,false);football_live_art_defense_card(&renderer,FB_DEF_COUNT,x,y,w,h,false);
    }
    /* Route lines: the called paths show before the snap for the human's offense and nowhere else, and they leave with the snap. */
    {
        m->special=FB_SPECIAL_NONE;m->conversion=0;m->event=FB_EVENT_NONE;m->rules.offense=FB_HOME;m->los=40;m->run_side=1;memset(m->fx,0,sizeof m->fx);
        static const float lane[6]={26.67f,26.67f,8,15,40,47};
        for(unsigned r=0;r<6;++r){m->snap_x[r]=r?39:36;m->snap_y[r]=lane[r];m->actors[r].x=m->snap_x[r];m->actors[r].y=m->snap_y[r];}
        FootballCamera view={.x=42,.y=26.67f,.ready=true};
        unsigned shown_runs=0,shown_passes=0,most_lines=0;
        for(unsigned id=0;id<FB_PLAY_COUNT;++id){
            const FootballPlayDefinition *play=football_playbook_get((FootballPlayId)id);m->play=(FootballPlayId)id;
            unsigned frames[4]={0,0,0,0};
            for(unsigned how=0;how<4;++how){
                m->phase=how==3?FB_LIVE_SET:how==0?FB_LIVE_CALL:how==1?FB_LIVE_PLAY:FB_LIVE_DEAD;
                m->rules.offense=FB_HOME;
                drawn=0;line_rects=0;football_live_art_top(&renderer,&career,&view,0);frames[how]=line_rects;
            }
            assert(frames[0]==0 && frames[1]==0 && frames[2]==0); /* nothing once the ball is snapped, or before the play is set */
            assert(frames[3]>=8 && frames[3]<400);                  /* a handful of dots and end squares, a bounded number */
            if(frames[3]>most_lines)most_lines=frames[3];
            m->phase=FB_LIVE_SET;
            m->rules.offense=FB_AWAY;drawn=0;line_rects=0;football_live_art_top(&renderer,&career,&view,0);assert(line_rects==0); /* the CPU's offense keeps its plan */
            m->rules.offense=FB_HOME;m->special=FB_SPECIAL_PUNT;drawn=0;line_rects=0;football_live_art_top(&renderer,&career,&view,0);assert(line_rects==0);m->special=FB_SPECIAL_NONE;
            if(play->type==FB_PLAY_RUN)++shown_runs;else ++shown_passes;
        }
        assert(shown_runs==8 && shown_passes==FB_PLAY_COUNT-8);
        /* A run shows only the runner's path: a pass with five routes draws more than a run with one. */
        m->phase=FB_LIVE_SET;
        m->play=FB_RUN_INSIDE_ZONE;drawn=0;line_rects=0;football_live_art_top(&renderer,&career,&view,0);unsigned run_lines=line_rects;
        m->play=FB_PASS_VERTICALS;drawn=0;line_rects=0;football_live_art_top(&renderer,&career,&view,0);assert(line_rects>run_lines);
        m->phase=FB_LIVE_CALL;
        printf("route lines: at most %u rectangles in a frame\n",most_lines);
    }
    assert(!old_hud_rects && !gold_not_number); /* in every frame of this whole test: no navy or old gold in the HUD, gold only on numbers */
    printf("motion: at most %u extra rectangles in a frame (a plain frame is %u)\n",worst,plain);
    puts("football live art: native-left front sprites, running directions and retreating QB receiver-facing submission passed");
}

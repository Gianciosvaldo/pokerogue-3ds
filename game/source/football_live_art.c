#include "football_live_art.h"
#include "football_live_fx.h"
#include "football_stadium.h"
#include "football_goal.h"
#include "football_menu.h"
#include "football_live_systems.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
/* Text at a depth: the HUD and the banners sit in front of everything (.9), the yard numbers are painted on the turf, under the players and
 * under any banner or window drawn over the field. */
static void label_at(FootballRenderer *r,const char *s,float x,float y,float z,float scale,u32 color)
{
    C2D_Text t;C2D_TextParse(&t,r->text,s);C2D_TextOptimize(&t);C2D_DrawText(&t,C2D_WithColor,x,y,z,scale,scale,color);
}
static void label(FootballRenderer *r,const char *s,float x,float y,float scale,u32 color){label_at(r,s,x,y,.9f,scale,color);}
/* The match's boxes and words in the look of the game's windows (lorenzo 2026-12-21: the navy and gold did not match PokeRogue): a dark outline, a light edge, a thin dark line and
 * a grey fill, the colours of the window skin as the Pokedex shows it; the words are white and only the numbers are the game's pale gold. The match draws with citro2d at depths
 * and the game's own window widget draws at depth 0, which would sit behind the field, so these are plain rectangles. */
#define HUD_OUTLINE C2D_Color32(24,24,24,255)
#define HUD_EDGE C2D_Color32(178,178,178,255)
#define HUD_LINE C2D_Color32(48,48,48,255)
#define HUD_FILL C2D_Color32(65,65,65,255)
#define HUD_WHITE C2D_Color32(248,248,248,255)
#define HUD_GOLD C2D_Color32(232,232,168,255)
#define SCOREBOARD_TEXT_W 368.0f /* the scoreboard's window is 400 wide with a 4 px border and 12 px of room each side */
#define FIELD_NUMBER_Z .045f
#define BASE_HELPED C2D_Color32(86,226,110,240)
#define BASE_HURT C2D_Color32(238,70,70,240)
static float bound(float x,float a,float b){return x<a?a:x>b?b:x;}
static void rect(float x,float y,float w,float h,float z,u32 color)
{
    float right=fminf(400,x+w),bottom=fminf(240,y+h);x=fmaxf(x,0);y=fmaxf(y,44);
    if(right>x && bottom>y)C2D_DrawRectSolid(x,y,z,right-x,bottom-y,color);
}
/* A window of the game's look at depths z .. z+.003 (a box inside the field is cut to it like everything else; the scoreboard, which sits above it, is not). The corners are
 * cut by a pixel, as the game's own windows are. */
static void hud_rect(bool clip,float x,float y,float w,float h,float z,u32 color)
{
    if(clip)rect(x,y,w,h,z,color);else C2D_DrawRectSolid(x,y,z,w,h,color);
}
static void hud_window(bool clip,float x,float y,float w,float h,float z)
{
    hud_rect(clip,x+1,y,w-2,h,z,HUD_OUTLINE);hud_rect(clip,x,y+1,w,h-2,z,HUD_OUTLINE);
    hud_rect(clip,x+1,y+1,w-2,h-2,z+.001f,HUD_EDGE);
    hud_rect(clip,x+3,y+3,w-6,h-6,z+.002f,HUD_LINE);
    hud_rect(clip,x+4,y+4,w-8,h-8,z+.003f,HUD_FILL);
}
/* The same for a small label: three rectangles, a 1 px edge. */
static void hud_chip(float x,float y,float w,float h,float z)
{
    rect(x,y,w,h,z,HUD_OUTLINE);rect(x+1,y+1,w-2,h-2,z+.001f,HUD_EDGE);rect(x+2,y+2,w-4,h-4,z+.002f,HUD_FILL);
}
/* A line of words with its numbers in gold: it is drawn in pieces, each in its own colour, one after the other. A number is digits (with a sign in front, and a ':' or '.' inside:
 * 2:00, +0.35); "1/13" is the number 1, a slash and the number 13. Spaces at the ends of a piece are not drawn but counted, so the gaps do not depend on how a font measures them. */
static bool number_at(const char *p){return (*p>='0' && *p<='9') || ((*p=='+' || *p=='-') && p[1]>='0' && p[1]<='9');}
static bool number_char(char c){return (c>='0' && c<='9') || c==':' || c=='.';}
static float space_width(FootballRenderer *r)
{
    static float width;
    if(width<=0){
        C2D_Text tight,gap;float wt=0,wg=0,h;
        C2D_TextParse(&tight,r->text,"aa");C2D_TextGetDimensions(&tight,1,1,&wt,&h);
        C2D_TextParse(&gap,r->text,"a a");C2D_TextGetDimensions(&gap,1,1,&wg,&h);
        width=wg-wt;if(width<=0)width=9; /* a fraction of the 30 px letter, if the font could not say */
    }
    return width;
}
/* One piece at x: returns how far the line has moved on (nothing is drawn when `draw` is false: it is only measured). */
static float run_at(FootballRenderer *r,const char *s,size_t n,float x,float y,float scale,u32 color,bool draw)
{
    const float space=space_width(r)*scale;
    size_t a=0,b=n;while(a<b && s[a]==' ')++a;while(b>a && s[b-1]==' ')--b;
    float w=0,h=0;
    if(b>a){
        char piece[56];const size_t len=b-a<sizeof piece-1?b-a:sizeof piece-1;memcpy(piece,s+a,len);piece[len]=0;
        C2D_Text t;C2D_TextParse(&t,r->text,piece);C2D_TextOptimize(&t);C2D_TextGetDimensions(&t,scale,scale,&w,&h);
        if(draw)C2D_DrawText(&t,C2D_WithColor,x+(float)a*space,y,.9f,scale,scale,color);
    }
    return (float)a*space+w+(float)(n-b)*space;
}
static float label_runs_at(FootballRenderer *r,const char *s,float x,float y,float scale,bool draw)
{
    const float from=x;
    while(*s){
        const char *e=s;const bool number=number_at(s);
        if(number){++e;while(number_char(*e))++e;}else while(*e && !number_at(e))++e;
        x+=run_at(r,s,(size_t)(e-s),x,y,scale,number?HUD_GOLD:HUD_WHITE,draw);
        s=e;
    }
    return x-from;
}
static void label_runs(FootballRenderer *r,const char *s,float x,float y,float scale){label_runs_at(r,s,x,y,scale,true);}
/* One line in the middle of the scoreboard's window, as large as fits (.6 at most): its width is measured first, so it is centred whatever the font makes of it. */
static void scoreboard_message(FootballRenderer *r,const char *s)
{
    float scale=.6f;
    const float width=label_runs_at(r,s,0,0,scale,false);
    if(width>SCOREBOARD_TEXT_W)scale*=SCOREBOARD_TEXT_W/width;
    const float shown=label_runs_at(r,s,0,0,scale,false);
    label_runs(r,s,200-shown/2,(44-30*scale)/2,scale);
}
static void world(const FootballCamera *c,float x,float y,float w,float h,float z,u32 color)
{
    rect(football_camera_x(c,x),football_camera_y(c,y),w*FB_CAMERA_SCALE,h*FB_CAMERA_SCALE*FB_CAMERA_SQUASH,z,color);
}
/* Before the snap the human's offense sees where each eligible player is called to go: a dotted line from his spot along his route, a
 * square where he stops and a few fainter dots when he runs on, the primary read (the one the play card shows) in gold. A run shows the
 * runner's way to the handoff and on along the called path. They are gone the moment the ball is snapped. Under the players, over the
 * turf; dots off the screen are skipped so the cost stays a few dozen rectangles. */
static void route_lines(const FootballLive *m,const FootballCamera *cam)
{
    if(m->phase!=FB_LIVE_SET || m->rules.offense!=FB_HOME)return; /* a kick has no line: football_live_route_line answers 0 */
    const FootballPlayDefinition *p=football_playbook_get(m->play);if(!p)return;
    unsigned read=football_playbook_primary_receiver(p),primary=p->type==FB_PLAY_PASS?(read==4?1:read+2):football_playbook_runner(p);
    for(unsigned pass=0;pass<2;++pass)for(unsigned rank=1;rank<=5;++rank){
        if((rank==primary)!=(pass==1))continue; /* the gold line last, so it stays on top where two cross */
        float x[8],y[8];bool settles;unsigned n=football_live_route_line(m,rank,x,y,8,&settles);
        if(n<2)continue;
        u32 color=rank==primary?C2D_Color32(255,210,63,255):C2D_Color32(238,244,234,230),faint=rank==primary?C2D_Color32(255,210,63,120):C2D_Color32(238,244,234,110);
        for(unsigned k=1;k<n;++k){
            float sx=x[k]-x[k-1],sy=y[k]-y[k-1],len=hypotf(sx,sy);if(len<.01f)continue;
            sx/=len;sy/=len;
            for(unsigned d=0;d<(unsigned)ceilf(len/1.1f);++d){float t=(float)d*1.1f;
                float px=football_camera_x(cam,x[k-1]+sx*t),py=football_camera_y(cam,y[k-1]+sy*t);
                if(px>-4 && px<404 && py>40 && py<244)rect(px-1.5f,py-1.5f,3,3,.06f,color);
            }
        }
        float ex=football_camera_x(cam,x[n-1]),ey=football_camera_y(cam,y[n-1]);
        /* A player who does not settle runs straight on upfield past his last point (home attacks toward +x). */
        if(!settles)for(unsigned d=1;d<=3;++d){
            float px=football_camera_x(cam,x[n-1]+1.1f*d),py=ey;
            if(px>-4 && px<404 && py>40 && py<244)rect(px-1.5f,py-1.5f,3,3,.06f,faint);
        }
        if(ex>-4 && ex<404 && ey>40 && ey<244)rect(ex-3,ey-3,6,6,.065f,color);
    }
}
/* The line shown over the field while the ball is dead. */
static bool banner(const FootballLive *m,char *out,size_t size)
{
    if((m->phase!=FB_LIVE_DEAD && m->phase!=FB_LIVE_END) || m->event==FB_EVENT_NONE)return false;
    switch(m->event){
    case FB_EVENT_TOUCHDOWN:snprintf(out,size,"TOUCHDOWN!");break;
    case FB_EVENT_INTERCEPTION:if(m->return_yards>0)snprintf(out,size,"INTERCEPTION!   RETURN %d",(int)m->return_yards);else snprintf(out,size,"INTERCEPTION!");break;
    case FB_EVENT_SACK:snprintf(out,size,"SACK!");break;
    case FB_EVENT_FUMBLE:snprintf(out,size,"FUMBLE!");break;
    case FB_EVENT_SAFETY:snprintf(out,size,"SAFETY");break;
    case FB_EVENT_PUNT:
        if(m->return_yards>0)snprintf(out,size,"PUNT  %d YDS   RETURN %d",(int)m->kick_yards,(int)m->return_yards);
        else snprintf(out,size,"PUNT  %d YDS",(int)m->kick_yards);
        break;
    case FB_EVENT_KICKOFF:
        if(m->return_yards>0)snprintf(out,size,"KICKOFF  %d YDS   RETURN %d",(int)m->kick_yards,(int)m->return_yards);
        else snprintf(out,size,"KICKOFF  %d YDS",(int)m->kick_yards);
        break;
    case FB_EVENT_FAIR_CATCH:snprintf(out,size,"FAIR CATCH");break;
    case FB_EVENT_TOUCHBACK:snprintf(out,size,"TOUCHBACK");break;
    case FB_EVENT_OUT_OF_BOUNDS:snprintf(out,size,"OUT OF BOUNDS");break;
    case FB_EVENT_MUFF:snprintf(out,size,"MUFFED CATCH!");break;
    case FB_EVENT_BLOCKED:snprintf(out,size,"BLOCKED!");break;
    case FB_EVENT_FIELD_GOAL:snprintf(out,size,"FIELD GOAL  %d YDS",(int)m->kick_yards);break;
    case FB_EVENT_FIELD_GOAL_MISSED:snprintf(out,size,"NO GOOD");break;
    case FB_EVENT_EXTRA_POINT:snprintf(out,size,"EXTRA POINT IS GOOD");break;
    case FB_EVENT_EXTRA_POINT_MISSED:snprintf(out,size,"EXTRA POINT NO GOOD");break;
    case FB_EVENT_TWO_POINT:snprintf(out,size,"TWO-POINT CONVERSION GOOD");break;
    case FB_EVENT_TWO_POINT_FAILED:snprintf(out,size,"TWO-POINT TRY STOPPED");break;
    default:return false;
    }
    return true;
}
/* The four big moments keep a banner over the field (it pops in, with the confetti and the shake); every other dead-ball line is plain information and, like a summon, takes the
 * scoreboard's place for a moment instead of floating (lorenzo 2026-12-22: "dont need a floating window and could substitute the scoreboard"). */
static bool big_moment(const FootballLive *m)
{
    return m->event==FB_EVENT_TOUCHDOWN || m->event==FB_EVENT_INTERCEPTION || m->event==FB_EVENT_SACK || m->event==FB_EVENT_FUMBLE;
}
/* The short names of the conditions in force, for the scoreboard's second line ("RAIN + GRASSY"). */
static void field_tag(unsigned weather_in_force,unsigned terrain_in_force,char *out,size_t size)
{
    static const char *const weather[FB_WEATHER_COUNT]={[FB_WEATHER_SUN]="SUN",[FB_WEATHER_RAIN]="RAIN",[FB_WEATHER_SAND]="SAND",[FB_WEATHER_SNOW]="SNOW",[FB_WEATHER_WINDS]="WINDS"};
    static const char *const terrain[FB_TERRAIN_COUNT]={[FB_TERRAIN_ELECTRIC]="ELECTRIC",[FB_TERRAIN_GRASSY]="GRASSY",[FB_TERRAIN_MISTY]="MISTY",[FB_TERRAIN_PSYCHIC]="PSYCHIC"};
    const char *w=weather_in_force<FB_WEATHER_COUNT?weather[weather_in_force]:NULL,*t=terrain_in_force<FB_TERRAIN_COUNT?terrain[terrain_in_force]:NULL;
    if(w && t)snprintf(out,size,"%s + %s",w,t);else snprintf(out,size,"%s",w?w:t?t:"");
}
/* ---- Weather and terrain over the field, in plain rectangles (nothing is drawn from art): a tint of the field's hue, and a few small things moving
 * through it, none more than WEATHER_PARTICLES of a kind. They move with the animation clock, so they go on while a message is up. ---- */
enum { WEATHER_PARTICLES=36,TERRAIN_PARTICLES=14 };
static uint32_t scramble(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;}
static float wrapped(float v,float lo,float hi){const float span=hi-lo;v=fmodf(v-lo,span);if(v<0)v+=span;return lo+v;}
/* `count` things of w x h px, each placed by its number and moving at about (vx, vy) px a second after `seconds`; sway makes them wander sideways, blink makes them flicker. */
static void drift(unsigned count,unsigned salt,float vx,float vy,float w,float h,u32 color,float seconds,float sway,bool blink)
{
    for(unsigned i=0;i<count;++i){
        const uint32_t k=scramble(salt*7919u+i*104729u+1u);
        const float speed=.75f+(float)((k>>24)&15)/30.0f; /* a quarter slower to a quarter faster */
        float x=wrapped((float)(k%420u)+vx*speed*seconds,-10,410),y=wrapped(44+(float)((k>>9)%196u)+vy*speed*seconds,44,240);
        x+=sway*sinf(seconds*1.7f+(float)i);
        if(blink && (((unsigned)(seconds*9+(float)((k>>4)&7)))&3)==0)continue;
        rect(x,y,w,h,.46f,color);
    }
}
static void tint(unsigned r,unsigned g,unsigned b,unsigned a){rect(0,44,400,196,.44f,C2D_Color32(r,g,b,a));}
/* A terrain is on the GROUND (lorenzo 2026-12-20: over the Pokemon it read as weather): its colour is laid over the turf under everything that stands on it (the
 * field's lines and numbers are .04 and up, the players' bases .10, so the LOS, the first-down line and what each condition does to a player stay readable),
 * and its specks stay on the pitch. Weather stays over everything.
 * It is SUBMITTED right after the stadium, before anything of a greater depth (lorenzo 2026-12-22): citro2d tests depth, and a rectangle drawn later at a lower depth than
 * one already drawn is not shown where that one is, transparent corners and all. Drawn after the players it showed as a plain square around each sprite, and drawn after the
 * weather's tint (.44, over the whole window) it was gone as soon as a weather was in force. */
#define TERRAIN_TINT_Z .035f
#define TERRAIN_SPECK_Z .0355f
typedef struct { float x0,y0,x1,y1; } Pitch;
/* The pitch as the screen shows it now: the 100 yards between the goal lines (the end zones keep their own colours: lorenzo 2026-12-22) by 53.3, cut to the window below the
 * scoreboard. */
static Pitch pitch_on_screen(const FootballCamera *cam)
{
    Pitch p={football_camera_x(cam,10),football_camera_y(cam,0),football_camera_x(cam,110),football_camera_y(cam,53.333f)};
    if(p.x0<0)p.x0=0;
    if(p.y0<44)p.y0=44;
    if(p.x1>400)p.x1=400;
    if(p.y1>240)p.y1=240;
    return p;
}
static void ground_tint(const Pitch *p,unsigned r,unsigned g,unsigned b,unsigned a){if(p->x1>p->x0 && p->y1>p->y0)rect(p->x0,p->y0,p->x1-p->x0,p->y1-p->y0,TERRAIN_TINT_Z,C2D_Color32(r,g,b,a));}
/* drift(), over the pitch only and on the ground. */
static void ground_specks(const Pitch *p,unsigned count,unsigned salt,float vx,float vy,float w,float h,u32 color,float seconds,float sway,bool blink)
{
    const float width=p->x1-p->x0,height=p->y1-p->y0;
    if(width<w+2 || height<h+2)return;
    for(unsigned i=0;i<count;++i){
        const uint32_t k=scramble(salt*7919u+i*104729u+1u);
        const float speed=.75f+(float)((k>>24)&15)/30.0f;
        float x=wrapped(p->x0+(float)(k%(unsigned)width)+vx*speed*seconds,p->x0,p->x1-w),y=wrapped(p->y0+(float)((k>>9)%(unsigned)height)+vy*speed*seconds,p->y0,p->y1-h);
        x+=sway*sinf(seconds*1.7f+(float)i);
        if(x<p->x0)x=p->x0;
        if(x>p->x1-w)x=p->x1-w;
        if(blink && (((unsigned)(seconds*9+(float)((k>>4)&7)))&3)==0)continue;
        rect(x,y,w,h,TERRAIN_SPECK_Z,color);
    }
}
/* The terrain on the turf (see TERRAIN_TINT_Z for why it is drawn this early). */
static void terrain_on_ground(const FootballRenderer *r,const FootballCamera *cam,unsigned ms)
{
    const float t=(float)(ms%100000u)*.001f;
    const Pitch pitch=pitch_on_screen(cam);
    switch(r->terrain){
    case FB_TERRAIN_ELECTRIC:ground_tint(&pitch,255,230,40,110);ground_specks(&pitch,TERRAIN_PARTICLES,5,30,-20,2,2,C2D_Color32(255,250,150,240),t,3,true);break;
    case FB_TERRAIN_GRASSY:ground_tint(&pitch,70,210,80,70);ground_specks(&pitch,TERRAIN_PARTICLES,6,18,-26,3,2,C2D_Color32(170,245,130,230),t,5,false);break;
    /* Misty is pink: a pale pink over green turf only greys it into fog, so the tint is a strong rose (it reads over the stripes) with hot-pink specks. */
    case FB_TERRAIN_MISTY:ground_tint(&pitch,255,90,180,150);ground_specks(&pitch,TERRAIN_PARTICLES*2/3,7,14,-6,3,3,C2D_Color32(255,70,165,235),t,4,true);break;
    case FB_TERRAIN_PSYCHIC:ground_tint(&pitch,200,60,240,140);ground_specks(&pitch,TERRAIN_PARTICLES,8,6,-30,2,2,C2D_Color32(235,190,255,225),t,4,false);break;
    default:break;
    }
}
/* The weather over everything, the lightning and what it did to a player. */
static void field_effects(FootballRenderer *r,const FootballLive *m,const FootballCamera *cam,unsigned ms)
{
    const float t=(float)(ms%100000u)*.001f;
    switch(r->weather){
    case FB_WEATHER_SUN:
        tint(255,200,90,34);
        rect(280,44,120,70,.45f,C2D_Color32(255,240,170,26));rect(320,44,80,46,.45f,C2D_Color32(255,240,170,30));rect(352,44,48,26,.45f,C2D_Color32(255,250,200,40));
        break;
    case FB_WEATHER_RAIN:tint(30,50,90,70);drift(WEATHER_PARTICLES,1,-40,520,2,6,C2D_Color32(150,190,255,170),t,0,false);break;
    case FB_WEATHER_SAND:tint(200,150,80,64);drift(WEATHER_PARTICLES-6,2,420,40,3,1,C2D_Color32(235,200,140,200),t,0,false);break;
    case FB_WEATHER_SNOW:tint(190,210,240,40);drift(WEATHER_PARTICLES,3,10,48,2,2,C2D_Color32(250,252,255,230),t,6,false);break;
    case FB_WEATHER_WINDS:tint(160,170,185,26);drift(WEATHER_PARTICLES/2,4,-560,18,15,1,C2D_Color32(230,235,240,150),t,0,false);break;
    default:break;
    }
    /* Lightning: the strike's flash over the whole field, a bolt down to the player it hit, and what it did to him for the rest of the play. */
    if(r->flash>0 && m->zap_actor<22){
        const FootballLiveActor *a=&m->actors[m->zap_actor];const float x=football_camera_x(cam,a->x),y=football_camera_y(cam,a->y)-6;
        rect(0,44,400,196,.55f,C2D_Color32(255,255,255,(unsigned)(190*(r->flash>1?1:r->flash))));
        const u32 bolt=C2D_Color32(255,252,200,255);
        static const float zig[5]={0,9,-7,6,0};
        float cx=x,top=44,step=(y-44)/5;if(step<6)step=6;
        for(unsigned i=0;i<5;++i){
            const float nx=x+zig[i];
            rect(fminf(cx,nx),top,fabsf(nx-cx)+3,3,.56f,bolt);rect(nx,top,3,step,.56f,bolt);
            cx=nx;top+=step;
        }
    }
    for(unsigned i=0;i<22;++i){
        const FootballLiveActor *a=&m->actors[i];if(!a->zap)continue;
        const float x=football_camera_x(cam,a->x),y=football_camera_y(cam,a->y)-36;
        const char *word=a->zap==2?"OVERCHARGED":"PARALYZED";
        const float width=(float)strlen(word)*5.7f;
        hud_chip(x-width/2-4,y-1,width+8,11,.7f);
        label_at(r,word,x-width/2,y-2,.72f,.35f,a->zap==2?C2D_Color32(90,230,255,255):C2D_Color32(250,215,60,255));
    }
}
void football_live_art_top(FootballRenderer *r,const FootballCareer *c,const FootballCamera *camera,unsigned ms)
{
    if(!r || !r->text || !c || !camera)return;
    C2D_TextBufClear(r->text);
    /* A hit, a turnover or a touchdown shakes the whole field for a moment (the scoreboard stays put). */
    float shake_x,shake_y;football_live_fx_shake(&c->live,&shake_x,&shake_y);
    FootballCamera shaken=*camera;shaken.x+=shake_x/FB_CAMERA_SCALE;shaken.y+=shake_y/(FB_CAMERA_SCALE*FB_CAMERA_SQUASH);
    const FootballCamera *cam=&shaken;
    u32 white=C2D_Color32(238,244,234,255),gold=C2D_Color32(255,210,63,255); /* the field's own white and gold: the lines, the first down, the route dots */
    rect(0,44,400,196,0,HUD_OUTLINE); /* what shows where the stadium draws nothing */
    /* The turf, the end zones, the stands and the crowd (football_stadium.c); the crowd is on its feet for a touchdown or a pick. */
    const FootballLive *m=&c->live;
    bool cheering=false;
    for(unsigned i=0;i<FB_FX_COUNT;++i){const FootballFx *f=&m->fx[i];
        if((f->kind==FB_FX_TOUCHDOWN || f->kind==FB_FX_INTERCEPTION) && m->steps>=f->step && (float)(m->steps-f->step)*FB_LIVE_STEP<(f->kind==FB_FX_TOUCHDOWN?2.4f:1.2f))cheering=true;}
    football_stadium_draw(cam,c->round,m->steps,cheering);
    terrain_on_ground(r,cam,ms); /* before anything of a greater depth, or it is hidden where that was drawn */
    for(unsigned yard=10;yard<=110;yard+=5){
        world(cam,(float)yard,0,.12f,53.333f,.04f,white);
        if(yard%10==0 && yard>10 && yard<110){
            char n[8];unsigned display=yard<=60?yard-10:110-yard;snprintf(n,sizeof n,"%u",display);
            float px=football_camera_x(cam,(float)yard)-8;
            float py=football_camera_y(cam,8);if(px>=0 && px<380 && py>50 && py<220)label_at(r,n,px,py,FIELD_NUMBER_Z,.48f,white);
            py=football_camera_y(cam,44);if(px>=0 && px<380 && py>50 && py<220)label_at(r,n,px,py,FIELD_NUMBER_Z,.48f,white);
        }
    }
    for(unsigned yard=11;yard<110;++yard)for(unsigned hash=0;hash<2;++hash)world(cam,(float)yard,hash?29.75f:23.58f,.12f,.5f,.04f,white);
    world(cam,0,0,120,.18f,.05f,white);world(cam,0,53.15f,120,.18f,.05f,white);
    float dir=m->rules.offense==FB_HOME?1:-1;
    world(cam,m->los,0,.18f,53.333f,.05f,C2D_Color32(74,163,255,255));
    float first=m->rules.offense==FB_HOME?10+m->rules.first_down_at:110-m->rules.first_down_at;
    if(!m->special && !m->turnover)world(cam,first,0,.18f,53.333f,.05f,gold); /* nobody is going for a first down on a run-back */
    route_lines(m,cam);
    unsigned order[22];for(unsigned i=0;i<22;++i){order[i]=i;for(unsigned j=i;j>0 && m->actors[order[j]].y<m->actors[order[j-1]].y;--j){unsigned t=order[j];order[j]=order[j-1];order[j-1]=t;}}
    for(unsigned rank=0;rank<22;++rank){unsigned i=order[rank];const FootballLiveActor *a=&m->actors[i];
        float x=football_camera_x(cam,a->x),y=football_camera_y(cam,a->y);
        if(x< -18 || x>418 || y<50 || y>242)continue;
        bool selected=i==m->controlled;
        u32 team=C2D_Color32(a->home?76:232,a->home?201:53,a->home?240:74,255);
        FootballFxPose pose=football_live_fx_pose(m,i);
        float lift=pose.dy<0?-pose.dy:0,shadow=20-lift*.7f;
        /* A player's base is the turf's shadow, and the colour of the weather's or the terrain's effect on him before the snap (football_weather_actor_trend): green helped, red hurt, a little larger so it reads. */
        if(r->base[i]!=0)rect(x-shadow/2-2,y+7,shadow+4,6,.10f,r->base[i]>0?BASE_HELPED:BASE_HURT);
        else rect(x-shadow/2,y+8,shadow,4,.10f,C2D_Color32(15,50,23,220));
        if(selected){rect(x-16,y+10,32,3,.11f,gold);rect(x-16,y-17,3,29,.11f,gold);rect(x+13,y-17,3,29,.11f,gold);}
        const rr_frame *frame=football_render_front_frame(r,i,ms);
        float scale=frame && frame->src_w>0 && frame->src_h>0?fminf(38.0f/frame->src_w,38.0f/frame->src_h):1;
        /* Adversary front sheets natively face LEFT; flip them to face right. */
        if(!football_render_draw_sprite_pose(frame,x+pose.dx,y-6+pose.dy,scale,!football_live_faces_left(m,i),pose.sx,pose.sy,pose.angle))rect(x+pose.dx-9,y+pose.dy-15,18,25,.2f,team);
        rect(x+pose.dx-7,y+13,14,3,.3f,team);
    }
    football_live_fx_draw(r,c,cam);
    /* Receivers keep their numbered targets even when outside the closer view. */
    if(m->rules.offense==FB_HOME && !m->caught && !m->special && m->phase!=FB_LIVE_DEAD && m->phase!=FB_LIVE_END){static const unsigned targets[5]={2,3,4,5,1};
        for(unsigned i=0;i<5;++i){const FootballLiveActor *a=&m->actors[targets[i]];float x=bound(football_camera_x(cam,a->x),12,382),y=bound(football_camera_y(cam,a->y)-34,50,217);char n[3];snprintf(n,sizeof n,"%u",i+1);hud_chip(x-7,y,18,19,.7f);label(r,n,x-3,y,.5f,HUD_GOLD);}
    }
    float bx=football_camera_x(cam,m->ball_x),by=football_camera_y(cam,m->ball_y)-m->ball_z*FB_BALL_LIFT_PX-football_live_fx_ball_lift(m);
    rect(bx-4,by-4,9,5,.6f,C2D_Color32(154,85,36,255));rect(bx-1,by-3,3,2,.61f,white);
    if((m->special==FB_SPECIAL_PUNT || m->special==FB_SPECIAL_KICKOFF) && m->stage==FB_STAGE_FLIGHT){
        /* Where the kick comes down, for the returner and for the coverage. */
        world(cam,m->to_x-1.4f,m->to_y-.6f,2.8f,1.2f,.07f,C2D_Color32(255,210,63,200));
        world(cam,m->to_x-.6f,m->to_y-1.4f,1.2f,2.8f,.07f,C2D_Color32(255,210,63,200));
        if(m->kick_side==FB_AWAY && m->special==FB_SPECIAL_PUNT){hud_chip(132,214,104,19,.7f);label(r,"A: FAIR CATCH",138,217,.45f,HUD_WHITE);}
    }
    field_effects(r,m,cam,ms);
    char line[40];
    const bool has_banner=banner(m,line,sizeof line);
    if(has_banner && big_moment(m)){
        float pop=football_live_fx_banner_scale(m),width=(float)strlen(line)*13*pop,top=70-18*pop; /* high up, so the players it is about stay in view */
        hud_window(true,200-width/2-14,top,width+28,36*pop,.85f);
        label_runs(r,line,200-width/2,top+5*pop,.8f*pop);
        /* Whoever made the play earns species candy for it. */
        unsigned candy=0,member=22;
        for(unsigned i=0;i<m->credit_count && i<4;++i)if(m->credits[i].side==FB_HOME){candy+=football_credit_candy(m->credits[i].kind);member=m->credits[i].member;}
        if(candy && member<22){
            /* Points are steps of the species' candy bar: a legendary earns a sliver of a candy, a common Pokemon one or more. */
            const unsigned milli=football_live_art_candy_milli(c,member,candy);
            char name[24],amount[32];snprintf(name,sizeof name,"%.14s",football_live_art_species(c->roster.mon[member].b.species));
            snprintf(amount,sizeof amount,"+%u.%02u CANDY",milli/1000,milli%1000/10);
            float gw=(float)(strlen(name)+2+strlen(amount))*7.5f,gy=top+36*pop+4,gx=200-gw/2;
            hud_window(true,gx-10,gy,gw+20,24,.85f);
            gx+=run_at(r,name,strlen(name),gx,gy+5,.45f,HUD_WHITE,true); /* the name is a name, even if it ends in a digit: only the amount is in gold */
            gx+=run_at(r,"  ",2,gx,gy+5,.45f,HUD_WHITE,true);
            label_runs(r,amount,gx,gy+5,.45f);
        }
    }
    hud_window(false,0,0,400,44,.8f);
    const char *message=r->message && r->message[0]?r->message:has_banner && !big_moment(m)?line:NULL; /* a summon, or a plain result, stands in for the score */
    if(message){scoreboard_message(r,message);return;}
    char score[72],situation[72];unsigned seconds=m->rules.seconds_left;
    if(m->phase==FB_LIVE_PLAY && m->rules.quarter<5)seconds=seconds>(unsigned)m->elapsed?seconds-(unsigned)m->elapsed:0;
    snprintf(score,sizeof score,"HOME %02u   AWAY %02u     Q%u  %u:%02u",m->rules.score[0],m->rules.score[1],m->rules.quarter,seconds/60,seconds%60);
    if(m->special)snprintf(situation,sizeof situation,"ROUND %u/%u   %s",c->round,(unsigned)FB_CAREER_ROUNDS,football_live_art_special_name(m->special));
    else if(m->conversion)snprintf(situation,sizeof situation,"ROUND %u/%u   %s",c->round,(unsigned)FB_CAREER_ROUNDS,m->conversion==1?"TRY AFTER TOUCHDOWN":"TWO-POINT TRY");
    else snprintf(situation,sizeof situation,"ROUND %u/%u   %s  DOWN %u / %u YD",c->round,(unsigned)FB_CAREER_ROUNDS,dir>0?">>>":"<<<",m->rules.down,football_rules_distance(&m->rules));
    label_runs(r,score,12,4,.53f);label_runs(r,situation,12,24,.40f);
    char tag[32];field_tag(r->weather,r->terrain,tag,sizeof tag); /* the weather and terrain in force, at the right of the situation line */
    if(tag[0])label(r,tag,392-(float)strlen(tag)*6.5f,24,.40f,HUD_WHITE);
}
/* The cards of the playcall are classic windows with the emerald font: the window is the card, a yellow frame marks the one chosen, and
 * the diagram is drawn over it in plain rectangles. */
/* The cards below are on the bottom screen, drawn with the classic UI's own rectangles (depth 0, in drawing order), so a window pushed over
 * them, like the pause menu, covers them: a rectangle drawn with a depth of its own would show through it. */
void football_live_art_card(FootballRenderer *r,FootballPlayId id,float x,float y,float w,float h,bool selected)
{
    const FootballPlayDefinition *p=football_playbook_get(id);if(!p || !r)return;
    rr_color gold=RR_RGBA(255,210,63,255),white=RR_RGBA(246,246,242,255);
    football_menu_panel(x,y,w,h);if(selected)football_menu_select(x,y,w,h);
    football_menu_text(selected?TS_SUMMARY_GOLD:TS_WINDOW,FM_PX_BODY,x+10,y+8,w-20,p->name);
    for(unsigned i=0;i<5;++i)rr_rect(x+w*.5f-12+i*6,y+36,4,4,white);
    unsigned read=football_playbook_primary_receiver(p),rank=read==4?1:read+2;
    FootballRouteView path=p->type==FB_PLAY_PASS?football_playbook_receiver_path(p,rank):(FootballRouteView){p->route,p->route_count};
    float depth=1,back=0,lateral=1;for(unsigned i=0;i<path.count;++i){depth=fmaxf(depth,path.point[i].x);back=fminf(back,path.point[i].x);lateral=fmaxf(lateral,fabsf(path.point[i].y));}
    float scale_x=(h-46)/(depth-back),scale_y=fminf(2,(w*.4f)/lateral);
    float origin_y=y+h-12+back*scale_x;
    float last_x=x+w*.5f,last_y=origin_y;
    rr_rect(last_x-2,last_y-2,5,5,gold);
    for(unsigned i=0;i<18;++i){FootballRoutePoint point=football_playbook_sample_path(path,i/17.0f);float px=x+w*.5f+point.y*scale_y,py=origin_y-point.x*scale_x;
        rr_rect(px,py,3,3,gold);last_x=px;last_y=py;}
    rr_rect(last_x-2,last_y-3,7,3,gold);
}

const char *football_live_art_special_name(FootballSpecial kind)
{
    return kind==FB_SPECIAL_PUNT?"PUNT":kind==FB_SPECIAL_FIELD_GOAL?"FIELD GOAL":kind==FB_SPECIAL_EXTRA_POINT?"EXTRA POINT":kind==FB_SPECIAL_KICKOFF?"KICKOFF":"GO FOR TWO";
}
void football_live_art_special_card(FootballRenderer *r,FootballSpecial kind,const char *detail,float x,float y,float w,float h,bool selected,bool enabled)
{
    if(!r)return;
    rr_color gold=RR_RGBA(255,210,63,255),white=RR_RGBA(246,246,242,255),dim=RR_RGBA(84,84,96,255);
    football_menu_panel(x,y,w,h);if(selected && enabled)football_menu_select(x,y,w,h);
    football_menu_text(!enabled?TS_SHADOW_TEXT:selected?TS_SUMMARY_GOLD:TS_WINDOW,FM_PX_BODY,x+10,y+8,w-20,football_live_art_special_name(kind));
    if(detail)football_menu_text(enabled?TS_WINDOW:TS_SHADOW_TEXT,FM_PX_TINY,x+10,y+25,w-20,detail);
    if(kind==FB_SPECIAL_PUNT){
        /* A high arc down the field. */
        for(unsigned i=0;i<20;++i){float t=i/19.0f;rr_rect(x+14+t*(w-40),y+h-14-4*t*(1-t)*(h-58)*1.6f,3,3,enabled?gold:dim);}
    }else if(kind==FB_SPECIAL_NONE){
        /* The try as a play: the end zone line, the ball carrier and the defenders standing in front of it. */
        rr_rect(x+12,y+42,w-24,2,enabled?gold:dim);
        for(unsigned i=0;i<4;++i)rr_rect(x+w*.25f+i*(w*.5f/3)-2,y+h-30,5,5,enabled?white:dim);
        rr_rect(x+w*.5f-3,y+h-20,7,7,enabled?gold:dim);
        for(unsigned i=0;i<8;++i)rr_rect(x+w*.5f,y+h-24-i*(h-70)/8,2,2,enabled?white:dim);
    }else{
        /* The uprights, with the kick on its way. */
        float px=x+w-34;
        rr_rect(px,y+40,2,22,enabled?gold:dim);rr_rect(px+14,y+40,2,22,enabled?gold:dim);rr_rect(px,y+62,16,2,enabled?gold:dim);rr_rect(px+7,y+62,2,8,enabled?gold:dim);
        for(unsigned i=0;i<12;++i){float t=i/11.0f;rr_rect(x+14+t*(w-58),y+h-14-t*(h-50)-2*t*(1-t)*20,3,3,enabled?white:dim);}
    }
}

void football_live_art_defense_card(FootballRenderer *r,FootballDefenseId id,float x,float y,float w,float h,bool selected)
{
    const FootballDefenseDefinition *d=football_defense_get(id);if(!d || !r)return;
    rr_color gold=RR_RGBA(255,210,63,255),blue=RR_RGBA(76,201,240,255);
    football_menu_panel(x,y,w,h);if(selected)football_menu_select(x,y,w,h);
    football_menu_text(selected?TS_SUMMARY_GOLD:TS_SUMMARY_BLUE,FM_PX_BODY,x+10,y+8,w-20,d->name);
    unsigned rush=0,deep=0;
    for(unsigned rank=0;rank<11;++rank){rush+=football_defense_is_rusher(id,rank);deep+=(football_defense_deep_mask(id)&(1u<<rank))!=0;}
    /* The diagram shows this call's actual rush and shell rather than the same
     * five dots on every card. Top is deep; the rush arrows point to the QB. */
    for(unsigned row=0;row<3;++row){unsigned count=row==0?deep:row==1?11-rush-deep:rush;
        for(unsigned i=0;i<count;++i){float px=x+12+(i+.5f)*(w-24)/count,py=y+34+row*14;
            rr_rect(px-2,py,5,5,row==2?gold:blue);
            if(row==2){rr_rect(px,py+4,1,7,gold);rr_rect(px-2,py+8,5,1,gold);}
            else if(football_defense_is_zone(id))rr_rect(px-6,py+5,13,1,blue);
            else if(row==1)rr_rect(px,py+4,1,6,blue);
        }
    }
}

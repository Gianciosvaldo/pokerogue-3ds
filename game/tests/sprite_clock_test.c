/* How fast a Pokemon's sprite animates in battle (lorenzo, 2026-12-25: a Machoke "looks very choppy" on a console).
 * Upstream plays a Pokemon's frames 0001, 0002... as a Phaser animation at 10 fps (Pokemon.loadAssets, frameRate 10), and its game speed
 * (system/game-speed.ts) divides tweens, timers and fades only, so a sprite changes frame every 100 ms of real time at Slow, Normal, Fast and Turbo.
 * The view read ui_now(), the screens' clock, which runs at the game speed (Normal 3x, Turbo 5x): every sprite played three times too fast.
 * The real sprite_frame and dream_sprite (battle_view.c) run with stand-ins for the drawing calls; the screens' clock is driven the way ui_tick drives
 * it (real time x the game speed) and the real clock (ui_real_now) beside it:
 *   1  with the real clock the frame picked depends on real time only: the same 60 fps run at game speed 1, 3 and 5 gives the same frames, and 10
 *      changes a second (99 in the first 10 s of 600 frames)
 *   2  the same for a sprite the menus' loader made (menu_sprite_frame is asked for real milliseconds) and for Weird Dream's four
 *   3  with no clock given (the other tests) the view reads ui_now, as before
 * Numbers are the 10 fps and the 100 ms of upstream's source; no upstream run, no console. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#ifndef BV_FILE
#define BV_FILE "../source/battle_view.c"
#endif
#include BV_FILE
const rr_draw_opts RR_DEFAULT_OPTS={0,0,1,1,0,0xffffffff};
const char *i18n_language(void){return "en";}
rr_atlas *img_get(const char *k){(void)k;return NULL;}
int rr_atlas_count(const rr_atlas *a){(void)a;return 0;}
const rr_frame *rr_atlas_frame(const rr_atlas *a,int i){(void)a;(void)i;return NULL;}

static rr_frame frame96;
const rr_frame *img_frame(const char *key,const char *name){(void)key;(void)name;return &frame96;}
const rr_frame *mui_frame(const char *key,const char *frame){(void)key;(void)frame;return &frame96;}
bool img_has(const char *key){(void)key;return true;}
void rr_set_zoom(float z,float cx,float cy){(void)z;(void)cx;(void)cy;}
void img_draw(const char *key,const char *frame,float x,float y,float ox,float oy){(void)key;(void)frame;(void)x;(void)y;(void)ox;(void)oy;}
void img_draw_opts(const char *key,const char *frame,float x,float y,const rr_draw_opts *o){(void)key;(void)frame;(void)x;(void)y;(void)o;}
void rr_rect(float x,float y,float w,float h,rr_color c){(void)x;(void)y;(void)w;(void)h;(void)c;}
void rr_draw_cropped(const rr_frame *f,float x,float y,int w,int h,const rr_draw_opts *o){(void)f;(void)x;(void)y;(void)w;(void)h;(void)o;}
void rr_draw(const rr_frame *f,float x,float y,const rr_draw_opts *o){(void)f;(void)x;(void)y;(void)o;}
void rr_set_tone(int r,int g,int b){(void)r;(void)g;(void)b;}
void rr_set_grey(int a){(void)a;}
void rr_circle(float x,float y,float r,rr_color c){(void)x;(void)y;(void)r;(void)c;}
void rr_set_blend(rr_blend b){(void)b;}
int rr_frame_alpha(const rr_frame *f,int x,int y){(void)f;(void)x;(void)y;return 255;}
void ba_draw(ba_layer layer,const ba_mon field[4]){(void)layer;(void)field;}
bool ba_hidden(int battler){(void)battler;return false;}
float text_draw(text_style st,float x,float y,const char *s,const text_opts *o){(void)st;(void)x;(void)y;(void)o;return (float)strlen(s)*4;}
float text_width(text_style st,const char *s,const text_opts *o){(void)st;(void)o;return (float)strlen(s)*4;}
text_opts text_defaults(void){text_opts o;memset(&o,0,sizeof o);return o;}
rr_color text_color(text_style s,bool shadow){(void)s;(void)shadow;return 0;}
int mui_reclaim_images(void) { return 0; }
void ba_debug_text(char* out, size_t n) { if (n) out[0] = 0; }

/* the two clocks, as ui.c keeps them: real time, and real time x the game speed */
static float g_real, g_game;
float ui_now(void){return g_game;}
static float real_now(void){return g_real;}
static void tick(float real_ms,float speed){g_real+=real_ms;g_game+=real_ms*speed;}

/* what the view asked for */
static int anim_frame_asked=-1;
const rr_frame *img_anim_frame(const char *key,int frame){(void)key;anim_frame_asked=frame;return &frame96;}
static uint32_t menu_ms_asked;
const rr_frame *menu_sprite_frame(const menu_sprite *s,uint32_t ms){(void)s;menu_ms_asked=ms;return &frame96;}

static int checks, bad;
#define CHECK(x,...) do{checks++;if(!(x)){bad++;if(bad<30){fprintf(stderr,"sprite clock FAIL line %d: %s: ",__LINE__,#x);fprintf(stderr,__VA_ARGS__);fprintf(stderr,"\n");}}}while(0)

enum { STEPS = 600 };   /* 10 s at 60 fps */

/* the frame index the view asks for each 1/60 s of a run at `speed`, a sprite loaded the whole-atlas way (img_anim_frame) */
static int run(float speed,int out[STEPS]){
 memset(&B,0,sizeof B);g_real=g_game=0;
 side *sd=side_of(2);sd->present=sd->sprite_on=true;sd->mon.species=67;sd->scale=1;snprintf(sd->sprite_key,sizeof sd->sprite_key,"images/pokemon/67");
 int changes=0;
 for(int k=0;k<STEPS;k++){
  anim_frame_asked=-1;(void)sprite_frame(sd);out[k]=anim_frame_asked;
  if(k&&out[k]!=out[k-1])changes++;
  tick(1000.0f/60,speed);
 }
 return changes;
}

int main(void){
 frame96.src_w=frame96.w=96;frame96.src_h=frame96.h=96;

 /* ---- 1: with the real clock the game speed does not matter */
 bv_set_real_clock(real_now);
 static int at1[STEPS],at3[STEPS],at5[STEPS];
 const int c1=run(1,at1),c3=run(3,at3),c5=run(5,at5);
 CHECK(c1==99,"at speed 1 the frame changed %d times in 10 s, not 99 (every 100 ms)",c1);
 CHECK(c3==99,"at speed 3 (Normal) the frame changed %d times in 10 s, not 99",c3);
 CHECK(c5==99,"at speed 5 (Turbo) the frame changed %d times in 10 s, not 99",c5);
 CHECK(!memcmp(at1,at3,sizeof at1)&&!memcmp(at1,at5,sizeof at1),"the frames differ with the game speed");
 CHECK(at3[0]==0&&at3[6]==0&&at3[7]==1&&at3[STEPS-1]==99,"frames: %d (t=0) %d (t=100 ms) %d (t=117 ms) %d (t=9.98 s)",at3[0],at3[6],at3[7],at3[STEPS-1]);
 /* a game clock that has run far ahead of real time (3000 ms of game time at 1000 ms of real time) */
 g_real=1000;g_game=3000;{side *sd=side_of(2);anim_frame_asked=-1;(void)sprite_frame(sd);CHECK(anim_frame_asked==10,"real 1000 ms, game 3000 ms: frame %d, not 10",anim_frame_asked);}

 /* ---- 2: a sprite the menus' loader made, and Weird Dream's sprites, are asked for real milliseconds too */
 memset(&B,0,sizeof B);
 {
  side *sd=side_of(2);sd->present=sd->sprite_on=true;sd->mon.species=67;sd->scale=1;sd->sprite.n=1;sd->sprite.frames[0]=&frame96;
  g_real=1234;g_game=3702;menu_ms_asked=0;(void)sprite_frame(sd);
  CHECK(menu_ms_asked==1234,"a loaded sprite was asked for %u ms (real 1234, game 3702)",menu_ms_asked);
  menu_sprite dream;memset(&dream,0,sizeof dream);dream.n=1;dream.frames[0]=&frame96;
  menu_ms_asked=0;dream_sprite(&dream,true,100,100,1,1,false);
  CHECK(menu_ms_asked==1234,"Weird Dream's sprite was asked for %u ms (real 1234, game 3702)",menu_ms_asked);
 }

 /* ---- 3: no clock given (the other tests): the screens' clock, as before */
 bv_set_real_clock(NULL);
 {
  side *sd=side_of(2);snprintf(sd->sprite_key,sizeof sd->sprite_key,"images/pokemon/67");anim_frame_asked=-1;sd->sprite.n=0;(void)sprite_frame(sd);
  CHECK(anim_frame_asked==37,"no real clock: frame %d, not 37 (game 3702 ms)",anim_frame_asked);
  sd->sprite.n=1;menu_ms_asked=0;(void)sprite_frame(sd);
  CHECK(menu_ms_asked==3702,"no real clock: a loaded sprite was asked for %u ms, not 3702",menu_ms_asked);
 }

 printf("sprite_clock_test: %d checks, %d failed\n",checks,bad);
 return bad?1:0;
}

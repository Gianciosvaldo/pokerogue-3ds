/* Which Pokemon an animation hides in the battle screen (lorenzo, 2026-12-01: "the sprite of the pokemon on the right gets removed whenever there's a
 * weather effect on screen (snow/sun etc.)").
 * battle_anim.c hides the real sprites of an animation's user and target from its first frame (ba_hidden(battler)) and draws copies of them in
 * their place; the battle view has to ask about the battler a sprite belongs to. draw_sprite asked about battler 0 for every player's Pokemon and
 * battler 2 for every foe, so in a double battle the second column went with the first: the weather's animation (user = target = the first active
 * Pokemon, battler 0) hid the player's right-hand Pokemon too and drew no copy of it, and a foe's animation hid the other foe. The real
 * renderer (battle_view.c, draw_field) is run with a recording stand-in for the drawing calls and for ba_hidden:
 *   1  nothing hidden: the four Pokemon of a double battle are drawn, each on its own mark (the marks are all different)
 *   2  one battler hidden at a time: exactly that Pokemon is not drawn, the other three are (the weather's case is battler 0: its partner stays)
 *   3  a move's two: the user and a target in the other column hidden together, the other two drawn
 *   4  a single battle: battler 0 hides the player's Pokemon only, battler 2 the foe only
 * The numbers are the view's own marks (mon_pos), not an upstream output; no upstream run, no console. */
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
const rr_frame *img_anim_frame(const char *key,int frame){(void)key;(void)frame;return &frame96;}
bool img_has(const char *key){(void)key;return true;}
void rr_set_zoom(float z,float cx,float cy){(void)z;(void)cx;(void)cy;}
void img_draw(const char *key,const char *frame,float x,float y,float ox,float oy){(void)key;(void)frame;(void)x;(void)y;(void)ox;(void)oy;}
void img_draw_opts(const char *key,const char *frame,float x,float y,const rr_draw_opts *o){(void)key;(void)frame;(void)x;(void)y;(void)o;}
void rr_rect(float x,float y,float w,float h,rr_color c){(void)x;(void)y;(void)w;(void)h;(void)c;}
void rr_draw_cropped(const rr_frame *f,float x,float y,int w,int h,const rr_draw_opts *o){(void)f;(void)x;(void)y;(void)w;(void)h;(void)o;}
typedef struct{float x,y;}rr_call;
static rr_call draws[128];static int nd;
void rr_draw(const rr_frame *f,float x,float y,const rr_draw_opts *o){(void)f;(void)o;if(nd<128){draws[nd].x=x;draws[nd].y=y;nd++;}}
void rr_set_tone(int r,int g,int b){(void)r;(void)g;(void)b;}
void rr_set_grey(int a){(void)a;}
void rr_circle(float x,float y,float r,rr_color c){(void)x;(void)y;(void)r;(void)c;}
void rr_set_blend(rr_blend b){(void)b;}
int rr_frame_alpha(const rr_frame *f,int x,int y){(void)f;(void)x;(void)y;return 255;}
float ui_now(void){return 0;}
const rr_frame *menu_sprite_frame(const menu_sprite *s,uint32_t ms){(void)s;(void)ms;return &frame96;}
void ba_draw(ba_layer layer,const ba_mon field[4]){(void)layer;(void)field;}
/* the animation's hidden battlers, as the test sets them */
static bool hide[4];
bool ba_hidden(int battler){return battler>=0&&battler<4&&hide[battler];}
float text_draw(text_style st,float x,float y,const char *s,const text_opts *o){(void)st;(void)x;(void)y;(void)o;return (float)strlen(s)*4;}
float text_width(text_style st,const char *s,const text_opts *o){(void)st;(void)o;return (float)strlen(s)*4;}
text_opts text_defaults(void){text_opts o;memset(&o,0,sizeof o);return o;}
rr_color text_color(text_style s,bool shadow){(void)s;(void)shadow;return 0;}
int mui_reclaim_images(void) { return 0; }
void ba_debug_text(char* out, size_t n) { if (n) out[0] = 0; }

static int checks, bad;
#define CHECK(x,...) do{checks++;if(!(x)){bad++;if(bad<30){fprintf(stderr,"anim hide FAIL line %d: %s: ",__LINE__,#x);fprintf(stderr,__VA_ARGS__);fprintf(stderr,"\n");}}}while(0)
static bool near(float a,float b){return fabsf(a-b)<=.001f;}

static void put(side *sd,int species){
 memset(sd,0,sizeof *sd);sd->present=sd->info_on=true;sd->sprite_on=true;sd->mon.species=species;sd->mon.level=10;sd->mon.max_hp=30;sd->mon.hp=30;sd->hp_shown=30;
 sd->scale=1;snprintf(sd->mon.name,sizeof sd->mon.name,"Mon%d",species);
 snprintf(sd->sprite_key,sizeof sd->sprite_key,"images/pokemon/%d",species);   /* a sprite to draw (img_anim_frame is the stand-in's) */
}
/* battlers 0 and 1 are the player's, 2 and 3 the foe's */
static bool is_player(int b){return b<2;}
/* how many sprites were drawn on battler b's mark in the last draw_field */
static int drawn_at(int b){
 float x,y;mon_pos(side_of(b),is_player(b),&x,&y);
 int n=0;for(int i=0;i<nd;i++)n+=near(draws[i].x,x)&&near(draws[i].y,y);
 return n;
}
static void scene(bool doubles){
 memset(&B,0,sizeof B);B.field_scale=1;B.setup.doubles=doubles;snprintf(B.biome,sizeof B.biome,"plains");
 put(side_of(0),6);put(side_of(2),25);
 if(doubles){put(side_of(1),7);put(side_of(3),26);}
 memset(hide,0,sizeof hide);
}
static void draw(void){nd=0;draw_field();}

int main(void){
 frame96.src_w=frame96.w=96;frame96.src_h=frame96.h=96;
 /* ---- 1: nothing hidden: four Pokemon, four different marks, one sprite on each */
 scene(true);
 for(int a=0;a<4;a++)for(int b=a+1;b<4;b++){
  float xa,ya,xb,yb;mon_pos(side_of(a),is_player(a),&xa,&ya);mon_pos(side_of(b),is_player(b),&xb,&yb);
  CHECK(!(near(xa,xb)&&near(ya,yb)),"battlers %d and %d share a mark",a,b);
 }
 draw();
 for(int b=0;b<4;b++)CHECK(drawn_at(b)==1,"nothing hidden: battler %d is drawn %d times",b,drawn_at(b));
 CHECK(nd==4,"nothing hidden: %d sprites drawn, not 4",nd);

 /* ---- 2: one battler hidden at a time: that one goes, its partner and the others stay */
 for(int h=0;h<4;h++){
  scene(true);hide[h]=true;draw();
  for(int b=0;b<4;b++)CHECK(drawn_at(b)==(b==h?0:1),"battler %d hidden: battler %d is drawn %d times (the weather's animation hides battler 0: its partner, battler 1, must stay)",h,b,drawn_at(b));
  CHECK(nd==3,"battler %d hidden: %d sprites drawn, not 3",h,nd);
 }

 /* ---- 3: a move from a Pokemon of one column on one of the other side's other column: the two hidden, the other two drawn */
 {
  const int user[]={0,1,2,3,1,0},target[]={3,2,0,1,3,2};
  for(int i=0;i<6;i++){
   scene(true);hide[user[i]]=hide[target[i]]=true;draw();
   for(int b=0;b<4;b++)CHECK(drawn_at(b)==(b==user[i]||b==target[i]?0:1),"battler %d on battler %d: battler %d is drawn %d times",user[i],target[i],b,drawn_at(b));
  }
 }
 /* two at once on one side: the foes' Pokemon both hidden leave the player's two */
 scene(true);hide[2]=hide[3]=true;draw();
 CHECK(drawn_at(0)==1&&drawn_at(1)==1&&drawn_at(2)==0&&drawn_at(3)==0,"both foes hidden: %d %d %d %d",drawn_at(0),drawn_at(1),drawn_at(2),drawn_at(3));

 /* ---- 4: a single battle: battler 0 is the player's Pokemon, battler 2 the foe's */
 scene(false);draw();
 CHECK(drawn_at(0)==1&&drawn_at(2)==1&&nd==2,"single battle, nothing hidden: %d %d (%d)",drawn_at(0),drawn_at(2),nd);
 scene(false);hide[0]=true;draw();
 CHECK(drawn_at(0)==0&&drawn_at(2)==1&&nd==1,"single battle, battler 0 hidden: %d %d (%d)",drawn_at(0),drawn_at(2),nd);
 scene(false);hide[2]=true;draw();
 CHECK(drawn_at(0)==1&&drawn_at(2)==0&&nd==1,"single battle, battler 2 hidden: %d %d (%d)",drawn_at(0),drawn_at(2),nd);
 scene(false);hide[1]=hide[3]=true;draw();
 CHECK(drawn_at(0)==1&&drawn_at(2)==1,"single battle, battlers 1 and 3 hidden (nobody there): the two stay");

 printf("anim_hide_test: %d checks, %d failed\n",checks,bad);
 return bad?1:0;
}

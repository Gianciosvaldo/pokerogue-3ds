/* The player chose another Infinite Fusion picture for a pair (the Design option of the party screen, opened in battle too): every Pokemon of that pair on the
 * field is loaded again (bv_fusion_design_changed). It passed `b % 2 == 0` as "the player's side" for a BattlerIndex b, but the battlers are 0 the player's first,
 * 1 the player's second (doubles), 2 the enemy's first, 3 the enemy's second: so the player's second Pokemon was loaded as a front picture and the enemy's first
 * as a back one (lorenzo's players saw the ally turn round to face them, or a fused foe of the same pair show its back).
 * The real bv_fusion_design_changed over the real side table of battle_view.c, with a stand-in for the shared loader that records, for each side, whether
 * it was asked for the back view:
 *   1  all four battlers of one pair: 0 and 1 are asked for the back view, 2 and 3 for the front one, each loaded once
 *   2  only the pair's Pokemon are loaded again: another body, another head, an empty side and a side that is not on the field are left alone, whichever
 *      battler holds them
 * Numbers are battle-core's BattlerIndex (battle_view.h BV_PLAYER 0, BV_PLAYER_ALLY 1, BV_ENEMY 2, BV_ENEMY_ALLY 3). */
#include <assert.h>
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
const rr_frame *img_frame(const char *key,const char *name){(void)key;(void)name;return NULL;}
bool img_has(const char *key){(void)key;return true;}
bool ba_release_graphics(void){return false;}
void ba_show(int battler){(void)battler;}
void ba_draw(ba_layer layer,const ba_mon field[4]){(void)layer;(void)field;}
bool ba_hidden(int battler){(void)battler;return false;}
void rr_set_zoom(float z,float cx,float cy){(void)z;(void)cx;(void)cy;}
void rr_rect(float x,float y,float w,float h,rr_color c){(void)x;(void)y;(void)w;(void)h;(void)c;}
void rr_draw_cropped(const rr_frame *f,float x,float y,int w,int h,const rr_draw_opts *o){(void)f;(void)x;(void)y;(void)w;(void)h;(void)o;}
void rr_draw(const rr_frame *f,float x,float y,const rr_draw_opts *o){(void)f;(void)x;(void)y;(void)o;}
void rr_set_tone(int r,int g,int b){(void)r;(void)g;(void)b;}
void rr_set_grey(int a){(void)a;}
void rr_circle(float x,float y,float r,rr_color c){(void)x;(void)y;(void)r;(void)c;}
void rr_set_blend(rr_blend b){(void)b;}
int rr_frame_alpha(const rr_frame *f,int x,int y){(void)f;(void)x;(void)y;return 255;}
void chs_show(const char *a,const char *v){(void)a;(void)v;}
void chs_set_variant(const char *v){(void)v;}
void chs_hide(void){}
void chs_reset(void){}
const char *i18n_t(char *out,int n,const char *key,...){(void)key;if(n>0)out[0]=0;return out;}
const char *i18n_ability_name(int id){(void)id;return "";}
bool ba_play(ba_kind kind,int id,int user,int target,const ba_mon field[4]){(void)kind;(void)id;(void)user;(void)target;(void)field;return false;}
bool ba_active(void){return false;}
void ba_update(float dt,const ba_mon field[4]){(void)dt;(void)field;}
bool chs_busy(void){return false;}
void msgbox_show(msgbox *m,const char *t,float d,bool p){(void)m;(void)t;(void)d;(void)p;}
void msgbox_clear(msgbox *m){(void)m;}
bool msgbox_done(const msgbox *m){(void)m;return true;}
const char *msgbox_take_variant(msgbox *m){(void)m;return NULL;}
float text_draw(text_style st,float x,float y,const char *s,const text_opts *o){(void)st;(void)x;(void)y;(void)o;return (float)strlen(s)*4;}
float text_width(text_style st,const char *s,const text_opts *o){(void)st;(void)o;return (float)strlen(s)*4;}
text_opts text_defaults(void){text_opts o;memset(&o,0,sizeof o);return o;}
rr_color text_color(text_style s,bool shadow){(void)s;(void)shadow;return 0;}
void ui_play_sound(const char *key){(void)key;}
float ui_sound_seconds(const char *key){(void)key;return 0;}
int mui_reclaim_images(void){return 0;}
void ba_debug_text(char* out, size_t n){if(n)out[0]=0;}


float ui_now(void){return 0;}
static rr_frame frame96;

/* what the shared loader was asked for, per side */
static int loads[4];
static bool asked_back[4];
static int asked_fusion[4];
bool menu_sprite_load(menu_sprite *s,const menu_mon *m,bool back){
 for(int b=0;b<4;b++)if(s==&side_of(b)->sprite){loads[b]++;asked_back[b]=back;asked_fusion[b]=m->fusion_species;}
 s->n=1;s->frames[0]=&frame96;
 return true;
}
void menu_sprite_free(menu_sprite *s){memset(s,0,sizeof *s);}
const rr_frame *menu_sprite_frame(const menu_sprite *s,uint32_t ms){(void)ms;return s->n?s->frames[0]:NULL;}
const rr_frame *img_anim_frame(const char *key,int frame){(void)key;(void)frame;return &frame96;}

static int checks, bad;
#define CHECK(x,...) do{checks++;if(!(x)){bad++;if(bad<30){fprintf(stderr,"fusion design view FAIL line %d: %s: ",__LINE__,#x);fprintf(stderr,__VA_ARGS__);fprintf(stderr,"\n");}}}while(0)

enum { PLAYER = 0, PLAYER_ALLY = 1, ENEMY = 2, ENEMY_ALLY = 3, HEAD = 25, BODY = 4 };

static void fresh(void){memset(&B,0,sizeof B);memset(loads,0,sizeof loads);memset(asked_back,0,sizeof asked_back);memset(asked_fusion,0,sizeof asked_fusion);}
static void place(int battler,int head,int body,bool present){
 side *sd=side_of(battler);sd->present=present;sd->mon.species=head;sd->mon.fusion_species=body;
}

int main(void){
 frame96.src_w=frame96.src_h=frame96.w=frame96.h=96;

 /* ---- 1: a pair on all four battlers of a double battle */
 fresh();
 for(int b=0;b<4;b++)place(b,HEAD,BODY,true);
 bv_fusion_design_changed(HEAD,BODY);
 for(int b=0;b<4;b++){
  const bool player=b<2;
  CHECK(loads[b]==1,"battler %d loaded %d times, not once",b,loads[b]);
  CHECK(asked_back[b]==player,"battler %d (%s) was asked for the %s view",b,player?"the player's":"the enemy's",asked_back[b]?"back":"front");
  CHECK(asked_fusion[b]==BODY,"battler %d: the fusion was handed on as %d",b,asked_fusion[b]);
 }

 /* ---- 2: only the pair's Pokemon, whichever battler holds them: each of the four alone, with the other three another pair */
 for(int only=0;only<4;only++){
  fresh();
  for(int b=0;b<4;b++)place(b,b==only?HEAD:HEAD+1,b==only?BODY:BODY,true);   /* the others have another head */
  bv_fusion_design_changed(HEAD,BODY);
  for(int b=0;b<4;b++)CHECK(loads[b]==(b==only),"only battler %d holds the pair: battler %d loaded %d times",only,b,loads[b]);
  CHECK(asked_back[only]==(only<2),"battler %d alone: the back view asked for %d",only,asked_back[only]);
 }
 fresh();
 for(int b=0;b<4;b++)place(b,HEAD,b%2?BODY+1:BODY,true);   /* the odd battlers have another body */
 bv_fusion_design_changed(HEAD,BODY);
 CHECK(loads[0]==1&&loads[1]==0&&loads[2]==1&&loads[3]==0,"the pair's body decides: %d %d %d %d",loads[0],loads[1],loads[2],loads[3]);
 fresh();
 place(PLAYER,HEAD,BODY,false);place(PLAYER_ALLY,HEAD,BODY,true);place(ENEMY,HEAD,0,true);place(ENEMY_ALLY,0,0,true);
 bv_fusion_design_changed(HEAD,BODY);
 CHECK(loads[0]==0&&loads[1]==1&&loads[2]==0&&loads[3]==0,"off the field, not a fusion, an empty side: %d %d %d %d",loads[0],loads[1],loads[2],loads[3]);

 printf("fusion_design_view_test: %d checks, %d failed\n",checks,bad);
 return bad?1:0;
}

/* A Pokemon's sprite animation speed with a status condition (the coordinator, 2026-12-26: "the sprite frame rates for status conditions, exactly as upstream
 * sets and resets them, including when a status is cured").
 * Upstream (pin 8555c08, src/field/pokemon.ts) keeps a Phaser animation per sprite key at 10 fps; Pokemon.doSetStatus calls setFrameRate: poison and toxic
 * 8, paralysis 5, sleep 3, freeze 0 (the first frame stays), burn 14; faint nothing. clearStatus sets 10. setFrameRate puts the rate on the key and plays that
 * Pokemon's animation again from its first frame (Phaser's AnimationState reads the key's frameRate only when it starts a play: node_modules/phaser
 * 3.90 AnimationState.load). Loading a species form (pokemon-species.ts loadAssets) puts the FRONT key back to 10; the player's back key is made once and
 * only setFrameRate changes it.
 * The real run_event (BEV_STATUS), set_mon and sprite_frame of battle_view.c run with stand-ins for the drawing calls; the frames are eight distinct ones, the
 * stand-in for menu_sprite_frame picks one the way menus/sprite.c does (ms / 100 modulo the count), and the screens' clock stays at 0 while the real one moves:
 *   1  each status sets its rate and restarts the sprite at its first frame: the frame after N ms is the one 100 ms x 10 / rate says
 *   2  a cure puts it back to 10 from the first frame; fainting changes nothing; freeze shows the first frame for ever
 *   3  a Pokemon on the other side, and another key, are not touched; two Pokemon of one key share the rate when one plays it again
 *   4  a new enemy resets its front key; the player's back key keeps its rate when the Pokemon goes out again statused, and goes back to 10 when it comes out
 *      without a status (cured out of sight)
 *   5  a sprite the stand-in box shows (img_anim_frame) follows the rate too; the table forgets the oldest key when full
 * Numbers are upstream's; no upstream run, no console. */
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

/* the screens' clock stays at 0; the real clock is the one the test moves */
static float g_real;
float ui_now(void){return 0;}
static float real_now(void){return g_real;}

/* eight different frames; the shared loader's sprites have as many as this */
enum { NF = 8 };
static rr_frame frames[NF];
static bool g_loads_ok = true;
bool menu_sprite_load(menu_sprite *s,const menu_mon *m,bool player){
 (void)m;(void)player;
 if(!g_loads_ok)return false;
 s->n=NF;for(int i=0;i<NF;i++)s->frames[i]=&frames[i];
 return true;
}
void menu_sprite_free(menu_sprite *s){memset(s,0,sizeof *s);}
const rr_frame *menu_sprite_frame(const menu_sprite *s,uint32_t ms){return s->frames[(ms/100)%(uint32_t)s->n];}   /* menus/sprite.c */
const rr_frame *img_anim_frame(const char *key,int frame){(void)key;return &frames[frame%NF];}

static int checks, bad;
#define CHECK(x,...) do{checks++;if(!(x)){bad++;if(bad<40){fprintf(stderr,"sprite status fps FAIL line %d: %s: ",__LINE__,#x);fprintf(stderr,__VA_ARGS__);fprintf(stderr,"\n");}}}while(0)

/* battlers: 0 the player, 2 the enemy (BattlerIndex), 1 and 3 their allies; side_of maps them to B.s */
enum { PLAYER = 0, ALLY = 1, ENEMY = 2, ENEMY2 = 3 };

static void fresh(void){memset(&B,0,sizeof B);g_fps_n=0;memset(g_fps,0,sizeof g_fps);g_real=0;g_loads_ok=true;}
static bv_mon mon(int species,int status){bv_mon m;memset(&m,0,sizeof m);m.species=species;m.status=status;m.hp=m.max_hp=100;return m;}
static void out(int battler,int species,int status){bv_mon m=mon(species,status);set_mon(side_of(battler),&m,battler<2);}   /* what BEV_SUMMON does first */
/* BEV_STATUS through the real event code */
static void status(int battler,int st){
 B.ev[0]=(bv_event){.type=BEV_STATUS,.battler=battler,.a=st};B.n_ev=1;B.cur=0;B.step=0;B.t=0;
 run_event(1);
 CHECK(B.cur==1,"BEV_STATUS finished in one step");
}
/* the plain 10 fps of the real clock from zero: what a sprite with no rate of its own shows at `t` ms */
static int plain(float t){return (int)(t/100)%NF;}
/* the frame the sprite shows now */
static int shown(int battler){const rr_frame *f=sprite_frame(side_of(battler));return f?(int)(f-frames):-1;}
/* the frame `ms` after t0 on the real clock, then back */
static int at(int battler,float t){const float keep=g_real;g_real=t;const int r=shown(battler);g_real=keep;return r;}

int main(void){
 bv_set_real_clock(real_now);
 for(int i=0;i<NF;i++)frames[i].src_w=frames[i].src_h=frames[i].w=frames[i].h=96;

 /* ---- 0: no status: the plain 10 fps of the real clock from zero, as before */
 fresh();out(ENEMY,67,STATUS_EFFECT_NONE);
 CHECK(at(ENEMY,0)==0&&at(ENEMY,99)==0&&at(ENEMY,100)==1&&at(ENEMY,450)==4&&at(ENEMY,800)==0,"plain frames %d %d %d %d %d",at(ENEMY,0),at(ENEMY,99),at(ENEMY,100),at(ENEMY,450),at(ENEMY,800));

 /* ---- 1: each status: its rate, from the first frame of the moment it was set (1000 ms) */
 static const struct{int st;const char *name;int fps;}T[]={
  {STATUS_EFFECT_POISON,"poison",8},{STATUS_EFFECT_TOXIC,"toxic",8},{STATUS_EFFECT_PARALYSIS,"paralysis",5},
  {STATUS_EFFECT_SLEEP,"sleep",3},{STATUS_EFFECT_BURN,"burn",14}};
 for(unsigned k=0;k<sizeof T/sizeof *T;k++){
  fresh();out(ENEMY,67,STATUS_EFFECT_NONE);g_real=1000;status(ENEMY,T[k].st);
  /* the frame number after d ms: floor(d * fps / 1000) modulo 8; probed either side of each boundary of the first three frames */
  for(int n=1;n<=3;n++){
   const float edge=1000.0f*(float)n/(float)T[k].fps;   /* ms into the animation where frame n starts */
   const int before=at(ENEMY,1000+(float)floor(edge-1.5f)),after=at(ENEMY,1000+(float)ceil(edge+0.5f));
   CHECK(before==n-1&&after==n,"%s (%d fps): frames %d (just before %.1f ms) and %d (just after), want %d and %d",T[k].name,T[k].fps,before,(double)edge,after,n-1,n);
  }
  CHECK(at(ENEMY,1000)==0,"%s restarts at the first frame, shows %d",T[k].name,at(ENEMY,1000));
  /* a whole loop of 8 frames lasts 8000 / fps ms */
  const float loop=8000.0f/(float)T[k].fps;
  CHECK(at(ENEMY,1000+loop-2)==7&&at(ENEMY,1000+loop+1)==0,"%s: the loop of 8 frames lasts %.1f ms: frames %d, %d around it",T[k].name,(double)loop,at(ENEMY,1000+loop-2),at(ENEMY,1000+loop+1));
 }

 /* ---- 2: freeze shows the first frame for ever; a cure goes back to 10 from the first frame; fainting changes nothing */
 fresh();out(ENEMY,67,STATUS_EFFECT_NONE);g_real=1234;status(ENEMY,STATUS_EFFECT_FREEZE);
 CHECK(at(ENEMY,1234)==0&&at(ENEMY,2000)==0&&at(ENEMY,60000)==0&&at(ENEMY,99999)==0,"freeze: first frame %d %d %d %d",at(ENEMY,1234),at(ENEMY,2000),at(ENEMY,60000),at(ENEMY,99999));
 g_real=5000;status(ENEMY,STATUS_EFFECT_NONE);   /* thawed: clearStatus -> setFrameRate(10) */
 CHECK(at(ENEMY,5000)==0&&at(ENEMY,5099)==0&&at(ENEMY,5100)==1&&at(ENEMY,5450)==4,"cured: 10 fps from the first frame: %d %d %d %d",at(ENEMY,5000),at(ENEMY,5099),at(ENEMY,5100),at(ENEMY,5450));
 CHECK(g_fps_n==0,"nothing is remembered at 10 (%d keys)",g_fps_n);
 fresh();out(ENEMY,67,STATUS_EFFECT_NONE);g_real=1000;status(ENEMY,STATUS_EFFECT_POISON);
 const int before_faint=at(ENEMY,1300);   /* 300 ms at 8 fps: frame 2 */
 g_real=1300;status(ENEMY,STATUS_EFFECT_FAINT);
 CHECK(before_faint==2&&at(ENEMY,1300)==2&&at(ENEMY,1375)==3,"faint keeps the poison rate and the play: %d then %d, %d 75 ms later",before_faint,at(ENEMY,1300),at(ENEMY,1375));
 g_real=2000;status(ENEMY,STATUS_EFFECT_NONE);   /* revived: clearStatus */
 CHECK(at(ENEMY,2100)==1&&g_fps_n==0,"revived: 10 fps again (%d)",at(ENEMY,2100));

 /* ---- 3: the other side and another key are not touched; the other Pokemon of one key keeps the rate it started with until it plays again */
 fresh();out(PLAYER,25,STATUS_EFFECT_NONE);out(ENEMY,25,STATUS_EFFECT_NONE);out(ALLY,25,STATUS_EFFECT_NONE);
 g_real=1000;status(PLAYER,STATUS_EFFECT_SLEEP);   /* the back key of Pikachu */
 CHECK(at(PLAYER,1340)==1&&at(PLAYER,1330)==0,"the player's Pikachu sleeps at 3 fps (%d %d)",at(PLAYER,1330),at(PLAYER,1340));
 CHECK(at(ENEMY,1340)==plain(1340),"the enemy Pikachu is on its own key, not touched: %d",at(ENEMY,1340));
 CHECK(at(ALLY,1340)==plain(1340),"the player's second Pikachu keeps playing at 10 (it started before): %d",at(ALLY,1340));
 g_real=2000;out(ALLY,25,STATUS_EFFECT_NONE);   /* ...and a Pikachu that comes out afterwards without a status puts the key back to 10 (cured out of sight) */
 CHECK(g_fps_n==0,"a Pokemon of the key coming out with no status is a clearStatus: %d keys",g_fps_n);
 fresh();out(PLAYER,25,STATUS_EFFECT_NONE);out(ALLY,25,STATUS_EFFECT_POISON);
 g_real=1000;status(PLAYER,STATUS_EFFECT_PARALYSIS);
 g_real=3000;out(ALLY,25,STATUS_EFFECT_POISON);   /* a statused Pokemon of that key plays the key's rate: 5 fps (not its own 8) */
 CHECK(at(ALLY,3200)==1&&at(ALLY,3199)==0,"the second Pikachu starts at the key's 5 fps: %d %d",at(ALLY,3199),at(ALLY,3200));

 /* ---- 4: enemy: every load puts the front key back to 10; player: the back key keeps its rate */
 fresh();out(ENEMY,67,STATUS_EFFECT_NONE);g_real=1000;status(ENEMY,STATUS_EFFECT_BURN);
 CHECK(g_fps_n==1,"burn is on the key");
 g_real=4000;out(ENEMY,67,STATUS_EFFECT_NONE);   /* the next wave's Machoke */
 CHECK(g_fps_n==0&&at(ENEMY,4100)==plain(4100)&&at(ENEMY,4650)==plain(4650),"a new enemy plays at 10: %d keys, frames %d %d",g_fps_n,at(ENEMY,4100),at(ENEMY,4650));
 g_real=4500;out(ENEMY,67,STATUS_EFFECT_POISON);   /* a wild one that is already poisoned: loadAssets does not know its status */
 CHECK(at(ENEMY,4600)==plain(4600)&&g_fps_n==0,"an enemy that comes out poisoned plays at 10: %d",at(ENEMY,4600));
/* a new enemy, statused or not, puts a burned one's key back to 10 (the load does not know the status) */
 fresh();out(ENEMY,67,STATUS_EFFECT_NONE);g_real=1000;status(ENEMY,STATUS_EFFECT_BURN);
 g_real=3000;out(ENEMY2,67,STATUS_EFFECT_POISON);
 CHECK(g_fps_n==0&&at(ENEMY2,3100)==plain(3100)&&at(ENEMY2,3650)==plain(3650),"a poisoned newcomer on a burned one's key plays at 10: %d keys, frames %d %d",g_fps_n,at(ENEMY2,3100),at(ENEMY2,3650));
 fresh();out(PLAYER,67,STATUS_EFFECT_NONE);g_real=1000;status(PLAYER,STATUS_EFFECT_POISON);
 g_real=9000;out(PLAYER,67,STATUS_EFFECT_POISON);   /* back in after a switch: the back key still has 8 */
 CHECK(at(PLAYER,9125)==1&&at(PLAYER,9124)==0&&g_fps_n==1,"the player's poisoned Pokemon returns at 8 fps: %d %d (%d keys)",at(PLAYER,9124),at(PLAYER,9125),g_fps_n);
 g_real=9500;out(PLAYER,67,STATUS_EFFECT_NONE);   /* healed in the party meanwhile */
 CHECK(at(PLAYER,9700)==plain(9700)&&g_fps_n==0,"healed out of sight: 10 fps again (%d, %d keys)",at(PLAYER,9700),g_fps_n);
 /* the front and the back key of one species are two animations */
 fresh();out(PLAYER,67,STATUS_EFFECT_NONE);out(ENEMY,67,STATUS_EFFECT_NONE);g_real=500;status(PLAYER,STATUS_EFFECT_SLEEP);
 g_real=900;out(ENEMY,67,STATUS_EFFECT_NONE);
 CHECK(g_fps_n==1&&at(PLAYER,500+330)==0&&at(PLAYER,500+340)==1,"the enemy's load leaves the player's back key alone (%d keys)",g_fps_n);
 /* a sprite that is playing keeps its rate when the key is reset under it */
 fresh();out(ENEMY,67,STATUS_EFFECT_NONE);out(ENEMY2,67,STATUS_EFFECT_NONE);   /* the enemy's second slot, the same key */
 g_real=1000;status(ENEMY,STATUS_EFFECT_BURN);
 g_real=2000;out(ENEMY2,67,STATUS_EFFECT_NONE);   /* the second one loads: front key to 10, the first keeps playing at 14 */
 CHECK(at(ENEMY,1000+72)==1&&at(ENEMY,1000+71)==0,"the first enemy keeps its 14 fps after the key was reset: %d %d",at(ENEMY,1000+71),at(ENEMY,1000+72));

 /* a status for a side with no Pokemon on it (an event that comes before the summon) remembers nothing */
 fresh();status(ENEMY,STATUS_EFFECT_POISON);
 CHECK(g_fps_n==0&&!side_of(ENEMY)->anim_custom,"no Pokemon, no rate (%d keys)",g_fps_n);

 /* ---- 5: the stand-in box's sprite (a sheet that did not load) follows the rate too; the table is small */
 fresh();g_loads_ok=false;out(ENEMY,67,STATUS_EFFECT_NONE);
 side *sd=side_of(ENEMY);
 CHECK(sd->sprite.n==0&&sd->sprite_key[0],"the sheet did not load: the whole-atlas sprite is used (%s)",sd->sprite_key);
 CHECK(at(ENEMY,450)==plain(450),"plain: frame %d",at(ENEMY,450));
 g_real=1000;status(ENEMY,STATUS_EFFECT_PARALYSIS);
 CHECK(at(ENEMY,1199)==0&&at(ENEMY,1200)==1&&at(ENEMY,1000+1000)==5,"paralysed at 5 fps: %d %d %d",at(ENEMY,1199),at(ENEMY,1200),at(ENEMY,2000));
 fresh();
 for(int i=0;i<20;i++){char k[16];snprintf(k,sizeof k,"key%d",i);key_set_fps(k,3+i%5);}
 CHECK(g_fps_n==FPS_KEYS&&key_fps("key0")==SPRITE_FPS&&key_fps("key3")==SPRITE_FPS&&key_fps("key4")==3+4%5&&key_fps("key19")==3+19%5,
       "20 keys in a table of %d: the oldest are gone, the newest are there (%d keys)",FPS_KEYS,g_fps_n);

 printf("sprite_status_fps_test: %d checks, %d failed\n",checks,bad);
 return bad?1:0;
}

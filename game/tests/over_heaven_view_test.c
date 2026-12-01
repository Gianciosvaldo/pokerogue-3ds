/* DIO Over Heaven's mid-fight double on the battle screen (lorenzo's spec 2026-11-30: on his second faint "DIO slides in with the line ...,
 * slides back, and sends out" two Pokemon). The real renderer is run with recording stand-ins:
 *   1  before: the foe's side is one column (battlers 2 and 3 stand on the same mark, the boxes at the single battle's places)
 *   2  BEV_OVER_HEAVEN: he slides onto his platform over 750 ms (from 16 px up and right), no text before that
 *   3  then his second line (bv_setup.trainer_line2) as dialogue in his name box, with a prompt; nothing more while it waits
 *   4  then he slides out over 750 ms, is no longer drawn, and the foe's side is two columns: LEFT (-32, -8) and RIGHT (+32, 0), the boxes
 *      at the double's places
 *   5  with no line he slides in and out with no text
 * No upstream counterpart (custom content). */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "../source/battle_view.c"
const rr_draw_opts RR_DEFAULT_OPTS={0,0,1,1,0,0xffffffff};
const char *i18n_language(void){return "en";}
rr_atlas *img_get(const char *k){(void)k;return NULL;}
int rr_atlas_count(const rr_atlas *a){(void)a;return 0;}
const rr_frame *rr_atlas_frame(const rr_atlas *a,int i){(void)a;(void)i;return NULL;}

/* the boss's two sheets: Eternatus 100 px cell with its 66 rows from y 28; Eternamax 112 px cell with its 98 rows from y 9 */
static rr_frame frame_base={.src_w=100,.src_h=100,.off_x=2,.off_y=28,.w=97,.h=66},frame_max={.src_w=112,.src_h=112,.off_x=8,.off_y=9,.w=100,.h=98};
static rr_frame frame_plain={.src_w=96,.src_h=96,.w=96,.h=96};
static const rr_frame *answer(void){return B.s[1].mon.species==890?(B.s[1].mon.form>0&&B.s[1].sprite_key[0]=='M'?&frame_max:&frame_base):&frame_plain;}
const rr_frame *img_frame(const char *key,const char *name){(void)key;(void)name;return &frame_plain;}
static char drawn_key[80];static int n_drawn;static float drawn_x;
const rr_frame *img_anim_frame(const char *key,int frame){(void)frame;snprintf(drawn_key,sizeof drawn_key,"%s",key);return answer();}

bool img_has(const char *key){(void)key;return true;}
static int n_load,n_sound;
bool menu_sprite_load(menu_sprite *s,const menu_mon *m,bool player){(void)s;(void)m;(void)player;n_load++;return false;}
void menu_sprite_free(menu_sprite *s){(void)s;}
const rr_frame *menu_sprite_frame(const menu_sprite *s,uint32_t ms){(void)s;(void)ms;return &frame_plain;}
bool ba_release_graphics(void){return false;}
void ba_show(int battler){(void)battler;}
void ba_draw(ba_layer layer,const ba_mon field[4]){(void)layer;(void)field;}
bool ba_hidden(int battler){(void)battler;return false;}
void ui_play_sound(const char *key){if(strstr(key,"Transform"))n_sound++;}
static float cur_zoom=1;
void rr_set_zoom(float z,float cx,float cy){(void)cx;(void)cy;cur_zoom=z;}
void rr_rect(float x,float y,float w,float h,rr_color c){(void)x;(void)y;(void)w;(void)h;(void)c;}
void rr_draw_cropped(const rr_frame *f,float x,float y,int w,int h,const rr_draw_opts *o){(void)f;(void)x;(void)y;(void)w;(void)h;(void)o;}
void rr_draw(const rr_frame *f,float x,float y,const rr_draw_opts *o){(void)f;(void)y;(void)o;n_drawn++;drawn_x=x;}
void rr_set_tone(int r,int g,int b){(void)r;(void)g;(void)b;}
void rr_set_grey(int a){(void)a;}
void rr_circle(float x,float y,float r,rr_color c){(void)x;(void)y;(void)r;(void)c;}
int rr_frame_alpha(const rr_frame *f,int x,int y){(void)f;(void)x;(void)y;return 255;}
float ui_now(void){return 0;}
void chs_show(const char *a,const char *v){(void)a;(void)v;}
void chs_set_variant(const char *v){(void)v;}
void chs_hide(void){}
void chs_reset(void){}
const char *i18n_t(char *out,int n,const char *key,...){
 va_list ap;va_start(ap,key);(void)va_arg(ap,const char*);const char *v=va_arg(ap,const char*);va_end(ap);
 snprintf(out,n,"%s %s",strcmp(key,"battle:foePokemonWithAffix")?"Wild":"The opposing",v);return out;}
const char *i18n_ability_name(int id){(void)id;return "";}
bool ba_play(ba_kind kind,int id,int user,int target,const ba_mon field[4]){(void)kind;(void)id;(void)user;(void)target;(void)field;return false;}
bool ba_active(void){return false;}
void ba_update(float dt,const ba_mon field[4]){(void)dt;(void)field;}
bool chs_busy(void){return false;}
static char shown[8][160];static int n_shown;static bool shown_prompt;
void msgbox_show(msgbox *m,const char *t,float d,bool p){(void)m;(void)d;shown_prompt|=p;if(n_shown<8)snprintf(shown[n_shown],160,"%s",t);n_shown++;}
void msgbox_clear(msgbox *m){(void)m;}
static int done_after,done_calls;
bool msgbox_done(const msgbox *m){(void)m;return ++done_calls>=done_after;}
const char *msgbox_take_variant(msgbox *m){(void)m;return NULL;}
float text_draw(text_style st,float x,float y,const char *s,const text_opts *o){(void)st;(void)x;(void)y;(void)o;return (float)strlen(s)*4;}
float text_width(text_style st,const char *s,const text_opts *o){(void)st;(void)o;return (float)strlen(s)*4;}
text_opts text_defaults(void){text_opts o;memset(&o,0,sizeof o);return o;}
rr_color text_color(text_style s,bool shadow){(void)s;(void)shadow;return 0;}
int mui_reclaim_images(void) { return 0; }
void ba_debug_text(char* out, size_t n) { if (n) out[0] = 0; }
float ui_sound_seconds(const char *key){(void)key;return 0;}

static int checks;
#define CHECK(x) do{if(!(x)){fprintf(stderr,"over heaven view FAIL line %d: %s\n",__LINE__,#x);return 1;}checks++;}while(0)
static bool near(float a,float b){return fabsf(a-b)<=.01f;}
static void put(side *sd,int species){
 memset(sd,0,sizeof *sd);sd->present=sd->info_on=true;sd->sprite_on=true;sd->mon.species=species;sd->mon.level=100;sd->mon.max_hp=300;sd->mon.hp=300;sd->hp_shown=300;
 sd->scale=1;snprintf(sd->mon.name,sizeof sd->mon.name,"Yveltal");
}
static void start(bv_event ev){B.ev[0]=ev;B.n_ev=1;B.cur=0;B.step=0;B.t=0;n_shown=0;done_calls=0;shown_prompt=false;}
/* the trainer's sprite drawn now: how many draws and where (draw_trainers draws a JoJo one 1:1) */
static int trainer_draws(float *x){n_drawn=0;draw_trainers();if(x)*x=drawn_x;return n_drawn;}
#define LINE "This is... The World Over Heaven. I, DIO, can arrive at any reality I wish!"
int main(void){
 memset(&B,0,sizeof B);B.field_scale=1;
 put(side_of(0),445);put(side_of(2),717);put(side_of(3),716);
 B.setup.trainer=true;
 snprintf(B.setup.trainer_keys[0],sizeof B.setup.trainer_keys[0],"images/trainer/custom/dioheaven");
 snprintf(B.setup.trainer_name,sizeof B.setup.trainer_name,"DIO Over Heaven");
 snprintf(B.setup.trainer_line2,sizeof B.setup.trainer_line2,"%s",LINE);
 B.enemy_slide=0;field_zoom_on=1;field_zoom_cur=1;
 /* ---- 1: one foe column */
 float x1,y1,x3,y3;
 field_pos(side_of(2),false,&x1,&y1);field_pos(side_of(3),false,&x3,&y3);
 CHECK(near(x1,236)&&near(y1,84)&&near(x3,236)&&near(y3,84)&&!foe_doubles());
 CHECK(near(info_base_x(side_of(3),false),140));
 /* ---- 2: he slides in */
 B.trainer_visible=false;
 done_after=1;
 start((bv_event){.type=BEV_OVER_HEAVEN,.battler=2});
 run_event(10);
 CHECK(B.trainer_visible&&n_shown==0);
 float tx;CHECK(trainer_draws(&tx)==1&&!strcmp(drawn_key,"images/trainer/custom/dioheaven")&&tx>228+5);   /* still up and right of his place */
 int frames=1;
 done_after=1000000;
 while(B.over_heaven.stage<2&&frames<1000){run_event(10);frames++;if(B.over_heaven.stage<2)CHECK(n_shown==0);}
 CHECK(frames>=75&&frames<=76);
 /* ---- 3: his line, in the frame the slide ends */
 CHECK(n_shown==1&&!strcmp(shown[0],LINE)&&shown_prompt&&B.speaker&&!strcmp(B.speaker,"DIO Over Heaven"));
 CHECK(trainer_draws(&tx)==1&&near(tx,228));                                    /* on his platform while he speaks */
 for(int k=0;k<200;k++){run_event(10);CHECK(B.cur==0&&n_shown==1&&B.over_heaven.stage==2&&!foe_doubles());}
 /* ---- 4: the press; he slides out, then two columns */
 done_after=0;
 run_event(10);
 CHECK(B.over_heaven.stage==3&&B.cur==0&&!B.speaker);
 frames=1;
 while(B.cur<1&&frames<1000){run_event(10);frames++;if(B.cur<1)CHECK(!foe_doubles()&&B.trainer_visible);}
 CHECK(B.cur==1&&frames>=75&&frames<=76);
 CHECK(!B.trainer_visible&&trainer_draws(NULL)==0&&foe_doubles()&&B.over_heaven.stage==0);
 field_pos(side_of(2),false,&x1,&y1);field_pos(side_of(3),false,&x3,&y3);
 CHECK(near(x1,236-32)&&near(y1,84-8)&&near(x3,236+32)&&near(y3,84));
 CHECK(near(info_base_x(side_of(2),false),140)&&near(info_base_x(side_of(3),false),130));
 /* the player's side is not touched by it */
 CHECK(!B.late_double&&!player_doubles());
 /* ---- 5: no line, no text */
 B.foe_late_double=false;
 B.setup.trainer_line2[0]=0;done_after=1;
 start((bv_event){.type=BEV_OVER_HEAVEN,.battler=2});
 frames=0;while(B.cur<1&&frames<1000){run_event(10);frames++;}
 CHECK(B.cur==1&&n_shown==0&&frames>=148&&frames<=151&&foe_doubles());
 printf("over heaven view: %d checks, 0 failed\n",checks);
 return 0;
}

/* A Nemesis returning in a later run (a custom rematch's offer, BEV_INTRO_WILD b = 4): its introduction waits for A before "Fight it?"
 * (lorenzo 2026-12-01: "the text ... goes way too fast, there should be a press A to continue after the introduction of the nemesis").
 * An ordinary wild intro and a trainer's still go on by themselves (upstream's showText with a 1500 ms wait). Custom content, no upstream
 * counterpart for the offer. The real battle_view.c with recording stand-ins (the stubs are over_heaven_view_test's). */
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
int mui_reclaim_images(void) { return 0; }
void ba_debug_text(char* out, size_t n) { if (n) out[0] = 0; }
float ui_sound_seconds(const char *key){(void)key;return 0;}

static int checks;
#define CHECK(x) do{if(!(x)){fprintf(stderr,"nemesis intro view FAIL line %d: %s\n",__LINE__,#x);return 1;}checks++;}while(0)

/* plays one BEV_INTRO_WILD to its first message; true when that message asked for a button */
static bool intro_prompts(int a,int b,const char *text){
 memset(&B,0,sizeof B);
 B.s[1].mon.species=25;B.s[1].mon.level=50;B.s[1].mon.max_hp=B.s[1].mon.hp=100;B.s[1].hp_shown=100;snprintf(B.s[1].mon.name,sizeof B.s[1].mon.name,"Pikachu");
 B.ev[0]=(bv_event){.type=BEV_INTRO_WILD,.battler=BV_ENEMY,.a=a,.b=b,.text=text};B.n_ev=1;
 n_shown=0;shown_prompt=false;done_after=1000000;done_calls=0;
 for(int i=0;i<400&&n_shown==0;i++)run_event(5);
 return n_shown>0&&shown_prompt;
}

int main(void){
 CHECK(intro_prompts(0,4,"Your Nemesis Pikachu is back for revenge!"));
 CHECK(!strcmp(shown[0],"Your Nemesis Pikachu is back for revenge!"));
 CHECK(!intro_prompts(0,0,NULL));                       /* a wild Pokemon's "A wild X appeared!" */
 CHECK(n_shown==1&&strstr(shown[0],"Pikachu"));
 CHECK(!intro_prompts(1,0,"Youngster Joey would like to battle!"));   /* a trainer's */
 printf("nemesis_intro_view_test: %d checks, 0 failed\n",checks);
 return 0;
}

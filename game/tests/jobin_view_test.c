/* Jobin's duel on the battle screen (lorenzo's custom encounter; his playtest notes, 2026-11-23). The real renderer is run with recording stand-ins:
 *   1  the info boxes: while the duel is on only its own two boxes are drawn (the lead, still out after a wild wave, has no box over the Grip and
 *      Suspicion: its HP and EXP labels and numbers ran into them), and the lead's box is back once the duel ends
 *   2  the player's box: "Suspicion" on the row where the HP numbers are, its percentage right-aligned at the row's end, no Grip numbers (they shared
 *      the row and ran into the label), so the two texts never overlap, at 0% and at 100%
 *   3  BEV_JOBIN_FAINT ("there is no standard ko animation like in battle when either of the beetles reaches 0 grip"): after the Grip bar has finished
 *      moving, the beetle's cry, 250 ms later the faint sound and a 150 px sink over 500 ms (BEV_FAINT's timing), cut at its spot; then it is not drawn
 *      and stays gone (and out of the move animations' field); the other beetle is untouched; the duel's end clears it
 *   4  the round's choice is the fight menu with the duel's four moves (bv_ask_duel_move)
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
static rr_frame frame_plain={.src_w=64,.src_h=64,.w=64,.h=64};
/* the "Lv." label is 8 px wide in the pack: the name row stops short of it (a 64 px label would leave a name no room at all) */
static rr_frame frame_lv={.src_w=8,.src_h=7,.w=8,.h=7};
const rr_frame *img_frame(const char *key,const char *name){(void)name;return key&&strstr(key,"overlay_lv")?&frame_lv:&frame_plain;}
const rr_frame *img_anim_frame(const char *key,int frame){(void)key;(void)frame;return &frame_plain;}
bool img_has(const char *key){(void)key;return true;}
static int n_lead_labels,n_pbinfo_player,n_numbers;
void img_draw(const char *key,const char *frame,float x,float y,float ox,float oy){
 (void)frame;(void)x;(void)y;(void)ox;(void)oy;
 if(strstr(key,"overlay_hp_label")||strstr(key,"overlay_exp_label"))n_lead_labels++;
 if(!strcmp(key,"images/ui/pbinfo_player"))n_pbinfo_player++;
 if(!strcmp(key,"images/ui/numbers"))n_numbers++;
}
void img_draw_opts(const char *key,const char *frame,float x,float y,const rr_draw_opts *o){(void)o;img_draw(key,frame,x,y,0,0);}
bool menu_sprite_load(menu_sprite *s,const menu_mon *m,bool player){(void)s;(void)m;(void)player;return false;}
void menu_sprite_free(menu_sprite *s){(void)s;}
const rr_frame *menu_sprite_frame(const menu_sprite *s,uint32_t ms){(void)s;(void)ms;return &frame_plain;}
bool ba_release_graphics(void){return false;}
void ba_show(int battler){(void)battler;}
void ba_draw(ba_layer layer,const ba_mon field[4]){(void)layer;(void)field;}
bool ba_hidden(int battler){(void)battler;return false;}
static char sounds[8][32];static int n_sounds;
void ui_play_sound(const char *key){if(n_sounds<8)snprintf(sounds[n_sounds],32,"%s",key);n_sounds++;}
void rr_set_zoom(float z,float cx,float cy){(void)z;(void)cx;(void)cy;}
void rr_rect(float x,float y,float w,float h,rr_color c){(void)x;(void)y;(void)w;(void)h;(void)c;}
static int n_cropped,n_full;static float cropped_y;static int cropped_h;
void rr_draw_cropped(const rr_frame *f,float x,float y,int w,int h,const rr_draw_opts *o){(void)f;(void)x;(void)w;(void)o;n_cropped++;cropped_y=y;cropped_h=h;}
void rr_draw(const rr_frame *f,float x,float y,const rr_draw_opts *o){(void)f;(void)x;(void)y;(void)o;n_full++;}
void rr_set_tone(int r,int g,int b){(void)r;(void)g;(void)b;}
void rr_set_grey(int a){(void)a;}
void rr_circle(float x,float y,float r,rr_color c){(void)x;(void)y;(void)r;(void)c;}
int rr_frame_alpha(const rr_frame *f,int x,int y){(void)f;(void)x;(void)y;return 255;}
static double g_now=1000;float ui_now(void){return (float)g_now;}
void chs_show(const char *a,const char *v){(void)a;(void)v;}
void chs_set_variant(const char *v){(void)v;}
void chs_hide(void){}
void chs_reset(void){}
const char *i18n_t(char *out,int n,const char *key,...){
 snprintf(out,n,"%s",strstr(key,"hud.grip")?"Grip":strstr(key,"hud.suspicion")?"Suspicion":"");return out;}
const char *i18n_ability_name(int id){(void)id;return "";}
bool ba_play(ba_kind kind,int id,int user,int target,const ba_mon field[4]){(void)kind;(void)id;(void)user;(void)target;(void)field;return false;}
bool ba_active(void){return false;}
void ba_update(float dt,const ba_mon field[4]){(void)dt;(void)field;}
bool chs_busy(void){return false;}
void msgbox_show(msgbox *m,const char *t,float d,bool p){(void)m;(void)t;(void)d;(void)p;}
void msgbox_clear(msgbox *m){(void)m;}
bool msgbox_done(const msgbox *m){(void)m;return true;}
const char *msgbox_take_variant(msgbox *m){(void)m;return NULL;}
/* the texts drawn, with where they start and how wide they are (4 px a character, as text_width says) */
typedef struct{char s[32];float x,y,w;}text_call;
static text_call texts[32];static int n_texts;
float text_draw(text_style st,float x,float y,const char *s,const text_opts *o){(void)st;(void)o;
 if(n_texts<32){snprintf(texts[n_texts].s,32,"%s",s);texts[n_texts].x=x;texts[n_texts].y=y;texts[n_texts].w=(float)strlen(s)*4;n_texts++;}return (float)strlen(s)*4;}
float text_height(text_style st,const char *s,const text_opts *o){(void)st;(void)s;(void)o;return 45;}
float text_width(text_style st,const char *s,const text_opts *o){(void)st;(void)o;return (float)strlen(s)*4;}
text_opts text_defaults(void){text_opts o;memset(&o,0,sizeof o);return o;}
rr_color text_color(text_style s,bool shadow){(void)s;(void)shadow;return 0;}
int mui_reclaim_images(void) { return 0; }
void ba_debug_text(char* out, size_t n) { if (n) out[0] = 0; }
float ui_sound_seconds(const char *key){(void)key;return 0;}
void ui_play_select(void){ui_play_sound("ui/select");}
void ui_play_error(void){ui_play_sound("ui/error");}
static int n_windows;static float win_x[4],win_w[4],win_y[4];
void ui_window(float x,float y,float w,float h,win_variant v){(void)h;(void)v;if(n_windows<4){win_x[n_windows]=x;win_y[n_windows]=y;win_w[n_windows]=w;}n_windows++;}
void ui_cursor(float x,float y){(void)x;(void)y;}
bool msgbox_input(msgbox *m,ui_button b){(void)m;(void)b;return false;}
const char *i18n_move_name(int id){(void)id;return "LeadMove";}

static int n_duel_picks,duel_picked=-1,duel_arg;static void *duel_got_arg;
static void on_duel_pick(int move,void *arg){n_duel_picks++;duel_picked=move;duel_got_arg=arg;}
static int checks;
#define CHECK(x) do{if(!(x)){fprintf(stderr,"jobin view FAIL line %d: %s\n",__LINE__,#x);return 1;}checks++;}while(0)
static const text_call *text_of(const char *s){for(int i=0;i<n_texts;i++)if(!strcmp(texts[i].s,s))return &texts[i];return NULL;}
static void boxes(void){n_lead_labels=n_pbinfo_player=n_numbers=n_texts=0;draw_info_boxes();}
static void start(bv_event ev){B.ev[0]=ev;B.n_ev=1;B.cur=0;B.step=0;B.t=0;n_sounds=0;}
/* runs the event in 16 ms frames (the clock too) until it is done; the frames it took */
static int play(void){int f=0;while(B.cur==0&&f<500){g_now+=16;run_event(16);f++;}return f;}
int main(void){
 memset(&B,0,sizeof B);B.field_scale=1;
 /* the lead is still out after a wild wave: its box is there before the duel */
 side *lead=side_of(0);lead->present=lead->info_on=true;lead->sprite_on=true;lead->mon.species=25;lead->mon.level=30;lead->mon.max_hp=60;lead->hp_shown=60;lead->scale=1;
 snprintf(lead->mon.name,sizeof lead->mon.name,"Pikachu");
 boxes();CHECK(n_lead_labels==2&&n_pbinfo_player==1);
 bv_mon mine,his;memset(&mine,0,sizeof mine);memset(&his,0,sizeof his);mine.species=557;his.species=127;
 strcpy(mine.name,"Dwebble");strcpy(his.name,"Pinsir");
 g_now=1000;bv_jobin_start(&mine,&his,100,100,0);
 /* ---- 1, 2: only the duel's boxes; the Suspicion row */
 boxes();
 CHECK(n_lead_labels==0&&n_numbers==0);   /* nothing of the lead's box, and no Grip numbers */
 CHECK(n_pbinfo_player==1);               /* the duel's own player box */
 CHECK(text_of("Pikachu")==NULL&&text_of("Dwebble")&&text_of("Pinsir"));
 {const text_call *l=text_of("Suspicion"),*v=text_of("0%");
  CHECK(l&&v&&fabsf(l->y-v->y)<0.01f&&l->x+l->w<v->x);
  CHECK(fabsf(v->x+v->w-(310-11))<0.01f);}   /* right-aligned where the HP numbers end */
 g_now=1100;bv_jobin_set(100,65,100);g_now=1800;boxes();
 {const text_call *l=text_of("Suspicion"),*v=text_of("100%");
  CHECK(l&&v&&l->x+l->w<v->x&&fabsf(v->x+v->w-(310-11))<0.01f);}
 /* ---- 3: his beetle faints; the bar moved 200 ms ago, so the cry waits for the rest of the 600 ms */
 g_now=2000;bv_jobin_set(100,0,40);
 n_full=n_cropped=0;draw_jobin_spot(1);CHECK(n_full==1&&n_cropped==0);
 start((bv_event){.type=BEV_JOBIN_FAINT,.a=1});
 g_now+=16;run_event(16);CHECK(n_sounds==0);                       /* the bar is still moving */
 while(n_sounds==0&&g_now<5000){g_now+=16;run_event(16);}
 CHECK(g_now>=2000+600&&g_now<2000+600+40&&!strcmp(sounds[0],"cry/127"));
 const double cry_at=g_now;
 while(n_sounds<2&&g_now<5000){g_now+=16;run_event(16);}
 CHECK(!strcmp(sounds[1],"se/faint")&&g_now-cry_at>=250&&g_now-cry_at<250+40);
 g_now+=16;run_event(16);g_now+=16*10;run_event(16*10);
 CHECK(B.jobin.drop[1]>0&&B.jobin.drop[1]<150&&B.jobin.drop[0]==0);
 n_full=n_cropped=0;draw_jobin_spot(1);CHECK(n_cropped==1&&n_full==0&&cropped_h>0&&cropped_h<64);   /* sinking, cut at its spot */
 CHECK(fabsf(cropped_y-(JOBIN_SPOT_Y(1)-64*B.jobin.scale[1]+B.jobin.drop[1]))<0.01f||B.jobin.scale[1]==0);
 n_full=n_cropped=0;draw_jobin_spot(0);CHECK(n_full==1&&n_cropped==0);                              /* yours untouched */
 {const int f=play();CHECK(f>0&&f<60&&B.cur==1);}
 CHECK(fabsf(B.jobin.drop[1]-150)<0.01f);
 n_full=n_cropped=0;draw_jobin_spot(1);CHECK(n_full==0&&n_cropped==0);   /* gone */
 g_now+=3000;n_full=n_cropped=0;draw_jobin_spot(1);CHECK(n_full==0&&n_cropped==0);   /* and stays gone */
 {ba_mon af[4];anim_field(af);CHECK(!af[2].visible&&af[0].visible);}
 /* the faint with no duel does nothing and ends at once */
 bv_jobin_end();CHECK(B.jobin.drop[1]==0);
 start((bv_event){.type=BEV_JOBIN_FAINT,.a=0});run_event(16);CHECK(B.cur==1&&n_sounds==0);
 /* ---- 1 again: the lead's own box is back after the duel */
 boxes();CHECK(n_lead_labels==2&&text_of("Pikachu"));
 /* your beetle fainting, with the bar long settled: the cry at once */
 g_now=10000;bv_jobin_start(&mine,&his,0,30,10);
 start((bv_event){.type=BEV_JOBIN_FAINT,.a=0});g_now+=16;run_event(16);CHECK(n_sounds==1&&!strcmp(sounds[0],"cry/557"));
 play();CHECK(fabsf(B.jobin.drop[0]-150)<0.01f&&B.jobin.drop[1]==0);
 /* ---- 4 the round is the battle's own fight menu (lorenzo 2026-11-23: "the standard battle screen, where horn lock dig in flank and stand trick
  *      substitute the 4 moves of the pokemon"): straight to the moves, the four names in the move cells, the move's text where a description is, no
  *      type/PP window, B does not leave it, a move that is not allowed plays the error sound, A takes the one under the cursor once */
 bv_jobin_end();bv_jobin_start(&mine,&his,100,100,0);
 lead->mon.n_moves=2;lead->mon.moves[0]=33;lead->mon.moves[1]=45;
 {bv_duel_moves dm={{"Horn Lock","Dig In","Flank","Stand Trick"},{"Beats Flank","Beats Horn Lock","Beats Dig In","Raises Suspicion"},{true,false,true,true}};
  B.mode=M_COMMAND;B.move_cursor=0;
  bv_ask_duel_move(&dm,on_duel_pick,&duel_arg);
  dm.name[0]="changed";   /* the strings are copied */
  CHECK(B.mode==M_FIGHT&&B.duel.on);
  n_texts=0;n_windows=0;draw_fight_menu(false);
  CHECK(n_windows==1&&win_x[0]==0&&win_w[0]==320&&win_y[0]==-48);   /* one bar across the screen, not the moves' and the type/PP's two */
  CHECK(text_of("Horn Lock")&&text_of("Dig In")&&text_of("Flank")&&text_of("Stand Trick")&&!text_of("changed")&&!text_of("-"));
  CHECK(!text_of("PP")&&n_texts==4);   /* only the four names: no type, PP, power or accuracy of the lead's moves */
  CHECK(!bv_input(NULL,BTN_CANCEL)&&B.mode==M_FIGHT);
  B.move_cursor=1;n_sounds=0;
  bv_input(NULL,BTN_ACTION);CHECK(n_duel_picks==0&&B.mode==M_FIGHT&&n_sounds==1&&!strcmp(sounds[0],"ui/error"));
  B.move_cursor=3;n_texts=0;draw_move_details();CHECK(n_texts==1&&text_of("Raises Suspicion"));
  CHECK(bv_input(NULL,BTN_ACTION)&&n_duel_picks==1&&duel_picked==3&&duel_got_arg==&duel_arg&&B.mode==M_IDLE&&!B.duel.on);
  bv_input(NULL,BTN_ACTION);CHECK(n_duel_picks==1);   /* once */
  /* a pokemon's fight menu after it has its own moves back */
  B.mode=M_FIGHT;n_texts=0;n_windows=0;draw_fight_menu(false);CHECK(!text_of("Horn Lock")&&n_windows==2);}
 /* ---- 5 the beetles stand JOBIN_INSET (2 px) in from the ordinary battle's spots (106 and 236), toward the drum's centre (lorenzo 2026-12-01) */
 CHECK(JOBIN_SPOT_X(0)==108.0f&&JOBIN_SPOT_X(1)==234.0f);
 {ba_mon af[4];bv_jobin_end();bv_jobin_start(&mine,&his,100,100,0);anim_field(af);CHECK(af[0].x==108.0f&&af[2].x==234.0f);}   /* the animations aim there too */
 printf("jobin view: %d checks passed\n",checks);
 return 0;
}

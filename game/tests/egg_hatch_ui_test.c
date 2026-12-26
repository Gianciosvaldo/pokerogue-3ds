/* Actual hatch screen, with draw calls recorded instead of a GPU. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../source/egg_hatch_screen.c"
const rr_draw_opts RR_DEFAULT_OPTS={0,0,1,1,0,0xffffffff};
static ui_screen *top;static menu_mon loaded;static rr_frame frame;
static int eggs,cracks,mons,pops,frees,done_count,neutral;
static int panel,chart,fill;static float atk_x,spatk_x,atk_y,value_y;static char labels[2048];static bool repeating;
void ui_push(ui_screen *s){assert(!top);top=s;}
void ui_pop(void){ui_screen *s=top;assert(s);top=NULL;pops++;s->leave(s);}
bool ui_input_repeating(void){return repeating;}
static float real_ms;
float ui_real_now(void){return real_ms;}   /* the clock the Pokemon's frames run on: not the game speed's (ui.h) */
void ui_play_sound(const char *s){assert(s);}
void mui_set_origin(rr_screen s,int x,int y){(void)s;(void)x;(void)y;}
void rr_rect(float x,float y,float w,float h,rr_color c){if(c==RR_RGBA(0x60,0x6c,0x78,255))neutral++;if(c==RR_RGBA(32,43,56,255))panel++;
 if(c==RR_RGBA(22,38,55,255))chart++;
 if(c==RR_RGBA(62,155,114,255))fill++;
 (void)x;(void)y;(void)w;(void)h;(void)c;}
const char* const menu_nature_keys[25]={"hardy","lonely","brave","adamant"};
const char* mui_t(const char *s){return s;}
const char* i18n_move_name(int id){assert(id==33);return "Tackle";}
int mui_text_o(mui_style s,float x,float y,float ox,float oy,const char *text){assert(text);strncat(labels,text,sizeof labels-strlen(labels)-1);strncat(labels,";",sizeof labels-strlen(labels)-1);return 0;}
int mui_text_width(mui_style s,const char *text){return (int)strlen(text)*8;}
int mui_text_c(mui_style s,float x,float y,const char *text,rr_color color,rr_color shadow){
 if(!strcmp(text,"ATK")){atk_x=x;atk_y=y;}
 if(!strcmp(text,"SP.ATK"))spatk_x=x;
 if(!strcmp(text,"25 (+25)"))value_y=y;
 assert(color==RR_RGBA(248,248,248,255)||color==RR_RGBA(255,216,112,255));
 assert(shadow==RR_RGBA(16,24,32,255));
 return mui_text_o(s,x,y,0,0,text);
}
void mui_window(float x,float y,float w,float h){(void)x;(void)y;(void)w;(void)h;}
int mui_text(mui_style s,float x,float y,const char *text){assert(text);strncat(labels,text,sizeof labels-strlen(labels)-1);strncat(labels,";",sizeof labels-strlen(labels)-1);(void)s;(void)x;(void)y;return 0;}
bool mui_image(const char *key,const char *f,float x,float y,float ox,float oy){
 assert(f);if(!strcmp(key,"egg/egg"))eggs++;else if(!strcmp(key,"egg/egg_crack"))cracks++;else assert(0);
 (void)x;(void)y;(void)ox;(void)oy;return true;
}
const char* i18n_species_name(int id){assert(id>0);return "Hatched Pokemon";}
bool menu_sprite_load(menu_sprite *s,const menu_mon *m,bool back){assert(!back);loaded=*m;s->n=1;return true;}
void menu_sprite_free(menu_sprite *s){frees++;memset(s,0,sizeof *s);}
static uint32_t frame_ms;
const rr_frame *menu_sprite_frame(const menu_sprite *s,uint32_t ms){assert(s->n==1);frame_ms=ms;return &frame;}
void rr_draw(const rr_frame *f,float x,float y,const rr_draw_opts *o){assert(f==&frame&&x==160&&y==90&&o->origin_x==.5f);mons++;}
static void done(void *arg){assert(arg==&done_count&&!top);done_count++;}
static void draw_top(void){top->draw(top,RR_TOP);top->draw(top,RR_BOTTOM);}
int main(void){
 for(int variant=0;variant<3;variant++){
  gc_event e={.kind=GC_EV_EGG_HATCH,.a=25,.b=3,.c=1,.egg_tier=2,.egg_shiny=true,.egg_variant=variant,.egg_nature=3,.egg_move=33,.egg_move_rare=true,.egg_ivs={31,25,18,8,15,20}};
  egg_hatch_open(&e,done,&done_count);
  assert(E.mon.nature==3&&E.mon.ivs[0]==31&&E.egg_move==33&&E.rare);
  assert(loaded.species==25&&loaded.form==3&&loaded.gender==1&&loaded.shiny&&loaded.variant==variant);
  int before=mons;draw_top();assert(mons==before&&eggs>0);
  top->update(top,2100);int old=cracks;draw_top();assert(cracks==old+1&&mons==before);
  repeating=true;top->input(top,BTN_ACTION);assert(!E.revealed);repeating=false;
  real_ms=10000;   /* the real clock at the reveal */
  if(variant==0)top->input(top,BTN_CANCEL);else top->update(top,3000);
  assert(E.revealed);labels[0]=0;draw_top();assert(mons==before+1);
  assert(strstr(labels,"Nature: nature:adamant")&&strstr(labels,"Rare egg move: Tackle")&&strstr(labels,"31 (+31)")&&strstr(labels,"SP.ATK")&&neutral>0);
  assert(panel>0&&chart>0&&fill>0&&spatk_x+48<atk_x&&value_y-atk_y>=16);
  top->input(top,BTN_ACTION);assert(top); /* reveal must remain visible */
  /* the Pokemon's frames come from real time since the reveal (250 ms here), not from the screen's own clock (400 ms of game time, three times as fast as real at Normal) */
  top->update(top,400);real_ms=10250;draw_top();assert(frame_ms==250&&E.time==400);
  top->update(top,500);top->input(top,BTN_ACTION);assert(!top);
 }
 assert(done_count==3&&pops==3&&frees==3);
 /* by touch alone: a tap reveals, a second one is refused during the dwell, a third continues */
 gc_event t={.kind=GC_EV_EGG_HATCH,.a=25,.egg_tier=2,.egg_nature=3};
 egg_hatch_open(&t,done,&done_count);assert(top->touch);
 top->touch(top,1,1);assert(E.revealed);
 top->touch(top,160,210);assert(top);
 top->update(top,500);top->touch(top,319,239);assert(!top&&done_count==4&&pops==4&&frees==4);
 puts("Egg hatch UI: egg/cracks/reveal, exact appearance, skip/dwell, continuation and taps passed");
 return 0;
}

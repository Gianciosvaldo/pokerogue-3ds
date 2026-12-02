/* Real top-bar draw path remains visible during events and between turns. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifndef BV_FILE
#define BV_FILE "../source/battle_view.c"
#endif
#include BV_FILE
const rr_draw_opts RR_DEFAULT_OPTS={0,0,1,1,0,0xffffffff};
static rr_frame icon;static int icons,rects;static char title[40];
/* the foe bar's holder icons (menu_draw_icon_scaled): where, at what scale, and for which species */
static struct{int species;float x,y,scale;bool fusion;int fusion_species;bool shiny;int variant;}holders[40];static int nholders;
static struct{float x;}items[40];static int nitems;
void menu_draw_icon_scaled(const menu_mon *m,float x,float y,float ox,float oy,float scale){
 assert(nholders<40);holders[nholders].species=m->species;holders[nholders].x=x;holders[nholders].y=y;holders[nholders].scale=scale;
 holders[nholders].fusion=m->fusion;holders[nholders].fusion_species=m->fusion_species;holders[nholders].shiny=m->shiny;holders[nholders++].variant=m->variant;(void)ox;(void)oy;}
const rr_frame *mui_frame(const char *atlas,const char *key){assert(!strcmp(atlas,"items")&&key);return &icon;}
void rr_draw(const rr_frame *f,float x,float y,const rr_draw_opts *o){assert(f==&icon);icons++;assert(nitems<40);items[nitems++].x=x;}
static struct{float x,y,w,h;}rect_at[64];
void rr_rect(float x,float y,float w,float h,rr_color color){assert(rects<64);rect_at[rects].x=x;rect_at[rects].y=y;rect_at[rects].w=w;rect_at[rects++].h=h;}
text_opts text_defaults(void){return (text_opts){0};}
float text_draw(text_style style,float x,float y,const char *text,const text_opts *o){if(!strcmp(text,"Key items")||!strcmp(text,"Foe items"))snprintf(title,sizeof title,"%s",text);return 0;}
int mui_reclaim_images(void) { return 0; } /* battle_view.c frees the menus' idle icon sheets before giving up on a sprite */
void ba_debug_text(char* out, size_t n) { if (n) out[0] = 0; } /* battle_view.c's debug row asks battle_anim.c */
int main(void){
 bv_item foe={"foe",2,"Enemy item",""},key={"key",1,"Key item",""};
 memset(&B,0,sizeof B);bv_set_item_bars(&foe,1,&key,1,7);draw_top_bar();assert(!rects&&!icons);
 B.begun=true;
 for(int mode=M_IDLE;mode<=M_FIGHT;mode++)for(int bar=0;bar<2;bar++){
  B.mode=mode;B.bar=bar;icons=rects=0;title[0]=0;draw_top_bar();
  assert(icons==1&&rects>=2&&!strcmp(title,bar?"Key items":"Foe items"));
 }
 B.mode=M_IDLE;B.bar=1;B.bar_sel=0;B.bar_open=true;
 bv_set_item_bars(NULL,0,&key,1,8);icons=rects=0;draw_top_bar();assert(icons==1&&B.n_foe==0&&B.n_key==1&&B.opts.party_luck==8);
 bv_set_item_bars(NULL,0,NULL,0,0);assert(B.bar_sel==-1&&!B.bar_open);
 /* a double battle's foe bar: each item has its holder's icon beside it, not over it, and the cells are wide enough for both */
 {
  enum{N=10};bv_item d[N];
  for(int i=0;i<N;i++)d[i]=(bv_item){"foe",1,"Enemy item","",{.species=i<5?445:94}};
  d[3].holder.fusion_species=94;d[3].holder.shiny=true;d[3].holder.variant=2;   /* a fused, shiny holder keeps its look */
  memset(&B,0,sizeof B);B.begun=true;B.mode=M_COMMAND;B.bar=0;
  bv_set_item_bars(d,N,NULL,0,0);
  assert(bar_has_holders()&&tbar_cell()==TBAR_CELL+TBAR_HOLDER_W&&tbar_icons()==12*TBAR_CELL/tbar_cell());
  icons=rects=nholders=nitems=0;draw_top_bar();
  assert(icons==tbar_icons()&&nholders==tbar_icons());
  for(int i=0;i<nholders;i++){
   assert(holders[i].species==(i<5?445:94)&&holders[i].scale==TBAR_HOLDER_SCALE);
   assert(holders[i].x-items[i].x>=24);                      /* right of the item's 24 px: never on it */
   assert(holders[i].x+16*TBAR_HOLDER_SCALE<=items[i].x+tbar_cell());   /* and inside its own cell */
   if(i)assert(items[i].x-items[i-1].x==tbar_cell());       /* every cell the same width */
  }
  /* a fused, shiny holder is drawn as it looks */
  assert(holders[3].fusion&&holders[3].fusion_species==94&&holders[3].shiny&&holders[3].variant==2);
  assert(!holders[2].fusion&&!holders[2].shiny&&!holders[4].fusion);
  /* the cursor's frame is the whole cell, item and holder */
  B.bar_sel=2;icons=rects=0;draw_top_bar();
  {int top=-1;for(int i=0;i<rects;i++)if(rect_at[i].h==1&&rect_at[i].w==tbar_cell())top=i;
   assert(top>=0&&rect_at[top].x==TBAR_X+TBAR_ICONS_X+2*tbar_cell());}
  /* the cursor past the visible ones scrolls the bar by cells of that width, and the last cell stays in the bar */
  B.bar_sel=N-1;assert(tbar_first()==N-tbar_icons());
  icons=nholders=nitems=0;draw_top_bar();
  assert(icons==tbar_icons()&&nholders==tbar_icons()&&holders[nholders-1].species==94);
  assert(items[nitems-1].x+tbar_cell()<=TBAR_X+TBAR_W);
  /* the same items with nobody holding them (a single battle, tokens): plain cells and no icons */
  for(int i=0;i<N;i++)memset(&d[i].holder,0,sizeof d[i].holder);
  bv_set_item_bars(d,N,NULL,0,0);
  assert(!bar_has_holders()&&tbar_cell()==TBAR_CELL&&tbar_icons()==12);
  B.bar_sel=-1;icons=nholders=nitems=0;draw_top_bar();
  assert(icons==N&&nholders==0);   /* all ten: they fit in the 12 cells */
  /* a bar of one holder-less token beside held items still gives every cell room (the columns stay put) */
  d[0].holder.species=0;for(int i=1;i<N;i++)d[i].holder.species=445;
  bv_set_item_bars(d,N,NULL,0,0);icons=nholders=nitems=0;draw_top_bar();
  assert(tbar_cell()==TBAR_CELL+TBAR_HOLDER_W&&nholders==tbar_icons()-1);
  /* the key-items bar has no holders even when the foe's does */
  B.bar=1;assert(!bar_has_holders());
 }
 puts("Persistent key/foe item bars: event, idle, command, fight and stock refresh, and the doubles foe bar's holder icons, passed");return 0;
}

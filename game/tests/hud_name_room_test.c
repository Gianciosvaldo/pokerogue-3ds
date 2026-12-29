/* The name row of a battle info box: the name, the gender sign and a Tera icon end before the "Lv." label (lorenzo 2026-12-29: "long fusion names get the
 * last letters covered by the gender symbol above the HP bar"). Upstream's name limit (BattleInfo.updateNameText: 60 less the sign, a fusion's and a shiny's 8,
 * less (digits - 3) * 8) lets a name of a one-digit level reach 70 px, then the sign takes 6: 76 px, and the box has 71.5 before its label (player: name at -115,
 * label at -41 + 5.5 - 8; foe: -124 and -50). On the console the "Lv." was drawn over the sign and the end of the name.
 * The real draw_player_info / draw_enemy_info are run with a recording stand-in for the drawing calls and a font of 5 px letters (3 for ".") and a 6 px
 * sign (pkmnems at 8 px: the real font's advances are 5 for letters, 3 for ".", 6 for the sign). Checked for every level length, gender, shiny, Tera,
 * boss and side: the row ends 2 px short of the label wherever the label is drawn, and where upstream's limit already left room the name is as it was.
 * Run: make hud_name_room_test && build/hud_name_room_test */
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

/* every picture is 8 x 8 (the Lv. label is 8 x 7 in the pinned art; the Tera icon is drawn at half size: TERA_ICON_W) */
static rr_frame frame8={.src_w=8,.src_h=8};
const rr_frame *img_frame(const char *key,const char *name){(void)key;(void)name;return &frame8;}
typedef struct{char key[160];float x;}img_call;
static img_call imgs[64];static int ni;
void img_draw(const char *key,const char *frame,float x,float y,float ox,float oy){(void)frame;(void)y;(void)ox;(void)oy;assert(ni<64);snprintf(imgs[ni].key,sizeof imgs[ni].key,"%s",key);imgs[ni].x=x;ni++;}
void img_draw_opts(const char *key,const char *frame,float x,float y,const rr_draw_opts *o){(void)o;img_draw(key,frame,x,y,0,0);}
void rr_rect(float x,float y,float w,float h,rr_color c){(void)x;(void)y;(void)w;(void)h;(void)c;}
void rr_draw_cropped(const rr_frame *f,float x,float y,int w,int h,const rr_draw_opts *o){(void)f;(void)x;(void)y;(void)w;(void)h;(void)o;}
static float tera_x;static int tera_draws;
void rr_draw(const rr_frame *f,float x,float y,const rr_draw_opts *o){(void)f;(void)y;(void)o;tera_x=x;tera_draws++;}
void rr_set_tone(int r,int g,int b){(void)r;(void)g;(void)b;}
void rr_set_grey(int a){(void)a;}
void rr_circle(float x,float y,float r,rr_color c){(void)x;(void)y;(void)r;(void)c;}
text_opts text_defaults(void){text_opts o;memset(&o,0,sizeof o);return o;}
rr_color text_color(text_style s,bool shadow){(void)s;(void)shadow;return 0;}
/* pkmnems at 8 px: 5 for a letter, 3 for a full stop, 6 for the gender sign (3 bytes of UTF-8) */
static float width_of(const char *s){float w=0;for(;*s;s++){unsigned char c=(unsigned char)*s;if((c&0xC0)==0x80)continue;w+=c>=0xE0?6:c=='.'?3:5;}return w;}
float text_width(text_style st,const char *s,const text_opts *o){(void)st;(void)o;return width_of(s);}
typedef struct{float x;char text[BV_NAME_BYTES];}text_call;
static text_call texts[8];static int nt;
float text_draw(text_style st,float x,float y,const char *s,const text_opts *o){(void)st;(void)y;(void)o;if(nt<8){texts[nt].x=x;snprintf(texts[nt].text,sizeof texts[nt].text,"%s",s);nt++;}return width_of(s);}

const char* gm_enum_lower(gm_enum e,int value,char* out,int n){(void)e;snprintf(out,n,"type%d",value);return out;}
int mui_reclaim_images(void){return 0;}
void ba_debug_text(char* out,size_t n){if(n)out[0]=0;}

static int checks;
#define CHECK(x) do{if(!(x)){fprintf(stderr,"hud name room FAIL line %d: %s\n",__LINE__,#x);return 1;}checks++;}while(0)
static void reset(void){ni=nt=tera_draws=0;}
static float label_x(void){for(int i=0;i<ni;i++)if(!strcmp(imgs[i].key,"images/ui/text_images/en/battle_ui/overlay_lv"))return imgs[i].x;return -1e9f;}

static void mon(bv_mon *m,const char *name,int level,int gender,bool shiny,bool tera,bool boss){
 memset(m,0,sizeof *m);m->species=6;m->level=level;m->gender=gender;m->shiny=shiny;m->terastallized=tera;m->tera_type=POKEMON_TYPE_FIRE;m->boss=boss;
 m->max_hp=100;m->hp=100;snprintf(m->name,sizeof m->name,"%s",name);
}
/* one box through the real renderer: where its row ends (name, sign, icon) and where its label starts */
typedef struct{float name_x,end,label_left;char name[BV_NAME_BYTES];bool sign;}row;
static row draw(const bv_mon *m,bool player){
 memset(&B,0,sizeof B);side *sd=side_of(player?0:1);memset(sd,0,sizeof *sd);sd->present=sd->info_on=true;sd->mon=*m;sd->hp_shown=(float)m->hp;
 reset();if(player)draw_player_info(sd);else draw_enemy_info(sd);
 row r;memset(&r,0,sizeof r);
 r.name_x=texts[0].x;snprintf(r.name,sizeof r.name,"%s",texts[0].text);
 r.sign=nt>1;r.end=texts[0].x+width_of(texts[0].text)+(r.sign?width_of(texts[1].text):0);
 if(m->terastallized&&tera_draws)r.end=tera_x+TERA_ICON_W;
 r.label_left=label_x()-8;   /* drawn right-aligned (origin 1): its left edge is 8 px (the frame) before x */
 return r;
}

int main(void){
 static const char *const names[]={"Charizablastoise","Dragonitepheon","Metagrossaurian","Pikachu","Mew","Tapu Koko-ex-Bulu"};
 static const int levels[]={1,5,9,10,50,99,100,150,999,1000,5000,12345};
 int rows=0;
 for(int foe=0;foe<2;foe++)for(int nn=0;nn<6;nn++)for(int li=0;li<12;li++)for(int g=-1;g<=1;g++)for(int flags=0;flags<(foe?8:4);flags++){
  const bool shiny=flags&1,tera=flags&2,boss=foe&&(flags&4);
  bv_mon m;mon(&m,names[nn],levels[li],g,shiny,tera,boss);
  const row r=draw(&m,!foe);
  /* nothing of the row is under the label: a 2 px gap (the shadow of the last letter is 1 px more) */
  if(!(r.end<=r.label_left-2+.001f))fprintf(stderr,"foe %d name %s level %d gender %d shiny %d tera %d boss %d: row ends %g, label at %g, drawn '%s'\n",foe,names[nn],levels[li],g,shiny,tera,boss,r.end,r.label_left,r.name);
  CHECK(r.end<=r.label_left-2+.001f);
  CHECK(strlen(r.name)>=2);
  rows++;
 }
 /* upstream's limit stands where it left room: a two-digit level (62 px + the sign: 70 of 71.5) shortens "Dragonitepheon" (70 px) as upstream does */
 {bv_mon m;mon(&m,"Dragonitepheon",50,0,false,false,false);row r=draw(&m,true);CHECK(!strcmp(r.name,"Dragoniteph."));   /* 12 letters and "." = 63 > 62: 11 and "." = 58 */
  CHECK(r.end==r.name_x+58+6);}
 /* a name that fits is left alone, long levels or short */
 {bv_mon m;mon(&m,"Pikachu",5,0,false,false,false);row r=draw(&m,true);CHECK(!strcmp(r.name,"Pikachu"));
  mon(&m,"Mew",12345,1,true,true,false);r=draw(&m,false);CHECK(!strcmp(r.name,"Mew"));}
 /* the case of the report: a long (fusion) name at level 5, player's box: 16 letters cut to 12 and a full stop (63 px), the sign after it, 69 of the 71.5 before the label */
 {bv_mon m;mon(&m,"Charizablastoise",5,0,false,false,false);row r=draw(&m,true);
  CHECK(!strcmp(r.name,"Charizablast."));CHECK(r.name_x==310-115);CHECK(r.label_left==310-41+5.5f-8);CHECK(r.end==r.name_x+63+6);
  /* the foe's box has the same room (name at -124, label from -50) */
  row f=draw(&m,false);CHECK(!strcmp(f.name,"Charizablast."));CHECK(f.label_left-f.name_x==r.label_left-r.name_x);}
 /* the label moves 8 px left for each digit above three (BattleInfo.setLevelDisplay) and the name keeps clear of it */
 {bv_mon m;mon(&m,"Charizablastoise",100,0,false,false,false);row a=draw(&m,true);mon(&m,"Charizablastoise",1000,0,false,false,false);row b=draw(&m,true);
  CHECK(b.label_left==a.label_left-8);CHECK(b.end<=b.label_left-2);}
 /* a Tera icon after the sign is inside the room as well (6 px and 1 more before it) */
 {bv_mon m;mon(&m,"Charizablastoise",5,1,false,true,false);row r=draw(&m,true);CHECK(tera_draws==1);CHECK(r.end<=r.label_left-2);CHECK(strlen(r.name)<strlen("Charizablast."));}
 printf("HUD name row: %d checks, %d boxes (both sides, 12 levels, 3 genders, shiny, Tera, boss): name, sign and Tera icon end 2 px before the Lv. label; upstream's limit kept where it fits\n",checks,rows);
 return 0;
}

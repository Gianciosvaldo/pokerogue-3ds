/* Exercise the actual battle renderer against captured draw calls, without GPU. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#ifndef BV_FILE
#define BV_FILE "../source/battle_view.c"
#endif
#include BV_FILE

const rr_draw_opts RR_DEFAULT_OPTS={0,0,1,1,0,0xffffffff};
static rr_frame frame;
static char atlas[80], pose[20];
static int frame_index, draws;
static float px,py;
static rr_draw_opts opts;
static float zoom_now=1; static int zoom_sets;
static float draw_zoom;   /* the zoom in effect when the last rr_draw came */
static float dpx[16],dpy[16],dsx[16],dsy[16],dzm[16];   /* every draw, by its number & 15 (draws before it counted) */
const rr_frame* mui_frame(const char* key,const char* name) {(void)key;(void)name;return &frame;}
const rr_frame* img_anim_frame(const char* key,int n) {
  snprintf(atlas,sizeof atlas,"%s",key);frame_index=n;return &frame;
}
const rr_frame* img_frame(const char* key,const char* name) {
  snprintf(atlas,sizeof atlas,"%s",key);snprintf(pose,sizeof pose,"%s",name);return &frame;
}
void rr_draw(const rr_frame* f,float x,float y,const rr_draw_opts* o) {
  assert(f==&frame);dpx[draws&15]=x;dpy[draws&15]=y;dsx[draws&15]=o->scale_x;dsy[draws&15]=o->scale_y;dzm[draws&15]=zoom_now;
  draws++;px=x;py=y;opts=*o;draw_zoom=zoom_now;
}
/* the duel's fainted beetle sinking, cut at its spot (jobin_view_test has it): never here */
void rr_draw_cropped(const rr_frame* f,float x,float y,int w,int h,const rr_draw_opts* o) {(void)f;(void)x;(void)y;(void)w;(void)h;(void)o;assert(!"a cropped draw");}
void img_draw(const char* key,const char* name,float x,float y,float ox,float oy) {(void)name;(void)ox;(void)oy;snprintf(atlas,sizeof atlas,"%s",key);draws++;px=x;py=y;}
/* anim_field (the duel's animations) asks for a sprite's frame and its foot gap: no atlas here, one frame without a gap */
rr_atlas* img_get(const char* key) {(void)key;return NULL;}
int rr_atlas_count(const rr_atlas* a) {(void)a;return 0;}
const rr_frame* rr_atlas_frame(const rr_atlas* a,int i) {(void)a;(void)i;return &frame;}
const rr_frame* menu_sprite_frame(const menu_sprite* s,uint32_t ms) {(void)s;(void)ms;return &frame;}
static void near(float x,float y) { assert(fabsf(x-y)<0.001f); }
static float g_now=1000; float ui_now(void) { return g_now; }   /* D'Arby's table runs on the screens' clock */
void rr_set_zoom(float z,float cx,float cy) { (void)cx;(void)cy;zoom_now=z;zoom_sets++; } /* draw_trainers drops the field zoom for a JoJo challenger */
int mui_reclaim_images(void) { return 0; } /* battle_view.c frees the menus' idle icon sheets before giving up on a sprite */
void ba_debug_text(char* out, size_t n) { if (n) out[0] = 0; } /* battle_view.c's debug row asks battle_anim.c */
static bool stage_files = true;   /* whether the pack has Pucci's stage sprites */
bool img_has(const char* key) { return stage_files || (!strstr(key, "_cmoon") && !strstr(key, "_heaven") && !strstr(key, "_world")); }
int main(void) {
  memset(&B,0,sizeof B);
  B.player_trainer_visible=true;B.player_throw_ms=-1;
  B.arena_player_x=300;draw_player_trainer();
  assert(!strcmp(atlas,"images/trainer/trainer_m_back"));near(px,406);near(py,186);
  near(opts.origin_x,.5f);near(opts.origin_y,1);
  B.arena_player_x=0;draw_player_trainer();near(px,106);
  float times[]={0,561,562,625,626,999};int frames[]={0,0,1,1,2,2};
  for(int sex=0;sex<2;sex++) for(int k=0;k<6;k++) {
    B.setup.player_female=sex;B.player_throw_ms=times[k];draw_player_trainer();
    assert(!strcmp(atlas,sex?"images/trainer/trainer_f_back_pb":"images/trainer/trainer_m_back_pb"));
    assert(frame_index==frames[k]);near(px,106-142*times[k]/1000);
  }
  B.player_trainer_visible=false;int before=draws;draw_player_trainer();assert(draws==before);
  B.opening_summon=true;
  const char* balls[]={"pb","gb","ub","rb","mb"};
  for(int ball=0;ball<5;ball++) {
    B.setup.player.pokeball=ball;B.player_throw_ms=750;draw_opening_ball();
    assert(!strcmp(atlas,"images/pb")&&!strcmp(pose,balls[ball]));near(px,36);near(py,80);
    near(opts.origin_x,.5f);near(opts.origin_y,.625f);
  }
  B.player_throw_ms=900;draw_opening_ball();near(py,70);near(opts.angle,0);
  B.player_throw_ms=1150;draw_opening_ball();near(py,77.75f);near(opts.angle,4*3.14159265f);
  B.player_throw_ms=1399;draw_opening_ball();assert(px>99&&py>131);
  before=draws;B.player_throw_ms=1400;draw_opening_ball();assert(draws==before);
  B.player_throw_ms=749;draw_opening_ball();assert(draws==before);
  B.player_throw_ms=800;B.opening_summon=false;draw_opening_ball();assert(draws==before);
  B.trainer_visible=true;strcpy(B.setup.trainer_keys[0],"images/trainer/rival_m");
  B.enemy_slide=0;draw_trainers();near(px,228);near(py,80);
  strcpy(B.setup.trainer_keys[1],"images/trainer/rival_f");before=draws;draw_trainers();
  assert(draws==before+2);near(px,256);
  /* BEV_TRAINER_SHOW: the defeated trainer comes back from 16 px up and right, and sits on the platform once it is over */
  B.setup.trainer_keys[1][0]=0;
  B.trainer_show_ms=1;draw_trainers();assert(fabsf(px-244)<.1f&&fabsf(py-64)<.1f);
  B.trainer_show_ms=375;draw_trainers();near(px,228+16*(1-ease(EASE_CUBIC_OUT,.5f)));near(py,80-16*(1-ease(EASE_CUBIC_OUT,.5f)));
  B.trainer_show_ms=0;draw_trainers();near(px,228);near(py,80);
  /* a JoJo challenger is drawn 1:1; the few a little taller than 99 px sit that many px lower (lorenzo 2026-12-06), nobody else moves */
  strcpy(B.setup.trainer_keys[0],"images/trainer/custom/kars");draw_trainers();const float kars_y=py;
  strcpy(B.setup.trainer_keys[0],"images/trainer/custom/joshu");draw_trainers();near(py,kars_y+6);
  strcpy(B.setup.trainer_keys[0],"images/trainer/custom/dragona");draw_trainers();near(py,kars_y+4);
  strcpy(B.setup.trainer_keys[0],"images/trainer/custom/norisuke");draw_trainers();near(py,kars_y+6);
  strcpy(B.setup.trainer_keys[0],"images/trainer/custom/gyro");draw_trainers();near(py,kars_y);
  assert(jojo_sprite_sink("joshu")==6&&jojo_sprite_sink("dragona")==4&&jojo_sprite_sink("tamakidamo")==1&&jojo_sprite_sink("sportsmaxx")==1&&jojo_sprite_sink("yasuho")==1&&jojo_sprite_sink("hotpants")==2&&jojo_sprite_sink("fugo")==2&&jojo_sprite_sink("santana")==2&&jojo_sprite_sink("norisuke")==6&&jojo_sprite_sink("jotaro")==7&&jojo_sprite_sink("kars")==0&&jojo_sprite_sink("")==0);
  strcpy(B.setup.trainer_keys[0],"images/trainer/rival_m");
  B.trainer_visible=false;before=draws;draw_trainers();assert(draws==before);
  /* a mystery encounter's intro sprites: me_flow's places (320 wide field, feet at y 164, container x 160) land on the platform at (228, 76) and slide in with it */
  {
    me_intro_sprite sp[2];
    memset(sp,0,sizeof sp);
    strcpy(sp[0].key,"images/mystery-encounters/weird_dream_woman");sp[0].x=164;sp[0].y=175;sp[0].scale=1;
    strcpy(sp[1].key,"images/mystery-encounters/x");sp[1].x=120;sp[1].y=170;sp[1].scale=1.5f;sp[1].dark=.4f;
    bv_me_intro(sp,2);
    B.enemy_slide=0;before=draws;draw_me_intro();assert(draws==before+2);
    near(px,228+(120-160));near(py,76+6);near(opts.scale_x,1.5f);assert(opts.tint==RR_RGBA(153,153,153,255));
    B.me_n=1;B.enemy_slide=-100;draw_me_intro();near(px,228-100+4);near(py,87);near(opts.scale_y,1);
    bv_me_intro(sp,0);before=draws;draw_me_intro();assert(draws==before);
  }
  /* BEV_HEAVEN's sprite: Pucci's C-Moon look after his first faint, Made in Heaven's after his second; another trainer's key is left
   * alone, and so is his when the pack has no stage file */
  strcpy(B.setup.trainer_keys[0],"images/trainer/custom/pucci");
  heaven_sprite(1);assert(!strcmp(B.setup.trainer_keys[0],"images/trainer/custom/pucci_cmoon"));
  heaven_sprite(2);assert(!strcmp(B.setup.trainer_keys[0],"images/trainer/custom/pucci_heaven"));
  heaven_sprite(2);assert(!strcmp(B.setup.trainer_keys[0],"images/trainer/custom/pucci_heaven"));
  stage_files=false;strcpy(B.setup.trainer_keys[0],"images/trainer/custom/pucci");
  heaven_sprite(1);heaven_sprite(2);assert(!strcmp(B.setup.trainer_keys[0],"images/trainer/custom/pucci"));
  stage_files=true;strcpy(B.setup.trainer_keys[0],"images/trainer/rival_m");
  heaven_sprite(2);assert(!strcmp(B.setup.trainer_keys[0],"images/trainer/rival_m"));
  /* BEV_WORLD: DIO's second sprite (dio_world when the pack has it, else his own; nothing for a trainer that is not a JoJo one), 1:1 with
   * his feet beside his Pokemon (field x 284 through the field's zoom), 140 px further right when it has not slid in */
  strcpy(B.setup.trainer_keys[0],"images/trainer/custom/dio");
  world_key();assert(!strcmp(B.world.key,"images/trainer/custom/dio_world"));
  stage_files=false;world_key();assert(!strcmp(B.world.key,"images/trainer/custom/dio"));stage_files=true;
  strcpy(B.setup.trainer_keys[0],"images/trainer/rival_m");world_key();assert(!B.world.key[0]);
  strcpy(B.setup.trainer_keys[0],"images/trainer/custom/dio");world_key();
  const float z=field_zoom_on;assert(z==FIELD_ZOOM);
  B.world.on=true;B.world.slide=1;before=draws;draw_world_dio();assert(draws==before+1);
  assert(!strcmp(atlas,"images/trainer/custom/dio_world"));near(px,160+124*z);near(py,132-52*z);near(opts.origin_y,1);
  B.world.slide=0;draw_world_dio();near(px,160+124*z+140);
  B.world.on=false;before=draws;draw_world_dio();assert(draws==before);
  /* an encounter's intro sprites on the enemy platform: upstream's at the field's zoom; lorenzo's own art (images/trainer/custom/, D'Arby) 1:1 like his
   * JoJo trainers, its feet where the zoom puts them */
  field_zoom_cur=FIELD_ZOOM;   /* field_zoom(true) at scale 1, without its fit (that pulls in the image cache) */
  const float fz=field_zoom_cur;assert(fz>1);
  /* Trainers 1:1 (lorenzo 2026-12-26: the opposing trainer "looks choppy"). The renderer takes the nearest texel, so the field's 1.2 draws every fifth
   * row and column of a sprite twice. Every trainer (a pair's two, double-only art's one, the slides in and out) and the player's back sprite are drawn at
   * scale 1 with no zoom in effect, the feet where the zoom puts them so they stand on the platform, and the field's zoom is back after each draw. */
  {
    zoom_now=fz;   /* field_zoom(true) has just set it */
    B.trainer_visible=true;B.enemy_slide=0;B.trainer_show_ms=0;B.trainer_hide_ms=0;B.setup.trainer_keys[1][0]=0;
    #define FLAT(k) do{near(dsx[(k)&15],1);near(dsy[(k)&15],1);near(dzm[(k)&15],1);near(zoom_now,fz);}while(0)
    #define ZX(fx) (160+((fx)-160)*fz)
    #define ZY(fy) (132+((fy)-132)*fz)
    const char* keys[]={"images/trainer/rival_m","images/trainer/rival_f","images/trainer/youngster","images/trainer/custom/kars"};
    for(int i=0;i<4;i++) {   /* a single sprite: double-only art (one key holding both people) is this too */
      strcpy(B.setup.trainer_keys[0],keys[i]);int d0=draws;draw_trainers();
      assert(draws==d0+1);near(dpx[d0&15],ZX(228));near(dpy[d0&15],ZY(80));FLAT(d0);
    }
    strcpy(B.setup.trainer_keys[0],"images/trainer/rival_m");strcpy(B.setup.trainer_keys[1],"images/trainer/rival_f");
    int d0=draws;draw_trainers();   /* a pair: -4 and +28 from the platform's spot, each its own sprite */
    assert(draws==d0+2);near(dpx[d0&15],ZX(224));near(dpy[d0&15],ZY(80));near(dpx[(d0+1)&15],ZX(256));near(dpy[(d0+1)&15],ZY(80));FLAT(d0);FLAT(d0+1);
    B.setup.trainer_keys[1][0]=0;
    B.enemy_slide=-100;d0=draws;draw_trainers();near(dpx[d0&15],ZX(128));FLAT(d0);B.enemy_slide=0;   /* sliding in with the platform */
    {
      const float e=ease(EASE_CUBIC_OUT,.5f);   /* BEV_TRAINER_SHOW: in from 16 px up and right */
      B.trainer_show_ms=375;d0=draws;draw_trainers();near(dpx[d0&15],ZX(228+16*(1-e)));near(dpy[d0&15],ZY(80-16*(1-e)));FLAT(d0);B.trainer_show_ms=0;
      const float h=ease(EASE_CUBIC_IN,.5f);    /* BEV_OVER_HEAVEN: back out the way he came */
      B.trainer_hide_ms=375;d0=draws;draw_trainers();near(dpx[d0&15],ZX(228+16*h));near(dpy[d0&15],ZY(80-16*h));FLAT(d0);B.trainer_hide_ms=0;
    }
    /* a JoJo challenger a few px taller than 99 still sits that many physical px lower, not that many field px (the sink is after the zoom) */
    strcpy(B.setup.trainer_keys[0],"images/trainer/custom/joshu");d0=draws;draw_trainers();near(dpx[d0&15],ZX(228));near(dpy[d0&15],ZY(80)+6);FLAT(d0);
    /* the player's back sprite: standing, sliding in with the first arena, and the three throw poses */
    B.player_trainer_visible=true;B.player_throw_ms=-1;
    B.arena_player_x=0;d0=draws;draw_player_trainer();assert(draws==d0+1);near(dpx[d0&15],ZX(106));near(dpy[d0&15],ZY(186));FLAT(d0);
    B.arena_player_x=300;d0=draws;draw_player_trainer();near(dpx[d0&15],ZX(406));near(dpy[d0&15],ZY(186));FLAT(d0);B.arena_player_x=0;
    for(int k=0;k<4;k++) {
      const float t[]={0,600,700,900};B.player_throw_ms=t[k];d0=draws;draw_player_trainer();
      near(dpx[d0&15],ZX(106-142*t[k]/1000));near(dpy[d0&15],ZY(186));FLAT(d0);
    }
    B.player_trainer_visible=false;B.player_throw_ms=-1;B.trainer_visible=false;
    /* with no field zoom there is nothing to take off and nothing to put back */
    field_zoom_cur=1;zoom_now=1;B.trainer_visible=true;B.player_trainer_visible=true;
    int sets0=zoom_sets;draw_trainers();draw_player_trainer();assert(zoom_sets==sets0);
    B.trainer_visible=false;B.player_trainer_visible=false;field_zoom_cur=fz;zoom_now=fz;
    #undef FLAT
    #undef ZX
    #undef ZY
  }
  memset(B.me_sp,0,sizeof B.me_sp);B.me_n=1;B.enemy_slide=0;
  strcpy(B.me_sp[0].key,"images/mystery-encounters/dark_deal_scientist");B.me_sp[0].x=160;B.me_sp[0].y=164;B.me_sp[0].scale=1;
  int sets=zoom_sets;draw_me_intro();near(px,228);near(py,76);assert(zoom_sets==sets);
  strcpy(B.me_sp[0].key,"images/trainer/custom/darby");
  draw_me_intro();near(px,160+68*fz);near(py,132-56*fz);assert(zoom_sets==sets+2&&zoom_now==fz);
  /* D'Arby's table (lorenzo 2026-11-17): the deal slides him off to the right over 500 ms and lays a face-down card on each platform (his turned
   * one on his); a reveal fades its card over 400 ms over the Pokemon it hid (the player's from the back); the result clears both and slides him back */
  B.me_sp[0].x=160;B.me_sp[0].y=164;
  bv_mon mine,his;memset(&mine,0,sizeof mine);memset(&his,0,sizeof his);mine.species=25;his.species=143;
  g_now=1000;bv_darby_deal(&mine,&his);assert(bv_darby_table());
  draw_me_intro();near(px,160+68*fz);
  g_now=1500;draw_me_intro();near(px,160+(68+200)*fz);
  before=draws;draw_darby_spot(1);assert(draws==before+1&&!strcmp(atlas,"images/trainer/custom/darby_card_his"));
  assert((opts.tint&0xff)==255);near(opts.origin_y,.5f);near(px,160+(236-160)*fz);near(py,132+(84-132)*fz);
  before=draws;draw_darby_spot(0);assert(draws==before+1&&!strcmp(atlas,"images/trainer/custom/darby_card"));near(px,160+(106-160)*fz);
  bv_darby_reveal(1);g_now=1700;before=draws;draw_darby_spot(1);assert(draws==before+2&&!strcmp(atlas,"images/trainer/custom/darby_card_his"));
  assert((opts.tint&0xff)==128);
  g_now=1900;before=draws;draw_darby_spot(1);assert(draws==before+1&&!strcmp(atlas,"images/pokemon/143"));near(px,236);near(py,84);near(opts.origin_y,1);
  before=draws;draw_darby_spot(0);assert(draws==before+1&&!strcmp(atlas,"images/trainer/custom/darby_card"));   /* the player's card waits for its line */
  bv_darby_reveal(0);g_now=2400;before=draws;draw_darby_spot(0);assert(draws==before+1&&!strcmp(atlas,"images/pokemon/back/25"));near(px,106);near(py,PLAYER_Y);
  /* the trainer's back sprite steps out while the table is on, so the player's card does not sit on it (lorenzo 2026-11-18), and comes back after */
  B.player_trainer_visible=true;B.player_throw_ms=-1;before=draws;draw_player_trainer();assert(draws==before);
  bv_darby_clear();assert(!bv_darby_table());
  before=draws;draw_player_trainer();assert(draws==before+1);B.player_trainer_visible=false;
  before=draws;draw_darby_spot(0);draw_darby_spot(1);assert(draws==before);
  draw_me_intro();near(px,160+(68+200)*fz);
  g_now=2900;draw_me_intro();near(px,160+68*fz);
  /* Jobin's drum (lorenzo 2026-11-23): the arena stands where the platforms are, a beetle on each side (the player's from the back), the player's
   * trainer and the encounter's sprites leave the field while it is on and come back after; the meters ease over 600 ms (the Speed King has no sprite) */
  memset(&mine,0,sizeof mine);memset(&his,0,sizeof his);mine.species=123;his.species=127;strcpy(mine.name,"Scyther");strcpy(his.name,"Pinsir");
  assert(!bv_jobin_on());
  g_now=5000;bv_jobin_start(&mine,&his,100,100,0);assert(bv_jobin_on());
  before=draws;draw_jobin_arena();assert(draws==before+1&&!strcmp(atlas,"images/arenas/jobin_arena"));
  before=draws;draw_jobin_spot(0);assert(draws==before+1&&!strcmp(atlas,"images/pokemon/back/123"));near(px,JOBIN_SPOT_X(0));near(py,JOBIN_SPOT_Y(0));near(opts.origin_y,1);
  before=draws;draw_jobin_spot(1);assert(draws==before+1&&!strcmp(atlas,"images/pokemon/127"));near(px,JOBIN_SPOT_X(1));near(py,JOBIN_SPOT_Y(1));
  B.player_trainer_visible=true;B.player_throw_ms=-1;before=draws;draw_player_trainer();assert(draws==before);
  before=draws;draw_me_intro();assert(draws==before);
  near(jobin_meter(0),100);near(jobin_meter(2),0);
  g_now=5100;bv_jobin_set(65,100,35);near(jobin_meter(0),100);near(jobin_meter(2),0);
  g_now=5400;{const float m=jobin_meter(0);assert(m<100&&m>65);const float s=jobin_meter(2);assert(s>0&&s<35);}
  g_now=5800;near(jobin_meter(0),65);near(jobin_meter(1),100);near(jobin_meter(2),35);
  g_now=5900;bv_jobin_set(65,40,60);g_now=6600;near(jobin_meter(0),65);near(jobin_meter(1),40);near(jobin_meter(2),60);
  /* the duel's animations play between the two beetles: the player's as battler 0 and his as 2, on the drum's spots (lorenzo 2026-11-23) */
  {
    ba_mon af[4];anim_field(af);
    assert(af[0].on_field&&af[0].player&&af[0].visible&&af[2].on_field&&!af[2].player&&af[2].visible);
    near(af[0].x,JOBIN_SPOT_X(0));near(af[0].y,JOBIN_SPOT_Y(0));near(af[2].x,JOBIN_SPOT_X(1));near(af[2].y,JOBIN_SPOT_Y(1));
    assert(!af[1].on_field&&!af[3].on_field);
  }
  bv_jobin_end();assert(!bv_jobin_on());
  {ba_mon af[4];anim_field(af);assert(af[0].x!=JOBIN_SPOT_X(0)||!af[0].on_field);}   /* gone with the duel: the battle's own sides again */
  before=draws;draw_jobin_arena();draw_jobin_spot(0);draw_jobin_spot(1);assert(draws==before);
  before=draws;draw_player_trainer();assert(draws==before+1);B.player_trainer_visible=false;
  bv_jobin_set(1,1,1);assert(!bv_jobin_on());   /* no duel: nothing to move */
  field_zoom_cur=1;
  puts("trainer render: player poses, opening ball flight and trainer visibility passed");
  return 0;
}

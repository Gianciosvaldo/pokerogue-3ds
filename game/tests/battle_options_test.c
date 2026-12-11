/* Settings' options in the battle view (bv_set_options): the HP bar's tween (damage and heal), the EXP bar's (both fills of a level up) and a move's
 * animation. The real event code over the real tween; a stand-in gives the functions game_settings.c would (halved per step, 0 at Skip). */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#ifndef BV_FILE
#define BV_FILE "../source/battle_view.c"
#endif
#include BV_FILE
static char played[8][32];
static int n_played;
static int n_ba_play;
const rr_draw_opts RR_DEFAULT_OPTS={0,0,1,1,0,0xffffffff};
const char *i18n_language(void){return "en";}
rr_atlas *img_get(const char *k){(void)k;return NULL;}
int rr_atlas_count(const rr_atlas *a){(void)a;return 0;}
const rr_frame *rr_atlas_frame(const rr_atlas *a,int i){(void)a;(void)i;return NULL;}

/* the boss's two sheets: Eternatus 100 px cell with its 66 rows from y 28; Eternamax 112 px cell with its 98 rows from y 9 */
static rr_frame frame_base={.src_w=100,.src_h=100,.off_x=2,.off_y=28,.w=97,.h=66},frame_max={.src_w=112,.src_h=112,.off_x=8,.off_y=9,.w=100,.h=98};
static rr_frame frame_plain={.src_w=96,.src_h=96,.w=96,.h=96};
static int frame_for_boss=-1;   /* form the stand-in answers for the boss's side: 0 base, >0 Eternamax */
static const rr_frame *answer(void){return B.s[1].mon.species==890?(B.s[1].mon.form>0&&B.s[1].sprite_key[0]=='M'?&frame_max:&frame_base):&frame_plain;}
const rr_frame *img_frame(const char *key,const char *name){(void)key;(void)name;return &frame_plain;}
const rr_frame *img_anim_frame(const char *key,int frame){(void)key;(void)frame;return answer();}
bool img_has(const char *key){(void)key;return true;}
bool menu_sprite_load(menu_sprite *s,const menu_mon *m,bool player){(void)s;(void)m;(void)player;return false;}
void menu_sprite_free(menu_sprite *s){(void)s;}
const rr_frame *menu_sprite_frame(const menu_sprite *s,uint32_t ms){(void)s;(void)ms;return &frame_plain;}
bool ba_release_graphics(void){return false;}
void ba_show(int battler){(void)battler;}
void ba_draw(ba_layer layer,const ba_mon field[4]){(void)layer;(void)field;}
bool ba_hidden(int battler){(void)battler;return false;}
static float cur_zoom=1;
void rr_set_zoom(float z,float cx,float cy){(void)cx;(void)cy;cur_zoom=z;}
void rr_rect(float x,float y,float w,float h,rr_color c){(void)x;(void)y;(void)w;(void)h;(void)c;}
void rr_draw_cropped(const rr_frame *f,float x,float y,int w,int h,const rr_draw_opts *o){(void)f;(void)x;(void)y;(void)w;(void)h;(void)o;}
void rr_draw(const rr_frame *f,float x,float y,const rr_draw_opts *o){(void)f;(void)x;(void)y;(void)o;}
void rr_set_tone(int r,int g,int b){(void)r;(void)g;(void)b;}
void rr_set_grey(int a){(void)a;}
void rr_circle(float x,float y,float r,rr_color c){(void)x;(void)y;(void)r;(void)c;}
int rr_frame_alpha(const rr_frame *f,int x,int y){(void)f;(void)x;(void)y;return 255;}
float ui_now(void){return 0;}
void chs_show(const char *a,const char *v){(void)a;(void)v;}
void chs_set_variant(const char *v){(void)v;}
void chs_hide(void){}
void chs_reset(void){}
const char *i18n_t(char *out,int n,const char *key,...){(void)key;if(n>0)out[0]=0;return out;}
const char *i18n_ability_name(int id){(void)id;return "";}
bool ba_play(ba_kind kind,int id,int user,int target,const ba_mon field[4]){(void)kind;(void)id;(void)user;(void)target;(void)field;n_ba_play++;return false;}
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
void ui_play_sound(const char *key){if(n_played<8)snprintf(played[n_played++],32,"%s",key);}
float ui_sound_seconds(const char *key){(void)key;return 0;}
int mui_reclaim_images(void){return 0;}
void ba_debug_text(char* out, size_t n){if(n)out[0]=0;}


static int speed_hp, speed_exp;
static bool anims = true;
static int n_hp_calls, n_exp_calls;
static float scale(float ms, int speed) { return speed <= 0 ? ms : speed >= 3 ? 0.0f : ms / (float)(1 << speed); }
static float hp_fn(float ms) { n_hp_calls++; return scale(ms, speed_hp); }
static float exp_fn(float ms) { n_exp_calls++; return scale(ms, speed_exp); }
static bool anims_fn(void) { return anims; }

/* plays the event in 1 ms steps; returns the ms it took (-1 = still running after 20 s) */
static int play(bv_event ev) {
  memset(&B, 0, sizeof B);
  B.ev[0] = ev;
  B.n_ev = 1;
  for (int i = 0; i < 4; i++) {
    B.s[i].mon.hp = B.s[i].mon.max_hp = 1000;
    B.s[i].hp_shown = 1000;
  }
  n_played = 0;
  int ms = 0;
  for (; ms < 20000 && B.cur == 0; ms++) run_event(1);
  return B.cur == 1 ? ms : -1;
}
static bool near_ms(int got, float want) { return got >= 0 && fabsf((float)got - want) <= 2.0f; }
static bool played_exp(void) {
  for (int i = 0; i < n_played; i++)
    if (!strcmp(played[i], "se/exp")) return true;
  return false;
}

int main(void) {
  /* a damage of 200 HP: |200| * 5 = 1000 ms; a heal of 40: 200 -> clamped to 250 ms; a huge one is capped at 5000 */
  bv_event dmg = {.type = BEV_DAMAGE, .battler = 2, .a = 800, .b = 12};   /* indirect damage: no blink, the tween at once */
  bv_event heal = {.type = BEV_HEAL, .battler = 2, .a = 1000};
  bv_event big = {.type = BEV_DAMAGE, .battler = 2, .a = 0, .b = 12};
  bv_event ex = {.type = BEV_EXP, .battler = 0, .a = 500};   /* 0 -> 0.5: 825 ms */
  bv_event move = {.type = BEV_MOVE_ANIM, .battler = 0, .target = 2, .a = 33, .b = 0};

  /* no options given: upstream's defaults */
  bv_set_options(NULL, NULL, NULL);
  assert(near_ms(play(dmg), 1000));
  assert(near_ms(play(big), 5000));
  assert(near_ms(play(ex), 825) && played_exp());
  n_ba_play = 0;
  play(move);
  assert(n_ba_play == 1);

  bv_set_options(hp_fn, exp_fn, anims_fn);
  /* HP Bar Speed: each step halves the clamped tween, Skip is instant (damage 200 HP = 1000 ms, a heal of 0 = the 250 ms floor, 1000 HP = 5000 ms) */
  for (speed_hp = 0; speed_hp <= 3; speed_hp++) {
    speed_exp = 0;
    n_hp_calls = n_exp_calls = 0;
    assert(near_ms(play(dmg), scale(1000, speed_hp)));
    assert(n_hp_calls == 1 && n_exp_calls == 0);
    n_hp_calls = 0;
    assert(near_ms(play(heal), scale(250, speed_hp)));
    assert(n_hp_calls == 1 && n_exp_calls == 0);
    assert(near_ms(play(big), scale(5000, speed_hp)));
  }
  /* a 1-HP step is 250 ms: the clamp comes before the speed */
  {
    bv_event tiny = {.type = BEV_DAMAGE, .battler = 2, .a = 999, .b = 12};
    speed_hp = 0;
    assert(near_ms(play(tiny), 250));
    speed_hp = 1;
    assert(near_ms(play(tiny), 125));
    speed_hp = 0;
  }
  /* EXP Gains Speed: the same for the bar; at Skip the bar is full at once and the exp sound does not start (upstream plays it only when the duration is not 0) */
  for (speed_exp = 0; speed_exp <= 3; speed_exp++) {
    const float want = speed_exp == 0 ? 825 : speed_exp == 1 ? 412.5f : speed_exp == 2 ? 206.25f : 0;
    n_hp_calls = n_exp_calls = 0;
    assert(near_ms(play(ex), want));
    assert(n_exp_calls == 1 && n_hp_calls == 0);
    assert(played_exp() == (speed_exp < 3));
    assert(B.s[0].exp_shown > 0.499f && B.s[0].exp_shown < 0.501f);
  }
  /* a level up: both fills are scaled (upstream's doUpdateExpAnimation runs twice, each with the speed) */
  {
    bv_event lvl = {.type = BEV_EXP, .battler = 0, .a = 250, .b = 6};   /* to the top (1650 ms), then 0 -> 0.25 (412.5 ms) */
    for (speed_exp = 0; speed_exp <= 3; speed_exp++) {
      n_exp_calls = 0;
      const int got = play(lvl);
      const float full = scale(1650, speed_exp) + scale(412.5f, speed_exp);
      assert(near_ms(got, full));
      assert(n_exp_calls == 2);
      assert(B.s[0].mon.level == 6);
    }
  }
  speed_exp = 0;
  /* Move Animations off: ba_play is never asked; on: it is */
  anims = false;
  n_ba_play = 0;
  assert(play(move) >= 0 && n_ba_play == 0);
  anims = true;
  n_ba_play = 0;
  assert(play(move) >= 0 && n_ba_play == 1);
  /* taking the options away goes back to the defaults */
  bv_set_options(NULL, NULL, NULL);
  assert(near_ms(play(dmg), 1000));
  anims = false;
  n_ba_play = 0;
  play(move);
  assert(n_ba_play == 1);
  puts("battle_options_test: HP Bar Speed, EXP Gains Speed (both fills of a level up) and Move Animations reach the battle view: passed");
  return 0;
}

#include "football_screen.h"
#include "football_live_systems.h"
#include "football_sound.h"
#include "football_live_art.h"
#include "football_menu.h"
#include "football_shop_render.h"
#include "gm_item_ui.h"
#include "save.h"
#include "ui.h"
#include "mui.h"
#include "menu_fakes.h"
#include <3ds.h>
#include <assert.h>
#include <errno.h>
#include "football_profile_fixture.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern const FootballCareer *football_live_screen_test_career(void);
static ui_screen *top,*game_screen,title={.name="title"},overlay={.name="overlay"};
static float speed=2;static u32 down,held;static circlePosition circle;
static void (*answer_fn)(int,void*);static void *answer_arg;
static unsigned writes,loads,draws;static bool write_ok=true;static size_t length;static unsigned char bytes[FB_CAREER_SAVE_MAX];
static const FootballCareer *career(void){const FootballCareer *c=football_live_screen_test_career();assert(c);return c;}
u32 hidKeysDown(void){return down;}u32 hidKeysHeld(void){return held;}
void hidCircleRead(circlePosition *p){*p=circle;}
bool ui_busy(void){return false;}bool ui_input_repeating(void){return false;}float ui_game_speed(void){return speed;}void ui_set_game_speed(float v){speed=v;}
ui_screen *ui_top(void){return top;}
void ui_set(ui_screen *s){ui_screen *old=top;top=s;if(old && old->leave)old->leave(old);if(s->enter)s->enter(s);}
void ui_push_options(const char *const *o,int count,bool cancel,void(*done)(int,void*),void *arg){assert(o && count>0 && cancel);top=&overlay;answer_fn=done;answer_arg=arg;}
static unsigned match_music,title_music;static unsigned music_round;
void bgm_on_football_match(unsigned seed,unsigned round){assert(seed);++match_music;music_round=round;}
void bgm_on_title(void){++title_music;}
/* every sound the screen asks for, by key */
static char sounds[256][40];static unsigned sound_total;
static float sound_volume[256],sound_rate[256];
void ui_play_sound(const char *key){if(key && sound_total<256){snprintf(sounds[sound_total],sizeof sounds[0],"%s",key);sound_volume[sound_total]=1;sound_rate[sound_total]=1;++sound_total;}}
void ui_play_sound_ex(const char *key,float volume,float rate){if(key && sound_total<256){snprintf(sounds[sound_total],sizeof sounds[0],"%s",key);sound_volume[sound_total]=volume;sound_rate[sound_total]=rate;++sound_total;}}
/* The stub pack: built with lorenzo's football sounds (se/football/..) or, like a card built before them, without. */
static bool pack_has_football;
float ui_sound_seconds(const char *key){return pack_has_football && key && !strncmp(key,"se/football/",12)?1.0f:0.0f;}
#define SND(own,old) (pack_has_football?(own):(old))
/* The looping beds: three voices, each with the sound it plays and the last volume it was given. A voice that was stopped must not be touched again. */
static struct{bool on;char key[40];float volume;unsigned volume_calls;}loops[3];
static unsigned loop_starts,loop_stops;static int loop_allow=3;
static unsigned loops_on(void){unsigned n=0;for(unsigned i=0;i<3;++i)n+=loops[i].on;return n;}
int ui_loop_start(const char *key,float volume){
    assert(key && volume>=0 && volume<=1);
    if((int)loops_on()>=loop_allow)return -1;
    for(int i=0;i<3;++i)if(!loops[i].on){loops[i].on=true;snprintf(loops[i].key,sizeof loops[i].key,"%s",key);loops[i].volume=volume;loops[i].volume_calls=0;++loop_starts;return i;}
    return -1;
}
void ui_loop_volume(int h,float v){assert(h>=0 && h<3 && loops[h].on && v>=0 && v<=1);loops[h].volume=v;++loops[h].volume_calls;}
void ui_loop_stop(int h){assert(h>=0 && h<3 && loops[h].on);loops[h].on=false;++loop_stops;}
void ui_play_select(void){ui_play_sound("ui/select");}void ui_play_error(void){ui_play_sound("ui/error");}
static void sounds_clear(void){sound_total=0;}
static unsigned heard(const char *key){unsigned n=0;for(unsigned i=0;i<sound_total;++i)n+=!strcmp(sounds[i],key);return n;}
static bool last_sound_is(const char *key){return sound_total && !strcmp(sounds[sound_total-1],key);}
void C3D_FrameSync(void){}
bool C2D_DrawRectSolid(float x,float y,float z,float w,float h,u32 c){(void)x;(void)y;(void)z;(void)c;assert(w>0 && h>0);return true;}
void C2D_TextBufClear(C2D_TextBuf b){assert(b);}
void C2D_TextParse(C2D_Text *t,C2D_TextBuf b,const char *s){(void)t;assert(b && s);}
void C2D_TextOptimize(C2D_Text *t){(void)t;}
void C2D_DrawText(const C2D_Text *t,unsigned flags,float x,float y,float z,float sx,float sy,u32 c){(void)t;(void)flags;(void)x;(void)y;(void)z;(void)sx;(void)sy;(void)c;}
bool football_render_init(FootballRenderer *r){r->text=r;return true;}
void football_render_free(FootballRenderer *r){r->text=NULL;}
void football_render_clear_sprites(FootballRenderer *r){assert(r->text);}
bool football_render_load_front(FootballRenderer *r,unsigned slot,const menu_mon *m){assert(r->text && slot<22 && m->species);return true;}
bool football_render_load_compact(FootballRenderer *r,unsigned slot,const menu_mon *m){assert(r->text && slot<22 && m->species);++loads;return true;}
const rr_frame *football_render_front_frame(const FootballRenderer *r,unsigned slot,uint32_t ms){(void)r;(void)slot;(void)ms;return NULL;}
static unsigned sprite_draws;
bool football_render_draw_sprite(const rr_frame *f,float x,float y,float scale,bool left){(void)x;(void)y;(void)scale;(void)left;if(f)++sprite_draws;return false;}
/* the opponent card's portrait: the pack's trainer sprite of the round's Gym Leader, Elite Four member or Champion */
static int portrait_trainer=-1;static unsigned portraits;static const rr_frame portrait_frame={.src_w=64,.src_h=80};
const char *gm_trainer_sprite_key(int type,int variant,int partner){(void)variant;(void)partner;portrait_trainer=type;return "fake_trainer";}
const rr_frame *img_anim_frame(const char *key,int i){assert(!strcmp(key,"images/trainer/fake_trainer") && i==0);++portraits;return &portrait_frame;}
static unsigned icons_drawn;void rr_draw(const rr_frame *f,float x,float y,const rr_draw_opts *o){assert(f && o && o->scale_x>0 && x>=0 && x<320 && y>=0 && y<240);++icons_drawn;}
void football_live_art_top(FootballRenderer *r,const FootballCareer *c,const FootballCamera *cam,unsigned ms){(void)r;(void)c;(void)cam;(void)ms;++draws;}
static uint32_t offense_cards,defense_cards;
void football_live_art_card(FootballRenderer *r,FootballPlayId p,float x,float y,float w,float h,bool selected){(void)r;assert(p<FB_PLAY_COUNT);offense_cards|=1u<<p;(void)x;(void)y;(void)w;(void)h;(void)selected;}
static unsigned special_cards;
const char *football_live_art_special_name(FootballSpecial k){return k==FB_SPECIAL_PUNT?"PUNT":"KICK";}
void football_live_art_special_card(FootballRenderer *r,FootballSpecial k,const char *detail,float x,float y,float w,float h,bool selected,bool enabled){(void)r;(void)k;(void)x;(void)y;(void)w;(void)h;(void)selected;(void)enabled;assert(detail && detail[0]);++special_cards;}
void football_live_art_defense_card(FootballRenderer *r,FootballDefenseId d,float x,float y,float w,float h,bool selected){(void)r;assert(d<FB_DEF_COUNT);defense_cards|=1u<<d;(void)x;(void)y;(void)w;(void)h;(void)selected;}
static unsigned icon_loads;static const rr_frame icon={.src_w=16,.src_h=16};
const rr_frame *mui_frame(const char *key,const char *frame){assert(!strcmp(key,"items") && frame && frame[0]);++icon_loads;return &icon;}
bool football_shop_prepare(FootballShopView *v,const FootballSeason *s){assert(s->phase==FB_SEASON_SHOP);memset(v,0,sizeof *v);const gm_item_ui *item=gm_item_ui_find("RARE_FORM_CHANGE_ITEM",s->shop[2].classic_arg);if(item)v->names[2]=item->name;return true;}
static bool legacy_ok;
bool football_legacy_screen_open(const football_screen_args *args){(void)args;if(!legacy_ok)return false;ui_set(&title);return true;} /* the real one replaces this screen with the six-player one */
save_result save_write(const char *file,const void *b,size_t n){assert(!strcmp(file,"football_live"));++writes;if(!write_ok)return SAVE_IO_ERROR;assert(n<sizeof bytes);memcpy(bytes,b,n);length=n;return SAVE_OK;}
save_result save_read(const char *file,char **b,size_t *n,bool *backup){assert(!strcmp(file,"football_live"));*backup=false;if(!length)return SAVE_NOT_FOUND;*b=malloc(length);assert(*b);memcpy(*b,bytes,length);*n=length;return SAVE_OK;}
/* The checkpoint files are the fake store here: removing the live save empties it (the other two names are never there). */
static unsigned removed;
int remove(const char *path)
{
    if(!strcmp(path,SAVE_DIR "/football_live.sav")){length=0;++removed;return 0;}
    errno=ENOENT;return -1;
}
static void exited(void *arg){(void)arg;ui_set(&title);}
static void press(ui_button button){assert(top->input);top->input(top,button);}
/* Both screens drawn onto the recording fakes: nothing runs off a screen, every text sits in a window and clear of the others. */
static char top_texts[FAKE_CAP][128];static unsigned top_text_count;
static void draw_both(void)
{
    fake_begin(RR_TOP);game_screen->draw(game_screen,RR_TOP);fake_check();
    top_text_count=fake.text_count;for(unsigned i=0;i<fake.text_count;++i)snprintf(top_texts[i],sizeof top_texts[i],"%s",fake.texts[i].text);
    fake_begin(RR_BOTTOM);game_screen->draw(game_screen,RR_BOTTOM);fake_check();
}
/* What the last frame showed on each screen (fake_saw remembers everything ever drawn). */
static bool on_top(const char *prefix){for(unsigned i=0;i<top_text_count;++i)if(!strncmp(top_texts[i],prefix,strlen(prefix)))return true;return false;}
/* A stat cell that shows a change ("52>67"): a digit, '>', a digit. */
static unsigned total(const uint8_t *boost){unsigned sum=0;for(unsigned i=0;i<22;++i)sum+=boost[i];return sum;}
static bool on_top_has(const char *part){for(unsigned i=0;i<top_text_count;++i)if(strstr(top_texts[i],part))return true;return false;}
static bool on_top_change(void){for(unsigned i=0;i<top_text_count;++i){const char *t=top_texts[i];for(;t[0] && t[1] && t[2];++t)if(t[0]>='0' && t[0]<='9' && t[1]=='>' && t[2]>='0' && t[2]<='9')return true;}return false;}
static bool bottom_is(const char *text){for(unsigned i=0;i<fake.text_count;++i)if(!strcmp(fake.texts[i].text,text))return true;return false;}
static bool on_bottom(const char *prefix){for(unsigned i=0;i<fake.text_count;++i)if(!strncmp(fake.texts[i].text,prefix,strlen(prefix)))return true;return false;}
static void tick(void){game_screen->update(game_screen,17);if(top==game_screen)draw_both();down=0;}
static void answer(int n){top=game_screen;answer_fn(n,answer_arg);}
static gc_system profile,locked_profile;
int main(void)
{
    football_test_unlock_all(&profile);
    football_screen_args args={.profile=&profile,.entropy=5,.persistence=true,.on_exit=exited};top=&title;
    gc_system_init_defaults(&locked_profile);args.profile=&locked_profile;
    assert(football_screen_open(&args));game_screen=top;draw_both();
    for(unsigned i=0;i<25;++i){press(BTN_ACTION);press(BTN_DOWN);}
    assert(career()->phase==FB_CAREER_DRAFT && career()->roster.count<22 && writes==0);
    press(BTN_MENU);answer(4);assert(top==&title);args.profile=&profile;
    assert(football_screen_open(&args));game_screen=top;assert(speed==1);
    /* The draft list pages with Left/Right and draws on every page; paging back and forth returns to the first row. */
    game_screen->update(game_screen,17);draw_both();for(unsigned i=0;i<3;++i){press(BTN_RIGHT);draw_both();}for(unsigned i=0;i<3;++i)press(BTN_LEFT);draw_both();
    /* The draft is a pick for each position, in order: the header names the slot, each pick lands in it, B takes the last one back. */
    {
        tick();assert(on_bottom("Pick your Quarterback") && on_top("QB  0/22") && on_top("Best at ") && on_top("SPD") && on_bottom("A: pick for QB"));
        static const char *const tags[]={"QB","WR","RB","OL/DL","LB","TE/S"};
        bool tagged=false;for(unsigned t=0;t<sizeof tags/sizeof tags[0];++t)if(on_bottom(tags[t]))tagged=true;
        assert(tagged); /* every row says which position it is best at */
        for(unsigned i=0;i<22;++i){
            char want[64];snprintf(want,sizeof want,"Pick your %s",football_slot_titles[i]);tick();assert(on_bottom(want));
            snprintf(want,sizeof want,"%s  %u/22",football_slot_names[i],i);assert(on_top(want));
            pack_has_football=i>=11; /* the first picks are heard on a card built before the football sounds (the upstream ones), the rest on one built with them */
            sounds_clear();press(BTN_ACTION);assert(career()->roster.count==i+1 && career()->roster.lineup[i]==i);
            assert(last_sound_is(SND("se/football/ui_lock","ui/select")) && sound_total==1); /* a pick clicks (a draft pick locks in) */
            if(i==0){sounds_clear();press(BTN_ACTION);assert(career()->roster.count==1 && last_sound_is("ui/error") && sound_total==1);} /* the same species twice is refused */
            if(i==11){sounds_clear();press(BTN_ACTION);assert(career()->roster.count==12 && last_sound_is("se/football/ui_error") && sound_total==1);}
            for(unsigned j=0;j<i;++j)assert(career()->roster.mon[j].b.species!=career()->roster.mon[i].b.species);
            if(i==2){ /* take the Wide receiver 1 back, then pick it again */
                sounds_clear();press(BTN_CANCEL);assert(career()->roster.count==2 && last_sound_is("ui/select") && sound_total==1);tick();assert(on_bottom("Pick your Wide receiver 1"));press(BTN_ACTION);assert(career()->roster.count==3);
            }
            if(i==14){sounds_clear();press(BTN_CANCEL);assert(career()->roster.count==14 && last_sound_is("se/football/ui_back") && sound_total==1);press(BTN_ACTION);assert(career()->roster.count==15);}
            if(i<21){sounds_clear();press(BTN_DOWN);assert(last_sound_is(SND("se/football/ui_move","ui/select")) && sound_total==1);} /* the cursor clicks */
        }
    }
    assert(career()->phase==FB_CAREER_READY && career()->roster.count==22 && career()->roster.cost<=55);tick();assert(writes==1);
    for(unsigned i=0;i<22;++i)assert(career()->roster.lineup[i]==i); /* the picks are the lineup: nothing was assigned afterwards */
    /* The lineup can still be changed from the round hub. */
    press(BTN_CANCEL);assert(career()->phase==FB_CAREER_LINEUP);
    /* A position is picked up with A and put down on another with A, which swaps the two Pokemon. Nothing moves while the cursor travels
     * over the others (it used to swap with every Pokemon it scrolled past), B puts it back, and A on the same position puts it back too. */
    {
        unsigned moves=0;
        press(BTN_ACTION);draw_both();assert(on_bottom("Swap ") && on_bottom("A: swap") && on_bottom("Moving"));
        for(unsigned i=0;i<5;++i){press(BTN_DOWN);draw_both();assert(on_bottom("Swap "));unsigned rows=0;for(unsigned k=0;k<fake.text_count;++k)rows+=!strcmp(fake.texts[k].text,"Swap");assert(rows==1);} /* the header, and one row to swap with */
        press(BTN_RIGHT);draw_both();press(BTN_LEFT);draw_both(); /* paging keeps the hold and moves nothing either */
        for(unsigned i=0;i<22;++i)moves+=career()->roster.lineup[i]!=i;
        assert(moves==0 && career()->phase==FB_CAREER_LINEUP);
        press(BTN_ACTION);draw_both();
        for(unsigned i=0;i<22;++i)assert(career()->roster.lineup[i]==(i==0?5u:i==5?0u:i)); /* only the two positions swapped */
        assert(!on_bottom("Swap "));
        press(BTN_ACTION);press(BTN_CANCEL);draw_both(); /* pick up position 5 and take it back */
        assert(career()->phase==FB_CAREER_LINEUP && !on_bottom("Swap ") && career()->roster.lineup[5]==0 && career()->roster.lineup[0]==5);
        press(BTN_ACTION);press(BTN_ACTION);draw_both(); /* A on the same position puts it back too */
        assert(career()->roster.lineup[5]==0 && !on_bottom("Swap "));
        press(BTN_ACTION);for(unsigned i=0;i<5;++i)press(BTN_UP);press(BTN_ACTION); /* swap them back */
        for(unsigned i=0;i<22;++i)assert(career()->roster.lineup[i]==i);
        press(BTN_ACTION);assert(game_screen->touch);game_screen->touch(game_screen,40,FM_FOOT_Y+10);draw_both(); /* the left button lets go of a held position */
        assert(!on_bottom("Swap ") && career()->phase==FB_CAREER_LINEUP);
        press(BTN_CANCEL);
    }
    assert(career()->phase==FB_CAREER_READY);press(BTN_ACTION);tick();assert(career()->phase==FB_CAREER_MATCH && career()->live.phase==FB_LIVE_CALL && loads==22);
    assert(match_music==1 && music_round==1 && !title_music); /* the match's music started with the kickoff screen, once */
    down=KEY_A;press(BTN_ACTION);tick();assert(career()->live.phase==FB_LIVE_SET); /* play selection must not also snap */
    for(unsigned i=0;i<30;++i){tick();}
    assert(career()->live.phase==FB_LIVE_SET);
    /* The stadium's beds: three looping voices began with the match (murmur, roar and claps, his sound keys), silent at first and fading in as the screen ticks;
     * the calm crowd is a murmur, the roar and the clapping wait for excitement. */
    assert(loop_starts==3 && loops_on()==3 && !strcmp(loops[0].key,"se/football/crowd_murmur") && !strcmp(loops[1].key,"se/football/crowd_roar") && !strcmp(loops[2].key,"se/football/crowd_claps"));
    assert(loops[0].volume>0 && loops[0].volume<0.3f && loops[1].volume==0 && loops[2].volume==0);
    /* Before the snap the play can be taken back: B (or the left button) returns to the playcall, the screen says so, and the same A does not snap it. */
    assert(on_bottom("B: Change play") && on_bottom("A: snap the ball") && !on_bottom("B: Juke"));
    const unsigned snaps_before=career()->live.snaps;const uint32_t rng_before=career()->live.undo_rng;
    down=KEY_B;tick();assert(career()->live.phase==FB_LIVE_CALL && career()->live.snaps==snaps_before && career()->live.rng==rng_before);
    down=KEY_A;press(BTN_ACTION);tick();assert(career()->live.phase==FB_LIVE_SET);
    game_screen->touch(game_screen,40,FM_FOOT_Y+10);tick();assert(career()->live.phase==FB_LIVE_CALL); /* the left button does the same */
    down=KEY_A;press(BTN_ACTION);tick();assert(career()->live.phase==FB_LIVE_SET);
    for(unsigned i=0;i<30;++i){tick();}
    sounds_clear();
    game_screen->touch(game_screen,260,FM_FOOT_Y+10);tick();assert(career()->live.phase==FB_LIVE_PLAY); /* the right button snaps */
    assert(heard("se/football/snap")==1 && sound_total==1); /* the snap is heard once, and nothing else yet */
    assert(on_bottom("B: Juke") && !on_bottom("B: Change play"));
    /* A run starts with the ball on the QB: the human gets the runner when the handoff is done. */
    for(unsigned i=0;i<90 && career()->live.hand_to<22;++i){tick();}
    float y=career()->live.actors[career()->live.controlled].y;circle.dy=156;
    for(unsigned i=0;i<10;++i){tick();}
    assert(career()->live.actors[career()->live.controlled].y<y);circle.dy=0;
    for(unsigned i=0;i<60;++i)tick();
    const float unpaused=loops[0].volume;assert(unpaused>0.05f);
    unsigned steps=career()->live.steps;sounds_clear();press(BTN_MENU);tick();assert(career()->live.steps==steps);
    assert(heard("se/football/ui_pause")==1);
    /* The pause menu: the match waits, the stadium goes on and goes distant (a third of its level), and comes back when the match does. */
    {const unsigned calls=loops[0].volume_calls;for(unsigned i=0;i<60;++i)tick();assert(career()->live.steps==steps && loops_on()==3 && loops[0].volume_calls>calls && loops[0].volume<unpaused*0.5f);}
    sounds_clear();answer(0);assert(heard("se/football/ui_resume")==1 && sound_total==1);
    for(unsigned i=0;i<60;++i)tick();
    assert(loops[0].volume>unpaused*0.6f && loops_on()==3);
    /* The crowd. A touchdown for the human is his horn and two cheers (a big one and a deeper one under it), each at the volume and pitch the table gives it,
     * and the same touchdown on a card built before them is the old fanfare alone (the crowd has nothing upstream to fall back on). */
    for(unsigned pack=0;pack<2;++pack){
        pack_has_football=pack;FootballLive *lv=&((FootballCareer *)career())->live;
        sounds_clear();lv->steps+=500;football_live_fx(lv,FB_FX_TOUCHDOWN,1,22,1);tick();
        assert(heard(SND("se/football/horn","se/level_up_fanfare"))==1 && heard("se/football/crowd_cheer")==2 && sound_total==3);
        unsigned big=0,low=0;for(unsigned i=0;i<sound_total;++i)if(!strcmp(sounds[i],"se/football/crowd_cheer")){if(sound_volume[i]==football_sound_volume(FB_SND_CROWD_CHEER_BIG))big=i+1;if(sound_volume[i]==football_sound_volume(FB_SND_CROWD_CHEER_LOW))low=i+1;}
        assert(big && low && big<low); /* the big cheer, then the deeper one */
        assert(sound_rate[big-1]>=football_sound_rate(FB_SND_CROWD_CHEER_BIG,0) && sound_rate[big-1]<=football_sound_rate(FB_SND_CROWD_CHEER_BIG,1));
        assert(sound_rate[low-1]>=football_sound_rate(FB_SND_CROWD_CHEER_LOW,0) && sound_rate[low-1]<=football_sound_rate(FB_SND_CROWD_CHEER_LOW,1));
        assert(sound_rate[low-1]<sound_rate[big-1] || football_sound_rate(FB_SND_CROWD_CHEER_LOW,1)<=football_sound_rate(FB_SND_CROWD_CHEER_BIG,0));
        assert(sound_volume[low-1]<sound_volume[big-1]);
        for(unsigned i=0;i<sound_total;++i)if(strstr(sounds[i],"horn") || strstr(sounds[i],"fanfare"))assert(sound_volume[i]==1.0f && sound_rate[i]==1.0f); /* the recipes are played as recorded */
        /* the pitch wanders: five more touchdowns are not all at one pitch */
        float lo=9,hi=0;for(unsigned t=0;t<5;++t){sounds_clear();lv->steps+=500;football_live_fx(lv,FB_FX_TOUCHDOWN,1,22,1);tick();for(unsigned i=0;i<sound_total;++i)if(sound_volume[i]==football_sound_volume(FB_SND_CROWD_CHEER_BIG)){if(sound_rate[i]<lo)lo=sound_rate[i];if(sound_rate[i]>hi)hi=sound_rate[i];}}
        assert(hi>lo);
    }
    pack_has_football=true;
    /* The touchdowns drove the excitement up: half a second on, the roar is above the murmur and the clapping is in. */
    for(unsigned i=0;i<30;++i)tick();
    assert(loops[1].volume>loops[0].volume && loops[2].volume>0 && loops_on()==3);
    /* Returning mid-play preserves the last safe checkpoint; resume opens a playcall. */
    press(BTN_MENU);answer(4);assert(top==&title && speed==2);
    assert(loops_on()==0 && loop_stops==loop_starts); /* leaving the screen stops every bed */
    assert(football_screen_open(&args));game_screen=top;assert(career()->phase==FB_CAREER_MATCH && career()->live.phase==FB_LIVE_CALL);tick();assert(draws>0);
    assert(loops_on()==3 && loop_starts==6); /* a match picked up again from its checkpoint has its crowd */
    /* Species candy waits for a checkpoint: a failed write leaves it pending, the saved one hands it to the profile. */
    {
        FootballCareer *w=(FootballCareer *)career();uint16_t root=gc_species_root_for_starter(w->roster.mon[3].b.species);int32_t had=profile.starters[root].candy_count;
        /* 100 points are 4500 friendship, a full bar even for the longest one (600), and the rest stays on the bar. */
        const int bar=getStarterValueFriendshipCap(gc_starter_cost(root)<1?1:gc_starter_cost(root));const unsigned sum=profile.starters[root].friendship+100u*FB_CANDY_FRIENDSHIP_PER_POINT;
        const int32_t earned=(int32_t)(sum/(unsigned)bar);const uint16_t left=(uint16_t)(sum%(unsigned)bar);
        assert(earned>=1);
        w->candy_pending[3]=100;
        write_ok=false;press(BTN_MENU);answer(1);assert(top==game_screen && w->candy_pending[3]==100 && profile.starters[root].candy_count==had);
        assert(loops_on()==3); /* a Return that did not go through leaves the match, and its crowd, as they were */
        write_ok=true;press(BTN_MENU);answer(1);assert(top==&title && !w->candy_pending[3] && profile.starters[root].candy_count==had+earned && profile.starters[root].friendship==left);
        assert(loops_on()==0 && loop_stops==loop_starts);
    }
    /* Pack without the beds (a card built before them): the match plays with no crowd bed and nothing else changes; and a bed that cannot start (no free voice)
     * takes the ones that did start with it, so there is never a murmur without its roar. */
    {
        const unsigned started=loop_starts,stopped=loop_stops;
        pack_has_football=false;assert(football_screen_open(&args));game_screen=top;tick();tick();assert(career()->phase==FB_CAREER_MATCH && loops_on()==0 && loop_starts==started);
        press(BTN_MENU);answer(4);assert(top==&title);
        pack_has_football=true;loop_allow=2;assert(football_screen_open(&args));game_screen=top;tick();tick();
        assert(loops_on()==0 && loop_starts==started+2 && loop_stops==stopped+2);
        for(unsigned i=0;i<20;++i)tick();
        assert(loop_starts==started+2); /* no retry on every frame */
        press(BTN_MENU);answer(4);assert(top==&title && loops_on()==0);
        loop_allow=3;
        /* the legacy six-player screen: its match is not this one's, so the beds are gone with this screen (when it opens), or, if it refuses to open and this screen stays, they start again */
        assert(football_screen_open(&args));game_screen=top;tick();assert(loops_on()==3);
        legacy_ok=true;press(BTN_MENU);answer(2);assert(loops_on()==0 && top==&title && loop_stops==loop_starts);
        legacy_ok=false;assert(football_screen_open(&args));game_screen=top;tick();assert(loops_on()==3);
        /* the crowd reads the match: a close fourth quarter, third down, the ball with the home side is a bigger moment than the start of a match, and the roar (silent in a calm crowd) stirs */
        assert(loops[1].volume==0);
        {FootballLive *lv=&((FootballCareer *)career())->live;lv->rules.quarter=4;lv->rules.score[0]=lv->rules.score[1]=7;lv->rules.down=3;lv->rules.offense=FB_HOME;
         for(unsigned i=0;i<120;++i)game_screen->update(game_screen,17);
         assert(loops[1].volume>0);}
        press(BTN_MENU);answer(2);assert(loops_on()==0 && top==game_screen);
        game_screen->update(game_screen,17);assert(loops_on()==3); /* (this screen now shows a failure note that is not the crowd's business: no drawing here) */
        /* the end of the match: the beds fade out over a few seconds and are stopped, never before the match is over */
        for(unsigned i=0;i<240;++i)game_screen->update(game_screen,17);
        assert(loops_on()==3);const float last=loops[0].volume;assert(last>0.05f);
        ((FootballCareer *)career())->phase=FB_CAREER_RESULT;
        unsigned frames=0;while(loops_on()){game_screen->update(game_screen,17);assert(++frames<60*20);if(frames==30)assert(loops[0].volume<last*0.8f);}
        assert(frames>60*2 && loop_stops==loop_starts);
        press(BTN_MENU);answer(4);assert(top==&title);
        pack_has_football=true;
    }
    /* Egg vouchers wait the same way: a failed write leaves them due, the saved checkpoint hands them to the profile (once). */
    {
        assert(football_screen_open(&args));game_screen=top;tick();
        FootballCareer *w=(FootballCareer *)career();
        const uint32_t regular=profile.voucher_counts[GC_VOUCHER_REGULAR],premium=profile.voucher_counts[GC_VOUCHER_PREMIUM];
        w->vouchers_regular=3;w->vouchers_premium=1;
        write_ok=false;press(BTN_MENU);answer(1);assert(top==game_screen && w->vouchers_regular==3 && w->vouchers_premium==1);
        assert(profile.voucher_counts[GC_VOUCHER_REGULAR]==regular && profile.voucher_counts[GC_VOUCHER_PREMIUM]==premium);
        write_ok=true;press(BTN_MENU);answer(1);assert(top==&title && !w->vouchers_regular && !w->vouchers_premium);
        assert(profile.voucher_counts[GC_VOUCHER_REGULAR]==regular+3 && profile.voucher_counts[GC_VOUCHER_PREMIUM]==premium+1);
    }
    /* Special teams follow every offensive page of the playcall: a punt is always there, a field goal only from inside range. */
    assert(football_screen_open(&args));game_screen=top;assert(career()->live.phase==FB_LIVE_CALL && career()->live.rules.offense==FB_HOME);
    tick();for(unsigned p=0;p<(FB_PLAY_COUNT+3)/4;++p)press(BTN_RIGHT);tick();assert(special_cards==2);
    sounds_clear();press(BTN_DOWN);press(BTN_ACTION);tick();assert(career()->live.phase==FB_LIVE_CALL && !career()->live.special); /* out of range from the 25 */
    assert(sound_total==2 && !strcmp(sounds[0],"se/football/ui_move") && !strcmp(sounds[1],"se/football/ui_error")); /* the cursor clicks, the kick out of range is refused */
    press(BTN_UP);down=KEY_A;press(BTN_ACTION);tick();
    assert(career()->live.phase==FB_LIVE_SET && career()->live.special==FB_SPECIAL_PUNT && career()->live.controlled==0); /* the same press does not also snap */
    for(unsigned i=0;i<30;++i){tick();}
    assert(career()->live.phase==FB_LIVE_SET);
    sounds_clear();down=KEY_A;tick();assert(career()->live.phase==FB_LIVE_PLAY);
    for(unsigned i=0;i<3000 && career()->live.phase==FB_LIVE_PLAY;++i)tick();
    assert(career()->live.phase==FB_LIVE_DEAD && career()->live.rules.offense==FB_AWAY && career()->live.event!=FB_EVENT_NONE);
    assert(heard("se/football/kick_punt")==1 && !heard("se/football/snap")); /* the punt is heard leaving the foot, and a kick has no snap sound */
    /* The try after a touchdown: two cards, no page flipping, and either choice leaves the call without also snapping. */
    {
        FootballCareer *w=(FootballCareer *)career();
        w->live.phase=FB_LIVE_CALL;w->live.special=FB_SPECIAL_NONE;w->live.rules.offense=FB_HOME;w->live.rules.ball=96;w->live.rules.down=1;w->live.rules.first_down_at=100;
        w->live.conversion=1;w->live.next_offense=FB_AWAY;w->live.after_side=FB_HOME;
        unsigned cards=special_cards;tick();assert(special_cards==cards+2);
        press(BTN_RIGHT);tick();assert(career()->live.conversion==1 && special_cards==cards+4); /* no second page */
        press(BTN_DOWN);press(BTN_ACTION);tick();
        assert(career()->live.conversion==2 && career()->live.phase==FB_LIVE_CALL && !career()->live.special); /* go for two: pick a play next */
        press(BTN_RIGHT);press(BTN_RIGHT);press(BTN_RIGHT);tick();assert(special_cards==cards+4); /* only ordinary play pages */
        press(BTN_ACTION);tick();assert(career()->live.phase==FB_LIVE_SET && career()->live.conversion==2);
        w->live.phase=FB_LIVE_CALL;w->live.special=FB_SPECIAL_NONE;w->live.conversion=1;
        down=KEY_A;press(BTN_ACTION);tick();
        assert(career()->live.phase==FB_LIVE_SET && career()->live.special==FB_SPECIAL_EXTRA_POINT && career()->live.rules.ball==85);
    }
    /* Real card UI: page through and select every offensive and defensive call,
     * alternating touch and buttons; no new ID is merely present in the catalog. */
    {
        FootballCareer *w=(FootballCareer *)career();
        for(unsigned side=0;side<2;++side){
            unsigned count=side?FB_DEF_COUNT:FB_PLAY_COUNT;
            w->live.phase=FB_LIVE_CALL;w->live.special=FB_SPECIAL_NONE;w->live.conversion=0;w->live.rules.offense=side?FB_AWAY:FB_HOME;
            /* Moving right wraps to page one; the rendered footer is the public page state. */
            for(unsigned n=0;n<8;++n){tick();if(on_bottom(side?"Defense 1/":"Playbook 1/"))break;press(BTN_RIGHT);}
            assert(on_bottom(side?"Defense 1/":"Playbook 1/"));
            for(unsigned id=0;id<count;++id){
                if(id%4==0 && id)press(BTN_RIGHT);
                tick();
                if(id&1){assert(game_screen->touch);game_screen->touch(game_screen, id%4%2?200:50,id%4>=2?160:70);}
                else {for(unsigned k=0;k<id%4;++k)press(BTN_DOWN);press(BTN_ACTION);}
                assert(w->live.phase==FB_LIVE_SET);
                assert(side?(unsigned)w->live.defense==id:(unsigned)w->live.play==id);
                w->live.phase=FB_LIVE_CALL;w->live.special=FB_SPECIAL_NONE;
                /* Reset cursor to first option while staying on this page. */
                press(BTN_RIGHT);press(BTN_LEFT);
            }
        }
        assert(offense_cards==((1u<<FB_PLAY_COUNT)-1));assert(defense_cards==((1u<<FB_DEF_COUNT)-1));
    }
    /* Film Study: pips for what the trainer has called this drive in the playcall's header (its schemes while the human attacks, its Run and Pass
     * calls while the human defends), a READ tag on each play card the trainer's defense has read, and the read named on the snap. */
    {
        FootballCareer *w=(FootballCareer *)career();
        static const uint8_t schemes[5]={FB_FILM_MAN,FB_FILM_ZONE,FB_FILM_BLITZ,FB_FILM_ZONE,FB_FILM_MAN},calls[5]={FB_FILM_RUN,FB_FILM_PASS,FB_FILM_PASS,FB_FILM_PASS,FB_FILM_RUN};
        const uint8_t half=w->live.rules.quarter>=3;
        #define PIPS(count,first_x,last_right) do{count=0;first_x=1e9f;last_right=-1e9f;for(unsigned r_=0;r_<fake.rect_count;++r_){const FakeRect *q_=&fake.rects[r_]; \
            if(q_->w==8 && q_->h==8 && q_->y==FM_HEAD_Y+10){++count;if(q_->x<first_x)first_x=q_->x;if(q_->x+q_->w>last_right)last_right=q_->x+q_->w;}}}while(0)
        #define TEXTS(prefix,count) do{count=0;for(unsigned t_=0;t_<fake.text_count;++t_)count+=!strcmp(fake.texts[t_].text,prefix);}while(0)
        unsigned pips,reads;float first,last;
        /* the tag of card 0..3 of the page (2 x 2, football_live_screen.c: 6 px in and 56 px down in its card, the text 3 and 2 px inside it) */
        #define TAG(card) ({const char *found_=NULL;for(unsigned t_=0;t_<fake.text_count;++t_)if(fake.texts[t_].box.x==10+((card)%2)*155+6+3 && fake.texts[t_].box.y==40+((card)/2)*87+56+2)found_=fake.texts[t_].text;found_;})
        w->live.phase=FB_LIVE_CALL;w->live.special=FB_SPECIAL_NONE;w->live.conversion=0;w->live.film_stacks=0;
        /* the human attacks: five scheme pips right-aligned at 232 (two px of gap after the last), READ x2 on the two runs of page one, READ x1 on the two passes */
        w->live.rules.offense=FB_HOME;
        w->live.film=(FootballFilm){.live=true,.side=FB_HOME,.half=half,.calls={3,2},.off_n=5,.def_n=5};
        memcpy(w->live.film.def,schemes,5);memcpy(w->live.film.off,calls,5);
        for(unsigned n=0;n<8;++n){tick();if(on_bottom("Playbook 1/"))break;press(BTN_RIGHT);}
        assert(on_bottom("Playbook 1/"));
        PIPS(pips,first,last);assert(pips==5 && first==182 && last==230);
        TEXTS("READ x2",reads);assert(reads==2);TEXTS("READ x1",reads);assert(reads==2);
        /* a run is the first and third card of page one, a pass the second and fourth: each carries its own category's stacks */
        assert(!strcmp(TAG(0),"READ x2") && !strcmp(TAG(1),"READ x1") && !strcmp(TAG(2),"READ x2") && !strcmp(TAG(3),"READ x1"));
        w->live.film.calls[0]=0;tick();assert(!TAG(0) && !TAG(2) && !strcmp(TAG(1),"READ x1") && !strcmp(TAG(3),"READ x1")); /* only the passes are a habit */
        w->live.film.calls[0]=3;
        /* no habit yet: the pips stay (they are the trainer's calls), the tags go */
        w->live.film.calls[0]=1;w->live.film.calls[1]=1;tick();
        PIPS(pips,first,last);assert(pips==5);TEXTS("READ x1",reads);assert(!reads && !on_bottom("READ"));
        /* never more than FB_FILM_PIPS */
        w->live.film.def_n=FB_FILM_PIPS;tick();PIPS(pips,first,last);assert(pips==FB_FILM_PIPS && first==152);
        /* the tally of another possession shows nothing, and neither does the other half */
        w->live.film.side=FB_AWAY;tick();PIPS(pips,first,last);assert(!pips);
        w->live.film.side=FB_HOME;w->live.film.half=(uint8_t)!half;tick();PIPS(pips,first,last);assert(!pips && !on_bottom("READ"));
        w->live.film.half=half;w->live.film.calls[0]=4;
        /* the try and the special teams page are not drives */
        w->live.conversion=2;tick();PIPS(pips,first,last);assert(!pips && !on_bottom("READ"));w->live.conversion=0;
        for(unsigned n=0;n<8;++n){tick();if(on_bottom("Special teams"))break;press(BTN_RIGHT);}
        assert(on_bottom("Special teams"));PIPS(pips,first,last);assert(!pips && !on_bottom("READ"));
        for(unsigned n=0;n<8;++n){tick();if(on_bottom("Playbook 1/"))break;press(BTN_RIGHT);}
        /* the human defends: the trainer's calls, right-aligned at the header's edge; no tags (a defense is not a play to read) */
        w->live.rules.offense=FB_AWAY;
        w->live.film=(FootballFilm){.live=true,.side=FB_AWAY,.half=half,.calls={2,3},.off_n=4,.def_n=2};
        memcpy(w->live.film.off,calls,4);
        for(unsigned n=0;n<8;++n){tick();if(on_bottom("Defense 1/"))break;press(BTN_RIGHT);}
        assert(on_bottom("Defense 1/"));
        PIPS(pips,first,last);assert(pips==4 && first==264 && last==302);assert(!on_bottom("READ"));
        w->live.film.side=FB_HOME;tick();PIPS(pips,first,last);assert(!pips);
        /* the snap names the read from the human's side */
        w->live.rules.offense=FB_HOME;w->live.snap_offense=FB_HOME;w->live.phase=FB_LIVE_SET;w->live.film_stacks=2;tick();assert(on_bottom("They read it x2") && !on_bottom("You read it"));
        w->live.rules.offense=FB_AWAY;w->live.snap_offense=FB_AWAY;tick();assert(on_bottom("You read it x2") && !on_bottom("They read it"));
        /* after an interception the ball is the other team's, but the read was made on the human's snap */
        w->live.rules.offense=FB_AWAY;w->live.snap_offense=FB_HOME;tick();assert(on_bottom("They read it x2") && !on_bottom("You read it"));
        w->live.film_stacks=0;tick();assert(!on_bottom("They read it") && !on_bottom("You read it"));
        w->live.film_stacks=3;w->live.special=FB_SPECIAL_PUNT;tick();assert(!on_bottom("They read it") && !on_bottom("You read it"));
        #undef PIPS
        #undef TEXTS
        #undef TAG
        w->live.special=FB_SPECIAL_NONE;w->live.film_stacks=0;memset(&w->live.film,0,sizeof w->live.film);
        w->live.phase=FB_LIVE_CALL;w->live.rules.offense=FB_HOME;
    }
    /* Every other menu, drawn: the result, the experience, evolution, shop and end screens, the checkpoint error, and a failed save on top. */
    {
        FootballCareer *w=(FootballCareer *)career();
        static const FootballCareerPhase phases[]={FB_CAREER_DRAFT,FB_CAREER_LINEUP,FB_CAREER_READY,FB_CAREER_RESULT,FB_CAREER_EXP,FB_CAREER_EVOLVE,FB_CAREER_SHOP,FB_CAREER_END,FB_CAREER_ERROR};
        w->evolution_count=3;w->evolutions[0]=2;w->evolutions[1]=3;w->evolutions[2]=6;w->wallet=1234;w->round=5;w->wins=4;w->mega=2;
        for(unsigned i=0;i<sizeof phases/sizeof phases[0];++i){
            w->phase=phases[i];
            if(phases[i]==FB_CAREER_DRAFT)snprintf(w->message,sizeof w->message,"Over budget: 55.00 points at most.");
            if(phases[i]==FB_CAREER_ERROR)snprintf(w->message,sizeof w->message,"The checkpoint could not be read: it is kept as it is, and a new playoff can be started from the title screen.");
            draw_both();
            if(phases[i]==FB_CAREER_RESULT){w->live.rules.winner=w->live.rules.winner==FB_HOME?FB_AWAY:FB_HOME;draw_both();} /* a win and a loss */
        }
        /* The egg vouchers: a won match tells which one it pays (a Regular one for a Gym Leader, a Plus one for an Elite Four member, a Premium
         * one for the Champion), a loss pays nothing, and only the Champion's win ends the playoff with the Premium one. */
        static const char *const voucher[3]={"+1 Egg Voucher","+1 Egg Voucher Plus","+1 Egg Voucher Premium"};
        for(unsigned round=1;round<=FB_CAREER_ROUNDS;++round){
            const unsigned kind=round<=8?0:round<=12?1:2;
            w->round=round;w->wins=round-1;w->phase=FB_CAREER_RESULT;w->live.rules.winner=FB_HOME;draw_both();
            for(unsigned k=0;k<3;++k)assert(bottom_is(voucher[k])==(k==kind));
            w->live.rules.winner=FB_AWAY;draw_both();assert(!on_bottom("+1 Egg Voucher"));
        }
        w->phase=FB_CAREER_END;w->round=FB_CAREER_ROUNDS;w->wins=4;draw_both();assert(!on_bottom("Egg Voucher Premium"));
        w->wins=FB_CAREER_ROUNDS-1;draw_both();assert(!on_bottom("Playoff champion") && !on_bottom("Egg Voucher Premium"));
        w->wins=FB_CAREER_ROUNDS;draw_both();assert(on_bottom("Playoff champion") && on_bottom("Egg Voucher Premium earned"));
        w->round=5;w->wins=4;
        w->phase=FB_CAREER_SHOP;press(BTN_RIGHT);press(BTN_DOWN);draw_both();
        w->message[0]=0;w->mega=-1;w->phase=FB_CAREER_READY;draw_both();
        /* Before every match of the playoff the top screen introduces the opponent: the role, the name, the type of the team they bring (the
         * Champion's has none) and the round, with the trainer's portrait. The bottom screen counts the rounds out of thirteen. */
        {
            static const char *const names[FB_CAREER_ROUNDS]={"Brock","Misty","Lt. Surge","Erika","Janine","Sabrina","Blaine","Giovanni","Lorelei","Bruno","Agatha","Lance","Blue"};
            static const char *const kinds[FB_CAREER_ROUNDS]={"Rock","Water","Electric","Grass","Poison","Psychic","Fire","Ground","Ice","Fighting","Ghost","Dragon",NULL};
            for(unsigned round=1;round<=FB_CAREER_ROUNDS;++round){
                w->round=round;w->wins=round-1;w->phase=FB_CAREER_READY;portrait_trainer=-1;const unsigned before=portraits,drawn=sprite_draws;draw_both();
                const FootballOpponent *o=football_opponent(round);
                assert(o && on_top(round<=8?"Gym Leader":round<=12?"Elite Four":"Champion") && on_top(names[round-1]));
                if(kinds[round-1]){char type[32];snprintf(type,sizeof type,"%s-type team",kinds[round-1]);assert(on_top(type));}else assert(on_top("Stacked team"));
                char count[32];snprintf(count,sizeof count,"Round %u of 13",round);assert(on_top(count));
                assert(portraits==before+1 && sprite_draws==drawn+1 && portrait_trainer==o->trainer_type);
                char bottom[32];snprintf(bottom,sizeof bottom,"Round %u / 13",round);assert(on_bottom(bottom));char head[32];snprintf(head,sizeof head,"Round %u / 13",round);assert(on_top(head));
            }
            w->round=5;w->wins=4;w->phase=FB_CAREER_READY;draw_both();
        }
    }
    /* The shop with evolution items: a Growlithe (Fire Stone), an Eevee (Water and Thunder Stones) and a Scyther (the rare Black Augurite). */
    {
        FootballCareer *w=(FootballCareer *)career();
        static const struct { unsigned member,species; } made[3]={{0,58},{1,133},{2,123}};
        for(unsigned i=0;i<3;++i){w->roster.mon[made[i].member].b.species=(int)made[i].species;w->roster.mon[made[i].member].b.form=0;assert(football_roster_refresh(&w->roster,made[i].member));w->roster.mega_item[made[i].member]=0;}
        w->stone_target=-1;w->stone2_target=-1;w->stone2_item=0;w->mega=-1;memset(w->sold,0,sizeof w->sold);w->wallet=2000;w->round=3;w->wins=3;w->message[0]=0;
        w->phase=FB_CAREER_READY;tick();
        w->evo_count=4;
        w->evo[0]=(FootballEvoOffer){.member=0,.item=5,.state=FB_EVO_OFFER,.species=59,.price=450};
        w->evo[1]=(FootballEvoOffer){.member=1,.item=6,.state=FB_EVO_OFFER,.species=134,.price=450};
        w->evo[2]=(FootballEvoOffer){.member=1,.item=7,.state=FB_EVO_OFFER,.species=135,.price=450};
        w->evo[3]=(FootballEvoOffer){.member=2,.item=51,.state=FB_EVO_OFFER,.species=900,.price=1025};
        for(unsigned i=0;i<4;++i)assert(football_career_evo_valid(w,&w->evo[i]));
        unsigned icons=icon_loads;w->phase=FB_CAREER_SHOP;tick();assert(icon_loads==icons+4+6); /* one icon for each evolution item and one for each of the six vitamins */
        for(unsigned i=0;i<13;++i){assert(w->evo_count==4);tick();press(BTN_DOWN);} /* every row (eight fixed, four evolutions, Continue), and round to the first again */
        tick();assert(on_bottom("Carbos") && on_bottom("Protein") && on_bottom("HP Up") && on_bottom("Iron") && on_bottom("Calcium") && on_bottom("Zinc") && on_bottom("Growlithe: Fire Stone")); /* the first page of nine rows */
        assert(!on_bottom("Eevee: Water Stone") && !on_bottom("Continue to next round"));
        for(unsigned i=0;i<9;++i){press(BTN_DOWN);}tick(); /* the second page: the rest of the evolutions and Continue */
        assert(on_bottom("Eevee: Water Stone") && on_bottom("Eevee: Thunder Stone") && on_bottom("Scyther: Black Augurite") && on_bottom("Continue to next round") && on_bottom("1025") && !on_bottom("Carbos"));
        for(unsigned i=0;i<4;++i){press(BTN_DOWN);}tick(); /* round to the first again */
        assert(on_bottom("Carbos"));
        assert(on_bottom("450") && !on_top("Growlithe >")); /* on Carbos: no evolution preview */
        for(unsigned i=0;i<8;++i){press(BTN_DOWN);}tick(); /* on the first evolution offer */
        assert(on_top("Growlithe > Arcanine") && on_top_change() && on_top("Growlithe evolves into Arcanine.") && on_bottom("A: buy for 450    Up/Down: choose") && !on_bottom("A: buy for 450    Up/Down: choose    Not"));
        press(BTN_DOWN);press(BTN_DOWN);press(BTN_DOWN);tick();assert(on_top("Scyther > Kleavor") && on_top("Scyther evolves into Kleavor. A rare item.") && on_bottom("A: buy for 1025"));
        w->wallet=1000;tick();assert(on_bottom("A: buy for 1025    Up/Down: choose    Not enough cash"));w->wallet=2000;
        /* Buying: the member evolves, the cash goes, the note shows until the cursor moves. */
        press(BTN_UP);press(BTN_UP);press(BTN_UP);tick();press(BTN_ACTION);tick();
        assert(w->roster.mon[0].b.species==59 && w->wallet==2000-450 && w->evo[0].state==FB_EVO_SOLD && on_bottom("Growlithe evolved into Arcanine!") && on_top("Growlithe evolved into Arcanine!"));
        press(BTN_DOWN);tick();assert(!w->message[0] && on_top("Eevee > Vaporeon") && on_bottom("A: buy for 450"));
        press(BTN_ACTION);tick();assert(w->roster.mon[1].b.species==134 && w->evo[2].state==FB_EVO_VOID); /* the other Eevee stone no longer fits */
        press(BTN_DOWN);tick();assert(on_bottom("Vaporeon: Thunder Stone") && on_bottom("Evolved") && on_bottom("This Pokemon evolved another way.") && !on_top("Vaporeon >"));
        press(BTN_ACTION);tick();assert(w->wallet==2000-450-450); /* nothing bought */
        press(BTN_UP);press(BTN_UP);tick();assert(on_bottom("Sold") && on_bottom("Bought: this Pokemon has evolved.")); /* back on the Growlithe row */
        /* A tap on a row is the cursor and A: the Scyther row is the third of the second page, and the rare stone is bought. */
        press(BTN_DOWN);tick(); /* onto the second page */
        w->wallet=1100;game_screen->touch(game_screen,100,FM_LIST_Y+FM_LIST_PAD+2*FM_ROW_PITCH+8);tick();
        assert(w->roster.mon[2].b.species==900 && w->wallet==75 && w->evo[3].state==FB_EVO_SOLD && on_bottom("Scyther evolved into Kleavor!"));
        /* The continue row leaves the shop and clears the shelf. */
        press(BTN_DOWN);tick();assert(!w->message[0] && on_bottom("Target ")); /* the cursor moved on from the Scyther row to Continue */
        press(BTN_ACTION);tick();assert(w->phase==FB_CAREER_READY && w->evo_count==0);
    }
    /* The six vitamins: together at the top of the list, three sales a round in all, and how many are left. */
    {
        FootballCareer *w=(FootballCareer *)career();
        w->evo_count=0;memset(w->evo,0,sizeof w->evo);memset(w->sold,0,sizeof w->sold);memset(w->bought,0,sizeof w->bought);w->message[0]=0;
        w->stone_target=-1;w->stone2_target=-1;w->round=3;w->wins=3;w->wallet=2000;
        for(unsigned k=0;k<FB_SHOP_FIXED;++k)w->prices[k]=90+k;
        memset(w->roster.stamina,0,sizeof w->roster.stamina);memset(w->roster.tackling,0,sizeof w->roster.tackling);memset(w->roster.speed,0,sizeof w->roster.speed);
        w->phase=FB_CAREER_READY;tick();w->phase=FB_CAREER_SHOP;tick();
        assert(on_bottom("HP Up") && on_bottom("Protein") && on_bottom("Iron") && on_bottom("Calcium") && on_bottom("Zinc") && on_bottom("Carbos") && !on_bottom("(2 left)"));
        /* the rows in order: the six vitamins, then the two stones (here without a holder) */
        {static const char *const rows[8]={"HP Up","Protein","Iron","Calcium","Zinc","Carbos","Mega stone","Mega stone"};
         for(unsigned r=0;r<8;++r){tick();assert(r>5 || on_bottom(rows[r]));press(BTN_DOWN);}
         press(BTN_DOWN);tick();} /* past Continue, back on the first row */
        assert(on_top("HP Up: +2 Stamina for") && on_top_has("(0 of 20). Vitamins left this round: 3."));
        press(BTN_ACTION);tick();
        assert(w->bought[4]==1 && total(w->roster.stamina)==2 && w->wallet==2000-94 && on_bottom("HP Up (2 left)") && on_bottom("Iron (2 left)") && !on_bottom("Sold"));
        press(BTN_DOWN);press(BTN_DOWN);tick(); /* Iron */
        press(BTN_ACTION);tick();
        assert(w->bought[5]==1 && total(w->roster.tackling)==2 && on_bottom("Iron (1 left)"));
        press(BTN_ACTION);tick();
        assert(w->bought[5]==2 && !on_bottom("Sold") == false); /* the third vitamin: every vitamin row is sold now */
        assert(w->sold[4] && w->sold[5] && w->sold[0] && w->sold[1] && w->sold[6] && w->sold[7] && w->wallet==2000-94-2*95);
        press(BTN_UP);tick();press(BTN_ACTION);tick(); /* a fourth, of a kind not bought yet, is not sold */
        assert(w->bought[1]==0 && w->wallet==2000-94-2*95 && on_bottom("Sold"));
        w->round=3;w->message[0]=0;
    }
    /* A Mega Stone has a fixed holder: changing the vitamin target must not mislabel it. */
    {
        FootballCareer *w=(FootballCareer *)career();
        w->phase=FB_CAREER_READY;tick();
        w->roster.mon[1].b.species=SPECIES_ID_MAWILE;w->roster.mon[1].b.form=0;
        assert(football_roster_refresh(&w->roster,1));w->roster.mega_item[1]=0;
        w->stone_target=1;w->stone_item=FORM_CHANGE_ITEM_MAWILITE;
        w->wallet=1500;w->prices[2]=1000;w->sold[2]=false;w->message[0]=0;
        w->phase=FB_CAREER_SHOP;tick();for(unsigned i=0;i<6;++i){press(BTN_DOWN);}tick(); /* the first stone is the seventh row, under the six vitamins */
        assert(on_bottom("Mawile: Mawilite") && on_bottom("Holder: Mawile") && on_top("Mawile") && on_top("For Mawile. Select Mega"));
        press(BTN_RIGHT);tick();assert(on_bottom("Holder: Mawile") && on_top("Mawile"));
        press(BTN_ACTION);tick();assert(w->wallet==500 && w->roster.mega_item[1]==FORM_CHANGE_ITEM_MAWILITE && on_bottom("Sold"));
        /* The second stone offer (row eight) has its own holder, name, price and Sold mark. */
        w->roster.mon[3].b.species=3;w->roster.mon[3].b.form=0; /* Venusaur */
        assert(football_roster_refresh(&w->roster,3));w->roster.mega_item[3]=0;
        w->stone2_target=3;w->stone2_item=FORM_CHANGE_ITEM_VENUSAURITE;w->prices[3]=1000;w->sold[3]=false;w->wallet=1500;w->message[0]=0;
        w->phase=FB_CAREER_READY;tick();w->phase=FB_CAREER_SHOP;tick(); /* the shop's names and icons are prepared on entering */
        for(unsigned i=0;i<7;++i){press(BTN_DOWN);}tick();
        assert(on_bottom("Venusaur: Venusaurite") && on_bottom("Holder: Venusaur") && on_top("For Venusaur. Select Mega"));
        press(BTN_ACTION);tick();assert(w->wallet==500 && w->roster.mega_item[3]==FORM_CHANGE_ITEM_VENUSAURITE && w->sold[3] && w->sold[2]);
        w->stone2_target=-1;tick();assert(on_top("Mega Stones require a compatible holder."));
        press(BTN_UP);tick();
        w->stone_target=-1;tick();assert(on_top("Mega Stones require a compatible holder."));
    }
    {
        static const char *const seen[]={"Pick your ","Lineup","Swap ","Playoffs","Round 5 / 13","Choose your play","Special teams","Go for two","Touchdown!","Live play","Match won","Achievement!","Playoff elimination","Experience","Choose an evolution","Shop","Cash 1234","Playoff complete","Checkpoint preserved","Species candy","+1 Egg Voucher Premium","Egg Voucher Premium earned","Mega evolution","Tap the map","Circle Pad","Growlithe: Fire Stone","Growlithe > Arcanine","Eevee > Vaporeon"};
        for(unsigned i=0;i<sizeof seen/sizeof seen[0];++i)if(!fake_saw(seen[i]))fprintf(stderr,"never drawn: %s\n",seen[i]);
        for(unsigned i=0;i<sizeof seen/sizeof seen[0];++i)assert(fake_saw(seen[i]));
    }
    press(BTN_MENU);answer(4);assert(top==&title);
    /* A finished playoff starts over by itself: leaving its end screen removes the checkpoint, so the next visit is a new draft. */
    {
        static unsigned char stale[FB_CAREER_SAVE_MAX];size_t stale_length=0;
        /* A fresh draft of 22 (the checkpoint is written when it is complete), then the playoff is put on its end screen. */
        #define DRAFT_ALL() do{assert(football_screen_open(&args));game_screen=top;assert(career()->phase==FB_CAREER_DRAFT && career()->roster.count==0);\
            for(unsigned k=0;k<22;++k){tick();press(BTN_ACTION);if(k<21)press(BTN_DOWN);}tick();assert(career()->phase==FB_CAREER_READY && length>0);}while(0)
        #define END_SCREEN() do{FootballCareer *e=(FootballCareer *)career();e->round=4;e->wins=3;e->mega=-1;e->stone_target=e->stone2_target=-1;e->evo_count=0;\
            e->message[0]=0;memset(e->sold,0,sizeof e->sold);e->phase=FB_CAREER_END;}while(0)
        /* A resumed playoff is not a draft: the old test left a checkpoint, take it away first. */
        length=0;
        DRAFT_ALL();END_SCREEN();
        FootballCareer *w=(FootballCareer *)career();
        w->vouchers_regular=2;const uint32_t regular=profile.voucher_counts[GC_VOUCHER_REGULAR];
        /* The end checkpoint cannot be written: the player stays, nothing is removed, the vouchers stay due. */
        unsigned before=removed;const size_t kept=length;write_ok=false;
        game_screen->update(game_screen,17);assert(w->phase==FB_CAREER_END); /* not drawn: the failed-save notice sits over the header, which the lint reads as an overlap */
        press(BTN_ACTION);assert(top==game_screen && length==kept && removed==before && w->vouchers_regular==2);
        assert(profile.voucher_counts[GC_VOUCHER_REGULAR]==regular);
        /* The write works again: A saves it (the vouchers reach the profile with it), removes it and leaves. */
        write_ok=true;press(BTN_ACTION);
        assert(top==&title && length==0 && removed==before+1 && w->vouchers_regular==0 && profile.voucher_counts[GC_VOUCHER_REGULAR]==regular+2);
        assert(football_screen_open(&args));game_screen=top;
        assert(career()->phase==FB_CAREER_DRAFT && career()->roster.count==0 && career()->wins==0 && career()->round==1); /* nothing to resume, nothing to delete */
        press(BTN_MENU);answer(4);assert(top==&title && length==0);
        /* By a tap, through the pause menu's save-and-return, and through its return without saving: every way out of the end screen clears it. */
        for(unsigned way=0;way<3;++way){
            DRAFT_ALL();END_SCREEN();tick();tick();assert(length>0);before=removed;
            if(way==0)game_screen->touch(game_screen,160,100);
            else{press(BTN_MENU);answer(way==1?1:4);}
            assert(top==&title && length==0 && removed==before+1);
        }
        /* A finished checkpoint left by an older version (or by a power cut on the end screen) is discarded when it is loaded. */
        DRAFT_ALL();END_SCREEN();tick();tick();assert(length>0);
        memcpy(stale,bytes,length);stale_length=length;
        press(BTN_MENU);answer(4);assert(top==&title && length==0);
        memcpy(bytes,stale,stale_length);length=stale_length;before=removed;
        assert(football_screen_open(&args));game_screen=top;
        assert(career()->phase==FB_CAREER_DRAFT && career()->roster.count==0 && career()->round==1 && career()->wins==0);
        assert(length==0 && removed==before+1);
        press(BTN_MENU);answer(4);assert(top==&title);
        /* A playoff that is not over is still resumed, and leaving it by the pause menu keeps its checkpoint. */
        DRAFT_ALL();assert(length>0);
        press(BTN_MENU);answer(1);assert(top==&title && length>0);
        assert(football_screen_open(&args));game_screen=top;assert(career()->phase==FB_CAREER_READY && career()->roster.count==22);
        press(BTN_MENU);answer(4);assert(top==&title && length>0);
        #undef DRAFT_ALL
        #undef END_SCREEN
    }
    puts("football live screen: real 22-player draft, assignment, playcall/snap separation, held movement, pause, save/resume and failed-write retry passed");
}

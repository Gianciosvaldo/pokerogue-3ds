#include "football_screen.h"
#include "football_live_systems.h"
#include "football_draft.h"
#include "football_weather_draft.h"
#include "football_sound.h"
#include "football_live_art.h"
#include "football_menu.h"
#include "football_half.h"
#include "football_mvp.h"
#include "football_rating.h"
#include "football_shop_render.h"
#include "gm_item_ui.h"
#include "pr_enums.h"
#include "save.h"
#include "ui.h"
#include "mui.h"
#include "menu_fakes.h"
#include <3ds.h>
#include <assert.h>
#include <errno.h>
#include <math.h>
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
static char pushed[32][72];static int pushed_count; /* the labels of the last menu pushed */
void ui_push_options(const char *const *o,int count,bool cancel,void(*done)(int,void*),void *arg){assert(o && count>0 && count<=32 && cancel);for(int i=0;i<count;++i)snprintf(pushed[i],sizeof pushed[i],"%s",o[i]);pushed_count=count;top=&overlay;answer_fn=done;answer_arg=arg;}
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
static unsigned fronts;static menu_mon last_front;static bool front_ready;static rr_frame front_frame={.src_w=96,.src_h=96};
bool football_render_load_front(FootballRenderer *r,unsigned slot,const menu_mon *m){assert(r->text && slot<22 && m->species);++fronts;last_front=*m;return true;}
bool football_render_load_compact(FootballRenderer *r,unsigned slot,const menu_mon *m){assert(r->text && slot<22 && m->species);++loads;return true;}
const rr_frame *football_render_front_frame(const FootballRenderer *r,unsigned slot,uint32_t ms){(void)r;(void)ms;return front_ready && slot==0?&front_frame:NULL;}
static unsigned sprite_draws;
bool football_render_draw_sprite(const rr_frame *f,float x,float y,float scale,bool left){(void)x;(void)y;(void)scale;(void)left;if(f)++sprite_draws;return false;}
/* the opponent card's portrait: the pack's trainer sprite of the round's Gym Leader, Elite Four member or Champion */
static int portrait_trainer=-1;static unsigned portraits;static const rr_frame portrait_frame={.src_w=64,.src_h=80};
const char *gm_trainer_sprite_key(int type,int variant,int partner){(void)variant;(void)partner;portrait_trainer=type;return "fake_trainer";}
const rr_frame *img_anim_frame(const char *key,int i){assert(!strcmp(key,"images/trainer/fake_trainer") && i==0);++portraits;return &portrait_frame;}
/* the species icons and type labels of the draft grid: each drawn wholly on the screen it is drawn on */
static unsigned species_icons,species_log[64],species_log_n;static float icon_x[64],icon_y[64];
void pxa_icon(int species,float x,float y,float scale,rr_color tint){(void)tint;assert(species>0 && scale>0 && x>=0 && y>=0 && x+32*scale<=fake.screen_w && y+32*scale<=fake.screen_h);++species_icons;if(species_log_n<64){icon_x[species_log_n]=x;icon_y[species_log_n]=y;species_log[species_log_n++]=(unsigned)species;}}
/* the icons of a frame fall in a nine-column grid of 34 px cells in four rows of 41, in order, none outside the grid's window */
static bool icons_inside_grid(void){for(unsigned i=0;i<species_log_n;++i){if(icon_x[i]!=6+(i%9)*34 || icon_y[i]!=29+(i/9)*41)return false;}return true;}
static unsigned type_labels;void pxa_type(int type,float x,float y){assert(type>=0 && type<18 && x>=0 && y>=0 && x+32<=fake.screen_w && y+14<=fake.screen_h);++type_labels;}
void pxa_tick(float dt){assert(dt>=0);}
static unsigned platforms;static float platform_x,platform_y;void ui_platform(const char *biome,float x,float y){assert(biome && biome[0] && x>=0 && x<320 && y>=0 && y<240);++platforms;platform_x=x;platform_y=y;}
static unsigned icons_drawn;static float drawn_x,drawn_y,drawn_scale;void rr_draw(const rr_frame *f,float x,float y,const rr_draw_opts *o){assert(f && o && o->scale_x>0 && x>=0 && x<320 && y>=0 && y<240);++icons_drawn;drawn_x=x;drawn_y=y;drawn_scale=o->scale_x;}
/* the colour of each player's base the art was told to draw (+1 green, -1 red) */
static int8_t bases[22];static unsigned shown_weather,shown_terrain;static float shown_flash;
/* the line that stands in the scoreboard's place before the snap (the summon messages): the screen puts it in the renderer, the art draws it */
static char notice[96];
void football_live_art_top(FootballRenderer *r,const FootballCareer *c,const FootballCamera *cam,unsigned ms)
{
    (void)c;(void)cam;(void)ms;++draws;memcpy(bases,r->base,sizeof bases);shown_weather=r->weather;shown_terrain=r->terrain;shown_flash=r->flash;
    if(r->message){assert(r->message[0] && strlen(r->message)<sizeof notice);snprintf(notice,sizeof notice,"%s",r->message);}
}
const char *i18n_ability_name(int id){static char names[4][24];static unsigned at;char *name=names[at++%4];snprintf(name,24,"Ability %d",id);return name;} /* a few buffers, as the real names are all alive at once */
static uint32_t offense_cards,defense_cards;
static int selected_play=-1; /* the play card that was drawn with the cursor on it (last draw), -1 for none */
void football_live_art_card(FootballRenderer *r,FootballPlayId p,float x,float y,float w,float h,bool selected){(void)r;assert(p<FB_PLAY_COUNT);offense_cards|=1u<<p;(void)x;(void)y;(void)w;(void)h;if(selected)selected_play=(int)p;}
static unsigned special_cards;
const char *football_live_art_special_name(FootballSpecial k){return k==FB_SPECIAL_PUNT?"PUNT":"KICK";}
void football_live_art_special_card(FootballRenderer *r,FootballSpecial k,const char *detail,float x,float y,float w,float h,bool selected,bool enabled){(void)r;(void)k;(void)x;(void)y;(void)w;(void)h;(void)selected;(void)enabled;assert(detail && detail[0]);++special_cards;}
void football_live_art_defense_card(FootballRenderer *r,FootballDefenseId d,float x,float y,float w,float h,bool selected){(void)r;assert(d<FB_DEF_COUNT);defense_cards|=1u<<d;(void)x;(void)y;(void)w;(void)h;(void)selected;}
static unsigned icon_loads;static const rr_frame icon={.src_w=16,.src_h=16};
const rr_frame *mui_frame(const char *key,const char *frame){assert(!strcmp(key,"items") && frame && frame[0]);++icon_loads;return &icon;}
bool football_shop_prepare(FootballShopView *v,const FootballSeason *s){assert(s->phase==FB_SEASON_SHOP);memset(v,0,sizeof *v);const gm_item_ui *item=gm_item_ui_find("RARE_FORM_CHANGE_ITEM",s->shop[2].classic_arg);if(item)v->names[2]=item->name;return true;}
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
static char top_texts[FAKE_CAP][128];static float top_text_x[FAKE_CAP],top_text_y[FAKE_CAP],top_text_w[FAKE_CAP];static unsigned top_text_count;
static void draw_both(void)
{
    notice[0]=0;species_log_n=0;fake_begin(RR_TOP);game_screen->draw(game_screen,RR_TOP);fake_check();
    top_text_count=fake.text_count;for(unsigned i=0;i<fake.text_count;++i){snprintf(top_texts[i],sizeof top_texts[i],"%s",fake.texts[i].text);top_text_x[i]=fake.texts[i].box.x;top_text_y[i]=fake.texts[i].box.y;top_text_w[i]=fake.texts[i].box.w;}
    fake_begin(RR_BOTTOM);game_screen->draw(game_screen,RR_BOTTOM);fake_check();
}
/* What the last frame showed on each screen (fake_saw remembers everything ever drawn). */
static bool on_top(const char *prefix){for(unsigned i=0;i<top_text_count;++i)if(!strncmp(top_texts[i],prefix,strlen(prefix)))return true;return false;}
/* A stat cell that shows a change ("52>67"): a digit, '>', a digit. */
static unsigned total(const uint8_t *boost){unsigned sum=0;for(unsigned i=0;i<22;++i)sum+=boost[i];return sum;}
/* this exact text on the top screen, with its left edge in [x0,x1) and its top at y */
static bool top_right(const char *text,float right,float y){for(unsigned i=0;i<top_text_count;++i)if(!strcmp(top_texts[i],text) && fabsf(top_text_x[i]+top_text_w[i]-right)<.6f && fabsf(top_text_y[i]-y)<.6f)return true;return false;}
static bool top_at(const char *text,float x0,float x1,float y){for(unsigned i=0;i<top_text_count;++i)if(!strcmp(top_texts[i],text) && top_text_x[i]>=x0 && top_text_x[i]<x1 && fabsf(top_text_y[i]-y)<.6f)return true;return false;}
static unsigned top_count(const char *text){unsigned n=0;for(unsigned i=0;i<top_text_count;++i)n+=!strcmp(top_texts[i],text);return n;}
static unsigned bottom_count(const char *text){unsigned n=0;for(unsigned i=0;i<fake.text_count;++i)n+=!strcmp(fake.texts[i].text,text);return n;}
static bool top_exact(const char *text){for(unsigned i=0;i<top_text_count;++i)if(!strcmp(top_texts[i],text))return true;return false;}
/* rectangles the bottom screen drew (fills carry no colour here: a place and a size) */
static unsigned rects_sized(float w,float h){unsigned n=0;for(unsigned i=0;i<fake.rect_count;++i)n+=fabsf(fake.rects[i].w-w)<.01f && fabsf(fake.rects[i].h-h)<.01f;return n;}
static bool rect_at(float x,float y,float w,float h){for(unsigned i=0;i<fake.rect_count;++i)if(fabsf(fake.rects[i].x-x)<.01f && fabsf(fake.rects[i].y-y)<.01f && fabsf(fake.rects[i].w-w)<.01f && fabsf(fake.rects[i].h-h)<.01f)return true;return false;}
/* The table on the top screen drawn again, with the row on the cursor: its highlight and arrow on that row alone, a thin line under every row, a stripe behind every other one. The bottom screen is drawn again after it. */
static void table_rows(unsigned cursor_row)
{
    fake_begin(RR_TOP);game_screen->draw(game_screen,RR_TOP);
    assert(fake.cursor_count==1 && fake.cursor_x==20 && fake.cursor_y==47+16*cursor_row+7);
    for(unsigned i=0;i<11;++i){
        const float y=47+16*i;
        assert(rect_at(16,y+15,368,1) && rect_at(16,y,368,15)==(i==cursor_row) && rect_at(16,y,368,16)==(i%2==0));
    }
    fake_begin(RR_BOTTOM);game_screen->draw(game_screen,RR_BOTTOM);
}
static bool on_top_has(const char *part){for(unsigned i=0;i<top_text_count;++i)if(strstr(top_texts[i],part))return true;return false;}
static bool on_top_change(void){for(unsigned i=0;i<top_text_count;++i){const char *t=top_texts[i];for(;t[0] && t[1] && t[2];++t)if(t[0]>='0' && t[0]<='9' && t[1]=='>' && t[2]>='0' && t[2]<='9')return true;}return false;}
static bool bottom_is(const char *text){for(unsigned i=0;i<fake.text_count;++i)if(!strcmp(fake.texts[i].text,text))return true;return false;}
static bool bottom_has(const char *part){for(unsigned i=0;i<fake.text_count;++i)if(strstr(fake.texts[i].text,part))return true;return false;}
static bool on_bottom(const char *prefix){for(unsigned i=0;i<fake.text_count;++i)if(!strncmp(fake.texts[i].text,prefix,strlen(prefix)))return true;return false;}
static unsigned count_bottom(const char *prefix){unsigned n=0;for(unsigned i=0;i<fake.text_count;++i)n+=!strncmp(fake.texts[i].text,prefix,strlen(prefix));return n;}
static void tick(void){game_screen->update(game_screen,17);if(top==game_screen)draw_both();down=0;}
static void answer(int n){top=game_screen;answer_fn(n,answer_arg);}
/* A summon message holds the snap; A goes on to the next one (at most FB_FIELD_NOTES of them). */
static void skip_notes(void){for(unsigned i=0;i<FB_FIELD_NOTES+1 && notice[0];++i){down=KEY_A;tick();}}
static gc_system profile,locked_profile;
int main(void)
{
    football_test_unlock_all(&profile);profile.starters[SPECIES_ID_BULBASAUR].value_reduction=4; /* its candy cost reductions count: 3 points down to a half, then a quarter */
    football_screen_args args={.profile=&profile,.entropy=5,.persistence=true,.on_exit=exited};top=&title;
    gc_system_init_defaults(&locked_profile);args.profile=&locked_profile;
    assert(football_screen_open(&args));game_screen=top;draw_both();
    assert(bottom_has("Unlock cheaper starters or reduce Classic costs to fit 55 points.") && !bottom_has("A: pick")); /* 22 cheapest cost more than the points: the note takes the keys' place */
    for(unsigned i=0;i<25;++i){press(BTN_ACTION);press(BTN_DOWN);}
    assert(career()->phase==FB_CAREER_DRAFT && career()->roster.count<22 && writes==0);
    press(BTN_MENU);answer(3);assert(top==&title);args.profile=&profile;
    assert(football_screen_open(&args));game_screen=top;assert(speed==1);
    /* The draft is a grid of icons with a cost under each (lorenzo 2026-12-21): nine columns, four rows in view, the cursor moving over them, L and R paging, B undoing. */
    game_screen->update(game_screen,17);draw_both();
    {
        const unsigned total=football_draft_total();assert(total>=500 && football_draft_shown()==total);
        assert(species_log_n==36 && type_labels>=1 && bottom_has("Filter") && !bottom_has("Filter (") && on_bottom("Sort: Number") && on_bottom("Pick: Quarterback"));
        assert(on_top("Choose who plays Quarterback. It costs 0.25 points."));
        assert(on_bottom("0.25") && top_exact("0.25") && bottom_has(" shown") && on_bottom("A: pick   B: undo   X: filter   Y: sort") && on_bottom("SELECT: ability   L / R: page   START: menu")); /* a reduced cost keeps its fraction */
        assert(rect_at(5,29,34,2) && rect_at(5,29+39,34,2) && rect_at(5,29,2,41) && rect_at(5+32,29,2,41)); /* the white frame round the highlighted cell */
        assert(rects_sized(3,164)>=1 && rects_sized(3,164)<=2 && rect_at(313,29,3,164) && rects_sized(7,7)>=1); /* a scroll bar, and dots on the cells that sets or use a condition */
        const unsigned first=species_log[0],second=species_log[1];
        assert(on_top(football_live_art_species(first)) && on_top("Best at ") && on_top("SPD") && on_top("THA") && on_top("CTH"));
        sounds_clear();press(BTN_RIGHT);draw_both();assert(on_top(football_live_art_species(second)) && sound_total==1);
        press(BTN_DOWN);draw_both();assert(on_top(football_live_art_species(species_log[10])) && species_log_n==36);
        press(BTN_LEFT);press(BTN_UP);draw_both();assert(on_top(football_live_art_species(first)));
        press(BTN_DOWN);press(BTN_LEFT);draw_both();assert(on_top(football_live_art_species(species_log[8]))); /* down a row, left one cell: the last of the first row */
        press(BTN_RIGHT);press(BTN_UP);draw_both();assert(on_top(football_live_art_species(first)));
        /* The ends of the list wrap: left from the first cell is the last cell, right from it is the first again; up from the first row is the same column of the last row, and down
         * from the last row the top again; down from a row above a short last row lands on its last cell. */
        press(BTN_LEFT);draw_both();const unsigned last=species_log[species_log_n-1];assert(on_top(football_live_art_species(last)));
        press(BTN_RIGHT);draw_both();assert(on_top(football_live_art_species(first)) && species_log[0]==first);
        press(BTN_UP);draw_both();assert(species_log[0]!=first && species_log_n<=36);
        {const unsigned row_first=((total-1)/9)*9,view_first=((total-1)/9>=3?(total-1)/9-3:0)*9;assert(on_top(football_live_art_species(species_log[row_first-view_first])));}
        press(BTN_DOWN);draw_both();assert(on_top(football_live_art_species(first)) && species_log[0]==first);
        if(total%9){ /* the last row is short */
            press(BTN_UP);press(BTN_LEFT);press(BTN_DOWN);draw_both();assert(on_top(football_live_art_species(last)));
            press(BTN_RIGHT);draw_both();assert(on_top(football_live_art_species(first)));
        }
        { /* going round keeps the column: up from column 2 of the first row is column 2 of the last row, down from there is column 2 of the first again; a column the short last row lacks
           * lands one row higher, and down from it is the last cell */
            const unsigned row_first=((total-1)/9)*9,view_first=((total-1)/9>=3?(total-1)/9-3:0)*9;
            if(total%9>2){
                press(BTN_RIGHT);press(BTN_RIGHT);press(BTN_UP);draw_both();assert(on_top(football_live_art_species(species_log[row_first-view_first+2])));
                press(BTN_DOWN);draw_both();assert(on_top(football_live_art_species(species_log[2])) && species_log[0]==first);
                press(BTN_LEFT);press(BTN_LEFT);draw_both();assert(on_top(football_live_art_species(first)));
            }
            if(total%9 && total%9<=6){
                for(unsigned i=0;i<6;++i){press(BTN_RIGHT);}
                press(BTN_UP);draw_both();assert(on_top(football_live_art_species(species_log[(row_first-9+6)-(row_first/9-4)*9])));
                press(BTN_DOWN);draw_both();assert(on_top(football_live_art_species(last)));
                press(BTN_RIGHT);draw_both();assert(on_top(football_live_art_species(first)));
            }
        }
        /* L and R page by the four rows in view and stop at the ends; the grid scrolls with the cursor. */
        press(BTN_CYCLE_SHINY);draw_both();assert(species_log_n==36 && species_log[0]!=first);
        const unsigned paged=species_log[0];press(BTN_CYCLE_FORM);draw_both();assert(species_log[0]==first && paged!=first);
        sounds_clear();press(BTN_CYCLE_FORM);assert(last_sound_is(SND("se/football/ui_error","ui/error")) && sound_total==1); /* already at the first */
        for(unsigned i=0;i<total/36+2;++i){press(BTN_CYCLE_SHINY);}
        draw_both();assert(species_log_n>0 && species_log_n<=36 && on_top(football_live_art_species(last))); /* the last page ends on the last cell, not short of it */
        sounds_clear();press(BTN_CYCLE_SHINY);assert(last_sound_is(SND("se/football/ui_error","ui/error")) && sound_total==1); /* at the last */
        for(unsigned i=0;i<total/36+2;++i){press(BTN_CYCLE_FORM);}
        draw_both();assert(species_log[0]==first);
        /* Every icon sits in its cell and the cost label under it; the grid draws what it shows and no more. */
        assert(icons_inside_grid());
    }
    /* What typing does to a species (lorenzo 2026-12-21: "the typing-boosted stats aren't shown"): the position fit the types give, and the conditions that change its attributes. */
    {
        const unsigned total=football_draft_total();unsigned fit_up=0,fit_down=0,fit_none=0;
        for(unsigned i=0;i<total && i<80;++i){
            const unsigned labels_before=type_labels;draw_both();
            /* the highlighted species is the top screen's name; find it, build what the draft builds, and compare the fit */
            unsigned id=0;for(unsigned k=0;k<species_log_n && !id;++k)if(on_top(football_live_art_species(species_log[k])))id=species_log[k];
            assert(id);
            FootballPlayer p;bool built=false;
            for(unsigned j=0;j<PR_FORM_COUNT && !built;++j)if(pr_forms[j].species==id && pr_forms[j].form_index==0)built=football_stats_generate(&p,0,&pr_forms[j],&career()->roster.maxima);
            assert(built);
            const int pct=(int)lroundf((football_stats_type_scalar(&p,p.position)-1.0f)*100.0f);
            char want[64];snprintf(want,sizeof want,"Type %+d%% as %s",pct,football_position_label(p.position));
            if(pct){assert(on_top(want));if(pct>0)++fit_up;else ++fit_down;}else{assert(!on_top("Type "));++fit_none;}
            {   /* where it plays best, its types (one label each), its cost, and every attribute in its own row */
                static const char *const where[6]={"Quarterback","Wide receiver","Running back","Linemen","Linebacker","Tight end or safety"};
                char text[64];snprintf(text,sizeof text,"Best at %s",where[p.position]);assert(on_top(text));
                assert(type_labels-labels_before==(p.secondary_type>=0 && p.secondary_type!=p.primary_type?2u:1u));
                double value=gc_starter_value(&profile,id);snprintf(text,sizeof text,"%.2f",value);{size_t len=strlen(text);while(len>0 && text[len-1]=='0')text[--len]=0;if(len>0 && text[len-1]=='.')text[--len]=0;}
                assert(top_exact(text));
                const FootballAttributes *a=&p.attributes;const unsigned v[8]={a->spd,a->agi,a->str,a->tak,a->sta,a->thp,a->tha,a->cth};
                static const char *const names[8]={"SPD","AGI","STR","TAK","STA","THP","THA","CTH"};
                for(unsigned k=0;k<8;++k){
                    const float x0=176.0f+(float)(k/4)*108.0f,y=92.0f+(float)(k%4)*10.0f;
                    snprintf(text,sizeof text,"%u",v[k]);assert(top_at(names[k],x0,x0+1,y) && top_at(text,x0+20,x0+124,y));
                }
            }
            /* the conditions: the names of the biggest few, "On the field:" only when there are any, "+N more conditions" when more than four */
            FootballDraftEffect e[FB_DRAFT_EFFECT_MAX];uint8_t slots[3];uint16_t abilities[3];
            const unsigned n=football_draft_abilities(&profile,id,slots,abilities);
            const unsigned passive=football_roster_passive_on(&profile,id)?football_weather_form_passive(id,0):0;
            const unsigned count=football_weather_draft_effects(&p.attributes,p.primary_type,p.secondary_type,n?abilities[0]:0,passive,e);
            assert(on_top("On the field:")==(count>0) && on_top("Weather and terrain do not change")==(count==0));
            if(count>4){char more[32];snprintf(more,sizeof more,"+%u more conditions",count-3);assert(on_top(more));}else assert(!on_top("+"));
            unsigned named=0;for(unsigned k=0;k<count;++k)named+=on_top(football_weather_draft_effect_name(&e[k]));
            assert(named==(count>4?3:count));
            press(BTN_RIGHT);
        }
        assert(fit_up>0 && fit_down>0 && fit_none>0); /* all three sorts of fit were seen */
        press(BTN_CYCLE_FORM);press(BTN_CYCLE_FORM);draw_both();
        /* the groups an effect is told in: a Water type in the sun "All -5", a Rock/Ground type in the sand "Physical +4 to +9", a Fairy in the Misty Terrain "All +5" */
        #define FOCUS(species) do{bool found_=false;for(unsigned k_=0;k_<=football_draft_shown() && !found_;++k_){draw_both();if(on_top(football_live_art_species(species)))found_=true;else press(BTN_RIGHT);}assert(found_);}while(0)
        FOCUS(SPECIES_ID_SQUIRTLE);assert(on_top("All -5") && on_top("Harsh sunlight"));
        FOCUS(SPECIES_ID_GEODUDE);assert(on_top("Sandstorm") && on_top_has("Physical +") && on_top_has(" to +"));
        FOCUS(SPECIES_ID_CLEFFA);assert(on_top("All +5") && on_top("Misty Terrain"));
        FOCUS(SPECIES_ID_BULBASAUR);assert(species_log[0]==SPECIES_ID_BULBASAUR);
    }
    /* The filter (lorenzo 2026-12-21: "no way to quickly access a pokemon, sort them out, only select some"): X opens a menu of the columns, Y steps the sort, the Filter button and the
     * Sort button do the same by touch. */
    {
        const unsigned total=football_draft_total();enum{POSITION,TYPE,GENERATION,RARITY,WEATHER,PICKED,AFFORD,SORT,ORDER,RESET,DONE};
        press(BTN_CYCLE_TERA);assert(top==&overlay && pushed_count==11 && !strcmp(pushed[POSITION],"Position: all") && !strcmp(pushed[WEATHER],"Weather: Any") && !strcmp(pushed[SORT],"Sort by: Number"));
        assert(!strcmp(pushed[PICKED],"Already picked: Shown") && !strcmp(pushed[AFFORD],"Only what the points left pay for: Off") && !strcmp(pushed[ORDER],"Order: Ascending"));
        answer(DONE);assert(top==game_screen && football_draft_shown()==total);
        /* a position: only Quarterbacks; the last column left on cannot be switched off */
        press(BTN_CYCLE_TERA);answer(POSITION);assert(pushed_count==7 && !strcmp(pushed[0],"[x] Quarterback") && !strcmp(pushed[6],"Back"));
        for(unsigned p=1;p<6;++p)answer((int)p);
        assert(!strcmp(pushed[0],"[x] Quarterback") && !strcmp(pushed[1],"[ ] Wide receiver"));
        answer(0);assert(!strcmp(pushed[0],"[x] Quarterback")); /* the only one on stays on */
        answer(6);assert(pushed_count==11 && !strcmp(pushed[POSITION],"Position: 1 of 6"));answer(DONE);
        tick();assert(bottom_has("Filter (1)") && football_draft_shown()<total && football_draft_shown()>20);
        const unsigned quarterbacks=football_draft_shown();
        /* a type on top of it: fewer still, and every icon is one of them */
        press(BTN_CYCLE_TERA);answer(TYPE);assert(pushed_count==19 && !strcmp(pushed[0],"[x] Normal") && !strcmp(pushed[18],"Back"));
        for(unsigned t=1;t<18;++t)answer((int)t);
        answer(0);assert(!strcmp(pushed[0],"[x] Normal")); /* the only type on stays on */
        answer(18);assert(!strcmp(pushed[POSITION],"Position: 1 of 6") && !strcmp(pushed[TYPE],"Type: 1 of 18"));answer(DONE);
        tick();assert(bottom_has("Filter (2)") && football_draft_shown()<quarterbacks);
        /* a generation and a rarity column open and close like the others */
        press(BTN_CYCLE_TERA);answer(GENERATION);assert(pushed_count==10 && !strcmp(pushed[0],"[x] Gen 1"));answer(9);answer(RARITY);assert(pushed_count==5 && !strcmp(pushed[3],"[x] Mythical"));answer(4);answer(DONE);
        /* B on the list of columns closes the menu; B on a column goes back to the list of columns */
        press(BTN_CYCLE_TERA);answer(RARITY);top=game_screen;answer_fn(-2,answer_arg);assert(pushed_count==11);top=game_screen;answer_fn(-2,answer_arg);
        /* Reset puts everything back: the whole list again, the button without a count */
        press(BTN_CYCLE_TERA);answer(RESET);assert(football_draft_shown()==total);answer(DONE);tick();assert(!bottom_has("Filter ("));
        /* a second tap turns a row back on, the list of columns counts what is on (17 of 18, 8 of 9, 3 of 4, then all again), and the last row on of each column stays on */
        press(BTN_CYCLE_TERA);answer(TYPE);answer(5);assert(!strncmp(pushed[5],"[ ] ",4));answer(18);assert(!strcmp(pushed[TYPE],"Type: 17 of 18"));
        answer(TYPE);answer(5);assert(!strncmp(pushed[5],"[x] ",4));answer(18);assert(!strcmp(pushed[TYPE],"Type: all"));
        answer(GENERATION);answer(3);assert(!strcmp(pushed[3],"[ ] Gen 4"));answer(9);assert(!strcmp(pushed[GENERATION],"Generation: 8 of 9"));
        answer(GENERATION);answer(3);assert(!strcmp(pushed[3],"[x] Gen 4"));answer(9);assert(!strcmp(pushed[GENERATION],"Generation: all"));
        answer(GENERATION);for(unsigned g=1;g<9;++g)answer((int)g);answer(0);assert(!strcmp(pushed[0],"[x] Gen 1") && !strcmp(pushed[8],"[ ] Gen 9"));answer(9);assert(!strcmp(pushed[GENERATION],"Generation: 1 of 9"));
        answer(RARITY);answer(1);assert(!strcmp(pushed[1],"[ ] Sub-legendary"));answer(4);assert(!strcmp(pushed[RARITY],"Rarity: 3 of 4"));
        answer(RARITY);answer(1);assert(!strcmp(pushed[1],"[x] Sub-legendary"));answer(4);assert(!strcmp(pushed[RARITY],"Rarity: all"));
        answer(RARITY);answer(1);answer(2);answer(3);answer(0);assert(!strcmp(pushed[0],"[x] Ordinary"));answer(4);assert(!strcmp(pushed[RARITY],"Rarity: 1 of 4"));
        answer(PICKED);assert(!strcmp(pushed[PICKED],"Already picked: Hidden"));answer(PICKED);assert(!strcmp(pushed[PICKED],"Already picked: Shown"));
        answer(ORDER);assert(!strcmp(pushed[ORDER],"Order: Descending"));answer(ORDER);assert(!strcmp(pushed[ORDER],"Order: Ascending"));
        answer(SORT);assert(!strcmp(pushed[SORT],"Sort by: Cost"));answer(SORT);assert(!strcmp(pushed[SORT],"Sort by: Name"));
        for(unsigned i=0;i<8;++i){answer(SORT);}assert(!strcmp(pushed[SORT],"Sort by: Catching"));answer(SORT);assert(!strcmp(pushed[SORT],"Sort by: Number"));
        answer(RESET);assert(football_draft_shown()==total);answer(DONE);tick();assert(!bottom_has("Filter ("));
        /* the weather column: sets or clears, uses, either; Torkoal sets the sun, Rattata does nothing */
        press(BTN_CYCLE_TERA);answer(WEATHER);assert(!strcmp(pushed[WEATHER],"Weather: Sets or clears a condition"));answer(DONE);
        const unsigned setters=football_draft_shown();assert(setters>5 && setters<total/2);
        draw_both();{char shown[32];snprintf(shown,sizeof shown,"%u shown",setters);assert(bottom_has(shown));}
        assert(setters<=36 && species_log_n==setters && rects_sized(3,164)==0 && rects_sized(7,7)==setters); /* a short list: no scroll bar, a dot on every cell (each one sets or clears a condition) */
        {const unsigned here=football_draft_species();game_screen->touch(game_screen,5+(setters%9)*34+10,29+(setters/9)*41+10);assert(football_draft_species()==here && career()->roster.count==0);} /* a tap past the last cell does nothing */
        for(unsigned i=0;i<setters;++i){draw_both();if(on_top(football_live_art_species(SPECIES_ID_TORKOAL)))break;press(BTN_RIGHT);}assert(on_top(football_live_art_species(SPECIES_ID_TORKOAL)));
        press(BTN_CYCLE_TERA);answer(WEATHER);assert(!strcmp(pushed[WEATHER],"Weather: Uses a condition"));answer(WEATHER);assert(!strcmp(pushed[WEATHER],"Weather: Sets, clears or uses one"));
        const unsigned either=0;(void)either;answer(WEATHER);assert(!strcmp(pushed[WEATHER],"Weather: Any"));answer(RESET);answer(DONE);
        /* the sort: Y steps through the columns, the Sort button taps the same; the grid is in the order the sort says */
        press(BTN_RIGHT);press(BTN_RIGHT);press(BTN_RIGHT);press(BTN_CYCLE_NATURE);draw_both();assert(on_bottom("Sort: Cost") && !bottom_has("Filter (")); /* a sort is not a filter */
        assert(football_draft_species()==species_log[0]); /* a new order starts at its first species */
        for(unsigned i=1;i<species_log_n;++i)assert(gc_starter_value(&profile,species_log[i-1])<=gc_starter_value(&profile,species_log[i]));
        assert(species_log[0]==SPECIES_ID_BULBASAUR && gc_starter_value(&profile,SPECIES_ID_BULBASAUR)==0.25); /* a cost reduced by candy puts it first: the cost is the game's, not the table's */
        {double sum=0;assert(football_draft_cheapest(0)==0);for(unsigned i=0;i<22;++i){sum+=gc_starter_value(&profile,species_log[i%36]);assert(fabs(football_draft_cheapest(i+1)-sum)<1e-3);}
         double five=0;for(unsigned i=0;i<5;++i)five+=gc_starter_value(&profile,species_log[i]);assert(fabs(football_draft_cheapest(5)-five)<1e-4 && football_draft_cheapest(5)>=football_draft_cheapest(4));
         assert(football_draft_cheapest(22)>=22*0.5 && football_draft_cheapest(1)>0 && football_draft_cheapest(100000)>=football_draft_cheapest(22));}
        press(BTN_CYCLE_TERA);answer(ORDER);assert(!strcmp(pushed[ORDER],"Order: Descending"));answer(DONE);draw_both();assert(on_bottom("Sort: Cost (desc)"));
        for(unsigned i=1;i<species_log_n;++i)assert(gc_starter_value(&profile,species_log[i-1])>=gc_starter_value(&profile,species_log[i]));
        assert(game_screen->touch);sounds_clear();game_screen->touch(game_screen,120,12);draw_both();assert(on_bottom("Sort: Name (desc)") && sound_total==1); /* a tap on the Sort button */
        for(unsigned i=1;i<species_log_n;++i)assert(strcmp(football_live_art_species(species_log[i-1]),football_live_art_species(species_log[i]))>=0);
        for(unsigned i=0;i<8;++i){press(BTN_CYCLE_NATURE);}
        draw_both();assert(on_bottom("Sort: Catching (desc)"));press(BTN_CYCLE_NATURE);draw_both();assert(on_bottom("Sort: Number (desc)")); /* the eleven come round to the first again */
        press(BTN_CYCLE_TERA);answer(RESET);answer(DONE);draw_both();assert(on_bottom("Sort: Number") && !bottom_has("Filter (") && species_log_n==36);
        /* a tap on the Filter button opens the menu */
        sounds_clear();game_screen->touch(game_screen,30,12);assert(top==&overlay && pushed_count==11);top=game_screen;answer_fn(-2,answer_arg);
        /* the points left: only what they pay for, but a picked one stays; with nothing left the list is empty and says so */
        FootballCareer *w=(FootballCareer *)career();
        w->roster.cost=50;press(BTN_CYCLE_TERA);answer(AFFORD);assert(!strcmp(pushed[AFFORD],"Only what the points left pay for: On"));answer(DONE);draw_both();
        assert(football_draft_shown()>20 && football_draft_shown()<total && bottom_has("Points left: 5 of 55"));
        for(unsigned i=0;i<species_log_n;++i)assert(gc_starter_value(&profile,species_log[i])<=5.0001);
        w->roster.cost=55;press(BTN_CYCLE_TERA);answer(AFFORD);assert(!strcmp(pushed[AFFORD],"Only what the points left pay for: Off"));answer(AFFORD);assert(!strcmp(pushed[AFFORD],"Only what the points left pay for: On"));answer(DONE);draw_both(); /* off and on again: the list is built again with the points as they are */
        assert(football_draft_shown()==0 && species_log_n==0 && on_bottom("No Pokemon fit the filter.") && on_top("Nothing to show.") && on_top_has("No Pokemon fit the filter."));
        sounds_clear();press(BTN_RIGHT);assert(last_sound_is(SND("se/football/ui_error","ui/error")) && sound_total==1);
        sounds_clear();press(BTN_ACTION);assert(career()->roster.count==0 && last_sound_is(SND("se/football/ui_error","ui/error")) && sound_total==1); /* nothing to pick */
        press(BTN_STATS);assert(career()->roster.count==0);
        game_screen->touch(game_screen,100,80);game_screen->touch(game_screen,300,12);draw_both(); /* taps on nothing */
        w->roster.cost=0;press(BTN_CYCLE_TERA);answer(RESET);answer(DONE);draw_both();assert(football_draft_shown()==total && species_log_n==36);
        /* hidden picks: the one drafted leaves the list; B takes it back and it returns */
        const unsigned who=species_log[0];
        press(BTN_ACTION);assert(career()->roster.count==1 && career()->roster.mon[0].b.species==who);draw_both();assert(bottom_has("Picked"));
        press(BTN_CYCLE_TERA);answer(PICKED);assert(!strcmp(pushed[PICKED],"Already picked: Hidden"));answer(DONE);draw_both();
        assert(football_draft_shown()==total-1);for(unsigned i=0;i<species_log_n;++i)assert(species_log[i]!=who);
        press(BTN_CANCEL);draw_both();assert(career()->roster.count==0 && football_draft_shown()==total && species_log[0]==who);
        /* a pick leaves the cursor at its place in the list (on the next species), and on the last cell it stays on the new last one */
        for(unsigned i=0;i<5;++i){press(BTN_RIGHT);}
        draw_both();{
            const unsigned cur=football_draft_species();unsigned next=0;
            for(unsigned k=0;k+1<species_log_n && !next;++k)if(species_log[k]==cur)next=species_log[k+1];
            assert(next);press(BTN_ACTION);draw_both();assert(career()->roster.count==1 && football_draft_species()==next && football_draft_shown()==total-1);
        }
        FOCUS(SPECIES_ID_RATTATA);assert(on_top("Choose who plays Running back. It costs 1 point.") && !on_top("Choose who plays Running back. It costs 1 points")); /* the slot being filled, and a point or points */
        for(unsigned i=0;i<total/36+2;++i){press(BTN_CYCLE_SHINY);}
        press(BTN_ACTION);draw_both();assert(career()->roster.count==2 && football_draft_species()==species_log[species_log_n-1] && football_draft_shown()==total-2);
        press(BTN_CANCEL);press(BTN_CANCEL);draw_both();assert(career()->roster.count==0 && football_draft_shown()==total);
        press(BTN_CYCLE_TERA);answer(RESET);answer(DONE);
        /* the list shrinking under the view (the points spent, with "what the points left pay for" on): the cursor stays on its species while it is still in, and the grid never shows
         * an empty row or hides rows above a list of four rows or fewer */
        press(BTN_CYCLE_TERA);answer(AFFORD);answer(DONE);draw_both();
        for(int pass=0;pass<2;++pass){ /* from the last cell, then from a cell a few pages in (entries before it leave, so its place in the list moves) */
        w->roster.cost=0;football_draft_changed();
        for(unsigned i=0;i<total/36+2;++i){press(BTN_CYCLE_FORM);}
        if(pass==0){for(unsigned i=0;i<total/36+2;++i){press(BTN_CYCLE_SHINY);}}else{for(unsigned i=0;i<3;++i){press(BTN_CYCLE_SHINY);}}
        for(w->roster.cost=0;w->roster.cost<54.9;w->roster.cost+=0.25){
            draw_both();const unsigned here=football_draft_species();
            w->roster.cost+=0.25;football_draft_changed();draw_both();
            const unsigned shown=football_draft_shown(),rows=(shown+8)/9;
            if(!shown)break;
            if(gc_starter_value(&profile,here)<=55-w->roster.cost+1e-4)assert(football_draft_species()==here);
            assert((species_log_n+8)/9==(rows<4?rows:4) && (rows>4 || species_log_n==shown));
            w->roster.cost-=0.25;
        }
        }
        w->roster.cost=0;press(BTN_CYCLE_TERA);answer(RESET);answer(DONE);draw_both();assert(football_draft_shown()==total && species_log_n==36);
        /* a tap: the first on a cell moves the cursor onto it, a tap on the highlighted cell picks it (a mis-tap does not draft) */
        draw_both();const unsigned tapped=species_log[12];
        sounds_clear();game_screen->touch(game_screen,5+3*34+10,29+41+10);draw_both();assert(on_top(football_live_art_species(tapped)) && career()->roster.count==0 && last_sound_is(SND("se/football/ui_move","ui/select")));
        sounds_clear();game_screen->touch(game_screen,5+3*34+10,29+41+10);assert(career()->roster.count==1 && career()->roster.mon[0].b.species==tapped && last_sound_is(SND("se/football/ui_lock","ui/select")));
        press(BTN_CANCEL);assert(career()->roster.count==0);
        /* the cell is the whole 34 px: its right edge and the next one's left edge; a tap off the grid does nothing; a scrolled grid is tapped as it is drawn */
        game_screen->touch(game_screen,5+4*34+1,29+41+20);draw_both();assert(on_top(football_live_art_species(species_log[13])));
        game_screen->touch(game_screen,5+3*34+32,29+41+10);draw_both();assert(on_top(football_live_art_species(species_log[12])) && career()->roster.count==0);
        {const unsigned here=football_draft_species();game_screen->touch(game_screen,316,29+10);game_screen->touch(game_screen,150,29+4*41+3);game_screen->touch(game_screen,2,29+60);assert(football_draft_species()==here && career()->roster.count==0);}
        press(BTN_CYCLE_SHINY);press(BTN_CYCLE_SHINY);draw_both();
        {const unsigned corner=species_log[0];game_screen->touch(game_screen,5+10,29+10);draw_both();assert(on_top(football_live_art_species(corner)) && career()->roster.count==0);}
    }
    /* Weather in the draft (lorenzo 2026-12-19): a dot on each cell that sets or uses a condition, now or after it evolves; the ability is picked with SELECT, ZR or a tap
     * on the ability button and the pick is what the player is drafted with. A small catalog so each species is a few presses away. */
    press(BTN_MENU);answer(3);assert(top==&title);
    {
        static gc_system few;few=profile;
        static const unsigned wanted[]={SPECIES_ID_WINGULL,SPECIES_ID_TORKOAL,SPECIES_ID_LARVITAR,SPECIES_ID_GOLDEEN,SPECIES_ID_RATTATA,SPECIES_ID_POLIWAG,SPECIES_ID_CLAMPERL,SPECIES_ID_REGIELEKI};
        unsigned others=0;
        for(int i=0;i<gc_starter_cost_count;++i){
            const unsigned id=gc_starter_costs[i].id;if(id>GC_MAX_SPECIES_ID)continue;
            bool want=false,base=false;for(unsigned k=0;k<sizeof wanted/sizeof *wanted;++k)want|=wanted[k]==id;
            for(unsigned j=0;j<PR_SPECIES_COUNT;++j)if(pr_species_table[j].id==id)base=pr_species_table[j].prevolution<=0;
            gc_starter probe;
            if(want || (base && others<24 && football_roster_starter(&profile,id,&probe))){others+=!want;continue;}
            few.dex[id].caught_attr=0;
        }
        few.starters[SPECIES_ID_RATTATA].ability_attr=1; /* one ability only */
        few.starters[SPECIES_ID_REGIELEKI].passive_attr=1; /* its passive (Electric Surge) is unlocked (enabled or not) */
        args.profile=&few;assert(football_screen_open(&args));game_screen=top;tick();
        assert(football_draft_total()<=32 && football_draft_total()>=8);
        #define GO_TO(species) do{bool found_=false;for(unsigned k_=0;k_<=football_draft_shown() && !found_;++k_){draw_both();if(on_top(football_live_art_species(species)))found_=true;else press(BTN_RIGHT);}assert(found_);}while(0)
        char want[96];uint8_t slots[3];uint16_t abilities[3];
        /* The dots: Wingull evolves into a Pelipper, whose Drizzle sits in the second slot, so the cell has the sets-it dot and the ability can be cycled. */
        GO_TO(SPECIES_ID_WINGULL);
        const unsigned wingull=football_draft_abilities(&few,SPECIES_ID_WINGULL,slots,abilities);assert(wingull==3);
        snprintf(want,sizeof want,"Ability: Ability %u (1/3)",abilities[0]);assert(on_top(want));
        snprintf(want,sizeof want,"Ability %u (1/3)",abilities[0]);assert(on_bottom(want)); /* the button in the band says it too */
        assert(on_bottom("A: pick   B: undo   X: filter   Y: sort") && on_bottom("SELECT: ability   L / R: page   START: menu"));
        sounds_clear();press(BTN_STATS);assert(last_sound_is(SND("se/football/ui_move","ui/select")) && sound_total==1);draw_both();
        snprintf(want,sizeof want,"Ability: Ability %u (2/3)",abilities[1]);assert(on_top(want));
        snprintf(want,sizeof want,"Ability %u (2/3)",abilities[1]);assert(on_bottom(want)); /* and the button follows the pick */
        assert(on_top("As ") && on_top_has("Sets Rain, once a game.") && on_top_has("Pelipper")); /* the tip: what it becomes */
        press(BTN_CYCLE_ABILITY);draw_both();snprintf(want,sizeof want,"Ability: Ability %u (3/3)",abilities[2]);assert(on_top(want));snprintf(want,sizeof want,"Ability %u (3/3)",abilities[2]);assert(on_bottom(want));
        press(BTN_STATS);draw_both();snprintf(want,sizeof want,"Ability: Ability %u (1/3)",abilities[0]);assert(on_top(want)); /* round again */
        assert(!on_top("As ") && on_top("Choose who plays")); /* nothing to say of the first ability */
        assert(game_screen->touch);sounds_clear();game_screen->touch(game_screen,250,12);draw_both(); /* a tap on the ability button */
        snprintf(want,sizeof want,"Ability: Ability %u (2/3)",abilities[1]);assert(on_top(want) && last_sound_is(SND("se/football/ui_move","ui/select")) && sound_total==1);
        {uint8_t other_slots[3];uint16_t other[3];GO_TO(SPECIES_ID_TORKOAL);assert(football_draft_abilities(&few,SPECIES_ID_TORKOAL,other_slots,other)==3);
         snprintf(want,sizeof want,"Ability: Ability %u (1/3)",other[0]);assert(on_top(want)); /* another species starts at its own first ability */}
        GO_TO(SPECIES_ID_WINGULL);snprintf(want,sizeof want,"Ability: Ability %u (2/3)",abilities[1]);assert(on_top(want)); /* and the pick stays while the cursor comes back */
        press(BTN_ACTION);assert(career()->roster.count==1 && career()->roster.mon[0].b.species==SPECIES_ID_WINGULL && career()->roster.mon[0].ability_index==1); /* drafted with it */
        /* Torkoal sets the sun itself; its second ability is Drought. */
        GO_TO(SPECIES_ID_TORKOAL);
        for(unsigned k=0;k<2 && !on_top_has("Sets Harsh sunlight, once a game.");++k){press(BTN_STATS);draw_both();}
        assert(on_top_has("Sets Harsh sunlight, once a game.") && !on_top("As "));
        press(BTN_ACTION);assert(career()->roster.count==2 && career()->roster.mon[1].b.species==SPECIES_ID_TORKOAL);
        assert(football_weather_slot_ability(SPECIES_ID_TORKOAL,0,career()->roster.mon[1].ability_index)==ABILITY_ID_DROUGHT);
        /* Larvitar brings Tyranitar's Sand Stream two evolutions on; Goldeen has Swift Swim, which only does something in rain (nothing to set). */
        GO_TO(SPECIES_ID_LARVITAR);assert(on_top("As ") && on_top_has("Tyranitar") && on_top_has("Sets Sandstorm, once a game."));
        GO_TO(SPECIES_ID_GOLDEEN);assert(on_top_has("Faster in Rain.") && !on_top_has("once a game")); /* an ability that only does something in rain: nothing to call */
        /* Clamperl has nothing for the weather, the Huntail it becomes has Swift Swim: said, with nothing to call. */
        GO_TO(SPECIES_ID_CLAMPERL);assert(on_top("As ") && on_top_has("Huntail") && on_top_has("Faster in Rain.") && !on_top_has("once a game"));
        /* Poliwag's hidden Swift Swim does something in rain, and the Politoed it becomes sets it. */
        GO_TO(SPECIES_ID_POLIWAG);for(unsigned k=0;k<2;++k){press(BTN_STATS);draw_both();}
        assert(!on_top_has("Faster in Rain, once a game") && on_top_has("Faster in Rain. As Politoed") && on_top_has("Sets Rain, once a game."));
        /* Regieleki's own ability (Transistor) does nothing to the field, its passive sets the Electric Terrain: the tip says so, and it is drafted with it. */
        GO_TO(SPECIES_ID_REGIELEKI);
        snprintf(want,sizeof want,"Passive Ability %u: Sets Electric Terrain, once a game.",ABILITY_ID_ELECTRIC_SURGE);assert(on_top_has(want));
        {const unsigned before=career()->roster.count;press(BTN_ACTION);assert(career()->roster.count==before+1 && career()->roster.mon[before].b.species==SPECIES_ID_REGIELEKI && career()->roster.mon[before].b.passive_flag);}
        /* One ability: no choice to make, SELECT only says no. */
        GO_TO(SPECIES_ID_RATTATA);
        snprintf(want,sizeof want,"Ability: Ability %u",football_weather_slot_ability(SPECIES_ID_RATTATA,0,0));assert(on_top(want) && !on_top_has("/1)"));
        sounds_clear();press(BTN_STATS);assert(last_sound_is(SND("se/football/ui_error","ui/error")) && sound_total==1);draw_both();assert(on_top(want));
        sounds_clear();game_screen->touch(game_screen,250,12);assert(last_sound_is(SND("se/football/ui_error","ui/error")) && sound_total==1); /* and so does a tap on the ability button */
        /* The weather filter finds the ones that do something to it: Torkoal and Wingull's line set it, Rattata does nothing. */
        press(BTN_CYCLE_TERA);answer(4);assert(!strcmp(pushed[4],"Weather: Sets or clears a condition"));answer(10);draw_both();
        {const unsigned n=football_draft_shown();bool wingull_in=false,rattata_in=false;
         for(unsigned i=0;i<n;++i){wingull_in|=species_log[i]==SPECIES_ID_WINGULL;rattata_in|=species_log[i]==SPECIES_ID_RATTATA;}
         assert(n>=4 && wingull_in && !rattata_in);}
        press(BTN_MENU);answer(3);assert(top==&title);
        #undef GO_TO
    }
    args.profile=&profile;assert(football_screen_open(&args));game_screen=top;assert(speed==1);game_screen->update(game_screen,17);draw_both();
    /* The draft is a pick for each position, in order: the header names the slot, each pick lands in it, B takes the last one back. */
    {
        press(BTN_CYCLE_NATURE);tick();assert(on_bottom("Sort: Cost")); /* the cheapest first, so that 22 picks in a row fit the 55 points */
        assert(on_bottom("Pick: Quarterback") && on_top("QB  0/22") && on_top("Best at ") && on_top("SPD") && on_bottom("A: pick"));
        for(unsigned i=0;i<22;++i){
            char want[64];snprintf(want,sizeof want,"Pick: %s",football_slot_titles[i]);tick();assert(on_bottom(want));
            snprintf(want,sizeof want,"%s  %u/22",football_slot_names[i],i);assert(on_top(want));
            pack_has_football=i>=11; /* the first picks are heard on a card built before the football sounds (the upstream ones), the rest on one built with them */
            sounds_clear();press(BTN_ACTION);assert(career()->roster.count==i+1 && career()->roster.lineup[i]==i);
            assert(last_sound_is(SND("se/football/ui_lock","ui/select")) && sound_total==1); /* a pick clicks (a draft pick locks in) */
            if(i==0){sounds_clear();press(BTN_ACTION);assert(career()->roster.count==1 && last_sound_is("ui/error") && sound_total==1);} /* the same species twice is refused */
            if(i==11){sounds_clear();press(BTN_ACTION);assert(career()->roster.count==12 && last_sound_is("se/football/ui_error") && sound_total==1);}
            for(unsigned j=0;j<i;++j)assert(career()->roster.mon[j].b.species!=career()->roster.mon[i].b.species);
            if(i==2){ /* take the Wide receiver 1 back, then pick it again */
                sounds_clear();press(BTN_CANCEL);assert(career()->roster.count==2 && last_sound_is("ui/select") && sound_total==1);tick();assert(on_bottom("Pick: Wide receiver 1"));press(BTN_ACTION);assert(career()->roster.count==3);
            }
            if(i==14){sounds_clear();press(BTN_CANCEL);assert(career()->roster.count==14 && last_sound_is("se/football/ui_back") && sound_total==1);press(BTN_ACTION);assert(career()->roster.count==15);}
            if(i<21){sounds_clear();press(BTN_RIGHT);assert(last_sound_is(SND("se/football/ui_move","ui/select")) && sound_total==1);} /* the cursor clicks */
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
    /* The opponent's Tyranitar (Sand Stream) summoned a sandstorm with that call: its message is over the field and on the header, and the snap waits for it. */
    assert(career()->live.field.notes==1 && career()->live.field.weather==FB_WEATHER_SAND && !strncmp(notice,"Opposing ",9) && strstr(notice,"whipped up a sandstorm"));
    assert(count_bottom("A: go on")==2); /* the help line and the button (the header may be an achievement's just then) */
    {const unsigned held_steps=career()->live.steps;for(unsigned i=0;i<30;++i)tick();assert(career()->live.steps==held_steps && notice[0] && career()->live.phase==FB_LIVE_SET);}
    skip_notes();assert(!notice[0] && !on_bottom("A: go on"));
    for(unsigned i=0;i<30;++i){tick();}
    assert(career()->live.phase==FB_LIVE_SET && career()->live.steps>0);
    /* The stadium's beds: three looping voices began with the match (murmur, roar and claps, his sound keys), silent at first and fading in as the screen ticks;
     * the calm crowd is a murmur, the roar and the clapping wait for excitement. */
    assert(loop_starts==3 && loops_on()==3 && !strcmp(loops[0].key,"se/football/crowd_murmur") && !strcmp(loops[1].key,"se/football/crowd_roar") && !strcmp(loops[2].key,"se/football/crowd_claps"));
    assert(loops[0].volume>0 && loops[0].volume<0.3f && loops[1].volume==0 && loops[2].volume==0);
    /* Before the snap the play can be taken back: B (or the left button) returns to the playcall, the screen says so, and the same A does not snap it. */
    assert(on_bottom("B: change play") && on_bottom("A: snap the ball") && !on_bottom("B: juke"));
    const unsigned snaps_before=career()->live.snaps;const uint32_t rng_before=career()->live.undo_rng;
    down=KEY_B;tick();assert(career()->live.phase==FB_LIVE_CALL && career()->live.snaps==snaps_before && career()->live.rng==rng_before);
    down=KEY_A;press(BTN_ACTION);tick();assert(career()->live.phase==FB_LIVE_SET);
    game_screen->touch(game_screen,40,FM_FOOT_Y+10);tick();assert(career()->live.phase==FB_LIVE_CALL && !career()->live.field.weather && !notice[0]); /* the left button does the same, even with a message up: the summon goes back with the call */
    down=KEY_A;press(BTN_ACTION);tick();assert(career()->live.phase==FB_LIVE_SET && notice[0]);
    skip_notes();for(unsigned i=0;i<30;++i){tick();}
    sounds_clear();
    game_screen->touch(game_screen,260,FM_FOOT_Y+10);tick();assert(career()->live.phase==FB_LIVE_PLAY); /* the right button snaps */
    assert(heard("se/football/snap")==1 && sound_total==1); /* the snap is heard once, and nothing else yet */
    assert(on_bottom("B: juke") && !on_bottom("B: change play"));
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
    press(BTN_MENU);answer(3);assert(top==&title && speed==2);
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
        press(BTN_MENU);answer(3);assert(top==&title);
        pack_has_football=true;loop_allow=2;assert(football_screen_open(&args));game_screen=top;tick();tick();
        assert(loops_on()==0 && loop_starts==started+2 && loop_stops==stopped+2);
        for(unsigned i=0;i<20;++i)tick();
        assert(loop_starts==started+2); /* no retry on every frame */
        press(BTN_MENU);answer(3);assert(top==&title && loops_on()==0);
        loop_allow=3;
        assert(football_screen_open(&args));game_screen=top;tick();assert(loops_on()==3);
        /* the crowd reads the match: a close fourth quarter, third down, the ball with the home side is a bigger moment than the start of a match, and the roar (silent in a calm crowd) stirs */
        assert(loops[1].volume==0);
        {FootballLive *lv=&((FootballCareer *)career())->live;lv->rules.quarter=4;lv->rules.score[0]=lv->rules.score[1]=7;lv->rules.down=3;lv->rules.offense=FB_HOME;
         for(unsigned i=0;i<120;++i)game_screen->update(game_screen,17);
         assert(loops[1].volume>0);}
        /* the end of the match: the beds fade out over a few seconds and are stopped, never before the match is over */
        for(unsigned i=0;i<240;++i)game_screen->update(game_screen,17);
        assert(loops_on()==3);const float last=loops[0].volume;assert(last>0.05f);
        ((FootballCareer *)career())->phase=FB_CAREER_RESULT;
        unsigned frames=0;while(loops_on()){game_screen->update(game_screen,17);assert(++frames<60*20);if(frames==30)assert(loops[0].volume<last*0.8f);}
        assert(frames>60*2 && loop_stops==loop_starts);
        press(BTN_MENU);answer(3);assert(top==&title);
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
    skip_notes();for(unsigned i=0;i<30;++i){tick();}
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
        #define TAG(card) ({const char *found_=NULL;for(unsigned t_=0;t_<fake.text_count;++t_)if(fake.texts[t_].box.x==10+((card)%2)*155+6+3 && fake.texts[t_].box.y>=40+((card)/2)*87+56+2 && fake.texts[t_].box.y<=40+((card)/2)*87+56+4)found_=fake.texts[t_].text;found_;})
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
    /* The Field page (weather and terrain). The last page of the playcall, there only when a Pokemon of the human's has a summoning ability left or something is
     * in force; A arms a summoner for the coming play (A again takes it back, another replaces it), the call makes it happen, and its message holds the snap. */
    {
        FootballCareer *w=(FootballCareer *)career();FootballLive *m=&w->live;
        #define GO_TO_FIELD() do{for(unsigned n_=0;n_<12;++n_){tick();if(on_bottom("Field conditions"))break;press(BTN_RIGHT);}assert(on_bottom("Field conditions"));}while(0)
        #define PAGES_OF(prefix) ({unsigned got_=0;for(unsigned t_=0;t_<fake.text_count;++t_){const char *x_=fake.texts[t_].text;if(!strncmp(x_,prefix,strlen(prefix))){const char *slash_=strchr(x_,'/');if(slash_)got_=(unsigned)atoi(slash_+1);}}got_;})
        #define NO_FIELD_PAGE() do{for(unsigned n_=0;n_<12;++n_){tick();assert(!on_bottom("Field conditions"));press(BTN_RIGHT);}}while(0)
        const unsigned plays=(FB_PLAY_COUNT+3)/4,defends=(FB_DEF_COUNT+3)/4;
        m->phase=FB_LIVE_CALL;m->special=FB_SPECIAL_NONE;m->conversion=0;m->rules.offense=FB_HOME;m->field=(FootballField){0};m->film_stacks=0;
        for(unsigned i=0;i<22;++i){m->ability[FB_HOME][i]=0;m->ability[FB_AWAY][i]=0;}
        /* nothing to use and nothing in force: no Field page (a punt page and the plays only) */
        for(unsigned n=0;n<plays+2;++n){tick();if(on_bottom("Playbook 1/"))break;press(BTN_RIGHT);}
        tick();assert(PAGES_OF("Playbook ")==plays+1);NO_FIELD_PAGE();
        /* Pelipper-like (Drizzle, member 3) and a Surge (Electric Surge, member 5): the page is there, after special teams, with a row for each */
        m->ability[FB_HOME][3]=ABILITY_ID_DRIZZLE;m->ability[FB_HOME][5]=ABILITY_ID_ELECTRIC_SURGE;m->ability[FB_HOME][9]=ABILITY_ID_CLOUD_NINE;
        for(unsigned n=0;n<plays+3;++n){tick();if(on_bottom("Playbook 1/"))break;press(BTN_RIGHT);}
        tick();assert(PAGES_OF("Playbook ")==plays+2);
        GO_TO_FIELD();
        char want[96];
        snprintf(want,sizeof want,"%s (Ability %d): Rain",football_live_art_species(w->roster.mon[3].b.species),ABILITY_ID_DRIZZLE);assert(bottom_is(want));
        snprintf(want,sizeof want,"%s (Ability %d): Electric Terrain",football_live_art_species(w->roster.mon[5].b.species),ABILITY_ID_ELECTRIC_SURGE);assert(bottom_is(want));
        assert(on_bottom("A: use it with your next play") && bottom_is("Clear") && !bottom_is("Armed") && !on_bottom("Cloud") && m->field.pending[FB_HOME]==0); /* Cloud Nine has nothing to clear yet */
        snprintf(want,sizeof want,"%s (Ability %d): Clear the weather",football_live_art_species(w->roster.mon[9].b.species),ABILITY_ID_CLOUD_NINE);assert(!bottom_is(want));
        /* A arms the first row, and A again takes it back */
        sounds_clear();press(BTN_ACTION);tick();assert(m->field.pending[FB_HOME]==4 && bottom_is("Armed") && on_bottom("Armed for your next play") && last_sound_is(SND("se/football/ui_choose","ui/select")));
        press(BTN_ACTION);tick();assert(m->field.pending[FB_HOME]==0 && !bottom_is("Armed") && on_bottom("A: use it with your next play"));
        /* another row replaces the armed one; its footer says so before it is chosen */
        press(BTN_ACTION);press(BTN_DOWN);tick();assert(m->field.pending[FB_HOME]==4 && on_bottom("A: use this one instead"));
        press(BTN_ACTION);tick();assert(m->field.pending[FB_HOME]==6 && on_bottom("Armed for your next play"));
        /* a tap on a row works the same way (the first row is 7 px under the list's top, 18 px a row) */
        game_screen->touch(game_screen,100,FM_LIST_Y+FM_LIST_PAD+4);tick();assert(m->field.pending[FB_HOME]==4);
        game_screen->touch(game_screen,100,FM_LIST_Y+FM_LIST_PAD+4+FM_ROW_PITCH);tick();assert(m->field.pending[FB_HOME]==6);
        game_screen->touch(game_screen,100,FM_LIST_Y+FM_LIST_PAD+4+FM_ROW_PITCH);tick();assert(m->field.pending[FB_HOME]==0);
        game_screen->touch(game_screen,100,FM_LIST_Y+FM_LIST_PAD+4+5*FM_ROW_PITCH);tick();assert(m->field.pending[FB_HOME]==0); /* below the last row: nothing */
        /* a tap on the bar below goes round the pages, and Left comes back to this one */
        game_screen->touch(game_screen,160,FM_FOOT_Y+10);tick();assert(on_bottom("Playbook 1/") && !on_bottom("Field conditions"));press(BTN_LEFT);tick();assert(on_bottom("Field conditions"));
        /* arm Drizzle and call a play: the weather is rain from the call, and the message holds the snap */
        press(BTN_ACTION);assert(m->field.pending[FB_HOME]==4);
        for(unsigned n=0;n<12;++n){tick();if(on_bottom("Playbook 1/"))break;press(BTN_RIGHT);}
        sounds_clear();down=KEY_A;press(BTN_ACTION);tick();
        assert(m->phase==FB_LIVE_SET && m->field.weather==FB_WEATHER_RAIN && m->field.half && m->field.weather_side==FB_HOME && (m->field.used[FB_HOME]&(1u<<3)) && !m->field.pending[FB_HOME]);
        snprintf(want,sizeof want,"%s summoned the rain",football_live_art_species(w->roster.mon[3].b.species));assert(m->field.notes==1 && !strcmp(notice,want));
        {const unsigned held_steps=m->steps;for(unsigned i=0;i<30;++i)tick();assert(m->steps==held_steps && !strcmp(notice,want));}
        down=KEY_A;tick();assert(!notice[0] && m->phase==FB_LIVE_SET); /* A goes on: one message, then the snap is the player's */
        /* B takes the call back, summon and all: the field is as it was, the Pokemon is armed again and may use its ability */
        down=KEY_B;tick();assert(m->phase==FB_LIVE_CALL && !m->field.weather && !(m->field.used[FB_HOME]&(1u<<3)) && m->field.pending[FB_HOME]==4);
        down=KEY_A;press(BTN_ACTION);tick();assert(m->phase==FB_LIVE_SET && m->field.weather==FB_WEATHER_RAIN && notice[0]);
        game_screen->touch(game_screen,40,FM_FOOT_Y+10);tick();assert(m->phase==FB_LIVE_CALL && !m->field.weather && !notice[0] && m->field.pending[FB_HOME]==4); /* the left button too, while the message is up */
        press(BTN_ACTION);skip_notes();
        assert(m->phase==FB_LIVE_SET && m->field.weather==FB_WEATHER_RAIN && !notice[0]);
        /* the message goes by itself after a while (1.6 s), and the snap is the player's again */
        m->phase=FB_LIVE_CALL;m->special=FB_SPECIAL_NONE;m->field=(FootballField){0};m->ability[FB_HOME][9]=ABILITY_ID_CLOUD_NINE;m->field.weather=FB_WEATHER_RAIN;m->field.half=1;m->field.weather_side=FB_AWAY;
        for(unsigned n=0;n<12;++n){tick();if(on_bottom("Playbook 1/"))break;press(BTN_RIGHT);}
        press(BTN_ACTION);down=0;tick();assert(m->phase==FB_LIVE_SET);skip_notes();
        m->phase=FB_LIVE_CALL;m->field=(FootballField){0};m->ability[FB_HOME][3]=ABILITY_ID_DRIZZLE;m->field.pending[FB_HOME]=4;
        press(BTN_ACTION);tick();assert(m->phase==FB_LIVE_SET && notice[0]);
        {unsigned t=0;for(;t<200 && notice[0];++t)tick();assert(t>85 && t<110 && !notice[0] && m->phase==FB_LIVE_SET);}
        /* Cloud Nine only shows once there is a weather, and its message says what it did; the page then keeps what is in force */
        m->phase=FB_LIVE_CALL;m->field=(FootballField){0};m->field.weather=FB_WEATHER_RAIN;m->field.half=1;m->field.weather_side=FB_AWAY;m->field.used[FB_HOME]=1u<<3;
        GO_TO_FIELD();
        snprintf(want,sizeof want,"%s (Ability %d): Clear the weather",football_live_art_species(w->roster.mon[9].b.species),ABILITY_ID_CLOUD_NINE);assert(bottom_is(want) && bottom_is("Rain"));
        press(BTN_DOWN);press(BTN_ACTION);tick();assert(m->field.pending[FB_HOME]==10);
        for(unsigned n=0;n<12;++n){tick();if(on_bottom("Playbook 1/"))break;press(BTN_RIGHT);}
        down=KEY_A;press(BTN_ACTION);tick();
        snprintf(want,sizeof want,"%s cleared the weather",football_live_art_species(w->roster.mon[9].b.species));assert(m->field.weather==FB_WEATHER_CLEAR && !strcmp(notice,want));skip_notes();
        /* a terrain, and then nothing left to use: the page is the status alone (A is refused), and a locked weather says nothing can change it */
        m->phase=FB_LIVE_CALL;m->field.pending[FB_HOME]=6;
        for(unsigned n=0;n<12;++n){tick();if(on_bottom("Playbook 1/"))break;press(BTN_RIGHT);}
        press(BTN_ACTION);tick();
        snprintf(want,sizeof want,"%s charged the field with electricity",football_live_art_species(w->roster.mon[5].b.species));assert(m->field.terrain==FB_TERRAIN_ELECTRIC && !strcmp(notice,want));skip_notes();
        m->phase=FB_LIVE_CALL;GO_TO_FIELD();
        assert(bottom_is("Electric Terrain") && bottom_is("Electric Terrain, until halftime") && bottom_is("None of your Pokemon can change the field now.") && !on_bottom("Armed") && bottom_is("Green base: the conditions help that player") && bottom_is("Red base: they hurt him"));
        sounds_clear();press(BTN_ACTION);assert(last_sound_is("se/football/ui_error") && !m->field.pending[FB_HOME]);
        game_screen->touch(game_screen,100,FM_LIST_Y+FM_LIST_PAD+4);tick();assert(!m->field.pending[FB_HOME] && on_bottom("Field conditions")); /* a tap on the status does nothing */
        m->field.locked=1;m->field.weather=FB_WEATHER_SUN;m->field.half=2;tick();assert(bottom_is("Harsh sunlight + Electric Terrain") && bottom_is("Harsh sunlight, until the end of the game") && bottom_is("Nothing can change this weather."));
        m->field.locked=0;
        /* a passive summoner (member 7: its own ability does nothing to the field, its passive sets the Electric Terrain): a row that says so, armed like any other */
        {
            uint16_t keep_ability[22],keep_passive[22];memcpy(keep_ability,m->ability[FB_HOME],sizeof keep_ability);memcpy(keep_passive,m->passive[FB_HOME],sizeof keep_passive);
            const FootballField keep_field=m->field;
            m->phase=FB_LIVE_CALL;m->rules.offense=FB_HOME;m->special=FB_SPECIAL_NONE;m->conversion=0;m->field=(FootballField){0};
            for(unsigned i=0;i<22;++i){m->ability[FB_HOME][i]=0;m->passive[FB_HOME][i]=0;}
            m->passive[FB_HOME][7]=ABILITY_ID_ELECTRIC_SURGE;
            for(unsigned n=0;n<plays+3;++n){tick();if(on_bottom("Playbook 1/"))break;press(BTN_RIGHT);}
            tick();assert(PAGES_OF("Playbook ")==plays+2);GO_TO_FIELD();
            snprintf(want,sizeof want,"%s (Ability %d, passive): Electric Terrain",football_live_art_species(w->roster.mon[7].b.species),ABILITY_ID_ELECTRIC_SURGE);assert(bottom_is(want));
            press(BTN_ACTION);tick();assert(m->field.pending[FB_HOME]==8 && bottom_is("Armed"));
            m->field.pending[FB_HOME]=0;
            memcpy(m->ability[FB_HOME],keep_ability,sizeof keep_ability);memcpy(m->passive[FB_HOME],keep_passive,sizeof keep_passive);m->field=keep_field;
        }
        /* the try after a touchdown has no Field page, a two-point try does (the plays, no special teams, then the field) */
        m->field=(FootballField){0};m->ability[FB_HOME][3]=ABILITY_ID_DRIZZLE;m->conversion=1;NO_FIELD_PAGE();
        m->conversion=2;for(unsigned n=0;n<plays+2;++n){tick();if(on_bottom("Playbook 1/"))break;press(BTN_RIGHT);}tick();assert(PAGES_OF("Playbook ")==plays+1);GO_TO_FIELD();
        m->conversion=0;
        /* the human defends: the page follows the defensive schemes, and a call with a summoner armed sets it off before the CPU's snap */
        m->rules.offense=FB_AWAY;m->field=(FootballField){0};
        for(unsigned n=0;n<defends+2;++n){tick();if(on_bottom("Defense 1/"))break;press(BTN_RIGHT);}
        tick();assert(PAGES_OF("Defense ")==defends+1);GO_TO_FIELD();
        press(BTN_ACTION);assert(m->field.pending[FB_HOME]==4);
        for(unsigned n=0;n<12;++n){tick();if(on_bottom("Defense 1/"))break;press(BTN_RIGHT);}
        down=KEY_A;press(BTN_ACTION);tick();
        snprintf(want,sizeof want,"%s summoned the rain",football_live_art_species(w->roster.mon[3].b.species));assert(m->phase==FB_LIVE_SET && m->field.weather==FB_WEATHER_RAIN && !strcmp(notice,want));
        {const unsigned held_steps=m->steps;for(unsigned i=0;i<30;++i)tick();assert(m->steps==held_steps);} /* the CPU's snap waits too */
        down=KEY_A;tick();assert(!notice[0]);for(unsigned i=0;i<120;++i)tick();assert(m->phase!=FB_LIVE_SET && m->phase!=FB_LIVE_CALL); /* then it snaps */
        /* both teams summon: both messages, the overridden one first; a locked weather says what it is */
        m->phase=FB_LIVE_CALL;m->rules.offense=FB_HOME;m->field=(FootballField){0};m->special=FB_SPECIAL_NONE;
        m->ability[FB_HOME][3]=ABILITY_ID_DRIZZLE;m->ability[FB_AWAY][12]=ABILITY_ID_DESOLATE_LAND;m->units[FB_HOME][3].spd=99;m->units[FB_AWAY][12].spd=10;m->field.pending[FB_HOME]=4;
        for(unsigned n=0;n<12;++n){tick();if(on_bottom("Playbook 1/"))break;press(BTN_RIGHT);}
        press(BTN_ACTION);tick();
        assert(m->field.notes==2 && m->field.weather==FB_WEATHER_SUN && m->field.locked);
        snprintf(want,sizeof want,"%s summoned the rain",football_live_art_species(w->roster.mon[3].b.species));assert(!strcmp(notice,want));
        down=KEY_A;tick();
        snprintf(want,sizeof want,"Opposing %s made the sunlight extremely harsh",football_live_art_species(m->away_species[12]));assert(!strcmp(notice,want) && m->phase==FB_LIVE_SET);
        down=KEY_A;tick();assert(!notice[0]);
        /* a call nobody answers with a summoner has no message at all (the last play's notes are not told again) */
        m->phase=FB_LIVE_CALL;m->field=(FootballField){0};m->field.notes=2;m->ability[FB_HOME][3]=0;m->ability[FB_AWAY][12]=0;
        for(unsigned n=0;n<12;++n){tick();if(on_bottom("Playbook 1/"))break;press(BTN_RIGHT);}
        press(BTN_ACTION);tick();assert(m->phase==FB_LIVE_SET && !m->field.notes && !notice[0]);
        /* The base of each player before the snap: green when the conditions help him, red when they hurt him, for both teams; plain while a summon message is
         * up, once the ball is snapped and when nothing is in force. Rain: a Fire type of the human's is hurt, an opponent with Swift Swim is helped. */
        {
            m->phase=FB_LIVE_CALL;m->special=FB_SPECIAL_NONE;m->conversion=0;m->rules.offense=FB_HOME;m->field=(FootballField){0};
            for(unsigned i=0;i<22;++i){m->ability[FB_HOME][i]=0;m->ability[FB_AWAY][i]=0;m->type[FB_HOME][i][0]=m->type[FB_HOME][i][1]=m->type[FB_AWAY][i][0]=m->type[FB_AWAY][i][1]=-1;}
            const unsigned mine=m->actors[1].roster,theirs=m->actors[12].roster;
            m->type[FB_HOME][mine][0]=POKEMON_TYPE_FIRE;m->ability[FB_AWAY][theirs]=ABILITY_ID_SWIFT_SWIM;
            tick();for(unsigned i=0;i<22;++i)assert(!bases[i]); /* nothing in force */
            m->field.weather=FB_WEATHER_RAIN;m->field.half=1;m->field.weather_side=FB_AWAY;
            tick();for(unsigned i=0;i<22;++i)assert(bases[i]==(i==1?-1:i==12?1:0)); /* at the playcall: the formation shows who is helped and hurt */
            m->field=(FootballField){0};m->ability[FB_HOME][3]=ABILITY_ID_DRIZZLE;m->field.pending[FB_HOME]=4;
            for(unsigned n=0;n<12;++n){tick();if(on_bottom("Playbook 1/"))break;press(BTN_RIGHT);}
            down=KEY_A;press(BTN_ACTION);tick();
            assert(m->phase==FB_LIVE_SET && m->field.weather==FB_WEATHER_RAIN && notice[0]);
            for(unsigned i=0;i<22;++i)assert(!bases[i]); /* the message first: the field changes after it */
            assert(shown_weather==FB_WEATHER_CLEAR); /* and so does what the field shows: it is still dry until the message is told */
            skip_notes();tick();assert(!notice[0] && bases[1]==-1 && bases[12]==1 && shown_weather==FB_WEATHER_RAIN);
            for(unsigned i=0;i<22;++i)assert(bases[i]==(i==1?-1:i==12?1:0));
            for(unsigned i=0;i<30;++i){tick();}
            assert(m->phase==FB_LIVE_SET && bases[1]==-1);
            down=KEY_A;tick();assert(m->phase==FB_LIVE_PLAY);for(unsigned i=0;i<22;++i)assert(!bases[i]); /* gone with the snap */
        }
        /* What the field shows follows what is in force, but an override waits for its message: sun is up, a summoned rain takes over after the message. A terrain is
         * shown by itself. The lightning's flash starts when the match says a player was struck, once a play, and fades in half a second. */
        {
            m->phase=FB_LIVE_CALL;m->special=FB_SPECIAL_NONE;m->conversion=0;m->rules.offense=FB_HOME;m->field=(FootballField){0};m->zap_actor=22;
            m->field.weather=FB_WEATHER_SUN;m->field.half=1;m->field.weather_side=FB_AWAY;m->field.terrain=FB_TERRAIN_GRASSY;m->field.terrain_side=FB_AWAY;
            m->ability[FB_HOME][3]=ABILITY_ID_DRIZZLE;m->field.pending[FB_HOME]=4;
            tick();assert(shown_weather==FB_WEATHER_SUN && shown_terrain==FB_TERRAIN_GRASSY && shown_flash==0);
            for(unsigned n=0;n<12;++n){tick();if(on_bottom("Playbook 1/"))break;press(BTN_RIGHT);}
            down=KEY_A;press(BTN_ACTION);tick();
            assert(m->phase==FB_LIVE_SET && m->field.weather==FB_WEATHER_RAIN && notice[0] && shown_weather==FB_WEATHER_SUN && shown_terrain==FB_TERRAIN_GRASSY);
            skip_notes();tick();assert(shown_weather==FB_WEATHER_RAIN && shown_terrain==FB_TERRAIN_GRASSY);
            /* a call taken back brings the old field back with it */
            down=KEY_B;tick();assert(m->phase==FB_LIVE_CALL && shown_weather==FB_WEATHER_SUN);
            /* lightning */
            m->phase=FB_LIVE_CALL;m->zap_actor=22;tick();assert(shown_flash==0);
            m->zap_actor=5;tick();assert(shown_flash>.99f && shown_flash<=1.0f);
            tick();tick();tick();assert(shown_flash>.8f && shown_flash<.95f); /* fading */
            for(unsigned i=0;i<40;++i){tick();}
            assert(shown_flash==0); /* gone after half a second, and not struck again by the same strike */
            for(unsigned i=0;i<40;++i){tick();}
            assert(shown_flash==0);
            m->zap_actor=22;tick();m->zap_actor=9;tick();assert(shown_flash>.99f); /* the next play's strike flashes again */
            for(unsigned i=0;i<40;++i){tick();}
            m->zap_actor=22;
        }
        #undef GO_TO_FIELD
        #undef PAGES_OF
        #undef NO_FIELD_PAGE
        (void)defends;
    }
    /* The grade pages after a match: the result panel, then Offense and Defense (a table of the eleven on top, the card of the one on the cursor below, which starts on the MVP),
     * then the progression. The grades are football_rating.h's; here the lines are set by hand and the screen must show what the rating says about them. */
    {
        FootballCareer *w=(FootballCareer *)career();FootballLive *lv=&w->live;
        w->phase=FB_CAREER_SHOP;tick();
        for(unsigned s=0;s<22;++s)lv->lineup[FB_HOME][s]=(uint8_t)((s*7+3)%22); /* not the identity: a row's Pokemon is the lineup's, not the slot's */
        uint8_t saved_lineup[22];memcpy(saved_lineup,w->roster.lineup,sizeof saved_lineup);
        for(unsigned s=0;s<22;++s)w->roster.lineup[s]=(uint8_t)((s*5+1)%22); /* the roster's own order differs from the match's: a name goes by member, not by either */
        memset(lv->lines,0,sizeof lv->lines);lv->rules.score[0]=21;lv->rules.score[1]=14;
        const unsigned qb=lv->lineup[FB_HOME][0],rb=lv->lineup[FB_HOME][1],lb=lv->lineup[FB_HOME][15];
        lv->lines[FB_HOME][qb]=(FootballLine){.pass_att=18,.pass_cmp=12,.pass_yds=214,.pass_td=2,.pass_int=1};
        lv->lines[FB_HOME][rb]=(FootballLine){.carries=14,.rush_yds=71,.rush_td=1};
        lv->lines[FB_HOME][lb]=(FootballLine){.tackles=9,.sacks=2,.tackles_loss=2};
        FootballRatingRow orows[11],drows[11];unsigned obest=99,dbest=99;
        assert(football_rating_unit(lv,FB_HOME,FB_UNIT_OFFENSE,orows,&obest)==11 && football_rating_unit(lv,FB_HOME,FB_UNIT_DEFENSE,drows,&dbest)==11);
        assert(obest==1 && dbest==4); /* the running back with a touchdown, the linebacker with two sacks: not the quarterback (a C) nor a lineman who did nothing */
        {gc_mon *m=&w->roster.mon[orows[1].member];m->b.form=3;m->b.gender=1;m->b.shiny=true;m->variant=2;} /* his picture is his own species, form, gender, shine and variant */
        lv->phase=FB_LIVE_END;w->round=3;w->phase=FB_CAREER_RESULT;front_ready=true;tick(); /* the third round of the playoffs */
        assert(on_bottom("Match") && on_bottom("A or tap: player grades") && !on_top("Offense") && !on_bottom("Offense MVP"));
        sounds_clear();const unsigned fronts0=fronts,loads0=loads,icons0=icons_drawn;
        /* A: the Offense page. The table on top: a row for each of the eleven, with the slot, the name, the figures and the grade, the MVP marked once. */
        press(BTN_ACTION);tick();
        assert(top_exact("Offense") && top_exact("Home 21 - 14 Away") && last_sound_is(SND("se/football/ui_choose","ui/select")));
        for(unsigned i=0;i<11;++i){
            assert(top_exact(football_slot_names[i]) && top_exact(football_live_art_species(w->roster.mon[orows[i].member].b.species)));
            assert(top_count(football_grade_letter((FootballGrade)orows[i].grade))>=1);
        }
        table_rows(1);assert(top_right("MVP",336,47+16*1+4)); /* the stripes, the lines between rows, the row on the cursor */
        assert(top_exact("12/18 214y 2TD 1INT") && top_exact("14 CAR 71y 0 REC 0y 1TD") && top_exact("0 REC 0y") && top_exact("0-0 BLOCKS") && top_count("MVP")==1);
        assert(!top_exact(football_slot_names[11]) && !on_top("9 tkl")); /* the defense is the other page */
        /* The card: the MVP's name twice (title bar, card), his slot, MVP, a grade, what it means, his figures, and the buttons. */
        const char *mvp=football_live_art_species(w->roster.mon[orows[obest].member].b.species);
        assert(bottom_is("Offense MVP") && bottom_count(mvp)>=2 && bottom_is(football_slot_names[1]) && bottom_is("MVP") && on_bottom("Better than ") && on_bottom("14 CAR 71y 0 REC 0y 1TD"));
        assert(bottom_is(football_grade_letter((FootballGrade)orows[1].grade)) && bottom_is("< previous") && bottom_is("next >") && bottom_is("B: back") && bottom_is("A: defense") && !bottom_is("A: continue"));
        assert(platforms>0 && platform_x==70 && platform_y==146); /* one platform, at one height for every Pokemon */
        {const gc_mon *m=&w->roster.mon[orows[1].member];assert(last_front.species==m->b.species && last_front.form==3 && last_front.gender==1 && last_front.shiny && last_front.variant==2);}
        assert(drawn_x==70 && drawn_y==98 && fabsf(drawn_scale-92.0f/96.0f)<1e-4f); /* in the card's left half, scaled to fit it */
        {char line[64];snprintf(line,sizeof line,"Better than %d%% of RB matches",orows[1].standing/10);assert(bottom_is(line));}
        {unsigned boxes=0;for(unsigned i=0;i<fake.window_count;++i){const FakeRect *r=&fake.windows[i];boxes+=(r->x==4 && r->y==180 && r->w==152 && r->h==26) || (r->x==164 && r->y==180 && r->w==152 && r->h==26) || (r->x==4 && r->y==210 && r->w==152 && r->h==28) || (r->x==164 && r->y==210 && r->w==152 && r->h==28);}
         assert(boxes==4 && rect_at(162,208,156,2));} /* the four buttons, the main one framed in yellow */
        assert(fronts==fronts0+1 && icons_drawn>icons0); /* his picture loaded once, and drawn */
        tick();tick();assert(fronts==fronts0+1); /* and not again while he is shown */
        fake.has_images=true;fake_begin(RR_TOP);game_screen->draw(game_screen,RR_TOP);assert(fake.border_count==1 && !strcmp(fake.border_key,"images/arenas/forest_bg"));fake.has_images=false; /* the round's arena behind the table */
        /* Down and up move over the rows (and wrap), the card follows, a Pokemon already shown is not loaded again. */
        for(unsigned step=1;step<=11;++step){
            press(BTN_DOWN);tick();const unsigned row=(1+step)%11;
            assert(bottom_is(football_slot_names[row]) && (bottom_is("MVP")==(row==1)) && on_bottom(football_live_art_species(w->roster.mon[orows[row].member].b.species)));
        }
        assert(bottom_is(football_slot_names[1]) && bottom_is("MVP") && fronts==fronts0+12 && bottom_is(mvp));
        sounds_clear();press(BTN_UP);tick();assert(last_sound_is(SND("se/football/ui_move","ui/select")) && bottom_is(football_slot_names[0]) && !bottom_is("MVP") && on_bottom("12/18 214y 2TD 1INT"));table_rows(0);
        {const char *there=football_live_art_species(w->roster.mon[orows[0].member].b.species);assert(strcmp(there,mvp) && bottom_count(mvp)==1 && bottom_count(there)==1);} /* the title bar keeps the MVP's name, the card shows the cursor's */assert(top_count("MVP")==1 && top_right("MVP",336,47+16*1+4)); /* the MVP mark stays on the MVP's row while the cursor is elsewhere */
        press(BTN_UP);tick();assert(bottom_is(football_slot_names[10]));table_rows(10);assert(top_count("MVP")==1 && top_right("MVP",336,47+16*1+4));
        press(BTN_DOWN);press(BTN_DOWN);tick();assert(bottom_is(football_slot_names[1]));
        front_frame.src_w=120;tick();assert(fabsf(drawn_scale-92.0f/120)<1e-4f); /* a wider picture is scaled by its width, a taller one by its height, to fit the card */
        front_frame.src_w=96;front_frame.src_h=128;tick();assert(fabsf(drawn_scale-92.0f/128)<1e-4f);front_frame.src_h=96;tick();assert(fabsf(drawn_scale-92.0f/96)<1e-4f);
        /* Left and right (L and R) show the other unit with its own MVP under the cursor. */
        sounds_clear();press(BTN_RIGHT);tick();
        assert(last_sound_is(SND("se/football/ui_move","ui/select")) && top_exact("Defense") && !top_exact("Offense") && top_exact(football_slot_names[11]) && !top_exact(football_slot_names[0]));
        for(unsigned i=0;i<11;++i)assert(top_exact(football_live_art_species(w->roster.mon[drows[i].member].b.species)) && top_exact(football_grade_letter((FootballGrade)drows[i].grade)));
        table_rows(4);assert(top_right("MVP",336,47+16*4+4) && bottom_is(football_live_art_species(w->roster.mon[drows[4].member].b.species)));
        {char line[64];snprintf(line,sizeof line,"Better than %d%% of LB matches",drows[4].standing/10);assert(bottom_is(line));}
        assert(top_exact("9 TKL 2 SCK 2 TFL") && on_bottom("9 TKL 2 SCK 2 TFL") && bottom_is("Defense MVP") && bottom_is(football_slot_names[15]) && bottom_is("MVP") && bottom_is("A: continue") && !bottom_is("A: defense"));
        press(BTN_LEFT);tick();assert(top_exact("Offense") && bottom_is("Offense MVP") && bottom_is("MVP"));
        /* B goes back a page at a time: from Defense to Offense, from Offense to the result panel and the field's players (each of the 22 loaded again). */
        press(BTN_RIGHT);press(BTN_CANCEL);tick();assert(top_exact("Offense"));
        sounds_clear();press(BTN_ACTION);tick();assert(top_exact("Defense") && last_sound_is(SND("se/football/ui_choose","ui/select"))); /* A on the Offense page: the Defense page */
        press(BTN_CANCEL);tick();assert(top_exact("Offense"));press(BTN_SUBMIT);tick();assert(top_exact("Defense"));press(BTN_CANCEL);tick();assert(top_exact("Offense")); /* and so does the confirm key */
        press(BTN_DOWN);press(BTN_DOWN);tick();assert(bottom_is(football_slot_names[3]));
        sounds_clear();press(BTN_CANCEL);tick();
        assert(!on_top("Offense") && on_bottom("A or tap: player grades") && last_sound_is(SND("se/football/ui_back","ui/select")) && loads>=loads0+22);
        /* A touch: the buttons of the page, and nothing else (a tap on the card does not leave the page). */
        game_screen->touch(game_screen,100,100);tick();assert(top_exact("Offense") && bottom_is("Offense MVP") && bottom_is(football_slot_names[1]) && bottom_is("MVP")); /* a tap on the result panel goes on, like A, to the MVP */
        sounds_clear();game_screen->touch(game_screen,100,100);tick();assert(top_exact("Offense") && sound_total==0 && bottom_is(football_slot_names[1])); /* a tap on the card does nothing */
        game_screen->touch(game_screen,200,190);tick();assert(bottom_is(football_slot_names[2])); /* next */
        game_screen->touch(game_screen,20,190);game_screen->touch(game_screen,20,190);tick();assert(bottom_is(football_slot_names[0])); /* previous, twice */
        game_screen->touch(game_screen,200,224);tick();assert(top_exact("Defense") && bottom_is("A: continue")); /* the main button: the next page */
        game_screen->touch(game_screen,20,224);tick();assert(top_exact("Offense")); /* back */
        game_screen->touch(game_screen,20,224);tick();assert(!on_top("Offense") && on_bottom("A or tap: player grades")); /* back from the Offense page: the result panel, not the other unit */
        game_screen->touch(game_screen,100,100);tick();assert(top_exact("Offense"));
        game_screen->touch(game_screen,300,224);game_screen->touch(game_screen,200,224);tick();
        assert(w->phase!=FB_CAREER_RESULT); /* A on the Defense page goes on to the team's progression */
        assert(football_mvp_hit(4,180)==MVP_HIT_PREVIOUS && football_mvp_hit(155.9f,205.9f)==MVP_HIT_PREVIOUS && football_mvp_hit(156,190)==MVP_HIT_NONE && football_mvp_hit(164,180)==MVP_HIT_NEXT && football_mvp_hit(315.9f,205.9f)==MVP_HIT_NEXT && football_mvp_hit(316,190)==MVP_HIT_NONE);
        assert(football_mvp_hit(4,210)==MVP_HIT_BACK && football_mvp_hit(155.9f,237.9f)==MVP_HIT_BACK && football_mvp_hit(156,220)==MVP_HIT_NONE && football_mvp_hit(164,210)==MVP_HIT_MAIN && football_mvp_hit(315.9f,237.9f)==MVP_HIT_MAIN && football_mvp_hit(316,220)==MVP_HIT_NONE);
        assert(football_mvp_hit(100,179)==MVP_HIT_NONE && football_mvp_hit(100,206)==MVP_HIT_NONE && football_mvp_hit(100,209.9f)==MVP_HIT_NONE && football_mvp_hit(100,238)==MVP_HIT_NONE && football_mvp_hit(NAN,190)==MVP_HIT_NONE && football_mvp_hit(100,INFINITY)==MVP_HIT_NONE);
        memcpy(w->roster.lineup,saved_lineup,sizeof saved_lineup);front_ready=false;w->phase=FB_CAREER_SHOP;tick();
    }
    /* The pages' own rows: both units read from a match, the cursor on each MVP, moving and wrapping, and a name for each. */
    {
        static FootballMvp v;static FootballLive lv;
        memset(&lv,0,sizeof lv);
        for(unsigned s=0;s<22;++s)lv.lineup[FB_HOME][s]=(uint8_t)(21-s);
        lv.rules.score[0]=24;lv.rules.score[1]=17;
        lv.lines[FB_HOME][21].pass_att=3;lv.lines[FB_HOME][21].pass_cmp=3;lv.lines[FB_HOME][21].pass_yds=90;lv.lines[FB_HOME][0].sacks=5;
        football_mvp_fill(&v,&lv,7,NULL);
        assert(v.round==7 && v.score[0]==24 && v.score[1]==17 && v.unit==0 && v.cursor==v.best[0] && !v.name[0][0][0]);
        for(unsigned u=0;u<2;++u)for(unsigned i=0;i<11;++i){assert(v.rows[u][i].slot==u*11+i && v.rows[u][i].member==21-(u*11+i));}
        assert(!strcmp(v.figures[0][0],"3/3 90y") && !strcmp(v.figures[1][10],"0 TKL 5 SCK"));
        assert(v.best[1]==10 && football_mvp_row(&v)->slot==v.best[0]);
        football_mvp_unit(&v,1);assert(v.unit==1 && v.cursor==10 && football_mvp_row(&v)->slot==21);
        football_mvp_unit(&v,2);assert(v.unit==0 && v.cursor==v.best[0]);football_mvp_unit(&v,3);assert(v.unit==1);
        v.cursor=0;football_mvp_move(&v,-1);assert(v.cursor==10);football_mvp_move(&v,1);assert(v.cursor==0);football_mvp_move(&v,1);assert(v.cursor==1);football_mvp_move(&v,0);assert(v.cursor==1);
        football_mvp_fill(&v,NULL,3,NULL);assert(v.unit==0 && v.cursor==0 && v.round==0);
    }
    /* Halftime: the match waits at the half, the card says so and sums up the first half, "Change positions" is the lineup list and its keys (the career's phase staying the match's), and the second half
     * is played with the lineup chosen, its players loaded again. */
    {
        FootballCareer *w=(FootballCareer *)career();FootballLive *lv=&w->live;
        const FootballCareerPhase before_phase=w->phase;(void)before_phase;
        for(unsigned s=0;s<22;++s)w->roster.lineup[s]=(uint8_t)s;
        w->round=2;w->phase=FB_CAREER_SHOP;tick();
        for(unsigned i=0;i<1500;++i)game_screen->update(game_screen,17); /* the achievements told in the header by the matches above are long gone */
        tick();assert(!bottom_is("Achievement!"));
        assert(football_live_begin(lv,&w->roster,11,w->round));lv->autoplay=1;
        tick();assert(lv->halftime==FB_HALFTIME_OFF); /* outside a match nothing is armed */
        w->phase=FB_CAREER_MATCH;tick();
        assert(lv->halftime==FB_HALFTIME_ARMED && !on_top("Halftime")); /* a match that starts, or is picked up before the half, is armed by the screen */
        unsigned guard=0;
        while(!football_live_halftime_waiting(lv)){assert(++guard<300000);if(lv->phase==FB_LIVE_CALL)assert(football_live_defend(lv,FB_DEF_MAN));football_live_tick(lv,16,(FootballLiveInput){.receiver=-1});}
        assert(lv->rules.quarter==3 && lv->phase==FB_LIVE_DEAD && w->phase==FB_CAREER_MATCH);
        memset(lv->lines,0,sizeof lv->lines);lv->rules.score[0]=14;lv->rules.score[1]=7;lv->after_side=FB_HOME;
        {FootballLine *a=&lv->lines[FB_HOME][3],*b=&lv->lines[FB_HOME][9];
         a->pass_att=18;a->pass_cmp=12;a->pass_yds=214;a->pass_td=2;a->pass_int=1;a->carries=14;a->rush_yds=71;a->rush_td=1;
         b->catches=9;b->rec_yds=160;b->rec_td=1;b->tackles=9;b->sacks=2;b->ints=3;b->fg_att=2;b->fg_made=1;b->xp_att=1;b->xp_made=1;b->punts=3;b->fumbles=2;
         lv->lines[FB_HOME][4].carries=3;lv->lines[FB_HOME][4].rush_yds=-4;lv->lines[FB_AWAY][2].carries=50;lv->lines[FB_AWAY][2].rush_yds=500;} /* the human's team only, summed over members */
        const unsigned snaps=lv->snaps;const float dead=lv->dead_time;
        sounds_clear();tick();
        /* The card. Top: the banner with the score, the first half in six rows, who kicks off. */
        assert(top_exact("Halftime") && top_exact("Home 14 - 7 Away") && top_exact("First half") && top_exact("You kick off the second half"));
        assert(top_exact("Passing") && top_exact("Rushing") && top_exact("Receiving") && top_exact("Defense") && top_exact("Kicking") && top_exact("Giveaways"));
        assert(top_exact("12/18  214 yds  2 TD  1 INT") && top_exact("17 car  67 yds  1 TD") && top_exact("9 rec  160 yds  1 TD") && top_exact("9 tkl  2 sck  3 INT") && top_exact("FG 1/2  XP 1/1  Punts 3") && top_exact("1 INT  2 FUM"));
        assert(top_at("Passing",23.5f,24.5f,62+5) && top_at("Giveaways",23.5f,24.5f,62+5*24+5) && top_at("1 INT  2 FUM",127.5f,128.5f,62+5*24+5) && top_at("First half",23.5f,24.5f,44)); /* a label's column and its row, the values' column */
        fake.has_images=true;fake_begin(RR_TOP);game_screen->draw(game_screen,RR_TOP);assert(fake.border_count==1 && !strcmp(fake.border_key,"images/arenas/grass_bg"));fake.has_images=false; /* the second round's arena behind the card */
        fake_begin(RR_TOP);game_screen->draw(game_screen,RR_TOP);
        for(unsigned i=0;i<6;++i){const float y=62+24*i;assert(rect_at(16,y+23,368,1) && rect_at(16,y,368,24)==(i%2==0));} /* the stripes and the lines between rows */
        fake_begin(RR_BOTTOM);game_screen->draw(game_screen,RR_BOTTOM);
        /* Bottom: what it is, the two buttons (the second half's framed in yellow, the cursor), the hint. Nothing moves meanwhile, and the career stays in its match. */
        assert(bottom_is("Halftime") && bottom_is("Change positions") && bottom_is("Second half") && bottom_is("A: select") && on_bottom("CHOOSE WHICH POKEMON"));
        assert(rect_at(2,142,316,2) && !rect_at(2,86,316,2));
        tick();tick();assert(lv->snaps==snaps && lv->dead_time==dead && lv->phase==FB_LIVE_DEAD && w->phase==FB_CAREER_MATCH);
        press(BTN_UP);tick();assert(rect_at(2,86,316,2) && !rect_at(2,142,316,2) && last_sound_is(SND("se/football/ui_move","ui/select")));
        press(BTN_DOWN);tick();assert(rect_at(2,142,316,2) && !rect_at(2,86,316,2));
        press(BTN_CANCEL);press(BTN_LEFT);press(BTN_RIGHT);tick();assert(top_exact("Halftime") && lv->halftime==FB_HALFTIME_WAITING && rect_at(2,142,316,2)); /* the other keys do nothing here */
        press(BTN_MENU);assert(top==&overlay && pushed_count==4);answer(0);tick();assert(top==game_screen && top_exact("Halftime") && lv->halftime==FB_HALFTIME_WAITING); /* START still opens the pause menu, which resumes to the card */
        /* Change positions: the lineup list, the career's phase still the match's. */
        press(BTN_UP);sounds_clear();press(BTN_ACTION);tick();
        assert(w->phase==FB_CAREER_MATCH && lv->halftime==FB_HALFTIME_WAITING && !top_exact("Halftime") && last_sound_is(SND("se/football/ui_choose","ui/select")));
        assert(bottom_is("Second half") && on_bottom("A: pick up    B: back") && bottom_is("Auto-assign") && bottom_is(football_slot_names[0]) && bottom_is(football_live_art_species(w->roster.mon[0].b.species)));
        press(BTN_MENU);assert(top==&overlay);answer(0);tick();assert(bottom_is("Auto-assign") && w->phase==FB_CAREER_MATCH); /* and from the lineup */
        assert(bottom_count("Second half")==2 && top_exact(football_slot_names[0])); /* the header and the button; the member's panel on top */
        {const unsigned loads0=loads;tick();tick();assert(loads==loads0);} /* the lineup screen loads no field sprites */
        assert(fronts>0 && last_front.species==w->roster.mon[w->roster.lineup[0]].b.species); /* the picture of the Pokemon on the cursor, as the lineup screen shows */
        {const unsigned fronts0=fronts;press(BTN_DOWN);tick();assert(fronts==fronts0+1 && last_front.species==w->roster.mon[w->roster.lineup[1]].b.species);press(BTN_UP);tick();}
        /* Pick the quarterback up, put him down on slot 13 (a defender): the two swap in the roster, the match's own lineup waits until the second half starts. */
        press(BTN_ACTION);tick();assert(bottom_is("Moving") && on_bottom("Swap "));
        for(unsigned i=0;i<13;++i)press(BTN_DOWN);
        tick();assert(bottom_is("Swap") && bottom_is(football_slot_names[13]));
        press(BTN_ACTION);tick();
        assert(w->roster.lineup[0]==13 && w->roster.lineup[13]==0 && lv->lineup[FB_HOME][0]==0 && lv->lineup[FB_HOME][13]==13 && w->phase==FB_CAREER_MATCH);
        /* B on a picked-up Pokemon puts it back; B again returns to the card. */
        press(BTN_ACTION);press(BTN_CANCEL);tick();assert(!bottom_is("Moving") && w->roster.lineup[0]==13 && !top_exact("Halftime"));
        sounds_clear();press(BTN_CANCEL);tick();assert(top_exact("Halftime") && bottom_is("Change positions") && w->phase==FB_CAREER_MATCH && lv->halftime==FB_HALFTIME_WAITING && last_sound_is(SND("se/football/ui_back","ui/select")));
        assert(rect_at(2,86,316,2)); /* back on the button it left from: Change positions */
        /* The second half: the lineup given is the match's, set up at once, the players loaded again, the card gone. */
        {
            const unsigned loads0=loads;
            press(BTN_DOWN);sounds_clear();press(BTN_ACTION);tick();
            assert(lv->halftime==FB_HALFTIME_DONE && lv->phase!=FB_LIVE_DEAD && lv->rules.quarter==3 && w->phase==FB_CAREER_MATCH && last_sound_is(SND("se/football/ui_choose","ui/select")));
            assert(!memcmp(lv->lineup[FB_HOME],w->roster.lineup,22) && lv->lineup[FB_HOME][0]==13 && lv->lineup[FB_HOME][13]==0 && !top_exact("Halftime") && !top_exact("First half"));
            const unsigned off=lv->rules.offense;
            for(unsigned i=0;i<11;++i)assert(lv->actors[i].home && lv->actors[i].roster==lv->lineup[FB_HOME][off==FB_HOME?i:11+i]);
            assert(loads>=loads0+22); /* every one of the 22 is loaded again, for the place it plays now */
            tick();tick();assert(!top_exact("Halftime") && lv->halftime==FB_HALFTIME_DONE);
        }
        /* A touch does the same: the buttons, the lineup's rows and its two buttons ("Auto-assign", "Second half"). */
        for(unsigned s=0;s<22;++s)w->roster.lineup[s]=(uint8_t)s;
        assert(football_live_begin(lv,&w->roster,12,w->round));lv->autoplay=1;w->phase=FB_CAREER_SHOP;tick();w->phase=FB_CAREER_MATCH;tick();assert(lv->halftime==FB_HALFTIME_ARMED);
        guard=0;
        while(!football_live_halftime_waiting(lv)){assert(++guard<300000);if(lv->phase==FB_LIVE_CALL)assert(football_live_defend(lv,FB_DEF_MAN));football_live_tick(lv,16,(FootballLiveInput){.receiver=-1});}
        lv->after_side=FB_AWAY;tick();assert(top_exact("Halftime") && top_exact("The opponent kicks off the second half") && !top_exact("You kick off the second half"));
        game_screen->touch(game_screen,160,70);game_screen->touch(game_screen,2,150);game_screen->touch(game_screen,100,140);game_screen->touch(game_screen,100,195);tick();
        assert(top_exact("Halftime") && lv->halftime==FB_HALFTIME_WAITING && rect_at(2,142,316,2)); /* between the buttons, off to the side, outside: nothing */
        game_screen->touch(game_screen,160,120);tick();assert(!top_exact("Halftime") && w->phase==FB_CAREER_MATCH && bottom_is("Auto-assign") && lv->halftime==FB_HALFTIME_WAITING); /* Change positions */
        press(BTN_CANCEL);tick();assert(top_exact("Halftime") && rect_at(2,86,316,2) && !rect_at(2,142,316,2)); /* B: the card, its cursor on the button that was tapped */
        game_screen->touch(game_screen,160,120);tick();assert(bottom_is("Auto-assign"));
        game_screen->touch(game_screen,100,40+18*3+8);tick(); /* a row picks the Pokemon up (the fourth, a receiver) */
        assert(bottom_is("Moving"));
        sounds_clear();game_screen->touch(game_screen,159.9f,225);tick();assert(!bottom_is("Moving") && last_sound_is(SND("se/football/ui_choose","ui/select"))); /* the left button while a Pokemon is held: Cancel */
        {static FootballRoster expect;expect=w->roster;football_roster_autofill(&expect);
         uint8_t identity[22];for(unsigned i=0;i<22;++i)identity[i]=(uint8_t)i;
         assert(memcmp(expect.lineup,identity,22)); /* the best lineup is not the order they were drafted in */
         game_screen->touch(game_screen,159.9f,225);tick();assert(!memcmp(expect.lineup,w->roster.lineup,22) && w->phase==FB_CAREER_MATCH);} /* the left button otherwise: Auto-assign */
        game_screen->touch(game_screen,250,205.9f);tick();assert(lv->halftime==FB_HALFTIME_WAITING && !top_exact("Halftime")); /* a tap above the buttons: no button */
        sounds_clear();game_screen->touch(game_screen,160,206);tick();
        assert(lv->halftime==FB_HALFTIME_DONE && lv->phase!=FB_LIVE_DEAD && !memcmp(lv->lineup[FB_HOME],w->roster.lineup,22) && !top_exact("Halftime") && last_sound_is(SND("se/football/ui_choose","ui/select"))); /* the right button: the second half */
        lv->special=FB_SPECIAL_NONE;lv->conversion=0;lv->rules.offense=FB_HOME;lv->phase=FB_LIVE_CALL;selected_play=-1;tick();assert(selected_play==0); /* the cursor the lineup left on its fourth row is the first play's again */
        /* The card's buttons by touch alone: the second half's button starts it at once. */
        for(unsigned s=0;s<22;++s)w->roster.lineup[s]=(uint8_t)s;
        assert(football_live_begin(lv,&w->roster,13,w->round));lv->autoplay=1;w->phase=FB_CAREER_SHOP;tick();w->phase=FB_CAREER_MATCH;tick();
        guard=0;
        while(!football_live_halftime_waiting(lv)){assert(++guard<300000);if(lv->phase==FB_LIVE_CALL)assert(football_live_defend(lv,FB_DEF_MAN));football_live_tick(lv,16,(FootballLiveInput){.receiver=-1});}
        tick();assert(top_exact("Halftime"));game_screen->touch(game_screen,160,165);tick();assert(lv->halftime==FB_HALFTIME_DONE && !top_exact("Halftime"));
        /* A match picked up in the second half has no half; one picked up in the first is armed; and a lineup that is not a permutation is refused by the career, the card staying. */
        assert(football_live_begin(lv,&w->roster,14,w->round));lv->rules.quarter=3;w->phase=FB_CAREER_SHOP;tick();w->phase=FB_CAREER_MATCH;tick();assert(lv->halftime==FB_HALFTIME_DONE && !top_exact("Halftime"));
        assert(football_live_begin(lv,&w->roster,14,w->round));lv->rules.quarter=2;w->phase=FB_CAREER_SHOP;tick();w->phase=FB_CAREER_MATCH;tick();assert(lv->halftime==FB_HALFTIME_ARMED);
        w->phase=FB_CAREER_SHOP;
        assert(!football_career_halftime_continue(w) && !football_career_halftime_continue(NULL)); /* not in a match, nobody */
        for(unsigned s=0;s<22;++s)w->roster.lineup[s]=(uint8_t)s;
        assert(football_live_begin(lv,&w->roster,15,w->round));lv->autoplay=1;w->phase=FB_CAREER_MATCH;tick();
        guard=0;
        while(!football_live_halftime_waiting(lv)){assert(++guard<300000);if(lv->phase==FB_LIVE_CALL)assert(football_live_defend(lv,FB_DEF_MAN));football_live_tick(lv,16,(FootballLiveInput){.receiver=-1});}
        tick();assert(top_exact("Halftime"));
        w->roster.lineup[5]=w->roster.lineup[6];assert(!football_career_halftime_continue(w) && lv->halftime==FB_HALFTIME_WAITING);
        press(BTN_ACTION);tick();assert(top_exact("Halftime") && last_sound_is(SND("se/football/ui_error","ui/select"))); /* "Second half" with a lineup that is not 22 different Pokemon: refused */
        for(unsigned s=0;s<22;++s)w->roster.lineup[s]=(uint8_t)s;
        press(BTN_SUBMIT);tick();assert(lv->halftime==FB_HALFTIME_DONE && !top_exact("Halftime")); /* the confirm key too */
        lv->halftime=FB_HALFTIME_WAITING;w->phase=FB_CAREER_SHOP;tick();assert(!top_exact("Halftime") && !on_top("First half") && !football_career_halftime_continue(w)); /* a match that waits is nothing outside the match phase */
        lv->halftime=FB_HALFTIME_DONE;
        /* The card by itself: six sums of the human's team, the kicker, and the buttons' hit boxes. */
        {
            static FootballHalf h;static FootballLive probe;
            memset(&probe,0,sizeof probe);probe.after_side=FB_AWAY;probe.rules.score[0]=3;probe.rules.score[1]=10;
            probe.lines[FB_HOME][0].pass_att=5;probe.lines[FB_HOME][21].pass_att=4;probe.lines[FB_AWAY][3].pass_att=100;probe.lines[FB_HOME][7].rush_yds=-9;probe.lines[FB_HOME][8].rush_yds=2;
            football_half_fill(&h,&probe,3);
            assert(h.round==3 && h.score[0]==3 && h.score[1]==10 && h.kicker==FB_AWAY && h.cursor==1 && !strcmp(h.value[0],"0/9  0 yds  0 TD  0 INT") && !strcmp(h.value[1],"0 car  -7 yds  0 TD"));
            football_half_move(&h);assert(h.cursor==0);football_half_move(&h);assert(h.cursor==1);
            probe.after_side=FB_HOME;football_half_fill(&h,&probe,1);assert(h.kicker==FB_HOME);probe.after_side=9;football_half_fill(&h,&probe,1);assert(h.kicker==FB_HOME);
            football_half_fill(&h,NULL,4);assert(h.round==0 && h.cursor==1 && !h.label[0][0]);
            assert(football_half_hit(4,88)==HALF_HIT_CHANGE && football_half_hit(315.9f,135.9f)==HALF_HIT_CHANGE && football_half_hit(316,120)==HALF_HIT_NONE && football_half_hit(4,136)==HALF_HIT_NONE && football_half_hit(3.9f,120)==HALF_HIT_NONE && football_half_hit(320,120)==HALF_HIT_NONE && football_half_hit(100,87.9f)==HALF_HIT_NONE);
            assert(football_half_hit(4,144)==HALF_HIT_CONTINUE && football_half_hit(100,191.9f)==HALF_HIT_CONTINUE && football_half_hit(100,192)==HALF_HIT_NONE && football_half_hit(100,143.9f)==HALF_HIT_NONE && football_half_hit(NAN,160)==HALF_HIT_NONE && football_half_hit(100,INFINITY)==HALF_HIT_NONE);
        }
        w->phase=FB_CAREER_SHOP;tick();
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
        static const char *const seen[]={"Pick: ","Filter","Sort: Cost","Picked","Best at ","On the field:","Lineup","Swap ","Playoffs","Round 5 / 13","Choose your play","Special teams","Go for two","Touchdown!","Live play","Match won","Achievement!","Playoff elimination","Experience","Choose an evolution","Shop","Cash 1234","Playoff complete","Checkpoint preserved","Species candy","+1 Egg Voucher Premium","Egg Voucher Premium earned","Mega evolution","Tap the map","Circle Pad","Growlithe: Fire Stone","Growlithe > Arcanine","Eevee > Vaporeon"};
        for(unsigned i=0;i<sizeof seen/sizeof seen[0];++i)if(!fake_saw(seen[i]))fprintf(stderr,"never drawn: %s\n",seen[i]);
        for(unsigned i=0;i<sizeof seen/sizeof seen[0];++i)assert(fake_saw(seen[i]));
    }
    press(BTN_MENU);answer(3);assert(top==&title);
    /* A finished playoff starts over by itself: leaving its end screen removes the checkpoint, so the next visit is a new draft. */
    {
        static unsigned char stale[FB_CAREER_SAVE_MAX];size_t stale_length=0;
        /* A fresh draft of 22 (the checkpoint is written when it is complete), then the playoff is put on its end screen. */
        #define DRAFT_ALL() do{assert(football_screen_open(&args));game_screen=top;assert(career()->phase==FB_CAREER_DRAFT && career()->roster.count==0);\
            press(BTN_CYCLE_NATURE);for(unsigned k=0;k<22;++k){tick();press(BTN_ACTION);if(k<21)press(BTN_RIGHT);}tick();assert(career()->phase==FB_CAREER_READY && length>0);}while(0)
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
        press(BTN_MENU);answer(3);assert(top==&title && length==0);
        /* By a tap, through the pause menu's save-and-return, and through its return without saving: every way out of the end screen clears it. */
        for(unsigned way=0;way<3;++way){
            DRAFT_ALL();END_SCREEN();tick();tick();assert(length>0);before=removed;
            if(way==0)game_screen->touch(game_screen,160,100);
            else{press(BTN_MENU);answer(way==1?1:3);}
            assert(top==&title && length==0 && removed==before+1);
        }
        /* A finished checkpoint left by an older version (or by a power cut on the end screen) is discarded when it is loaded. */
        DRAFT_ALL();END_SCREEN();tick();tick();assert(length>0);
        memcpy(stale,bytes,length);stale_length=length;
        press(BTN_MENU);answer(3);assert(top==&title && length==0);
        memcpy(bytes,stale,stale_length);length=stale_length;before=removed;
        assert(football_screen_open(&args));game_screen=top;
        assert(career()->phase==FB_CAREER_DRAFT && career()->roster.count==0 && career()->round==1 && career()->wins==0);
        assert(length==0 && removed==before+1);
        press(BTN_MENU);answer(3);assert(top==&title);
        /* A playoff that is not over is still resumed, and leaving it by the pause menu keeps its checkpoint. */
        DRAFT_ALL();assert(length>0);
        press(BTN_MENU);answer(1);assert(top==&title && length>0);
        assert(football_screen_open(&args));game_screen=top;assert(career()->phase==FB_CAREER_READY && career()->roster.count==22);
        press(BTN_MENU);answer(3);assert(top==&title && length>0);
        /* The pause menu has exactly four entries and no way into the older six-player playoff (retired 2026-12-23: its screen, its save reader and its menu entry are gone). Delete asks first. */
        assert(football_screen_open(&args));game_screen=top;
        press(BTN_MENU);
        assert(pushed_count==4 && !strcmp(pushed[0],"Resume live playoff") && !strcmp(pushed[1],"Return (save at safe checkpoint)") && !strcmp(pushed[2],"Delete live playoff save") && !strcmp(pushed[3],"Return without saving latest changes"));
        for(int i=0;i<pushed_count;++i)assert(!strstr(pushed[i],"six-player") && !strstr(pushed[i],"legacy") && !strstr(pushed[i],"Legacy"));
        {const size_t kept_bytes=length;
         answer(2);assert(pushed_count==2 && !strcmp(pushed[0],"Keep live playoff") && !strcmp(pushed[1],"Delete live playoff checkpoint"));
         answer(0);assert(top==game_screen && length==kept_bytes); /* Keep: nothing is removed */
         press(BTN_MENU);answer(2);answer(1);assert(top==&title && length==0);} /* Delete: the checkpoint goes and the title is back */
        #undef DRAFT_ALL
        #undef END_SCREEN
    }
    puts("football live screen: real 22-player draft, assignment, playcall/snap separation, held movement, pause, save/resume and failed-write retry passed");
}

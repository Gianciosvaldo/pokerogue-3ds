/* The battle screen's two hotkeys (lorenzo, 2026-11-16): X cycles what the bottom screen shows (the debug view, which is the screen as it was, and the
 * standard one), Y steps the game speed through the app's hook. Both work in every mode (the events play with them too, and the target pad), neither moves a cursor,
 * a held key's repeats are swallowed until its release, the view outlives the battle (bv_begin clears B, not the view), without a speed hook Y is
 * not taken, and the bottom screen draws the debug rows only in the debug view and the state of both keys in both. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../source/battle_view.c"
const rr_draw_opts RR_DEFAULT_OPTS={0,0,1,1,0,0xffffffff};
const pr_move pr_moves[PR_MOVE_COUNT]={{0}};
static int selects,errors,debug_rows,field_calls;static bool space_ok=true;
static char drawn[16][96];static int n_drawn;static float drawn_origin[16],drawn_x[16],drawn_y[16];
static unsigned drawn_color[16],drawn_shadow[16];static int drawn_style[16];
static rr_frame coin_frame;static bool coin_ok=true;static int coin_draws,coin_lookups;static float coin_x,coin_y,coin_scale;
int ui_window_style(void){return 1;}
static float win_y,win_h;
void ui_window(float x,float y,float w,float h,win_variant v){win_y=y;win_h=h;}
void ui_cursor(float x,float y){}
void ui_play_select(void){selects++;}
void ui_play_error(void){errors++;}
bool ui_space(ui_space_id sp){return space_ok;}
const rr_frame* img_frame(const char* key,const char* frame){return NULL;}
const rr_frame* mui_frame(const char* key,const char* frame){if(!strcmp(key,"items")&&!strcmp(frame,"amulet_coin")){coin_lookups++;return coin_ok?&coin_frame:NULL;}return NULL;}
void img_draw(const char* key,const char* frame,float x,float y,float ox,float oy){}
void rr_rect(float x,float y,float w,float h,rr_color color){}
float ui_now(void){return 0;}
void rr_set_blend(rr_blend b){(void)b;}
void rr_draw(const rr_frame* frame,float x,float y,const rr_draw_opts* opts){if(frame==&coin_frame){coin_draws++;coin_x=x;coin_y=y;coin_scale=opts->scale_x;}}
rr_stats rr_get_stats(void){rr_stats s;memset(&s,0,sizeof s);return s;}
void rr_text_sys(float x,float y,float scale,const char* text,rr_color color){debug_rows++;}
text_opts text_defaults(void){return (text_opts){0};}
rr_color text_color(text_style style,bool shadow){return 0;}
/* 8 px a character; TS_MONEY (Emerald at 12 px) is wider, so that a width measured with the wrong style is seen */
float text_width(text_style style,const char* text,const text_opts* opts){return (style==TS_MONEY?12:8)*strlen(text);}
float text_draw(text_style style,float x,float y,const char* text,const text_opts* opts){
    if(n_drawn<16){snprintf(drawn[n_drawn],sizeof drawn[0],"%s",text);drawn_origin[n_drawn]=opts?opts->origin_x:0;drawn_x[n_drawn]=x;drawn_y[n_drawn]=y;
        drawn_color[n_drawn]=opts?opts->color:0;drawn_shadow[n_drawn]=opts?opts->shadow:0;drawn_style[n_drawn]=style;n_drawn++;}
    return 8*strlen(text);
}
void msgbox_draw(const msgbox* box,float x,float y){}
/* the fake wraps 40 characters of the description to a line of 15 px, up to max_lines */
static char desc_text[400];static int desc_max;
float text_height(text_style st,const char* s,const text_opts* o){int n=1;if(o&&o->wrap_w>0){n=(int)(strlen(desc_text)+39)/40;if(n<1)n=1;desc_max=o->max_lines;if(o->max_lines&&n>o->max_lines)n=o->max_lines;}return 15.0f*n;}
void dv_namebox_at(rr_screen s,int ox,int oy,float x,float y,const char* name,int style){}
const char* i18n_t(char* out,int n,const char* key,...){snprintf(out,n,"%s",!strcmp(key,"common:luckIndicator")?"Luck:":key);return out;}
const char* i18n_move_name(int move){return "Move";}
const char* i18n_stat_name(int stat){return "Stat";}
const char* gm_enum_lower(gm_enum e,int value,char* out,int n){snprintf(out,n,"type%d",value);return out;}
const char* gm_enum_camel(gm_enum e,int value,char* out,int n){return "normal";}
void tween_start(tween* tw,float from,float to,float ms,ease_fn e){}
void msgbox_show(msgbox* m,const char* text,float delay,bool prompt){}
void msgbox_clear(msgbox* m){}
bool msgbox_input(msgbox* m,ui_button b){return false;}
int mui_reclaim_images(void) { return 0; }
void ba_debug_text(char* out, size_t n) { if (n) out[0] = 0; }

/* the app's hook: the speeds in order, as main.c's cycles them */
static const char* const SPEED_KEYS[4]={"settings:gameSpeedSlow","settings:gameSpeedNormal","settings:gameSpeedFast","settings:gameSpeedTurbo"};
static int speed,steps;
static const char* hook(bool step){if(step){speed=(speed+1)%4;steps++;}return SPEED_KEYS[speed];}

static bv_command got;static int answers;
static void command(bv_command c,void* arg){(void)arg;got=c;answers++;}
static void fresh(mode m){
    memset(&B,0,sizeof B);
    B.mode=m;B.bar_sel=-1;B.on_command=command;
    B.opts.can_ball=B.opts.can_switch=B.opts.can_run=true;B.opts.can_tera=true;B.opts.tera_type=9;
    for(int i=0;i<4;i++)B.opts.move_ok[i]=true;
    memset(&got,0,sizeof got);answers=0;selects=0;
    g_view_held=g_speed_held=false;
}
int hint_at(text_style st,float x0,const char*const*texts,int n,float x){(void)st;(void)x0;(void)texts;(void)n;(void)x;return -1;}
static int taps;static bool tap_taken;static float tap_x,tap_y;
static bool field_tap(float x,float y){taps++;tap_x=x;tap_y=y;return tap_taken;}
static void field_probe(void){field_calls++;}
static bool tap(ui_button b){bool r=bv_input(NULL,b);bv_release(NULL,b);return r;}
static bool has_drawn(const char* text){for(int i=0;i<n_drawn;i++)if(!strcmp(drawn[i],text))return true;return false;}
static void draw_extras(void){n_drawn=0;debug_rows=0;draw_bottom_extras();}

int main(void){
    /* the debug view is the one the screen starts in: nothing changes until X is pressed */
    assert(g_view==BV_VIEW_DEBUG&&!g_view_held&&!g_speed_held);

    /* X cycles the views in every mode, takes the key, plays the select sound, and moves nothing else */
    static const mode MODES[5]={M_IDLE,M_EVENTS,M_COMMAND,M_FIGHT,M_TARGET};
    for(int m=0;m<5;m++){
        fresh(MODES[m]);g_view=BV_VIEW_DEBUG;B.cmd_cursor=2;B.move_cursor=1;
        assert(tap(BTN_CYCLE_TERA)&&g_view==BV_VIEW_STANDARD&&selects==1);
        assert(tap(BTN_CYCLE_TERA)&&g_view==BV_VIEW_FIELD&&selects==2);   /* Debug, Standard, Field, and round again */
        assert(tap(BTN_CYCLE_TERA)&&g_view==BV_VIEW_DEBUG&&selects==3);
        assert(B.mode==MODES[m]&&B.cmd_cursor==2&&B.move_cursor==1&&!answers);
    }
    /* the level-up window (inside the events) does not keep X */
    fresh(M_EVENTS);g_view=BV_VIEW_DEBUG;B.lvl.on=true;
    assert(tap(BTN_CYCLE_TERA)&&g_view==BV_VIEW_STANDARD&&B.lvl.on);
    /* with the item bar focused X still cycles it (the bar's own keys are L and R) */
    fresh(M_COMMAND);g_view=BV_VIEW_DEBUG;B.bar_sel=0;
    assert(tap(BTN_CYCLE_TERA)&&g_view==BV_VIEW_STANDARD&&B.bar_sel==0);

    /* a held X repeats: the repeats do nothing (and play nothing) until it is released */
    fresh(M_COMMAND);g_view=BV_VIEW_DEBUG;
    assert(bv_input(NULL,BTN_CYCLE_TERA)&&g_view==BV_VIEW_STANDARD&&selects==1);
    assert(bv_input(NULL,BTN_CYCLE_TERA)&&bv_input(NULL,BTN_CYCLE_TERA)&&g_view==BV_VIEW_STANDARD&&selects==1);
    bv_release(NULL,BTN_CYCLE_NATURE); /* another key's release does not free it */
    assert(bv_input(NULL,BTN_CYCLE_TERA)&&g_view==BV_VIEW_STANDARD&&selects==1);
    bv_release(NULL,BTN_CYCLE_TERA);
    assert(bv_input(NULL,BTN_CYCLE_TERA)&&g_view==BV_VIEW_FIELD&&selects==2);
    bv_release(NULL,BTN_CYCLE_TERA);

    /* the view is kept when B is cleared for the next battle */
    fresh(M_COMMAND);g_view=BV_VIEW_STANDARD;memset(&B,0,sizeof B);assert(g_view==BV_VIEW_STANDARD);g_view=BV_VIEW_DEBUG;

    /* Y steps the speed through the hook in every mode, once per press, and moves nothing else */
    speed=1;steps=0;speed_hook=hook;
    for(int m=0;m<5;m++){
        fresh(MODES[m]);B.cmd_cursor=3;B.move_cursor=2;const int before=steps,sel=selects;
        assert(tap(BTN_CYCLE_NATURE)&&steps==before+1&&selects==sel+1);
        assert(B.mode==MODES[m]&&B.cmd_cursor==3&&B.move_cursor==2&&!answers);
    }
    assert(steps==5&&speed==2); /* five presses from Normal: Fast, Turbo, Slow, Normal, Fast */
    fresh(M_EVENTS);B.lvl.on=true;assert(tap(BTN_CYCLE_NATURE)&&B.lvl.on&&steps==6&&speed==3);
    /* a held Y repeats: once */
    fresh(M_COMMAND);steps=0;
    assert(bv_input(NULL,BTN_CYCLE_NATURE)&&bv_input(NULL,BTN_CYCLE_NATURE)&&bv_input(NULL,BTN_CYCLE_NATURE)&&steps==1&&selects==1);
    bv_release(NULL,BTN_CYCLE_TERA);
    assert(bv_input(NULL,BTN_CYCLE_NATURE)&&steps==1); /* X's release does not free it */
    bv_release(NULL,BTN_CYCLE_NATURE);
    assert(bv_input(NULL,BTN_CYCLE_NATURE)&&steps==2);
    bv_release(NULL,BTN_CYCLE_NATURE);
    /* X and Y are separate keys: holding one does not stop the other */
    fresh(M_COMMAND);g_view=BV_VIEW_DEBUG;steps=0;
    assert(bv_input(NULL,BTN_CYCLE_NATURE)&&bv_input(NULL,BTN_CYCLE_TERA)&&steps==1&&g_view==BV_VIEW_STANDARD);
    bv_release(NULL,BTN_CYCLE_NATURE);bv_release(NULL,BTN_CYCLE_TERA);g_view=BV_VIEW_DEBUG;

    /* without a hook Y is not taken (it was not before either): nothing is played, nothing changes */
    speed_hook=NULL;fresh(M_COMMAND);
    assert(!tap(BTN_CYCLE_NATURE)&&!selects&&B.mode==M_COMMAND&&B.cmd_cursor==0);
    /* the other keys are what they were: L and R still switch the item bar, A on FIGHT opens the fight menu */
    fresh(M_COMMAND);B.cmd_cursor=0;assert(tap(BTN_ACTION)&&B.mode==M_FIGHT&&g_view==BV_VIEW_DEBUG);
    fresh(M_COMMAND);const int bar=B.bar;assert(tap(BTN_CYCLE_FORM)&&B.bar==(bar^1)&&g_view==BV_VIEW_DEBUG);
    assert(tap(BTN_CYCLE_SHINY)&&B.bar==bar);
    assert(!tap(BTN_CYCLE_GENDER)&&!tap(BTN_CYCLE_ABILITY)&&g_view==BV_VIEW_DEBUG); /* ZL and ZR stay free */

    /* the bottom screen: the debug rows in the debug view only, what X does in both, what Y does when there is a hook */
    speed=2;speed_hook=hook;fresh(M_COMMAND);
    g_view=BV_VIEW_DEBUG;draw_extras();
    assert(debug_rows==3);assert(has_drawn("X  Screen: Debug")&&has_drawn("Y  Speed: settings:gameSpeedFast"));
    g_view=BV_VIEW_STANDARD;draw_extras();
    assert(debug_rows==0);assert(has_drawn("X  Screen: Standard")&&has_drawn("Y  Speed: settings:gameSpeedFast"));
    /* one line from the left edge, X then Y (lorenzo, 2026-11-17: the stacked right-aligned labels were out of place): at the top in the standard
     * view, under the debug rows (physical y 2..31) in the debug one; Y starts after X's text */
    assert(n_drawn==2&&!strcmp(drawn[0],"X  Screen: Standard")&&drawn_x[0]==8&&drawn_y[0]==6&&drawn_y[1]==6&&drawn_x[1]==8+8*strlen(drawn[0])+18);
    for(int i=0;i<n_drawn;i++)assert(drawn_origin[i]==0);
    g_view=BV_VIEW_DEBUG;draw_extras();assert(n_drawn==2&&drawn_y[0]==34&&drawn_y[1]==34);g_view=BV_VIEW_STANDARD;
    speed=3;draw_extras();assert(has_drawn("Y  Speed: settings:gameSpeedTurbo")); /* the label follows the speed */
    speed_hook=NULL;draw_extras();
    assert(has_drawn("X  Screen: Standard")&&n_drawn==1); /* no hook: no Y line */
    g_view=BV_VIEW_DEBUG;draw_extras();assert(debug_rows==3&&n_drawn==1&&has_drawn("X  Screen: Debug"));
    /* drawn only where the bottom screen is */
    space_ok=false;speed_hook=hook;draw_extras();assert(!debug_rows&&!n_drawn);space_ok=true;

    /* the Field view (the arena flyout's panel, field_panel.c): the third view, labelled, with the keys' line at the top like the standard one; the app's hook
     * draws the panel there and only there, not over the doubles target choice's tiles, not off the bottom screen, and a view with no hook is just the labels */
    speed=2;speed_hook=hook;fresh(M_COMMAND);field_calls=0;bv_set_field_view(field_probe);assert(field_view_hook==field_probe);
    g_view=BV_VIEW_FIELD;draw_extras();
    assert(field_calls==1&&debug_rows==0&&n_drawn==2&&!strcmp(drawn[0],"X  Screen: Field")&&drawn_x[0]==8&&drawn_y[0]==6&&drawn_y[1]==6&&has_drawn("Y  Speed: settings:gameSpeedFast"));
    assert(bv_keys_y()==6);
    draw_extras();assert(field_calls==2);
    g_view=BV_VIEW_STANDARD;draw_extras();assert(field_calls==2&&has_drawn("X  Screen: Standard"));
    g_view=BV_VIEW_DEBUG;draw_extras();assert(field_calls==2&&has_drawn("X  Screen: Debug"));
    g_view=BV_VIEW_FIELD;fresh(M_TARGET);draw_extras();assert(field_calls==2&&has_drawn("X  Screen: Field"));   /* the tiles need the room */
    const mode OTHERS[3]={M_IDLE,M_EVENTS,M_COMMAND};
    for(int m=0;m<3;m++){fresh(OTHERS[m]);const int before=field_calls;draw_extras();assert(field_calls==before+1);}   /* every other mode shows it (the events play on) */
    fresh(M_FIGHT);draw_extras();assert(field_calls==5&&has_drawn("X  Screen: Field"));   /* not while a move is chosen: the description is where the panel is */
    fresh(M_COMMAND);space_ok=false;draw_extras();assert(field_calls==5&&!n_drawn);space_ok=true;   /* off the bottom screen: nothing */
    /* a tap goes to the panel in the command menu of this view only (the move list has no panel: a tap above its rows is "back") */
    bv_set_field_touch(field_tap);
    fresh(M_COMMAND);tap_taken=true;assert(bv_touch(NULL,160,110)&&taps==1&&tap_x==160&&tap_y==110&&B.mode==M_COMMAND);
    tap_taken=false;assert(!bv_touch(NULL,160,110)&&taps==2);
    fresh(M_FIGHT);tap_taken=true;assert(bv_touch(NULL,160,110)&&taps==2&&B.mode==M_COMMAND);                 /* "back": the hidden panel takes nothing */
    g_view=BV_VIEW_STANDARD;fresh(M_FIGHT);tap_taken=true;assert(bv_touch(NULL,160,110)&&taps==2&&B.mode==M_COMMAND);
    fresh(M_COMMAND);assert(!bv_touch(NULL,160,110)&&taps==2);   /* another view: no panel, no taps for it */
    g_view=BV_VIEW_FIELD;fresh(M_EVENTS);bv_touch(NULL,160,110);assert(taps==2);                               /* a message's tap is A */
    bv_set_field_touch(NULL);fresh(M_COMMAND);assert(!bv_touch(NULL,160,110)&&taps==2);
    bv_set_field_view(NULL);fresh(M_COMMAND);draw_extras();assert(field_calls==5&&has_drawn("X  Screen: Field"));      /* no hook: the labels alone */
    bv_set_field_view(field_probe);g_view=BV_VIEW_DEBUG;

    /* the move list's description (lorenzo 2026-12-25): the window keeps its 52 px up to three lines, then grows upwards a line at a time, its text at its
     * top and its foot on the strip; up to eight lines */
    {
        const struct {int chars;float h;} CASES[4]={{30,52},{120,52},{299,127},{399,127}};
        for(int c=0;c<4;c++){
            fresh(M_FIGHT);B.s[0].mon.n_moves=1;B.s[0].mon.moves[0]=1;memset(desc_text,'a',(size_t)CASES[c].chars);desc_text[CASES[c].chars]=0;
            n_drawn=0;draw_move_details();
            assert(win_h==CASES[c].h&&win_y==-48-CASES[c].h&&n_drawn==1&&drawn_y[0]==win_y+4&&desc_max==8);
        }
    }

    /* ---- the HUD row (lorenzo, 2026-12-10): wave, biome, money and luck at the top of the bottom screen, above the target choice */
    #define HUD_FRESH(luck) do{fresh(M_COMMAND);B.opts.party_luck=(luck);n_drawn=0;coin_draws=0;coin_lookups=0;coin_ok=true;}while(0)
    #define HUD_DRAW() do{n_drawn=0;coin_draws=0;draw_bottom_hud();}while(0)
    /* a run's battle: "Biome - Wave" at the left, the money, the luck at the right edge, all on one line under the X / Y line and the Hold SELECT hint */
    HUD_FRESH(9);g_view=BV_VIEW_STANDARD;bv_set_hud(25,"Grassy Field","P1,234");HUD_DRAW();
    assert(n_drawn==4);
    assert(!strcmp(drawn[0],"Grassy Field - 25")&&drawn_x[0]==8&&drawn_style[0]==TS_MOVE_LABEL&&drawn_color[0]==0&&drawn_shadow[0]==0);
    assert(!strcmp(drawn[1],"Luck: ")&&!strcmp(drawn[2],"A++")&&drawn_style[1]==TS_MOVE_LABEL);   /* luck 9 is A++ */
    assert(!strcmp(drawn[3],"P1,234")&&drawn_style[3]==TS_MOVE_LABEL&&drawn_color[3]==0xe8e8a8ffu&&drawn_shadow[3]==0xa0a060ffu);   /* the row's 8 px font in upstream's money gold (Emerald at 12 px smears) */
    for(int i=0;i<4;i++)assert(drawn_y[i]==25&&drawn_origin[i]==0);
    /* below the X / Y line (y 6) and the Hold SELECT hint (y 15, 8 px), above the target choice's heading (physical y 36) in the standard view */
    assert(drawn_y[0]>=6+9+8&&drawn_y[0]+8<=240+TG_FOE_Y-12);
    /* the luck ends at the right edge (8 px a character in this test), the money before it behind the coin, the wave before both, nothing over another */
    assert(drawn_x[2]+8*strlen(drawn[2])==312&&drawn_x[1]+8*strlen(drawn[1])==drawn_x[2]);
    assert(coin_draws==1&&coin_scale==0.5f&&coin_y==drawn_y[3]-4&&coin_x+16+2==drawn_x[3]&&drawn_x[3]+8*strlen(drawn[3])+12==drawn_x[1]);
    assert(drawn_x[0]+8*strlen(drawn[0])+12<=coin_x);
    /* the debug view: the same row, 19 px under its X / Y line (physical y 34, the debug rows above) */
    g_view=BV_VIEW_DEBUG;HUD_DRAW();assert(n_drawn==4);
    for(int i=0;i<4;i++)assert(drawn_y[i]==34+19);
    g_view=BV_VIEW_STANDARD;
    /* a boss wave, every tenth, is upstream's pink with its dark red shadow; the others keep the style's colours */
    HUD_FRESH(0);bv_set_hud(30,"Cave","P5");HUD_DRAW();
    assert(drawn_color[0]==0xf89890ffu&&drawn_shadow[0]==0x984038ffu);
    for(int w=1;w<=200;w++){bv_set_hud(w,"Cave","P5");HUD_DRAW();assert((drawn_color[0]!=0)==(w%10==0)&&(drawn_shadow[0]!=0)==(w%10==0));}
    /* no wave (a battle outside a run, or after bv_begin cleared B): no row at all, and nothing from the debug or X / Y labels either way */
    bv_set_hud(0,"Cave","P5");HUD_DRAW();assert(!n_drawn&&!coin_draws);
    HUD_FRESH(3);memset(&B,0,sizeof B);HUD_DRAW();assert(!n_drawn);
    /* the row is for the bottom screen only */
    HUD_FRESH(3);bv_set_hud(7,"Cave","P5");space_ok=false;HUD_DRAW();assert(!n_drawn&&!coin_draws);space_ok=true;
    /* it is not in draw_bottom_extras (that keeps the X / Y labels alone) */
    n_drawn=0;draw_bottom_extras();for(int i=0;i<n_drawn;i++)assert(strncmp(drawn[i],"Cave",4)&&strncmp(drawn[i],"Luck",4));
    /* the luck's colours: getLuckTextTint's tiers, the shadow the same colour under upstream's 0x707070 grey; rainbow at 14, a colour per character */
    static const struct{int luck;unsigned colour,shadow;}TIERS[]={
        {0,0xf8f8f8ffu,0x6c6c6cffu},{1,0x4998f8ffu,0x20426cffu},{2,0x4998f8ffu,0x20426cffu},{3,0xf8d038ffu,0x6c5b18ffu},{5,0xf8d038ffu,0x6c5b18ffu},
        {6,0xdb4343ffu,0x601d1dffu},{9,0xdb4343ffu,0x601d1dffu},{10,0xe331c5ffu,0x631556ffu},{11,0xe331c5ffu,0x631556ffu},{12,0xe74c18ffu,0x65210affu},{13,0xe74c18ffu,0x65210affu}};
    for(unsigned i=0;i<sizeof TIERS/sizeof TIERS[0];i++){
        HUD_FRESH(TIERS[i].luck);bv_set_hud(5,"Cave","P5");HUD_DRAW();
        assert(n_drawn==4&&!strcmp(drawn[2],luck_grade(TIERS[i].luck))&&drawn_color[2]==TIERS[i].colour&&drawn_shadow[2]==TIERS[i].shadow);
        assert(drawn_color[1]==0&&drawn_color[3]==0xe8e8a8ffu);   /* only the grade is tinted by the luck: the label has the style's colours, the money its own gold */
    }
    HUD_FRESH(14);bv_set_hud(5,"Cave","P5");HUD_DRAW();
    assert(n_drawn==6&&!strcmp(drawn[1],"Luck: ")&&!strcmp(drawn[2],"S")&&!strcmp(drawn[3],"S")&&!strcmp(drawn[4],"S")&&!strcmp(drawn[5],"P5"));   /* 14 is SSS */
    assert(drawn_color[2]==0xffef5cffu&&drawn_color[3]==0x47ff69ffu&&drawn_color[4]==0x6b6bffffu&&drawn_x[3]==drawn_x[2]+8&&drawn_x[4]==drawn_x[3]+8&&drawn_x[4]+8==312);
    assert(drawn_y[2]==drawn_y[3]&&drawn_y[3]==drawn_y[4]);
    /* the luck is clamped as the top bar's is */
    HUD_FRESH(99);bv_set_hud(5,"Cave","P5");HUD_DRAW();assert(n_drawn==6);
    HUD_FRESH(-4);bv_set_hud(5,"Cave","P5");HUD_DRAW();assert(n_drawn==4&&!strcmp(drawn[2],"D")&&drawn_color[2]==0xf8f8f8ffu);
    /* no money text (a run that has none to show): no money, no coin; the luck and the wave stay */
    HUD_FRESH(2);bv_set_hud(5,"Cave","");HUD_DRAW();assert(n_drawn==3&&!coin_draws&&!coin_lookups);
    /* the coin's icon missing from the pack: the money is drawn without it, where it would have been */
    HUD_FRESH(2);coin_ok=false;bv_set_hud(5,"Cave","P5");HUD_DRAW();
    assert(n_drawn==4&&!coin_draws&&coin_lookups==1&&drawn_x[3]+8*strlen(drawn[3])+12==drawn_x[1]);   /* the money keeps its place, the icon's room blank */
    coin_ok=true;
    /* a biome name so long that the icon would not fit before the money: the money is still drawn after the wave's text, without the icon */
    HUD_FRESH(9);bv_set_hud(25,"Construction Site Of The Old Quarter","P12,345,678");HUD_DRAW();
    assert(n_drawn==4&&!coin_draws&&drawn_x[3]>=drawn_x[0]+8*strlen(drawn[0])+12);
    /* bv_set_hud copies its strings and cuts what is too long for the row (its buffers) */
    {char biome[120];memset(biome,'b',sizeof biome);biome[119]=0;HUD_FRESH(9);bv_set_hud(5,biome,"P1");biome[0]='x';
     assert(B.hud.biome[0]=='b'&&strlen(B.hud.biome)==sizeof B.hud.biome-1&&B.hud.wave==5&&!strcmp(B.hud.money,"P1"));}
    HUD_FRESH(9);bv_set_hud(5,NULL,NULL);assert(!B.hud.biome[0]&&!B.hud.money[0]&&B.hud.wave==5);

    /* an encounter's talk comes as one message with its "$" pages, longer than any battle line: the view keeps all of it */
    {static char talk[500];memset(talk,'a',sizeof talk-1);talk[250]='$';const bv_event said={.type=BEV_MESSAGE,.battler=-1,.text=talk,.prompt=true};
     fresh(M_IDLE);bv_play(&said,1,NULL,NULL);assert(!strcmp(B.ev[0].text,talk)&&B.ev[0].prompt);}

    puts("Battle hotkeys: X cycles the bottom screen's three views and Y the game speed in every mode, repeats swallowed, the view outlives the battle, labels and debug rows drawn by view");
    return 0;
}

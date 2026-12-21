/* The football draft's list screen (see football_draft.h). */
#include "football_draft.h"
#include "football_draft_list.h"
#include "football_menu.h"
#include "football_opponent.h"
#include "football_weather_draft.h"
#include "gc/data.h"
#include "gc/run.h"
#include "i18n.h"
#include "pokedex_assets.h"
#include "ui_widgets.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The bottom screen (320 x 240): a band of three buttons, the grid in a window, the footer. Nine columns of 34 px like the Pokedex, four rows of 41 px: the icon (32 px) and
 * its cost under it. */
enum {
    COLS=9,ROWS=4,CELL_W=34,CELL_H=41,
    BAND_Y=4,BAND_H=18,FILTER_X=4,FILTER_W=76,SORT_X=84,SORT_W=100,ABILITY_X=188,ABILITY_W=128,
    LIST_X=1,LIST_Y=26,LIST_W=318,LIST_H=ROWS*CELL_H+6,GRID_X=5,GRID_Y=29,
    FOOT_X=4,FOOT_Y=200,FOOT_W=312,FOOT_H=38,
    SCROLL_X=313,SCROLL_W=3
};
static const char *const position_names[FB_POSITION_COUNT]={"Quarterback","Wide receiver","Running back","Linemen","Linebacker","Tight end or safety"};
static const char *const rarity_names[4]={"Ordinary","Sub-legendary","Legendary","Mythical"};

static struct {
    const gc_system *profile;const FootballRoster *roster;
    FootballDraftEntry *entry;uint8_t *picked;uint16_t *shown;unsigned total,shown_count;
    FootballDraftFilter filter;
    unsigned cursor,view_row;
    unsigned ability_for;uint8_t ability_slot; /* the ability slot the player has cycled to, and for which species (0: none, the first the profile allows) */
} D;

static const pr_species *species_row(unsigned id){for(unsigned j=0;j<PR_SPECIES_COUNT;++j)if(pr_species_table[j].id==id)return &pr_species_table[j];return NULL;}
/* The player a species would make, from its base form: its attributes, types and the position it is best at. */
static bool player_of(unsigned species,FootballPlayer *out)
{
    for(unsigned j=0;j<PR_FORM_COUNT;++j)if(pr_forms[j].species==species && pr_forms[j].form_index==0)return football_stats_generate(out,0,&pr_forms[j],&D.roster->maxima);
    return false;
}
static const char *species_name(unsigned id){const pr_species *sp=species_row(id);return sp && sp->name?sp->name:"Pokemon";}
static bool is_picked(unsigned species){for(unsigned j=0;j<D.roster->count;++j)if(D.roster->mon[j].b.species==species)return true;return false;}
static double points_left(void){return FB_ROSTER_BUDGET-D.roster->cost;}

/* The list again, from the filter and the sort. The cursor stays on `keep` when it is still in it; else it stays at its place in the list (or the last place). A new filter or sort
 * starts at the first species (the Pokedex's and starter select's way); a pick or an undo keeps the cursor where it is. */
static void rebuild(unsigned keep,unsigned old_cursor)
{
    for(unsigned i=0;i<D.total;++i)D.picked[i]=is_picked(D.entry[i].species);
    D.shown_count=football_draft_apply(D.entry,D.total,&D.filter,D.picked,points_left(),D.shown);
    D.cursor=old_cursor<D.shown_count?old_cursor:D.shown_count?D.shown_count-1:0;
    for(unsigned i=0;i<D.shown_count;++i)if(keep && D.entry[D.shown[i]].species==keep){D.cursor=i;break;}
}
static void clamp_view(void)
{
    const unsigned rows=(D.shown_count+COLS-1)/COLS,row=D.cursor/COLS;
    if(row<D.view_row)D.view_row=row;
    if(row>=D.view_row+ROWS)D.view_row=row-ROWS+1;
    if(rows<=ROWS)D.view_row=0;else if(D.view_row>rows-ROWS)D.view_row=rows-ROWS;
}
void football_draft_close(void)
{
    free(D.entry);free(D.picked);free(D.shown);
    memset(&D,0,sizeof D);
}
bool football_draft_open(const gc_system *profile,const FootballRoster *roster)
{
    football_draft_close();
    if(!profile || !roster)return false;
    D.profile=profile;D.roster=roster;
    D.entry=calloc(PR_SPECIES_COUNT,sizeof *D.entry);D.picked=calloc(PR_SPECIES_COUNT,1);D.shown=calloc(PR_SPECIES_COUNT,sizeof *D.shown);
    if(!D.entry || !D.picked || !D.shown){football_draft_close();return false;}
    for(int i=0;i<gc_starter_cost_count && D.total<PR_SPECIES_COUNT;++i){
        const unsigned id=gc_starter_costs[i].id;const pr_species *sp=species_row(id);gc_starter starter;FootballPlayer p;
        if(!sp || sp->prevolution>0 || !football_roster_starter(profile,id,&starter) || !player_of(id,&p))continue;
        bool seen=false;for(unsigned k=0;k<D.total && !seen;++k)seen=D.entry[k].species==id;
        if(seen)continue;
        FootballWeatherNote note;football_weather_draft_summary(profile,id,&note);
        FootballDraftEntry *e=&D.entry[D.total++];
        e->species=(uint16_t)id;e->name=sp->name;e->cost=(float)gc_starter_value(profile,id);e->position=(uint8_t)p.position;e->generation=sp->generation;e->rarity=sp->rarity;
        e->type1=p.primary_type;e->type2=p.secondary_type;e->role=note.now>note.later?note.now:note.later;e->attributes=p.attributes;
    }
    football_draft_filter_reset(&D.filter);
    rebuild(0,0);
    return true;
}
unsigned football_draft_total(void){return D.total;}
unsigned football_draft_shown(void){return D.shown_count;}
unsigned football_draft_species(void){return D.shown_count && D.cursor<D.shown_count?D.entry[D.shown[D.cursor]].species:0;}
void football_draft_changed(void){if(!D.entry)return;rebuild(football_draft_species(),D.cursor);clamp_view();}
double football_draft_cheapest(unsigned n)
{
    double sum=0;uint8_t used[PR_SPECIES_COUNT]={0};
    for(unsigned k=0;k<n && k<D.total;++k){
        int best=-1;
        for(unsigned i=0;i<D.total;++i){if(!used[i] && (best<0 || D.entry[i].cost<D.entry[best].cost))best=(int)i;}
        if(best<0)break;
        used[best]=1;sum+=D.entry[best].cost;
    }
    return sum;
}

/* The abilities the highlighted species can be drafted with and which one is picked: the one the player has cycled to, else the first. */
static unsigned abilities_of(unsigned species,uint8_t slots[3],uint16_t abilities[3],unsigned *pick)
{
    const unsigned n=football_draft_abilities(D.profile,species,slots,abilities);
    unsigned at=0;
    if(D.ability_for==species)for(unsigned i=0;i<n;++i)if(slots[i]==D.ability_slot)at=i;
    if(pick)*pick=at;
    return n;
}
bool football_draft_starter(gc_starter *out)
{
    const unsigned species=football_draft_species();uint8_t slots[3];uint16_t abilities[3];unsigned pick;
    if(!species)return false;
    if(!abilities_of(species,slots,abilities,&pick))return football_roster_starter(D.profile,species,out);
    return football_roster_starter_slot(D.profile,species,slots[pick],out);
}
static bool cycle_ability(void)
{
    uint8_t slots[3];uint16_t abilities[3];unsigned pick;const unsigned species=football_draft_species();
    if(!species)return false;
    const unsigned n=abilities_of(species,slots,abilities,&pick);
    if(n<2)return false;
    D.ability_for=species;D.ability_slot=slots[(pick+1)%n];
    return true;
}

/* The filter menu: the Pokedex's shape (pokedex_filter_menu.c): a list of the columns, a multiple-choice column opens a list of [x] toggles, the others step through their states. */
enum { MENU_TOP,MENU_POSITION,MENU_TYPE,MENU_GENERATION,MENU_RARITY };
enum { ROW_POSITION,ROW_TYPE,ROW_GENERATION,ROW_RARITY,ROW_WEATHER,ROW_PICKED,ROW_AFFORD,ROW_SORT,ROW_ORDER,ROW_RESET,ROW_DONE };
#define MENU_ROWS 24
static struct{int mode,count;char label[MENU_ROWS][64];const char *option[MENU_ROWS];int value[MENU_ROWS];}M;
static void menu_add(int value,const char *label)
{
    if(M.count>=MENU_ROWS)return;
    snprintf(M.label[M.count],sizeof M.label[0],"%s",label);M.option[M.count]=M.label[M.count];M.value[M.count]=value;++M.count;
}
static void menu_show(int mode);
static unsigned bits(unsigned long v){unsigned n=0;for(;v;v>>=1)n+=v&1u;return n;}
static void menu_done(int row,void *arg)
{
    (void)arg;
    const int mode=M.mode;
    if(row<0 || row>=M.count){if(mode!=MENU_TOP)menu_show(MENU_TOP);return;} /* B: a column goes back to the list of columns, the list closes */
    const int v=M.value[row];FootballDraftFilter *f=&D.filter;
    if(mode==MENU_TOP){
        switch(v){
        case ROW_POSITION:menu_show(MENU_POSITION);return;
        case ROW_TYPE:menu_show(MENU_TYPE);return;
        case ROW_GENERATION:menu_show(MENU_GENERATION);return;
        case ROW_RARITY:menu_show(MENU_RARITY);return;
        case ROW_WEATHER:f->weather=(uint8_t)((f->weather+1)%4);break;
        case ROW_PICKED:f->picked=f->picked==FB_DRAFT_PICKED_SHOW?FB_DRAFT_PICKED_HIDE:FB_DRAFT_PICKED_SHOW;break;
        case ROW_AFFORD:f->affordable=!f->affordable;break;
        case ROW_SORT:f->sort=(uint8_t)((f->sort+1)%FB_DRAFT_SORT_COUNT);break;
        case ROW_ORDER:f->descending=!f->descending;break;
        case ROW_RESET:football_draft_filter_reset(f);break;
        default:return; /* Done */
        }
        ui_play_select();rebuild(0,0);D.view_row=0;menu_show(MENU_TOP);return;
    }
    if(v<0){menu_show(MENU_TOP);return;} /* Back */
    /* a toggle in a multiple-choice column; a column with nothing on would show nothing, so the last one stays on */
    if(mode==MENU_POSITION){const uint8_t m=(uint8_t)(f->positions^(1u<<v));if(m)f->positions=m;}
    else if(mode==MENU_TYPE){const uint32_t m=f->types^(1u<<v);if(m)f->types=m;}
    else if(mode==MENU_GENERATION){const uint16_t m=(uint16_t)(f->generations^(1u<<v));if(m)f->generations=m;}
    else if(mode==MENU_RARITY){const uint8_t m=(uint8_t)(f->rarity^(1u<<v));if(m)f->rarity=m;}
    ui_play_select();rebuild(0,0);D.view_row=0;menu_show(mode);
}
static void menu_show(int mode)
{
    M.mode=mode;M.count=0;
    const FootballDraftFilter *f=&D.filter;char label[96];
    if(mode==MENU_TOP){
        const struct{int row;const char *name;unsigned on,all;}multi[]={{ROW_POSITION,"Position",bits(f->positions),FB_POSITION_COUNT},{ROW_TYPE,"Type",bits(f->types),18},{ROW_GENERATION,"Generation",bits(f->generations),9},{ROW_RARITY,"Rarity",bits(f->rarity),4}};
        for(unsigned i=0;i<4;++i){
            if(multi[i].on==multi[i].all)snprintf(label,sizeof label,"%s: all",multi[i].name);else snprintf(label,sizeof label,"%s: %u of %u",multi[i].name,multi[i].on,multi[i].all);
            menu_add(multi[i].row,label);
        }
        snprintf(label,sizeof label,"Weather: %s",football_draft_weather_name(f->weather));menu_add(ROW_WEATHER,label);
        snprintf(label,sizeof label,"Already picked: %s",f->picked==FB_DRAFT_PICKED_SHOW?"Shown":"Hidden");menu_add(ROW_PICKED,label);
        snprintf(label,sizeof label,"Only what the points left pay for: %s",f->affordable?"On":"Off");menu_add(ROW_AFFORD,label);
        snprintf(label,sizeof label,"Sort by: %s",football_draft_sort_name(f->sort));menu_add(ROW_SORT,label);
        snprintf(label,sizeof label,"Order: %s",f->descending?"Descending":"Ascending");menu_add(ROW_ORDER,label);
        menu_add(ROW_RESET,"Reset");menu_add(ROW_DONE,"Done");
    }else if(mode==MENU_POSITION){
        for(int p=0;p<FB_POSITION_COUNT;++p){snprintf(label,sizeof label,"%s %s",(f->positions>>p)&1u?"[x]":"[ ]",position_names[p]);menu_add(p,label);}
        menu_add(-1,"Back");
    }else if(mode==MENU_TYPE){
        for(int t=0;t<18;++t){snprintf(label,sizeof label,"%s %s",(f->types>>t)&1u?"[x]":"[ ]",football_type_name(t));menu_add(t,label);}
        menu_add(-1,"Back");
    }else if(mode==MENU_GENERATION){
        for(int g=0;g<9;++g){snprintf(label,sizeof label,"%s Gen %d",(f->generations>>g)&1u?"[x]":"[ ]",g+1);menu_add(g,label);}
        menu_add(-1,"Back");
    }else{
        for(int r=0;r<4;++r){snprintf(label,sizeof label,"%s %s",(f->rarity>>r)&1u?"[x]":"[ ]",rarity_names[r]);menu_add(r,label);}
        menu_add(-1,"Back");
    }
    ui_push_options(M.option,M.count,true,menu_done,NULL);
}
static FootballDraftResult open_menu(void){menu_show(MENU_TOP);return FD_MENU;}
static FootballDraftResult step_sort(void)
{
    D.filter.sort=(uint8_t)((D.filter.sort+1)%FB_DRAFT_SORT_COUNT);
    rebuild(0,0);D.view_row=0;return FD_MOVED; /* a new order starts at its first species */
}

FootballDraftResult football_draft_input(ui_button button)
{
    const unsigned n=D.shown_count;
    switch(button){
    case BTN_CYCLE_TERA:return open_menu();
    case BTN_CYCLE_NATURE:return step_sort();
    case BTN_STATS:case BTN_CYCLE_ABILITY:return cycle_ability()?FD_MOVED:FD_REFUSED;
    default:break;
    }
    if(!n)return button==BTN_UP || button==BTN_DOWN || button==BTN_LEFT || button==BTN_RIGHT || button==BTN_CYCLE_FORM || button==BTN_CYCLE_SHINY?FD_REFUSED:FD_NONE;
    const unsigned before=D.cursor,col=D.cursor%COLS,last_row=(n-1)/COLS;
    switch(button){
    case BTN_RIGHT:D.cursor=(D.cursor+1)%n;break;
    case BTN_LEFT:D.cursor=(D.cursor+n-1)%n;break;
    case BTN_DOWN:
        if(D.cursor+COLS<n)D.cursor+=COLS;
        else if(D.cursor/COLS<last_row)D.cursor=n-1; /* the last row is short: the last cell */
        else D.cursor=col;                           /* off the bottom: the top, same column */
        break;
    case BTN_UP:
        if(D.cursor>=COLS)D.cursor-=COLS;
        else{unsigned target=last_row*COLS+col;if(target>=n)target=last_row?target-COLS:n-1;D.cursor=target;}
        break;
    case BTN_CYCLE_FORM:D.cursor=D.cursor>=ROWS*COLS?D.cursor-ROWS*COLS:0;break;                     /* L: a page up */
    case BTN_CYCLE_SHINY:D.cursor=D.cursor+ROWS*COLS<n?D.cursor+ROWS*COLS:n-1;break;                /* R: a page down */
    default:return FD_NONE;
    }
    clamp_view();
    return D.cursor!=before?FD_MOVED:FD_REFUSED;
}
static bool inside(float x,float y,float rx,float ry,float rw,float rh){return x>=rx && x<rx+rw && y>=ry && y<ry+rh;}
FootballDraftResult football_draft_touch(float x,float y)
{
    if(!isfinite(x) || !isfinite(y))return FD_NONE;
    if(inside(x,y,FILTER_X,BAND_Y,FILTER_W,BAND_H))return open_menu();
    if(inside(x,y,SORT_X,BAND_Y,SORT_W,BAND_H))return step_sort();
    if(inside(x,y,ABILITY_X,BAND_Y,ABILITY_W,BAND_H))return cycle_ability()?FD_MOVED:FD_REFUSED;
    if(!inside(x,y,GRID_X,GRID_Y,COLS*CELL_W,ROWS*CELL_H))return FD_NONE;
    clamp_view();
    const unsigned col=(unsigned)((x-GRID_X)/CELL_W),row=D.view_row+(unsigned)((y-GRID_Y)/CELL_H),at=row*COLS+col;
    if(at>=D.shown_count)return FD_NONE;
    if(at==D.cursor)return FD_PICK; /* the cell that is already highlighted: take it */
    D.cursor=at;clamp_view();return FD_MOVED;
}
void football_draft_tick(float dt_ms){pxa_tick(dt_ms);}

/* The cost as the game shows costs: whole numbers bare, a fraction trimmed ("3", "2.5", "2.25"). */
static void cost_text(float cost,char *out,size_t size)
{
    snprintf(out,size,"%.2f",cost);
    size_t n=strlen(out);
    while(n>0 && out[n-1]=='0')out[--n]=0;
    if(n>0 && out[n-1]=='.')out[--n]=0;
}
static void button(float x,float w,const char *label,bool enabled)
{
    ui_window(x,BAND_Y,w,BAND_H,WIN_NORMAL);
    football_menu_pixel_center(x+w*.5f,BAND_Y+(BAND_H-8)*.5f,w-8,enabled?0:FM_GREY,label);
}
void football_draft_draw_bottom(const char *note)
{
    char text[96],cost[16];
    /* the band: Filter (n), the sort, the ability of the highlighted species */
    const unsigned active=football_draft_filter_active(&D.filter);
    if(active)snprintf(text,sizeof text,"Filter (%u)",active);else snprintf(text,sizeof text,"Filter");
    button(FILTER_X,FILTER_W,text,true);
    snprintf(text,sizeof text,"Sort: %s%s",football_draft_sort_name(D.filter.sort),D.filter.descending?" (desc)":"");
    button(SORT_X,SORT_W,text,true);
    {
        uint8_t slots[3];uint16_t abilities[3];unsigned pick=0,n=0;const unsigned species=football_draft_species();
        if(species)n=abilities_of(species,slots,abilities,&pick);
        const char *name=n?i18n_ability_name(abilities[pick]):NULL;
        if(n>1)snprintf(text,sizeof text,"%s (%u/%u)",name && name[0]?name:"Ability",pick+1,n);else if(n)snprintf(text,sizeof text,"%s",name && name[0]?name:"Ability");else snprintf(text,sizeof text,"Ability");
        button(ABILITY_X,ABILITY_W,text,n>1);
    }
    /* the grid */
    ui_window(LIST_X,LIST_Y,LIST_W,LIST_H,WIN_NORMAL);
    clamp_view();
    if(!D.shown_count)football_menu_text(TS_WINDOW,FM_PX_BODY,GRID_X+10,GRID_Y+60,LIST_W-30,D.total?"No Pokemon fit the filter.":"No Pokemon can be drafted.");
    const double left=points_left();
    for(unsigned r=0;r<ROWS;++r)for(unsigned c=0;c<COLS;++c){
        const unsigned at=(D.view_row+r)*COLS+c;
        if(at>=D.shown_count)break;
        const unsigned index=D.shown[at];const FootballDraftEntry *e=&D.entry[index];
        const float x=(float)(GRID_X+c*CELL_W),y=(float)(GRID_Y+r*CELL_H);
        const bool picked=D.picked[index],dear=!picked && e->cost>left+1e-6;
        pxa_icon(e->species,x+1,y,1.0f,picked?RR_RGBA(0x60,0x60,0x60,255):dear?RR_RGBA(0xa0,0xa0,0xa0,255):RR_RGBA(255,255,255,255));
        if(e->role){ /* a dot in the corner for what it does to the weather: blue sets or clears a condition, green does something in one */
            rr_rect(x+2,y+2,7,7,RR_RGBA(0x20,0x20,0x20,255));
            rr_rect(x+3,y+3,5,5,e->role>=FB_ROLE_CLEARS?RR_RGBA(76,201,240,255):RR_RGBA(0x78,0xc8,0x50,255));
        }
        if(picked)football_menu_pixel_center(x+CELL_W*.5f,y+30,CELL_W-1,FM_GREEN,"Picked");
        else{cost_text(e->cost,cost,sizeof cost);football_menu_pixel_center(x+CELL_W*.5f,y+30,CELL_W-1,dear?FM_RED:FM_GOLD,cost);}
    }
    if(D.shown_count){ /* the cursor: a white frame round its cell, as in the Pokedex */
        const unsigned row=D.cursor/COLS-D.view_row,col=D.cursor%COLS;
        const float cx=(float)(GRID_X+col*CELL_W),cy=(float)(GRID_Y+row*CELL_H);const rr_color white=RR_RGBA(255,255,255,255);
        rr_rect(cx,cy,CELL_W,2,white);rr_rect(cx,cy+CELL_H-2,CELL_W,2,white);rr_rect(cx,cy,2,CELL_H,white);rr_rect(cx+CELL_W-2,cy,2,CELL_H,white);
    }
    const unsigned rows=(D.shown_count+COLS-1)/COLS;
    if(rows>ROWS){ /* the scroll bar */
        const float bh=(float)(ROWS*CELL_H);float th=bh*ROWS/rows;if(th<8)th=8;
        rr_rect(SCROLL_X,GRID_Y,SCROLL_W,bh,RR_RGBA(0x30,0x30,0x30,200));
        rr_rect(SCROLL_X,GRID_Y+(bh-th)*(float)D.view_row/(float)(rows-ROWS),SCROLL_W,th,RR_RGBA(0xf8,0xf8,0xf8,255));
    }
    /* the footer: the slot being filled and the points, the keys */
    ui_window(FOOT_X,FOOT_Y,FOOT_W,FOOT_H,WIN_NORMAL);
    const unsigned slot=D.roster->count<FB_ROSTER_SIZE?D.roster->count:FB_ROSTER_SIZE-1;
    cost_text((float)(left<0?0:left),cost,sizeof cost);
    snprintf(text,sizeof text,"Pick: %s   Points left: %s of %d   %u shown",football_slot_titles[slot],cost,FB_ROSTER_BUDGET,D.shown_count);
    football_menu_pixel(FOOT_X+8,FOOT_Y+4,FOOT_W-16,0,text);
    if(note && note[0])football_menu_pixel(FOOT_X+8,FOOT_Y+14,FOOT_W-16,FM_RED,note);
    else football_menu_pixel(FOOT_X+8,FOOT_Y+14,FOOT_W-16,FM_GOLD,"A: pick   B: undo   X: filter   Y: sort");
    football_menu_pixel(FOOT_X+8,FOOT_Y+24,FOOT_W-16,FM_GREY,"SELECT: ability   L / R: page   START: menu");
}

/* ---- the top screen ---- */
enum { RIGHT_X=168,RIGHT_Y=40,RIGHT_W=222,RIGHT_H=150,TIP_X=10,TIP_Y=196,TIP_W=380,TIP_H=32 };
static void attribute_row(float x0,float y,const char *label,unsigned value)
{
    football_menu_pixel(x0,y,22,0,label);
    football_menu_bar(x0+22,y+1,46,6,value,100);
    char text[8];snprintf(text,sizeof text,"%u",value);
    football_menu_pixel_right(x0+98,y,24,0,text);
}
/* The effects of the conditions on one species, the biggest first (a Pokemon the weather does little to shows the few that matter). */
static unsigned weight(const FootballDraftEffect *e){unsigned s=0;for(unsigned i=0;i<8;++i)s+=(unsigned)abs(e->delta[i]);return s;}
static void effect_line(float x,float y,float max_w,const FootballDraftEffect *e)
{
    float used=football_menu_pixel(x,y,max_w,FM_GOLD,football_weather_draft_effect_name(e))+8;
    FootballDraftDelta piece[8];const unsigned n=football_weather_draft_deltas(e,piece);
    for(unsigned i=0;i<n;++i){
        if(used+football_menu_pixel_width(piece[i].text)>max_w)break; /* what does not fit is left out, not cut */
        used+=football_menu_pixel(x+used,y,max_w-used,piece[i].sign>0?FM_GREEN:FM_RED,piece[i].text)+8;
    }
}
void football_draft_draw_top(void)
{
    const unsigned id=football_draft_species();
    football_menu_panel(RIGHT_X,RIGHT_Y,RIGHT_W,RIGHT_H);
    football_menu_panel(TIP_X,TIP_Y,TIP_W,TIP_H);
    if(!id){
        football_menu_text(TS_WINDOW,FM_PX_BODY,RIGHT_X+16,RIGHT_Y+14,RIGHT_W-32,"Nothing to show.");
        football_menu_pixel_wrap(TIP_X+10,TIP_Y+6,TIP_W-20,2,0,D.total?"No Pokemon fit the filter. Press X to change it.":"Nothing to draft.");
        return;
    }
    const FootballDraftEntry *e=&D.entry[D.shown[D.cursor]];FootballPlayer p;
    if(!player_of(id,&p))return;
    football_menu_text_center(TS_WINDOW,FM_PX_BODY,85,160,138,e->name);
    /* types and cost */
    pxa_type(p.primary_type,RIGHT_X+8,RIGHT_Y+6);
    if(p.secondary_type>=0 && p.secondary_type!=p.primary_type)pxa_type(p.secondary_type,RIGHT_X+46,RIGHT_Y+6);
    char text[96],cost[16];cost_text(e->cost,cost,sizeof cost);
    football_menu_text_right(TS_SUMMARY_GOLD,FM_PX_BODY,RIGHT_X+RIGHT_W-8,RIGHT_Y+4,60,cost);
    /* where it plays best, and what its type does to that */
    snprintf(text,sizeof text,"Best at %s",position_names[p.position<FB_POSITION_COUNT?p.position:0]);
    football_menu_pixel(RIGHT_X+8,RIGHT_Y+25,130,0,text);
    const float scalar=football_stats_type_scalar(&p,p.position);const int percent=(int)lroundf((scalar-1.0f)*100.0f);
    if(percent){snprintf(text,sizeof text,"Type %+d%% as %s",percent,football_position_label(p.position));football_menu_pixel_right(RIGHT_X+RIGHT_W-8,RIGHT_Y+25,80,percent>0?FM_GREEN:FM_RED,text);}
    /* the ability it will be drafted with */
    uint8_t slots[3];uint16_t abilities[3];unsigned pick=0;const unsigned n=abilities_of(id,slots,abilities,&pick);
    FootballWeatherNote note={0};unsigned shown_ability=0,passive=0;
    if(n){
        const char *name=i18n_ability_name(abilities[pick]);
        if(n>1)snprintf(text,sizeof text,"Ability: %s (%u/%u)",name && name[0]?name:"?",pick+1,n);else snprintf(text,sizeof text,"Ability: %s",name && name[0]?name:"?");
        football_menu_pixel(RIGHT_X+8,RIGHT_Y+36,RIGHT_W-16,football_weather_ability_role(abilities[pick],NULL,0,NULL,0)>=FB_ROLE_CLEARS?FM_GREEN:0,text);
        shown_ability=abilities[pick];
        if(football_roster_passive_on(D.profile,id))passive=football_weather_form_passive(id,0);
        football_weather_draft_note(id,slots[pick],football_roster_passive_on(D.profile,id),&note);
    }
    /* the attributes as it would be drafted */
    static const char *const labels[8]={"SPD","AGI","STR","TAK","STA","THP","THA","CTH"};
    const FootballAttributes *a=&e->attributes;const unsigned values[8]={a->spd,a->agi,a->str,a->tak,a->sta,a->thp,a->tha,a->cth};
    for(unsigned i=0;i<8;++i)attribute_row(RIGHT_X+8+(i/4)*108,(float)(RIGHT_Y+52+(i%4)*10),labels[i],values[i]);
    /* what weather and terrain do to it: the typing's boosts and losses, and its ability's */
    FootballDraftEffect effects[FB_DRAFT_EFFECT_MAX];
    const unsigned count=football_weather_draft_effects(a,p.primary_type,p.secondary_type,shown_ability,passive,effects);
    for(unsigned i=1;i<count;++i){FootballDraftEffect t=effects[i];unsigned k=i;while(k>0 && weight(&effects[k-1])<weight(&t)){effects[k]=effects[k-1];--k;}effects[k]=t;}
    const float ey=(float)(RIGHT_Y+94);
    if(!count){football_menu_pixel(RIGHT_X+8,ey,RIGHT_W-16,FM_GREY,"Weather and terrain do not change its attributes.");}
    else{
        football_menu_pixel(RIGHT_X+8,ey,RIGHT_W-16,FM_GREY,"On the field:");
        const unsigned lines=count<=4?count:3;
        for(unsigned i=0;i<lines;++i)effect_line(RIGHT_X+8,ey+11+i*10,RIGHT_W-16,&effects[i]);
        if(count>lines){snprintf(text,sizeof text,"+%u more conditions",count-lines);football_menu_pixel(RIGHT_X+8,ey+11+lines*10,RIGHT_W-16,FM_GREY,text);}
    }
    /* the tip bar: what the ability brings to the weather, for this Pokemon and for what it evolves into */
    snprintf(text,sizeof text,"Choose who plays %s. It costs %s %s.",football_slot_titles[D.roster->count<FB_ROSTER_SIZE?D.roster->count:FB_ROSTER_SIZE-1],cost,!strcmp(cost,"1")?"point":"points");
    char tip[200];snprintf(tip,sizeof tip,"%s",text);
    if(n && (note.now || note.later)){
        char phrase[48],later[48];football_weather_ability_role(note.now_ability,phrase,sizeof phrase,NULL,0);football_weather_ability_role(note.later_ability,later,sizeof later,NULL,0);
        const char *ability=i18n_ability_name(note.now_ability),*after=i18n_ability_name(note.later_ability);
        const char *once_now=note.now==FB_ROLE_USES?"":", once a game",*once_later=note.later==FB_ROLE_USES?"":", once a game";
        const char *passive_now=note.now_passive?"Passive ":"",*passive_later=note.later_passive?"passive ":"";
        const char *later_name=species_name(note.later_species);
        if(note.now && note.later>note.now)snprintf(tip,sizeof tip,"%s%.14s: %.26s%s. As %.14s (%s%.14s): %.26s%s.",passive_now,ability?ability:"",phrase,once_now,
            later_name,passive_later,after?after:"",later,once_later);
        else if(note.now)snprintf(tip,sizeof tip,"%s%.18s: %.40s%s.",passive_now,ability?ability:"",phrase,once_now);
        else snprintf(tip,sizeof tip,"As %.14s (%s%.14s): %.40s%s.",later_name,passive_later,after?after:"",later,once_later);
    }
    football_menu_pixel_wrap(TIP_X+10,TIP_Y+6,TIP_W-20,2,0,tip);
}

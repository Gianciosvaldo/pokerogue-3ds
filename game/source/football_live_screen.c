#include "football_screen.h"
#include "bgm.h"
#include "football_career.h"
#include "football_live_art.h"
#include "football_menu.h"
#include "football_sound.h"
#include "football_crowd.h"
#include "football_shop_render.h"
#include "football_weather.h"
#include "football_weather_draft.h"
#include "gm_item_ui.h"
#include "i18n.h"
#include "mui.h"
#include "gc/data.h"
#include "save.h"
#include "trainer_art.h"
#include "ui.h"
#include "ui_widgets.h"
#include <3ds.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
/* The classic party and its queues remain six-wide. One scratch run bridges
 * one football member at a time to existing EXP/evolution/item logic. */
static struct {
    FootballCareer career;
    football_screen_args args;
    FootballRenderer renderer;
    FootballCamera camera;
    FootballShopView shop;
    const char *stone2_name;const rr_frame *stone2_icon; /* the second mega stone offer (offer 3), drawn like the first */
    const rr_frame *vitamin_icons[FB_SHOP_FIXED]; /* the icon of each vitamin offer (the Carbos, Protein, HP Up, Iron, Calcium and Zinc rows), NULL when the pack lacks it */
    const rr_frame *evo_icons[FB_SHOP_EVO_MAX]; /* the item icon of each evolution offer, NULL when the pack lacks it */
    FootballPlayer evo_player;unsigned evo_key;bool evo_after; /* the evolved player the highlighted evolution offer would make */
    gc_run *scratch;
    uint16_t catalog[PR_SPECIES_COUNT];unsigned catalog_count,cursor,member,play_page,preview,preview_after,ms;
    unsigned draft_for;uint8_t draft_slot_pick; /* the draft: the ability slot the player has cycled to, and for which species (0 none: the first ability the profile allows) */
    unsigned field_note,field_ms;char field_text[96];unsigned flash_ms;bool zapped; /* the lightning's flash (flash_ms left) and whether this play's strike has been shown */ /* the summon message being told before the snap (field_ms left to show; 0 none) and its text */
    unsigned achv_ms;int achv_id; /* the football achievement being told in the header (achv_id -1 none), for achv_ms more milliseconds */
    int asset_offense;bool editing,save_bad,save_failed,leaving,ignore_keys;
    unsigned held; /* the lineup screen: while editing is set, the position whose Pokemon was picked up (it moves only when A is pressed on another position) */
    float old_speed,remainder;
    unsigned pending;int receiver;
    uint64_t checkpoint;
    FootballCareerPhase old_phase;
    FootballSoundWatch sound;bool sound_armed; /* the match sounds: armed while a match is being watched */
    uint32_t audio_rng; /* varies the pitch of the crowd; never the match's own random numbers */
    FootballCrowd crowd;int loop[FB_CROWD_LAYERS];float loop_volume[FB_CROWD_LAYERS];bool crowd_on,crowd_tried; /* the stadium's looping beds: the model, the voices it drives and the volume each was last given */
} L;
static void achv_toast_step(unsigned ms);
static unsigned char checkpoint_bytes[FB_CAREER_SAVE_MAX];
static ui_screen live_screen;
/* Where the field map and the receiver buttons sit on the bottom screen during a live play (the touch handler reads the same numbers). */
enum { MAP_X=10,MAP_Y=76,TARGET_X=4,TARGET_Y=68,TARGET_W=100,TARGET_H=62,TARGET_PITCH_X=106,TARGET_PITCH_Y=68 };
bool football_legacy_screen_open(const football_screen_args *args);
static const char *name(unsigned species)
{
    for(unsigned i=0;i<PR_SPECIES_COUNT;++i)if(pr_species_table[i].id==species)return pr_species_table[i].name;
    return "Pokemon";
}
const char *football_live_art_species(unsigned species){return name(species);}
unsigned football_live_art_candy_milli(const FootballCareer *career,unsigned member,unsigned points){return football_candy_milli(career,member,points);}
/* The classic game's evolution items, common and rare (ids above 50), as the reward screens name and draw them. */
static const gm_item_ui *evo_item(unsigned item){return gm_item_ui_find(item>50?"RARE_EVOLUTION_ITEM":"EVOLUTION_ITEM",(int)item);}
static const char *evo_item_name(unsigned item){const gm_item_ui *u=evo_item(item);return u && u->name?u->name:"Evolution item";}
/* The evolution offer under the cursor in the shop, or -1. */
static int evo_cursor(void)
{
    const FootballCareer *c=&L.career;
    return c->phase==FB_CAREER_SHOP && L.cursor>=FB_SHOP_FIXED && L.cursor<FB_SHOP_FIXED+c->evo_count?(int)(L.cursor-FB_SHOP_FIXED):-1;
}
/* The shop lists the vitamins together, then the two Mega Stones, then the evolution items (lorenzo 2026-11-15: "all stat boosting items should be
 * grouped together"). A row is not its offer's number (football_career.h keeps those so that checkpoints and tests do not move): the cursor
 * is a row, and this gives the offer on it (an evolution row is its own offer). */
static unsigned shop_offer(unsigned row){static const uint8_t order[FB_SHOP_FIXED]={4,1,5,6,7,0,2,3};return row<FB_SHOP_FIXED?order[row]:row;}
static unsigned cursor_offer(void){return shop_offer(L.cursor);}
/* What the highlighted evolution offer would make of its member: worked out when the cursor or the offer changes, because it runs the evolution. */
static void evo_refresh(void)
{
    FootballCareer *c=&L.career;int index=evo_cursor();unsigned key=0;
    if(index>=0)key=1u+(unsigned)index+16u*c->evo[index].state+256u*(unsigned)c->roster.mon[c->evo[index].member].b.species;
    if(key==L.evo_key)return;
    L.evo_key=key;L.evo_after=index>=0 && c->evo[index].state==FB_EVO_OFFER && football_career_evo_preview(c,(unsigned)index,&L.evo_player);
}
static uint64_t token(void)
{
    const FootballCareer *c=&L.career;uint64_t hash=1469598103934665603ull;
    hash=(hash^c->phase)*1099511628211ull;hash=(hash^c->round)*1099511628211ull;hash=(hash^c->wallet)*1099511628211ull;hash=(hash^c->live.snaps)*1099511628211ull;hash=(hash^(unsigned)(c->mega+1))*1099511628211ull;
    for(unsigned i=0;i<22;++i)hash=(hash^c->roster.lineup[i])*1099511628211ull;
    for(unsigned i=0;i<FB_SHOP_FIXED;++i){hash=(hash^c->sold[i])*1099511628211ull;hash=(hash^c->bought[i])*1099511628211ull;}
    for(unsigned i=0;i<c->evo_count;++i)hash=(hash^c->evo[i].state)*1099511628211ull;
    return hash;
}
static bool save_checkpoint(void)
{
    if(!L.args.persistence)return true;
    if(L.save_bad || !football_career_save_ready(&L.career))return false;
    size_t n=football_career_save(&L.career,checkpoint_bytes,sizeof checkpoint_bytes);
    if(!n || save_write("football_live",checkpoint_bytes,n)!=SAVE_OK)return false;
    football_career_flush_candy(&L.career); /* the candy earned up to this checkpoint goes to the profile with it, never before */
    football_career_flush_vouchers(&L.career); /* ... and so do the egg vouchers of the wins it records */
    football_career_flush_achievements(&L.career); /* ... and the football achievements those wins make (with their rewards) */
    if(L.args.save_profile && !L.args.save_profile(L.args.arg))return false;
    L.checkpoint=token();L.save_failed=false;return true;
}
static int load_checkpoint(void)
{
    const char *paths[]={SAVE_DIR "/football_live.sav",SAVE_DIR "/football_live.sav.bak"};
    for(unsigned i=0;i<2;++i){struct stat st;if(!stat(paths[i],&st)){if(st.st_size<0 || (uint64_t)st.st_size>FB_CAREER_SAVE_MAX+12u)return -1;}else if(errno!=ENOENT)return -1;}
    char *bytes=NULL;size_t size=0;bool backup=false;save_result status=save_read("football_live",&bytes,&size,&backup);
    if(status==SAVE_NOT_FOUND)return 0;
    if(status!=SAVE_OK)return -1;
    bool ok=football_career_load(&L.career,L.scratch,L.args.profile,bytes,size);free(bytes);
    return ok?1:-1;
}
/* The stadium's three looping beds play while a match is on (football_crowd.h): the model runs on the screen's own clock and hands each layer's volume to a looping voice.
 * A pack built before them has none of the three, and then there is no crowd bed (the reactions still play); a bed that cannot start (no free voice) takes the others with it. */
static void crowd_stop_now(void)
{
    if(!L.crowd_on)return;
    for(unsigned i=0;i<FB_CROWD_LAYERS;++i)if(L.loop[i]>=0)ui_loop_stop(L.loop[i]);
    L.crowd_on=false;
}
static void crowd_begin(void)
{
    crowd_stop_now();
    for(unsigned i=0;i<FB_CROWD_LAYERS;++i)if(ui_sound_seconds(football_crowd_key(i))<=0)return;
    football_crowd_start(&L.crowd);
    for(unsigned i=0;i<FB_CROWD_LAYERS;++i){
        L.loop_volume[i]=0;L.loop[i]=ui_loop_start(football_crowd_key(i),0);
        if(L.loop[i]<0){for(unsigned j=0;j<i;++j)ui_loop_stop(L.loop[j]);return;}
    }
    L.crowd_on=true;
}
/* One frame of the beds: dt in milliseconds; paused is the pause menu being up (the stadium goes distant). The match ending, or the screen being left, fades them out. */
static void crowd_frame(float dt,bool paused)
{
    if(!L.crowd_on)return;
    const FootballCareer *c=&L.career;
    bool playing=c->phase==FB_CAREER_MATCH && !L.leaving;
    if(playing)football_crowd_situation(&L.crowd,&c->live);else football_crowd_stop(&L.crowd);
    football_crowd_muffle(&L.crowd,paused);
    football_crowd_step(&L.crowd,dt/1000.0);
    if(football_crowd_done(&L.crowd)){crowd_stop_now();return;}
    for(unsigned i=0;i<FB_CROWD_LAYERS;++i){ /* a voice's volume is changed when the level has moved a hair, not on every frame */
        float v=L.crowd.volume[i];
        if(fabsf(v-L.loop_volume[i])>0.004f || ((v==0)!=(L.loop_volume[i]==0))){ui_loop_volume(L.loop[i],v);L.loop_volume[i]=v;}
    }
}
static void leave(ui_screen *s)
{
    (void)s;crowd_stop_now();C3D_FrameSync();football_render_free(&L.renderer);free(L.scratch);L.scratch=NULL;ui_set_game_speed(L.old_speed);
}
static void exit_game(void){L.leaving=true;if(L.args.on_exit)L.args.on_exit(L.args.arg);}
/* Removes the live playoff's checkpoint files; false when one could not be removed. */
static bool clear_checkpoint(void)
{
    const char *paths[]={SAVE_DIR "/football_live.sav",SAVE_DIR "/football_live.sav.bak",SAVE_DIR "/football_live.sav.tmp"};
    bool ok=true;
    for(unsigned i=0;i<3;++i)if(remove(paths[i]) && errno!=ENOENT)ok=false;
    return ok;
}
static void delete_done(int selected,void *arg)
{
    (void)arg;if(selected!=1)return;
    if(!clear_checkpoint()){L.save_failed=true;return;}
    exit_game();
}
/* Leaving the end screen: the playoff is over, so its checkpoint goes and the next visit to Football starts a new draft by itself. The
 * checkpoint is written once more first when it is behind (the last match's candy and vouchers reach the profile with it); if that fails
 * the player stays here with the notice. A checkpoint that cannot be removed is harmless: a finished one is discarded when it is loaded. */
static void leave_playoff(void)
{
    if(L.args.persistence && !L.save_bad){
        if((L.save_failed || L.checkpoint!=token()) && !save_checkpoint()){L.save_failed=true;return;}
        clear_checkpoint();
    }
    exit_game();
}
/* Whether the finished playoff's own checkpoint is the one on disk. */
static bool end_checkpoint_saved(void)
{
    return L.args.persistence && !L.save_bad && L.career.phase==FB_CAREER_END && !L.save_failed && L.checkpoint==token();
}
/* A football sound: lorenzo's own when the pack has it (sd-builder/extra-audio/se/football/, packed by the SD builder), else the upstream sound it
 * replaced, so a card built before them still clicks as it did. */
static void sound(FootballSound s)
{
    const char *key=football_sound_key(s),*old=football_sound_fallback_key(s);
    if(key && old && ui_sound_seconds(key)<=0){ui_play_sound(old);return;} /* a card built before: the sound it had, as it was */
    /* The table says how loud (his crowd sits under the effects) and how far the pitch may wander (he never plays one reaction twice the same). */
    L.audio_rng=L.audio_rng*1664525u+1013904223u;
    ui_play_sound_ex(key,football_sound_volume(s),football_sound_rate(s,(float)(L.audio_rng>>8)/16777216.0f));
}
static void pause_done(int selected,void *arg)
{
    (void)arg;L.ignore_keys=true;
    if(selected==0 || selected==-2)sound(FB_SND_UI_RESUME); /* Resume, or B */
    if(selected==1){
        if(L.career.phase==FB_CAREER_END){leave_playoff();return;}
        if(football_career_save_ready(&L.career)){if(!save_checkpoint()){L.save_failed=true;return;}}exit_game();
    }
    if(selected==2){football_screen_args args=L.args;/* Old six-player saves are preserved and remain explicitly accessible. */
        crowd_stop_now();L.crowd_tried=false; /* the beds end with this screen's match; if it is left on the stack, they start again when it is back */
        ui_set_game_speed(L.old_speed);
        if(!football_legacy_screen_open(&args))L.save_failed=true;
        ui_set_game_speed(1);
    }
    if(selected==3){static const char *const options[]={"Keep live playoff","Delete live playoff checkpoint"};ui_push_options(options,2,true,delete_done,NULL);}
    if(selected==4){if(end_checkpoint_saved())clear_checkpoint();exit_game();} /* a finished playoff is not left behind to be resumed */
}
static void pause_menu(void)
{
    L.pending=0;L.receiver=-1;
    static const char *const options[]={"Resume live playoff","Return (save at safe checkpoint)","Open legacy six-player playoff","Delete live playoff save","Return without saving latest changes"};
    sound(FB_SND_UI_PAUSE);
    ui_push_options(options,5,true,pause_done,NULL);
}
static FootballWeatherNote draft_notes[PR_SPECIES_COUNT];static uint8_t draft_noted[PR_SPECIES_COUNT]; /* the list's notes on the species, see draft_note */
static void catalog(void)
{
    memset(draft_noted,0,sizeof draft_noted);
    for(int i=0;i<gc_starter_cost_count && L.catalog_count<PR_SPECIES_COUNT;++i){
        unsigned id=gc_starter_costs[i].id;const pr_species *sp=NULL;for(unsigned j=0;j<PR_SPECIES_COUNT;++j)if(pr_species_table[j].id==id)sp=&pr_species_table[j];
        gc_starter starter;
        if(!sp || sp->prevolution>0 || !football_roster_starter(L.args.profile,id,&starter))continue;
        unsigned n=L.catalog_count++;L.catalog[n]=(uint16_t)id;
        while(n>0 && gc_starter_value(L.args.profile,L.catalog[n])<gc_starter_value(L.args.profile,L.catalog[n-1])){uint16_t t=L.catalog[n];L.catalog[n]=L.catalog[n-1];L.catalog[n-1]=t;--n;}
    }
}
/* The player a catalog species would make, from its base form: the stats and the position it is best at, shown while it is picked. */
static bool draft_player(unsigned species,FootballPlayer *out)
{
    for(unsigned j=0;j<PR_FORM_COUNT;++j)if(pr_forms[j].species==species && pr_forms[j].form_index==0)return football_stats_generate(out,0,&pr_forms[j],&L.career.roster.maxima);
    return false;
}
/* The slot the next pick fills. */
static unsigned draft_slot(void){return L.career.roster.count<22?L.career.roster.count:21;}
/* The abilities the highlighted species can be drafted with and which one is picked: the one the player has cycled to, else the first. */
static unsigned draft_abilities(unsigned species,uint8_t slots[3],uint16_t abilities[3],unsigned *pick)
{
    const unsigned n=football_draft_abilities(L.args.profile,species,slots,abilities);
    unsigned at=0;
    if(L.draft_for==species)for(unsigned i=0;i<n;++i)if(slots[i]==L.draft_slot_pick)at=i;
    if(pick)*pick=at;
    return n;
}
/* The starter the draft makes of a species: with the ability picked for it. */
static bool draft_starter(unsigned species,gc_starter *out)
{
    uint8_t slots[3];uint16_t abilities[3];unsigned pick;
    if(!draft_abilities(species,slots,abilities,&pick))return football_roster_starter(L.args.profile,species,out);
    return football_roster_starter_slot(L.args.profile,species,slots[pick],out);
}
/* SELECT or a tap on the footer: the next ability this species can be drafted with. */
static bool draft_cycle(void)
{
    uint8_t slots[3];uint16_t abilities[3];unsigned pick;
    if(!L.catalog_count)return false;
    const unsigned species=L.catalog[L.cursor%L.catalog_count],n=draft_abilities(species,slots,abilities,&pick);
    if(n<2)return false;
    L.draft_for=species;L.draft_slot_pick=slots[(pick+1)%n];
    return true;
}
/* What the list says of a species and the forms it evolves into, worked out once per species: the strongest of what it brings now and what a later form does. */
static const FootballWeatherNote *draft_note(unsigned index)
{
    if(index>=PR_SPECIES_COUNT || index>=L.catalog_count){static const FootballWeatherNote none;return &none;}
    if(!draft_noted[index]){football_weather_draft_summary(L.args.profile,L.catalog[index],&draft_notes[index]);draft_noted[index]=1;}
    return &draft_notes[index];
}
/* The mark a list row carries: "[Rain]" a Pokemon that sets it, "(Rain)" one that does something in it, "later" for what a form it evolves into brings; empty for nothing. */
static void draft_mark(const FootballWeatherNote *note,char *out,size_t size)
{
    char tag[16]="";out[0]=0;
    const bool later=note->later>note->now;
    const unsigned role=later?note->later:note->now;
    if(!role)return;
    football_weather_ability_role(later?note->later_ability:note->now_ability,NULL,0,tag,sizeof tag);
    snprintf(out,size,role==FB_ROLE_USES?"(%s%s)":"[%s%s]",tag,later?" later":"");
}
static unsigned top_species(void);
static unsigned top_after(void);
static void preview(void)
{
    unsigned id=top_species(),after=top_after();
    if(!id || (id==L.preview && after==L.preview_after))return;
    C3D_FrameSync();football_render_clear_sprites(&L.renderer);menu_mon mon={.species=(uint16_t)id,.gender=-1};football_render_load_front(&L.renderer,0,&mon);
    if(after){menu_mon next={.species=(uint16_t)after,.form=L.evo_player.form_index,.gender=-1};football_render_load_front(&L.renderer,1,&next);}
    L.preview=id;L.preview_after=after;L.asset_offense=-1;
}
static void assets(void)
{
    FootballLive *m=&L.career.live;if(L.asset_offense==m->snap_offense)return;
    C3D_FrameSync();football_render_clear_sprites(&L.renderer);
    for(unsigned i=0;i<22;++i){const FootballLiveActor *a=&m->actors[i];unsigned member=a->roster;
        /* Opponent uses existing front sprites too, with a distinct 22-member pool. */
        const gc_mon *source=&L.career.roster.mon[member];menu_mon mon={.species=source->b.species,.form=source->b.form,.gender=source->b.gender,.shiny=source->b.shiny,.variant=source->variant};
        if(!a->home){mon.species=m->away_species[member];mon.form=m->away_form[member];mon.gender=-1;mon.shiny=false;mon.variant=0;}
        if(a->home && (int)member==L.career.mega && L.career.roster.mega_item[member]){
            gc_run *scratch=L.scratch;gc_football_new(scratch,NULL,"mega-art",L.career.seed);scratch->party[0]=*source;scratch->n_party=1;
            const pr_form *f=gc_football_mega_form(scratch,0,L.career.roster.mega_item[member]);if(f)mon.form=f->form_index;
        }
        football_render_load_compact(&L.renderer,i,&mon);
    }
    L.asset_offense=m->snap_offense;L.preview=L.preview_after=0;
}
static void shop_assets(void)
{
    FootballSeason season={.phase=FB_SEASON_SHOP,.shop_count=3};
    season.shop[0]=(FootballShopOffer){.item=FB_ITEM_CARBOS,.classic_arg=STAT_SPD};
    season.shop[1]=(FootballShopOffer){.item=FB_ITEM_PROTEIN,.classic_arg=STAT_ATK};
    season.shop[2]=(FootballShopOffer){.item=FB_ITEM_MEGA_STONE,.classic_arg=(int16_t)L.career.stone_item};
    football_shop_prepare(&L.shop,&season);
    L.stone2_name=NULL;L.stone2_icon=NULL;
    /* The vitamins' icons, one lookup each: Carbos and Protein come from the offers above, the other four are looked up the same way. */
    {
        static const int stats[FB_SHOP_FIXED]={STAT_SPD,STAT_ATK,-1,-1,STAT_HP,STAT_DEF,STAT_SPATK,STAT_SPDEF};
        for(unsigned i=0;i<FB_SHOP_FIXED;++i){
            const gm_item_ui *u=stats[i]>=0?gm_item_ui_find("BASE_STAT_BOOSTER",stats[i]):NULL;
            L.vitamin_icons[i]=u && u->icon?mui_frame("items",u->icon):NULL;
        }
    }
    if(L.career.stone2_target>=0){
        const FootballShopOffer second={.item=FB_ITEM_MEGA_STONE,.classic_arg=(int16_t)L.career.stone2_item};
        const char *key=football_shop_asset_key(&second);const gm_item_ui *u=gm_item_ui_find(key,second.classic_arg);
        if(!u)u=gm_item_ui_find(key,-1);
        if(u){L.stone2_name=u->name;L.stone2_icon=u->icon?mui_frame("items",u->icon):NULL;}
    }
    for(unsigned i=0;i<FB_SHOP_EVO_MAX;++i){
        const gm_item_ui *u=i<L.career.evo_count?evo_item(L.career.evo[i].item):NULL;
        L.evo_icons[i]=u && u->icon?mui_frame("items",u->icon):NULL;
    }
}
/* Four cards per page; the final offensive page is special teams. */
static unsigned offensive_pages(void){return (FB_PLAY_COUNT+3)/4;}
/* The Field page (weather and terrain): the playcall's last page lists what the human's Pokemon can set off with this play and shows what is in
 * force. It exists only when there is something to use or to read, and never on the try after a touchdown. */
static bool field_wanted(void)
{
    const FootballLive *m=&L.career.live;
    if(m->phase!=FB_LIVE_CALL || (m->rules.offense==FB_HOME && m->conversion==1))return false;
    FootballFieldOption o[22];
    return m->field.weather || m->field.terrain || football_weather_options(m,FB_HOME,o)>0;
}
static unsigned field_options(FootballFieldOption o[22]){return football_weather_options(&L.career.live,FB_HOME,o);}
static unsigned pages(void)
{
    const FootballLive *m=&L.career.live;const unsigned field=field_wanted()?1:0;
    if(m->rules.offense!=FB_HOME)return (FB_DEF_COUNT+3)/4+field;
    if(m->conversion==1)return 1;
    return offensive_pages()+(m->conversion?0:1)+field;
}
static bool special_page(void){return L.career.live.rules.offense==FB_HOME&&!L.career.live.conversion&&L.play_page==offensive_pages();}
static bool field_page(void){return field_wanted() && L.play_page==pages()-1;}
static unsigned option_count(void)
{
    switch(L.career.phase){
    case FB_CAREER_DRAFT:return L.catalog_count;
    case FB_CAREER_LINEUP:return 22;
    case FB_CAREER_EVOLVE:return L.career.evolution_count+1;
    case FB_CAREER_SHOP:return FB_SHOP_FIXED+L.career.evo_count+1;
    case FB_CAREER_MATCH:{
        L.play_page%=pages();const FootballLive *m=&L.career.live;
        if(field_page()){FootballFieldOption o[22];const unsigned n=field_options(o)?field_options(o):1;if(L.cursor>=n)L.cursor=0;return n;}
        if(m->rules.offense==FB_HOME&&(m->conversion==1||special_page())){if(L.cursor>=2)L.cursor=0;return 2;}
        unsigned count=m->rules.offense==FB_HOME?FB_PLAY_COUNT:FB_DEF_COUNT;
        unsigned remaining=count-L.play_page*4,visible=remaining<4?remaining:4;if(L.cursor>=visible)L.cursor=0;return visible;
    }
    default:return 1;
    }
}
static void cycle_mega(int direction)
{
    for(unsigned n=0;n<23;++n){L.career.mega+=direction;if(L.career.mega>21)L.career.mega=-1;if(L.career.mega< -1)L.career.mega=21;
        if(L.career.mega==-1 || L.career.roster.mega_item[L.career.mega])break;}
}
/* What a summoner did, in the words of its message ("Pelipper summoned the rain"). A weather that nothing overrides says so. */
static const char *field_phrase(const FootballLive *m,const FootballFieldNote *n)
{
    FootballFieldOption o={0};const bool locked=football_weather_summoner(m,n->side&1,n->member%22,&o) && o.locked;
    if(n->action==FB_FIELD_CLEAR_WEATHER)return "cleared the weather";
    if(n->action==FB_FIELD_SET_TERRAIN){
        switch(n->value){
        case FB_TERRAIN_ELECTRIC:return "charged the field with electricity";
        case FB_TERRAIN_GRASSY:return "grew grass over the field";
        case FB_TERRAIN_MISTY:return "wrapped the field in mist";
        case FB_TERRAIN_PSYCHIC:return "made the field strange";
        default:return "changed the field";
        }
    }
    switch(n->value){
    case FB_WEATHER_SUN:return locked?"made the sunlight extremely harsh":"turned the sunlight harsh";
    case FB_WEATHER_RAIN:return locked?"called down a heavy rain":"summoned the rain";
    case FB_WEATHER_SAND:return "whipped up a sandstorm";
    case FB_WEATHER_SNOW:return "summoned the snow";
    case FB_WEATHER_WINDS:return "called mysterious strong winds";
    default:return "changed the weather";
    }
}
/* The summon messages play one after another before the snap, the snap waiting for them: the call has been made, the field has changed (the
 * rules are in the engine) and the screen tells it. A or a tap goes on to the next, B takes the call back. */
enum { FIELD_NOTE_MS=1600,FLASH_MS=500 }; /* a summon message, and the lightning's flash */
static void field_say(unsigned i)
{
    const FootballLive *m=&L.career.live;const FootballFieldNote *n=&m->field.note[i%FB_FIELD_NOTES];
    const unsigned species=n->side==FB_HOME?L.career.roster.mon[n->member%22].b.species:m->away_species[n->member%22];
    snprintf(L.field_text,sizeof L.field_text,"%s%s %s",n->side==FB_HOME?"":"Opposing ",name(species),field_phrase(m,n));
    L.field_note=i;L.field_ms=FIELD_NOTE_MS;
}
static void announce_begin(void)
{
    const FootballLive *m=&L.career.live;
    L.field_note=0;L.field_ms=0;L.field_text[0]=0;
    if(m->phase==FB_LIVE_SET && m->field.notes)field_say(0);
}
/* True while a message holds the snap (the match does not advance this frame); `controls` is what the player did, which the message answers. */
static bool field_step(unsigned ms,FootballLiveInput *controls)
{
    FootballLive *m=&L.career.live;
    if(!L.field_ms)return false;
    if(L.career.phase!=FB_CAREER_MATCH || m->phase!=FB_LIVE_SET){L.field_ms=0;return false;}
    const bool undo=(controls->pressed&FB_LIVE_UNDO)!=0,skip=(controls->pressed&FB_LIVE_ACTION)!=0;
    controls->pressed=0;controls->receiver=-1;
    if(undo && football_live_undo(m)){L.field_ms=0;return false;} /* back to the playcall, the summon still armed */
    if(skip || ms>=L.field_ms){
        if(L.field_note+1<m->field.notes)field_say(L.field_note+1);else L.field_ms=0;
        return L.field_ms>0;
    }
    L.field_ms-=ms;return true;
}
/* A on a row of the Field page: arm that Pokemon's ability for the coming play, or take it back if it is the one armed (one a play: arming another
 * replaces it). */
static bool field_use(void)
{
    FootballLive *m=&L.career.live;FootballFieldOption o[22];const unsigned n=field_options(o);
    if(L.cursor>=n)return false;
    const unsigned member=o[L.cursor].member;
    return football_weather_choose(m,FB_HOME,m->field.pending[FB_HOME]==member+1u?-1:(int)member);
}
static bool choose_current(void)
{
    FootballCareer *c=&L.career;
    switch(c->phase){
    case FB_CAREER_DRAFT:{gc_starter s;const char *why=NULL;
        if(!L.catalog_count || !draft_starter(L.catalog[L.cursor],&s))return false;
        /* Picks fill the slots in order (QB, RB, WR1 ...) and lineup[] starts as the identity, so each pick is already in its position. */
        if(!football_roster_add(&c->roster,L.scratch,&s,L.args.profile,&why)){snprintf(c->message,sizeof c->message,"%s",why?why:"Cannot draft this Pokemon.");return false;}
        else {c->message[0]=0;if(c->roster.count==22){c->phase=FB_CAREER_READY;L.cursor=0;}}break;}
    case FB_CAREER_LINEUP: /* pick a position up, then A on another one swaps the two Pokemon; nothing moves while the cursor travels */
        if(!L.editing){L.editing=true;L.held=L.cursor;}
        else{if(L.held!=L.cursor)football_roster_assign(&c->roster,L.held,c->roster.lineup[L.cursor]);L.editing=false;}
        break;
    case FB_CAREER_READY:if(!football_career_start(c))return false;L.cursor=0;L.asset_offense=-1;L.camera.ready=false;break;
    case FB_CAREER_MATCH:
        if(c->live.phase==FB_LIVE_CALL){FootballPlayId id=(FootballPlayId)(L.play_page*4+L.cursor);
            if(field_page())return field_use();
            if(c->live.rules.offense==FB_AWAY){if(!football_live_defend(&c->live,(FootballDefenseId)(L.play_page*4+L.cursor)))return false;}
            else if(c->live.conversion==1){
                /* The try after a touchdown: kick it, or play it from the 4 with the ordinary playcall. */
                if(L.cursor==0){if(!football_live_special(&c->live,FB_SPECIAL_EXTRA_POINT))return false;}
                else{if(!football_live_go_for_two(&c->live))return false;L.cursor=0;L.play_page=0;return true;}
            }
            else if(special_page()){if(!football_live_special(&c->live,L.cursor?FB_SPECIAL_FIELD_GOAL:FB_SPECIAL_PUNT))return false;}
            else if(!football_live_call(&c->live,id))return false;
            announce_begin();
            L.ignore_keys=true;
        }break;
    case FB_CAREER_RESULT:football_career_continue(c);L.cursor=0;break;
    case FB_CAREER_EVOLVE:football_career_evolve(c,L.cursor<c->evolution_count?(int)L.cursor:-1);L.cursor=0;break;
    case FB_CAREER_SHOP:if(L.cursor==FB_SHOP_FIXED+c->evo_count){football_career_continue(c);L.cursor=0;}else if(!football_career_buy(c,cursor_offer(),L.member))return false;break;
    case FB_CAREER_END:leave_playoff();break;
    default:break;
    }
    return true;
}
/* A choice that went through clicks like any menu (a draft pick locks in); one the game refuses (no cash, a full roster, a kick out of range)
 * gives the error sound. */
static bool choose_sound(void){bool draft=L.career.phase==FB_CAREER_DRAFT,ok=choose_current();sound(ok?(draft?FB_SND_UI_LOCK:FB_SND_UI_CHOOSE):FB_SND_UI_ERROR);return ok;}
static bool input(ui_screen *s,ui_button button)
{
    (void)s;if(ui_input_repeating() && (button==BTN_ACTION || button==BTN_SUBMIT))return true;
    if(button==BTN_MENU){pause_menu();return true;}
    FootballCareer *c=&L.career;
    if(c->phase==FB_CAREER_MATCH && c->live.phase!=FB_LIVE_CALL)return true; /* hardware held/edge state owns live controls */
    unsigned count=option_count();if(!count)return true;
    if(button==BTN_UP || button==BTN_DOWN)c->message[0]=0; /* the shop's note on the last purchase goes when the cursor moves */
    if(button==BTN_UP){L.cursor=(L.cursor+count-1)%count;sound(FB_SND_UI_MOVE);}
    else if(button==BTN_DOWN){L.cursor=(L.cursor+1)%count;sound(FB_SND_UI_MOVE);}
    else if(button==BTN_LEFT || button==BTN_RIGHT){int delta=button==BTN_RIGHT?1:-1;sound(FB_SND_UI_MOVE);
        if(c->phase==FB_CAREER_DRAFT || c->phase==FB_CAREER_LINEUP)L.cursor=(L.cursor+count+(delta>0?FM_ROWS:count-FM_ROWS%count))%count;
        else if(c->phase==FB_CAREER_READY)cycle_mega(delta);
        else if(c->phase==FB_CAREER_SHOP)L.member=(L.member+22+delta)%22;
        else if(c->phase==FB_CAREER_MATCH && (c->live.rules.offense!=FB_HOME || c->live.conversion!=1)){L.play_page=(L.play_page+pages()+(unsigned)delta)%pages();L.cursor=0;}
    }else if((button==BTN_STATS || button==BTN_CYCLE_ABILITY) && c->phase==FB_CAREER_DRAFT)sound(draft_cycle()?FB_SND_UI_MOVE:FB_SND_UI_ERROR);
    else if(button==BTN_ACTION || button==BTN_SUBMIT)choose_sound();
    else if(button==BTN_CANCEL){
        if(c->phase==FB_CAREER_DRAFT && c->roster.count){unsigned i=--c->roster.count;c->roster.cost-=gc_starter_value(L.args.profile,c->roster.mon[i].b.species);sound(FB_SND_UI_BACK);}
        else if(c->phase==FB_CAREER_LINEUP){if(L.editing)L.editing=false;else {c->phase=FB_CAREER_READY;L.cursor=0;}sound(FB_SND_UI_BACK);}
        else if(c->phase==FB_CAREER_READY){c->phase=FB_CAREER_LINEUP;L.cursor=0;sound(FB_SND_UI_BACK);}
        else if(c->phase==FB_CAREER_EVOLVE){football_career_evolve(c,-1);L.cursor=0;sound(FB_SND_UI_BACK);}
    }
    return true;
}
static bool touch(ui_screen *s,float x,float y)
{
    (void)s;FootballCareer *c=&L.career;
    if(c->phase==FB_CAREER_RESULT || c->phase==FB_CAREER_END){choose_sound();return true;}
    if(c->phase==FB_CAREER_MATCH && c->live.phase!=FB_LIVE_CALL){
        if(c->live.rules.offense==FB_AWAY && y>=MAP_Y && y<MAP_Y+108){
            unsigned nearest=0;float best=100000;
            for(unsigned i=0;i<11;++i){float dx=x-(MAP_X+c->live.actors[i].x*2.5f),dy=y-(MAP_Y+c->live.actors[i].y*2);float d=dx*dx+dy*dy;if(d<best){best=d;nearest=i;}}
            c->live.controlled=(uint8_t)nearest;return true;
        }
        if(y>=FM_FOOT_Y-4 && x<160 && football_live_can_undo(&c->live)){L.pending|=FB_LIVE_UNDO;return true;} /* the left button: back to the playcall */
        if(c->live.special && c->live.stage!=FB_STAGE_RETURN && c->live.kick_side==FB_HOME){L.pending|=FB_LIVE_ACTION;}
        else if(y>=TARGET_Y && y<TARGET_Y+2*TARGET_PITCH_Y-6 && x>=TARGET_X && x<TARGET_X+3*TARGET_PITCH_X){
            unsigned column=(unsigned)((x-TARGET_X)/TARGET_PITCH_X),row=(unsigned)((y-TARGET_Y)/TARGET_PITCH_Y);unsigned target=row*3+column;
            if(target<5)L.receiver=(int)target;else L.pending|=FB_LIVE_ACTION;
        }
        else if(y>=FM_FOOT_Y-4){if(x<160)L.pending|=FB_LIVE_JUKE|FB_LIVE_SWITCH;else L.pending|=FB_LIVE_ACTION;}
        return true;
    }
    if(c->phase==FB_CAREER_MATCH){
        if(field_page()){ /* the Field page is a list: a tap on a row arms it */
            const int row=football_menu_row_at(x,y);FootballFieldOption o[22];
            if(row>=0){const unsigned option=L.cursor/FM_ROWS*FM_ROWS+(unsigned)row;if(option<field_options(o)){L.cursor=option;choose_sound();}}
            else if(y>=FM_FOOT_Y-2){L.play_page=(L.play_page+1)%pages();L.cursor=0;sound(FB_SND_UI_MOVE);}
            return true;
        }
        if(y>=38 && y<FM_FOOT_Y-2){L.cursor=(x>=160?1:0)+(y>=127?2:0);if(L.cursor<option_count())choose_sound();}else if(y>=FM_FOOT_Y-2 && (c->live.rules.offense!=FB_HOME || c->live.conversion!=1)){L.play_page=(L.play_page+1)%pages();L.cursor=0;sound(FB_SND_UI_MOVE);}
        return true;
    }
    if(c->phase==FB_CAREER_READY){if(y>=124 && y<FM_FOOT_Y-4){cycle_mega(1);sound(FB_SND_UI_MOVE);}else if(y>=FM_FOOT_Y-4){if(x<160){c->phase=FB_CAREER_LINEUP;L.cursor=0;sound(FB_SND_UI_CHOOSE);}else choose_sound();}return true;}
    if(c->phase==FB_CAREER_LINEUP && y>=FM_FOOT_Y-4){sound(FB_SND_UI_CHOOSE);if(x<160){if(L.editing)L.editing=false;else football_roster_autofill(&c->roster);}else {c->phase=FB_CAREER_READY;L.editing=false;L.cursor=0;}return true;}
    if(c->phase==FB_CAREER_SHOP && y>=FM_FOOT_Y-4){L.member=(L.member+1)%22;sound(FB_SND_UI_MOVE);return true;}
    if(c->phase==FB_CAREER_DRAFT && y>=FM_FOOT_Y-4){sound(draft_cycle()?FB_SND_UI_MOVE:FB_SND_UI_ERROR);return true;}
    int row=football_menu_row_at(x,y);
    if(row>=0){unsigned option=L.cursor/FM_ROWS*FM_ROWS+(unsigned)row;if(option<option_count()){L.cursor=option;if(c->phase==FB_CAREER_SHOP)c->message[0]=0;choose_sound();}}
    return true;
}
static void update(ui_screen *s,float dt)
{
    (void)s;
    if(!isfinite(dt) || dt<0)dt=0;
    if(dt>100)dt=100;
    if(L.leaving){crowd_stop_now();return;}
    if(ui_top()!=&live_screen || ui_busy()){crowd_frame(dt,ui_top()!=&live_screen);return;} /* the pause menu is up: the match waits, the stadium goes on, distant */
    L.remainder+=dt;unsigned ms=(unsigned)L.remainder;L.remainder-=ms;L.ms+=ms;
    FootballCareer *c=&L.career;
    achv_toast_step(ms);
    FootballLiveInput controls={.receiver=L.receiver,.pressed=L.pending};L.receiver=-1;L.pending=0;
    if(c->phase==FB_CAREER_MATCH && (c->live.phase==FB_LIVE_PLAY || c->live.phase==FB_LIVE_SET)){
        circlePosition stick;hidCircleRead(&stick);u32 held=hidKeysHeld(),down=L.ignore_keys?0:hidKeysDown();L.ignore_keys=false;
        controls.x=abs(stick.dx)>18?stick.dx/156.0f:0;controls.y=abs(stick.dy)>18?-stick.dy/156.0f:0;
        if(held&KEY_DLEFT)controls.x=-1;
        if(held&KEY_DRIGHT)controls.x=1;
        if(held&KEY_DUP)controls.y=-1;
        if(held&KEY_DDOWN)controls.y=1;
        if(down&KEY_A)controls.pressed|=FB_LIVE_ACTION;
        if(down&KEY_B)controls.pressed|=c->live.phase==FB_LIVE_SET?FB_LIVE_UNDO:FB_LIVE_JUKE; /* before the snap, B takes the called play back */
        if(down&KEY_X)controls.receiver=0;
        if(down&KEY_Y)controls.receiver=1;
        if(down&KEY_L){controls.receiver=2;controls.pressed|=FB_LIVE_SWITCH_BACK;} /* receiver 3 on offense; the nearer defender on defense */
        if(down&KEY_R){controls.receiver=3;controls.pressed|=FB_LIVE_SWITCH;}      /* receiver 4 on offense; the next defender on defense */
        if(down&KEY_SELECT)controls.receiver=4;
    }
    /* Keep the set formation in view before play can start after a long drive
     * transition. The camera continues easing; neither game clock nor AI advances. */
    float focus_x=0,focus_y=0,focus_vx=0;if(c->phase==FB_CAREER_MATCH)football_live_focus(&c->live,&focus_x,&focus_y,&focus_vx);
    bool framing=c->phase==FB_CAREER_MATCH && c->live.phase==FB_LIVE_SET && L.camera.ready && fabsf(L.camera.x-focus_x)>14;
    const bool telling=field_step(ms,&controls); /* a summon message holds the snap */
    football_career_tick(c,framing || telling?0:ms,controls);
    /* Lightning: the flash starts the frame the match says the strike came (once a play) and fades in half a second. */
    L.flash_ms=L.flash_ms>ms?L.flash_ms-ms:0;
    if(c->phase==FB_CAREER_MATCH && c->live.zap_actor<22){if(!L.zapped){L.zapped=true;L.flash_ms=FLASH_MS;}}else L.zapped=false;
    /* The sounds of the match: the first look at a match is silent, then every frame says what happened since the last. A finished match is
     * already in the result phase when its last sounds are told, so the watch goes on through it. */
    if(c->phase==FB_CAREER_MATCH && !L.sound_armed){football_sound_reset(&L.sound,&c->live);L.sound_armed=true;}
    else if(c->phase==FB_CAREER_MATCH || (c->phase==FB_CAREER_RESULT && L.sound_armed)){
        FootballSound heard[FB_SOUND_MAX];unsigned n=football_sound_scan(&L.sound,&c->live,heard);
        for(unsigned i=0;i<n;++i){sound(heard[i]);if(L.crowd_on)football_crowd_hear(&L.crowd,heard[i]);}
    }else L.sound_armed=false;
    if(c->phase==FB_CAREER_MATCH){if(!L.crowd_on && !L.crowd_tried){L.crowd_tried=true;crowd_begin();}}else L.crowd_tried=false;
    crowd_frame(dt,false);
    if(c->phase!=L.old_phase){L.cursor=0;L.editing=false;if(c->phase==FB_CAREER_SHOP)shop_assets();
        /* A match plays an upbeat battle track (a new one each round); the title music returns once it is over. */
        if(c->phase==FB_CAREER_MATCH)bgm_on_football_match(c->seed,c->round);else if(L.old_phase==FB_CAREER_MATCH)bgm_on_title();
        L.old_phase=c->phase;}
    evo_refresh();
    if(c->phase==FB_CAREER_MATCH || c->phase==FB_CAREER_RESULT){
        if(c->live.phase!=FB_LIVE_DEAD && c->live.phase!=FB_LIVE_END)assets();
        float tx,ty,tvx;football_live_focus(&c->live,&tx,&ty,&tvx);
        football_camera_follow(&L.camera,tx,ty,tvx,(float)ms);
    }else preview();
    if(L.args.persistence && !L.save_bad && football_career_save_ready(c) && token()!=L.checkpoint){
        if(!save_checkpoint()){L.save_failed=true;L.checkpoint=token();} /* retry explicitly from START; avoid frame write loops */
    }
}
static char row_label[FM_ROWS][48],row_value[FM_ROWS][24];
static FootballMenuRow page_rows[FM_ROWS];
/* The page of the list the cursor is on, in the classic option list's look; the rows are built from the career as the old menus built them. */
static void list_menu(unsigned count)
{
    FootballCareer *c=&L.career;unsigned first=L.cursor/FM_ROWS*FM_ROWS,n=0;
    for(;n<FM_ROWS && first+n<count;++n){
        unsigned i=first+n;FootballMenuRow *r=&page_rows[n];*r=(FootballMenuRow){.label=row_label[n]};row_label[n][0]=row_value[n][0]=0;
        switch(c->phase){
        case FB_CAREER_DRAFT:{unsigned id=L.catalog[i];bool drafted=false;
            for(unsigned j=0;j<c->roster.count;++j)if(c->roster.mon[j].b.species==id)drafted=true;
            {char mark[32];draft_mark(draft_note(i),mark,sizeof mark); /* a mark for what it brings to the weather */
             if(mark[0])snprintf(row_label[n],sizeof row_label[n],"%s  %s",name(id),mark);else snprintf(row_label[n],sizeof row_label[n],"%s",name(id));}
            {FootballPlayer p;if(draft_player(id,&p))r->tag=football_position_label(p.position);} /* what it is best at */
            if(drafted){r->value="Picked";r->value_style=TS_SUMMARY_GREEN;}
            else{snprintf(row_value[n],sizeof row_value[n],"%.2f",gc_starter_value(L.args.profile,id));r->value=row_value[n];r->value_style=TS_MONEY;}
            break;}
        case FB_CAREER_LINEUP:
            snprintf(row_label[n],sizeof row_label[n],"%s",name(c->roster.mon[c->roster.lineup[i]].b.species));r->tag=football_slot_names[i];
            if(L.editing && i==L.held){r->value="Moving";r->value_style=TS_SUMMARY_GOLD;}
            else if(L.editing && i==L.cursor){r->value="Swap";r->value_style=TS_SUMMARY_GOLD;}
            break;
        case FB_CAREER_EVOLVE:snprintf(row_label[n],sizeof row_label[n],"%s",i<c->evolution_count?name(c->evolutions[i]):"Keep current Pokemon");break;
        case FB_CAREER_SHOP:
            if(i==FB_SHOP_FIXED+c->evo_count){snprintf(row_label[n],sizeof row_label[n],"Continue to next round");break;}
            r->indent=24;
            if(i>=FB_SHOP_FIXED){ /* an evolution item, for the member it fits: "Growlithe: Fire Stone" */
                const FootballEvoOffer *o=&c->evo[i-FB_SHOP_FIXED];
                snprintf(row_label[n],sizeof row_label[n],"%s: %s",name(c->roster.mon[o->member].b.species),evo_item_name(o->item));
                if(o->state==FB_EVO_SOLD){r->value="Sold";r->dim=true;}
                else if(o->state==FB_EVO_VOID){r->value="Evolved";r->dim=true;}
                else{snprintf(row_value[n],sizeof row_value[n],"%u",o->price);r->value=row_value[n];r->value_style=TS_MONEY;}
                break;
            }
            const unsigned offer=shop_offer(i);
            snprintf(row_label[n],sizeof row_label[n],"%s",football_career_offer_name(offer));
            if(football_career_offer_boost(offer)>=0 && football_career_vitamins_left(c,offer)<FB_VITAMIN_LIMIT && !c->sold[offer])snprintf(row_label[n],sizeof row_label[n],"%s (%u left)",football_career_offer_name(offer),football_career_vitamins_left(c,offer));
            if(offer>=2 && offer<2+FB_SHOP_STONES && football_career_stone_target(c,offer)>=0){
                const char *stone=offer==2?L.shop.names[2]:L.stone2_name;
                snprintf(row_label[n],sizeof row_label[n],"%.18s: %.25s",name(c->roster.mon[football_career_stone_target(c,offer)].b.species),stone?stone:"Mega stone");
            }
            if(c->sold[offer]){r->value="Sold";r->dim=true;}
            else if(offer>=2 && offer<2+FB_SHOP_STONES && football_career_stone_target(c,offer)<0){r->value="No stock";r->dim=true;}
            else{snprintf(row_value[n],sizeof row_value[n],"%u",c->prices[offer]);r->value=row_value[n];r->value_style=TS_MONEY;}
            break;
        default:break;
        }
    }
    football_menu_list(page_rows,n,(int)(L.cursor-first),first,count);
    if(c->phase==FB_CAREER_SHOP)for(unsigned k=0;k<n;++k){
        unsigned i=first+k;const unsigned offer=shop_offer(i);const rr_frame *icon=football_career_offer_boost(offer)>=0?L.vitamin_icons[offer]:offer==2?L.shop.icons[2]:offer==3?L.stone2_icon:i>=FB_SHOP_FIXED && i<FB_SHOP_FIXED+c->evo_count?L.evo_icons[i-FB_SHOP_FIXED]:NULL;
        if(icon){ /* with the classic UI's own draw (depth 0), so a window pushed over the shop, like the pause menu, covers it */
            const rr_draw_opts small={.origin_x=.5f,.origin_y=.5f,.scale_x=.45f,.scale_y=.45f,.tint=RR_RGBA(255,255,255,255)};
            rr_draw(icon,FM_LIST_X+FM_LABEL_X+12,FM_LIST_Y+FM_LIST_PAD+8+k*FM_ROW_PITCH,&small);
        }
    }
}
/* Two buttons along the bottom, the right one the main action. */
static void buttons(const char *left,const char *right,bool right_enabled)
{
    football_menu_button(FM_FOOT_X,FM_FOOT_Y,152,FM_FOOT_H,left,false,true);
    football_menu_button(FM_FOOT_X+160,FM_FOOT_Y,152,FM_FOOT_H,right,right_enabled,right_enabled);
}
/* A football achievement that has just been unlocked takes the header for a few seconds, one after another. */
static void achv_toast_step(unsigned ms)
{
    FootballCareer *c=&L.career;
    if(L.achv_ms>ms){L.achv_ms-=ms;return;}
    L.achv_ms=0;L.achv_id=-1;
    if(c->achv_told<(unsigned)c->achv_new.n){L.achv_id=c->achv_new.id[c->achv_told++];L.achv_ms=3500;}
}
static void achv_toast(bool on)
{
    if(on && L.achv_ms>0 && L.achv_id>=0 && L.achv_id<GC_ACHV_COUNT)football_menu_head_override("Achievement!",gc_achv_defs[L.achv_id].name);
    else football_menu_head_override(NULL,NULL);
}
static void save_failed_notice(void)
{
    football_menu_panel(FM_HEAD_X,FM_HEAD_Y,FM_HEAD_W,FM_HEAD_H);
    football_menu_text(TS_SETTINGS_SELECTED,FM_PX_SMALL,FM_HEAD_X+12,FM_HEAD_Y+FM_TEXT_PAD+1,FM_HEAD_W-24,"Save failed: press START to retry or return");
}
static const char *const down_names[4]={"1st","2nd","3rd","4th"};
/* Film Study (lorenzo 2026-12-18). The header of the playcall carries small pips for what the Kanto trainer has called this drive: its
 * defensive schemes while the human has the ball (orange Man, blue Zone, red Blitz), its Run and Pass calls while the human defends (orange
 * Run, blue Pass), oldest at the left and the latest FB_FILM_PIPS at most. They sit between the header's text and its right edge: right of
 * "Choose your play" and left of the down and distance, or at the right edge of "Choose a defensive scheme", which has nothing there.
 * A play the trainer's defense has already read (the third call of a kind this drive) carries a small READ tag in the bottom left corner of its card. */
enum { FILM_PIP=8,FILM_PIP_PITCH=10,FILM_PIP_Y=FM_HEAD_Y+10,FILM_RIGHT_ATTACK=232,FILM_RIGHT_DEFEND=304,FILM_TAG_W=40,FILM_TAG_H=14 };
static void film_pips(float right,const uint8_t *kinds,unsigned n,bool schemes)
{
    const rr_color orange=RR_RGBA(240,150,48,255),blue=RR_RGBA(76,201,240,255),red=RR_RGBA(232,53,74,255);
    for(unsigned i=0;i<n;++i){
        const rr_color color=kinds[i]==0?orange:kinds[i]==1?blue:schemes?red:blue;
        rr_rect(right-(n-i)*FILM_PIP_PITCH,FILM_PIP_Y,FILM_PIP,FILM_PIP,color);
    }
}
static void film_tag(float x,float y,float h,FootballPlayId id)
{
    const FootballLive *m=&L.career.live;const FootballPlayDefinition *p=football_playbook_get(id);
    if(!p || m->conversion)return;
    const unsigned stacks=football_live_film_stacks(m,p->type);
    if(!stacks)return;
    char text[24];snprintf(text,sizeof text,"READ x%u",stacks);
    const float tx=x+6,ty=y+h-24; /* the bottom left corner is the one place no play's diagram reaches (live_art_test) */
    football_menu_panel(tx,ty,FILM_TAG_W,FILM_TAG_H);
    football_menu_text(TS_STATS_LABEL,FM_PX_TINY,tx+3,ty+2,FILM_TAG_W-6,text);
}
static char field_label[FM_ROWS][72];
/* The Field page: the conditions in force at the right of the header, and a row for each Pokemon of the human's that could change them this play. */
static void field_menu(void)
{
    FootballCareer *c=&L.career;const FootballLive *m=&c->live;const FootballField *f=&m->field;
    char right[48]="Clear";
    if(f->weather && f->terrain)snprintf(right,sizeof right,"%s + %s",football_weather_name(f->weather),football_terrain_name(f->terrain));
    else if(f->weather)snprintf(right,sizeof right,"%s",football_weather_name(f->weather));
    else if(f->terrain)snprintf(right,sizeof right,"%s",football_terrain_name(f->terrain));
    football_menu_head("Field conditions",right);
    FootballFieldOption o[22];const unsigned n=field_options(o);
    if(!n){ /* something is in force and none of the human's Pokemon can change it */
        const char *until=f->half==1?"until halftime":"until the end of the game";char line[64];float y=FM_LIST_Y+14;
        football_menu_panel(FM_LIST_X,FM_LIST_Y,FM_LIST_W,FM_LIST_H);
        if(f->weather){snprintf(line,sizeof line,"%s, %s",football_weather_name(f->weather),until);football_menu_text(TS_SUMMARY_GOLD,FM_PX_BODY,FM_LIST_X+14,y,FM_LIST_W-28,line);y+=24;}
        if(f->terrain){snprintf(line,sizeof line,"%s, %s",football_terrain_name(f->terrain),until);football_menu_text(TS_SUMMARY_GOLD,FM_PX_BODY,FM_LIST_X+14,y,FM_LIST_W-28,line);y+=24;}
        football_menu_text(TS_WINDOW,FM_PX_SMALL,FM_LIST_X+14,y+8,FM_LIST_W-28,f->locked?"Nothing can change this weather.":"None of your Pokemon can change the field now.");
        football_menu_text(TS_SUMMARY_GREEN,FM_PX_SMALL,FM_LIST_X+14,y+40,FM_LIST_W-28,"Green base: the conditions help that player");
        football_menu_text(TS_SUMMARY_RED,FM_PX_SMALL,FM_LIST_X+14,y+58,FM_LIST_W-28,"Red base: they hurt him");
        football_menu_foot(pages()>1?"L/R or tap: page":"");
        return;
    }
    const unsigned first=L.cursor/FM_ROWS*FM_ROWS;unsigned rows=0;
    for(;rows<FM_ROWS && first+rows<n;++rows){
        const FootballFieldOption *op=&o[first+rows];FootballMenuRow *r=&page_rows[rows];
        const char *effect=op->action==FB_FIELD_SET_WEATHER?football_weather_name(op->value):op->action==FB_FIELD_SET_TERRAIN?football_terrain_name(op->value):"Clear the weather";
        const char *ability=i18n_ability_name(op->ability);
        *r=(FootballMenuRow){.label=field_label[rows]};
        snprintf(field_label[rows],sizeof field_label[rows],op->passive?"%s (%s, passive): %s":"%s (%s): %s",name(c->roster.mon[op->member%22].b.species),ability && ability[0]?ability:"ability",effect);
        if(f->pending[FB_HOME]==op->member+1u){r->value="Armed";r->value_style=TS_SUMMARY_GOLD;}
    }
    football_menu_list(page_rows,rows,(int)(L.cursor-first),first,n);
    const FootballFieldOption *now=&o[L.cursor<n?L.cursor:0];
    if(f->pending[FB_HOME]==now->member+1u)football_menu_foot("Armed for your next play    A: take it back");
    else football_menu_foot(f->pending[FB_HOME]?"A: use this one instead    L/R: page":now->locked?"A: use it with your next play    Nothing can override it":"A: use it with your next play    L/R: page");
}
static void match_call(void)
{
    FootballCareer *c=&L.career;L.play_page%=pages();
    if(field_page()){field_menu();return;}
    bool home=c->live.rules.offense==FB_HOME,attempt=home && c->live.conversion==1;
    const char *heading=!home?(c->live.conversion?"Set the defense for the try":"Choose a defensive scheme"):attempt?"Touchdown!  The try":c->live.conversion?"Go for two: choose a play":special_page()?"Special teams":"Choose your play";
    char right[24]="";
    if(home && !c->live.conversion && c->live.rules.down>=1 && c->live.rules.down<=4)snprintf(right,sizeof right,"%s & %u",down_names[c->live.rules.down-1],football_rules_distance(&c->live.rules));
    football_menu_head(heading,right);
    if(!attempt && !c->live.conversion && !special_page()){
        uint8_t kinds[FB_FILM_PIPS];
        if(home)film_pips(FILM_RIGHT_ATTACK,kinds,football_live_film_defense_trend(&c->live,kinds,FB_FILM_PIPS),true);
        else film_pips(FILM_RIGHT_DEFEND,kinds,football_live_film_offense_trend(&c->live,kinds,FB_FILM_PIPS),false);
    }
    if(attempt){
        char detail[48];
        snprintf(detail,sizeof detail,"+1   %u%% to make it",football_live_extra_point_chance(&c->live));
        football_live_art_special_card(&L.renderer,FB_SPECIAL_EXTRA_POINT,detail,10,40,145,80,L.cursor==0,true);
        football_live_art_special_card(&L.renderer,FB_SPECIAL_NONE,"+2   play it from the 4",165,40,145,80,L.cursor==1,true);
        snprintf(detail,sizeof detail,"%u - %u after the touchdown",c->live.rules.score[0],c->live.rules.score[1]);
        football_menu_panel(FM_HEAD_X,126,FM_HEAD_W,FM_HEAD_H);football_menu_text(TS_MONEY,FM_PX_BODY,FM_HEAD_X+12,126+FM_TEXT_PAD,FM_HEAD_W-24,detail);
    }else if(special_page()){
        char detail[48];
        snprintf(detail,sizeof detail,"Kick it away, then cover the return");
        football_live_art_special_card(&L.renderer,FB_SPECIAL_PUNT,detail,10,40,145,80,L.cursor==0,true);
        bool range=football_live_special_allowed(&c->live,FB_SPECIAL_FIELD_GOAL);
        if(range)snprintf(detail,sizeof detail,"%u yd   %u%% to make it",football_live_fg_distance(&c->live),football_live_fg_chance(&c->live));
        else snprintf(detail,sizeof detail,"%u yd: out of range",football_live_fg_distance(&c->live));
        football_live_art_special_card(&L.renderer,FB_SPECIAL_FIELD_GOAL,detail,165,40,145,80,L.cursor==1,range);
        snprintf(detail,sizeof detail,"%s down, %u yd to go",down_names[c->live.rules.down>=1 && c->live.rules.down<=4?c->live.rules.down-1:3],football_rules_distance(&c->live.rules));
        football_menu_panel(FM_HEAD_X,126,FM_HEAD_W,FM_HEAD_H);football_menu_text(TS_MONEY,FM_PX_BODY,FM_HEAD_X+12,126+FM_TEXT_PAD,FM_HEAD_W-24,detail);
    }else for(unsigned i=0;i<option_count();++i){
        if(home){
            const FootballPlayId id=(FootballPlayId)(L.play_page*4+i);
            football_live_art_card(&L.renderer,id,10+(i%2)*155,40+(i/2)*87,145,80,i==L.cursor);
            film_tag(10+(i%2)*155,40+(i/2)*87,80,id);
        }
        else football_live_art_defense_card(&L.renderer,(FootballDefenseId)(L.play_page*4+i),10+(i%2)*155,40+(i/2)*87,145,80,i==L.cursor);
    }
    char footer[80];
    if(attempt)snprintf(footer,sizeof footer,"A or tap: choose the try");
    else snprintf(footer,sizeof footer,"%s %u/%u   L/R or tap: page   A: choose",home?"Playbook":"Defense",L.play_page+1,pages());
    football_menu_foot(footer);
}
static void match_live(void)
{
    FootballCareer *c=&L.career;const FootballLive *m=&c->live;
    /* Which controls the human has right now: the kicker, the return team, or the ordinary offense/defense. */
    bool kicking=m->special && m->stage!=FB_STAGE_RETURN && m->kick_side==FB_HOME;
    bool covering=m->special && ((m->stage==FB_STAGE_RETURN && m->rules.offense==FB_AWAY));
    bool receiving=m->special && ((m->stage!=FB_STAGE_RETURN && m->kick_side==FB_AWAY) || (m->stage==FB_STAGE_RETURN && m->rules.offense==FB_HOME));
    bool free_kick=m->special==FB_SPECIAL_PUNT || m->special==FB_SPECIAL_KICKOFF;
    /* Film Study: the snap says who has read the call, from the human's side. */
    char read[32]="";
    if(m->film_stacks && !m->special)snprintf(read,sizeof read,m->snap_offense==FB_HOME?"They read it x%u":"You read it x%u",m->film_stacks);
    const bool telling=L.field_ms>0 && m->phase==FB_LIVE_SET; /* a summon message is up: the snap waits for it */
    football_menu_head(telling?L.field_text:m->phase==FB_LIVE_SET?"A or tap: snap the ball":"Live play",read[0]?read:NULL);
    const char *help;
    if(kicking)help=m->special==FB_SPECIAL_PUNT?"Circle Pad up/down aims the punt":m->special==FB_SPECIAL_KICKOFF?"Circle Pad up/down aims the kick":"The kicker takes the snap and kicks";
    else if(receiving && free_kick)help=m->stage==FB_STAGE_RETURN?"Circle Pad: run     B: juke":m->special==FB_SPECIAL_KICKOFF?"Circle Pad: get under it, then run it back":"Circle Pad: get under it     A: fair catch";
    else if(receiving)help="Circle Pad: rush the kicker     A: dive     L/R: switch";
    else if(covering || m->special)help="Circle Pad: chase the returner     L/R: switch     A: dive";
    else help=m->rules.offense==FB_HOME?"Circle Pad: run     B: juke":"Circle Pad: move     L/R: switch defender";
    if(football_live_can_undo(m))help="A: snap the ball     B: choose another play";
    if(telling)help=football_live_can_undo(m)?"A: go on     B: choose another play":"A: go on";
    football_menu_panel(FM_HEAD_X,32,FM_HEAD_W,30);football_menu_text(TS_WINDOW,FM_PX_SMALL,FM_HEAD_X+12,32+FM_TEXT_PAD+1,FM_HEAD_W-24,help);
    if(kicking){
        football_menu_panel(FM_HEAD_X,68,FM_HEAD_W,100);
        football_menu_text(TS_SUMMARY_GOLD,FM_PX_BODY,16,78,288,football_live_art_special_name((FootballSpecial)m->special));
        char info[48];if(m->special==FB_SPECIAL_FIELD_GOAL)snprintf(info,sizeof info,"%u yd   %u%% to make it",football_live_fg_distance(m),football_live_fg_chance(m));
        else if(m->special==FB_SPECIAL_EXTRA_POINT)snprintf(info,sizeof info,"%u%% to make it",football_live_extra_point_chance(m));
        else snprintf(info,sizeof info,m->special==FB_SPECIAL_KICKOFF?"Tap or press A to kick off":"Tap or press A to snap");
        football_menu_text(TS_WINDOW,FM_PX_BODY,16,104,288,info);
    }else if(m->rules.offense==FB_HOME && !m->special){
        const char *const targets[]={"1  X","2  Y","3  L","4  R","5  Select","A  Snap"};
        static const unsigned slots[5]={2,3,4,5,1};
        for(unsigned i=0;i<6;++i){float x=TARGET_X+(i%3)*TARGET_PITCH_X,y=TARGET_Y+(i/3)*TARGET_PITCH_Y;
            football_menu_panel(x,y,TARGET_W,TARGET_H);football_menu_text(i<5?TS_STATS_LABEL:TS_SUMMARY_GOLD,FM_PX_BODY,x+10,y+9,TARGET_W-20,targets[i]);
            if(i<5)football_menu_text(TS_WINDOW,FM_PX_TINY,x+10,y+34,TARGET_W-18,name(c->roster.mon[m->actors[slots[i]].roster].b.species));
        }
    }else{
        football_menu_panel(FM_HEAD_X,66,FM_HEAD_W,130);
        rr_rect(MAP_X,MAP_Y,300,108,RR_RGBA(42,128,52,255));
        for(unsigned i=0;i<22;++i){const FootballLiveActor *a=&m->actors[i];float x=MAP_X+a->x*2.5f,y=MAP_Y+a->y*2;
            rr_rect(x-2,y-2,5,5,i==m->controlled?RR_RGBA(255,210,63,255):a->home?RR_RGBA(76,201,240,255):RR_RGBA(232,53,74,255));}
        football_menu_text(TS_WINDOW,FM_PX_TINY,MAP_X+2,MAP_Y+110,296,"Tap the map to select any player");
    }
    bool offense=kicking || (!m->special && m->rules.offense==FB_HOME);
    bool fair=receiving && m->special==FB_SPECIAL_PUNT && m->stage!=FB_STAGE_RETURN;
    const char *kick_label=m->special==FB_SPECIAL_KICKOFF?"A: Kick":"A: Snap";
    const char *action=telling?"A: Go on":offense?kick_label:fair?"A: Fair catch":receiving && free_kick && m->stage!=FB_STAGE_RETURN?"":"A: Dive";
    buttons(football_live_can_undo(m)?"B: Change play":offense?"B: Juke":"L/R: Switch",action,action[0]!=0);
}
static void bottom_menu(void)
{
    FootballCareer *c=&L.career;char left[96],right[64];
    achv_toast(true);
    switch(c->phase){
    case FB_CAREER_DRAFT:
        snprintf(left,sizeof left,"Pick your %s",football_slot_titles[draft_slot()]);snprintf(right,sizeof right,"%.2f / 55 pt",c->roster.cost);
        football_menu_head(left,right);list_menu(L.catalog_count);
        {uint8_t slots[3];uint16_t abilities[3];
         if(L.catalog_count && draft_abilities(L.catalog[L.cursor%L.catalog_count],slots,abilities,NULL)>1)snprintf(left,sizeof left,"A: pick for %s    B: undo    SELECT or tap here: ability",football_slot_names[draft_slot()]);
         else snprintf(left,sizeof left,"A: pick for %s    B: undo    Left/Right: page",football_slot_names[draft_slot()]);}
        football_menu_foot(L.catalog_count<22?"Unlock 22 base forms in Classic / Endless":c->message[0]?c->message:left);break;
    case FB_CAREER_LINEUP:
        if(L.editing){snprintf(left,sizeof left,"Swap %s with:",name(c->roster.mon[c->roster.lineup[L.held%22]].b.species));football_menu_head(left,"A: swap  B: cancel");}
        else football_menu_head("Lineup","A: pick up    B: ready");
        list_menu(22);buttons(L.editing?"Cancel":"Auto-assign","Ready",true);break;
    case FB_CAREER_READY:
        snprintf(right,sizeof right,"Round %u / %u",c->round,FB_CAREER_ROUNDS);football_menu_head("Playoffs",right);
        football_menu_panel(4,32,312,92);
        football_menu_text(TS_STATS_LABEL,FM_PX_BODY,16,41,288,"11 offense + 11 defense");
        football_menu_text(TS_WINDOW,FM_PX_SMALL,16,63,288,"Circle Pad: move     A: snap / tackle");
        football_menu_text(TS_WINDOW,FM_PX_SMALL,16,81,288,"X / Y / L / R / Select: receivers 1-5");
        football_menu_text(TS_WINDOW,FM_PX_SMALL,16,99,288,"B: juke     L / R: switch defender");
        football_menu_panel(4,128,312,60);
        /* Kyurem and Calyrex take their form items the same way (lorenzo 2026-11-15): the line says so once one of them is picked. */
        football_menu_text(TS_STATS_LABEL,FM_PX_BODY,16,137,130,c->mega>=0 && gc_football_is_form_item(c->roster.mega_item[c->mega])?"Form change":"Mega evolution");
        football_menu_text_right(TS_MONEY,FM_PX_BODY,304,137,160,c->mega<0?"None":name(c->roster.mon[c->mega].b.species));
        football_menu_text(TS_WINDOW,FM_PX_SMALL,16,163,288,"Left/Right or tap: choose who mega evolves");
        buttons("B: Lineup","A: Kick off",true);break;
    case FB_CAREER_MATCH:if(c->live.phase==FB_LIVE_CALL)match_call();else match_live();break;
    case FB_CAREER_RESULT:{
        bool won=c->live.rules.winner==FB_HOME;
        football_menu_head(won?"Match won":"Playoff elimination",NULL);
        football_menu_panel(4,32,312,won?150:112);
        snprintf(left,sizeof left,"Final   Home %u - %u Away",c->live.rules.score[0],c->live.rules.score[1]);
        football_menu_text(TS_WINDOW,FM_PX_BODY,16,42,288,left);
        football_menu_text(TS_STATS_LABEL,FM_PX_BODY,16,72,288,"Species candy");
        /* Candy points fill each species' candy bar, so a common Pokemon earns whole candies and a legendary a sliver: the totals are in hundredths. */
        snprintf(left,sizeof left,"+%u.%02u from plays",c->candy_plays_milli/1000,c->candy_plays_milli%1000/10);football_menu_text(TS_MONEY,FM_PX_BODY,16,92,288,left);
        { const unsigned team=football_career_team_candy_milli(c,won);snprintf(left,sizeof left,"+%u.%02u more for the team",team/1000,team%1000/10);football_menu_text(TS_WINDOW,FM_PX_BODY,16,110,288,left); }
        football_menu_text(TS_WINDOW,FM_PX_SMALL,16,129,288,"Each candy bar is longer for rarer Pokemon.");
        if(won){ /* the vouchers this win pays (they reach the profile with the next checkpoint) */
            snprintf(left,sizeof left,"+%u %s",FB_VOUCHER_PER_WIN,football_voucher_name(football_career_round_voucher(c->round)));football_menu_text(TS_SUMMARY_GOLD,FM_PX_BODY,16,147,288,left);
        }
        football_menu_foot("A or tap: team progression");break;}
    case FB_CAREER_EXP:
        snprintf(right,sizeof right,"Player %u / 22",c->exp_member+1);football_menu_head("Experience",right);
        football_menu_panel(4,32,312,60);football_menu_text(TS_WINDOW,FM_PX_BODY,16,48,288,"Applying level-ups and evolutions...");break;
    case FB_CAREER_EVOLVE:
        football_menu_head("Choose an evolution",name(L.scratch->party[0].b.species));list_menu(c->evolution_count+1);football_menu_foot("A: choose    B: keep the current Pokemon");break;
    case FB_CAREER_SHOP:
        snprintf(right,sizeof right,"Cash %u",c->wallet);football_menu_head("Shop",right);list_menu(option_count());
        if(c->message[0])football_menu_foot(c->message); /* the last purchase */
        else if(evo_cursor()>=0){
            const FootballEvoOffer *o=&c->evo[evo_cursor()];
            if(o->state==FB_EVO_OFFER)snprintf(left,sizeof left,"A: buy for %u    Up/Down: choose%s",o->price,c->wallet<o->price?"    Not enough cash":"");
            else snprintf(left,sizeof left,"%s",o->state==FB_EVO_SOLD?"Bought: this Pokemon has evolved.":"This Pokemon evolved another way.");
            football_menu_foot(left);
        }
        else if(cursor_offer()>=2 && cursor_offer()<2+FB_SHOP_STONES && football_career_stone_target(c,cursor_offer())>=0){
            snprintf(left,sizeof left,"Holder: %.24s    A: buy",name(c->roster.mon[football_career_stone_target(c,cursor_offer())].b.species));football_menu_foot(left);
        }
        else {snprintf(left,sizeof left,"Target %u: %.16s    Left/Right: change    A: buy",L.member+1,name(c->roster.mon[L.member].b.species));football_menu_foot(left);}
        break;
    case FB_CAREER_END:
        snprintf(left,sizeof left,"Playoff complete: %u / %u wins",c->wins,FB_CAREER_ROUNDS);football_menu_head(left,NULL);
        football_menu_panel(4,32,312,c->wins==FB_CAREER_ROUNDS?112:76);football_menu_text(TS_STATS_LABEL,FM_PX_BODY,16,42,288,"Species candy this match");
        { const unsigned total=c->candy_plays_milli+c->candy_team_milli;snprintf(left,sizeof left,"+%u.%02u",total/1000,total%1000/10);football_menu_text(TS_MONEY,FM_PX_BODY,16,66,288,left); }
        if(c->wins==FB_CAREER_ROUNDS)football_menu_text(TS_STATS_LABEL,FM_PX_BODY,16,90,288,"Playoff champion");
        if(c->wins==FB_CAREER_ROUNDS)football_menu_text(TS_SUMMARY_GOLD,FM_PX_BODY,16,110,288,"Egg Voucher Premium earned");
        football_menu_foot("A or tap: return to title");break;
    case FB_CAREER_LEARN:break; /* level-up moves are learned without a prompt */
    case FB_CAREER_ERROR:
        football_menu_head("Checkpoint preserved",NULL);football_menu_panel(4,32,312,120);football_menu_wrap(TS_WINDOW,FM_PX_SMALL,16,44,288,6,c->message);break;
    }
    achv_toast(false);
    if(L.save_failed)save_failed_notice();
}
/* The card that introduces the round's opponent before the match (football_opponent.h): the trainer's portrait when the pack has it, the role
 * and the name, the type of the team they bring, and how far along the playoff is. The Champion's team has no type, only the strongest forms. */
static void opponent_card(void)
{
    const FootballCareer *c=&L.career;const FootballOpponent *o=football_opponent(c->round);
    if(!o)return;
    char line[96],atlas[96];
    football_menu_panel(10,40,150,150);
    const char *key=gm_trainer_sprite_key(o->trainer_type,0,0);
    const rr_frame *f=NULL;
    if(key && *key){snprintf(atlas,sizeof atlas,"images/trainer/%s",key);f=img_anim_frame(atlas,0);}
    if(f && f->src_w && f->src_h)football_render_draw_sprite(f,85,115,fminf(120.0f/f->src_w,120.0f/f->src_h),false);
    football_menu_panel(168,40,222,150);
    football_menu_text(TS_SUMMARY_GOLD,FM_PX_BODY,184,49,190,football_opponent_role_name((FootballOpponentRole)o->role));
    football_menu_text(TS_WINDOW,FM_PX_BODY,184,73,190,o->name);
    if(o->type>=0){snprintf(line,sizeof line,"%s-type team",football_type_name(o->type));football_menu_text(TS_STATS_LABEL,FM_PX_BODY,184,103,190,line);}
    else football_menu_text(TS_STATS_LABEL,FM_PX_BODY,184,103,190,"Stacked team");
    football_menu_text(TS_WINDOW,FM_PX_SMALL,184,127,190,o->type>=0?"Every player on their side is":"Only the strongest Pokemon");
    football_menu_text(TS_WINDOW,FM_PX_SMALL,184,145,190,o->type>=0?"a Pokemon of that type.":"play for them.");
    snprintf(line,sizeof line,"Round %u of %u",c->round,FB_CAREER_ROUNDS);football_menu_text(TS_MONEY,FM_PX_SMALL,184,168,190,line);
    football_menu_panel(10,196,380,32);
    if(c->round==FB_CAREER_ROUNDS)snprintf(line,sizeof line,"The last match: win it and the title is yours.");
    else snprintf(line,sizeof line,"%u more %s after %s.",FB_CAREER_ROUNDS-c->round,FB_CAREER_ROUNDS-c->round==1?"trainer":"trainers",o->name);
    football_menu_text_center(TS_WINDOW,FM_PX_SMALL,200,196+FM_TEXT_PAD+1,356,line);
}
/* The member and species the top screen's info panel shows. */
static unsigned top_member(void)
{
    const FootballCareer *c=&L.career;
    if(c->phase==FB_CAREER_SHOP){
        if(evo_cursor()>=0)return c->evo[evo_cursor()].member%22u;
        if(cursor_offer()>=2 && cursor_offer()<2+FB_SHOP_STONES && football_career_stone_target(c,cursor_offer())>=0)return (unsigned)football_career_stone_target(c,cursor_offer())%22;
        return L.member%22;
    }
    if(c->phase==FB_CAREER_EXP || c->phase==FB_CAREER_EVOLVE)return c->exp_member%22;
    return c->roster.count?c->roster.lineup[L.cursor%c->roster.count]%22:0;
}
static unsigned top_species(void)
{
    const FootballCareer *c=&L.career;
    if(c->phase==FB_CAREER_DRAFT)return L.catalog_count?L.catalog[L.cursor%L.catalog_count]:0;
    if(c->phase==FB_CAREER_EXP || c->phase==FB_CAREER_EVOLVE)return L.scratch->party[0].b.species;
    return c->roster.count?c->roster.mon[top_member()].b.species:0;
}
/* The species the highlighted evolution offer would make, 0 when the cursor is not on one that can still be bought. */
static unsigned top_after(void){return evo_cursor()>=0 && L.evo_after?L.career.evo[evo_cursor()].species:0;}
static void top_menu(void)
{
    FootballCareer *c=&L.career;char right[48],line[64];
    football_menu_top_bg(c->round);
    football_menu_panel(10,6,380,28);football_menu_text(TS_WINDOW,FM_PX_BODY,24,13,170,"Pokemon Playoff");
    if(c->phase==FB_CAREER_DRAFT)snprintf(right,sizeof right,"%s  %u/22   %.2f / 55 pt",football_slot_names[draft_slot()],c->roster.count,c->roster.cost);
    else snprintf(right,sizeof right,"Round %u / %u",c->round,FB_CAREER_ROUNDS);
    football_menu_text_right(TS_MONEY,FM_PX_BODY,376,13,190,right);
    if(c->phase==FB_CAREER_DRAFT && !L.catalog_count){
        football_menu_panel(10,40,380,150);
        football_menu_text(TS_SUMMARY_GOLD,FM_PX_BODY,26,56,348,"No unlocked base-form starters");
        football_menu_wrap(TS_WINDOW,FM_PX_BODY,26,86,348,4,"Unlock Pokemon in Classic / Endless first.");
        return;
    }
    if(c->phase==FB_CAREER_ERROR){
        football_menu_panel(10,40,380,150);
        football_menu_text(TS_SUMMARY_GOLD,FM_PX_BODY,26,56,348,"Checkpoint preserved");
        football_menu_wrap(TS_WINDOW,FM_PX_BODY,26,86,348,4,c->message);
        return;
    }
    if(c->phase==FB_CAREER_READY){opponent_card();return;}
    unsigned id=top_species(),member=top_member(),after=top_after();
    football_menu_panel(10,40,150,150);
    const rr_frame *f=football_render_front_frame(&L.renderer,0,L.ms);
    if(after){ /* an evolution offer: the Pokemon as it is, and as it would become */
        const rr_frame *g=football_render_front_frame(&L.renderer,1,L.ms);
        if(f && f->src_w && f->src_h)football_render_draw_sprite(f,46,118,fminf(62.0f/f->src_w,62.0f/f->src_h),false);
        if(g && g->src_w && g->src_h)football_render_draw_sprite(g,124,118,fminf(62.0f/g->src_w,62.0f/g->src_h),false);
        football_menu_text_center(TS_WINDOW,FM_PX_BODY,85,106,18,">");
    }
    else if(f && f->src_w && f->src_h)football_render_draw_sprite(f,85,115,fminf(108.0f/f->src_w,108.0f/f->src_h),false);
    football_menu_panel(168,40,222,150);
    if(after){snprintf(line,sizeof line,"%.15s > %.15s",name(id),name(after));football_menu_text(TS_WINDOW,FM_PX_BODY,184,49,190,line);}
    else football_menu_text(TS_WINDOW,FM_PX_BODY,184,49,c->phase==FB_CAREER_DRAFT?130:190,id?name(id):"");
    {
        /* The stats of whoever is highlighted: a member of the roster, or while drafting the species as it would be picked. */
        FootballPlayer drafting={0};
        if(c->phase==FB_CAREER_DRAFT){
            if(!draft_player(id,&drafting))drafting=(FootballPlayer){0};
            snprintf(line,sizeof line,"%.2f",gc_starter_value(L.args.profile,id));football_menu_text_right(TS_MONEY,FM_PX_BODY,374,49,60,line);
            snprintf(line,sizeof line,"Best at %s",football_position_label(drafting.position));football_menu_text(TS_STATS_LABEL,FM_PX_SMALL,184,66,90,line);
            uint8_t slots[3];uint16_t abilities[3];unsigned pick;const unsigned n=draft_abilities(id,slots,abilities,&pick);
            if(n){ /* the ability it will be drafted with, and how many it can have ("2/3": SELECT picks the next) */
                const char *ability=i18n_ability_name(abilities[pick]);
                if(n>1)snprintf(line,sizeof line,"%.18s (%u/%u)",ability && ability[0]?ability:"Ability",pick+1,n);else snprintf(line,sizeof line,"%.24s",ability && ability[0]?ability:"Ability");
                football_menu_text_right(football_weather_ability_role(abilities[pick],NULL,0,NULL,0)>=FB_ROLE_CLEARS?TS_SUMMARY_GREEN:TS_WINDOW,FM_PX_SMALL,374,66,100,line);
            }
        }
        const FootballAttributes *a=c->phase==FB_CAREER_DRAFT?&drafting.attributes:&c->roster.player[member].attributes,*b=&L.evo_player.attributes;
        static const char *const labels[8]={"SPD","AGI","STR","TAK","STA","THP","THA","CTH"};
        const unsigned values[8]={a->spd,a->agi,a->str,a->tak,a->sta,a->thp,a->tha,a->cth};
        const unsigned later[8]={b->spd,b->agi,b->str,b->tak,b->sta,b->thp,b->tha,b->cth};
        if(c->phase==FB_CAREER_LINEUP)football_menu_text_right(TS_STATS_LABEL,FM_PX_BODY,374,49,60,football_slot_names[L.cursor%22]);
        for(unsigned i=0;i<8;++i){
            float x=184+(i/4)*100,y=84+(i%4)*24;
            football_menu_text(TS_STATS_LABEL,FM_PX_SMALL,x,y,after?28:34,labels[i]);
            if(after){ /* today's value, then the evolved one: "52>67", the bar showing the evolved one */
                football_menu_bar(x+30,y+4,32,8,later[i],100);
                if(later[i]!=values[i])snprintf(line,sizeof line,"%u>%u",values[i],later[i]);else snprintf(line,sizeof line,"%u",values[i]);
                football_menu_text_right(later[i]>values[i]?TS_SUMMARY_GREEN:TS_WINDOW,FM_PX_SMALL,x+96,y,32,line);
            }else{
                football_menu_bar(x+34,y+4,40,8,values[i],100);
                snprintf(line,sizeof line,"%u",values[i]);football_menu_text_right(TS_WINDOW,FM_PX_SMALL,x+92,y,22,line);
            }
        }
    }
    football_menu_panel(10,196,380,32);
    char shop_tip[160];
    if(c->phase==FB_CAREER_SHOP){
        shop_tip[0]=0;
        if(c->message[0])snprintf(shop_tip,sizeof shop_tip,"%.90s",c->message);
        else if(evo_cursor()>=0){const FootballEvoOffer *o=&c->evo[evo_cursor()];
            snprintf(shop_tip,sizeof shop_tip,o->state==FB_EVO_OFFER?"%.20s evolves into %.20s.%s":"%.20s: %.20s.%s",name(id),o->state==FB_EVO_OFFER?name(o->species):evo_item_name(o->item),o->item>50 && o->state==FB_EVO_OFFER?" A rare item.":"");}
        else if(football_career_offer_boost(cursor_offer())>=0){
            const FootballBoost kind=(FootballBoost)football_career_offer_boost(cursor_offer());
            snprintf(shop_tip,sizeof shop_tip,"%s: +2 %s for %.14s (%u of %u). Vitamins left this round: %u.",football_career_offer_name(cursor_offer()),football_boost_name(kind),name(id),
                (unsigned)*football_roster_boost(&c->roster,kind,L.member%22),(unsigned)FB_BOOST_MAX,football_career_vitamins_left(c,cursor_offer()));
        }
        else if(cursor_offer()>=2 && cursor_offer()<2+FB_SHOP_STONES){const int holder=football_career_stone_target(c,cursor_offer());
            snprintf(shop_tip,sizeof shop_tip,holder<0?"Mega Stones require a compatible holder.":
            gc_football_is_form_item(football_career_stone_item(c,cursor_offer()))?"For %.24s: another form for one match. Select it before the next match.":
            "For %.24s. Select Mega before the next match.",holder>=0?name(c->roster.mon[holder].b.species):"");}
    }
    if(c->phase==FB_CAREER_DRAFT){
        snprintf(shop_tip,sizeof shop_tip,"Choose who plays %s. Its stats are on the right.",football_slot_titles[draft_slot()]);
        uint8_t slots[3];uint16_t abilities[3];unsigned pick;
        if(draft_abilities(id,slots,abilities,&pick)){ /* what the ability brings to the weather, for this Pokemon and for what it evolves into */
            FootballWeatherNote note;char phrase[48],later[48];football_weather_draft_note(id,slots[pick],football_roster_passive_on(L.args.profile,id),&note);
            football_weather_ability_role(note.now_ability,phrase,sizeof phrase,NULL,0);football_weather_ability_role(note.later_ability,later,sizeof later,NULL,0);
            const char *ability=i18n_ability_name(note.now_ability),*after=i18n_ability_name(note.later_ability);
            const char *once_now=note.now==FB_ROLE_USES?"":", once a game",*once_later=note.later==FB_ROLE_USES?"":", once a game"; /* a summoner or a clearer is used once a game */
            const char *passive_now=note.now_passive?"Passive ":"",*passive_later=note.later_passive?"passive ":""; /* a passive says so */
            if(note.now && note.later>note.now)snprintf(shop_tip,sizeof shop_tip,"%s%.14s: %.26s%s. As %.14s (%s%.14s): %.26s%s.",passive_now,ability?ability:"",phrase,once_now,name(note.later_species),passive_later,after?after:"",later,once_later);
            else if(note.now)snprintf(shop_tip,sizeof shop_tip,"%s%.18s: %.40s%s.",passive_now,ability?ability:"",phrase,once_now);
            else if(note.later)snprintf(shop_tip,sizeof shop_tip,"As %.14s (%s%.14s): %.40s%s.",name(note.later_species),passive_later,after?after:"",later,once_later);
        }
    }
    const char *tip=(c->phase==FB_CAREER_SHOP || c->phase==FB_CAREER_DRAFT) && shop_tip[0]?shop_tip:c->phase==FB_CAREER_ERROR?"Your checkpoint is kept exactly as it was.":c->phase==FB_CAREER_LINEUP?"Assign your lineup. Control every snap.":c->phase==FB_CAREER_SHOP?"Spend your winnings before the next round.":c->phase==FB_CAREER_EXP || c->phase==FB_CAREER_EVOLVE?"Level-ups and evolutions from the match.":"Thirteen trainers stand between you and the title.";
    football_menu_text_center(TS_WINDOW,FM_PX_SMALL,200,196+FM_TEXT_PAD+1,356,tip);
}
/* What the top screen shows of the field, put in the renderer every frame. The weather and terrain in force, but while a summon message is up the ones from
 * before the call (the field changes after the message has been told); the lightning's flash; and before the snap each player's base: green when the weather
 * and terrain help him, red when they hurt him, plain otherwise, for both teams (it waits for the message too, and goes with the snap). */
static void field_look(void)
{
    const FootballLive *m=&L.career.live;
    const bool held=L.field_ms>0 && L.career.phase==FB_CAREER_MATCH && m->phase==FB_LIVE_SET;
    const FootballField *shown=held?&m->undo_field:&m->field;
    L.renderer.weather=shown->weather;L.renderer.terrain=shown->terrain;L.renderer.flash=(float)L.flash_ms/FLASH_MS;
    const bool before_snap=L.career.phase==FB_CAREER_MATCH && (m->phase==FB_LIVE_CALL || m->phase==FB_LIVE_SET) && !L.field_ms;
    for(unsigned i=0;i<FB_RENDER_ACTOR_CAP;++i)L.renderer.base[i]=(int8_t)(before_snap?football_weather_actor_trend(m,i):0);
}
static void draw(ui_screen *s,rr_screen which)
{
    (void)s;FootballCareer *c=&L.career;if(!L.renderer.text)return;
    if(!ui_space(which==RR_TOP?UI_PHYS_TOP:UI_PHYS_BOTTOM))return;
    if(which==RR_TOP){
        if(c->phase==FB_CAREER_MATCH || c->phase==FB_CAREER_RESULT){
            field_look();
            football_live_art_top(&L.renderer,c,&L.camera,L.ms);
            if(L.field_ms && c->phase==FB_CAREER_MATCH && c->live.phase==FB_LIVE_SET)football_live_art_notice(&L.renderer,L.field_text);
        }
        else top_menu();
        return;
    }
    C2D_TextBufClear(L.renderer.text);football_menu_bottom();bottom_menu();
}
static ui_screen live_screen={.name="football-live",.flags=UI_FADE,.leave=leave,.input=input,.touch=touch,.update=update,.draw=draw};
bool football_screen_open(const football_screen_args *args)
{
    if(!args || !args->profile || !args->on_exit || L.scratch)return false;
    memset(&L,0,sizeof L);L.args=*args;L.old_speed=ui_game_speed();L.asset_offense=-1;L.receiver=-1;L.old_phase=FB_CAREER_ERROR;
    L.scratch=calloc(1,sizeof *L.scratch);if(!L.scratch)return false;
    if(!football_render_init(&L.renderer) || !football_career_new(&L.career,L.scratch,args->profile,args->entropy)){football_render_free(&L.renderer);free(L.scratch);L.scratch=NULL;return false;}
    catalog();
    if(args->persistence){int loaded=load_checkpoint();if(loaded<0){L.save_bad=true;L.career.phase=FB_CAREER_ERROR;snprintf(L.career.message,sizeof L.career.message,"Live save unavailable for this profile or unreadable. START offers deletion.");}else if(loaded>0){
        L.checkpoint=token();
        /* A checkpoint of a playoff that is over (left on the end screen, or by an older version) is not resumed: it goes, and a new draft starts. */
        if(L.career.phase==FB_CAREER_END){
            clear_checkpoint();L.checkpoint=0;
            if(!football_career_new(&L.career,L.scratch,args->profile,args->entropy)){football_render_free(&L.renderer);free(L.scratch);L.scratch=NULL;return false;}
        }
    }}
    if(L.career.phase==FB_CAREER_DRAFT && !L.career.message[0] && L.catalog_count>=22){ /* a new draft that cannot fit the budget says so */
        double cheapest=0;for(unsigned i=0;i<22;++i)cheapest+=gc_starter_value(args->profile,L.catalog[i]);
        if(cheapest>FB_ROSTER_BUDGET)snprintf(L.career.message,sizeof L.career.message,"Unlock cheaper starters or reduce Classic costs to fit 55 points.");
    }
    ui_set_game_speed(1);ui_set(&live_screen);return true;
}

#ifdef FOOTBALL_LIVE_SCREEN_TEST
const FootballCareer *football_live_screen_test_career(void){return L.scratch?&L.career:NULL;}
#endif

/* Real party_screen.c -> party.c, with rendering and unrelated summary dialog mocked.
 * The caller closes the party and restores its shop just as run_screen.c does. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gc/run.h"
#include "gc/reward.h"
#include "battle_view.h"
#include "menus.h"
#include "name_entry.h"
#include "party_screen.h"
#include "party_fake.h"
#include "ui.h"

static ui_screen shop = {.name = "shop"};
static ui_screen* stack[4] = {&shop};
static int depth = 1, picked = -1, move_slot, calls;
void ui_push(ui_screen* s) { assert(depth < 4); stack[depth++] = s; }
void ui_pop(void) { assert(depth > 1); depth--; }
ui_screen* ui_top(void) { return stack[depth - 1]; }
bool ui_space(ui_space_id s) { (void)s; return true; }
void mui_set_origin(rr_screen s, int x, int y) { (void)s; (void)x; (void)y; }
float ui_game_speed(void){return 3;}
void mui_tick(float dt) { (void)dt; }
void mui_init(void) {}
void rr_rect(float x, float y, float w, float h, rr_color c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
const char* i18n_species_name(int id) { (void)id; return "Pokemon"; }
const char* i18n_t(char* out, int n, const char* key, ...) { snprintf(out, n, "%s", key); return out; }
void bv_set_info(const char* name, const char* desc) { (void)name; (void)desc; }
/* the battle view's four Pokemon (battler 0..3): the party screen names a renamed one again */
static bv_mon view_mon[4];
bv_mon* bv_mon_of(int battler) { return &view_mon[battler]; }
static menu_mon summary_mon;static int summary_calls;
static menu_mon summary_all[PR_MAX_PARTY];static int summary_n;   /* the whole party the Summary was given: it pages through all of it */
static summary_args summary_a;static summary_events summary_e;   /* what the last Summary was opened with: the test plays its events */
void summary_open(const summary_args* a, const summary_events* e) { summary_a=*a;summary_e=*e;summary_mon=a->party[a->index];summary_calls++;summary_n=a->n;for(int i=0;i<a->n&&i<PR_MAX_PARTY;i++)summary_all[i]=a->party[i]; }
void summary_close(void) {}
bool summary_active(void) { return false; }
bool summary_input(mui_button b) { (void)b; return false; }
bool summary_touch(float x, float y) { (void)x; (void)y; return false; }
static float summary_ms;
void summary_update(float dt) { summary_ms=dt; }
void summary_draw(void) {}
/* the learn-move dialog opens the Summary itself: here it only records the Pokemon it was given (ps_learn_move) */
static menu_mon learn_mon, learn_all[PR_MAX_PARTY];
static int learn_calls, learn_n;
void learn_move_start(const learn_move_args* a, const learn_move_host* h) { (void)h; learn_mon = a->party[a->index]; learn_n = a->n; learn_calls++; for (int i = 0; i < a->n && i < PR_MAX_PARTY; i++) learn_all[i] = a->party[i]; }
/* data.pak's colour file (starter_colors.c reads it for the candy row): Charmander's candy only */
void* pak_read(const char* key, size_t* len) {
  static const char file[] = "{\"4\":[\"f8a038\",\"f8f8a0\"]}";
  if (strcmp(key, "starter-colors.json")) return NULL;
  *len = sizeof file - 1;
  void* p = malloc(*len);
  memcpy(p, file, *len);
  return p;
}
/* the text entry is a screen of its own (name_entry.c, tested by name_entry_test): here it only records how it was opened, and the test ends it */
static name_entry_args ne;
static char ne_initial[256]; /* the real screen copies the initial text when it opens (name_entry.c load_initial): the caller's buffer is gone after */
static int ne_opens, play_errors;
static ui_screen entry_stub = {.name = "name-entry"};
void name_entry_open(const name_entry_args* a) {
  ne = *a;
  if (a->initial) {
    assert(strlen(a->initial) < sizeof ne_initial);
    strcpy(ne_initial, a->initial);
    ne.initial = ne_initial;
  }
  ne_opens++;
  ui_push(&entry_stub);
}
void ui_play_error(void) { play_errors++; }

/* the design picker (fusion_design_test has it): a pair with species DESIGN_SPECIES has a choice; the test ends the picker */
static int design_species, design_opens, design_head, design_body;
static void (*design_done_cb)(bool, void*);
static void* design_arg;
bool fdes_has_choice(const menu_mon* m) { return m->fusion && m->species == design_species; }
bool fusion_design_open(const menu_mon* m, void (*on_done)(bool, void*), void* arg) {
  const uint16_t head = m->species, body = m->fusion_species;
  design_opens++, design_head = head, design_body = body, design_done_cb = on_done, design_arg = arg;
  return true;
}

static void on_pick(int slot, int move, void* arg) {
  (void)arg;
  calls++;
  picked = slot;
  move_slot = move;
  ps_close();
  assert(ui_top() == &shop);
}
static void input(ui_button b) { ui_screen* s = ui_top(); assert(s != &shop); assert(s->input(s, b)); }
static void input_refused(ui_button b) { ui_screen* s = ui_top(); assert(s != &shop); assert(!s->input(s, b)); }   /* a refused action: error sound, the input is not taken */
static gc_run run;
static void open(void) {
  picked = -1;
  ps_open_item(&run, PARTY_TM_MODIFIER, false, MOVE_ID_FLAMETHROWER, on_pick, NULL);
  assert(depth == 2 && party_active());
}
static int form_party=-1,form_index=-1,check_back;
static void form_pick(int party,int item,void* arg) {
  (void)arg;form_party=party;form_index=item;ps_close();assert(depth==1);
}
static void check_done(void* arg) {(void)arg;check_back++;ps_close();}
static void check_team_cases(void) {
  memset(&run,0,sizeof run);run.n_party=3;
  for(int k=0;k<3;k++) {
    run.party[k].b.species=SPECIES_ID_VENUSAUR;run.party[k].b.id=100+k;
    run.party[k].b.hp=k?10:0;run.party[k].b.stats[0]=10;run.party[k].b.level=5;
  }
  run.party_order[0]=2;run.party_order[1]=1;run.party_order[2]=0;
  run.screen.kind=GC_SCREEN_REWARD;
  /* Both factories use the same display name, even though the catalogue lists
   * this stone under rare only. The sorted 24-item summary must not cap actions. */
  for(int count=30;count<=PR_MAX_MODIFIERS;count=PR_MAX_MODIFIERS) {
    run.n_items=count;
    for(int k=0;k<count;k++)run.items[k]=(gc_item){.key=k%2?"FORM_CHANGE_ITEM":"RARE_FORM_CHANGE_ITEM",.arg=FORM_CHANGE_ITEM_VENUSAURITE,.stack=1,.pokemon_id=100,.form_inactive=true,.non_transferable=true};
    form_party=form_index=-1;
    ps_open_check(&run,0,form_pick,NULL,check_done,NULL);
    input(BTN_ACTION);pf_clear_text();ui_top()->draw(ui_top(),RR_BOTTOM);
    assert(pf_text_count("partyUiHandler:activate Venusaurite")>0);
    /* Up wraps to Cancel on the final page; the previous row is the last item.
     * Its option ordinal passes the MOVE and ALL code ranges at full capacity. */
    input(BTN_UP);input(BTN_UP);input(BTN_ACTION);
    assert(form_party==0&&form_index==count-1&&depth==1);
    if(count==PR_MAX_MODIFIERS)break;
  }
  run.party[0].b.level=65536;run.party[0].met_level=65536;
  run.party[0].b.base_ability=ABILITY_ID_OVERGROW;run.party[0].b.ability=ABILITY_ID_LEVITATE;
  run.party[0].b.shiny=true;run.party[0].b.variant=2;
  ps_open_check(&run,0,form_pick,NULL,check_done,NULL);
  input(BTN_ACTION);input(BTN_ACTION); /* Summary uses raw base ability, per pinned source. */
  assert(summary_mon.level==65536&&summary_mon.met_level==65536&&summary_mon.ability==ABILITY_ID_OVERGROW&&summary_mon.variant==2);
  ps_close();
  /* The same menu outside rewards is read-only; no form action is exposed. */
  run.screen.kind=GC_SCREEN_COMMAND;form_party=-1;
  ps_open_check(&run,0,form_pick,NULL,check_done,NULL);
  input(BTN_ACTION);pf_clear_text();ui_top()->draw(ui_top(),RR_BOTTOM);
  assert(!pf_text_count("partyUiHandler:activate Venusaurite"));
  input(BTN_CANCEL);input(BTN_CANCEL);assert(check_back==1&&form_party==-1&&depth==1);
}

/* Check Team's Swap (PartyOption.SWITCH, upstream 1.12.3.0): pick a member, then another: they change places in the run's party order and on the screen */
static void swap_cases(void) {
  memset(&run, 0, sizeof run);
  run.n_party = 3;
  for (int i = 0; i < 3; i++) {
    pr_pokemon* p = &run.party[i].b;
    p->id = 900 + i;
    p->is_player = true;
    p->species = SPECIES_ID_CHARIZARD;
    p->level = 11 + i;
    p->hp = p->stats[0] = 100;
    p->n_moves = 1;
    p->moves[0] = MOVE_ID_TACKLE;
    for (int j = 0; j < 4; j++) p->max_pp_override[j] = -1;
    run.party_order[i] = (int8_t)i;
    run.bt.party[0][i] = p;
  }
  run.bt.n_party[0] = 3;
  run.party[0].b.on_field = true;
  run.bt.field[0] = &run.party[0].b;
  run.screen.kind = GC_SCREEN_REWARD;
  ps_set_run(&run);
  gc_event ev;
  while (gc_run_next_event(&run, &ev)) {}

  /* the option: after Summary (the first row), one row below it */
  ps_open_check(&run, 0, form_pick, NULL, check_done, NULL);
  input(BTN_ACTION);
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);
  assert(pf_text_count("partyUiHandler:switch") == 1);
  /* B ends the pick: nothing changes */
  input(BTN_DOWN); input(BTN_ACTION);                      /* Swap on the first member */
  input(BTN_DOWN);                                         /* the cursor moves on to the second */
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);
  assert(pf_frames_with("_swap") == 1);                   /* the picked member's slot is drawn with the swap frame, and only that one */
  input(BTN_CANCEL);                                       /* B clears the pick, the screen stays */
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);
  assert(pf_frames_with("_swap") == 0);
  assert(depth == 2 && run.party_order[0] == 0 && run.party_order[1] == 1);
  input(BTN_ACTION);                                       /* the second member's options again: no pick is waiting */
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);
  assert(pf_text_count("partyUiHandler:switch") == 1);
  input(BTN_CANCEL);

  /* A on the picked member ends the pick */
  input(BTN_UP);
  input(BTN_ACTION); input(BTN_DOWN); input(BTN_ACTION);   /* the first member's Swap */
  input(BTN_ACTION);                                       /* A on the same member: the pick ends */
  assert(run.party_order[0] == 0 && run.party[0].b.on_field);
  input(BTN_DOWN); input(BTN_ACTION);                      /* the second member's options: Summary is the first row, not a swap partner */
  input(BTN_CANCEL);

  /* two members in the back swap: the Summary of the screen's slot shows the other one afterwards */
  input(BTN_ACTION); input(BTN_DOWN); input(BTN_ACTION);   /* the second member's Swap */
  input(BTN_DOWN);                                         /* the third */
  input(BTN_ACTION);
  assert(run.party_order[0] == 0 && run.party_order[1] == 2 && run.party_order[2] == 1);
  assert(run.bt.party[0][1] == &run.party[2].b && run.bt.party[0][2] == &run.party[1].b);
  assert(run.party[0].b.on_field && !gc_run_next_event(&run, &ev));   /* the lead stays, nothing is recalled */
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);                 /* the list shows the new order (levels 11, 13, 12) and the cursor went to the member picked second */
  assert(pf_text_index("11") >= 0 && pf_text_index("11") < pf_text_index("13") && pf_text_index("13") < pf_text_index("12"));
  assert(pf_frame_rank("party_slot", "_sel") == 2);
  input(BTN_UP);
  input(BTN_ACTION); input(BTN_ACTION);                    /* the second slot's Summary: the member that came to it */
  assert(summary_mon.level == 13);
  run.party[2].b.n_moves = 2; run.party[2].b.moves[1] = MOVE_ID_EMBER;
  summary_e.on_move_swap(summary_e.ctx, 1, 0, 1);         /* an edit made on that slot reaches the member that is there now (party[2]), not the one the slot had */
  assert(run.party[2].b.moves[0] == MOVE_ID_EMBER && run.party[2].b.moves[1] == MOVE_ID_TACKLE && run.party[1].b.moves[0] == MOVE_ID_TACKLE);
  summary_e.on_close(summary_e.ctx);
  assert(summary_n == 3 && summary_all[1].level == 13 && summary_all[2].level == 12 && summary_all[0].level == 11);

  /* the lead and a member in the back: the lead goes back into its ball and the order changes */
  input(BTN_UP);
  input(BTN_ACTION); input(BTN_DOWN); input(BTN_ACTION);   /* the lead's Swap */
  input(BTN_DOWN); input(BTN_DOWN);                        /* the third slot */
  input(BTN_ACTION);
  assert(run.party_order[0] == 1 && run.party_order[2] == 0 && !run.party[0].b.on_field);
  assert(gc_run_next_event(&run, &ev) && ev.kind == GC_EV_RECALL && ev.b == 0);
  ps_close();

  /* a member that cannot leave the field (the foe's Shadow Tag) is refused, from either side, with the error sound and its text */
  run.party[run.party_order[0]].b.on_field = true;
  run.bt.field[0] = &run.party[run.party_order[0]].b;
  run.n_enemy = 1;
  run.enemy[0].b.on_field = true;
  run.enemy[0].b.hp = 50;
  run.enemy[0].b.ability = ABILITY_ID_SHADOW_TAG;
  run.bt.field[2] = &run.enemy[0].b;
  run.bt.party[1][0] = &run.enemy[0].b;
  run.bt.n_party[1] = 1;
  const int before_order = run.party_order[0] * 100 + run.party_order[1] * 10 + run.party_order[2];
  ps_open_check(&run, 0, form_pick, NULL, check_done, NULL);
  input(BTN_UP);                                           /* the screen keeps the cursor of the last visit (the third slot): up to the second, up again to the lead */
  input(BTN_UP);
  const int e0 = pf_error_sounds();
  input(BTN_ACTION); input(BTN_DOWN); input_refused(BTN_ACTION);   /* the lead's Swap */
  assert(pf_error_sounds() == e0 + 1);
  assert(pf_msg_count("partyUiHandler:cannotSwitch") == 1);
  assert(run.party_order[0] * 100 + run.party_order[1] * 10 + run.party_order[2] == before_order);
  input(BTN_DOWN);
  input(BTN_ACTION); input(BTN_DOWN); input(BTN_ACTION);   /* the second member's Swap */
  input(BTN_UP);                                           /* the lead as the partner */
  input_refused(BTN_ACTION);
  assert(pf_error_sounds() == e0 + 2 && pf_msg_count("partyUiHandler:cannotSwitch") == 2 && run.party_order[0] * 100 + run.party_order[1] * 10 + run.party_order[2] == before_order);
  assert(run.party[run.party_order[0]].b.on_field);
  ps_close();

  /* two members are enough for the option */
  run.n_party = 2;
  run.bt.n_party[0] = 2;
  ps_open_check(&run, 0, form_pick, NULL, check_done, NULL);
  input(BTN_ACTION);
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);
  assert(pf_text_count("partyUiHandler:switch") == 1);
  ps_close();

  /* a party of one has nobody to swap with: no option */
  run.n_party = 1;
  run.bt.n_party[0] = 1;
  ps_open_check(&run, 0, form_pick, NULL, check_done, NULL);
  input(BTN_ACTION);
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);
  assert(!pf_text_count("partyUiHandler:switch"));
  ps_close();
}

/* The reward screens list the party in upstream's party order (a lead change in battle moves a member to the front); the callbacks
 * still speak party[] indexes, which is what game-core's choices mean. */
static int moved_src = -1, moved_count, moved_to = -2, moves;
static void on_move(int item_src, int count, int to, void* arg) {
  (void)arg;
  moved_src = item_src;
  moved_count = count;
  moved_to = to;
  moves++;
}
static void transfer_done(void* arg) { (void)arg; ps_close(); }

static void open_item(int mode, int tm_move) {
  picked = -1;
  ps_open_item(&run, mode, false, tm_move, on_pick, NULL);
  assert(depth == 2 && party_active());
}

static void order_cases(void) {
  memset(&run, 0, sizeof run);
  run.n_party = 3;
  for (int i = 0; i < 3; i++) {
    pr_pokemon* p = &run.party[i].b;
    p->id = 500 + i;
    p->species = i == 1 ? SPECIES_ID_MAGIKARP : SPECIES_ID_CHARIZARD;
    p->level = 10 + i;
    p->hp = p->stats[0] = 100;
    p->n_moves = 1;
    p->moves[0] = i == 2 ? MOVE_ID_FLAMETHROWER : MOVE_ID_TACKLE;
    for (int j = 0; j < 4; j++) p->max_pp_override[j] = -1;
  }
  /* party[2] led the last battle, then party[0], then party[1]: the screen starts with party[2] */
  run.party_order[0] = 2;
  run.party_order[1] = 0;
  run.party_order[2] = 1;
  ps_set_run(&run);

  /* an item on the slot the player sees: the first slot is party[2], the second party[0] */
  open_item(PARTY_MODIFIER, 0);
  input(BTN_ACTION); input(BTN_DOWN); input(BTN_ACTION); /* Summary */
  assert(summary_calls > 0 && summary_mon.level == 12);
  ps_close();
  open_item(PARTY_MODIFIER, 0);
  input(BTN_ACTION); input(BTN_ACTION); /* Apply */
  assert(picked == 2 && depth == 1);
  open_item(PARTY_MODIFIER, 0);
  input(BTN_DOWN); input(BTN_ACTION); input(BTN_ACTION);
  assert(picked == 0 && depth == 1);
  open_item(PARTY_MODIFIER, 0);
  input(BTN_DOWN); input(BTN_DOWN); input(BTN_ACTION); input(BTN_ACTION);
  assert(picked == 1 && depth == 1);

  /* a TM: party[2] already knows Flamethrower (first slot), party[1] is a Magikarp (last slot); only the second slot, party[0], may learn it */
  open_item(PARTY_TM_MODIFIER, MOVE_ID_FLAMETHROWER);
  input(BTN_ACTION); input(BTN_ACTION);
  assert(picked == -1 && depth == 2);
  input(BTN_DOWN); input(BTN_ACTION); input(BTN_ACTION);
  assert(picked == 0 && depth == 1);
  open_item(PARTY_TM_MODIFIER, MOVE_ID_FLAMETHROWER);
  input(BTN_DOWN); input(BTN_DOWN); input(BTN_ACTION); input(BTN_ACTION);
  assert(picked == -1 && depth == 2);
  input(BTN_CANCEL);
  assert(picked == 6 && depth == 1);

  /* Manage Items: party[0] holds the item and is the second slot; party[2] is the first slot */
  run.n_items = 1;
  run.items[0] = (gc_item){.key = "LEFTOVERS", .stack = 1, .pokemon_id = 500};
  ps_open_transfer(&run, on_move, transfer_done, NULL);
  input(BTN_DOWN); input(BTN_DOWN); /* the cursor goes through the Transfer / Discard button to the second slot */
  input(BTN_ACTION); input(BTN_ACTION); /* its item, then who gets it */
  input(BTN_UP); input(BTN_UP); input(BTN_ACTION); input(BTN_ACTION); /* the first slot: Transfer */
  assert(moves == 1 && moved_src == 0 && moved_count == 1 && moved_to == 2);
  ps_close();

  /* a party_order that is not a permutation shows storage order */
  run.party_order[0] = run.party_order[1] = run.party_order[2] = 0;
  open_item(PARTY_MODIFIER, 0);
  input(BTN_DOWN); input(BTN_ACTION); input(BTN_ACTION);
  assert(picked == 1 && depth == 1);
}
static void remember_reward_cases(void) {
  memset(&run,0,sizeof run);run.n_party=2;run.party_order[0]=1;run.party_order[1]=0;
  gc_mon*m=&run.party[1];m->b.species=SPECIES_ID_MEW;m->b.level=100;m->b.id=2;m->b.hp=100;m->b.stats[0]=100;m->b.n_moves=1;m->b.moves[0]=MOVE_ID_SPLASH;
  run.party[0].b.species=SPECIES_ID_MAGIKARP;run.party[0].b.level=5;run.party[0].b.id=1;run.party[0].b.n_moves=1;run.party[0].b.moves[0]=MOVE_ID_SPLASH;
  for(int move=1;move<pr_tm_tier_count;move++)if(pr_tm_tier[move]>=0&&!pr_moves[move].unimplemented){assert(m->n_used_tms<PR_TM_HISTORY_CAPACITY);m->used_tms[m->n_used_tms++]=move;}
  static pr_reward_memory_move rows[GC_MEMORY_MOVE_CAPACITY];int n=gc_memory_moves(&run,1,rows,GC_MEMORY_MOVE_CAPACITY);assert(n>255&&n<=512);assert(gc_memory_moves(&run,1,rows,n-1)==-1);
  int before=calls;picked=-1;
  ps_open_reward(&run,"MEMORY_MUSHROOM",false,-1,on_pick,NULL);input(BTN_ACTION);input(BTN_UP);input(BTN_UP);
  pf_clear_text();ui_top()->draw(ui_top(),RR_BOTTOM);assert(pf_text_count(menu_move_name(rows[n-1].move))>0);
  input(BTN_ACTION);assert(calls==before+1&&picked==1&&move_slot==n-1&&depth==1);
  ps_open_reward(&run,"MEMORY_MUSHROOM",false,-1,on_pick,NULL);input(BTN_CANCEL);assert(depth==1&&picked==6&&move_slot==-1);
  /* The shard uses the same real item-party path, with its own species filter. */
  m->b.species=SPECIES_ID_OGERPON;picked=-1;
  ps_open_reward(&run,"TERA_SHARD",false,POKEMON_TYPE_FIRE,on_pick,NULL);input(BTN_ACTION);input(BTN_ACTION);assert(picked==-1&&depth==2);input(BTN_CANCEL);assert(depth==1);
  m->b.species=SPECIES_ID_MEW;m->b.hp=0;picked=-1;
  ps_open_reward(&run,"TERA_SHARD",false,POKEMON_TYPE_FIRE,on_pick,NULL);input(BTN_ACTION);input(BTN_ACTION);assert(picked==1&&depth==1);
}

/* DNA Splicers: the SPLICE screen over the reward screen's party. The first pick stays, the second leaves; the screen speaks party[] indexes
 * and filters both picks with game-core's gc_fusion_pickable. */
static int fused_keep = -1, fused_donor = -1, fuse_calls, unspliced = -1;
static void on_unsplice(int party, void* arg) { (void)arg; unspliced = party; run.party[party].b.fusion_species = 0; }
static void on_fuse_pick(int keep, int donor, void* arg) {
  (void)arg;
  fuse_calls++;
  fused_keep = keep;
  fused_donor = donor;
  ps_close();
  assert(ui_top() == &shop);
}
static void open_fusion(void) {
  fused_keep = fused_donor = -1;
  ps_open_fusion(&run, on_fuse_pick, NULL);
  assert(depth == 2 && party_active());
}
static void fusion_cases(void) {
  memset(&run, 0, sizeof run);
  /* the run's system data: Charmander's line (Charizard is in the party) has 37 candy and friendship 10 of its cap, Magikarp's something else */
  static gc_system* sysdata;
  if (!sysdata) sysdata = calloc(1, sizeof *sysdata);
  assert(sysdata);
  sysdata->starters[4] = (gc_starter_entry){.candy_count = 37, .friendship = 10};
  sysdata->starters[6] = (gc_starter_entry){.candy_count = 600, .friendship = 60};
  sysdata->starters[129] = (gc_starter_entry){.candy_count = 8, .friendship = 3};
  run.sys = sysdata;
  run.n_party = 3;
  for (int i = 0; i < 3; i++) {
    pr_pokemon* p = &run.party[i].b;
    p->id = 600 + i;
    p->species = i == 1 ? SPECIES_ID_MAGIKARP : SPECIES_ID_CHARIZARD;
    p->level = 20 + i;
    p->hp = p->stats[0] = 100;
    p->n_moves = 1;
    p->moves[0] = MOVE_ID_TACKLE;
    for (int j = 0; j < 4; j++) p->max_pp_override[j] = -1;
  }
  /* the run's part of each member (the Summary's Stats and Profile pages): the ball, the luck, the exp; wave 100 puts the level cap (84) above all three levels */
  run.wave = 100;
  run.party[0].pokeball = 2, run.party[0].luck = 1, run.party[0].fusion_luck = 2, run.party[0].exp = 8000;
  run.party[1].pokeball = 4, run.party[1].luck = 0, run.party[1].exp = 10500;
  run.party[2].pokeball = 1, run.party[2].luck = 2, run.party[2].fusion_luck = 6, run.party[2].exp = 10000;
  run.party[0].b.tera_type = POKEMON_TYPE_GRASS, run.party[2].b.tera_type = POKEMON_TYPE_WATER;
  /* the screen lists party[2], party[0], party[1] */
  run.party_order[0] = 2;
  run.party_order[1] = 0;
  run.party_order[2] = 1;
  run.screen.kind = GC_SCREEN_REWARD;
  ps_set_run(&run);

  /* pick the first slot, then the second one: party[2] stays, party[0] goes */
  open_fusion();
  input(BTN_ACTION); input(BTN_ACTION);                    /* the options, Apply */
  assert(fuse_calls == 0 && depth == 2);
  input(BTN_DOWN); input(BTN_ACTION);                      /* the options of the second pick */
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);
  assert(pf_text_count("Splice") == 1);
  input(BTN_ACTION);                                       /* Splice */
  assert(fuse_calls == 1 && fused_keep == 2 && fused_donor == 0 && depth == 1);

  /* the other direction, over the last slot */
  open_fusion();
  input(BTN_DOWN); input(BTN_DOWN); input(BTN_ACTION); input(BTN_ACTION);   /* party[1] first */
  input(BTN_UP); input(BTN_ACTION); input(BTN_ACTION);                      /* party[0] second */
  assert(fuse_calls == 2 && fused_keep == 1 && fused_donor == 0 && depth == 1);

  /* B while the second one is being chosen goes back to the first pick; B again leaves the screen */
  open_fusion();
  input(BTN_ACTION); input(BTN_ACTION);
  input(BTN_CANCEL);
  assert(fuse_calls == 2 && depth == 2);
  input(BTN_CANCEL);
  assert(fuse_calls == 3 && fused_keep == 6 && depth == 1);
  open_fusion();
  assert(ui_top()->touch(ui_top(), 291, 194));            /* the Cancel button */
  assert(fuse_calls == 4 && fused_keep == 6 && depth == 1);

  /* a Pokemon that is fused already has no effect, as the first pick and as the second */
  run.party[0].b.fusion_species = SPECIES_ID_BULBASAUR;    /* the second slot */
  run.party[0].fusion_shiny = true;
  run.party[0].fusion_variant = 2;
  run.party[0].b.fusion_form = 1;
  open_fusion();
  input(BTN_DOWN); input(BTN_ACTION); input(BTN_ACTION);   /* it first */
  assert(fuse_calls == 4 && depth == 2);
  ps_close();
  open_fusion();
  input(BTN_ACTION); input(BTN_ACTION);                    /* party[2] first: fine */
  input(BTN_DOWN); input(BTN_ACTION); input(BTN_ACTION);   /* the fused one second */
  assert(fuse_calls == 4 && depth == 2);
  /* a fainted one in a Hardcore run */
  ps_close();
  run.party[0].b.fusion_species = 0;
  run.run.has_challenges = true;
  run.run.challenge_flags = 1u << CHALLENGES_HARDCORE;
  run.party[1].b.hp = 0;
  open_fusion();
  input(BTN_ACTION); input(BTN_ACTION);                    /* party[2] first */
  input(BTN_DOWN); input(BTN_DOWN); input(BTN_ACTION); input(BTN_ACTION);   /* the fainted party[1] second */
  assert(fuse_calls == 4 && depth == 2);
  ps_close();
  run.run.has_challenges = false;
  run.party[1].b.hp = 100;

  /* a fused member shows its other half in the menus, and has no Unsplice option unless the host unsplices (ps_set_unsplice) */
  run.party[0].b.fusion_species = SPECIES_ID_BULBASAUR;
  /* the Magikarp is fused with a Shedinja and has a Fire tera type of its own: getTeraType() says Bug */
  run.party[1].b.fusion_species = SPECIES_ID_SHEDINJA;
  run.party[1].b.tera_type = POKEMON_TYPE_FIRE;
  open_fusion();
  memset(&summary_mon, 0, sizeof summary_mon);
  input(BTN_DOWN); input(BTN_ACTION);                      /* the options of the fused one (the second slot) */
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);
  assert(!pf_text_count("Unsplice"));
  input(BTN_DOWN); input(BTN_ACTION);                      /* Summary */
  assert(summary_mon.fusion && summary_mon.fusion_species == SPECIES_ID_BULBASAUR && summary_mon.fusion_form == 1);
  assert(summary_mon.fusion_shiny && summary_mon.fusion_variant == 2);
  /* the candy row: the root species' (Charizard's is Charmander's), the run's system data, the colour file's tints */
  assert(summary_mon.candy_count == 37 && summary_mon.starter_friendship == 10 && summary_mon.friendship_cap == 75);
  assert(summary_mon.candy_colors[0] == 0xf8a038 && summary_mon.candy_colors[1] == 0xf8f8a0);
  /* every member it can page to has its own: the last of the three is the Magikarp (cost 4: a cap of 100; the colour file does not list it: white) */
  assert(summary_n == 3 && summary_all[0].candy_count == 37 && summary_all[1].candy_count == 37 && summary_all[2].species == SPECIES_ID_MAGIKARP);
  assert(summary_all[2].candy_count == 8 && summary_all[2].starter_friendship == 3 && summary_all[2].friendship_cap == 100 && summary_all[2].candy_colors[0] == 0xFFFFFF);
  /* the profile's: no wins, no Tera achievement */
  assert(!summary_mon.champion && !summary_mon.show_tera);
  /* the run's: the list order is party[2], party[0], party[1]; party[0] is fused (its luck 1 + the fusion half's 2), party[2] is not (its fusion luck 6 stays out) */
  assert(summary_mon.pokeball == 2 && summary_mon.luck == 3 && summary_mon.exp == 8000);
  /* Charizard (Medium Slow) level 20 holds 7174 points at its start and 8350 at the next level's: 350 to go, 826 of 1176 through */
  assert(summary_mon.next_lv_exp == 350 && fabs(summary_mon.exp_ratio - 826.0 / 1176) < 1e-5);
  assert(summary_all[0].pokeball == 1 && summary_all[0].luck == 2 && summary_all[0].exp == 10000);
  assert(summary_all[2].pokeball == 4 && summary_all[2].luck == 0 && summary_all[2].exp == 10500);
  assert(summary_all[2].tera_type == POKEMON_TYPE_BUG && summary_all[0].tera_type == run.party[2].b.tera_type);   /* the Tera type as getTeraType() gives it */
  for (int i = 0; i < 3; i++) {   /* the points to the next level and the bar are the battle's EXP bar's, below the cap */
    const gc_mon* g = &run.party[i == 0 ? 2 : i == 1 ? 0 : 1];
    assert(summary_all[i].next_lv_exp > 0 && summary_all[i].next_lv_exp == (uint32_t)gc_exp_to_next_level(g));
    assert(summary_all[i].exp_ratio > 0 && summary_all[i].exp_ratio < 1 && summary_all[i].exp_ratio == (float)gc_exp_level_fraction(g));
  }
  ps_close();
  /* the battle's party screen shows it too */
  run.bt.n_party[0] = 3;
  for (int i = 0; i < 3; i++) run.bt.party[0][i] = &run.party[i].b;
  memset(&summary_mon, 0, sizeof summary_mon);
  ps_open(&run.bt, PS_SWITCH, on_pick, NULL);
  input(BTN_ACTION); input(BTN_ACTION);                    /* party[0]'s summary */
  assert(summary_mon.fusion && summary_mon.fusion_species == SPECIES_ID_BULBASAUR && summary_mon.fusion_form == 1);
  assert(summary_mon.fusion_shiny && summary_mon.fusion_variant == 2);
  assert(summary_mon.candy_count == 37 && summary_mon.starter_friendship == 10 && summary_mon.friendship_cap == 75);
  assert(summary_mon.candy_colors[0] == 0xf8a038 && summary_mon.candy_colors[1] == 0xf8f8a0);
  assert(summary_n == 3 && summary_all[2].species == SPECIES_ID_CHARIZARD && summary_all[2].candy_count == 37 && summary_all[2].candy_colors[0] == 0xf8a038);   /* the last one too */
  /* the battle's list is the run's order: party[0], party[1], party[2] */
  assert(summary_all[0].pokeball == 2 && summary_all[0].luck == 3 && summary_all[0].exp == 8000);
  assert(summary_all[1].pokeball == 4 && summary_all[1].luck == 0 && summary_all[1].exp == 10500);
  assert(summary_all[1].tera_type == POKEMON_TYPE_BUG && summary_all[0].tera_type == run.party[0].b.tera_type);
  assert(summary_all[2].pokeball == 1 && summary_all[2].luck == 2 && summary_all[2].exp == 10000);
  for (int i = 0; i < 3; i++) {
    assert(summary_all[i].next_lv_exp > 0 && summary_all[i].next_lv_exp == (uint32_t)gc_exp_to_next_level(&run.party[i]));
    assert(summary_all[i].exp_ratio == (float)gc_exp_level_fraction(&run.party[i]));
  }
  ps_close();
  /* the Summary of another slot has its own root's numbers (Magikarp's; the colour file does not list it: white) */
  ps_open(&run.bt, PS_SWITCH, on_pick, NULL);
  input(BTN_DOWN); input(BTN_ACTION); input(BTN_DOWN); input(BTN_ACTION);   /* the second slot (party[1]): Send out, Summary */
  assert(summary_mon.species == SPECIES_ID_MAGIKARP && summary_mon.candy_count == 8 && summary_mon.starter_friendship == 3 && summary_mon.friendship_cap == 100);   /* Magikarp's cost is 4 */
  assert(summary_mon.candy_colors[0] == 0xFFFFFF && summary_mon.candy_colors[1] == 0xFFFFFF);
  ps_close();
  /* the learn-move dialog's Summary: its party is built by ps_learn_move */
  {
    ps_learn_host lh;
    memset(&lh, 0, sizeof lh);
    learn_calls = 0;
    ps_learn_move(&run.bt, 0, MOVE_ID_SPLASH, 1, &lh);
    assert(learn_calls == 1 && learn_n == 3 && learn_mon.species == SPECIES_ID_CHARIZARD);
    assert(learn_mon.candy_count == 37 && learn_mon.starter_friendship == 10 && learn_mon.friendship_cap == 75);
    assert(learn_mon.candy_colors[0] == 0xf8a038 && learn_mon.candy_colors[1] == 0xf8f8a0);
    assert(learn_all[1].species == SPECIES_ID_MAGIKARP && learn_all[1].candy_count == 8 && learn_all[2].species == SPECIES_ID_CHARIZARD && learn_all[2].candy_count == 37);   /* all three, the last included */
    assert(learn_all[1].tera_type == POKEMON_TYPE_BUG && learn_all[0].tera_type == run.party[0].b.tera_type);
    assert(learn_all[0].pokeball == 2 && learn_all[0].luck == 3 && learn_all[0].exp == 8000 && learn_all[0].next_lv_exp == (uint32_t)gc_exp_to_next_level(&run.party[0]));
    assert(learn_all[2].pokeball == 1 && learn_all[2].luck == 2 && learn_all[2].exp == 10000 && learn_all[2].exp_ratio == (float)gc_exp_level_fraction(&run.party[2]));
  }
  run.party[1].b.fusion_species = 0;
  /* a run with no system data (a run that does not record) still gets the tints, and no numbers */
  run.sys = NULL;
  memset(&summary_mon, 0, sizeof summary_mon);
  ps_open(&run.bt, PS_SWITCH, on_pick, NULL);
  input(BTN_ACTION); input(BTN_ACTION);
  assert(summary_mon.candy_count == 0 && summary_mon.starter_friendship == 0 && summary_mon.friendship_cap == 0);
  assert(summary_mon.candy_colors[0] == 0xf8a038);
  ps_close();
  /* and with no run at all (ps_set_run(NULL): the battle's switch screen outside a run) */
  ps_set_run(NULL);
  memset(&summary_mon, 0, sizeof summary_mon);
  ps_open(&run.bt, PS_SWITCH, on_pick, NULL);
  input(BTN_ACTION); input(BTN_ACTION);
  assert(summary_mon.species == SPECIES_ID_CHARIZARD && summary_mon.candy_count == 0 && summary_mon.starter_friendship == 0 && summary_mon.friendship_cap == 0);
  assert(summary_mon.candy_colors[0] == 0xf8a038);
  ps_close();
  ps_set_run(&run);
  run.sys = sysdata;
  /* with the host's unsplice the option is there; confirming it hands the host the member's party[] index and the screen lists the run again */
  unspliced = -1;
  ps_set_unsplice(on_unsplice, NULL);
  open_fusion();
  input(BTN_DOWN); input(BTN_ACTION);
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);
  assert(pf_text_count("Unsplice"));
  input(BTN_DOWN); input(BTN_DOWN); input(BTN_DOWN); input(BTN_ACTION);   /* Apply, Summary, Rename, Unsplice: "Do you really want to unsplice...?" */
  for (int i = 0; i < 4 && unspliced < 0; i++) input(BTN_ACTION);   /* the question, then its Yes */
  assert(unspliced == 0);                                      /* the fused one, as party[] index */
  assert(run.party[0].b.fusion_species == 0);
  assert(pf_msg_count("Was reverted.") == 1 && depth == 2);   /* it says so, and the screen stays */
  ps_close();
  assert(ui_top() == &shop);
  unspliced = -1;
  open_fusion();                                              /* the callback went with the screen */
  input(BTN_DOWN); input(BTN_ACTION);
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);
  assert(!pf_text_count("Unsplice"));
  ps_close();
  /* reward Check Team: the same option for a fused member (Release stays unported there), and the list is built again after it */
  run.party[0].b.fusion_species = SPECIES_ID_BULBASAUR;
  run.screen.kind = GC_SCREEN_REWARD;
  unspliced = -1;
  ps_set_unsplice(on_unsplice, NULL);
  ps_open_check(&run, 0, form_pick, NULL, check_done, NULL);
  input(BTN_ACTION);                                           /* the fused one (the cursor starts on it): its options */
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);
  assert(pf_text_count("Unsplice") && !pf_text_count("partyUiHandler:release"));
  input(BTN_DOWN); input(BTN_DOWN); input(BTN_DOWN); input(BTN_ACTION);   /* Summary, Swap, Rename, Unsplice */
  for (int i = 0; i < 4 && unspliced < 0; i++) input(BTN_ACTION);
  assert(unspliced == 0 && run.party[0].b.fusion_species == 0 && pf_msg_count("Was reverted.") == 2 && depth == 2);
  ps_close();
}
/* Design (the port's own): after Rename, only for a fusion with several pictures; the picker gets the pair and the party works again afterwards */
static void design_cases(void) {
  run.party[0].b.fusion_species = SPECIES_ID_BULBASAUR;
  design_species = run.party[0].b.species;
  ps_open_check(&run, 0, form_pick, NULL, check_done, NULL);
  input(BTN_ACTION);
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);
  assert(pf_text_count("partyUiHandler:design") == 1);
  assert(pf_text_index("partyUiHandler:rename") < pf_text_index("partyUiHandler:design"));
  input(BTN_DOWN); input(BTN_DOWN); input(BTN_DOWN); input(BTN_ACTION);     /* Summary, Swap, Rename, Design */
  assert(design_opens == 1 && design_head == design_species && design_body == SPECIES_ID_BULBASAUR);
  assert(!ui_top()->input(ui_top(), BTN_ACTION));                             /* the party waits while the picker is open */
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);
  assert(design_opens == 1 && pf_text_count("Summary") == 0);
  design_done_cb(true, design_arg);
  input(BTN_ACTION);
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);
  assert(pf_text_count("partyUiHandler:design") == 1);
  ps_close();
  design_species = 0;                                                         /* one picture, or none: no option */
  ps_open_check(&run, 0, form_pick, NULL, check_done, NULL);
  input(BTN_ACTION);
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);
  assert(pf_text_count("partyUiHandler:rename") == 1 && pf_text_count("partyUiHandler:design") == 0);
  ps_close();
  run.party[0].b.fusion_species = 0;
}
/* Classic (Fusion)'s options on Check Team: Fuse for a single Pokemon with somebody to fuse with, Unfuse and Reverse for a fusion, none without the host.
 * The host gets the party[] index; the screen waits, and ps_resume gives it back */
static int op_member = -1, op_kind = -1;
static void on_op(int party, ps_op op, void* arg) { assert(arg == &op_member); op_member = party, op_kind = op; }
static void options(int slot) {
  ps_open_check(&run, slot, form_pick, NULL, check_done, NULL);
  input(BTN_ACTION);
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);
}
static void fusion_mode_cases(void) {
  assert(run.n_party >= 2 && !run.party[0].b.fusion_species && !run.party[1].b.fusion_species);
  run.party[1].b.fusion_species = SPECIES_ID_BULBASAUR;
  options(0);
  assert(!pf_text_count("partyUiHandler:fuse") && !pf_text_count("partyUiHandler:unfuse") && !pf_text_count("partyUiHandler:reverse"));
  ps_close();
  for (int k = 0; k < 3; k++) {
    const int slot = k > 0;
    ps_set_fusion_ops(on_op, &op_member);
    options(slot);
    assert(pf_text_count("partyUiHandler:fuse") == !slot && pf_text_count("partyUiHandler:unfuse") == slot && pf_text_count("partyUiHandler:reverse") == slot);
    assert(!pf_text_count("Unsplice"));
    op_member = op_kind = -1;
    for (int i = 0; i < 3 + (k == 2); i++) input(BTN_DOWN);                   /* Summary, Swap, Rename, then these */
    input(BTN_ACTION);
    assert(op_member == slot && op_kind == (k == 0 ? PS_OP_FUSE : k == 1 ? PS_OP_UNFUSE : PS_OP_REVERSE));
    op_member = -1;
    assert(!ui_top()->input(ui_top(), BTN_ACTION) && op_member < 0);          /* it waits for the answer */
    ps_resume();
    input(BTN_ACTION);
    pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);
    assert(pf_text_count("partyUiHandler:rename") == 1);
    ps_close();
  }
  options(0);                                                                 /* the callback went with the screen */
  assert(!pf_text_count("partyUiHandler:fuse"));
  ps_close();
  run.party[1].b.fusion_species = 0;
  const int n = run.n_party;                                                  /* alone: nobody to fuse with */
  run.n_party = 1;
  ps_set_fusion_ops(on_op, &op_member);
  options(0);
  assert(!pf_text_count("partyUiHandler:fuse"));
  ps_close();
  run.n_party = n;
}
/* Rename (processRenameOption): the option is in the common options after Summary, the form starts with the name the Pokemon shows, the nickname
 * goes to the right member (the reward screens list the party order, the battle's switch screen battle-core's), an empty text clears it, cancelling
 * and a text the run does not keep leave it as it was, and the party works again afterwards. */
static void rename_cases(void) {
  memset(&run, 0, sizeof run);
  run.n_party = 3;
  for (int k = 0; k < 3; k++) {
    run.party[k].b.species = SPECIES_ID_VENUSAUR;
    run.party[k].b.id = 100 + k;
    run.party[k].b.hp = run.party[k].b.stats[0] = 10;
    run.party[k].b.level = 5;
  }
  run.party_order[0] = 2; run.party_order[1] = 1; run.party_order[2] = 0;   /* slot 0 is party[2]; the cursor is a party[] index, so 2 starts on slot 0 */
  run.screen.kind = GC_SCREEN_COMMAND;
  ps_open_check(&run, 2, form_pick, NULL, check_done, NULL);
  assert(depth == 2);
  input(BTN_ACTION);
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);
  assert(pf_text_count("Summary") == 1 && pf_text_count("partyUiHandler:rename") == 1);
  input(BTN_DOWN); input(BTN_DOWN); input(BTN_ACTION);                      /* Summary, Swap, Rename */
  assert(ne_opens == 1 && depth == 3 && ui_top() == &entry_stub);
  assert(!strcmp(ne.title_key, "menu:renamePokemon") && !strcmp(ne.label_key, "menu:nickname") && !strcmp(ne.ok_key, "menu:rename") &&
         !strcmp(ne.cancel_key, "menu:cancel") && ne.max_chars == PR_NICKNAME_MAX_CHARS && ne.overlay);
  assert(ne.initial && !strcmp(ne.initial, "Pokemon"));                      /* the species name: the Pokemon has no nickname yet */
  ne.on_done("Sparky", ne.arg);
  assert(depth == 2 && ui_top() != &entry_stub);                             /* the entry is popped, the party is under it */
  assert(!strcmp(run.party[2].b.nickname, "Sparky") && !run.party[0].b.nickname[0] && !run.party[1].b.nickname[0]);
  pf_clear_text(); ui_top()->draw(ui_top(), RR_BOTTOM);                      /* the list lists the new name */
  assert(pf_text_count("Sparky") == 1);
  summary_mon.name[0] = 0;
  input(BTN_ACTION); input(BTN_ACTION);                                      /* the party takes input again: Summary of the same member */
  assert(!strcmp(summary_mon.name, "Sparky"));
  ps_close();                                                                /* the list is built again by the next opening */
  ps_open_check(&run, 2, form_pick, NULL, check_done, NULL);
  input(BTN_ACTION); input(BTN_ACTION);
  assert(!strcmp(summary_mon.name, "Sparky") && !summary_mon.fusion);
  ps_close();                                                                /* the summary leaves the party waiting (the fake never closes it) */
  ps_open_check(&run, 2, form_pick, NULL, check_done, NULL);
  /* the form starts with the nickname now; cancelling changes nothing */
  input(BTN_ACTION); input(BTN_DOWN); input(BTN_DOWN); input(BTN_ACTION);
  assert(ne_opens == 2 && !strcmp(ne.initial, "Sparky"));
  ne.on_done(NULL, ne.arg);
  assert(depth == 2 && !strcmp(run.party[2].b.nickname, "Sparky") && play_errors == 0);
  /* a text the run does not keep (longer than 20 characters): the error sound, the nickname stays */
  input(BTN_ACTION); input(BTN_DOWN); input(BTN_DOWN); input(BTN_ACTION);
  ne.on_done("123456789012345678901", ne.arg);
  assert(depth == 2 && !strcmp(run.party[2].b.nickname, "Sparky") && play_errors == 1);
  /* an empty text clears it, as an empty submit does upstream: the species name is shown again */
  input(BTN_ACTION); input(BTN_DOWN); input(BTN_DOWN); input(BTN_ACTION);
  ne.on_done("", ne.arg);
  assert(depth == 2 && !run.party[2].b.nickname[0]);
  summary_mon.name[0] = 0;
  input(BTN_ACTION); input(BTN_ACTION);
  assert(!strcmp(summary_mon.name, "Pokemon"));
  ps_close();
  assert(depth == 1);

  /* the battle's switch screen: battle-core's order, the active Pokemon first (here storage 1, then 0 and 2) */
  run.bt.n_party[0] = 3;
  run.bt.party[0][0] = &run.party[1].b; run.bt.party[0][1] = &run.party[0].b; run.bt.party[0][2] = &run.party[2].b;
  memset(view_mon, 0, sizeof view_mon);                                      /* the battle view: party[1] on the field (id 101), party[0] behind a disguise */
  view_mon[0] = (bv_mon){.species = SPECIES_ID_VENUSAUR, .pokemon_id = 101, .identity_known = true};
  view_mon[1] = (bv_mon){.species = SPECIES_ID_VENUSAUR, .pokemon_id = 100, .identity_known = true, .illusion = true};
  view_mon[2] = (bv_mon){.species = SPECIES_ID_VENUSAUR, .pokemon_id = 555, .identity_known = true};
  strcpy(view_mon[0].name, "Pokemon"); strcpy(view_mon[1].name, "Disguise"); strcpy(view_mon[2].name, "Foe");
  ps_open(&run.bt, PS_SWITCH, on_pick, NULL);
  input(BTN_ACTION);                                                         /* the active one has no Send out: Summary, Rename */
  input(BTN_DOWN); input(BTN_ACTION);
  assert(ne_opens == 5 && ne.overlay && depth == 3);
  ne.on_done("Zappy", ne.arg);
  assert(depth == 2 && !strcmp(run.party[1].b.nickname, "Zappy") && !run.party[0].b.nickname[0] && !run.party[2].b.nickname[0]);
  assert(!strcmp(view_mon[0].name, "Zappy") && !strcmp(view_mon[1].name, "Disguise") && !strcmp(view_mon[2].name, "Foe"));   /* the info box of that Pokemon only */
  summary_mon.name[0] = 0;
  input(BTN_ACTION); input(BTN_ACTION);
  assert(!strcmp(summary_mon.name, "Zappy"));
  ps_close();
  ps_open(&run.bt, PS_SWITCH, on_pick, NULL);
  input(BTN_DOWN); input(BTN_ACTION);                                        /* the second slot (party[0]): Send out, Summary, Rename */
  input(BTN_DOWN); input(BTN_DOWN); input(BTN_ACTION);
  assert(ne_opens == 6 && !strcmp(ne.initial, "Pokemon"));
  ne.on_done("Ace", ne.arg);
  assert(!strcmp(run.party[0].b.nickname, "Ace") && !strcmp(run.party[1].b.nickname, "Zappy") && !run.party[2].b.nickname[0]);
  assert(!strcmp(view_mon[1].name, "Disguise") && !strcmp(view_mon[0].name, "Zappy"));                                      /* a disguise keeps hiding it */
  ps_close();
  assert(depth == 1);
  ps_open(&run.bt, PS_SWITCH, on_pick, NULL);                                /* clearing it names the info box by the species again */
  input(BTN_ACTION); input(BTN_DOWN); input(BTN_ACTION);
  ne.on_done("", ne.arg);
  assert(!run.party[1].b.nickname[0] && !strcmp(view_mon[0].name, "Pokemon") && !strcmp(view_mon[1].name, "Disguise"));
  ps_close();
  assert(depth == 1);

  /* a 20-character nickname of four-byte characters fits a menu's name */
  memset(&run.party[0].b.nickname, 0, sizeof run.party[0].b.nickname);
  for (int i = 0; i < 10; i++) strcat(run.party[0].b.nickname, "\xF0\x9F\x94\xA5");   /* ten emoji: 20 UTF-16 units, 40 bytes */
  for (int i = 0; i < 20; i++) run.party[2].b.nickname[i] = 'a' + i % 26;
  ps_open_check(&run, 2, form_pick, NULL, check_done, NULL);
  input(BTN_ACTION); input(BTN_ACTION);
  assert(!strcmp(summary_mon.name, run.party[2].b.nickname) && strlen(summary_mon.name) == 20);
  ps_close();
}

/* Hardcore (PartyUiHandler.updateOptionsHardcore): a fainted member offers nothing but Cancel on an item screen, its held items on the
 * transfer screen, and Release alone on a catch's release prompt; a member that is not fainted, and every member without Hardcore, keep
 * the usual options */
static int opt_text(const char* key) { ui_screen* s = ui_top(); pf_clear_text(); s->draw(s, RR_BOTTOM); return pf_text_count(key); }
static void hardcore_cases(void) {
  memset(&run, 0, sizeof run);
  run.n_party = 2;
  for (int i = 0; i < 2; i++) {
    pr_pokemon* p = &run.party[i].b;
    p->id = 700 + i;
    p->species = SPECIES_ID_CHARIZARD;
    p->level = 30;
    p->hp = i == 0 ? 0 : 100;
    p->stats[0] = 100;
    p->n_moves = 1;
    p->moves[0] = MOVE_ID_TACKLE;
    for (int j = 0; j < 4; j++) p->max_pp_override[j] = -1;
    run.party_order[i] = (int8_t)i;
  }
  run.bt.n_party[0] = 2;
  for (int i = 0; i < 2; i++) run.bt.party[0][i] = &run.party[i].b;
  ps_set_run(&run);
  for (int hardcore = 0; hardcore < 2; hardcore++) {
    run.run.mode = GAME_MODES_CHALLENGE;
    run.run.has_challenges = hardcore;
    run.run.challenge_flags = hardcore ? 1u << CHALLENGES_HARDCORE : 0;
    run.bt.challenge_flags = run.run.challenge_flags;
    /* an Ether on the fainted first slot: its moves only without Hardcore */
    open_item(PARTY_MOVE_MODIFIER, 0);
    input(BTN_ACTION);
    assert(opt_text("Tackle") == !hardcore && opt_text("Cancel") == 1);
    input(BTN_ACTION);   /* Tackle, or Cancel back to the list */
    assert(hardcore ? picked == -1 && depth == 2 : picked == 0 && move_slot == 0 && depth == 1);
    if (hardcore) {
      input(BTN_DOWN); input(BTN_ACTION);   /* the member that is not fainted keeps its moves */
      assert(opt_text("Tackle") == 1);
      input(BTN_ACTION);
      assert(picked == 1 && depth == 1);
    }
    /* Apply (a potion, a vitamin): likewise */
    open_item(PARTY_MODIFIER, 0);
    input(BTN_ACTION);
    assert(opt_text("Apply") == !hardcore);
    input(BTN_CANCEL); input(BTN_CANCEL);
    assert(picked == 6 && depth == 1);
    /* a catch with a full party: Release alone for the fainted member */
    ps_open(&run.bt, PS_RELEASE, on_pick, NULL);
    input(BTN_ACTION);
    assert(opt_text("partyUiHandler:release") == 1 && opt_text("Summary") == !hardcore);
    ps_close();
  }
  memset(&run, 0, sizeof run);
}


/* the Summary's moves page between waves (Swap Move, Forget Move): the screen's events change the run's Pokemon and the party the Summary pages through */
static void move_edit_cases(void) {
  memset(&run, 0, sizeof run);
  run.n_party = 3;
  for (int i = 0; i < 3; i++) {
    pr_pokemon* p = &run.party[i].b;
    p->id = 700 + i;
    p->species = SPECIES_ID_CHARIZARD;
    p->level = 30;
    p->hp = p->stats[0] = 100;
    p->n_moves = 4;
    for (int j = 0; j < 4; j++) {
      p->moves[j] = (uint16_t)(MOVE_ID_TACKLE + j + 10 * i);
      p->pp_used[j] = (uint8_t)(j + 1);
      p->max_pp_override[j] = -1;
    }
  }
  run.party_order[0] = 2; run.party_order[1] = 0; run.party_order[2] = 1;   /* the screen's second slot is party[0] */
  ps_set_run(&run);

  /* a reward-phase screen: the Summary is told to offer Forget Move */
  open_item(PARTY_MODIFIER, 0);
  input(BTN_DOWN); input(BTN_ACTION); input(BTN_DOWN); input(BTN_ACTION);   /* the second slot, Summary */
  assert(summary_a.in_reward_phase && summary_a.index == 1 && summary_a.party[1].nmoves == 4 && summary_e.on_move_forget && summary_e.on_move_swap);
  summary_e.on_move_swap(summary_e.ctx, 1, 0, 3);
  assert(run.party[0].b.moves[0] == MOVE_ID_TACKLE + 3 && run.party[0].b.moves[3] == MOVE_ID_TACKLE);
  assert(run.party[0].b.pp_used[0] == 4 && run.party[0].b.pp_used[3] == 1);
  assert(run.party[2].b.moves[0] == MOVE_ID_TACKLE + 20 && run.party[1].b.moves[0] == MOVE_ID_TACKLE + 10);   /* the others stay */
  assert(summary_a.party[1].moves[0].id == MOVE_ID_TACKLE + 3 && summary_a.party[1].moves[3].id == MOVE_ID_TACKLE);   /* the Summary's own list follows */
  summary_e.on_move_forget(summary_e.ctx, 1, 1);
  assert(run.party[0].b.n_moves == 3 && run.party[0].b.moves[0] == MOVE_ID_TACKLE + 3 && run.party[0].b.moves[1] == MOVE_ID_TACKLE + 2
         && run.party[0].b.moves[2] == MOVE_ID_TACKLE && run.party[0].b.moves[3] == 0);
  assert(summary_a.party[1].nmoves == 3 && summary_a.party[1].moves[1].id == MOVE_ID_TACKLE + 2 && summary_a.party[1].moves[2].id == MOVE_ID_TACKLE);
  assert(run.party[2].b.n_moves == 4 && run.party[1].b.n_moves == 4);
  summary_e.on_close(summary_e.ctx);   /* back to the party screen: it lists the new moveset too */
  assert(party_active());
  ps_close();

  /* a bad call changes nothing: a slot past the party */
  open_item(PARTY_MODIFIER, 0);
  input(BTN_ACTION); input(BTN_ACTION);   /* the first slot is party[2]'s */
  summary_e.on_move_forget(summary_e.ctx, 5, 0);
  summary_e.on_move_swap(summary_e.ctx, 5, 0, 1);
  assert(run.party[2].b.n_moves == 4 && run.party[2].b.moves[0] == MOVE_ID_TACKLE + 20);
  ps_close();

  /* the battle's switch screen never offers it and never changes a moveset (a Pokemon in a battle has choices queued by position) */
  run.bt.n_party[0] = 3;
  for (int i = 0; i < 3; i++) run.bt.party[0][i] = &run.party[i].b;
  ps_open(&run.bt, PS_SWITCH, on_pick, NULL);
  input(BTN_ACTION); input(BTN_ACTION);   /* Summary */
  assert(!summary_a.in_reward_phase);
  static pr_pokemon snap[3];
  for (int i = 0; i < 3; i++) snap[i] = run.party[i].b;
  for (int slot = 0; slot < 3; slot++) {
    summary_e.on_move_swap(summary_e.ctx, slot, 0, 1);
    summary_e.on_move_forget(summary_e.ctx, slot, 0);
  }
  for (int i = 0; i < 3; i++) assert(!memcmp(&snap[i], &run.party[i].b, sizeof snap[i]));
  ps_close();

  /* Check Team outside the reward phase (the wave's command screen) is not one either, and inside it is */
  for (int reward = 0; reward < 2; reward++) {
    run.screen.kind = reward ? GC_SCREEN_REWARD : GC_SCREEN_COMMAND;
    const int before = summary_calls;
    ps_open_check(&run, 0, form_pick, NULL, check_done, NULL);
    input(BTN_ACTION); input(BTN_ACTION);   /* options, Summary (the first row) */
    assert(summary_calls == before + 1 && summary_a.in_reward_phase == (reward == 1));
    ps_close();
  }
}

int main(void) {
  run.n_party = 3;
  for (int i = 0; i < 3; i++) {
    pr_pokemon* p = &run.party[i].b;
    p->species = i == 1 ? SPECIES_ID_MAGIKARP : SPECIES_ID_CHARIZARD;
    p->level = 50;
    p->hp = p->stats[0] = 100;
    p->n_moves = 1;
    p->moves[0] = i == 2 ? MOVE_ID_FLAMETHROWER : MOVE_ID_TACKLE;
    for (int j = 0; j < 4; j++) p->max_pp_override[j] = -1;
  }
  run.party[0].pokerus=true;ps_set_run(&run);
  /* hasPassive() on the summary: the passive the Pokemon has (p->passive, set by battle-core's pr_update_passive: the Passives challenge's
   * value 2 gives one with no unlock), not only the unlock flag */
  run.party[0].b.passive_flag=false;run.party[0].b.passive=ABILITY_ID_BLAZE;
  open();input(BTN_ACTION);input(BTN_DOWN);input(BTN_ACTION);
  assert(summary_calls==1&&summary_mon.pokerus&&summary_mon.has_passive);ps_close();
  run.bt.n_party[0]=3;for(int i=0;i<3;i++)run.bt.party[0][i]=&run.party[i].b;
  ps_open(&run.bt,PS_SWITCH,on_pick,NULL);input(BTN_ACTION);input(BTN_ACTION);
  assert(summary_calls==2&&summary_mon.pokerus&&summary_mon.has_passive);ps_close();
  run.party[0].b.passive=0;
  open();input(BTN_ACTION);input(BTN_DOWN);input(BTN_ACTION);
  assert(summary_calls==3&&!summary_mon.has_passive);ps_close();
  ps_open(&run.bt,PS_SWITCH,on_pick,NULL);input(BTN_ACTION);input(BTN_ACTION);
  assert(summary_calls==4&&!summary_mon.has_passive);ps_close();
  open();
  pf_clear_text();
  ui_screen* s = ui_top();
  s->draw(s, RR_BOTTOM);
  assert(pf_text_count("partyUiHandler:able") == 1);
  assert(pf_text_count("partyUiHandler:notAble") == 1);
  assert(pf_text_count("partyUiHandler:learned") == 1);
  input(BTN_ACTION); /* options: Teach, Summary, Cancel */
  pf_clear_text(); s->draw(s, RR_BOTTOM);
  assert(pf_text_count("partyUiHandler:teach") == 1);
  input(BTN_CANCEL); /* back out of options, then of the party */
  assert(picked == -1 && depth == 2);
  input(BTN_CANCEL);
  assert(picked == 6 && move_slot == -1 && calls == 1 && !party_active());

  open();
  s = ui_top();
  assert(s->touch(s, 291, 194)); /* physical Cancel button (canvas y164 +30) */
  assert(picked == 6 && calls == 2 && depth == 1);

  open();
  input(BTN_RIGHT); /* incompatible Magikarp */
  input(BTN_ACTION); input(BTN_ACTION);
  assert(picked == -1 && calls == 2 && depth == 2);
  input(BTN_DOWN); /* already learned on Charizard */
  input(BTN_ACTION); input(BTN_ACTION);
  assert(picked == -1 && calls == 2 && depth == 2);
  input(BTN_CANCEL);
  assert(picked == 6 && calls == 3);

  open();
  input(BTN_ACTION); input(BTN_ACTION); /* eligible Charizard -> Teach */
  assert(picked == 0 && move_slot == -1 && calls == 4 && depth == 1);
  run.party[0].b.pp_up[0]=2;run.party[0].b.pp_used[0]=4;
  /* A fresh opening must clear the old TM filter/labels for other item types. */
  ps_open_item(&run, PARTY_MOVE_MODIFIER, true, 0, on_pick, NULL);
  pf_clear_text(); s = ui_top(); s->draw(s, RR_BOTTOM);
  assert(!pf_text_count("partyUiHandler:able"));
  s->update(s,6000);assert(summary_ms==2000); /* summary reading clock ignores 3x game speed */
  input(BTN_ACTION);pf_clear_text();s->draw(s,RR_BOTTOM);
  assert(pf_text_count("Tackle 45/49")==1);
  input(BTN_ACTION);
  assert(picked == 0 && move_slot == 0 && calls == 5 && depth == 1);
  /* A temporary known move can say Learned while the permanent TM filter permits it. */
  pr_pokemon* p = &run.party[0].b;
  p->summon_moves_active = true;
  p->transform_moves[0] = MOVE_ID_FLAMETHROWER;
  open(); pf_clear_text(); s = ui_top(); s->draw(s, RR_BOTTOM);
  assert(pf_text_count("partyUiHandler:learned") == 2);
  input(BTN_ACTION); input(BTN_ACTION);
  assert(picked == 0 && calls == 6 && depth == 1);
  /* Conversely, raw-known TM is refused even when the effective moves make it say Able. */
  p->moves[0] = MOVE_ID_FLAMETHROWER;
  p->transformed = true; p->transform_n_moves = 1;
  p->transform_moves[0] = MOVE_ID_SURF;
  open(); pf_clear_text(); s = ui_top(); s->draw(s, RR_BOTTOM);
  assert(pf_text_count("partyUiHandler:able") == 1);
  input(BTN_ACTION); input(BTN_ACTION);
  assert(picked == -1 && calls == 6 && depth == 2);
  input(BTN_CANCEL);
  assert(picked == 6 && calls == 7 && depth == 1);
  check_team_cases();
  order_cases();
  move_edit_cases();
  swap_cases();
  remember_reward_cases();
  fusion_cases();
  design_cases();
  fusion_mode_cases();
  rename_cases();
  hardcore_cases();
  puts("party_item_test: TM labels, Teach/filter, B/touch cancellation, move-item reset, remembered moves, the DNA Splicers screen and Rename passed");
  return 0;
}

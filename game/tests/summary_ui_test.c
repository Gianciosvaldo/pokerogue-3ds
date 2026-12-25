/*
 * summary_ui_test.c: PC test harness for Summary UI, Shiny Tier parsing, and Passive Ability slot.
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <stdarg.h>

#include "menus.h"

/* What the screen draws, recorded: the layout checks below read it. */
typedef struct {
  char kind;     /* 'i' image, 't' text, 'o' text with an origin, 'b' bbtext, 'c' clip */
  char what[640];
  float x, y, w, h, ox, oy;
} drawn;
static drawn g_dr[1024];
static int g_ndr;
static char g_idno[32];
static void rec(char kind, const char* what, float x, float y, float w, float h, float ox, float oy) {
  if (g_ndr >= 1024) return;
  drawn* d = &g_dr[g_ndr++];
  d->kind = kind;
  snprintf(d->what, sizeof d->what, "%s", what ? what : "");
  d->x = x, d->y = y, d->w = w, d->h = h, d->ox = ox, d->oy = oy;
}
static const drawn* find(char kind, const char* what_part, int nth) {
  for (int i = 0; i < g_ndr; i++)
    if (g_dr[i].kind == kind && strstr(g_dr[i].what, what_part) && nth-- == 0) return &g_dr[i];
  return NULL;
}

/* the clip of the given width (the screen's own full clip is the first one drawn) */
static const drawn* find_clip(float w) {
  for (int i = 0; i < g_ndr; i++)
    if (g_dr[i].kind == 'c' && g_dr[i].w == w) return &g_dr[i];
  return NULL;
}

const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1.0f, 1.0f, 0, 0xffffffff};

void rr_draw(const rr_frame* frame, float x, float y, const rr_draw_opts* opts) {
  (void)frame; (void)x; (void)y; (void)opts;
}

void rr_draw_cropped(const rr_frame* frame, float x, float y, int crop_w, int crop_h, const rr_draw_opts* opts) {
  (void)frame; (void)x; (void)y; (void)crop_w; (void)crop_h; (void)opts;
}

/* Stub functions required by mui when building on PC without 3DS libraries */
static char g_sfx[16][32];
static int g_nsfx;
static uint32_t g_real_ms;
uint32_t mui_real_now(void) { return g_real_ms; } /* the clock the sprite's frames read: real time, not the screen's (mui.h) */
void mui_sfx(const char* key) {
  if (g_nsfx < 16) snprintf(g_sfx[g_nsfx++], sizeof g_sfx[0], "%s", key);
}

/* the key itself, in a buffer that outlives the caller's (the real mui_t returns a string of its own) */
const char* mui_t(const char* key) {
  /* Actual pinned English locale labels, rather than generated Move.name debug text. */
  if (!strcmp(key, "move:return.name")) return "Return";
  if (!strcmp(key, "move:pursuit.name")) return "Pursuit (P)";
  if (!strcmp(key, "move:uproar.name")) return "Uproar (P)";
  static char buf[16][160];
  static int next;
  char* b = buf[next++ & 15];
  snprintf(b, sizeof buf[0], "%s", key);
  return b;
}

int mui_text_width(mui_style s, const char* utf8) {
  (void)s;
  return (int)strlen(utf8) * 8;
}

/* mui.c's shortening, with the 8 px a character has in this fake */
void mui_fit_name(mui_style s, char* name, int max_w) {
  while (mui_text_width(s, name) > max_w && strlen(name) > 1) {
    size_t n = strlen(name), cut = name[n - 1] == '.' ? n - 2 : n - 1;
    name[cut] = 0;
    strcat(name, ".");
  }
}

float mui_text_height(mui_style s, const char* utf8) {
  (void)s; (void)utf8;
  return 12.0f;
}

void mui_window(float x, float y, float w, float h) {
  rec('w', "window", x, y, w, h, 0, 0);
}

int mui_line_height(mui_style s) {
  (void)s;
  return 12;
}

void rr_rect(float x, float y, float w, float h, rr_color c) {
  (void)c;
  rec('r', "rect", x, y, w, h, 0, 0);
}

int mui_text(mui_style s, float x, float y, const char* utf8) {
  (void)s;
  rec('t', utf8, x, y, 0, 0, 0, 0);
  return 0;
}

int mui_text_o(mui_style s, float x, float y, float ox, float oy, const char* utf8) {
  (void)s;
  rec('o', utf8, x, y, 0, 0, ox, oy);
  return 0;
}

int mui_text_c(mui_style s, float x, float y, const char* utf8, rr_color c, rr_color sh) {
  (void)s; (void)sh;
  rec('u', utf8, x, y, (float)(c & 0xff), 0, 0, 0); /* w = the text's alpha */
  return 0;
}

int mui_text_ls(mui_style s, float x, float y, float pitch, const char* utf8, rr_color c, rr_color sh) {
  (void)s; (void)x; (void)y; (void)pitch; (void)utf8; (void)c; (void)sh;
  return 0;
}

int mui_bbtext(mui_style s, float x, float y, const char* bbtext) {
  (void)s;
  rec('b', bbtext, x, y, 0, 0, 0, 0);
  return 0;
}

void mui_clip(float x, float y, float w, float h) {
  rec('c', "", x, y, w, h, 0, 0);
}

void mui_clip_off(void) {}

bool mui_image(const char* atlas, const char* frame, float x, float y, float ox, float oy) {
  (void)frame;
  rec('i', atlas, x, y, 0, 0, ox, oy);
  return true;
}

bool mui_image_ex(const char* atlas, const char* frame, float x, float y, const rr_draw_opts* opts) {
  (void)atlas; (void)frame; (void)x; (void)y; (void)opts;
  return true;
}

const rr_frame* mui_frame(const char* key, const char* frame) {
  (void)key; (void)frame;
  static rr_frame dummy = {0, 0, 16, 16};
  return &dummy;
}

int mui_wrap(mui_style s, const char* text, float max_w, char* out, size_t out_len) {
  (void)s; (void)max_w;
  if (text && out) {
    snprintf(out, out_len, "%s", text);
  }
  return 1;
}

/* "key{name=value;...}": the arguments stay readable */
char* mui_tf(char* out, size_t len, const char* key, ...) {
  char tmp[512];
  int n = snprintf(tmp, sizeof tmp, "%s{", key);
  va_list ap;
  va_start(ap, key);
  for (const char* name; (name = va_arg(ap, const char*)) != NULL;) {
    const char* val = va_arg(ap, const char*);
    n += snprintf(tmp + n, sizeof tmp - (size_t)n, "%s=%s;", name, val ? val : "");
  }
  va_end(ap);
  snprintf(tmp + n, sizeof tmp - (size_t)n, "}");
  if (!strcmp(key, "pokemonSummary:idNo")) snprintf(g_idno, sizeof g_idno, "%s", tmp);
  if (out) snprintf(out, len, "%s", tmp);
  return out;
}

char* mui_bbfrag(char* out, size_t len, const char* text, mui_style style, bool close) {
  if (out) snprintf(out, len, "%s", text ? text : "");
  return out;
}

rr_color mui_style_color(mui_style s, bool shadow) {
  (void)s; (void)shadow;
  return 0xffffffff;
}

/* Menu sprite stubs */
bool menu_sprite_load(menu_sprite* s, const menu_mon* m, bool back) {
  (void)m; (void)back;
  if (s) s->n = 1;
  return true;
}

void menu_sprite_free(menu_sprite* s) {
  if (s) s->n = 0;
}

static uint32_t g_frame_ms;
const rr_frame* menu_sprite_frame(const menu_sprite* s, uint32_t ms) {
  (void)s; g_frame_ms = ms;
  static rr_frame dummy = {0, 0, 32, 32};
  return &dummy;
}

typedef struct {
  bool closed;
  int swap_slot, swap_a, swap_b;
  int forget_n, forget_slot, forget_idx;
} test_events;

static char g_info_name[80], g_info_desc[160];
static bool g_info_on;
static void on_test_info(void* ctx, const char* name, const char* desc) {
  (void)ctx;
  g_info_on = name != NULL;
  snprintf(g_info_name, sizeof g_info_name, "%s", name ? name : "");
  snprintf(g_info_desc, sizeof g_info_desc, "%s", desc ? desc : "");
}

static void on_test_close(void* ctx) {
  test_events* e = (test_events*)ctx;
  e->closed = true;
}

static void on_test_swap(void* ctx, int slot, int a, int b) {
  test_events* e = (test_events*)ctx;
  e->swap_slot = slot;
  e->swap_a = a;
  e->swap_b = b;
}

static void on_test_forget(void* ctx, int slot, int idx) {
  test_events* e = (test_events*)ctx;
  e->forget_n++;
  e->forget_slot = slot;
  e->forget_idx = idx;
}

static bool sfx_was(const char* key) {
  for (int i = 0; i < g_nsfx; i++)
    if (!strcmp(g_sfx[i], key)) return true;
  return false;
}

int main(void) {
  printf("Running summary_ui_test...\n");

  /* 1. Test Shiny Tier Parsing */
  menu_mon mon;
  memset(&mon, 0, sizeof mon);
  mon.species = 25; /* Pikachu */
  mon.level = 50;

  /* Non-shiny */
  int fus_tier = -1;
  int tier = summary_mon_shiny_tier(&mon, &fus_tier);
  assert(tier == 0);
  assert(fus_tier == 0);
  assert(!strcmp(summary_shiny_tier_name(tier), "None"));
  printf("Shiny Tier (Non-shiny -> None) PASSED.\n");

  /* Yellow Shiny (Tier 1) */
  mon.shiny = true;
  mon.variant = 0;
  tier = summary_mon_shiny_tier(&mon, &fus_tier);
  assert(tier == 1);
  assert(!strcmp(summary_shiny_tier_name(tier), "Yellow"));
  printf("Shiny Tier (Variant 0 -> Yellow) PASSED.\n");

  /* Blue Shiny (Tier 2) */
  mon.variant = 1;
  tier = summary_mon_shiny_tier(&mon, &fus_tier);
  assert(tier == 2);
  assert(!strcmp(summary_shiny_tier_name(tier), "Blue"));
  printf("Shiny Tier (Variant 1 -> Blue) PASSED.\n");

  /* Red Shiny (Tier 3) */
  mon.variant = 2;
  tier = summary_mon_shiny_tier(&mon, &fus_tier);
  assert(tier == 3);
  assert(!strcmp(summary_shiny_tier_name(tier), "Red"));
  printf("Shiny Tier (Variant 2 -> Red) PASSED.\n");

  /* Fused Double Shiny (Base Red, Fusion Blue) */
  mon.fusion = true;
  mon.fusion_shiny = true;
  mon.fusion_variant = 1;
  tier = summary_mon_shiny_tier(&mon, &fus_tier);
  assert(tier == 3);
  assert(fus_tier == 2);
  assert(!strcmp(summary_shiny_tier_name(tier), "Red"));
  assert(!strcmp(summary_shiny_tier_name(fus_tier), "Blue"));
  printf("Shiny Tier (Fused Double Shiny Red+Blue) PASSED.\n");

  /* 2. Test Summary Screen Open & Profile Page Rendering */
  menu_mon party[2];
  memset(party, 0, sizeof party);

  /* Mon 0: No passive ability, a starter (never met anywhere) */
  party[0].met_biome = -1;
  party[0].met_level = 5;
  party[0].species = 6; /* Charizard */
  party[0].ability = 66; /* Blaze */
  party[0].passive = 0;
  party[0].has_passive = false;
  snprintf(party[0].name, sizeof party[0].name, "Charizard");

  /* Mon 1: Has passive ability, caught in the wild (biome 4, level 7, wave 12) */
  party[1].met_biome = 4;
  party[1].met_level = 7;
  party[1].met_wave = 12;
  party[1].species = 257; /* Blaziken */
  party[1].ability = 66; /* Blaze */
  party[1].passive = 3;  /* Speed Boost */
  party[1].has_passive = true;
  snprintf(party[1].name, sizeof party[1].name, "Blaziken");

  test_events ev_data;
  memset(&ev_data, 0, sizeof ev_data);

  summary_args args;
  memset(&args, 0, sizeof args);
  args.mode = SUMMARY_DEFAULT;
  args.page = SUMMARY_PROFILE;
  args.party = party;
  args.n = 2;
  args.index = 0;
  args.from_party = true;
  args.trainer_id = "12345";

  summary_events ev;
  memset(&ev, 0, sizeof ev);
  ev.on_close = on_test_close;
  ev.on_move_swap = on_test_swap;
  ev.ctx = &ev_data;

  g_real_ms = 1000; /* the real clock when the sprite loads */
  summary_open(&args, &ev);
  assert(summary_active());
  printf("Summary screen opened on Mon 0 (no passive).\n");

  /* Render profile page for Mon 0 */
  summary_update(300.0f);
  g_ndr = 0;
  g_real_ms = 1100;
  summary_draw();
  assert(g_frame_ms == 100); /* the sprite's frames follow the real clock since the load (100 ms), not the screen's 300 ms update */
  printf("Profile page drawn for Mon 0 (primary ability only).\n");
  {
    /* the page's origin, from the title image drawn at (7, 4) */
    const drawn* title = find('i', "summary_profile_profile_title", 0);
    assert(title);
    const float px = title->x - 7, py = title->y - 4;
    /* the ability block is upstream's: label (17, 47), name's bottom edge at 68, description from 71 behind a 31 px mask */
    const drawn* lab = find('i', "summary_profile_ability", 0);
    assert(lab && lab->x == px + 17 && lab->y == py + 47 && lab->oy == 0.5f);
    assert(!find('i', "summary_profile_passive", 0));
    const drawn* name = find('o', ".name", 0);
    assert(name && name->x == px + 7 && name->y == py + 68 && name->ox == 0 && name->oy == 1);
    assert(!find('o', ".name", 1)); /* one ability name, not both */
    const drawn* clip = find_clip(206);
    assert(clip && clip->x == px && clip->y == py + 71 && clip->w == 206 && clip->h == 31);
    const drawn* desc = find('t', ".description", 0);
    assert(desc && desc->x == px + 7 && desc->y >= clip->y && desc->y < clip->y + clip->h);
    assert(!find('t', ".description", 1));
    /* the memo: title at 107, text at 113 */
    const drawn* mt = find('i', "summary_profile_memo_title", 0);
    assert(mt && mt->x == px + 7 && mt->y == py + 107);
    const drawn* memo = find('b', "memoString", 0);
    assert(memo && memo->x == px + 7 && memo->y == py + 113);
    /* a starter was never met anywhere: upstream's "apparently met" with the unknown place */
    assert(strstr(memo->what, "metFragment.apparently") && strstr(memo->what, "biome:unknownLocation"));
    /* the ID No. is the trainer id the caller gave */
    assert(strstr(g_idno, "idNo=12345"));
  }
  printf("Profile layout (ability block, memo, ID No., starter's place) PASSED.\n");

  /* Navigate D-pad Down to Mon 1 (has passive) */
  bool handled = summary_input(MB_DOWN);
  assert(handled);
  summary_update(300.0f);
  g_ndr = 0;
  summary_draw();
  printf("Profile page drawn for Mon 1 (primary + passive slot rendered).\n");
  char ability_name[128];
  float px1, py1;
  {
    const drawn* title = find('i', "summary_profile_profile_title", 0);
    assert(title);
    px1 = title->x - 7, py1 = title->y - 4;
    const drawn* name = find('o', ".name", 0);
    assert(name && name->y == py1 + 68);
    snprintf(ability_name, sizeof ability_name, "%s", name->what);
    assert(find('i', "summary_profile_ability", 0) && !find('i', "summary_profile_passive", 0));
    assert(find('i', "summary_profile_prompt_a", 0)); /* the passive can be shown with A */
    /* caught in the wild: its biome, level and wave, not the unknown place */
    const drawn* memo = find('b', "memoString", 0);
    assert(memo && strstr(memo->what, "metFragment.normal") && !strstr(memo->what, "unknownLocation"));
    assert(strstr(memo->what, "biome:"));
    assert(strstr(memo->what, "level=7") && strstr(memo->what, "wave=12"));
  }
  /* A swaps the ability for the passive in place (same label, name and description positions), never both at once */
  (void)summary_input(MB_ACTION);
  g_ndr = 0;
  summary_draw();
  {
    const drawn* lab = find('i', "summary_profile_passive", 0);
    assert(lab && lab->x == px1 + 17 && lab->y == py1 + 47);
    assert(!find('i', "summary_profile_ability", 0));
    const drawn* name = find('o', ".name", 0);
    assert(name && name->x == px1 + 7 && name->y == py1 + 68 && strcmp(name->what, ability_name) && !find('o', ".name", 1));
    const drawn* clip = find_clip(206);
    assert(clip && clip->y == py1 + 71 && clip->h == 31);
    const drawn* desc = find('t', ".description", 0);
    assert(desc && desc->y >= clip->y && desc->y < clip->y + clip->h && !find('t', ".description", 1));
  }
  (void)summary_input(MB_ACTION); /* and back to the ability */
  g_ndr = 0;
  summary_draw();
  assert(find('i', "summary_profile_ability", 0) && !find('i', "summary_profile_passive", 0));
  printf("Passive toggle (one block at a time, same positions) PASSED.\n");

  /* Navigate Right to Stats page */
  handled = summary_input(MB_RIGHT);
  assert(handled);
  summary_update(300.0f);
  summary_draw();

  /* Navigate Right to Moves page */
  handled = summary_input(MB_RIGHT);
  assert(handled);
  summary_update(300.0f);
  summary_draw();

  /* Cancel move selection mode */
  handled = summary_input(MB_CANCEL);
  assert(handled);

  /* Cancel summary screen */
  handled = summary_input(MB_CANCEL);
  assert(handled);
  assert(ev_data.closed);
  assert(!summary_active());
  printf("Summary screen closed successfully.\n");

  /* 3. The held items: Start on the Stats page puts the cursor on the first one, A opens its description (on_item_info: the caller
   * shows it), Left/Right move the cursor (an open description follows), B closes the description and then leaves the row */
  memset(party, 0, sizeof party);
  party[0].species = 6;
  party[1].species = 257;
  snprintf(party[0].name, sizeof party[0].name, "Charizard");
  snprintf(party[1].name, sizeof party[1].name, "Blaziken");
  party[0].nitems = 3;
  snprintf(party[0].items[0].name, sizeof party[0].items[0].name, "Leftovers");
  party[0].items[0].count = 2;
  party[0].items[0].desc = "Heals 1/16 of its max HP every turn.";
  snprintf(party[0].items[1].name, sizeof party[0].items[1].name, "Focus Band");
  party[0].items[1].count = 1;
  party[0].items[1].desc = "Sometimes survives a hit with 1 HP.";
  snprintf(party[0].items[2].name, sizeof party[0].items[2].name, "Mystery");
  party[0].items[2].count = 1; /* no description */
  memset(&ev_data, 0, sizeof ev_data);
  ev.on_item_info = on_test_info;
  g_info_on = false;
  args.page = SUMMARY_STATS;
  args.index = 0;
  summary_open(&args, &ev);
  summary_update(300.0f);
  g_ndr = 0;
  summary_draw();
  assert(!g_info_on && !find('r', "rect", 0)); /* nothing is picked on opening */
  assert(summary_input(MB_MENU));
  g_ndr = 0;
  summary_draw();
  assert(find('r', "rect", 3)); /* the cursor frame round the first icon: four sides */
  assert(!g_info_on); /* ... and no description until A */
  assert(summary_input(MB_ACTION));
  assert(g_info_on && !strcmp(g_info_name, "Leftovers x2") && strstr(g_info_desc, "Heals 1/16"));
  assert(summary_input(MB_RIGHT)); /* the cursor moves on and the open description follows */
  g_ndr = 0;
  summary_draw();
  assert(g_info_on && !strcmp(g_info_name, "Focus Band") && strstr(g_info_desc, "Sometimes survives") && find('r', "rect", 3));
  assert(summary_input(MB_RIGHT)); /* the last: no description, the name alone */
  assert(g_info_on && !strcmp(g_info_name, "Mystery") && !g_info_desc[0]);
  assert(summary_input(MB_RIGHT)); /* past the end: refused (an error sound), the cursor stays */
  assert(g_info_on && !strcmp(g_info_name, "Mystery"));
  assert(summary_input(MB_CANCEL)); /* B closes the description, the cursor stays on the item */
  assert(!g_info_on);
  g_ndr = 0;
  summary_draw();
  assert(find('r', "rect", 3));
  assert(summary_input(MB_ACTION) && g_info_on); /* A opens it again */
  assert(summary_input(MB_CANCEL) && !g_info_on);
  assert(summary_input(MB_CANCEL)); /* B again leaves the row (not the summary) */
  assert(summary_active() && !ev_data.closed);
  g_ndr = 0;
  summary_draw();
  assert(!find('r', "rect", 0));
  /* an open description closes with the row (Down) and with the screen */
  assert(summary_input(MB_MENU) && summary_input(MB_ACTION) && g_info_on);
  assert(summary_input(MB_DOWN) && !g_info_on); /* Down only leaves the row */
  assert(summary_input(MB_DOWN)); /* the next Pokemon, which holds nothing */
  assert(summary_input(MB_LEFT));
  summary_update(300.0f);
  assert(!summary_input(MB_MENU)); /* a Pokemon with no items, and the other pages, never pick one */
  assert(summary_input(MB_CANCEL));
  assert(ev_data.closed);
  printf("Item window PASSED.\n");

  /* 4. Touch: a tap on an item puts the cursor there and opens its description; the same item or anywhere else closes it */
  memset(&ev_data, 0, sizeof ev_data);
  summary_open(&args, &ev);
  summary_update(300.0f);
  const float ty = 180 - (float)mui_frame("ui/summary_stats", NULL)->src_h + 31; /* the item row's centre */
  assert(!summary_touch(300, 20)); /* nothing open: a tap off the items does nothing */
  assert(summary_touch(122, ty));
  assert(g_info_on && !strcmp(g_info_name, "Leftovers x2"));
  assert(summary_touch(106 + 26 + 17, ty));
  assert(g_info_on && !strcmp(g_info_name, "Focus Band"));
  assert(summary_touch(106 + 26 + 17, ty)); /* the same item: closes */
  g_ndr = 0;
  summary_draw();
  assert(!g_info_on && !find('r', "rect", 0));
  assert(summary_touch(122, ty) && g_info_on && summary_touch(300, 20)); /* a tap elsewhere closes it */
  assert(!g_info_on);
  assert(!summary_touch(106 + 3 * 26 + 17, ty)); /* past the last item (3 held) */
  assert(summary_touch(122, ty) && g_info_on);
  summary_close(); /* closing the screen takes the description down */
  assert(!g_info_on);
  printf("Item window touch PASSED.\n");

  /* Live stages stay distinct from permanent stats and IVs, including ACC/EVA. */
  party[0].show_battle_stages = true;
  party[0].stat_stages[0] = 2;
  party[0].stat_stages[1] = -6;
  party[0].stat_stages[5] = 3;
  party[0].stat_stages[6] = -2;
  args.page = SUMMARY_STATS;
  args.index = 0;
  summary_open(&args, &ev);
  summary_update(300.0f);
  g_ndr = 0;
  summary_draw();
  assert(find('o', "(+2)", 0) && find('o', "(-6)", 0));
  assert(find('o', "ACC +3   EVA -2", 0));
  summary_close();
  party[0].show_battle_stages = false;
  summary_open(&args, &ev);
  summary_update(300.0f);
  g_ndr = 0;
  summary_draw();
  assert(!find('o', "(+2)", 0) && !find('o', "ACC +3", 0));
  summary_close();

  /* 5. The Moves page: A on a move offers Swap Move, Forget Move (only in the reward phase) and Cancel; Forget asks Yes / No after a second */
  {
    menu_mon mv[2];
    memset(mv, 0, sizeof mv);
    mv[0].species = 6;
    mv[0].nmoves = 3;
    mv[0].moves[0].id = 33;  /* Tackle */
    mv[0].moves[1].id = 45;  /* Growl */
    mv[0].moves[2].id = 52;  /* Ember */
    mv[1].species = 257;
    mv[1].nmoves = 1;
    mv[1].moves[0].id = 33;
    snprintf(mv[0].name, sizeof mv[0].name, "A");
    snprintf(mv[1].name, sizeof mv[1].name, "B");
    for (int reward = 0; reward < 2; reward++) {
      summary_args ma;
      memset(&ma, 0, sizeof ma);
      ma.mode = SUMMARY_DEFAULT;
      ma.page = SUMMARY_STATS;
      ma.party = mv;
      ma.n = 2;
      ma.index = 0;
      ma.from_party = true;
      ma.in_reward_phase = reward;
      test_events md;
      memset(&md, 0, sizeof md);
      summary_events me;
      memset(&me, 0, sizeof me);
      me.on_close = on_test_close;
      me.on_move_swap = on_test_swap;
      me.on_move_forget = on_test_forget;
      me.ctx = &md;
      mv[0].nmoves = 3;
      mv[0].moves[0].id = 33, mv[0].moves[1].id = 45, mv[0].moves[2].id = 52;
      summary_open(&ma, &me);
      summary_update(300.0f);
      assert(summary_input(MB_RIGHT)); /* to the Moves page: the move cursor comes up when the slide is over */
      summary_update(300.0f);
      g_ndr = 0;
      summary_draw();
      assert(!find('w', "window", 0)); /* no menu yet */

      /* A: the menu, bottom right, 48 px up: Swap Move (Forget Move) Cancel */
      g_nsfx = 0;
      assert(summary_input(MB_ACTION));
      g_ndr = 0;
      summary_draw();
      const int rows = reward ? 3 : 2;
      const drawn* win = find('w', "window", 0);
      assert(win && !find('w', "window", 1));
      const float ww = 8 * 23 + 23; /* "pokemonSummary:deleteMove" is the widest (25 chars) when there, else "pokemonSummary:swapMove" (23) */
      (void)ww;
      const int widest = reward ? (int)strlen("pokemonSummary:deleteMove") : (int)strlen("pokemonSummary:swapMove");
      assert(win->w == widest * 8 + 23 && win->h == (rows + 1) * 16 - 2);
      assert(win->x + win->w == 319 && win->y + win->h == 180 - 48);
      const drawn* l0 = find('t', "pokemonSummary:swapMove", 0);
      assert(l0 && l0->x == win->x + 15 && l0->y == win->y + 7);
      const drawn* l1 = find('t', "pokemonSummary:deleteMove", 0);
      assert(!reward == !l1);
      if (reward) assert(l1->x == win->x + 15 && l1->y == win->y + 7 + 16);
      const drawn* l2 = find('t', "pokemonSummary:cancel", 0);
      assert(l2 && l2->y == win->y + 7 + 16 * (rows - 1));
      assert(find('i', "ui/cursor", 0)->x == win->x + 10 && find('i', "ui/cursor", 0)->y == win->y + 15);

      assert(!summary_input(MB_LEFT) && !summary_input(MB_RIGHT) && !summary_input(MB_MENU)); /* the other buttons do nothing while the menu is up */
      /* the cursor wraps; B is the last row (Cancel) */
      assert(summary_input(MB_UP)); /* Cancel */
      g_ndr = 0;
      summary_draw();
      assert(find('i', "ui/cursor", 0)->y == win->y + 15 + 16 * (rows - 1));
      assert(summary_input(MB_DOWN)); /* back to Swap */
      g_ndr = 0;
      summary_draw();
      assert(find('i', "ui/cursor", 0)->y == win->y + 15);
      g_nsfx = 0;
      assert(summary_input(MB_CANCEL)); /* B = Cancel: the menu goes, nothing swaps, nothing is picked */
      assert(sfx_was("ui/select") && !sfx_was("ui/error"));
      g_ndr = 0;
      summary_draw();
      assert(!find('w', "window", 0) && !find('r', "rect", 0) && md.swap_a == 0 && md.swap_b == 0 && md.forget_n == 0);
      assert(summary_active() && !md.closed);

      /* Swap Move: the move is picked, the next A swaps (on_move_swap), as before the menu existed */
      assert(summary_input(MB_ACTION) && summary_input(MB_ACTION)); /* menu, Swap Move */
      g_ndr = 0;
      summary_draw();
      assert(!find('w', "window", 0));
      assert(summary_input(MB_DOWN));
      assert(summary_input(MB_ACTION)); /* the second move: no menu, the swap itself */
      g_ndr = 0;
      summary_draw();
      assert(!find('w', "window", 0));
      assert(md.swap_a == 0 && md.swap_b == 1 && md.swap_slot == 0);
      assert(mv[0].moves[0].id == 33); /* the caller's party is the caller's to change */
      g_ndr = 0;
      summary_input(MB_CANCEL);
      assert(summary_active() && !md.closed); /* B on the move page steps out of the moves, as ever */

      /* a Pokemon with one move: A is refused with the error sound, no menu */
      assert(summary_input(MB_UP) || 1);
      summary_close();
      ma.index = 1;
      ma.page = SUMMARY_STATS;
      summary_open(&ma, &me);
      summary_update(300.0f);
      assert(summary_input(MB_RIGHT));
      summary_update(300.0f);
      g_nsfx = 0;
      assert(summary_input(MB_ACTION));
      g_ndr = 0;
      summary_draw();
      assert(!find('w', "window", 0) && sfx_was("ui/error") && !sfx_was("ui/select"));
      summary_close();

      if (!reward) continue;

      /* Forget Move: Yes / No after the one-second delay, the first second refuses A and B (the error sound), Up / Down work */
      ma.index = 0;
      mv[0].nmoves = 3;
      summary_open(&ma, &me);
      summary_update(300.0f);
      assert(summary_input(MB_RIGHT));
      summary_update(300.0f);
      assert(summary_input(MB_DOWN)); /* the second move, Growl */
      assert(summary_input(MB_ACTION) && summary_input(MB_DOWN) && summary_input(MB_ACTION)); /* menu, Forget Move */
      g_ndr = 0;
      summary_draw();
      win = find('w', "window", 0);
      assert(win && !find('w', "window", 1) && win->h == 3 * 16 - 2 && win->w == (int)strlen("menu:yes") * 8 + 23 && !find('t', "pokemonSummary:swapMove", 0));
      assert(find('u', "menu:yes", 0) && find('u', "menu:no", 0) && find('u', "menu:yes", 0)->w == 0x80); /* half see-through during the delay */
      g_nsfx = 0;
      assert(!summary_input(MB_ACTION) && sfx_was("ui/error") && md.forget_n == 0);
      assert(!summary_input(MB_CANCEL) && md.forget_n == 0);
      summary_update(900.0f);
      assert(!summary_input(MB_ACTION) && md.forget_n == 0); /* 900 of 1000 ms */
      assert(summary_input(MB_DOWN) && summary_input(MB_UP) && summary_input(MB_DOWN)); /* the cursor works through the delay, both ways */
      summary_update(99.0f);
      assert(!summary_input(MB_CANCEL));
      summary_update(1.0f);
      g_ndr = 0;
      summary_draw();
      assert(find('t', "menu:yes", 0) && !find('u', "menu:yes", 0)); /* the delay is over: full colour */
      assert(summary_input(MB_UP)); /* Yes */
      /* No keeps the move; B is No */
      assert(summary_input(MB_DOWN) && summary_input(MB_ACTION));
      assert(md.forget_n == 0 && mv[0].nmoves == 3);
      g_ndr = 0;
      summary_draw();
      assert(!find('w', "window", 0));
      assert(summary_input(MB_ACTION) && summary_input(MB_DOWN) && summary_input(MB_ACTION));
      summary_update(1000.0f);
      assert(summary_input(MB_CANCEL) && md.forget_n == 0);
      g_ndr = 0;
      summary_draw();
      assert(!find('w', "window", 0));
      /* Yes: the move goes, on_move_forget says which, the later ones move up (Tackle, Ember, blank) and the move rows show it */
      assert(summary_input(MB_ACTION) && summary_input(MB_DOWN) && summary_input(MB_ACTION));
      summary_update(1000.0f);
      assert(summary_input(MB_ACTION)); /* Yes */
      assert(md.forget_n == 1 && md.forget_slot == 0 && md.forget_idx == 1);
      g_ndr = 0;
      summary_draw();
      assert(!find('w', "window", 0));
      assert(find('o', "Tackle", 0) && find('o', "Ember", 0) && !find('o', "Growl", 0) && find('o', "-", 0));
      { const drawn* d = find('t', ".effect", 0); assert(d && strstr(d->what, "ember") && !strstr(d->what, "growl")); } /* the description is Ember's now */
      /* the cursor stays on the second row, now Ember; the menu is still offered, there are two moves */
      assert(summary_input(MB_ACTION));
      g_ndr = 0;
      summary_draw();
      assert(find('w', "window", 0) && find('w', "window", 0)->h == 4 * 16 - 2);
      assert(summary_input(MB_CANCEL));
      /* the last row is blank now: A there is the error */
      assert(summary_input(MB_DOWN));
      g_nsfx = 0;
      assert(summary_input(MB_ACTION) && sfx_was("ui/error"));
      g_ndr = 0;
      summary_draw();
      assert(!find('w', "window", 0));
      /* forget the first, then the one left is last: with one move the menu is refused */
      assert(summary_input(MB_UP) && summary_input(MB_UP)); /* the first row */
      assert(summary_input(MB_ACTION) && summary_input(MB_DOWN) && summary_input(MB_ACTION));
      summary_update(1000.0f);
      assert(summary_input(MB_ACTION) && md.forget_n == 2 && md.forget_idx == 0);
      assert(mv[0].nmoves == 3); /* the caller's copy only changes through the caller */
      g_nsfx = 0;
      assert(summary_input(MB_ACTION) && sfx_was("ui/error")); /* one move left: no menu */
      g_ndr = 0;
      summary_draw();
      assert(!find('w', "window", 0));
      /* the second Pokemon of the party: the slot it reports is its own */
      summary_close();
      mv[1].nmoves = 2;
      mv[1].moves[0].id = 33, mv[1].moves[1].id = 45;
      ma.index = 1;
      summary_open(&ma, &me);
      summary_update(300.0f);
      assert(summary_input(MB_RIGHT));
      summary_update(300.0f);
      assert(summary_input(MB_ACTION) && summary_input(MB_DOWN) && summary_input(MB_ACTION));
      summary_update(1000.0f);
      assert(summary_input(MB_ACTION) && md.forget_n == 3 && md.forget_slot == 1 && md.forget_idx == 0);
      summary_close();
      mv[1].nmoves = 1;
      ma.index = 0;
      /* a tap: on a row of the menu picks it, outside it is B; the first tap of the box during the delay is refused */
      summary_close();
      mv[0].nmoves = 3;
      summary_open(&ma, &me);
      summary_update(300.0f);
      assert(summary_input(MB_RIGHT));
      summary_update(300.0f);
      assert(summary_input(MB_ACTION));
      g_ndr = 0;
      summary_draw();
      win = find('w', "window", 0);
      assert(win);
      assert(summary_touch(win->x + 20, win->y + 7 + 16 + 15)); /* the Forget Move row, at its lower edge */
      g_ndr = 0;
      summary_draw();
      assert(find('w', "window", 0) && find('t', "menu:no", 0 ) == NULL && find('u', "menu:no", 0));
      assert(!summary_touch(win->x + 20, win->y + 7 + 4)); /* the delay refuses the tap on Yes */
      assert(md.forget_n == 3);
      summary_update(1000.0f);
      assert(summary_touch(10, 10)); /* outside: B = No */
      g_ndr = 0;
      summary_draw();
      assert(!find('w', "window", 0) && md.forget_n == 3);
      assert(summary_active());
      /* closing the screen takes the box with it */
      assert(summary_input(MB_ACTION));
      summary_close();
      summary_open(&ma, &me);
      summary_update(300.0f);
      g_ndr = 0;
      summary_draw();
      assert(!find('w', "window", 0));
      summary_close();
    }
    printf("Moves page menu PASSED.\n");
  }

  assert(!strcmp(menu_move_name(216), "Return"));
  assert(!strcmp(menu_move_name(228), "Pursuit"));
  assert(!strcmp(menu_move_name(253), "Uproar"));

  { /* a long nickname stops short of the page (x 106), with room for the marks beside it */
    snprintf(party[0].name, sizeof party[0].name, "ABCDEFGHIJKLMNOPQRST");
    summary_open(&args, &ev);
    summary_update(300.0f);
    g_ndr = 0;
    summary_draw();
    assert(find('t', "ABCDEFGHIJK.", 0) && !find('t', "ABCDEFGHIJKL", 0));
    summary_close();
  }

  printf("summary_ui_test PASSED ALL CHECKS!\n");
  return 0;
}

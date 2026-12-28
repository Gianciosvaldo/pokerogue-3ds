/* starter_ui_test: the starter select screen as the player meets it (menus/starter.c + starter_model.c, hosted by
 * source/starter_host.c, fed by source/starter_data.c) over real game-core, on the host. The drawing layer is faked (no pixels): the
 * fakes record what is drawn and played, and the typing message and the Yes / No box follow menus/mui.c's rules (mui.c itself needs
 * libjansson and the renderer).
 *
 *   build/starter_ui_test [fuzz sessions, default 200]
 *
 * Presses buttons through the screen's own input function, as the app's UI does, and checks: the options menu, adding and removing
 * team members, the cost shown, Start asking "Begin with these Pokemon?" and answering Yes / No, Exit asking and answering, a team
 * game-core refuses (the box says so and the screen goes on), that the team handed over starts a real run, and under random
 * buttons on random system data that nothing breaks and that every team handed over is one gc_run_set_starters takes.
 * Exit 1 on a failed check. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gc/data.h"
#include "gc/run.h"
#include "pr_data.h"
#include "pr_enums.h"
#include "starter_data.h"
#include "starter_host.h"
#include "gc/gacha.h"
#include "name_entry.h"
#include "ui.h"
#include "ui_widgets.h"

static int checks, failed;
#define CHECK(cond, ...)                                  \
  do {                                                    \
    checks++;                                             \
    if (!(cond)) {                                        \
      failed++;                                           \
      if (failed < 40) {                                  \
        printf("FAIL line %d: %s: ", __LINE__, #cond);    \
        printf(__VA_ARGS__);                              \
        printf("\n");                                     \
      }                                                   \
    }                                                     \
  } while (0)

/* ------------------------------------------------------------------ fakes: what is drawn and played */

#define LOG_MAX 65536
static char g_drawn[LOG_MAX]; /* every text and image key drawn since the last reset, one per line */
static char g_sfx[LOG_MAX];   /* every sound played since the last reset, one per line */

static void log_add(char* log, const char* s) {
  const size_t n = strlen(log), k = strlen(s);
  if (n + k + 2 >= LOG_MAX) return;
  memcpy(log + n, s, k);
  log[n + k] = '\n';
  log[n + k + 1] = 0;
}
static char g_msg_text[600];  /* what the message box showed last, line breaks and all */
static void reset_logs(void) { g_drawn[0] = g_sfx[0] = g_msg_text[0] = 0; }
static bool drawn(const char* s) { return strstr(g_drawn, s) != NULL; }
static int count_in(const char* log, const char* s) {
  int c = 0;
  for (const char* p = log; (p = strstr(p, s)); p += strlen(s)) c++;
  return c;
}

const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, RR_RGBA(255, 255, 255, 255)};
static const rr_frame g_frame;
const rr_frame* mui_frame(const char* key, const char* frame) {
  (void)key, (void)frame;
  return &g_frame;
}
bool mui_image(const char* key, const char* frame, float x, float y, float ox, float oy) {
  (void)x, (void)y, (void)ox, (void)oy;
  char t[160];
  snprintf(t, sizeof t, "image %s %s", key, frame ? frame : "");
  log_add(g_drawn, t);
  return true;
}
bool mui_image_ex(const char* key, const char* frame, float x, float y, const rr_draw_opts* o) {
  (void)o;
  return mui_image(key, frame, x, y, 0, 0);
}
/* clipped words of the two widths the long-name scrolling uses (a move column, 69; the panel's name, 98): the last of each, where its clip
 * begins and where the word itself was drawn */
static struct { float w; int n; float left, text_x; char text[96]; } g_room[2] = {{69}, {98}};
static struct { bool on; float left, w; } g_clip;
void mui_clip(float x, float y, float w, float h) { (void)y, (void)h; g_clip.on = true; g_clip.left = x; g_clip.w = w; }
void mui_clip_off(void) { g_clip.on = false; }
void mui_window(float x, float y, float w, float h) { (void)x, (void)y, (void)w, (void)h; }
int mui_text(mui_style s, float x, float y, const char* utf8) {
  (void)s, (void)y;
  for (int i = 0; g_clip.on && i < 2; i++)
    if (g_clip.w == g_room[i].w) g_room[i].n++, g_room[i].left = g_clip.left, g_room[i].text_x = x, snprintf(g_room[i].text, sizeof g_room[i].text, "%s", utf8);
  log_add(g_drawn, utf8);
  return (int)strlen(utf8) * 6;
}
int mui_text_o(mui_style s, float x, float y, float ox, float oy, const char* utf8) {
  (void)ox, (void)oy;
  return mui_text(s, x, y, utf8);
}
int mui_text_c(mui_style s, float x, float y, const char* utf8, rr_color c, rr_color shadow) {
  (void)c, (void)shadow;
  return mui_text(s, x, y, utf8);
}
int mui_text_width(mui_style s, const char* utf8) {
  (void)s;
  return (int)strlen(utf8) * 6;
}
float mui_text_height(mui_style s, const char* utf8) {
  (void)s, (void)utf8;
  return 14;
}
/* Phaser's basicWordWrap as mui.c does it, with the 6 px a character has in this fake */
int mui_wrap(mui_style s, const char* in, float width, char* out, size_t n) {
  (void)s;
  size_t o = 0;
  int lines = 1;
  float left = width;
  bool first = true;
  const char* p = in;
  while (*p) {
    const char* sp = p;
    while (*sp && *sp != ' ') sp++;
    const size_t wl = (size_t)(sp - p);
    const float ww = (float)wl * 6.0f + (*sp ? 6.0f : 0.0f);
    if (ww > left && !first) {
      if (o + 1 < n) out[o++] = '\n';
      lines++;
      left = width;
    }
    for (size_t i = 0; i < wl && o + 1 < n; i++) out[o++] = p[i];
    left -= ww;
    first = false;
    if (*sp) {
      if (o + 1 < n) out[o++] = ' ';
      p = sp + 1;
    } else {
      p = sp;
    }
  }
  out[o] = 0;
  return lines;
}
rr_color mui_style_color(mui_style s, bool shadow) {
  (void)s, (void)shadow;
  return 0;
}
const char* mui_t(const char* key) { return key; }
void mui_sfx(const char* key) { log_add(g_sfx, key); }
void rr_draw(const rr_frame* f, float x, float y, const rr_draw_opts* o) { (void)f, (void)x, (void)y, (void)o; }
void rr_nineslice(const rr_frame* f, float x, float y, float w, float h, int border) { (void)f, (void)x, (void)y, (void)w, (void)h, (void)border; }
void rr_rect(float x, float y, float w, float h, rr_color c) { (void)x, (void)y, (void)w, (void)h, (void)c; }

/* sprites and icons: the screen asks for them, nothing is loaded */
static int g_sprite_calls;       /* menu_sprite_load calls */
static int g_sprite_ok_after = -1; /* the load succeeds from the call after this many (-1: never) */
static int g_reclaims;           /* mui_reclaim_images calls */
static char g_dropped[256];      /* the prefixes img_drop_prefix was given */
static int g_dummy_atlas;
static float g_real_ms;   /* real time: a third of the screens' clock, which runs at the game speed (Normal 3) */
static uint32_t g_load_real, g_frame_ms;   /* the real clock at the last good load; what the picture's frame was last asked for */
bool menu_sprite_load(menu_sprite* s, const menu_mon* m, bool back) {
  (void)m, (void)back;
  g_sprite_calls++;
  memset(s, 0, sizeof *s);
  if (g_sprite_ok_after >= 0 && g_sprite_calls > g_sprite_ok_after) {
    s->atlas = (rr_atlas*)&g_dummy_atlas;
    g_load_real = (uint32_t)g_real_ms;
    return true;
  }
  return false;
}
int mui_reclaim_images(void) { return ++g_reclaims; }
void img_drop_prefix(const char* prefix) {
  if (strlen(g_dropped) + strlen(prefix) + 2 < sizeof g_dropped) strcat(strcat(g_dropped, prefix), "|");
}
void menu_sprite_free(menu_sprite* s) { memset(s, 0, sizeof *s); }
const rr_frame* menu_sprite_frame(const menu_sprite* s, uint32_t ms) {
  (void)s;
  g_frame_ms = ms;
  return NULL;
}
void menu_draw_icon_tinted(const menu_mon* m, float x, float y, float ox, float oy, float scale, rr_color tint) {
  (void)x, (void)y, (void)ox, (void)oy, (void)scale, (void)tint;
  char t[64];
  snprintf(t, sizeof t, "icon %u", m->species);
  log_add(g_drawn, t);
}

/* the typing message and the Yes / No box: menus/mui.c's rules */
static void msg_done(mui_msg* m) {
  if (m->prompt) {
    m->pending_prompt = false;
    m->awaiting_action = true;
    return;
  }
  mui_cb cb = m->cb;
  m->cb = NULL;
  if (cb) cb(m->ctx);
}
void mui_msg_show(mui_msg* m, const char* text, int delay_ms, mui_cb cb, void* ctx, bool prompt) {
  snprintf(m->text, sizeof m->text, "%s", text);
  m->delay_ms = delay_ms;
  m->cb = cb;
  m->ctx = ctx;
  m->prompt = prompt;
  m->awaiting_action = false;
  m->acc = 0;
  if (delay_ms > 0) {
    m->shown = 0;
    m->pending_prompt = prompt;
  } else {
    m->shown = (int)strlen(m->text);
    m->pending_prompt = false;
    msg_done(m);
  }
}
void mui_msg_update(mui_msg* m, float dt_ms) {
  int len = (int)strlen(m->text);
  if (m->shown >= len || m->delay_ms <= 0) return;
  m->acc += dt_ms;
  while (m->acc >= m->delay_ms && m->shown < len) {
    m->acc -= m->delay_ms;
    m->shown++;
    while (m->shown < len && ((unsigned char)m->text[m->shown] & 0xC0) == 0x80) m->shown++;
  }
  if (m->shown >= len) msg_done(m);
}
bool mui_msg_busy(const mui_msg* m) { return m->pending_prompt || m->awaiting_action || (m->delay_ms > 0 && m->shown < (int)strlen(m->text)); }
bool mui_msg_input(mui_msg* m, mui_button b) {
  if (m->pending_prompt) return true;
  if (!m->awaiting_action) return false;
  if (b != MB_ACTION && b != MB_CANCEL) return true;
  mui_sfx("ui/select");
  m->awaiting_action = false;
  mui_cb cb = m->cb;
  m->cb = NULL;
  if (cb) cb(m->ctx);
  return true;
}
int mui_msg_lines(const mui_msg* m) {
  int n = 1;
  for (const char* p = m->text; *p; p++) n += *p == '\n';
  return n;
}
void mui_msg_draw(const mui_msg* m, mui_style s, float x, float y) {
  (void)s, (void)x, (void)y;
  char t[600];
  snprintf(g_msg_text, sizeof g_msg_text, "%.*s", m->shown, m->text);
  snprintf(t, sizeof t, "message %.*s", m->shown, m->text);
  /* a wrapped message is one entry in the log: the wrap leaves the space before each line break, so a break is a space */
  for (char *r = t, *w = t;; r++) {
    if (*r == '\n') {
      if (w > t && w[-1] == ' ') continue;
      *w++ = ' ';
    } else if (!(*w++ = *r)) {
      break;
    }
  }
  log_add(g_drawn, t);
}
void mui_confirm_show(mui_confirm* c, mui_cb yes, mui_cb no, void* ctx) {
  c->active = true;
  c->cursor = 0;
  c->yes = yes;
  c->no = no;
  c->ctx = ctx;
}
bool mui_confirm_input(mui_confirm* c, mui_button b) {
  if (!c->active) return false;
  switch (b) {
    case MB_UP:
    case MB_DOWN:
      c->cursor ^= 1;
      mui_sfx("ui/select");
      return true;
    case MB_ACTION:
    case MB_CANCEL: {
      const bool yes = b == MB_ACTION && c->cursor == 0;
      c->active = false;
      mui_sfx("ui/select");
      mui_cb cb = yes ? c->yes : c->no;
      if (cb) cb(c->ctx);
      return true;
    }
    default:
      return true;
  }
}
/* mui.c's: the box at the canvas' right with its bottom edge at c->y, rows of 16 px from 7 px under its top (the widest label and 23 px wide) */
bool mui_confirm_touch(mui_confirm* c, float x, float y) {
  if (!c->active) return false;
  const int w = (int)strlen("menu:yes") * 6 > (int)strlen("menu:no") * 6 ? (int)strlen("menu:yes") * 6 : (int)strlen("menu:no") * 6;
  const float bw = w + 23, bh = 3 * 16 - 2, left = 319 - bw, top = c->y - bh;
  if (x < left || x >= 319 || y < top + 7 || y >= top + 7 + 2 * 16) return false;
  c->cursor = (int)((y - top - 7) / 16);
  return mui_confirm_input(c, MB_ACTION);
}
void mui_confirm_draw(const mui_confirm* c) {
  if (c->active) log_add(g_drawn, "confirm box");
}

/* ------------------------------------------------------------------ fakes: the UI stack and strings */

static ui_screen* g_screen;
static void (*g_option_cb)(int,void*);
static void* g_option_arg;
static int g_option_count,g_option_cursor,save_calls,fail_save_call;
static char g_option_labels[32][128];
void ui_push_options(const char* const* labels,int n,bool cancel,void(*done)(int,void*),void* arg) {
  CHECK(!g_option_cb && n>0 && n<=32,"valid independent options overlay");
  (void)cancel;g_option_cb=done;g_option_arg=arg;g_option_count=n;g_option_cursor=0;
  for(int i=0;i<n;i++)snprintf(g_option_labels[i],128,"%s",labels[i]);
}
void ui_options_select(int index) {
  if(index>=0&&index<g_option_count)g_option_cursor=index;
}
static void option_answer(int value) {
  void (*cb)(int,void*)=g_option_cb;void* arg=g_option_arg;g_option_cb=NULL;
  if(cb)cb(value,arg);
}
bool sysd_save(void) {save_calls++;return !fail_save_call || save_calls!=fail_save_call;}
/* the text entry is a screen of its own (name_entry.c, tested by name_entry_test): here it only records how it was opened, and the test ends it by
 * calling on_done. The real screen copies the initial text when it opens (name_entry.c load_initial); so does this. */
static name_entry_args g_ne;
static char g_ne_initial[256];
static int g_ne_opens,g_pops;
void name_entry_open(const name_entry_args* a) {
  g_ne=*a;
  if(a->initial) {CHECK(strlen(a->initial)<sizeof g_ne_initial,"initial text fits");snprintf(g_ne_initial,sizeof g_ne_initial,"%s",a->initial);g_ne.initial=g_ne_initial;}
  g_ne_opens++;
}
void ui_pop(void) {g_pops++;}
void ui_play_select(void) {log_add(g_sfx,"ui/select");}
void ui_play_error(void) {log_add(g_sfx,"ui/error");}
const char* i18n_type_name(int t) {static char b[24];snprintf(b,sizeof b,"Type%d",t);return b;}
const char* i18n_ability_name(int id) {static char b[40];snprintf(b,sizeof b,"Ability%d",id);return b;}
const char* i18n_move_name(int id) {return id>0 && id<PR_MOVE_COUNT?pr_moves[id].name:"?";}

ui_screen* ui_top(void) { return g_screen; }
void ui_set(ui_screen* s) {
  if (g_screen && g_screen->leave) g_screen->leave(g_screen);
  g_screen = s;
  if (s->enter) s->enter(s);
}
/* SelectStarterPhase.start plays the menu music: the screen asks for it once as it comes up */
static int g_menu_music;
void bgm_on_starter_select(void) { g_menu_music++; }
bool ui_space(ui_space_id sp) {
  (void)sp;
  return true;
}
float ui_now(void) { return 1234.5f; }
uint32_t mui_real_now(void) { return (uint32_t)g_real_ms; }
uint32_t ui_frame(void) { return 77; }
void mui_tick(float dt) { (void)dt; }
void mui_set_origin(rr_screen s, int px, int py) { (void)s, (void)px, (void)py; }

const pr_species* menu_species(uint16_t id);
const char* i18n_species_name(int id) {
  const pr_species* sp = menu_species((uint16_t)id);
  return sp ? sp->name : "?";
}
const char* i18n_t(char* out, int n, const char* key, ...) {
  snprintf(out, (size_t)n, "%s", key);
  return out;
}

/* ------------------------------------------------------------------ helpers */

static uint64_t rng_state = 0x2545F4914F6CDD1Dull;
static uint32_t rnd(uint32_t n) {
  rng_state ^= rng_state << 13;
  rng_state ^= rng_state >> 7;
  rng_state ^= rng_state << 17;
  return n ? (uint32_t)((rng_state >> 11) % n) : 0;
}

static gc_system SYS;
static gc_run RUN;

/* what the host reported */
static struct {
  int started, exited;
  gc_starter team[6];
  int n_team;
} R;
static void on_start(const gc_starter* team, int n, void* arg) {
  (void)arg;
  R.started++;
  R.n_team = n;
  memcpy(R.team, team, (size_t)n * sizeof team[0]);
}
static void on_exit_cb(void* arg) {
  (void)arg;
  R.exited++;
}

static bool open_screen_in(const char* notice, int mode) {
  memset(&R, 0, sizeof R);
  g_screen = NULL;g_option_cb=NULL;
  reset_logs();
  sh_events ev = {on_start, on_exit_cb, NULL};
  ev.mode = mode;
  return sh_open(&SYS, notice, &ev);
}
static bool open_screen(const char* notice) { return open_screen_in(notice, GAME_MODES_CLASSIC); }
static void press(mui_button b) {
  if(g_option_cb) {
    if(b==MB_UP||b==MB_DOWN)g_option_cursor=(g_option_cursor+(b==MB_UP?g_option_count-1:1))%g_option_count;
    else if(b==MB_ACTION)option_answer(g_option_cursor);
    else if(b==MB_CANCEL)option_answer(-2);
    return;
  }
  g_screen->input(g_screen,(ui_button)b);
}
static void tick(float ms) {
  for (float t = 0; t < ms; t += 16.7f) {
    g_screen->update(g_screen, 16.7f);
    g_real_ms += 16.7f / 3;
  }
}
static void draw(void) {
  g_drawn[0] = 0;
  g_screen->draw(g_screen, RR_BOTTOM);
  g_screen->draw(g_screen, RR_TOP);
  if(g_option_cb)for(int i=0;i<g_option_count;i++)log_add(g_drawn,g_option_labels[i]);
}

static bool core_takes_in(int mode, const gc_starter* team, int n, const char** why) {
  gc_run_new(&RUN, mode, "starteruitestseed0000001", 7);
  RUN.sys = &SYS;
  return gc_run_set_starters(&RUN, team, n, why);
}
static bool core_takes(const gc_starter* team, int n, const char** why) { return core_takes_in(GAME_MODES_CLASSIC, team, n, why); }

static double team_value(const gc_starter* team, int n) {
  double v = 0;
  for (int i = 0; i < n; i++) v += gc_starter_value(&SYS, team[i].species);
  return v;
}

static void random_system(int catches) {
  gc_system_init_defaults(&SYS);
  for (int i = 0; i < catches; i++) {
    const pr_species* sp = &pr_species_table[rnd(PR_SPECIES_COUNT)];
    gc_mon m;
    memset(&m, 0, sizeof m);
    m.b.species = (uint16_t)sp->id;
    m.b.gender = sp->male_permille < 0 ? -1 : (int8_t)rnd(2);
    m.b.shiny = rnd(4) == 0;
    m.ability_index = (uint8_t)rnd(2);
    m.b.nature = (uint8_t)rnd(25);
    for (int k = 0; k < 6; k++) m.b.ivs[k] = (uint8_t)rnd(32);
    gc_system_set_pokemon_caught(&SYS, &m, true, false);
  }
  for (int i = 0; i < gc_starter_cost_count; i++) {
    const uint16_t id = gc_starter_costs[i].id;
    if (SYS.dex[id].caught_attr && rnd(3) == 0) SYS.starters[id].value_reduction = rnd(3);
  }
}

/* ------------------------------------------------------------------ scenarios */

/* the way through a new save: pick two species, change one's mind, begin */
static void test_happy_path(void) {
  gc_system_init_defaults(&SYS);
  g_menu_music = 0;
  CHECK(open_screen(NULL), "the screen opens on a new save");
  CHECK(g_screen && !strcmp(g_screen->name, "starter-select"), "it is on the stack");
  CHECK(g_menu_music == 1, "the menu music was asked for %d times as the screen came up", g_menu_music);
  draw();
  CHECK(drawn("0/10"), "an empty team costs 0/10");
  CHECK(drawn("starterSelectUiHandler:randomize") && drawn("common:start"), "Randomize and Start are labelled");

  /* A on the first species: the options menu */
  press(MB_ACTION);
  draw();
  CHECK(drawn("starterSelectUiHandler:addToParty") && drawn("menu:cancel"), "the options menu offers Add to Party and Cancel");
  CHECK(count_in(g_sfx, "ui/select") >= 1, "a sound");
  reset_logs();
  press(MB_ACTION); /* Add to Party */
  CHECK(count_in(g_sfx, "cry/") == 1 && count_in(g_sfx, "ui/select") == 1, "adding plays the cry and the select sound: %s", g_sfx);
  draw();
  static sm_entry list[SS_MAX_ENTRIES];
  ss_list(&SYS, list, SS_MAX_ENTRIES, NULL);
  char want[32];
  snprintf(want, sizeof want, "%d/10", (int)list[0].cost);
  CHECK(drawn(want), "after one species the cost is %s", want);

  /* the same species again: the menu offers Remove, and Cancel leaves it */
  press(MB_ACTION);
  draw();
  CHECK(drawn("starterSelectUiHandler:removeFromParty") && !drawn("starterSelectUiHandler:addToParty"), "a member of the team offers Remove");
  press(MB_CANCEL); /* B picks the last option, Cancel */
  draw();
  CHECK(!drawn("starterSelectUiHandler:removeFromParty"), "B closes the options menu");
  CHECK(drawn(want), "and the team is as it was");

  /* a second species */
  press(MB_RIGHT);
  press(MB_ACTION);
  press(MB_ACTION);
  draw();
  const double both = list[0].cost + list[1].cost;
  snprintf(want, sizeof want, "%g/10", both);
  CHECK(drawn(want), "two species: %s", want);

  /* Start, answered No */
  reset_logs();
  press(MB_MENU);
  CHECK(count_in(g_sfx, "ui/select") == 1, "Start plays the select sound");
  tick(2500); /* the question types out */
  draw();
  CHECK(drawn("starterSelectUiHandler:confirmStartTeam") && drawn("confirm box"), "\"Begin with these Pokemon?\" with Yes / No");
  press(MB_CANCEL);
  draw();
  CHECK(!drawn("confirm box") && !drawn("starterSelectUiHandler:confirmStartTeam"), "No closes the question");
  CHECK(R.started == 0, "nothing started");

  /* Start, answered Yes */
  press(MB_MENU);
  tick(2500);
  press(MB_ACTION);
  CHECK(R.started == 1 && R.n_team == 2, "Yes: the team of %d is handed over (%d times)", R.n_team, R.started);
  CHECK(R.team[0].species == list[0].species && R.team[1].species == list[1].species, "in the order picked");
  const char* why = NULL;
  CHECK(core_takes(R.team, R.n_team, &why), "game-core takes it: %s", why ? why : "");
  CHECK(RUN.n_party == 2 && RUN.party[0].b.species == list[0].species && RUN.party[1].b.species == list[1].species, "the run's party is the team");
  CHECK(RUN.party[0].b.nature == R.team[0].nature && RUN.party[0].b.ivs[0] == 15, "its nature and IVs are the dex's");

  /* after it, the screen takes nothing more */
  press(MB_ACTION);
  press(MB_MENU);
  tick(2500);
  press(MB_ACTION);
  CHECK(R.started == 1 && R.exited == 0, "the screen is finished: %d starts, %d exits", R.started, R.exited);
}

/* a tap at canvas (x, y): the bottom screen's physical y is 30 more */
static void tap(float x, float y) { g_screen->touch(g_screen, x, y + 30); }

/* taps: the grid cells are 26 x 30 from (115, 22), the team column's icons are x 285.., Randomize is (285, 18, 34, 20) and Start (285, 158, 34, 20) */
static void test_touch(void) {
  gc_system_init_defaults(&SYS);
  CHECK(open_screen(NULL), "open for taps");
  CHECK(g_screen->touch != NULL, "the screen takes taps");
  static sm_entry list[SS_MAX_ENTRIES];
  ss_list(&SYS, list, SS_MAX_ENTRIES, NULL);
  char num[16], want[32];

  /* a tap on cell 1 points at it, the panel follows; a second tap is A: its options menu */
  tap(115 + 26 + 13, 22 + 15);
  draw();
  snprintf(num, sizeof num, "%04u", list[1].species);
  CHECK(drawn(num) && !drawn("starterSelectUiHandler:addToParty"), "one tap points at the second species (%s) and opens nothing", num);
  tap(115 + 26 + 13, 22 + 15);
  draw();
  CHECK(drawn("starterSelectUiHandler:addToParty") && drawn("menu:cancel"), "a second tap on it opens the options menu");
  /* the menu: bottom right, rows of 16 px from 7 px under its top, its bottom edge on the canvas' (109..125 Add to Party, 125..141 Customize, 141..157
   * Rename, 157..173 Cancel: Rename put a row in, and the rows above it moved up) */
  tap(300, 117);
  draw();
  snprintf(want, sizeof want, "%g/10", list[1].cost);
  CHECK(!drawn("starterSelectUiHandler:addToParty") && drawn(want), "a tap on Add to Party adds it: %s", want);

  /* a tap outside the menu is B */
  tap(115 + 13, 22 + 15);
  tap(115 + 13, 22 + 15);
  draw();
  CHECK(drawn("starterSelectUiHandler:addToParty"), "the first species' menu is open");
  tap(20, 100);
  draw();
  CHECK(!drawn("starterSelectUiHandler:addToParty") && !drawn("menu:cancel"), "a tap outside it closes it");
  snprintf(want, sizeof want, "%g/10", list[1].cost);
  CHECK(drawn(want), "without adding anything");

  /* a team member is pointed at (the first icon is at y 46) */
  tap(300, 50);
  draw();
  snprintf(num, sizeof num, "%04u", list[1].species);
  CHECK(drawn(num), "a tap on the team's first icon shows that species (%s)", num);
  CHECK(!drawn("confirm box"), "(no question)");

  /* a tap on nothing takes nothing */
  CHECK(!g_screen->touch(g_screen, 5, 5), "the corner takes nothing");

  /* Randomize adds a species at once; Start asks, and the box's rows answer */
  tap(300, 28);
  tap(300, 168);
  tick(2500);
  draw();
  CHECK(drawn("starterSelectUiHandler:confirmStartTeam") && drawn("confirm box"), "Start asks \"Begin with these Pokemon?\"");
  tap(300, 136); /* No (y 128..144) */
  draw();
  CHECK(!drawn("confirm box") && R.started == 0, "a tap on No closes the question");
  tap(300, 168);
  tick(2500);
  tap(300, 120); /* Yes (y 112..128) */
  CHECK(R.started == 1 && R.n_team == 2 && R.team[0].species == list[1].species, "a tap on Yes hands over the team of %d (first %u)", R.n_team, R.n_team ? R.team[0].species : 0);
  const char* why = NULL;
  CHECK(core_takes(R.team, R.n_team, &why), "game-core takes it: %s", why ? why : "");

  /* a long list scrolls a page at a time by the strip beside the grid (x 272..284), up in its upper half, down in its lower half */
  random_system(400);
  CHECK(open_screen(NULL), "open with many species");
  static sm_entry big[SS_MAX_ENTRIES];
  const int n = ss_list(&SYS, big, SS_MAX_ENTRIES, NULL);
  CHECK(n > 3 * SM_COLS * SM_ROWS / 2, "the list is long enough to scroll (%d species)", n);
  draw();
  snprintf(num, sizeof num, "icon %u", big[SM_PAGE].species);
  CHECK(!drawn(num), "the species one page down is not on screen yet");
  tap(278, 140);
  draw();
  CHECK(drawn(num), "a tap in the lower half of the strip scrolls a page down (%s)", num);
  tap(278, 40);
  draw();
  CHECK(!drawn(num), "a tap in the upper half scrolls back");
  CHECK(!g_screen->touch(g_screen, 278, 40 + 30), "(and there is no page above the first)");
}

/* The Pokemon picture that failed to load (texture memory full) is tried again, with the idle icon sheets given back first, instead of staying
 * blank for as long as the cursor rests on that species; and the last run's battle graphics are dropped when the screen opens. */
static void test_sprite_retry(void) {
  gc_system_init_defaults(&SYS);
  g_sprite_calls = g_reclaims = 0;
  g_dropped[0] = 0;
  g_sprite_ok_after = 2; /* two loads fail, the third works */
  CHECK(open_screen(NULL), "open");
  CHECK(strstr(g_dropped, "images/pokemon/|") && strstr(g_dropped, "images/trainer/|") && strstr(g_dropped, "images/arenas/|") &&
            strstr(g_dropped, "images/battle_anims/|") && strstr(g_dropped, "images/effects/|"),
        "the last run's battle graphics are dropped on open: %s", g_dropped);
  tick(100);
  CHECK(g_sprite_calls == 0, "the cursor has to rest first");
  tick(300);
  CHECK(g_sprite_calls == 1 && g_reclaims == 0, "the first try fails: %d calls", g_sprite_calls);
  tick(100);
  CHECK(g_sprite_calls == 1, "no second try before the wait is over");
  tick(400);
  CHECK(g_sprite_calls == 2 && g_reclaims == 1, "second try after icons are given back: %d calls %d reclaims", g_sprite_calls, g_reclaims);
  tick(300);
  CHECK(g_sprite_calls == 2, "the wait doubles");
  tick(600);
  CHECK(g_sprite_calls == 3 && g_reclaims == 2, "third try works: %d calls %d reclaims", g_sprite_calls, g_reclaims);
  tick(10000);
  CHECK(g_sprite_calls == 3 && g_reclaims == 2, "and it stays loaded");
  {
    /* its frames follow real time since the load: the 10 s of the screens' clock since then are a third of that in real time (Normal runs it 3x) */
    g_frame_ms = 0;
    draw();
    const uint32_t want = (uint32_t)g_real_ms - g_load_real;
    CHECK(g_frame_ms == want && want >= 3300 && want <= 3600, "the picture's frames are read at %u ms (real time since the load %u), not the screens' clock's 10000", (unsigned)g_frame_ms, (unsigned)want);
  }
  /* a species with no picture at all gives up */
  g_sprite_calls = g_reclaims = 0;
  g_sprite_ok_after = -1;
  CHECK(open_screen(NULL), "open again");
  tick(60000);
  CHECK(g_sprite_calls == 6 && g_reclaims == 5, "gives up after 6 tries: %d calls %d reclaims", g_sprite_calls, g_reclaims);
}

static void test_exit(void) {
  gc_system_init_defaults(&SYS);
  CHECK(open_screen(NULL), "open");
  press(MB_CANCEL); /* B on the grid */
  tick(2500);
  draw();
  CHECK(drawn("starterSelectUiHandler:confirmExit") && drawn("confirm box"), "\"Do you want to exit?\"");
  press(MB_CANCEL); /* No */
  CHECK(R.exited == 0, "No: stays");
  draw();
  CHECK(!drawn("confirm box"), "the box is gone");
  press(MB_CANCEL);
  tick(2500);
  press(MB_DOWN); /* the cursor moves to No */
  press(MB_UP);   /* and back to Yes */
  press(MB_ACTION);
  CHECK(R.exited == 1 && R.started == 0, "Yes: the screen asked to exit once");
  /* Start with nobody in the team is refused with the error sound */
  CHECK(open_screen(NULL), "open again");
  press(MB_MENU);
  CHECK(count_in(g_sfx, "ui/error") == 1 && count_in(g_sfx, "ui/select") == 0, "an empty team cannot begin");
  tick(2500);
  draw();
  CHECK(!drawn("starterSelectUiHandler:confirmStartTeam"), "and no question is asked");
}

static void test_remove(void) {
  gc_system_init_defaults(&SYS);
  CHECK(open_screen(NULL), "open");
  press(MB_ACTION);
  press(MB_ACTION); /* add the first */
  press(MB_ACTION);
  draw();
  CHECK(drawn("starterSelectUiHandler:removeFromParty"), "Remove is offered");
  press(MB_ACTION); /* Remove from Party */
  draw();
  CHECK(drawn("0/10"), "the team is empty again");
  press(MB_MENU);
  tick(2500);
  draw();
  CHECK(!drawn("confirm box"), "an emptied team cannot begin");
}

/* game-core refuses what the dex no longer allows: the box says so, the screen goes on, and the player can fix it */
static void test_refused(void) {
  gc_system_init_defaults(&SYS);
  CHECK(open_screen(NULL), "open");
  static sm_entry list[SS_MAX_ENTRIES];
  ss_list(&SYS, list, SS_MAX_ENTRIES, NULL);
  const uint16_t sp = list[0].species;
  press(MB_ACTION);
  press(MB_ACTION);
  const uint32_t natures = SYS.dex[sp].nature_attr;
  SYS.dex[sp].nature_attr = 0; /* the dex lost its nature after the screen was listed */
  press(MB_MENU);
  tick(2500);
  press(MB_ACTION);
  CHECK(R.started == 0, "game-core's refusal stops the start");
  tick(2500);
  draw();
  CHECK(drawn("message starterSelectUiHandler:invalidParty (starterSelectUiHandler:lockedNature)"), "the box says why");
  press(MB_ACTION); /* A closes the message */
  draw();
  CHECK(!drawn("message"), "the message closes");
  SYS.dex[sp].nature_attr = natures;
  press(MB_MENU);
  tick(2500);
  press(MB_ACTION);
  CHECK(R.started == 1 && R.n_team == 1 && R.team[0].species == sp, "after the fix the same team begins");
}

/* a notice for the player (an unreadable system file) waits for A */
static void test_notice(void) {
  gc_system_init_defaults(&SYS);
  CHECK(open_screen("The system data is damaged."), "open with a notice");
  tick(2500);
  draw();
  CHECK(drawn("message The system data is damaged."), "the notice is in the box");
  press(MB_RIGHT);
  press(MB_MENU);
  draw();
  CHECK(drawn("message The system data is damaged."), "buttons do not reach the screen under it");
  CHECK(!drawn("confirm box"), "Start does not ask anything under it");
  press(MB_ACTION);
  draw();
  CHECK(!drawn("message"), "A closes it");
  press(MB_ACTION);
  draw();
  CHECK(drawn("starterSelectUiHandler:addToParty") || drawn("starterSelectUiHandler:removeFromParty"), "then the screen answers");
}

/* a long notice is wrapped to the box (the message box does not wrap by itself): no line is wider than the box, nothing is lost,
 * and it still waits for A */
static void test_long_notice(void) {
  static const char text[] =
      "The system data is damaged (it failed its checksum). It is left as it is, and nothing is saved to it until it is removed.";
  gc_system_init_defaults(&SYS);
  CHECK(open_screen(text), "open with a long notice");
  tick(5000);
  draw();
  CHECK(g_msg_text[0] != 0, "the notice is in the box");
  char shown[600];
  snprintf(shown, sizeof shown, "%s", g_msg_text);
  CHECK(strchr(shown, '\n') != NULL, "a notice of %zu characters takes more than one line", strlen(text));
  int widest = 0, len = 0, lines = 1;
  char joined[600];
  size_t j = 0;
  for (const char* q = shown; *q; q++) {
    if (*q == '\n') {
      lines++;
      if (len > widest) widest = len;
      len = 0;
      if (j == 0 || joined[j - 1] != ' ') joined[j++] = ' '; /* the wrap keeps the space before a break */
    } else {
      len++;
      joined[j++] = *q;
    }
  }
  if (len > widest) widest = len;
  joined[j] = 0;
  CHECK(widest * 6 <= MUI_W - 2 - 16, "no line is wider than the box (%d characters)", widest);
  CHECK(lines <= 3, "it takes %d lines", lines);
  CHECK(!strcmp(joined, text), "nothing is lost in the wrap");
  press(MB_ACTION);
  draw();
  CHECK(!drawn("message"), "A closes it");
}

/* everything unlocked: fill the budget; the screen never lets the cost go over it */
static void test_budget(void) {
  gc_system_init_defaults(&SYS);
  for (int i = 0; i < gc_starter_cost_count; i++) {
    const uint16_t id = gc_starter_costs[i].id;
    SYS.dex[id].caught_attr = gc_species_full_unlocks_data(id);
    SYS.dex[id].nature_attr = 0x3FFFFFEu;
    SYS.starters[id].ability_attr = 7;
  }
  CHECK(open_screen(NULL), "open");
  static sm_entry list[SS_MAX_ENTRIES];
  const int n = ss_list(&SYS, list, SS_MAX_ENTRIES, NULL);
  CHECK(n == gc_starter_cost_count, "%d species", n);
  for (int rounds = 0; rounds < n; rounds++) { /* A, A on every species in turn */
    press(MB_ACTION);
    press(MB_ACTION);
    press(MB_RIGHT);
  }
  press(MB_MENU);
  tick(2500);
  press(MB_ACTION);
  CHECK(R.started == 1, "the team begins");
  CHECK(R.n_team >= 1 && R.n_team <= 6, "%d members", R.n_team);
  CHECK(team_value(R.team, R.n_team) <= 10.0 + 1e-9, "its cost %g is within the budget", team_value(R.team, R.n_team));
  const char* why = NULL;
  CHECK(core_takes(R.team, R.n_team, &why), "game-core takes it: %s", why ? why : "");
}

/* Endless and Spliced Endless have a 15 point budget (getRunValueLimit). The screen showed it, but the host checked the confirmed team
 * against Classic's 10 and refused every team between 10 and 15 points at Begin ("invalid party"), so the extra points could not be
 * spent. Here the team is built through the screen, over 10 points, and has to start in the mode that gave the budget. */
static void test_budget_endless(void) {
  const int modes[] = {GAME_MODES_CLASSIC, GAME_MODES_ENDLESS, GAME_MODES_SPLICED_ENDLESS};
  for (int m = 0; m < 3; m++) {
    const int mode = modes[m];
    const int budget = mode == GAME_MODES_CLASSIC ? 10 : 15;
    gc_system_init_defaults(&SYS);
    for (int i = 0; i < gc_starter_cost_count; i++) {
      const uint16_t id = gc_starter_costs[i].id;
      SYS.dex[id].caught_attr = gc_species_full_unlocks_data(id);
      SYS.dex[id].nature_attr = 0x3FFFFFEu;
      SYS.starters[id].ability_attr = 7;
    }
    CHECK(open_screen_in(NULL, mode), "mode %d: open", mode);
    draw();
    char want[16];
    snprintf(want, sizeof want, "0/%d", budget);
    CHECK(drawn(want), "mode %d: an empty team costs %s", mode, want);
    static sm_entry list[SS_MAX_ENTRIES];
    const int n = ss_list(&SYS, list, SS_MAX_ENTRIES, NULL);
    for (int rounds = 0; rounds < n; rounds++) { /* A, A on every species in turn: the team fills up to the budget */
      press(MB_ACTION);
      press(MB_ACTION);
      press(MB_RIGHT);
    }
    press(MB_MENU);
    tick(2500);
    press(MB_ACTION);
    CHECK(R.started == 1, "mode %d: the team begins (%d starts)", mode, R.started);
    const double v = R.started ? team_value(R.team, R.n_team) : 0;
    printf("  mode %d: %d members, %g of %d points\n", mode, R.n_team, v, budget);
    CHECK(v <= budget + 1e-9, "mode %d: its cost %g is within %d", mode, v, budget);
    if (mode != GAME_MODES_CLASSIC) CHECK(v > 10 + 1e-9, "mode %d: the team spends more than Classic's 10 points (%g)", mode, v);
    const char* why = NULL;
    CHECK(core_takes_in(mode, R.team, R.n_team, &why), "mode %d: game-core takes it: %s", mode, why ? why : "");
  }
}

/* Challenge Mode with Fresh Start: the screen shows the dex as a new save would (a copy: the player's own system is never changed), the team
 * built through it is accepted by game-core with the same challenges, and the real data is as it was afterwards */
static gc_system SYS_BEFORE;
static void test_fresh_start_screen(void) {
  gc_system_init_defaults(&SYS);
  for (int i = 0; i < gc_starter_cost_count; i++) {
    const uint16_t id = gc_starter_costs[i].id;
    SYS.dex[id].caught_attr = gc_species_full_unlocks_data(id);
    SYS.dex[id].nature_attr = 0x3FFFFFEu;
    SYS.starters[id].ability_attr = 7;
    SYS.starters[id].passive_attr = 3;
    SYS.starters[id].value_reduction = 2;
  }
  memcpy(&SYS_BEFORE, &SYS, sizeof SYS);
  gc_challenge_set fresh = {{0}};
  fresh.value[CHALLENGES_FRESH_START] = 1;
  memset(&R, 0, sizeof R);
  g_screen = NULL;
  g_option_cb = NULL;
  reset_logs();
  sh_events ev = {on_start, on_exit_cb, NULL};
  ev.mode = GAME_MODES_CHALLENGE;
  ev.challenges = &fresh;
  CHECK(sh_open(&SYS, NULL, &ev), "Challenge Mode: the starter select opens with Fresh Start");
  CHECK(starter_model()->n > 0 && starter_model()->pick_ok && starter_model()->party_ok, "with the challenge callbacks");
  draw();
  CHECK(drawn("0/10"), "the Challenge budget is Classic's 10");
  for (int rounds = 0; rounds < starter_model()->n && rounds < 400; rounds++) {
    press(MB_ACTION);
    press(MB_ACTION);
    press(MB_RIGHT);
  }
  press(MB_MENU);
  tick(2500);
  press(MB_ACTION);
  CHECK(R.started == 1 && R.n_team >= 1, "the team begins (%d members)", R.n_team);
  CHECK(!memcmp(&SYS_BEFORE, &SYS, sizeof SYS), "the player's own system data is as it was after the screen");
  const char* why = NULL;
  gc_run_new(&RUN, GAME_MODES_CHALLENGE, "starteruitestseed0000001", 7);
  RUN.sys = &SYS;
  CHECK(gc_run_set_challenges(&RUN, &fresh, &why), "game-core takes the challenges: %s", why ? why : "");
  CHECK(R.started && gc_run_set_starters(&RUN, R.team, R.n_team, &why), "game-core takes the team under Fresh Start: %s", why ? why : "");
  ui_screen other = {0};
  ui_set(&other); /* the app moves on: the screen is left */
  CHECK(ss_challenge_listed(1) && ss_challenge_pick_valid(&SYS, 1, false), "the challenges are off again after the screen");
}

/* Challenge Mode: Exit on the starter select opens the challenge screen over it, and that screen's Start calls sh_open again while the starter
 * select is still the screen below. The screen that comes back must answer buttons (it used to be left by its own ui_set and come back
 * closed: a black screen that took nothing), and Fresh Start's copy of the system is not leaked (ASan checks) */
static void test_reopen_over_itself(void) {
  gc_system_init_defaults(&SYS);
  gc_challenge_set fresh = {{0}};
  fresh.value[CHALLENGES_FRESH_START] = 1;
  memset(&R, 0, sizeof R);
  g_screen = NULL;
  g_option_cb = NULL;
  reset_logs();
  sh_events ev = {on_start, on_exit_cb, NULL};
  ev.mode = GAME_MODES_CHALLENGE;
  ev.challenges = &fresh;
  CHECK(sh_open(&SYS, NULL, &ev), "the starter select opens (Fresh Start)");
  ui_screen* first = g_screen;
  CHECK(first && starter_active(), "it is up and active");
  CHECK(sh_open(&SYS, NULL, &ev), "it opens again while it is the screen below");
  CHECK(g_screen == first, "still the same screen");
  CHECK(starter_active(), "the reopened starter select is active (not closed by its own ui_set)");
  const int before = starter_model()->cursor;
  press(MB_RIGHT);
  CHECK(starter_model()->cursor != before, "and it takes a button (cursor %d -> %d)", before, starter_model()->cursor);
  /* a new run after leaving it opens it as usual */
  ui_screen other = {0};
  ui_set(&other);
  CHECK(!starter_active(), "leaving it closes it");
  CHECK(sh_open(&SYS, NULL, &ev) && starter_active(), "and it opens again from another screen");
  ui_set(&other);
}

/* random buttons on random systems: nothing breaks, and every team handed over starts a run */
static void test_fuzz(int sessions) {
  long presses = 0, teams = 0, exits = 0;
  for (int s = 0; s < sessions; s++) {
    random_system((int)rnd(300));
    if (!open_screen(NULL)) continue; /* a system with nothing to list: cannot happen with the defaults, but is not an error */
    for (int i = 0; i < 600; i++) {
      const uint32_t r = rnd(100);
      if (r < 70)
        press((mui_button)rnd(9)); /* UP DOWN LEFT RIGHT SUBMIT ACTION CANCEL MENU STATS */
      else if (r < 90)
        press(MB_ACTION);
      else
        tick((float)rnd(3000));
      presses++;
      if (rnd(40) == 0) draw();
      if (R.started) {
        const char* why = NULL;
        teams++;
        CHECK(R.n_team >= 1 && R.n_team <= 6, "team size %d", R.n_team);
        CHECK(team_value(R.team, R.n_team) <= 10.0 + 1e-9, "cost %g over the budget", team_value(R.team, R.n_team));
        CHECK(core_takes(R.team, R.n_team, &why), "game-core refused a team the screen handed over: %s", why ? why : "?");
        open_screen(NULL);
      }
      if (R.exited) {
        exits++;
        open_screen(NULL);
      }
    }
  }
  printf("  %d sessions, %ld presses, %ld teams handed over (all taken by game-core), %ld exits\n", sessions, presses, teams, exits);
  CHECK(teams > 0, "the fuzz must reach Start sometimes");
}

static void choose_option(const char* text) {
  CHECK(g_option_cb!=NULL,"options open for %s",text);
  for(int i=0;i<g_option_count;i++)if(strstr(g_option_labels[i],text)) {option_answer(i);return;}
  CHECK(false,"missing option %s",text);
}
static void test_customization(void) {
  gc_system_init_defaults(&SYS);
  SYS.starters[1].candy_count=100;SYS.starters[1].egg_moves=15;
  gc_system_unlock_species_nature(&SYS,1,3);
  gc_mon caught={0};caught.b.species=1;caught.b.shiny=true;caught.b.gender=0;caught.variant=2;caught.b.nature=7;
  CHECK(gc_system_set_pokemon_caught(&SYS,&caught,true,false),"catch shiny and its nature");
  CHECK(open_screen(NULL),"open customization");
  press(MB_ACTION);press(MB_DOWN);press(MB_ACTION);
  choose_option("Nature");choose_option("adamant");
  gc_starter selected;CHECK(ss_starter(&SYS,1,&selected)&&selected.nature==3,"chosen unlocked nature");
  choose_option("Shiny tier");choose_option("Epic shiny");
  CHECK(ss_starter(&SYS,1,&selected)&&selected.shiny&&selected.variant==2,"chosen unlocked epic shiny");
  choose_option("Moves");option_answer(0);
  uint16_t pool[64];int n=gc_starter_moves(&SYS,1,0,pool,64);
  CHECK(n>4,"unlocked egg move choices available");
  const int chosen=pool[n-1];choose_option(i18n_move_name(chosen));
  CHECK(ss_starter(&SYS,1,&selected)&&selected.moves[0]==chosen,"chosen egg move reaches actual starter");
  option_answer(-2); /* slots -> categories */
  int cost=gc_system_starter_unlock_cost(1),before=SYS.starters[1].candy_count;
  choose_option("Use candies");choose_option("Unlock passive");
  CHECK(SYS.starters[1].passive_attr==3&&SYS.starters[1].candy_count==before-cost,"passive debit and enable");
  choose_option("Use candies");choose_option("Unlock hidden ability");
  CHECK((SYS.starters[1].ability_attr&4)&&SYS.starters[1].candy_count==before-2*cost,"hidden ability at approved passive cost");
  CHECK(ss_starter(&SYS,1,&selected)&&selected.ability_index==2,"purchased hidden ability selected");
  choose_option("Ability");option_answer(0); /* choose regular ability */
  CHECK(ss_starter(&SYS,1,&selected)&&selected.ability_index==0,"regular ability still selectable");
  gc_starter_entry old=SYS.starters[1];fail_save_call=save_calls+2;
  choose_option("Shiny tier");choose_option("Normal");fail_save_call=0;
  CHECK(!memcmp(&old,&SYS.starters[1],sizeof old),"failed profile write rolls back choice");
  tick(4000);press(MB_ACTION); /* dismiss failure message */
  draw();CHECK(drawn("Luck: D (0/14)"),"empty team luck shown");
  /* Confirmed team and preview both read the stored choices. */
  uint16_t id=1;gc_starter team[6];const char* why=NULL;
  CHECK(ss_team(&SYS,GAME_MODES_CLASSIC,&id,1,team,&why)&&team[0].moves[0]==chosen&&team[0].nature==3&&team[0].variant==2,"actual starting team retains choices");
  CHECK(core_takes(team,1,&why),"customized team accepted by real game-core");
  static unsigned char profile[1024*1024];static gc_system restored;
  size_t bytes=gc_system_save(&SYS,profile,sizeof profile);
  CHECK(bytes&&gc_system_load(&restored,profile,bytes,&why),"save customized profile");
  gc_starter again;CHECK(ss_starter(&restored,1,&again)&&again.nature==3&&again.variant==2&&again.moves[0]==chosen,"choices survive profile reload");
  CHECK(restored.starters[1].candy_count==before-2*cost&&(restored.starters[1].ability_attr&4),"purchases survive reload");
  SYS.starters[1].candy_count=100;
  open_screen(NULL);press(MB_ACTION);press(MB_DOWN);press(MB_ACTION);
  gc_starter_entry egg_old=SYS.starters[1];int old_eggs=SYS.n_eggs;
  fail_save_call=save_calls+2;
  choose_option("Use candies");choose_option("Buy species egg");fail_save_call=0;
  CHECK(SYS.n_eggs==old_eggs&&!memcmp(&egg_old,&SYS.starters[1],sizeof egg_old),"failed egg save rolls back egg and candy");
  tick(4000);press(MB_ACTION);
  open_screen(NULL);press(MB_ACTION);press(MB_DOWN);press(MB_ACTION);
  choose_option("Use candies");choose_option("Buy species egg");
  CHECK(SYS.n_eggs==old_eggs+1&&SYS.eggs[old_eggs].species==1&&SYS.eggs[old_eggs].source_type==3,"species egg appended");
  CHECK(SYS.starters[1].candy_count==100-gc_system_species_egg_cost(&SYS,1),"species egg candy debited");
  bytes=gc_system_save(&SYS,profile,sizeof profile);
  CHECK(bytes&&gc_system_load(&restored,profile,bytes,&why)&&restored.n_eggs==SYS.n_eggs,"purchased egg saved");
  CHECK(!memcmp(&restored.eggs[old_eggs],&SYS.eggs[old_eggs],sizeof(gc_egg)),"purchased egg properties retained");
  open_screen(NULL);press(MB_ACTION);press(MB_ACTION);draw();
  CHECK(drawn("Luck: B- (3/14)"),"selected epic shiny contributes three pre-run luck");
}

/* the form and gender buttons (L, ZL) on the grid, and the Form / Gender rows of Customize, for the species lorenzo asked about:
 * Pikachu (forms), Oricorio (styles), Salandit (sexes only), Indeedee (sexes that are forms) */
static bool cycle_input(mui_button b) { return g_screen->input(g_screen, (ui_button)b); }
static const sm_entry* entry_of(uint16_t species) { return sm_find(starter_model(), species); }
static void only_these_species(void) {
  gc_system_init_defaults(&SYS);
  for (int i = 0; i < gc_starter_cost_count; i++) {
    const uint16_t id = gc_starter_costs[i].id;
    SYS.dex[id].caught_attr = SYS.dex[id].seen_attr = 0;
    SYS.dex[id].nature_attr = 0;
    SYS.starters[id].ability_attr = 0;
  }
  static const uint16_t four[] = {25, 741, 757, 876};
  for (int i = 0; i < 4; i++) {
    SYS.dex[four[i]].caught_attr = SYS.dex[four[i]].seen_attr = gc_species_full_unlocks_data(four[i]) | 1ull;
    SYS.dex[four[i]].nature_attr = 0x3FFFFFEu;
    SYS.starters[four[i]].ability_attr = 7;
  }
}
static void test_cycle_buttons(void) {
  only_these_species();
  CHECK(open_screen(NULL) && starter_model()->n == 4, "four species listed");
  CHECK(starter_model()->entries[0].species == 25 && starter_model()->entries[1].species == 741 && starter_model()->entries[3].species == 876, "in order");

  /* Pikachu is under the cursor: L steps through its eight forms and back */
  reset_logs();
  const int saves = save_calls;
  CHECK(cycle_input(MB_CYCLE_FORM), "L is taken");
  CHECK(count_in(g_sfx, "ui/select") == 1, "and plays the select sound: %s", g_sfx);
  CHECK(entry_of(25)->form == 1 && SYS.starters[25].form_preference == 1 && (SYS.starters[25].preference_flags & 8), "Pikachu is in its second form, stored");
  CHECK(save_calls > saves, "the choice is written to the SD card");
  CHECK(entry_of(25)->species == 25 && starter_model()->n == 4, "the list is the same");
  for (int k = 2; k <= 7; k++) {
    cycle_input(MB_CYCLE_FORM);
    CHECK(entry_of(25)->form == k, "form %d", k);
  }
  cycle_input(MB_CYCLE_FORM);
  CHECK(entry_of(25)->form == 0, "after the eight offered forms Pikachu is back in the first (Gigantamax is never offered)");
  CHECK(cycle_input(MB_CYCLE_GENDER), "ZL is taken");
  CHECK(entry_of(25)->female && (SYS.starters[25].preference_flags & 16) && SYS.starters[25].gender_preference == 1, "Pikachu is female, stored");
  cycle_input(MB_CYCLE_GENDER);
  CHECK(!entry_of(25)->female, "and male again");

  /* the panel reads the new choice: the described form is the one drawn and the sprite is asked again */
  cycle_input(MB_CYCLE_FORM);
  starter_info info;
  ss_describe(&SYS, 25, &info);
  CHECK(info.mon.form == 1, "the panel is described with form 1");
  cycle_input(MB_CYCLE_FORM);
  cycle_input(MB_CYCLE_FORM);
  CHECK(entry_of(25)->form == 3, "three forms");

  /* Oricorio: four styles */
  press(MB_RIGHT);
  CHECK(sm_species(starter_model()) == 741, "the cursor is on Oricorio");
  for (int k = 1; k <= 3; k++) {
    CHECK(cycle_input(MB_CYCLE_FORM) && entry_of(741)->form == k, "Oricorio style %d", k);
  }
  cycle_input(MB_CYCLE_FORM);
  CHECK(entry_of(741)->form == 0, "and round");

  /* Salandit has two sexes and one form: L does nothing, ZL flips */
  press(MB_RIGHT);
  CHECK(sm_species(starter_model()) == 757, "the cursor is on Salandit");
  reset_logs();
  const gc_starter_entry sal = SYS.starters[757];
  CHECK(!cycle_input(MB_CYCLE_FORM) && !memcmp(&sal, &SYS.starters[757], sizeof sal) && !strstr(g_sfx, "ui/"), "L does nothing for a species with one form, silently");
  CHECK(cycle_input(MB_CYCLE_GENDER) && entry_of(757)->female, "ZL makes Salandit female");

  /* Indeedee: the sexes are the forms */
  press(MB_RIGHT);
  CHECK(sm_species(starter_model()) == 876 && !entry_of(876)->female && entry_of(876)->form == 0, "Indeedee is male");
  CHECK(cycle_input(MB_CYCLE_GENDER) && entry_of(876)->female && entry_of(876)->form == 1, "ZL gives the female and the female's form");
  CHECK(cycle_input(MB_CYCLE_FORM) && !entry_of(876)->female && entry_of(876)->form == 0, "L back to the male form and the male");

  /* only with the cursor on a species in the grid */
  {
    const gc_starter_entry before = SYS.starters[876];
    press(MB_ACTION); /* the screen's options menu opens */
    cycle_input(MB_CYCLE_FORM);
    cycle_input(MB_CYCLE_GENDER);
    CHECK(!memcmp(&before, &SYS.starters[876], sizeof before) && starter_model()->n_party == 0, "the buttons change nothing under the options menu");
    press(MB_CANCEL);
  }
  press(MB_LEFT);
  press(MB_LEFT);
  press(MB_LEFT); /* Pikachu again */
  press(MB_ACTION);
  press(MB_ACTION); /* Add to Party */
  CHECK(starter_model()->n_party == 1 && starter_model()->party[0] == 25, "Pikachu is on the team");
  CHECK(cycle_input(MB_CYCLE_FORM) && entry_of(25)->form == 4, "the team member's icon follows the new form (%d)", entry_of(25)->form);
  tap(290, (float)sm_party_icon_y(0) + 4); /* the team member's icon: the cursor goes to the team */
  CHECK(starter_model()->focus == SM_PARTY, "the cursor is on the team");
  {
    const gc_starter_entry before = SYS.starters[25];
    CHECK(!cycle_input(MB_CYCLE_FORM) && !cycle_input(MB_CYCLE_GENDER) && !memcmp(&before, &SYS.starters[25], sizeof before), "not with the cursor on the team");
  }
  press(MB_UP); /* the first team member's up: Randomize */
  CHECK(starter_model()->focus == SM_RANDOM && !cycle_input(MB_CYCLE_FORM) && !cycle_input(MB_CYCLE_GENDER) && entry_of(25)->form == 4, "not on Randomize");
  press(MB_DOWN);
  press(MB_DOWN); /* the team, then Start */
  CHECK(starter_model()->focus == SM_START && !cycle_input(MB_CYCLE_FORM) && !cycle_input(MB_CYCLE_GENDER) && entry_of(25)->form == 4, "not on Start");
  /* the team that begins carries the chosen form */
  press(MB_MENU);
  tick(2500);
  press(MB_ACTION);
  CHECK(R.started == 1 && R.n_team == 1 && R.team[0].species == 25 && R.team[0].form == 4, "the team starts with Pikachu in form %d", R.team[0].form);
  const char* why = NULL;
  CHECK(core_takes(R.team, R.n_team, &why) && RUN.party[0].b.form == 4, "game-core takes it and the run's Pikachu has the form: %s", why ? why : "");

  /* a profile that cannot be written: the change is undone and said so */
  only_these_species();
  CHECK(open_screen(NULL), "reopen");
  const gc_starter_entry old = SYS.starters[25];
  fail_save_call = save_calls + 2; /* the settling save passes, the save of the change fails */
  reset_logs();
  CHECK(!cycle_input(MB_CYCLE_FORM), "a form that could not be saved is not taken");
  fail_save_call = 0;
  CHECK(!memcmp(&old, &SYS.starters[25], sizeof old) && entry_of(25)->form == 0, "and the choice is undone");
  CHECK(!strstr(g_sfx, "ui/select"), "without the select sound");
  tick(4000);
  press(MB_ACTION); /* the failure message */

  /* the Customize lists: Form for Pikachu and Oricorio, Gender for the species with two sexes, neither where there is nothing to pick */
  only_these_species();
  CHECK(open_screen(NULL), "reopen");
  press(MB_ACTION);
  press(MB_DOWN);
  press(MB_ACTION); /* Customize */
  bool form_row = false, gender_row = false;
  for (int i = 0; i < g_option_count; i++) {
    form_row |= !strcmp(g_option_labels[i], "Form");
    gender_row |= !strcmp(g_option_labels[i], "Gender");
  }
  CHECK(form_row && gender_row, "Pikachu's Customize has Form and Gender");
  choose_option("Form");
  CHECK(g_option_count == 8, "eight forms offered, not the Gigantamax: %d", g_option_count);
  CHECK(strstr(g_option_labels[0], "* "), "the current one is marked: %s", g_option_labels[0]);
  choose_option("Cool Cosplay");
  CHECK(entry_of(25)->form == 3 && SYS.starters[25].form_preference == 3, "chosen from the list: form 3");
  choose_option("Gender");
  CHECK(g_option_count == 2, "two sexes");
  choose_option("Female");
  CHECK(entry_of(25)->female && entry_of(25)->form == 3, "female, form kept");
  option_answer(-2); /* leave Customize */
  press(MB_RIGHT);
  press(MB_RIGHT);
  press(MB_ACTION);
  press(MB_DOWN);
  press(MB_ACTION); /* Salandit's Customize */
  form_row = gender_row = false;
  for (int i = 0; i < g_option_count; i++) {
    form_row |= !strcmp(g_option_labels[i], "Form");
    gender_row |= !strcmp(g_option_labels[i], "Gender");
  }
  CHECK(!form_row && gender_row, "Salandit's Customize has Gender and no Form");
  option_answer(-2);
}

static void test_no_hidden_ability_purchase(void){
  gc_system_init_defaults(&SYS);
  SYS.dex[1].caught_attr=SYS.dex[4].caught_attr=SYS.dex[7].caught_attr=0;
  gc_mon mew={0};mew.b.species=SPECIES_ID_MEW;mew.b.gender=-1;
  CHECK(gc_system_set_pokemon_caught(&SYS,&mew,true,false),"unlock Mew");
  const pr_species *sp=menu_species(SPECIES_ID_MEW);CHECK(sp&&!pr_forms[sp->form0].ability_hidden,"Mew has no hidden ability");
  SYS.starters[SPECIES_ID_MEW].candy_count=100;
  CHECK(open_screen(NULL),"open Mew customization");press(MB_ACTION);press(MB_DOWN);press(MB_ACTION);choose_option("Use candies");
  for(int i=0;i<g_option_count;i++)CHECK(!strstr(g_option_labels[i],"hidden ability"),"no unavailable hidden ability offer: %s",g_option_labels[i]);
  gc_starter_entry before=SYS.starters[SPECIES_ID_MEW];
  CHECK(!gc_system_buy_starter_unlock(&SYS,SPECIES_ID_MEW,true)&&!memcmp(&before,&SYS.starters[SPECIES_ID_MEW],sizeof before),"stale hidden ability purchase cannot spend candy");
}

static void test_candy_cost_reductions(void){
  gc_system_init_defaults(&SYS);SYS.starters[1].candy_count=200;
  CHECK(open_screen(NULL),"open cost customization");press(MB_ACTION);press(MB_DOWN);press(MB_ACTION);
  choose_option("Use candies");choose_option("Reduce cost");
  CHECK(SYS.starters[1].value_reduction==1&&SYS.starters[1].candy_count==180&&gc_starter_value(&SYS,1)==2,"first reduction at native cost");
  gc_starter_entry old=SYS.starters[1];fail_save_call=save_calls+2;
  choose_option("Use candies");choose_option("Reduce cost");fail_save_call=0;
  CHECK(!memcmp(&old,&SYS.starters[1],sizeof old),"failed reduction profile save rolls back debit and cost");
  tick(4000);press(MB_ACTION);press(MB_ACTION);press(MB_DOWN);press(MB_ACTION);choose_option("Use candies");choose_option("Reduce cost");
  CHECK(SYS.starters[1].value_reduction==2&&SYS.starters[1].candy_count==130&&gc_starter_value(&SYS,1)==1,"second reduction at native cost");
  choose_option("Use candies");for(int i=0;i<g_option_count;i++)CHECK(!strstr(g_option_labels[i],"Reduce cost"),"no third purchase");
}


/* ---------------------------------------------------------------- Rename (the options menu's row): the nickname is kept per species in the
 * profile, shown in the panel, and given to the Pokemon the starter becomes */

#define KANA "\xE3\x81\x82"
#define FIRE "\xF0\x9F\x94\xA5"
static bool same(const char* a,const char* b) {return a&&b&&!strcmp(a,b);}
/* is `line` one whole line of the log (each text drawn is a line) */
static bool has_line(const char* log,const char* line) {
  const size_t k=strlen(line);
  for(const char* p=log;*p;) {
    const char* e=strchr(p,'\n');const size_t len=e?(size_t)(e-p):strlen(p);
    if(len==k&&!strncmp(p,line,k))return true;
    if(!e)break;
    p=e+1;
  }
  return false;
}
static void draw_bottom(void) {g_drawn[0]=0;g_screen->draw(g_screen,RR_BOTTOM);}
static void draw_top(void) {g_drawn[0]=0;g_screen->draw(g_screen,RR_TOP);}
/* the options menu of the species under the cursor, then the row after Customize */
static void open_rename(void) {
  press(MB_ACTION);press(MB_DOWN);press(MB_DOWN);press(MB_ACTION);
}
/* the text entry ends: what it hands over (NULL = cancelled) */
static void entry_done(const char* text) {
  CHECK(g_ne.on_done!=NULL,"a text entry is open");
  if(!g_ne.on_done)return;
  void (*done)(const char*,void*)=g_ne.on_done;void* arg=g_ne.arg;g_ne.on_done=NULL;
  done(text,arg);
}
static void rename_with(const char* text) {open_rename();entry_done(text);}

static void test_rename(void) {
  gc_system_init_defaults(&SYS);
  CHECK(open_screen(NULL),"open the rename test");
  const int opens0=g_ne_opens,pops0=g_pops,saves0=save_calls;
  const uint16_t sp=sm_species(starter_model());
  const char* plain=i18n_species_name(sp);
  CHECK(sp!=0&&!*gc_system_starter_nickname(&SYS,sp),"the first species has no nickname");

  /* the options menu lists Rename after Customize and before Cancel */
  press(MB_ACTION);
  draw();
  CHECK(drawn("menu:rename")&&drawn("Customize")&&drawn("menu:cancel"),"the options menu offers Rename");
  CHECK(strstr(g_drawn,"Customize")<strstr(g_drawn,"menu:rename")&&strstr(g_drawn,"menu:rename")<strstr(g_drawn,"menu:cancel"),"in the order Customize, Rename, Cancel");
  press(MB_DOWN);press(MB_DOWN);press(MB_ACTION);
  draw();
  CHECK(!drawn("menu:rename")&&!drawn("menu:cancel"),"choosing it closes the options menu");
  CHECK(g_ne_opens==opens0+1&&g_ne.on_done!=NULL,"and opens the text entry");
  CHECK(same(g_ne.title_key,"menu:renamePokemon")&&same(g_ne.label_key,"menu:nickname")&&same(g_ne.ok_key,"menu:rename")&&same(g_ne.cancel_key,"menu:cancel"),"with upstream's words");
  CHECK(g_ne.max_chars==20,"at most 20 characters");
  CHECK(g_ne.overlay,"over the starter screen, which is not replaced");
  CHECK(g_ne.initial&&!*g_ne.initial,"the form starts empty when the species has no nickname (not with its name)");
  CHECK(g_pops==pops0&&save_calls==saves0,"nothing popped or saved yet");

  /* cancelled: nothing changes, nothing is written */
  int saves=save_calls,pops=g_pops;
  entry_done(NULL);
  CHECK(g_pops==pops+1,"the entry is popped");
  CHECK(!*gc_system_starter_nickname(&SYS,sp)&&save_calls==saves,"cancelling changes and saves nothing");

  /* a nickname: kept in the profile, saved, shown in the panel in the species' place */
  reset_logs();
  rename_with("Sparky");
  CHECK(g_pops==pops+2,"popped again");
  CHECK(!strcmp(gc_system_starter_nickname(&SYS,sp),"Sparky"),"the nickname is the species' in the profile");
  CHECK(save_calls==saves+2,"saved (the pending transaction first, then the change): %d calls",save_calls-saves);
  CHECK(count_in(g_sfx,"ui/select")>=1&&!count_in(g_sfx,"ui/error"),"with the select sound");
  draw_bottom();
  CHECK(drawn("Sparky")&&!drawn(plain),"the panel shows the nickname and no longer the species name (%s)",plain);
  draw_top();
  CHECK(drawn("Sparky")&&!drawn(plain),"so does the top screen");
  gc_starter st;
  CHECK(ss_starter(&SYS,sp,&st)&&!strcmp(st.nickname,"Sparky"),"the starter handed to a run carries it");
  starter_info info;
  ss_describe(&SYS,sp,&info);
  CHECK(!strcmp(info.mon.name,"Sparky"),"and the panel's data");
  CHECK(strcmp(gc_system_starter_nickname(&SYS,sp+1),"Sparky"),"no other species has it");

  /* the form starts with the stored nickname */
  open_rename();
  CHECK(g_ne.initial&&!strcmp(g_ne.initial,"Sparky"),"the form starts with the nickname: %s",g_ne.initial?g_ne.initial:"(none)");
  /* cancelled with a nickname in place: it stays, nothing is written */
  saves=save_calls;
  entry_done(NULL);
  CHECK(!strcmp(gc_system_starter_nickname(&SYS,sp),"Sparky")&&save_calls==saves,"cancelling keeps the nickname and writes nothing");
  /* the same text again writes nothing */
  open_rename();
  entry_done("Sparky");
  CHECK(save_calls==saves&&!strcmp(gc_system_starter_nickname(&SYS,sp),"Sparky"),"the same text is not written again");
  /* another one replaces it (no tail of the longer one) */
  rename_with("Em");
  CHECK(!strcmp(gc_system_starter_nickname(&SYS,sp),"Em")&&SYS.n_starter_nicknames==1,"another replaces it");
  for(size_t k=3;k<sizeof SYS.starter_nicknames[0].text;k++)CHECK(SYS.starter_nicknames[0].text[k]==0,"no tail");

  /* it starts a run: the team's first Pokemon is called by it */
  press(MB_ACTION);press(MB_ACTION); /* Add to Party */
  CHECK(starter_model()->n_party==1,"on the team");
  press(MB_MENU);tick(2500);
  const char* why=NULL;
  press(MB_ACTION); /* Yes */
  CHECK(R.started==1&&R.n_team==1&&!strcmp(R.team[0].nickname,"Em"),"the team handed over carries the nickname");
  CHECK(core_takes(R.team,R.n_team,&why),"game-core takes it: %s",why?why:"");
  CHECK(!strcmp(RUN.party[0].b.nickname,"Em"),"the Pokemon of the run has it");

  /* it outlives the run and the program: saved with the profile, loaded, and the next starter screen shows it */
  static unsigned char profile[1024*1024];static gc_system restored;
  const size_t bytes=gc_system_save(&SYS,profile,sizeof profile);
  CHECK(bytes&&gc_system_load(&restored,profile,bytes,&why),"the profile saves and loads");
  CHECK(!strcmp(gc_system_starter_nickname(&restored,sp),"Em"),"the nickname survives the reload");
  gc_system keep;memcpy(&keep,&SYS,sizeof keep);
  memcpy(&SYS,&restored,sizeof SYS);
  CHECK(open_screen(NULL),"open on the reloaded profile");
  draw_bottom();
  CHECK(drawn("Em")&&!drawn(plain),"the panel shows it");
  CHECK(ss_starter(&SYS,sp,&st)&&!strcmp(st.nickname,"Em"),"and a new run would start with it");
  memcpy(&SYS,&keep,sizeof SYS);
  CHECK(open_screen(NULL),"open again");

  /* an empty text clears it, as upstream's submit does: the species name is back */
  rename_with("");
  CHECK(!*gc_system_starter_nickname(&SYS,sp)&&SYS.n_starter_nicknames==0,"an empty text clears it");
  draw_bottom();
  CHECK(drawn(plain)&&!drawn("Em"),"the panel shows the species name again");
  CHECK(ss_starter(&SYS,sp,&st)&&!st.nickname[0],"the starter carries none");

  /* a change that cannot be written is undone: at the write... */
  rename_with("Keep");
  saves=save_calls;
  fail_save_call=save_calls+2;
  rename_with("Lost");
  fail_save_call=0;
  CHECK(save_calls==saves+2,"two writes were tried");
  CHECK(!strcmp(gc_system_starter_nickname(&SYS,sp),"Keep"),"the write failed: the old nickname is back (%s)",gc_system_starter_nickname(&SYS,sp));
  tick(4000);draw_bottom();
  CHECK(drawn("The profile could not be saved. Nothing was changed."),"and the box says so");
  press(MB_ACTION);
  draw_bottom();
  CHECK(drawn("Keep")&&!drawn("Lost"),"the panel shows the old one");
  /* ... of a new nickname (it goes back to none) ... */
  rename_with("");
  fail_save_call=save_calls+2;
  rename_with("Lost");
  fail_save_call=0;
  CHECK(!*gc_system_starter_nickname(&SYS,sp)&&SYS.n_starter_nicknames==0,"the write of a new nickname failed: none again");
  tick(4000);press(MB_ACTION);
  /* ... of a clearing (the nickname comes back) ... */
  rename_with("Keep");
  fail_save_call=save_calls+2;
  rename_with("");
  fail_save_call=0;
  CHECK(!strcmp(gc_system_starter_nickname(&SYS,sp),"Keep")&&SYS.n_starter_nicknames==1,"the write of a clearing failed: it is back");
  tick(4000);press(MB_ACTION);
  /* ... and at the settling of the pending transaction before it */
  saves=save_calls;
  fail_save_call=save_calls+1;
  rename_with("Lost");
  fail_save_call=0;
  CHECK(save_calls==saves+1&&!strcmp(gc_system_starter_nickname(&SYS,sp),"Keep"),"nothing was changed when the first write failed");
  tick(4000);draw_bottom();
  CHECK(drawn("The profile could not be saved. Nothing was changed."),"and the box says so");
  press(MB_ACTION);

  /* text the profile refuses (the keys cannot make it): the error sound, nothing changes */
  reset_logs();
  saves=save_calls;
  rename_with("123456789012345678901");
  CHECK(count_in(g_sfx,"ui/error")==1&&!strcmp(gc_system_starter_nickname(&SYS,sp),"Keep")&&save_calls==saves+1,"a text of 21 characters is refused with the error sound");
  rename_with("a\x01" "b");
  CHECK(count_in(g_sfx,"ui/error")==2&&!strcmp(gc_system_starter_nickname(&SYS,sp),"Keep"),"so is a control character");

  /* a species that is not caught (not in the grid) cannot be renamed through the data layer either */
  uint16_t other=0;
  for(int i=0;i<gc_starter_cost_count;i++)if(!SYS.dex[gc_starter_costs[i].id].caught_attr){other=gc_starter_costs[i].id;break;}
  CHECK(other!=0&&ss_set_nickname(&SYS,other,"Ghost")==GC_STARTER_NICK_NOT_A_STARTER&&!*gc_system_starter_nickname(&SYS,other),"an uncaught species takes no nickname");
  CHECK(ss_set_nickname(&SYS,2,"Ivy")==GC_STARTER_NICK_NOT_A_STARTER&&ss_set_nickname(&SYS,0,"Zero")==GC_STARTER_NICK_NOT_A_STARTER,"nor does a species that is not a starter");

  /* the table is full: a new nickname is refused with a message, one that is there can still be changed or cleared */
  gc_system_init_defaults(&SYS);
  int given=0;
  for(int i=0;i<gc_starter_cost_count&&given<GC_STARTER_NICKNAMES;i++) {
    const uint16_t id=gc_starter_costs[i].id;
    if(id==sp)continue;
    CHECK(gc_system_set_starter_nickname(&SYS,id,"Full")==GC_STARTER_NICK_OK,"fill the table with %u",id);
    given++;
  }
  CHECK(open_screen(NULL),"open with a full table");
  reset_logs();
  saves=save_calls;
  rename_with("Late");
  CHECK(!*gc_system_starter_nickname(&SYS,sp)&&SYS.n_starter_nicknames==GC_STARTER_NICKNAMES,"a 129th nickname is refused");
  CHECK(count_in(g_sfx,"ui/error")==1,"with the error sound");
  tick(4000);draw_bottom();
  CHECK(drawn("Only 128 starters can have a nickname at once. Clear one first."),"and a message that says why");
  press(MB_ACTION);
  CHECK(save_calls==saves+1,"the change was never written");
  CHECK(gc_system_set_starter_nickname(&SYS,gc_starter_costs[0].id==sp?gc_starter_costs[1].id:gc_starter_costs[0].id,"Full2")==GC_STARTER_NICK_OK,"(an existing one can be replaced)");

  /* long names: the bottom panel cuts at 15 UTF-16 units to 12 and "..." (truncateString(name, 15)), the top screen shows it whole */
  gc_system_init_defaults(&SYS);
  CHECK(open_screen(NULL),"open for long names");
  static const struct {const char* nick;const char* panel;} longs[]={
    {"ABCDEFGHIJKLMNO","ABCDEFGHIJKLMNO"},                                   /* 15: whole */
    {"ABCDEFGHIJKLMNOP","ABCDEFGHIJKL..."},                                  /* 16: cut */
    {"ABCDEFGHIJKLMNOPQRST","ABCDEFGHIJKL..."},                              /* 20 */
    {KANA KANA KANA KANA KANA KANA,KANA KANA KANA KANA KANA KANA},           /* 6 kana, 18 bytes: not more than 15 units, whole */
    {"A" KANA KANA KANA KANA KANA KANA KANA KANA KANA KANA KANA KANA KANA KANA KANA KANA KANA KANA KANA,
     "A" KANA KANA KANA KANA KANA KANA KANA KANA KANA KANA KANA "..."},     /* 20 units: 12 and "...", a character is never cut */
    {FIRE FIRE FIRE FIRE FIRE FIRE FIRE,FIRE FIRE FIRE FIRE FIRE FIRE FIRE}, /* 7 emoji = 14 units: whole */
    {FIRE FIRE FIRE FIRE FIRE FIRE FIRE FIRE FIRE FIRE,FIRE FIRE FIRE FIRE FIRE FIRE "..."}, /* 10 emoji = 20 units: 6 of them (12 units) */
  };
  for(size_t k=0;k<sizeof longs/sizeof longs[0];k++) {
    CHECK(gc_nickname_valid(longs[k].nick),"case %zu is a valid nickname",k);
    CHECK(ss_set_nickname(&SYS,sp,longs[k].nick)==GC_STARTER_NICK_OK,"set case %zu",k);
    starter_refresh();
    draw_bottom();
    CHECK(has_line(g_drawn,longs[k].panel),"case %zu: the bottom panel shows %s",k,longs[k].panel);
    draw_top();
    CHECK(has_line(g_drawn,longs[k].nick),"case %zu: the top screen shows the whole %s",k,longs[k].nick);
  }
}

/* the row is there only when the caller can rename: a screen opened without that event has no Rename */
static void stub_describe(void* ctx,uint16_t species,starter_info* out) {(void)ctx;ss_describe(&SYS,species,out);}
static bool stub_start(void* ctx,const uint16_t* species,int n) {(void)ctx,(void)species,(void)n;return true;}
static void stub_exit(void* ctx) {(void)ctx;}
static int stub_rnd(void* ctx,int n) {(void)ctx,(void)n;return 0;}
static int g_stub_renames;
static uint16_t g_stub_species;
static void stub_rename(void* ctx,uint16_t species) {(void)ctx;g_stub_renames++;g_stub_species=species;}
static void test_rename_row_needs_the_event(void) {
  static sm_entry list[SS_MAX_ENTRIES];
  gc_system_init_defaults(&SYS);
  const int n=ss_list(&SYS,list,SS_MAX_ENTRIES,NULL);
  const starter_args args={list,n,10,NULL,0};
  for(int with=0;with<2;with++) {
    starter_events ev={stub_describe,stub_start,stub_exit,stub_rnd};
    if(with)ev.rename=stub_rename;
    g_stub_renames=0;g_stub_species=0;
    reset_logs();
    starter_open(&args,&ev);
    CHECK(starter_input(MB_ACTION),"the options menu opens");
    g_drawn[0]=0;starter_draw();
    CHECK(drawn("menu:rename")==(with!=0),"Rename is a row only when the caller can rename (with=%d)",with);
    CHECK(drawn("starterSelectUiHandler:addToParty")&&drawn("menu:cancel"),"Add to Party and Cancel stay");
    if(with) {
      starter_input(MB_DOWN);starter_input(MB_ACTION); /* Add to Party, then the row under it (no Customize here) */
      CHECK(g_stub_renames==1&&g_stub_species==list[0].species,"choosing it asks the caller to rename the species under the cursor (%u)",g_stub_species);
      g_drawn[0]=0;starter_draw();
      CHECK(!drawn("menu:cancel"),"and the menu is closed");
    } else {
      starter_input(MB_DOWN);starter_input(MB_ACTION); /* Cancel */
      CHECK(g_stub_renames==0,"the last row is Cancel and renames nothing");
    }
    starter_close();
  }
  g_screen=NULL;
}

static void test_filter_menu(void) {
  gc_system_init_defaults(&SYS);
  CHECK(open_screen(NULL),"open the filter test");
  const int all=starter_model()->n;
  CHECK(all>=3,"a new save lists its starters (%d)",all);
  draw();
  CHECK(drawn("Filter"),"the Filter button is drawn");
  CHECK(!g_option_cb,"no menu yet");
  press(MB_STATS);
  CHECK(g_option_cb!=NULL,"SELECT opens the filter menu");
  choose_option("Type");
  CHECK(g_option_cb!=NULL&&g_option_cursor==0,"the type list, the cursor on its first row");
  for(int t=0;t<18;t++)if(t!=POKEMON_TYPE_FIRE) {
    char name[24];snprintf(name,sizeof name,"] Type%d",t);
    choose_option(name);
    CHECK(g_option_cursor==t,"the list is shown again with the cursor on the toggled type: %d for %d",g_option_cursor,t);
  }
  choose_option("Back");
  CHECK(g_option_cursor==1,"back at the Type row of the top list: %d",g_option_cursor);
  CHECK(starter_model()->n>0&&starter_model()->n<all,"fire only: %d of %d",starter_model()->n,all);
  for(int i=0;i<starter_model()->n;i++){
    const pr_form* f=&pr_forms[menu_species(starter_model()->entries[i].species)->form0];
    CHECK(f->type1==POKEMON_TYPE_FIRE||f->type2==POKEMON_TYPE_FIRE,"%d is fire",starter_model()->entries[i].species);
  }
  draw();
  CHECK(drawn("Filter (1)"),"the button counts the active column");
  press(MB_CANCEL);
  CHECK(g_option_cb==NULL,"B closes the menu");
  /* a team member the filter hides keeps its cost */
  press(MB_STATS);choose_option("Reset");press(MB_CANCEL);
  CHECK(starter_model()->n==all,"reset lists everything again");
  press(MB_ACTION);press(MB_ACTION); /* the options menu, then Add to Party */
  const double cost=sm_value(starter_model());
  CHECK(cost>0&&starter_model()->n_party==1,"one on the team");
  const uint16_t member=starter_model()->party[0];
  press(MB_STATS);choose_option("Type");
  {const pr_form* mf=&pr_forms[menu_species(member)->form0];
   CHECK(mf->type1!=POKEMON_TYPE_FIRE&&mf->type2!=POKEMON_TYPE_FIRE,"the first starter is not fire");}
  for(int t=0;t<18;t++)if(t!=POKEMON_TYPE_FIRE){char name[24];snprintf(name,sizeof name,"] Type%d",t);choose_option(name);}
  choose_option("Back");
  bool listed=false;
  for(int i=0;i<starter_model()->n;i++)if(starter_model()->entries[i].species==member)listed=true;
  CHECK(!listed,"the filter hides the team member from the list");
  CHECK(starter_model()->n_party==1&&sm_value(starter_model())==cost&&sm_find(starter_model(),member),"but the team and its cost stay");
  press(MB_STATS);choose_option("Sort by");
  CHECK(strstr(g_option_labels[g_option_cursor],"Sort by")!=NULL,"the cursor stays on Sort by: %d",g_option_cursor);
  choose_option("Sort by");
  CHECK(starter_model()->n_party==1,"a sort keeps the team");
  choose_option("Done");
  CHECK(g_option_cb==NULL,"Done closes the menu");
  /* a filter that would show nothing cannot be set: the last option of a column stays on */
  press(MB_STATS);choose_option("Generation");
  for(int g=1;g<=9;g++){char name[24];snprintf(name,sizeof name,"] Gen %d",g);choose_option(name);}
  CHECK(starter_model()->n>0,"an empty column keeps its last option, the list is not empty");
  choose_option("Back");choose_option("Done");
}

/* a move name wider than its column scrolls inside it, and so does a very wide nickname before the profile panel (the screens audit's two width
 * findings) */
static void room_reset(void) { g_room[0].n = g_room[1].n = 0, g_room[0].text[0] = g_room[1].text[0] = 0; }
static void test_long_names(void) {
  gc_system_init_defaults(&SYS);
  SYS.starters[4].egg_moves = 15; /* Charmander's egg moves unlocked */
  CHECK(open_screen(NULL), "open for the long names");
  press(MB_RIGHT); /* Charmander: its fourth move is then Dragon Dance, 12 characters, 72 px here against the column's 69 */
  CHECK(sm_species(starter_model()) == 4, "(Charmander is beside Bulbasaur: %u)", sm_species(starter_model()));
  room_reset();
  draw();
  CHECK(g_room[0].n >= 1 && !strcmp(g_room[0].text, "Dragon Dance"), "the long move is clipped to its column: %d '%s'", g_room[0].n, g_room[0].text);
  CHECK(g_room[0].text_x == g_room[0].left && !g_clip.on, "it starts at the column's left and the clip is closed again");
  tick(8000);
  room_reset();
  draw();
  CHECK(g_room[0].text_x == g_room[0].left - 3, "after the wait it has scrolled by what did not fit: %.2f", g_room[0].left - g_room[0].text_x);
  press(MB_LEFT); /* Bulbasaur's four all fit */
  room_reset();
  draw();
  CHECK(g_room[0].n == 0, "moves that fit are not clipped: %s", g_room[0].text);
  CHECK(g_room[1].n == 0, "nor a species name that fits");
  rename_with("Sir Fluffington III!"); /* 20 characters, 120 px here */
  room_reset();
  draw();
  CHECK(g_room[1].n >= 1 && !strcmp(g_room[1].text, "Sir Fluffington III!") && g_room[1].left == 6, "a wide nickname stays whole inside its room: '%s'", g_room[1].text);
}

/* ------------------------------------------------------------------ Starter Lottery */

static uint16_t g_kept[SH_LOTTERY_PICKS];
static bool open_lottery(void) {
  memset(&R, 0, sizeof R);
  g_screen = NULL;g_option_cb=NULL;
  reset_logs();
  sh_events ev = {on_start, on_exit_cb, NULL};
  ev.mode = GAME_MODES_CLASSIC;
  ev.lottery = g_kept;
  return sh_open(&SYS, NULL, &ev);
}
/* lets the wheel turn to its end; how long it took, ms */
static float spin_out(void) {
  float ms = 0;
  while (starter_spinning() && ms < 30000) {
    tick(16.7f);
    ms += 16.7f;
  }
  return ms;
}

static void test_lottery(void) {
  /* a box much bigger than the screen */
  random_system(300);
  memset(g_kept, 0, sizeof g_kept);
  CHECK(open_lottery(), "open");
  draw();
  CHECK(drawn("Spin 1/3") && drawn("0/10") && !drawn("starterSelectUiHandler:randomize") && !drawn("Filter"), "the lottery's button and no filter");
  press(MB_STATS);
  CHECK(!g_option_cb, "SELECT opens no filter");

  for (int k = 0; k < 3; k++) {
    reset_logs();
    press(MB_ACTION);
    CHECK(starter_spinning(), "draw %d: A spins", k);
    draw();
    CHECK(drawn("????") && drawn("???") && !drawn("Ability:") && !drawn("starterSelectUiHandler:ability"), "the panel says nothing while it turns");
    /* no button or tap stops or changes anything */
    press(MB_ACTION);
    press(MB_CANCEL);
    press(MB_MENU);
    press(MB_DOWN);
    const int was_cursor = starter_model()->cursor, was_scroll = starter_model()->scroll;
    const sm_focus was_focus = starter_model()->focus;
    tap(was_cursor == 0 ? 128 + SM_CELL_W : 128, 30); /* another cell of the first row on screen */
    tap(300, 165);                                     /* Start */
    CHECK(starter_model()->cursor == was_cursor && starter_model()->scroll == was_scroll && starter_model()->focus == was_focus, "a tap moves nothing");
    CHECK(starter_spinning() && starter_model()->n_party == k && !g_option_cb, "nothing answers");
    const float ms = spin_out();
    CHECK(!starter_spinning() && ms > 2000 && ms < 12000, "the wheel stops after %g ms", ms);
    CHECK(count_in(g_sfx, "cry/") == 1 && count_in(g_sfx, "ui/select") >= 34, "a tick a cell and the cry");
    CHECK(starter_model()->n_party == k + 1 && g_kept[k] == starter_model()->party[k], "it joins and is kept");
    CHECK(sm_species(starter_model()) == starter_model()->party[k], "the cursor is on it");
    draw();
    CHECK(drawn("Customize") && drawn("menu:rename") && drawn("Continue") && !drawn("removeFromParty") && !drawn("menu:cancel"), "its menu");
    press(MB_CANCEL); /* Continue */
    draw();
    CHECK(!drawn("Continue"), "closed");
    if (k < 2) {
      char want[16];
      snprintf(want, sizeof want, "Spin %d/3", k + 2);
      CHECK(drawn(want), "%s", want);
      press(MB_MENU);
      tick(2500);
      draw();
      CHECK(!drawn("confirm box"), "Start waits for the third draw");
    }
  }
  draw();
  CHECK(drawn("Done") && !drawn("Spin "), "all drawn");
  const sm_model* m = starter_model();
  CHECK(m->party[0] != m->party[1] && m->party[0] != m->party[2] && m->party[1] != m->party[2] && sm_value(m) <= 10, "three species, 10 points at most");
  uint16_t drawn_team[3];
  memcpy(drawn_team, m->party, sizeof drawn_team);

  /* leaving and opening again: the same team, and no draw */
  press(MB_CANCEL);
  tick(2500);
  press(MB_ACTION);
  CHECK(R.exited == 1, "B asks to leave");
  CHECK(open_lottery(), "again");
  CHECK(starter_model()->n_party == 3 && !memcmp(starter_model()->party, drawn_team, sizeof drawn_team) && !memcmp(g_kept, drawn_team, sizeof drawn_team),
        "the draw stays");
  press(MB_ACTION);
  CHECK(!starter_spinning(), "no fourth draw");
  if (g_option_cb) option_answer(-2);
  if (starter_model()->n_party) press(MB_CANCEL);
  tick(2500);
  press(MB_CANCEL); /* No */

  /* a drawn species' menu reaches Customize, and Start takes the three */
  CHECK(open_lottery(), "and again");
  press(MB_MENU);
  tick(2500);
  press(MB_ACTION);
  CHECK(R.started == 1 && R.n_team == 3, "the team of %d", R.n_team);
  const char* why = NULL;
  CHECK(core_takes(R.team, R.n_team, &why), "game-core takes it: %s", why ? why : "");

  /* one draw made before leaving: two to go, from the second */
  random_system(40);
  memset(g_kept, 0, sizeof g_kept);
  CHECK(open_lottery(), "open");
  press(MB_ACTION);
  spin_out();
  press(MB_CANCEL); /* Continue */
  const uint16_t one_drawn = g_kept[0];
  CHECK(open_lottery(), "reopened");
  draw();
  CHECK(drawn("Spin 2/3") && starter_model()->n_party == 1 && starter_model()->party[0] == one_drawn, "from the second");

  /* a kept species that is no longer in the box does not stay */
  memset(g_kept, 0, sizeof g_kept);
  g_kept[0] = 9999;
  CHECK(open_lottery(), "open");
  CHECK(starter_model()->n_party == 0 && !g_kept[0], "dropped");

  /* many draws on random boxes: always three, always within the budget, always a team the run takes */
  for (int i = 0; i < 60; i++) {
    random_system((int)rnd(400));
    memset(g_kept, 0, sizeof g_kept);
    CHECK(open_lottery(), "open %d", i);
    for (int k = 0; k < 3; k++) {
      /* from anywhere on the grid */
      for (int s = (int)rnd(12); s > 0; s--) press(rnd(2) ? MB_DOWN : MB_UP);
      if (starter_model()->focus != SM_GRID) tap(128, 30);
      if (g_option_cb) option_answer(-2);
      press(MB_ACTION);
      spin_out();
      if (starter_model()->n_party == k + 1) press(MB_CANCEL);
    }
    CHECK(starter_model()->n_party == 3 && sm_value(starter_model()) <= 10, "box %d: %d drawn", i, starter_model()->n_party);
    press(MB_MENU);
    tick(2500);
    press(MB_ACTION);
    CHECK(R.started == 1 && core_takes(R.team, R.n_team, &why), "box %d: %s", i, why ? why : "");
  }
}

int main(int argc, char** argv) {
  const int sessions = argc > 1 ? atoi(argv[1]) : 200;
  test_candy_cost_reductions();
  test_filter_menu();
  test_rename();
  test_long_names();
  test_rename_row_needs_the_event();
  test_customization();
  test_cycle_buttons();
  test_no_hidden_ability_purchase();
  test_lottery();
  test_happy_path();
  test_touch();
  test_sprite_retry();
  test_exit();
  test_remove();
  test_refused();
  test_notice();
  test_long_notice();
  test_budget();
  test_budget_endless();
  test_fresh_start_screen();
  test_reopen_over_itself();
  test_fuzz(sessions);
  printf("%d checks, %d failed\n", checks, failed);
  printf(failed ? "FAILED\n" : "OK\n");
  return failed ? 1 : 0;
}

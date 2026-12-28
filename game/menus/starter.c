/* The starter select screen (see starter.h). Positions are upstream's, on its 320 x 180 canvas:
 *   starter-select-ui-handler.ts setup / setupPartyColumn / updateScroll, starter-summary.ts, scroll-bar.ts,
 *   base-option-select-ui-handler.ts (the options menu) and confirm-ui-handler.ts (the Yes / No box). */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "challenge_select.h" /* chm_desc_scroll */
#include "menus.h"
#include "luck_meter.h"
#include "pr_data.h"

extern const char* const menu_type_frames[];
extern const char* const menu_nature_keys[];
const pr_species* menu_species(uint16_t id);

/* the grid is a container at (speciesContainerX + 6, 9); cell i sits 18 px apart in x, 17 in y, from y 13 */
#define BOX_X 115
#define BOX_Y 9
#define TEAM_X 285 /* teamWindowX */
#define INFO_RIGHT 104 /* the last white column of the panel's ability / passive / nature box */
#define SPRITE_DELAY_MS 120.0f

enum { ASK_NONE, ASK_START, ASK_EXIT };

static struct {
  bool active;
  starter_args a;
  starter_events ev;
  sm_model m;

  starter_info info;      /* the panel: valid while info_species != 0 */
  uint16_t info_species;
  menu_sprite sprite;
  bool sprite_tried;
  int sprite_tries;       /* loads of this species' picture that failed (lack of texture memory, most likely); 0 once it is there */
  float sprite_retry;     /* ms until the next try */
  float sprite_wait;      /* ms until the sprite is loaded: the cursor has to rest first (the SD card is slow) */
  float now;              /* ms since open */
  float sprite_t0;
  float real_t0;          /* mui_real_now() when the picture came: its frames run on real time (mui_real_now) */

  mui_msg msg;
  bool msg_on;
  mui_confirm conf;
  int ask;                /* ASK_* : the question in the box is waiting for the Yes / No box */

  struct {
    bool open;
    int cursor, n;
    int act[4];           /* 0 add, 1 remove, 2 customize, 3 rename; last row is Cancel */
    uint16_t species;
    bool landed;          /* the menu a draw opens: its last row reads "Continue" */
  } menu;
  struct {                /* Starter Lottery's wheel */
    bool on;
    int path[SM_WHEEL_MAX], n, at;
    float ms;             /* since the last step */
  } wheel;
  bool done;              /* the team was confirmed: the screen takes no more buttons until the caller replaces it */
} S;

static menu_mon g_icon_mon; /* scratch for the grid icons */

/* ------------------------------------------------------------ helpers */

/* mui_t answers the key itself when a string is missing, so the key must outlive the call: a static buffer (each result is drawn
 * before the next lookup) */
static const char* ability_name(uint16_t id) {
  static char key[96];
  if (id >= PR_ABILITY_COUNT) return "";
  snprintf(key, sizeof key, "ability:%s.name", pr_abilities[id].key);
  return mui_t(key);
}

static const char* nature_name(int nature) {
  static char key[48];
  snprintf(key, sizeof key, "nature:%s", nature >= 0 && nature < PR_NATURE_COUNT ? menu_nature_keys[nature] : "hardy");
  return mui_t(key);
}

static const char* type_frame(int t) { return t >= 0 && t < PR_TYPE_COUNT + 1 ? menu_type_frames[t] : NULL; }

static rr_color with_alpha(rr_color c, int a) { return (c & ~0xFFu) | (uint32_t)a; }

static void entry_mon(const sm_entry* e, menu_mon* m) {
  m->species = e->species;
  m->form = e->form;
  m->gender = e->female ? MG_FEMALE : MG_MALE;
  m->shiny = e->shiny;
  m->variant = e->variant;
}

static void hide_message(void) {
  S.msg_on = false;
  S.msg.text[0] = 0;
  S.msg.shown = 0;
}

static void drop_sprite(void) {
  menu_sprite_free(&S.sprite);
  S.sprite_tried = false;
  S.sprite_tries = 0;
  S.sprite_wait = SPRITE_DELAY_MS;
}

/* the panel follows the cursor (setStarter / setPartyStarter / setNoStarter) */
static void follow_cursor(void) {
  const uint16_t sp = sm_species(&S.m);
  if (sp == S.info_species) return;
  S.info_species = sp;
  drop_sprite();
  memset(&S.info, 0, sizeof S.info);
  if (sp && S.ev.describe) S.ev.describe(S.ev.ctx, sp, &S.info);
  if (!S.info.mon.species) S.info.mon.species = sp;
}

/* ------------------------------------------------------------ lifecycle */

static int default_rnd(void* ctx, int n) {
  (void)ctx;
  static uint32_t x = 0x2545F491u;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  return n > 0 ? (int)(x % (uint32_t)n) : 0;
}

void starter_open(const starter_args* args, const starter_events* ev) {
  menu_sprite_free(&S.sprite);
  memset(&S, 0, sizeof S);
  S.a = *args;
  S.ev = *ev;
  S.active = true;
  sm_init(&S.m, args->entries, args->n, args->budget, ev->rnd ? ev->rnd : default_rnd, ev->ctx);
  if (args->pool) sm_set_pool(&S.m, args->pool, args->n_pool);
  sm_set_challenge(&S.m, ev->pick_ok, ev->party_ok);
  if (args->lottery) {
    sm_set_lottery(&S.m);
    for (int i = 0; args->drawn && i < args->n_drawn; i++) sm_lottery_land(&S.m, args->drawn[i]);
  }
  S.sprite_wait = SPRITE_DELAY_MS;
  follow_cursor();
}

void starter_close(void) {
  if (!S.active) return;
  menu_sprite_free(&S.sprite);
  S.active = false;
}

bool starter_active(void) { return S.active; }

/* ------------------------------------------------------------ input */

static void play(sm_result r) {
  if (r == SM_OK) mui_sfx("ui/select");
  else if (r == SM_ERROR) mui_sfx("ui/error");
}

static void answer_start(void* ctx) {
  (void)ctx;
  S.ask = ASK_NONE;
  hide_message();
  uint16_t team[SM_TEAM_MAX];
  memcpy(team, S.m.party, sizeof team);
  /* startRun: the caller takes the team (and may refuse it, with a message the box shows) */
  S.done = !S.ev.on_start || S.ev.on_start(S.ev.ctx, team, S.m.n_party);
}

static void answer_exit(void* ctx) {
  (void)ctx;
  S.ask = ASK_NONE;
  hide_message();
  if (S.ev.on_exit) S.ev.on_exit(S.ev.ctx);
}

static void answer_no(void* ctx) {
  (void)ctx;
  S.ask = ASK_NONE;
  hide_message(); /* cancelStartRun / cancelExit: clearText */
}

/* ui.showText(question, null, () => ui.setModeWithoutClear(CONFIRM)) */
static void question_typed(void* ctx) {
  (void)ctx;
  mui_confirm_show(&S.conf, S.ask == ASK_START ? answer_start : answer_exit, answer_no, NULL);
  S.conf.y = MUI_H - 29; /* ConfirmModeConfig yOffset 29 */
}

static void ask(int what, const char* key) {
  S.ask = what;
  S.msg_on = true;
  mui_msg_show(&S.msg, mui_t(key), 20, question_typed, NULL, false);
}

/* The caller's text, wrapped to the box (the message box does not wrap by itself) */
void starter_message(const char* text) {
  char wrapped[sizeof S.msg.text];
  mui_wrap(TS_WINDOW, text, MUI_W - 2 - 2 * 8, wrapped, sizeof wrapped);
  S.msg_on = true;
  mui_msg_show(&S.msg, wrapped, 20, NULL, NULL, true);
}

/* upstream's truncateString(name, 15): a name of more than 15 UTF-16 units is cut to its first 12 and "...". A unit is not a byte: a nickname of kana
 * takes 3 bytes a character and an emoji 2 units, and the cut never splits a character. `name` is a MENU_NAME_BYTES buffer. */
static void truncate_name(char* name) {
  int units = 0;
  size_t cut = 0;
  for (const unsigned char* p = (const unsigned char*)name; *p;) {
    const int bytes = *p < 0x80 ? 1 : (*p & 0xE0) == 0xC0 ? 2 : (*p & 0xF0) == 0xE0 ? 3 : (*p & 0xF8) == 0xF0 ? 4 : 1;
    size_t have = 0;
    while (have < (size_t)bytes && p[have]) have++;
    if (have < (size_t)bytes) break; /* not a whole character: not text this counts (the name is valid UTF-8 or ASCII) */
    p += bytes;
    units += bytes == 4 ? 2 : 1;
    if (units <= 12) cut = (size_t)(p - (const unsigned char*)name);
  }
  if (units > 15) strcpy(name + cut, "...");
}

static void open_menu(uint16_t species) {
  S.menu.open = true;
  S.menu.landed = false;
  S.menu.cursor = 0;
  S.menu.species = species;
  S.menu.n = 0;
  if (sm_can_add(&S.m, species))
    S.menu.act[S.menu.n++] = 0;
  else if (!S.m.lottery && sm_in_party(&S.m, species, NULL)) /* a drawn team stays */
    S.menu.act[S.menu.n++] = 1;
  if (S.ev.configure) S.menu.act[S.menu.n++] = 2;
  if (S.ev.rename) S.menu.act[S.menu.n++] = 3;
  S.menu.act[S.menu.n++] = -1; /* Cancel */
}

static const char* menu_label(int row) {
  switch (S.menu.act[row]) {
    case 0: return mui_t("starterSelectUiHandler:addToParty");
    case 1: return mui_t("starterSelectUiHandler:removeFromParty");
    case 2: return "Customize";
    case 3: return mui_t("menu:rename");
    default: return S.menu.landed ? "Continue" : mui_t("menu:cancel");
  }
}

static void menu_choose(int row) {
  const uint16_t sp = S.menu.species;
  S.menu.open = false;
  if (S.menu.act[row] == 0) {
    if (sm_add(&S.m, sp)) {
      char cry[48];
      menu_cry_key(&S.info.mon, cry, sizeof cry);
      mui_sfx(cry); /* addToParty: the cry */
      mui_sfx("ui/select");
    } else {
      mui_sfx("ui/error");
    }
  } else if (S.menu.act[row] == 1) {
    int idx;
    if (sm_in_party(&S.m, sp, &idx)) {
      sm_remove(&S.m, idx);
      mui_sfx("ui/select");
    }
  }
  follow_cursor();
  if (S.menu.act[row] == 2 && S.ev.configure) S.ev.configure(S.ev.ctx,sp);
  if (S.menu.act[row] == 3 && S.ev.rename) S.ev.rename(S.ev.ctx, sp);
}

void starter_set_entries(const sm_entry* entries, int n) {
  if (!S.active) return;
  S.a.entries = entries;
  S.a.n = n;
  sm_set_entries(&S.m, entries, n);
  S.info_species = 0;
  follow_cursor();
}

const sm_model* starter_model(void) { return &S.m; }

void starter_refresh(void) {
  S.info_species=0;
  follow_cursor();
}

static bool menu_input(mui_button b) {
  switch (b) {
    case MB_UP:
    case MB_DOWN:
      S.menu.cursor = (S.menu.cursor + (b == MB_DOWN ? 1 : S.menu.n - 1)) % S.menu.n;
      mui_sfx("ui/select");
      return true;
    case MB_ACTION:
      menu_choose(S.menu.cursor);
      return true;
    case MB_CANCEL: /* "cancelling moves the cursor to the last option, as if it was selected" */
      menu_choose(S.menu.n - 1);
      return true;
    default:
      return true;
  }
}

/* ------------------------------------------------------------ Starter Lottery's wheel */

#define WHEEL_FLASH_MS 140.0f
#define WHEEL_FLASHES 6

/* the time the wheel stays on a cell: fast at first, then slowing like a spinning wheel */
static float wheel_ms(int at, int n) {
  const float f = (float)at / (float)n;
  return 40.0f + 420.0f * f * f * f * f;
}

bool starter_spinning(void) { return S.active && S.wheel.on; }
/* still moving: once it has stopped (and flashes) the panel shows where */
static bool wheel_turning(void) { return S.wheel.on && S.wheel.at < S.wheel.n - 1; }

static void spin(void) {
  S.wheel.n = sm_lottery_path(&S.m, S.wheel.path);
  if (!S.wheel.n) return;
  S.wheel.on = true;
  S.wheel.at = 0;
  S.wheel.ms = 0;
  sm_show(&S.m, S.wheel.path[0]);
  /* the panel says nothing while the wheel turns, and loads no picture */
  S.info_species = 0;
  drop_sprite();
  memset(&S.info, 0, sizeof S.info);
  mui_sfx("ui/select");
}

static void land(void) {
  const uint16_t sp = sm_species(&S.m);
  S.wheel.on = false;
  if (sm_lottery_land(&S.m, sp) && S.ev.landed) S.ev.landed(S.ev.ctx, sp);
  follow_cursor();
  char cry[48];
  menu_cry_key(&S.info.mon, cry, sizeof cry);
  mui_sfx(cry);
  open_menu(sp);
  S.menu.landed = true;
}

/* one step a frame at most: a slow frame (an icon sheet coming off the SD card) holds the wheel rather than skip cells */
static void wheel_update(float dt) {
  S.wheel.ms += dt;
  if (S.wheel.at < S.wheel.n - 1) {
    if (S.wheel.ms < wheel_ms(S.wheel.at + 1, S.wheel.n)) return;
    S.wheel.ms = 0;
    sm_show(&S.m, S.wheel.path[++S.wheel.at]);
    mui_sfx("ui/select");
    if (!wheel_turning()) follow_cursor();
  } else if (S.wheel.ms >= WHEEL_FLASH_MS * (WHEEL_FLASHES + 1)) {
    land();
  }
}

/* the cursor blinks on the cell the wheel stopped at */
static bool wheel_cursor_hidden(void) {
  return S.wheel.on && S.wheel.at == S.wheel.n - 1 && ((int)(S.wheel.ms / WHEEL_FLASH_MS)) % 2 == 1;
}

bool starter_input(mui_button b) {
  if (!S.active || S.done) return S.active;
  if (S.wheel.on) return true; /* nothing stops the wheel */
  if (S.conf.active) return mui_confirm_input(&S.conf, b);
  if (S.msg_on) {
    if (S.ask) return true; /* the question is still being typed */
    if (mui_msg_input(&S.msg, b)) {
      /* A or B closed the message that was waiting for it */
      if (!mui_msg_busy(&S.msg)) hide_message();
    }
    return true;
  }
  if (S.menu.open) return menu_input(b);

  /* processInput: a cycle button acts on the species under the grid cursor (not on the team, Start or Randomize) */
  if (b == MB_CYCLE_FORM || b == MB_CYCLE_GENDER) {
    const uint16_t sp = S.m.focus == SM_GRID ? sm_species(&S.m) : 0;
    if (!sp || !S.ev.cycle || !S.ev.cycle(S.ev.ctx, sp, b)) return false;
    mui_sfx("ui/select");
    starter_refresh(); /* the panel, its sprite and the icon show the new form */
    return true;
  }

  const sm_result r = sm_input(&S.m, b);
  switch (r) {
    case SM_SPIN:
      spin();
      return true;
    case SM_MENU:
      mui_sfx("ui/select");
      open_menu(sm_species(&S.m));
      break;
    case SM_ASK_START:
      mui_sfx("ui/select");
      ask(ASK_START, "starterSelectUiHandler:confirmStartTeam");
      break;
    case SM_ASK_EXIT:
      mui_sfx("ui/select");
      ask(ASK_EXIT, "starterSelectUiHandler:confirmExit");
      break;
    case SM_FILTER:
      if (S.ev.filter) {
        mui_sfx("ui/select");
        S.ev.filter(S.ev.ctx);
      }
      break;
    case SM_OK:
      if (b == MB_ACTION && S.m.focus == SM_RANDOM) {
        char cry[48];
        follow_cursor();
        menu_cry_key(&S.info.mon, cry, sizeof cry);
        mui_sfx(cry);
      }
      play(r);
      break;
    default:
      play(r);
      break;
  }
  follow_cursor();
  return r != SM_IGNORED;
}

#define SPRITE_MAX_TRIES 6
static void sprite_failed(void) {
  S.sprite_tries++;
  S.sprite_retry = 400.0f * (float)(1 << (S.sprite_tries < 4 ? S.sprite_tries - 1 : 3));
}

void starter_update(float dt) {
  if (!S.active) return;
  S.now += dt;
  mui_msg_update(&S.msg, dt);
  if (S.wheel.on) wheel_update(dt);
  if (S.info_species && !S.sprite.atlas && !S.sprite_tried) {
    S.sprite_wait -= dt;
    if (S.sprite_wait <= 0) {
      S.sprite_tried = true;
      if (!menu_sprite_load(&S.sprite, &S.info.mon, false)) sprite_failed();
      S.sprite_t0 = S.now;
      S.real_t0 = (float)mui_real_now();
    }
  } else if (S.info_species && !S.sprite.atlas && S.sprite_tries > 0 && S.sprite_tries < SPRITE_MAX_TRIES) {
    /* The picture did not load: the texture memory may have been full (the last run's battle graphics, a sheet of icons). Give back the
     * icon sheets nobody is drawing and try again, a little later each time; a species with no picture at all gives up after a few tries. */
    S.sprite_retry -= dt;
    if (S.sprite_retry <= 0) {
      mui_reclaim_images();
      if (menu_sprite_load(&S.sprite, &S.info.mon, false)) {
        S.sprite_tries = 0;
        S.sprite_t0 = S.now;
        S.real_t0 = (float)mui_real_now();
      } else {
        sprite_failed();
      }
    }
  }
}

/* ------------------------------------------------------------ drawing */

static void draw_nine(const char* key, float x, float y, float w, float h, int border) {
  const rr_frame* f = mui_frame(key, NULL);
  if (f) rr_nineslice(f, floorf(x), floorf(y), floorf(w), floorf(h), border);
}

/* addWindow(x, y, w, h, mergeMaskTop = true): the mask hides the window's top 2 px where it meets the window above */
static void window_merged_top(float x, float y, float w, float h) {
  mui_clip(x, y + 2, w, h - 2);
  mui_window(x, y, w, h);
  mui_clip_off();
}

static void draw_icon(const sm_entry* e, float x, float y, float ox, float scale, rr_color tint) {
  entry_mon(e, &g_icon_mon);
  menu_draw_icon_tinted(&g_icon_mon, x, y, ox, 0, scale, tint);
}

/* the top left corner of grid cell i (calcStarterContainerPosition, with the cells of starter_model.h) */
static float cell_x(int i) { return BOX_X + (i % SM_COLS) * SM_CELL_W; }
static float cell_y(int i) { return BOX_Y + 13 + (i / SM_COLS) * SM_CELL_H; }

/* Upstream's container at twice its size around a full-size icon: the passive background (16 px at 0.75 behind a half-size icon)
 * at 1.5, the hidden ability capsule and the ribbon at 1 instead of 0.5, the cost label in the 8 px pixel font (at 6 px its 3 reads as a B). */
static void draw_cell(int i, const sm_entry* e, bool lit) {
  const float x = cell_x(i), y = cell_y(i);
  if (e->passive) {
    rr_draw_opts o = RR_DEFAULT_OPTS;
    o.scale_x = o.scale_y = 1.5f;
    o.origin_x = o.origin_y = 0.5f;
    mui_image_ex("ui/passive_bg", NULL, x + SM_CELL_W / 2, y + SM_CELL_H / 2 + 1, &o);
  }
  draw_icon(e, x + SM_CELL_W / 2, y, 0.5f, 1.0f, lit ? RR_RGBA(255, 255, 255, 255) : RR_RGBA(255, 255, 255, 96)); /* alpha 1 / 0.375 */
  /* upstream's 18 x 17 frame at (-1, +1) of the container; stretched (nine-slice) over the larger cell like the cursor */
  if(e->pokerus)draw_nine("ui/select_cursor_pokerus",x-1,y+1,SM_CELL_W+1,SM_CELL_H,6);
  char t[16];
  sm_cost_text(t, sizeof t, e->cost);
  static const mui_style styles[3] = {TS_WINDOW, TS_SUMMARY_BLUE, TS_SUMMARY_GOLD};
  const mui_style st = styles[sm_cost_style(e)];
  mui_text_c(TSX_PIXEL_8, x + 1, y, t, mui_style_color(st, false), mui_style_color(st, true));
  if (e->hidden_ability) mui_image("ui/ha_capsule", NULL, x + SM_CELL_W - 8, y + 12, 0, 0);
  if (e->won) mui_image("ui/champion_ribbon", NULL, x + 1, y + SM_CELL_H - 10, 0, 0);
}

static void draw_scroll_bar(void) {
  const int rows = (S.m.n + SM_COLS - 1) / SM_COLS;
  if (rows <= SM_ROWS) return;
  const float x = BOX_X + 161, y = BOX_Y + 12, w = 5, h = 155;
  draw_nine("ui/scroll_bar", x, y, w, h, 2);
  const float bottom_h = 2;
  const float body_h = (h - 1 - bottom_h) * SM_ROWS / rows;
  const float body_y = 1 + (h - 1 - bottom_h) / rows * S.m.scroll;
  rr_rect(x + 1, y + body_y, w - 2, body_h, RR_RGBA(0xaa, 0xaa, 0xaa, 255));
  draw_nine("ui/scroll_bar_handle", x + 1, y + body_y + body_h, w - 2, bottom_h, 2);
}

/* the team column's labels: upstream's emerald at 60-64 canvas px, here the 8 px pixel font in the same colours, centred on x and
 * placed by eye in their windows */
static void centred_text(float x, float y, const char* t, mui_style colours) {
  const int w = mui_text_width(TSX_PIXEL_8, t);
  mui_text_c(TSX_PIXEL_8, floorf(x - w / 2.0f), y, t, mui_style_color(colours, false), mui_style_color(colours, true));
}

static void draw_team_column(void) {
  window_merged_top(TEAM_X, 38 - 20, 34, 20); /* the Randomize label's window */
  mui_window(TEAM_X, 38, 34, 107);
  window_merged_top(TEAM_X, 38 + 107, 34, 34); /* value limit and Start */

  /* tryUpdateValue: the team's value over the budget. The options menu offers Add to Party only when the cost fits, so the
   * pink flash of a refused add (SUMMARY_PINK for half a second) is never reached here and is left out. */
  char t[32];
  sm_value_text(t, sizeof t, sm_value(&S.m), S.m.budget);
  centred_text(TEAM_X + 17, 146, t, TS_STARTER_VALUE_LIMIT);
  centred_text(TEAM_X + 17, 160, mui_t("common:start"), TS_TOOLTIP_CONTENT);
  if (S.m.lottery) {
    char spin_text[16];
    const int left = sm_lottery_left(&S.m);
    if (left) snprintf(spin_text, sizeof spin_text, "Spin %d/%d", SM_LOTTERY_SPINS - left + 1, SM_LOTTERY_SPINS);
    else snprintf(spin_text, sizeof spin_text, "Done");
    centred_text(TEAM_X + 17, 21, spin_text, TS_TOOLTIP_CONTENT);
  } else {
    centred_text(TEAM_X + 17, 21, mui_t("starterSelectUiHandler:randomize"), TS_TOOLTIP_CONTENT);
  }

  if (S.m.focus == SM_START) draw_nine("ui/select_cursor", TEAM_X + 4, 160, 26, 15, 6);
  if (S.m.focus == SM_RANDOM) draw_nine("ui/select_cursor", TEAM_X + 4, 21, 26, 15, 6);

  for (int i = 0; i < (S.m.lottery ? SM_LOTTERY_SPINS : SM_TEAM_MAX); i++) {
    const float y = (float)sm_party_icon_y(i);
    const sm_entry* e = i < S.m.n_party ? sm_find(&S.m, S.m.party[i]) : NULL;
    if (e) {
      draw_icon(e, TEAM_X + 7, y, 0, 0.5f, RR_RGBA(255, 255, 255, 255));
    } else {
      rr_draw_opts o = RR_DEFAULT_OPTS;
      o.scale_x = o.scale_y = 0.5f;
      mui_image_ex("pokemon_icons_0", "unknown", TEAM_X + 7, y, &o);
    }
  }
  if (S.m.focus == SM_PARTY && S.m.party_cursor < S.m.n_party)
    mui_image("ui/select_gen_cursor", NULL, 289, (float)sm_party_icon_y(S.m.party_cursor) + 1, 0, 0); /* STARTER_ICONS_CURSOR offsets (-3, 1) */
}

static void draw_grid(void) {
  bool lit[SM_PAGE];
  sm_page_lit(&S.m, lit);
  for (int i = 0; i < SM_PAGE; i++) {
    const sm_entry* e = sm_cell(&S.m, i);
    if (!e) break;
    draw_cell(i, e, lit[i]);
  }
  /* the cursor-highlight of each species in the team */
  for (int i = 0; i < SM_PAGE; i++) {
    const sm_entry* e = sm_cell(&S.m, i);
    if (!e) break;
    if (sm_in_party(&S.m, e->species, NULL)) draw_nine("ui/select_cursor_highlight", cell_x(i) - 1, cell_y(i), SM_CELL_W + 1, SM_CELL_H + 1, 6);
  }
  /* upstream's 18 x 18 cursor one pixel left of and below an 18 x 17 cell; stretched (nine-slice) over the larger cell */
  if (S.m.focus == SM_GRID && !wheel_cursor_hidden()) draw_nine("ui/select_cursor", cell_x(S.m.cursor) - 1, cell_y(S.m.cursor), SM_CELL_W + 1, SM_CELL_H + 1, 6);
  draw_scroll_bar();
}

/* the text of the panel: upstream's 56px (starterInfoTextSize) emerald. Here the 8 px pixel font: the 6 px one is what upstream's 0.1
 * scale gives and cannot be read at 1:1 pixels on the 3DS. In a style's colours. */
#define INFO_FONT TSX_PIXEL_8
static void info_text_rgb(float x, float y, const char* t, rr_color c, rr_color s, int* width) {
  /* a value that would run out of the white box (Neutralizing Gas) drops to the 6 px font */
  const int font = x + mui_text_width(INFO_FONT, t) > INFO_RIGHT ? TSX_PIXEL_6 : INFO_FONT;
  const int w = mui_text_c(font, x, y + (font == INFO_FONT ? 0 : 1), t, c, s);
  if (width) *width = w;
}

static void info_text(float x, float y, const char* t, mui_style colours, int alpha, int* width) {
  rr_color c = mui_style_color(colours, false), s = mui_style_color(colours, true);
  if (alpha < 255) {
    c = with_alpha(c, alpha);
    s = with_alpha(s, alpha);
  }
  info_text_rgb(x, y, t, c, s, width);
}

/* the growth rates' locale keys and colours (starter-select-ui-handler's growth rate text) */
static const char* const growth_keys[6] = {"erratic", "fast", "mediumFast", "mediumSlow", "slow", "fluctuating"};
static const uint32_t growth_fg[6] = {0xf85888, 0xf8d030, 0x78c850, 0x6890f0, 0xf08030, 0xa040a0};
static const uint32_t growth_sh[6] = {0x906060, 0xb8a038, 0x588040, 0x807870, 0xc03028, 0x483850};

/* the stats a nature raises and lowers (-1, -1 for a neutral one) */
static void nature_stats(uint8_t nature, int* up, int* down) {
  *up = *down = -1;
  for (int s = 1; s < 6 && nature < PR_NATURE_COUNT; s++) {
    if (pr_nature_mult[nature][s] > 1.0) *up = s;
    else if (pr_nature_mult[nature][s] < 1.0) *down = s;
  }
}

static const char* const stat_short_keys[6] = {"pokemonInfo:stat.hpShortened", "pokemonInfo:stat.atkShortened",
                                               "pokemonInfo:stat.defShortened", "pokemonInfo:stat.spatkShortened",
                                               "pokemonInfo:stat.spdefShortened", "pokemonInfo:stat.spdShortened"};

static void draw_panel(void) {
  const menu_mon* m = &S.info.mon;
  /* No (the label) and the dex number */
  mui_image("ui/text_images/en/summary/summary_dexnb_label", NULL, 6, 14, 0, 1);
  char num[8];
  if (wheel_turning()) snprintf(num, sizeof num, "????");
  else if (S.info_species) snprintf(num, sizeof num, "%04u", S.info_species);
  else snprintf(num, sizeof num, "0000");
  {
    const bool shiny = m->shiny;
    const mui_style ns = shiny ? TS_SUMMARY_DEX_NUM_GOLD : TS_SUMMARY_DEX_NUM;
    const int w = mui_text_width(TS_SUMMARY_DEX_NUM, num);
    mui_text_c(TS_SUMMARY_DEX_NUM, 41 - w, 1, num, mui_style_color(ns, false), mui_style_color(ns, true));
    if (shiny) mui_image("ui/text_images/en/summary/summary_dexnb_label_overlay_shiny", NULL, 6, 111, 0, 1);
  }
  if (wheel_turning()) {
    mui_text(TS_SUMMARY, 49, 55, "?");
    mui_text(TS_SUMMARY, 6, 112, "???");
  }
  if (!S.info_species) return;
  if(m->pokerus)mui_text_c(TSX_PIXEL_8,65,1,"PKRS",MUI_RGB(0xb868d8),MUI_RGB(0x302838));

  /* the sprite, once the cursor has rested on the species */
  const rr_frame* sf = menu_sprite_frame(&S.sprite, (uint32_t)((float)mui_real_now() - S.real_t0));
  if (sf) {
    rr_draw_opts o = RR_DEFAULT_OPTS;
    o.origin_x = o.origin_y = 0.5f;
    rr_draw(sf, 53, 63, &o);
  }

  /* types: upstream draws them at 0.5; at 1:1 pixels that turns the 5 px lettering to mud, so full size (32 x 14) above the growth
   * rate, over the foot of the sprite's box */
  for (int i = 0; i < 2; i++) {
    const char* tf = m->types[i] >= 0 ? type_frame(m->types[i]) : NULL;
    if (!tf) continue;
    mui_image("types", tf, 7 + 35 * i, 88, 0, 0);
  }
  /* growth rate (36px; the value 2 px after the label) */
  {
    const pr_species* sp = menu_species(S.info_species);
    if (sp && sp->growth_rate < 6) {
      char key[48];
      snprintf(key, sizeof key, "growth:%s", growth_keys[sp->growth_rate]);
      /* the label in 6 px (it is the muted part) so label and value both fit in the box's width */
      const int w = mui_text_c(TSX_PIXEL_6, 8, 104, mui_t("starterSelectUiHandler:growthRate"), mui_style_color(TS_WINDOW_ALT, false),
                               mui_style_color(TS_WINDOW_ALT, true));
      info_text_rgb(8 + w + 2, 103, mui_t(key), MUI_RGB(growth_fg[sp->growth_rate]), MUI_RGB(growth_sh[sp->growth_rate]), NULL);
    }
  }
  /* name and gender */
  {
    char name[MENU_NAME_BYTES];
    snprintf(name, sizeof name, "%s", m->name);
    truncate_name(name);
    mui_text(TS_SUMMARY, 6, 112, name);
    const pr_species* sp = menu_species(S.info_species);
    if (sp && sp->male_permille >= 0) {
      const bool female = m->gender == MG_FEMALE;
      mui_text_c(TS_SUMMARY_ALT, 96, 112, female ? "\xe2\x99\x80" : "\xe2\x99\x82", MUI_RGB(female ? 0xf89890 : 0x40c8f8),
                 MUI_RGB(female ? 0x984038 : 0x006090));
    }
  }
  /* ability, passive, nature. Upstream puts the labels at 6 and the values at 31; the pixel font's labels are wider, so here the
   * labels start at 5 (the box is white from 4 to 104) and the values 2 px after the widest label. */
  {
    const char* const labels[3] = {mui_t("starterSelectUiHandler:ability"), mui_t("starterSelectUiHandler:passive"),
                                   mui_t("starterSelectUiHandler:nature")};
    int vx = 0;
    for (int i = 0; i < 3; i++) {
      const int lw = mui_text_width(INFO_FONT, labels[i]);
      if (lw > vx) vx = lw;
    }
    vx += 5 + 2;
    int w;
    info_text(5, 126, labels[0], TS_SUMMARY_ALT, 255, NULL);
    info_text(vx, 126, ability_name(m->ability), S.info.ability_hidden ? TS_SUMMARY_GOLD : TS_SUMMARY_ALT, 255, NULL);
    if (m->has_passive) {
      const bool lit = S.info.passive_unlocked && S.info.passive_enabled;
      info_text(5, 134.5f, labels[1], TS_SUMMARY_ALT, 255, NULL);
      /* a passive not yet usable is a mid grey (the faded 50% alpha it had was unreadable on the white box) */
      const char* pn = ability_name(m->passive);
      if (lit) info_text(vx, 134.5f, pn, TS_SUMMARY_ALT, 255, &w);
      else info_text_rgb(vx, 134.5f, pn, MUI_RGB(0x686868), MUI_RGB(0xd8d8d0), &w);
      if (!S.info.passive_unlocked || !S.info.passive_enabled) {
        rr_draw_opts o = RR_DEFAULT_OPTS;
        o.origin_y = 0.5f;
        o.scale_x = S.info.passive_unlocked ? 0.35f : 0.42f;
        o.scale_y = S.info.passive_unlocked ? 0.35f : 0.38f;
        mui_image_ex(S.info.passive_unlocked ? "ui/icon_stop" : "ui/icon_lock", NULL, vx + w + 1, 138.5f, &o);
      }
    }
    info_text(5, 143, labels[2], TS_SUMMARY_ALT, 255, NULL);
    int nw;
    info_text(vx, 143, nature_name(m->nature), TS_SUMMARY_ALT, 255, &nw);
    /* getNatureName(nature, true, true): " (+Atk/-SpAtk)" with the stats in the pink and blue of the summary. When that does not
     * fit in the box (the longest natures), the same without the brackets, and when that does not fit either, the name alone. */
    int up, down;
    nature_stats(m->nature, &up, &down);
    char plus[48] = "", minus[48] = "";
    const bool effect = up >= 0 && down >= 0;
    if (effect) {
      snprintf(plus, sizeof plus, "+%s", mui_t(stat_short_keys[up]));
      snprintf(minus, sizeof minus, "-%s", mui_t(stat_short_keys[down]));
    }
    /* the pieces and their colours: open, plus, slash, minus, close */
    static const char* const forms[2][3] = {{" (", "/", ")"}, {" ", "/", ""}};
    const float room = INFO_RIGHT - (vx + nw);
    for (int f = 0; f < 2; f++) {
      const char* const* p = forms[f];
      if (!effect) {
        const char* t = f ? " -" : " (-)";
        if (mui_text_width(INFO_FONT, t) > room) continue;
        info_text(vx + nw, 143, t, TS_SUMMARY_ALT, 255, NULL);
        break;
      }
      const int pw[5] = {mui_text_width(INFO_FONT, p[0]), mui_text_width(INFO_FONT, plus), mui_text_width(INFO_FONT, p[1]),
                         mui_text_width(INFO_FONT, minus), mui_text_width(INFO_FONT, p[2])};
      if (pw[0] + pw[1] + pw[2] + pw[3] + pw[4] > room) continue;
      const char* const text[5] = {p[0], plus, p[1], minus, p[2]};
      static const mui_style colours[5] = {TS_SUMMARY_ALT, TS_SUMMARY_PINK, TS_SUMMARY_ALT, TS_SUMMARY_BLUE, TS_SUMMARY_ALT};
      float x = vx + nw;
      for (int k = 0; k < 5; k++) {
        if (text[k][0]) info_text(x, 143, text[k], colours[k], 255, NULL);
        x += pw[k];
      }
      break;
    }
  }
}

/* the text box at the bottom: a window 28 px high (42 for two lines, 14 more for each one after), the text 8 px in */
static void draw_message(void) {
  if (!S.msg_on) return;
  const int lines = mui_msg_lines(&S.msg);
  const float h = 14.0f * (float)lines + 14;
  mui_window(1, MUI_H - h, 318, h);
  mui_msg_draw(&S.msg, TS_WINDOW, 8, MUI_H - h + (lines > 1 ? 5 : 6));
}

static void draw_options_menu(void) {
  if (!S.menu.open) return;
  int w = 0;
  for (int i = 0; i < S.menu.n; i++) {
    const int tw = mui_text_width(TS_WINDOW, menu_label(i));
    if (tw > w) w = tw;
  }
  const float bw = w + 23, bh = (S.menu.n + 1) * 16 - 2;
  const float left = MUI_W - 1 - bw, top = MUI_H - bh;
  mui_window(left, top, bw, bh);
  for (int i = 0; i < S.menu.n; i++) mui_text(TS_WINDOW, left + 15, top + 7 + 16 * i, menu_label(i));
  mui_image("ui/cursor", NULL, left + 10, top + 15 + S.menu.cursor * 16, 0.5f, 0.5f);
}

/* the filter bar's place (the strip above the list): one button that opens the filter and sort menu */
#define FILTER_X 115
#define FILTER_Y 2
#define FILTER_W 80
#define FILTER_H 16
/* A word wider than the room it has (a move name in its 69 px column: 81 of the moves a starter can have; a very wide nickname before the
 * profile panel) scrolls inside that room and back, as the long descriptions on the challenge and species screens do, instead of running
 * under its neighbour or off the screen. */
#define MOVE_NAME_W 69
#define PANEL_NAME_W 98
static void draw_in_room(mui_style st, float x, float y, float room, const char* s) {
  const float over = (float)mui_text_width(st, s) - room;
  if (over <= 0) {
    mui_text(st, x, y, s);
    return;
  }
  mui_clip(x, y, room, 18);
  mui_text(st, x - chm_desc_scroll(over, S.now - S.sprite_t0), y, s);
  mui_clip_off();
}

static void draw_filter_button(void) {
  if (!S.ev.filter) return;
  mui_window(FILTER_X, FILTER_Y, FILTER_W, FILTER_H);
  const char* label = S.ev.filter_label ? S.ev.filter_label(S.ev.ctx) : NULL;
  mui_text(TS_WINDOW, FILTER_X + 6, FILTER_Y + 2, label && *label ? label : "Filter");
}

void starter_draw(void) {
  if (!S.active) return;
  rr_rect(0, 0, MUI_W, MUI_H, RR_RGBA(0x00, 0x68, 0x60, 255)); /* bgColor 0x006860 */
  mui_image("ui/starter_select_bg", NULL, 0, 0, 0, 0);
  mui_image("ui/starter_container_bg", NULL, 110, 19, 0, 0);
  draw_filter_button();
  draw_team_column();
  draw_grid();
  draw_panel();
  draw_message();
  mui_confirm_draw(&S.conf);
  draw_options_menu();
}

static bool inside(float x, float y, float rx, float ry, float rw, float rh) { return x >= rx && x < rx + rw && y >= ry && y < ry + rh; }

bool starter_touch(float x, float y) {
  if (!S.active || S.done) return S.active;
  if (S.wheel.on) return true;
  if (S.conf.active) {
    mui_confirm_touch(&S.conf, x, y);
    return true; /* modal */
  }
  if (S.msg_on) return starter_input(MB_ACTION); /* A: closes a message that waits for it, the typing question takes nothing */
  if (S.menu.open) {
    /* the options menu as draw_options_menu places it: rows of 16 px from 7 px under its top */
    int w = 0;
    for (int i = 0; i < S.menu.n; i++) {
      const int tw = mui_text_width(TS_WINDOW, menu_label(i));
      if (tw > w) w = tw;
    }
    const float bw = w + 23, bh = (S.menu.n + 1) * 16 - 2, left = MUI_W - 1 - bw, top = MUI_H - bh;
    if (!inside(x, y, left, top, bw, bh)) return menu_input(MB_CANCEL); /* a tap outside is B */
    if (y < top + 7 || y >= top + 7 + 16.0f * S.menu.n) return true;
    S.menu.cursor = (int)((y - top - 7) / 16);
    return menu_input(MB_ACTION);
  }
  for (int i = 0; i < SM_PAGE; i++) {
    if (!sm_cell(&S.m, i) || !inside(x, y, cell_x(i), cell_y(i), SM_CELL_W, SM_CELL_H)) continue;
    if (S.m.focus == SM_GRID && S.m.cursor == i) return starter_input(MB_ACTION);
    sm_point(&S.m, SM_GRID, i);
    mui_sfx("ui/select");
    follow_cursor();
    return true;
  }
  if (inside(x, y, BOX_X + SM_COLS * SM_CELL_W + 1, BOX_Y + 12, 12, 155)) { /* beside the grid, where the scroll bar is: a page */
    const bool down = y >= BOX_Y + 12 + 155 / 2.0f;
    if (!sm_scroll(&S.m, down ? SM_ROWS : -SM_ROWS)) return false;
    mui_sfx("ui/select");
    follow_cursor();
    return true;
  }
  for (int i = 0; i < S.m.n_party; i++) {
    if (!inside(x, y, TEAM_X, (float)sm_party_icon_y(i), 34, 15)) continue;
    sm_point(&S.m, SM_PARTY, i);
    mui_sfx("ui/select");
    follow_cursor();
    return true;
  }
  if (S.ev.filter && inside(x, y, FILTER_X, FILTER_Y, FILTER_W, FILTER_H)) return starter_input(MB_STATS);
  if (inside(x, y, TEAM_X, 38 - 20, 34, 20)) { /* the Randomize label's window */
    sm_point(&S.m, SM_RANDOM, 0);
    return starter_input(MB_ACTION);
  }
  if (inside(x, y, TEAM_X, 158, 34, 20)) { /* Start */
    sm_point(&S.m, SM_START, 0);
    return starter_input(MB_ACTION);
  }
  return false;
}

/* The top screen (upstream has none): the species on upstream's summary background, and beside it the summary's profile panel
 * with what the bottom panel can only show in 6 px text (types, ability, passive, nature, growth rate) in the 16 px summary text,
 * then the moves. */
void starter_draw_top(void) {
  if (!S.active) return;
  rr_rect(0, 0, MUI_W, MUI_H, RR_RGBA(0x00, 0x68, 0x60, 255));
  mui_image("ui/summary_bg", NULL, 0, MUI_H, 0, 1);
  mui_image("ui/summary_profile", NULL, 106, MUI_H, 0, 1);
  if (S.ev.describe) {
    int luck=0;for(int i=0;i<S.m.n_party;i++) {
      starter_info info;memset(&info,0,sizeof info);S.ev.describe(S.ev.ctx,S.m.party[i],&info);
      if(info.mon.shiny)luck+=info.mon.variant+1;
    }
    if(luck>14)luck=14;
    char meter[48];snprintf(meter,sizeof meter,"Luck: %s (%d/14)",luck_grade(luck),luck);
    mui_text(TS_WINDOW,110,3,meter);
  }
  if (!S.info_species) return;
  const menu_mon* m = &S.info.mon;
  const float px = 106, py = MUI_H - 159; /* the profile panel is 214 x 159 */

  /* left: number, sprite, name (the summary's places) */
  mui_image("ui/text_images/en/summary/summary_dexnb_label", NULL, 6, MUI_H - 151, 0, 1);
  char num[8];
  snprintf(num, sizeof num, "%04u", S.info_species);
  {
    const int w = mui_text_width(TS_SUMMARY_DEX_NUM, num);
    const float h = mui_text_height(TS_SUMMARY_DEX_NUM, num);
    const mui_style ns = m->shiny ? TS_SUMMARY_GOLD : TS_SUMMARY;
    mui_text_c(TS_SUMMARY_DEX_NUM, 41 - w, MUI_H - 149 - h, num, mui_style_color(ns, false), mui_style_color(ns, true));
  }
  const rr_frame* sf = menu_sprite_frame(&S.sprite, (uint32_t)((float)mui_real_now() - S.real_t0));
  if (sf) {
    rr_draw_opts o = RR_DEFAULT_OPTS;
    o.origin_x = o.origin_y = 0.5f;
    rr_draw(sf, 56, MUI_H - 106, &o);
  }
  char name[MENU_NAME_BYTES];
  snprintf(name, sizeof name, "%s", m->name);
  draw_in_room(TS_SUMMARY, 6, MUI_H - 53, PANEL_NAME_W, name); /* shown whole: the panel starts at 106 */

  /* the panel: type, ability, passive, nature and growth rate, then the moves two by two */
  char buf[96];
  snprintf(buf, sizeof buf, "%s/", mui_t("pokemonSummary:type"));
  const int tw = mui_text(TS_WINDOW_ALT, px + 7, py + 10, buf);
  for (int i = 0; i < 2; i++) {
    const char* tf = m->types[i] >= 0 ? type_frame(m->types[i]) : NULL;
    if (tf) mui_image("types", tf, px + tw + 9 + 34 * i, py + 24, 0, 1);
  }
  struct { const char* label; const char* value; mui_style colours; } rows[2] = {
      {mui_t("starterSelectUiHandler:ability"), ability_name(m->ability), S.info.ability_hidden ? TS_SUMMARY_GOLD : TS_SUMMARY_ALT},
      {mui_t("starterSelectUiHandler:passive"), NULL, TS_SUMMARY_ALT},
  };
  /* the panel's white areas run from 10 to 42, 53 to 102 and 113 to 158: type and ability, passive, nature and growth rate, the
   * moves */
  float y = py + 26;
  for (int r = 0; r < 2; r++) {
    if (r == 1) y = py + 53;
    if (r == 1 && !m->has_passive) continue;
    const int lw = mui_text(TS_WINDOW_ALT, px + 7, y, rows[r].label);
    const bool lit = S.info.passive_unlocked && S.info.passive_enabled;
    const char* v = r == 0 ? rows[0].value : ability_name(m->passive);
    const mui_style st = r == 0 ? rows[0].colours : lit ? TS_SUMMARY_ALT : TS_SUMMARY_GRAY;
    mui_text_c(TS_SUMMARY_ALT, px + 7 + lw + 4, y, v, mui_style_color(st, false), mui_style_color(st, true));
    y += 16;
  }
  if (!m->has_passive) y = py + 53;
  {
    const int lw = mui_text(TS_WINDOW_ALT, px + 7, y, mui_t("starterSelectUiHandler:nature"));
    float x = px + 7 + lw + 4;
    x += mui_text(TS_SUMMARY_ALT, x, y, nature_name(m->nature));
    int up, down;
    nature_stats(m->nature, &up, &down);
    if (up >= 0 && down >= 0) {
      char t[48];
      x += mui_text(TS_SUMMARY_ALT, x, y, " (");
      snprintf(t, sizeof t, "+%s", mui_t(stat_short_keys[up]));
      x += mui_text_c(TS_SUMMARY_ALT, x, y, t, mui_style_color(TS_SUMMARY_PINK, false), mui_style_color(TS_SUMMARY_PINK, true));
      x += mui_text(TS_SUMMARY_ALT, x, y, "/");
      snprintf(t, sizeof t, "-%s", mui_t(stat_short_keys[down]));
      x += mui_text_c(TS_SUMMARY_ALT, x, y, t, mui_style_color(TS_SUMMARY_BLUE, false), mui_style_color(TS_SUMMARY_BLUE, true));
      mui_text(TS_SUMMARY_ALT, x, y, ")");
    } else {
      mui_text(TS_SUMMARY_ALT, x, y, " (-)");
    }
    y += 16;
  }
  const pr_species* sp = menu_species(S.info_species);
  if (sp && sp->growth_rate < 6) {
    char key[48];
    snprintf(key, sizeof key, "growth:%s", growth_keys[sp->growth_rate]);
    const int lw = mui_text(TS_WINDOW_ALT, px + 7, y, mui_t("starterSelectUiHandler:growthRate"));
    mui_text_c(TS_SUMMARY_ALT, px + 7 + lw + 4, y, mui_t(key), MUI_RGB(growth_fg[sp->growth_rate]), MUI_RGB(growth_sh[sp->growth_rate]));
  }
  for (int i = 0; i < 4; i++) {
    const uint16_t mv = S.info.moves[i];
    if (!mv) continue;
    const float mx = px + 7 + (i % 2) * 104, my = py + 115 + (i / 2) * 20;
    const char* tf = mv < PR_MOVE_COUNT ? type_frame(pr_moves[mv].type) : NULL;
    if (tf) mui_image("types", tf, mx, my + 2, 0, 0);
    draw_in_room(TS_SUMMARY_ALT, mx + 34, my, MOVE_NAME_W, menu_move_name(mv));
  }
}

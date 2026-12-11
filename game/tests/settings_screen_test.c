/* settings_screen_test: the Settings screen (source/settings_screen.c) over the real game_settings.c and run_settings.c, a fake card (save_read/save_write
 * keep the files in memory) and a fake drawing layer.
 *
 *   make settings_screen_test && build/settings_screen_test
 *
 * Checks: the eight rows and their values in the order of upstream's menu; Up / Down wrap; Left / Right step a value and stay at the ends, A steps on and wraps;
 * every change is in force at once (the values in game_settings.h, the sound hook told, the game speed set) without a write to the card; B writes the
 * options only when one changed and the speed (keeping the mode) only when it changed, then pops and tells the app once; a tap is the cursor on the row and A;
 * the bottom screen is drawn (window, one label and one value per row, cursor, the help line), the top one is left to the title below. Exit 1 on a failure. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game_settings.h"
#include "run_settings.h"
#include "settings_screen.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

static int checks, failed;
#define CHECK(cond, ...)                               \
  do {                                                 \
    checks++;                                          \
    if (!(cond)) {                                     \
      failed++;                                        \
      if (failed < 40) {                               \
        printf("FAIL line %d: %s: ", __LINE__, #cond); \
        printf(__VA_ARGS__);                           \
        printf("\n");                                  \
      }                                                \
    }                                                  \
  } while (0)

/* ------------------------------------------------------------------ the card */
typedef struct { char name[16]; char data[512]; size_t len; bool present; int writes; } file_t;
static file_t g_files[2];   /* "options", "settings" */
static file_t* file_of(const char* name) {
  for (int i = 0; i < 2; i++)
    if (g_files[i].name[0] && !strcmp(g_files[i].name, name)) return &g_files[i];
  for (int i = 0; i < 2; i++)
    if (!g_files[i].name[0]) {
      snprintf(g_files[i].name, sizeof g_files[i].name, "%s", name);
      return &g_files[i];
    }
  return NULL;
}
static bool g_write_fails;
save_result save_read(const char* name, char** out, size_t* len, bool* used_backup) {
  file_t* f = file_of(name);
  if (used_backup) *used_backup = false;
  if (!f || !f->present) return SAVE_NOT_FOUND;
  *out = malloc(f->len + 1);
  memcpy(*out, f->data, f->len);
  (*out)[f->len] = 0;
  *len = f->len;
  return SAVE_OK;
}
save_result save_write(const char* name, const void* data, size_t len) {
  file_t* f = file_of(name);
  if (!f || len > sizeof f->data || g_write_fails) return SAVE_IO_ERROR;
  memcpy(f->data, data, len);
  f->len = len;
  f->present = true;
  f->writes++;
  return SAVE_OK;
}
static void reset_card(void) {
  memset(g_files, 0, sizeof g_files);
  g_write_fails = false;
}

/* ------------------------------------------------------------------ the drawing layer and the screen stack */
typedef struct { float x, y, origin_x; char text[160]; int screen; } drawn_t;
typedef struct { float x, y, w, h; int screen; } win_t;
#define MAXD 128
static drawn_t g_drawn[MAXD];
static win_t g_win[8];
static int n_drawn, n_win, g_which, n_cursor, n_pop, n_push, n_select;
static float g_cursor_y, g_game_speed = 3.0f, g_last_set_speed;
static int n_set_speed;
static ui_screen* g_screen;
static int n_phys_rect;

void ui_push(ui_screen* s) { g_screen = s; n_push++; }
void ui_pop(void) { n_pop++; }
void ui_play_select(void) { n_select++; }
bool ui_space(ui_space_id sp) {
  const bool top = sp == UI_FIELD || sp == UI_FIELD_UI || sp == UI_TOP_CANVAS || sp == UI_TOP_CANVAS_UI || sp == UI_PHYS_TOP;
  return top == (g_which == 0);
}
void rr_rect(float x, float y, float w, float h, rr_color c) { (void)x, (void)y, (void)w, (void)h, (void)c; n_phys_rect++; }
void ui_window(float x, float y, float w, float h, win_variant v) {
  (void)v;
  if (n_win < 8) g_win[n_win++] = (win_t){x, y, w, h, g_which};
}
void ui_cursor(float x, float y) { (void)x; g_cursor_y = y; n_cursor++; }
text_opts text_defaults(void) { text_opts o; memset(&o, 0, sizeof o); return o; }
float text_draw(text_style st, float x, float y, const char* s, const text_opts* o) {
  (void)st;
  if (n_drawn < MAXD) {
    drawn_t* d = &g_drawn[n_drawn++];
    d->x = x, d->y = y, d->origin_x = o ? o->origin_x : 0, d->screen = g_which;
    snprintf(d->text, sizeof d->text, "%s", s);
  }
  return 0;
}
const char* i18n_t(char* out, int n, const char* key, ...) { snprintf(out, (size_t)n, "%s", key); return out; }
void ui_set_game_speed(float scale) { g_game_speed = g_last_set_speed = scale; n_set_speed++; }
float ui_game_speed(void) { return g_game_speed; }

/* the sound hook: the gains it was told */
static int n_hook;
static float g_music_gain = -1, g_sound_gain = -1;
static void hook(float music, float sound) { n_hook++; g_music_gain = music; g_sound_gain = sound; }

static int n_exit;
static void on_exit_cb(void* arg) { (void)arg; n_exit++; }

static void draw(int which) {
  n_drawn = n_win = n_cursor = n_phys_rect = 0;
  g_which = which;
  g_screen->draw(g_screen, which ? RR_BOTTOM : RR_TOP);
}
static bool press(ui_button b) { return g_screen->input(g_screen, b); }
static const drawn_t* find(const char* exact) {
  for (int i = 0; i < n_drawn; i++)
    if (!strcmp(g_drawn[i].text, exact)) return &g_drawn[i];
  return NULL;
}
static bool near(float a, float b) { return (a > b ? a - b : b - a) < 0.001f; }

static const char* const LABELS[8] = {"settings:gameSpeed", "settings:battleStyle", "settings:hpBarSpeed", "settings:expGainsSpeed",
                                      "settings:moveAnimations", "settings:masterVolume", "settings:bgmVolume", "settings:seVolume"};

/* the value text row `i` shows: the one drawn on the same line as its label, to the right */
static const char* value_of_row(int i) {
  const drawn_t* l = find(LABELS[i]);
  if (!l) return NULL;
  for (int k = 0; k < n_drawn; k++)
    if (g_drawn[k].origin_x == 1 && near(g_drawn[k].y, l->y)) return g_drawn[k].text;
  return NULL;
}
#define VALUE_IS(i, want) (value_of_row(i) && !strcmp(value_of_row(i), want))

static void open_fresh(void) {
  reset_card();
  gset_set_io(NULL);
  gset_values d;
  gset_defaults(&d);
  gset_set_sound_hook(hook);
  gset_set(&d);
  g_game_speed = 3.0f;
  n_exit = n_pop = n_push = n_select = n_set_speed = 0;
  const settings_args a = {on_exit_cb, NULL};
  settings_screen_open(&a);
}

int main(void) {
  /* ---- opening: pushed over the screen below, the defaults drawn */
  open_fresh();
  CHECK(n_push == 1 && g_screen && !strcmp(g_screen->name, "settings") && (g_screen->flags & UI_OVERLAY), "pushed as an overlay");
  draw(1);
  for (int i = 0; i < 8; i++) CHECK(find(LABELS[i]) != NULL, "label %d (%s) drawn", i, LABELS[i]);
  CHECK(VALUE_IS(0, "settings:gameSpeedNormal") && VALUE_IS(1, "settings:switch") && VALUE_IS(2, "settings:normal") && VALUE_IS(3, "settings:normal") &&
        VALUE_IS(4, "settings:on") && VALUE_IS(5, "100") && VALUE_IS(6, "100") && VALUE_IS(7, "100"),
        "defaults: %s %s %s %s %s %s %s %s", value_of_row(0), value_of_row(1), value_of_row(2), value_of_row(3), value_of_row(4), value_of_row(5), value_of_row(6), value_of_row(7));
  CHECK(n_win == 2 && n_cursor == 1 && n_phys_rect == 1, "a window for the rows, the strip, one cursor (%d, %d)", n_win, n_cursor);
  CHECK(find("How fast animations and text play.") != NULL, "the first row's help is in the strip");
  {
    const drawn_t* a = find(LABELS[0]);
    const drawn_t* b = find(LABELS[7]);
    CHECK(a && b && near(b->y - a->y, 7 * 16.0f), "rows are 16 px apart (%.1f)", b ? b->y - a->y : -1.0f);
    CHECK(near(g_cursor_y, a->y + 8), "the cursor is on the first row (%.1f vs %.1f)", g_cursor_y, a->y + 8);
  }
  n_drawn = 0;
  draw(0);
  CHECK(n_drawn == 0 && n_win == 0 && n_cursor == 0, "the top screen is left to the title below");

  /* ---- the cursor: Up / Down wrap, and move the highlight and the help */
  const int sel0 = n_select;
  CHECK(press(BTN_UP), "Up is taken");
  CHECK(n_select == sel0 + 1, "and heard");
  draw(1);
  CHECK(near(g_cursor_y, find(LABELS[7])->y + 8) && find("The volume of the sound effects.") != NULL, "Up from the first row goes to the last");
  CHECK(press(BTN_DOWN), "Down is taken");
  CHECK(n_select == sel0 + 2, "and heard");
  draw(1);
  CHECK(near(g_cursor_y, find(LABELS[0])->y + 8), "Down from the last row goes to the first");
  for (int i = 1; i < 8; i++) {
    CHECK(press(BTN_DOWN), "down %d", i);
    draw(1);
    CHECK(near(g_cursor_y, find(LABELS[i])->y + 8), "row %d highlighted", i);
  }
  for (int i = 0; i < 8; i++) press(BTN_DOWN);   /* a full turn: back on row 7 */

  /* ---- Game Speed (row 0): Left / Right stop at Slow and Turbo, the clock follows at once */
  open_fresh();
  n_set_speed = 0;
  CHECK(press(BTN_RIGHT), "Right");
  CHECK(n_set_speed == 1 && near(g_last_set_speed, rset_time_scale(RSET_SPEED_FAST)), "Fast: the clock runs at %.2f", g_last_set_speed);
  press(BTN_RIGHT);
  CHECK(near(g_last_set_speed, rset_time_scale(RSET_SPEED_TURBO)), "Turbo");
  const int calls = n_set_speed;
  const int selects = n_select;
  CHECK(press(BTN_RIGHT) && n_set_speed == calls && n_select == selects, "Right at Turbo stays (no change, no sound)");
  draw(1);
  CHECK(VALUE_IS(0, "settings:gameSpeedTurbo"), "Turbo is drawn");
  press(BTN_LEFT);
  press(BTN_LEFT);
  press(BTN_LEFT);
  CHECK(near(g_last_set_speed, rset_time_scale(RSET_SPEED_SLOW)), "Slow");
  const int c2 = n_set_speed;
  CHECK(press(BTN_LEFT) && n_set_speed == c2, "Left at Slow stays");
  press(BTN_ACTION);   /* A wraps on: Slow -> Normal */
  CHECK(near(g_last_set_speed, rset_time_scale(RSET_SPEED_NORMAL)), "A steps on");
  press(BTN_ACTION);
  press(BTN_ACTION);
  press(BTN_ACTION);   /* Fast, Turbo, Slow */
  CHECK(near(g_last_set_speed, rset_time_scale(RSET_SPEED_SLOW)), "A wraps from Turbo to Slow");
  { gset_values d; gset_defaults(&d); CHECK(gset_get()->battle_style == d.battle_style && gset_get()->master == d.master && gset_get()->hp_bar_speed == d.hp_bar_speed, "the game speed is not one of the options"); }

  /* ---- Battle Style (row 1) */
  open_fresh();
  press(BTN_DOWN);
  press(BTN_RIGHT);
  CHECK(gset_get()->battle_style == GSET_BATTLE_SET && !gset_ask_switch(), "Right: Set, in force at once");
  draw(1);
  CHECK(VALUE_IS(1, "settings:set"), "Set is drawn");
  CHECK(press(BTN_RIGHT) && gset_get()->battle_style == GSET_BATTLE_SET, "Right at Set stays");
  press(BTN_LEFT);
  CHECK(gset_get()->battle_style == GSET_BATTLE_SWITCH, "Left: Switch");
  press(BTN_LEFT);
  CHECK(gset_get()->battle_style == GSET_BATTLE_SWITCH, "Left at Switch stays");
  press(BTN_ACTION);
  press(BTN_ACTION);
  CHECK(gset_get()->battle_style == GSET_BATTLE_SWITCH, "A twice wraps back");

  /* ---- HP Bar Speed and EXP Gains Speed (rows 2, 3) */
  for (int row = 2; row <= 3; row++) {
    open_fresh();
    for (int i = 0; i < row; i++) press(BTN_DOWN);
    const int* v = row == 2 ? &gset_get()->hp_bar_speed : &gset_get()->exp_speed;
    const int* other = row == 2 ? &gset_get()->exp_speed : &gset_get()->hp_bar_speed;
    static const char* const NAMES[4] = {"settings:normal", "settings:fast", "settings:faster", "settings:skip"};
    for (int want = 1; want <= 3; want++) {
      press(BTN_RIGHT);
      draw(1);
      CHECK(*v == want && *other == 0 && VALUE_IS(row, NAMES[want]), "row %d at %d: %s", row, want, value_of_row(row));
    }
    press(BTN_RIGHT);
    draw(1);
    CHECK(*v == GSET_BAR_SKIP && VALUE_IS(row, "settings:skip"), "Skip is the end (%s)", value_of_row(row));
    press(BTN_ACTION);
    CHECK(*v == GSET_BAR_NORMAL, "A wraps from Skip to Normal");
    press(BTN_LEFT);
    CHECK(*v == GSET_BAR_NORMAL, "Left at Normal stays");
  }

  /* ---- Move Animations (row 4): On first */
  open_fresh();
  for (int i = 0; i < 4; i++) press(BTN_DOWN);
  press(BTN_RIGHT);
  CHECK(!gset_get()->move_anims && !gset_move_anims(), "Right: Off");
  draw(1);
  CHECK(VALUE_IS(4, "settings:off"), "Off is drawn");
  press(BTN_RIGHT);
  CHECK(!gset_get()->move_anims, "Right at Off stays");
  press(BTN_LEFT);
  CHECK(gset_get()->move_anims, "Left: On");
  press(BTN_ACTION);
  CHECK(!gset_get()->move_anims, "A: Off");
  press(BTN_ACTION);
  CHECK(gset_get()->move_anims, "A wraps back to On");

  /* ---- the volumes (rows 5, 6, 7): Mute, 10 .. 100, in force at once, the hook told */
  for (int row = 5; row <= 7; row++) {
    open_fresh();
    for (int i = 0; i < row; i++) press(BTN_DOWN);
    const int* v = row == 5 ? &gset_get()->master : row == 6 ? &gset_get()->music : &gset_get()->sound;
    CHECK(*v == 10, "starts at 100");
    for (int i = 0; i < 10; i++) press(BTN_LEFT);
    draw(1);
    CHECK(*v == 0 && VALUE_IS(row, "settings:mute"), "row %d at Mute: %s", row, value_of_row(row));
    press(BTN_LEFT);
    CHECK(*v == 0, "Left at Mute stays");
    press(BTN_RIGHT);
    press(BTN_RIGHT);
    press(BTN_RIGHT);
    draw(1);
    CHECK(*v == 3 && VALUE_IS(row, "30"), "three steps: 30 (%s)", value_of_row(row));
    for (int i = 0; i < 12; i++) press(BTN_RIGHT);
    draw(1);
    CHECK(*v == 10 && VALUE_IS(row, "100"), "the end is 100 (%s)", value_of_row(row));
    press(BTN_ACTION);
    CHECK(*v == 0, "A wraps from 100 to Mute");
  }
  /* the hook has the gains: master 50, music 40, effects 20 */
  open_fresh();
  for (int i = 0; i < 5; i++) press(BTN_DOWN);
  for (int i = 0; i < 5; i++) press(BTN_LEFT);   /* master 50 */
  press(BTN_DOWN);
  for (int i = 0; i < 6; i++) press(BTN_LEFT);   /* music 40 */
  press(BTN_DOWN);
  for (int i = 0; i < 8; i++) press(BTN_LEFT);   /* effects 20 */
  CHECK(near(g_music_gain, 0.2f) && near(g_sound_gain, 0.1f), "the hook has master x music 0.2 and master x effects 0.1 (%.3f, %.3f)", g_music_gain, g_sound_gain);
  CHECK(near(gset_music_gain(), 0.2f) && near(gset_sound_gain(), 0.1f), "and so do the getters");

  /* ---- nothing is written while choosing, and B without a change writes nothing */
  open_fresh();
  press(BTN_DOWN);
  press(BTN_RIGHT);
  press(BTN_LEFT);   /* changed and changed back */
  CHECK(g_files[0].writes == 0 && g_files[1].writes == 0, "no write while choosing");
  CHECK(press(BTN_CANCEL), "B");
  CHECK(g_files[0].writes == 0 && g_files[1].writes == 0, "B without a change writes nothing");
  CHECK(n_pop == 1 && n_exit == 1, "B pops the screen once and tells the app once (%d, %d)", n_pop, n_exit);

  /* ---- B with a changed option writes "options" (not "settings"); with a changed speed writes "settings" and keeps the mode */
  open_fresh();
  {
    const rset_values before = {.speed = RSET_SPEED_NORMAL, .mode = GAME_MODES_DAILY};
    rset_save(&before);
    g_files[1].writes = 0;
    for (int i = 0; i < 2; i++) g_files[i].writes = 0;
  }
  press(BTN_DOWN);
  press(BTN_RIGHT);   /* Battle Style Set */
  press(BTN_DOWN);
  press(BTN_DOWN);
  press(BTN_DOWN);
  press(BTN_DOWN);
  for (int i = 0; i < 3; i++) press(BTN_LEFT);   /* master 70 */
  press(BTN_CANCEL);
  {
    file_t* o = file_of("options");
    CHECK(o->writes == 1 && o->present, "options written once");
    gset_values back;
    CHECK(gset_load(&back) && back.battle_style == GSET_BATTLE_SET && back.master == 7 && back.music == 10 && back.hp_bar_speed == 0 && back.move_anims,
          "what is on the card is what was chosen");
    CHECK(file_of("settings")->writes == 0, "the speed did not change: \"settings\" is not written");
    CHECK(n_pop == 1 && n_exit == 1, "popped and told once");
  }
  /* a changed speed: written with the mode the file had */
  open_fresh();
  {
    const rset_values before = {.speed = RSET_SPEED_NORMAL, .mode = GAME_MODES_DAILY};
    rset_save(&before);
    for (int i = 0; i < 2; i++) g_files[i].writes = 0;
  }
  press(BTN_RIGHT);   /* Fast */
  press(BTN_CANCEL);
  {
    const rset_values got = rset_load();
    CHECK(file_of("settings")->writes == 1 && got.speed == RSET_SPEED_FAST && got.mode == GAME_MODES_DAILY, "the speed is kept with the mode (%d, %d)", got.speed, got.mode);
    CHECK(file_of("options")->writes == 0, "no option changed: \"options\" is not written");
  }
  /* the card refuses: the screen still leaves, once */
  open_fresh();
  press(BTN_RIGHT);
  press(BTN_DOWN);
  press(BTN_RIGHT);
  g_write_fails = true;
  press(BTN_CANCEL);
  CHECK(n_pop == 1 && n_exit == 1, "a card that refuses does not keep the screen open");
  CHECK(gset_get()->battle_style == GSET_BATTLE_SET, "and the choice stays in force this session");
  g_write_fails = false;

  /* ---- every row's change is a change: B writes "options" for rows 1..7 and "settings" (not "options") for the game speed */
  for (int row = 0; row < 8; row++) {
    open_fresh();
    for (int i = 0; i < row; i++) press(BTN_DOWN);
    press(row <= 1 || row == 4 ? BTN_RIGHT : row <= 3 ? BTN_ACTION : BTN_LEFT);   /* the first value of rows 0, 1, 4 is stepped off with Right, rows 2 and 3 with A, a volume is turned down */
    press(BTN_CANCEL);
    CHECK((row == 0) == (file_of("settings")->writes == 1) && (row == 0) == (file_of("options")->writes == 0) && (row != 0) == (file_of("options")->writes == 1),
          "row %d: options written %d, settings written %d", row, file_of("options")->writes, file_of("settings")->writes);
  }

  /* ---- opened while the game runs at another speed: that one is shown, and leaving without touching it writes nothing */
  open_fresh();
  g_game_speed = rset_time_scale(RSET_SPEED_TURBO);
  {
    const settings_args a = {on_exit_cb, NULL};
    settings_screen_open(&a);
  }
  draw(1);
  CHECK(VALUE_IS(0, "settings:gameSpeedTurbo"), "the speed in force is shown: %s", value_of_row(0));
  press(BTN_CANCEL);
  CHECK(file_of("settings")->writes == 0 && file_of("options")->writes == 0, "nothing written");

  /* ---- opened with other options in force (from the card at boot): those are shown, and leaving without a change writes nothing */
  open_fresh();
  {
    gset_values g;
    gset_defaults(&g);
    g.battle_style = GSET_BATTLE_SET;
    g.hp_bar_speed = GSET_BAR_FASTER;
    g.exp_speed = GSET_BAR_SKIP;
    g.move_anims = false;
    g.master = 0;
    g.music = 3;
    g.sound = 7;
    gset_set(&g);
    const settings_args a = {on_exit_cb, NULL};
    settings_screen_open(&a);
    draw(1);
    CHECK(VALUE_IS(1, "settings:set") && VALUE_IS(2, "settings:faster") && VALUE_IS(3, "settings:skip") && VALUE_IS(4, "settings:off") && VALUE_IS(5, "settings:mute") &&
          VALUE_IS(6, "30") && VALUE_IS(7, "70"), "the options in force are shown: %s %s %s %s %s %s %s", value_of_row(1), value_of_row(2), value_of_row(3), value_of_row(4),
          value_of_row(5), value_of_row(6), value_of_row(7));
    press(BTN_CANCEL);
    CHECK(file_of("options")->writes == 0, "nothing changed: nothing written");
  }

  /* ---- a tap is the cursor on the row and A; outside the rows nothing */
  open_fresh();
  draw(1);
  {
    const drawn_t* hp = find(LABELS[2]);
    const float y_tap = hp->y + 240 + 14;   /* physical y: UI_BOTTOM_UI y + 240; near the foot of the row */
    CHECK(g_screen->touch(g_screen, 160, y_tap), "a tap on HP Bar Speed");
    CHECK(gset_get()->hp_bar_speed == GSET_BAR_FAST, "it stepped the row on");
    draw(1);
    CHECK(near(g_cursor_y, find(LABELS[2])->y + 8), "and the cursor is on it");
    CHECK(!g_screen->touch(g_screen, 5, y_tap) && !g_screen->touch(g_screen, 315, y_tap), "left and right of the window: nothing");
    const drawn_t* first = find(LABELS[0]);
    CHECK(!g_screen->touch(g_screen, 160, first->y + 240 - 12), "above the rows: nothing");
    const drawn_t* last = find(LABELS[7]);
    CHECK(!g_screen->touch(g_screen, 160, last->y + 240 + 18), "below the rows: nothing");
    CHECK(g_screen->touch(g_screen, 160, last->y + 240 + 2) && gset_get()->sound == 0, "the last row: A wraps 100 to Mute");
  }

  /* ---- input that is not the screen's */
  open_fresh();
  CHECK(!press(BTN_MENU) && !press(BTN_STATS), "other buttons are not taken");

  printf("settings_screen_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

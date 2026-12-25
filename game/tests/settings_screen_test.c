/* settings_screen_test: the Settings screen (source/settings_screen.c) over the real game_settings.c and run_settings.c, a fake card (save_read/save_write
 * keep the files in memory) and a fake drawing layer.
 *
 *   make settings_screen_test && build/settings_screen_test
 *
 * Checks: the twelve rows and their values in the order of upstream's menu (Type Icons, the port's own, after Move Animations; Window Type after it); Up / Down wrap; Left / Right step a value and stay at the ends, A steps on and wraps;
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

/* the window hook: the styles it was told */
static int n_window_hook, g_window_told = -1;
static void window_hook(int style) { n_window_hook++; g_window_told = style; }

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

enum { R_SPEED, R_STYLE, R_HP, R_EXP, R_ANIMS, R_TYPES, R_FUSION, R_SPRITES, R_WINDOW, R_AUDIO, R_MASTER, R_MUSIC, R_SOUND, R_UNINT, R_EGG, N_ROWS };
#define VIS 12   /* the rows shown at once; the list scrolls with the cursor */
static const char* const LABELS[N_ROWS] = {"settings:gameSpeed", "settings:battleStyle", "settings:hpBarSpeed", "settings:expGainsSpeed", "settings:moveAnimations",
                                           "settings:typeIcons", "settings:fusionSprites", "settings:spriteSet", "settings:windowType", "settings:enableAudio", "settings:masterVolume", "settings:bgmVolume", "settings:seVolume", "settings:uninterruptedBiomeBgm", "settings:eggSkip"};

/* the value text row `i` shows: the one drawn on the same line as its label, to the right */
static const char* value_of_row(int i) {
  const drawn_t* l = find(LABELS[i]);
  if (!l && i < N_ROWS) {
    /* a row off the visible 12 (the list scrolls): move the cursor down until it is shown, read it, and put the cursor and the drawing back */
    int moved = 0;
    while (!find(LABELS[i]) && moved < N_ROWS) {
      g_screen->input(g_screen, BTN_DOWN);
      moved++;
      draw(1);
    }
    static char keep[64];
    const drawn_t* got = find(LABELS[i]);
    const char* v = NULL;
    if (got) {
      for (int k = 0; k < n_drawn; k++)
        if (g_drawn[k].origin_x == 1 && near(g_drawn[k].y, got->y)) { snprintf(keep, sizeof keep, "%s", g_drawn[k].text); v = keep; }
    }
    for (int k = 0; k < moved; k++) g_screen->input(g_screen, BTN_UP);
    draw(1);
    return v;
  }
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
  gset_set_window_hook(window_hook);
  gset_set(&d);
  n_window_hook = 0;
  g_window_told = -1;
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
  for (int i = 0; i < VIS; i++) CHECK(find(LABELS[i]) != NULL, "label %d (%s) drawn", i, LABELS[i]);
  for (int i = VIS; i < N_ROWS; i++) CHECK(find(LABELS[i]) == NULL, "row %d (%s) is below the visible twelve until the cursor gets there", i, LABELS[i]);
  CHECK(VALUE_IS(R_SPEED, "settings:gameSpeedNormal") && VALUE_IS(R_STYLE, "settings:switch") && VALUE_IS(R_HP, "settings:normal") && VALUE_IS(R_EXP, "settings:normal") &&
        VALUE_IS(R_ANIMS, "settings:on") && VALUE_IS(R_TYPES, "settings:on") && VALUE_IS(R_WINDOW, "5") && VALUE_IS(R_AUDIO, "settings:on") && VALUE_IS(R_MASTER, "100") &&
        VALUE_IS(R_MUSIC, "100") && VALUE_IS(R_SOUND, "100") && VALUE_IS(R_UNINT, "settings:off"),
        "defaults: %s %s %s %s %s %s %s %s %s %s %s %s", value_of_row(0), value_of_row(1), value_of_row(2), value_of_row(3), value_of_row(4), value_of_row(5), value_of_row(6),
        value_of_row(7), value_of_row(8), value_of_row(9), value_of_row(10), value_of_row(11));
  CHECK(n_win == 2 && n_cursor == 1 && n_phys_rect == 1, "a window for the rows, the strip, one cursor (%d, %d)", n_win, n_cursor);
  CHECK(find("How fast animations and text play.") != NULL, "the first row's help is in the strip");
  {
    const drawn_t* a = find(LABELS[0]);
    const drawn_t* b = find(LABELS[VIS - 1]);
    CHECK(a && b && near(b->y - a->y, (VIS - 1) * 14.0f), "rows are 14 px apart (%.1f)", b ? b->y - a->y : -1.0f);
    /* twelve rows are shown at a time and must fit: the window is wholly on the screen (physical y = ui y + 240, so >= 0) and above the message strip (which starts at -48) */
    CHECK(n_win == 2 && g_win[0].y + 240 >= 0 && g_win[0].y + g_win[0].h <= -48 && g_win[0].screen == 1, "the rows' window is on the screen: y %.1f, bottom %.1f", g_win[0].y + 240, g_win[0].y + g_win[0].h);
    CHECK(a->y >= g_win[0].y && b->y + 14 <= g_win[0].y + g_win[0].h, "and holds every row (first %.1f, last %.1f in %.1f..%.1f)", a->y, b->y, g_win[0].y, g_win[0].y + g_win[0].h);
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
  CHECK(near(g_cursor_y, find(LABELS[N_ROWS - 1])->y + 8) && find("Two or more eggs ready together: Never plays each hatch, Ask offers the Egg Summary, Always goes straight to it.") != NULL, "Up from the first row goes to the last");
  CHECK(press(BTN_DOWN), "Down is taken");
  CHECK(n_select == sel0 + 2, "and heard");
  draw(1);
  CHECK(near(g_cursor_y, find(LABELS[0])->y + 8), "Down from the last row goes to the first");
  for (int i = 1; i < N_ROWS; i++) {
    CHECK(press(BTN_DOWN), "down %d", i);
    draw(1);
    CHECK(near(g_cursor_y, find(LABELS[i])->y + 8), "row %d highlighted", i);
  }
  for (int i = 0; i < N_ROWS; i++) press(BTN_DOWN);   /* a full turn: back on the last row */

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

  /* ---- Type Icons (the row after Move Animations): On first; its own help line; nothing else moves */
  open_fresh();
  for (int i = 0; i < R_TYPES; i++) press(BTN_DOWN);
  draw(1);
  CHECK(gset_get()->type_icons && gset_type_icons() && VALUE_IS(R_TYPES, "settings:on") && find("Off: the info boxes do not show the Pokemon's types.") != NULL, "On at first, with its help line");
  press(BTN_RIGHT);
  draw(1);
  CHECK(!gset_get()->type_icons && !gset_type_icons() && VALUE_IS(R_TYPES, "settings:off"), "Right: Off, in force and drawn");
  CHECK(gset_get()->move_anims && gset_get()->audio && gset_get()->battle_style == GSET_BATTLE_SWITCH && gset_get()->master == 10, "and no other option moved");
  press(BTN_RIGHT);
  CHECK(!gset_get()->type_icons, "Right at Off stays");
  press(BTN_LEFT);
  CHECK(gset_get()->type_icons, "Left: On");
  press(BTN_ACTION);
  CHECK(!gset_get()->type_icons, "A: Off");
  press(BTN_ACTION);
  CHECK(gset_get()->type_icons, "A wraps back to On");
  press(BTN_ACTION);
  press(BTN_CANCEL);
  {
    gset_values back;
    CHECK(file_of("options")->writes == 1 && gset_load(&back) && !back.type_icons && back.move_anims && back.audio, "B writes it: type_icons off on the card, the rest as it was");
  }

  /* ---- Fusion Sprites (the row after Type Icons, 2026-12-23): On first; its own help line; nothing else moves; saved */
  open_fresh();
  for (int i = 0; i < R_FUSION; i++) press(BTN_DOWN);
  draw(1);
  CHECK(gset_get()->fusion_sprites && gset_fusion_sprites() && VALUE_IS(R_FUSION, "settings:on") && find("Off: fusions never use Infinite Fusion's own art, only the recolour.") != NULL, "On at first, with its help line");
  press(BTN_RIGHT);
  draw(1);
  CHECK(!gset_get()->fusion_sprites && !gset_fusion_sprites() && VALUE_IS(R_FUSION, "settings:off") && gset_get()->type_icons && gset_get()->move_anims, "Right: Off, in force, nothing else moved");
  press(BTN_ACTION);
  CHECK(gset_get()->fusion_sprites, "A wraps back to On");
  press(BTN_ACTION);
  press(BTN_CANCEL);
  {
    gset_values back;
    CHECK(file_of("options")->writes == 1 && gset_load(&back) && !back.fusion_sprites && back.type_icons && back.audio, "B writes it: fusion_sprites off on the card, the rest as it was");
  }

  /* ---- Sprite Set (the row after Fusion Sprites, lorenzo 2026-12-25): Consistent first (upstream's default); saved */
  open_fresh();
  for (int i = 0; i < R_SPRITES; i++) press(BTN_DOWN);
  draw(1);
  CHECK(!gset_get()->exp_sprites && !gset_exp_sprites() && VALUE_IS(R_SPRITES, "settings:consistent") && find("Experimental: Pokemon move where PokeRogue has animated art for them.") != NULL, "Consistent at first, with its help line");
  press(BTN_RIGHT);
  draw(1);
  CHECK(gset_get()->exp_sprites && gset_exp_sprites() && VALUE_IS(R_SPRITES, "settings:experimental") && gset_get()->fusion_sprites && gset_get()->type_icons, "Right: Experimental, in force, nothing else moved");
  press(BTN_ACTION);
  CHECK(!gset_get()->exp_sprites, "A wraps back to Consistent");
  press(BTN_ACTION);
  press(BTN_CANCEL);
  {
    gset_values back;
    CHECK(file_of("options")->writes == 1 && gset_load(&back) && back.exp_sprites && back.fusion_sprites && back.audio, "B writes it: exp_sprites on the card, the rest as it was");
  }

  /* ---- Window Type (the row after Type Icons): 1 .. 5, default 5; Left / Right stop at the ends, A wraps; each step is in force at once and told to the window hook */
  open_fresh();
  for (int i = 0; i < R_WINDOW; i++) press(BTN_DOWN);
  draw(1);
  CHECK(gset_get()->window_style == 5 && gset_window_style() == 5 && VALUE_IS(R_WINDOW, "5") && find("Window look: 1 red, 2 teal, 3 white, 4 yellow, 5 grey.") != NULL,
        "5 at first, with its help line (%s)", value_of_row(R_WINDOW));
  CHECK(near(g_cursor_y, find(LABELS[R_WINDOW])->y + 8), "the cursor is on the Window Type row");
  press(BTN_RIGHT);
  CHECK(gset_window_style() == 5 && n_window_hook == 0, "Right at 5 stays (no change, the hook not told)");
  static const char* const STYLE_TEXT[5] = {"1", "2", "3", "4", "5"};
  for (int want = 4; want >= 1; want--) {
    press(BTN_LEFT);
    draw(1);
    CHECK(gset_get()->window_style == want && gset_window_style() == want && g_window_told == want && VALUE_IS(R_WINDOW, STYLE_TEXT[want - 1]),
          "Left: %d in force, told to the window hook, drawn (%s)", want, value_of_row(R_WINDOW));
  }
  CHECK(n_window_hook == 4, "one hook call for each of the four steps (%d)", n_window_hook);
  press(BTN_LEFT);
  CHECK(gset_window_style() == 1 && n_window_hook == 4, "Left at 1 stays (no 0)");
  CHECK(gset_get()->move_anims && gset_get()->type_icons && gset_get()->audio && gset_get()->battle_style == GSET_BATTLE_SWITCH && gset_get()->master == 10 && gset_get()->hp_bar_speed == 0,
        "and no other option moved");
  press(BTN_ACTION);
  CHECK(gset_window_style() == 2 && g_window_told == 2, "A steps on");
  press(BTN_ACTION);
  press(BTN_ACTION);
  press(BTN_ACTION);
  CHECK(gset_window_style() == 5, "A to 5");
  press(BTN_ACTION);
  CHECK(gset_window_style() == 1 && g_window_told == 1, "A wraps from 5 to 1");
  for (int i = 0; i < 4; i++) press(BTN_RIGHT);
  CHECK(gset_window_style() == 5 && g_window_told == 5, "Right: up to 5");
  /* the other rows do not tell the window hook a different style */
  open_fresh();
  press(BTN_RIGHT);   /* Game Speed */
  press(BTN_DOWN);
  press(BTN_RIGHT);   /* Battle Style */
  CHECK(n_window_hook == 1 && g_window_told == 5 && gset_window_style() == 5, "another row's change tells the hook the style as it is, 5 (%d calls, told %d)", n_window_hook, g_window_told);
  /* a style chosen is written on B, with the rest as it was */
  open_fresh();
  for (int i = 0; i < R_WINDOW; i++) press(BTN_DOWN);
  press(BTN_LEFT);
  press(BTN_LEFT);   /* 3 */
  press(BTN_CANCEL);
  {
    gset_values back;
    CHECK(file_of("options")->writes == 1 && gset_load(&back) && back.window_style == 3 && back.type_icons && back.move_anims && back.audio && back.master == 10,
          "B writes it: window_style 3 on the card, the rest as it was");
  }
  /* back where it began is no change: nothing is written */
  open_fresh();
  for (int i = 0; i < R_WINDOW; i++) press(BTN_DOWN);
  press(BTN_LEFT);
  press(BTN_RIGHT);
  press(BTN_CANCEL);
  CHECK(file_of("options")->writes == 0, "5 -> 4 -> 5: nothing to write");

  /* ---- the volumes (rows R_MASTER..R_SOUND): Mute, 10 .. 100, in force at once, the hook told */
  for (int row = R_MASTER; row <= R_SOUND; row++) {
    open_fresh();
    for (int i = 0; i < row; i++) press(BTN_DOWN);
    const int* v = row == R_MASTER ? &gset_get()->master : row == R_MUSIC ? &gset_get()->music : &gset_get()->sound;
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
  for (int i = 0; i < R_MASTER; i++) press(BTN_DOWN);
  for (int i = 0; i < 5; i++) press(BTN_LEFT);   /* master 50 */
  press(BTN_DOWN);
  for (int i = 0; i < 6; i++) press(BTN_LEFT);   /* music 40 */
  press(BTN_DOWN);
  for (int i = 0; i < 8; i++) press(BTN_LEFT);   /* effects 20 */
  CHECK(near(g_music_gain, 0.2f) && near(g_sound_gain, 0.1f), "the hook has master x music 0.2 and master x effects 0.1 (%.3f, %.3f)", g_music_gain, g_sound_gain);
  CHECK(near(gset_music_gain(), 0.2f) && near(gset_sound_gain(), 0.1f), "and so do the getters");

  /* ---- Enable Audio (row 5): On first; Off silences both gains, On brings them back; in force at once */
  open_fresh();
  for (int i = 0; i < R_AUDIO; i++) press(BTN_DOWN);
  CHECK(gset_get()->audio && gset_audio_enabled() && near(g_music_gain, 1.0f) && near(g_sound_gain, 1.0f), "On at first: the gains are full");
  press(BTN_RIGHT);
  draw(1);
  CHECK(!gset_get()->audio && !gset_audio_enabled() && VALUE_IS(R_AUDIO, "settings:off"), "Right: Off, in force and drawn");
  CHECK(near(g_music_gain, 0.0f) && near(g_sound_gain, 0.0f) && near(gset_music_gain(), 0.0f) && near(gset_sound_gain(), 0.0f), "Off: both gains are 0, the hook told (%.2f, %.2f)", g_music_gain, g_sound_gain);
  CHECK(gset_get()->master == 10 && gset_get()->music == 10 && gset_get()->sound == 10, "the volumes themselves are not touched");
  press(BTN_RIGHT);
  CHECK(!gset_get()->audio, "Right at Off stays");
  press(BTN_LEFT);
  CHECK(gset_get()->audio && near(g_music_gain, 1.0f) && near(g_sound_gain, 1.0f), "Left: On, the gains are back");
  press(BTN_ACTION);
  CHECK(!gset_get()->audio, "A: Off");
  press(BTN_ACTION);
  CHECK(gset_get()->audio, "A wraps back to On");

  /* ---- Uninterrupted Music (row 9): Off first (upstream's default) */
  open_fresh();
  for (int i = 0; i < R_UNINT; i++) press(BTN_DOWN);
  CHECK(!gset_get()->uninterrupted_bgm && !gset_uninterrupted_bgm(), "Off at first");
  press(BTN_RIGHT);
  draw(1);
  CHECK(gset_get()->uninterrupted_bgm && gset_uninterrupted_bgm() && VALUE_IS(R_UNINT, "settings:on"), "Right: On, in force and drawn");
  press(BTN_RIGHT);
  CHECK(gset_get()->uninterrupted_bgm, "Right at On stays");
  press(BTN_LEFT);
  CHECK(!gset_get()->uninterrupted_bgm, "Left: Off");
  press(BTN_ACTION);
  CHECK(gset_get()->uninterrupted_bgm, "A: On");
  press(BTN_ACTION);
  CHECK(!gset_get()->uninterrupted_bgm, "A wraps back to Off");

  /* ---- Egg Skip (row 13): Ask first (upstream's default), Never and Always on either side of it */
  open_fresh();
  for (int i = 0; i < R_EGG; i++) press(BTN_DOWN);
  draw(1);
  CHECK(gset_get()->egg_skip == GSET_EGG_ASK && gset_egg_skip() == GSET_EGG_ASK && VALUE_IS(R_EGG, "settings:ask"), "Ask at first, drawn as Ask");
  press(BTN_LEFT);
  draw(1);
  CHECK(gset_egg_skip() == GSET_EGG_NEVER && VALUE_IS(R_EGG, "settings:never") && gset_get()->uninterrupted_bgm == false && gset_get()->battle_style == GSET_BATTLE_SWITCH, "Left: Never, in force and drawn, nothing else moved");
  const int sel_egg = n_select;
  CHECK(press(BTN_LEFT) && n_select == sel_egg && gset_egg_skip() == GSET_EGG_NEVER, "Left at Never stays (no change, no sound)");
  press(BTN_RIGHT);
  press(BTN_RIGHT);
  draw(1);
  CHECK(gset_egg_skip() == GSET_EGG_ALWAYS && VALUE_IS(R_EGG, "settings:always"), "Right twice: Always, in force and drawn");
  const int sel_always = n_select;
  CHECK(press(BTN_RIGHT) && n_select == sel_always && gset_egg_skip() == GSET_EGG_ALWAYS, "Right at Always stays (no change, no sound)");
  press(BTN_ACTION);
  CHECK(gset_egg_skip() == GSET_EGG_NEVER, "A wraps from Always to Never");
  press(BTN_ACTION);
  CHECK(gset_egg_skip() == GSET_EGG_ASK, "A: Ask");
  CHECK(g_files[0].writes == 0 && g_files[1].writes == 0, "no write while choosing");
  press(BTN_ACTION);   /* Always */
  press(BTN_CANCEL);
  {
    gset_values back;
    CHECK(gset_load(&back) && back.egg_skip == GSET_EGG_ALWAYS && file_of("options")->writes == 1, "B writes it: read back Always, options written once");
  }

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
  for (int i = R_STYLE; i < R_MASTER; i++) press(BTN_DOWN);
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

  /* ---- every row's change is a change: B writes "options" for every row but the first and "settings" (not "options") for the game speed */
  for (int row = 0; row < N_ROWS; row++) {
    open_fresh();
    for (int i = 0; i < row; i++) press(BTN_DOWN);
    press(row <= 1 || row == R_ANIMS || row == R_TYPES || row == R_FUSION || row == R_SPRITES || row == R_AUDIO || row == R_UNINT || row == R_EGG ? BTN_RIGHT : row <= 3 || row == R_WINDOW ? BTN_ACTION : BTN_LEFT);   /* the first value of the speed, battle style, animations, type icons, audio and uninterrupted rows is stepped off with Right, rows 2 and 3 and the window style (5 -> 1) with A, a volume is turned down */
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
    g.type_icons = false;
    g.exp_sprites = true;
    g.window_style = 2;
    g.audio = false;
    g.uninterrupted_bgm = true;
    g.egg_skip = GSET_EGG_NEVER;
    g.master = 0;
    g.music = 3;
    g.sound = 7;
    gset_set(&g);
    const settings_args a = {on_exit_cb, NULL};
    settings_screen_open(&a);
    draw(1);
    CHECK(VALUE_IS(R_SPRITES, "settings:experimental") && VALUE_IS(R_STYLE, "settings:set") && VALUE_IS(R_HP, "settings:faster") && VALUE_IS(R_EXP, "settings:skip") && VALUE_IS(R_ANIMS, "settings:off") && VALUE_IS(R_TYPES, "settings:off") && VALUE_IS(R_WINDOW, "2") &&
          VALUE_IS(R_AUDIO, "settings:off") && VALUE_IS(R_MASTER, "settings:mute") && VALUE_IS(R_MUSIC, "30") && VALUE_IS(R_SOUND, "70") && VALUE_IS(R_UNINT, "settings:on") && VALUE_IS(R_EGG, "settings:never"),
          "the options in force are shown: %s %s %s %s %s %s %s %s %s %s %s", value_of_row(1), value_of_row(2), value_of_row(3), value_of_row(4), value_of_row(5), value_of_row(6),
          value_of_row(7), value_of_row(8), value_of_row(9), value_of_row(10), value_of_row(11));
    press(BTN_CANCEL);
    CHECK(file_of("options")->writes == 0, "nothing changed: nothing written");
  }

  /* ---- a tap is the cursor on the row and A; outside the rows nothing */
  open_fresh();
  draw(1);
  {
    const drawn_t* hp = find(LABELS[2]);
    const float y_tap = hp->y + 240 + 13;   /* physical y: UI_BOTTOM_UI y + 240; near the foot of the row (rows are 14 px) */
    CHECK(g_screen->touch(g_screen, 160, y_tap), "a tap on HP Bar Speed");
    CHECK(gset_get()->hp_bar_speed == GSET_BAR_FAST, "it stepped the row on");
    draw(1);
    CHECK(near(g_cursor_y, find(LABELS[2])->y + 8), "and the cursor is on it");
    CHECK(!g_screen->touch(g_screen, 5, y_tap) && !g_screen->touch(g_screen, 315, y_tap), "left and right of the window: nothing");
    const drawn_t* first = find(LABELS[0]);
    CHECK(!g_screen->touch(g_screen, 160, first->y + 240 - 12), "above the rows: nothing");
    const drawn_t* last = find(LABELS[VIS - 1]);
    CHECK(!g_screen->touch(g_screen, 160, last->y + 240 + 18), "below the rows: nothing");
    /* the list is scrolled (Up from the first row is the last row): a tap lands on the row it is over, not on the row at the same place unscrolled */
    open_fresh();
    press(BTN_UP);
    draw(1);
    last = find(LABELS[N_ROWS - 1]);
    CHECK(last && find(LABELS[1]) == NULL && find(LABELS[2]) == NULL && find(LABELS[3]) != NULL, "scrolled: the first three rows are off, the last on");
    CHECK(g_screen->touch(g_screen, 160, last->y + 240 + 2) && gset_egg_skip() == GSET_EGG_ALWAYS, "the last row: A steps Egg Skip from Ask to Always");
    draw(1);
    const drawn_t* unint = find(LABELS[R_UNINT]);
    CHECK(unint && g_screen->touch(g_screen, 160, unint->y + 240 + 2) && gset_uninterrupted_bgm(), "the row above it: a tap there turns Uninterrupted Music On (the tap lands on the row it is over)");
  }

  /* ---- input that is not the screen's */
  open_fresh();
  CHECK(!press(BTN_MENU) && !press(BTN_STATS), "other buttons are not taken");

  printf("settings_screen_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

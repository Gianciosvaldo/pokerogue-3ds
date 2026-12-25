/* The Settings screen (see settings_screen.h). */
#include "settings_screen.h"

#include <stdio.h>
#include <string.h>

#include "game_settings.h"
#include "i18n.h"
#include "run_settings.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

#define ROW_H 14.0f /* twelve rows have to fit above the message strip (14 px is the font's own line height): 15 px rows would put the top of the window off the screen */
#define LIST_GAP 4.0f /* between the window and the message strip */
#define WIN_W 296.0f
#define VISIBLE 12 /* rows shown at once: more do not fit above the message strip, so the list scrolls with the cursor (15 rows with Fusion Sprites and Sprite Set) */

/* Window Type is upstream's own setting (uiWindowStyle, label settings:windowType, values "1".."5"): the port keeps the grey 5 as its default */
_Static_assert(GSET_WINDOW_STYLE_DEFAULT == GM_DEFAULT_WINDOW_STYLE, "the setting's default and the window layer's must be the same style");

typedef enum { ROW_SPEED, ROW_BATTLE_STYLE, ROW_HP, ROW_EXP, ROW_ANIMS, ROW_TYPES, ROW_FUSION, ROW_SPRITES, ROW_WINDOW, ROW_AUDIO, ROW_MASTER, ROW_MUSIC, ROW_SOUND, ROW_UNINTERRUPTED, ROW_EGG_SKIP, ROWS } row_id;

static struct {
  settings_args a;
  gset_values v, opened_v;
  int speed, opened_speed; /* RSET_SPEED_* */
  int cursor;
  int top; /* the first row shown */
} S;

/* keeps the cursor inside the VISIBLE rows */
static void scroll_to_cursor(void) {
  if (S.cursor < S.top) S.top = S.cursor;
  if (S.cursor >= S.top + VISIBLE) S.top = S.cursor - VISIBLE + 1;
}

/* how many values a row has, and the one it is on */
static int count_of(int row) {
  switch (row) {
    case ROW_SPEED: return RSET_SPEED_TURBO - RSET_SPEED_SLOW + 1;
    case ROW_BATTLE_STYLE: return 2;
    case ROW_EGG_SKIP: return GSET_EGG_ALWAYS + 1;   /* Never, Ask, Always: upstream's order */
    case ROW_HP:
    case ROW_EXP: return GSET_BAR_SKIP + 1;
    case ROW_ANIMS:
    case ROW_TYPES:
    case ROW_FUSION:
    case ROW_SPRITES:
    case ROW_AUDIO:
    case ROW_UNINTERRUPTED: return 2;
    case ROW_WINDOW: return GSET_WINDOW_STYLE_MAX - GSET_WINDOW_STYLE_MIN + 1;
    default: return GSET_VOLUME_MAX + 1;
  }
}

static int* int_of(int row) {
  switch (row) {
    case ROW_SPEED: return NULL;
    case ROW_BATTLE_STYLE: return &S.v.battle_style;
    case ROW_HP: return &S.v.hp_bar_speed;
    case ROW_EXP: return &S.v.exp_speed;
    case ROW_EGG_SKIP: return &S.v.egg_skip;
    case ROW_MASTER: return &S.v.master;
    case ROW_MUSIC: return &S.v.music;
    case ROW_SOUND: return &S.v.sound;
    default: return NULL;
  }
}

static int value_of(int row) {
  if (row == ROW_SPEED) return S.speed - RSET_SPEED_SLOW;
  if (row == ROW_ANIMS) return S.v.move_anims ? 0 : 1; /* On first, as upstream lists it */
  if (row == ROW_TYPES) return S.v.type_icons ? 0 : 1;
  if (row == ROW_FUSION) return S.v.fusion_sprites ? 0 : 1;
  if (row == ROW_SPRITES) return S.v.exp_sprites ? 1 : 0; /* Consistent first: upstream's default */
  if (row == ROW_WINDOW) return S.v.window_style - GSET_WINDOW_STYLE_MIN;
  if (row == ROW_AUDIO) return S.v.audio ? 0 : 1;
  if (row == ROW_UNINTERRUPTED) return S.v.uninterrupted_bgm ? 1 : 0; /* Off first: upstream's default */
  return *int_of(row);
}

static void set_value(int row, int idx) {
  if (row == ROW_SPEED) {
    S.speed = RSET_SPEED_SLOW + idx;
    ui_set_game_speed(rset_time_scale(S.speed));
    return;
  }
  if (row == ROW_ANIMS) S.v.move_anims = idx == 0;
  else if (row == ROW_TYPES) S.v.type_icons = idx == 0;
  else if (row == ROW_FUSION) S.v.fusion_sprites = idx == 0;
  else if (row == ROW_SPRITES) S.v.exp_sprites = idx == 1;
  else if (row == ROW_WINDOW) S.v.window_style = GSET_WINDOW_STYLE_MIN + idx;
  else if (row == ROW_AUDIO) S.v.audio = idx == 0;
  else if (row == ROW_UNINTERRUPTED) S.v.uninterrupted_bgm = idx == 1;
  else *int_of(row) = idx;
  gset_set(&S.v);
}

/* dir +1 / -1: the ends stay. wrap: A, which goes on past the last value to the first */
static bool step(int row, int dir, bool wrap) {
  const int n = count_of(row), cur = value_of(row);
  int next = cur + dir;
  if (next < 0 || next >= n) {
    if (!wrap) return false;
    next = (next + n) % n;
  }
  set_value(row, next);
  return true;
}

static bool same_values(const gset_values* a, const gset_values* b) {
  if (a->window_style != b->window_style) return false;
  if (a->egg_skip != b->egg_skip) return false;
  if (a->exp_sprites != b->exp_sprites) return false;
  return a->battle_style == b->battle_style && a->hp_bar_speed == b->hp_bar_speed && a->exp_speed == b->exp_speed && a->move_anims == b->move_anims && a->type_icons == b->type_icons && a->fusion_sprites == b->fusion_sprites &&
         a->audio == b->audio && a->uninterrupted_bgm == b->uninterrupted_bgm && a->master == b->master && a->music == b->music && a->sound == b->sound;
}

static bool ss_input(ui_screen* s, ui_button b) {
  (void)s;
  switch (b) {
    case BTN_UP:
      S.cursor = (S.cursor + ROWS - 1) % ROWS;
      scroll_to_cursor();
      ui_play_select();
      return true;
    case BTN_DOWN:
      S.cursor = (S.cursor + 1) % ROWS;
      scroll_to_cursor();
      ui_play_select();
      return true;
    case BTN_LEFT:
    case BTN_RIGHT:
      if (step(S.cursor, b == BTN_RIGHT ? 1 : -1, false)) ui_play_select(); /* after the change: the effects volume is heard at its new level */
      return true;
    case BTN_ACTION:
      step(S.cursor, 1, true);
      ui_play_select();
      return true;
    case BTN_CANCEL: {
      ui_play_select();
      /* only what changed is written: the card is slow, and a file that could not be read stays as it is when nothing was touched */
      if (!same_values(&S.v, &S.opened_v)) gset_save(&S.v);
      if (S.speed != S.opened_speed) {
        rset_values r = rset_load();
        r.speed = S.speed;
        rset_save(&r); /* a card that refuses only loses the remembered speed */
      }
      const settings_args a = S.a;
      ui_pop();
      if (a.on_exit) a.on_exit(a.arg);
      return true;
    }
    default:
      return false;
  }
}

static const char* const ROW_KEYS[ROWS] = {"settings:gameSpeed", "settings:battleStyle", "settings:hpBarSpeed", "settings:expGainsSpeed",
                                           "settings:moveAnimations", "settings:typeIcons", "settings:fusionSprites", "settings:spriteSet", "settings:windowType", "settings:enableAudio", "settings:masterVolume", "settings:bgmVolume", "settings:seVolume",
                                           "settings:uninterruptedBiomeBgm", "settings:eggSkip"};
static const char* const BAR_KEYS[4] = {"settings:normal", "settings:fast", "settings:faster", "settings:skip"};

static void value_text(int row, char* out, int n) {
  const int v = value_of(row);
  switch (row) {
    case ROW_SPEED: i18n_t(out, n, rset_speed_key(RSET_SPEED_SLOW + v), NULL); break;
    case ROW_BATTLE_STYLE: i18n_t(out, n, v == GSET_BATTLE_SWITCH ? "settings:switch" : "settings:set", NULL); break;
    case ROW_HP:
    case ROW_EXP: i18n_t(out, n, BAR_KEYS[v], NULL); break;
    case ROW_ANIMS:
    case ROW_TYPES:
    case ROW_FUSION:
    case ROW_AUDIO: i18n_t(out, n, v == 0 ? "settings:on" : "settings:off", NULL); break;
    case ROW_SPRITES: i18n_t(out, n, v == 0 ? "settings:consistent" : "settings:experimental", NULL); break;
    case ROW_UNINTERRUPTED: i18n_t(out, n, v == 0 ? "settings:off" : "settings:on", NULL); break;
    case ROW_EGG_SKIP: i18n_t(out, n, v == GSET_EGG_NEVER ? "settings:never" : v == GSET_EGG_ASK ? "settings:ask" : "settings:always", NULL); break;
    case ROW_WINDOW: snprintf(out, (size_t)n, "%d", GSET_WINDOW_STYLE_MIN + v); break;
    default:
      if (v == 0) i18n_t(out, n, "settings:mute", NULL);
      else snprintf(out, (size_t)n, "%d", v * 10);
  }
}

/* what the highlighted row does, in the message strip (this port's own words: upstream's menu has no descriptions) */
static const char* const HELP[ROWS] = {
    "How fast animations and text play.",
    "Switch: asked whether to switch before a wild battle. Set: not asked.",
    "How fast the HP bar moves. Skip: it jumps.",
    "How fast the EXP bar fills. Skip: it jumps.",
    "Off: a move's animation is not played.",
    "Off: the info boxes do not show the Pokemon's types.",
    "Off: fusions never use Infinite Fusion's own art, only the recolour.",
    "Experimental: Pokemon move where PokeRogue has animated art for them.",
    "Window look: 1 red, 2 teal, 3 white, 4 yellow, 5 grey.",
    "Off: no music and no sound effects.",
    "The volume of everything.",
    "The volume of the music.",
    "The volume of the sound effects.",
    "On: during a run the music stays the biome's, whatever the battle.",
    "Two or more eggs ready together: Never plays each hatch, Ask offers the Egg Summary, Always goes straight to it.",
};

static void ss_draw(ui_screen* s, rr_screen which) {
  (void)s;
  if (which != RR_BOTTOM) return;
  if (ui_space(UI_PHYS_BOTTOM)) rr_rect(0, 0, 320, 240, RR_RGBA(0x10, 0x10, 0x18, 255));
  if (!ui_space(UI_BOTTOM_UI)) return;
  const float w = WIN_W, h = 16 + VISIBLE * ROW_H, x = 160 - w / 2, y = -48 - h - LIST_GAP;
  ui_window(x, y, w, h, WIN_NORMAL);
  text_opts right = text_defaults();
  right.origin_x = 1;
  for (int i = S.top; i < S.top + VISIBLE; i++) {
    char label[48], value[48];
    i18n_t(label, sizeof label, ROW_KEYS[i], NULL);
    value_text(i, value, sizeof value);
    const float ry = y + 8 + (i - S.top) * ROW_H;
    text_draw(TS_WINDOW, x + 18, ry, label, NULL);
    text_draw(TS_WINDOW, x + w - 10, ry, value, &right);
  }
  ui_cursor(x + 12, y + 8 + (S.cursor - S.top) * ROW_H + 8);
  ui_window(0, -48, 320, 48, WIN_NORMAL);
  text_opts help = text_defaults();
  help.wrap_w = 296;
  text_draw(TS_WINDOW, 12, -39, HELP[S.cursor], &help);
}

/* A tap on a row is the cursor on it and A */
static bool ss_touch(ui_screen* s, float x, float y) {
  const float w = WIN_W, h = 16 + VISIBLE * ROW_H, left = 160 - w / 2, top = -48 - h - LIST_GAP, uy = ui_bottom_ui_y(y);
  if (x < left || x >= left + w || uy < top + 8 || uy >= top + 8 + VISIBLE * ROW_H) return false;
  S.cursor = S.top + (int)((uy - top - 8) / ROW_H);
  return ss_input(s, BTN_ACTION);
}

static ui_screen g_screen = {"settings", UI_OVERLAY, NULL, NULL, NULL, ss_input, NULL, ss_draw, NULL, ss_touch};

void settings_screen_open(const settings_args* a) {
  memset(&S, 0, sizeof S);
  S.a = *a;
  S.v = *gset_get();
  S.opened_v = S.v;
  S.speed = S.opened_speed = rset_speed_from_scale(ui_game_speed());
  ui_push(&g_screen);
}

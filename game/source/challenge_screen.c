/* Challenge Mode's challenge screen (see challenge_select.h). Laid out like the run settings screen: a window of rows on the bottom screen,
 * the highlighted challenge's description in the message strip. */
#include <stdio.h>
#include <string.h>

#include "challenge_select.h"
#include "i18n.h"
#include "screen_clip.h"
#include "title_screen.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

/* the window: the title, the rows shown, Start. Rows are 16 px while that fits above the description strip (168 px of rows), 15 px when
 * a full window of CHM_VISIBLE challenges is shown */
static float row_h(int rows) { return rows * 16 <= 168 ? 16.0f : 15.0f; }
#define BACK_W 66.0f /* from the window's right edge: the "B: back" on the Start row and its margin */

extern const char* const menu_type_frames[];   /* PokemonType[t].toLowerCase(): the types atlas' frames (menus/menus_names.c) */

static struct {
  chsel_args a;
  chm_model m;
  chs_desc desc;
} C;

static void cs_update(ui_screen* s, float dt) {
  (void)s;
  C.desc.ms += dt;
}

static bool cs_input(ui_screen* s, ui_button b) {
  (void)s;
  switch (b) {
    case BTN_UP:
    case BTN_DOWN:
      chm_move(&C.m, b == BTN_DOWN ? 1 : -1);
      ui_play_select();
      return true;
    case BTN_LEFT:
    case BTN_RIGHT:
      if (chm_change(&C.m, b == BTN_RIGHT ? 1 : -1)) ui_play_select();
      return true;
    case BTN_MENU:   /* START: the screen's own "Start" (A starts from any row too) */
    case BTN_ACTION: {
      if (!chm_can_start(&C.m)) {   /* "None Selected" */
        ui_play_error();
        return true;
      }
      ui_play_select();
      const chsel_args a = C.a;
      const gc_challenge_set v = C.m.v;
      ui_pop();
      if (a.on_start) a.on_start(&v, a.arg);
      return true;
    }
    case BTN_CANCEL: {
      ui_play_select();
      const chsel_args a = C.a;
      ui_pop();
      if (a.on_back) a.on_back(a.arg);
      return true;
    }
    default:
      return false;
  }
}

/* ---- the look (challenge_select.h) ---- */
#define WIN_W 240.0f
#define WIN_X (160 - WIN_W / 2)
static float win_h(int vis) { return 16 + (vis + 2) * row_h(vis + 2); } /* the title, the rows shown, Start */
static float win_y(int vis) { return -48 - win_h(vis) - 8; }
static float line_y(int vis, int line) { return win_y(vis) + 8 + line * row_h(vis + 2); }

bool chs_draw_ground(int which) {
  if (which != RR_BOTTOM) {
    title_backdrop_draw(); /* over the slot list's preview of a save, which has nothing to do with a new challenge */
    return false;
  }
  if (ui_space(UI_PHYS_BOTTOM)) rr_rect(0, 0, 320, 240, RR_RGBA(0x10, 0x10, 0x18, 255));
  return ui_space(UI_BOTTOM_UI);
}

void chs_draw_window(const char* title, int vis) {
  ui_window(WIN_X, win_y(vis), WIN_W, win_h(vis), WIN_NORMAL);
  text_draw(TS_WINDOW, WIN_X + 18, line_y(vis, 0), title, NULL);
}

float chs_value_x(void) { return WIN_X + WIN_W - 10; }

void chs_draw_row(int vis, int i, const char* name, const char* value, float* ry) {
  const float y = line_y(vis, i + 1);
  text_opts right = text_defaults();
  right.origin_x = 1;
  text_draw(TS_WINDOW, WIN_X + 18, y, name, NULL);
  if (value) text_draw(TS_WINDOW, chs_value_x(), y, value, &right);
  if (ry) *ry = y;
}

void chs_draw_footer(int vis, const char* label, int shown_row) {
  text_opts right = text_defaults();
  right.origin_x = 1;
  text_draw(TS_WINDOW, WIN_X + 18, line_y(vis, vis + 1), label, NULL);
  text_draw(TS_WINDOW, chs_value_x(), line_y(vis, vis + 1), "B: back", &right); /* the port's own hint: a tap on it is B */
  ui_cursor(WIN_X + 12, line_y(vis, shown_row + 1) + 8);                       /* on the rows: the Start label is not a row of the cursor */
}

void chs_draw_desc(chs_desc* d, const char* key, const char* text) {
  ui_window(0, -48, 320, 48, WIN_NORMAL);
  if (strcmp(key, d->key)) {
    snprintf(d->key, sizeof d->key, "%s", key);
    d->ms = 0;
  }
  text_opts help = text_defaults();
  help.wrap_w = 296;
  /* a description taller than the strip (Limited Support's "Both") scrolls up and back inside it, as updateDescriptionScroll does; the
   * strip's inside is canvas -44..-4 (physical 196..236) */
  const float overflow = text_height(TS_WINDOW, text, &help) - 35;
  clip_rect(6, 196, 308, 40);
  ui_space(UI_BOTTOM_UI); /* the clip is set from the screen's own corner: without this the text is drawn above the top edge */
  text_draw(TS_WINDOW, 12, -39 - chm_desc_scroll(overflow, d->ms), text, &help);
  clip_off();
}

int chs_tap(int vis, float x, float y) {
  const int rows = vis + 2;
  const float uy = ui_bottom_ui_y(y), top = win_y(vis);
  if (x < WIN_X || x >= WIN_X + WIN_W || uy < line_y(vis, 1) || uy >= top + 8 + rows * row_h(rows)) return CHS_TAP_NONE;
  const int row = (int)((uy - top - 8) / row_h(rows)) - 1;
  if (row >= vis) return x >= WIN_X + WIN_W - BACK_W ? CHS_TAP_BACK : CHS_TAP_START;
  return row;
}

static void cs_draw(ui_screen* s, rr_screen which) {
  (void)s;
  if (!chs_draw_ground(which)) return;
  const int vis = chm_visible(&C.m);
  char text[160], key[64];
  i18n_t(text, sizeof text, "challenges:title", NULL);
  chs_draw_window(text, vis);
  for (int i = 0; i < vis; i++) {
    const int id = C.m.rows[C.m.scroll + i];
    char name[96];
    snprintf(key, sizeof key, "challenges:%s.name", chm_key(id));
    i18n_t(name, sizeof name, key, NULL);
    if (id == CHALLENGES_SINGLE_TYPE) {
      /* SingleTypeChallenge.getValue is PokemonType[value - 1].toLowerCase(), shown as that frame of the types atlas (monoTypeValue);
       * value 0 is PokemonType.UNKNOWN */
      const int v = C.m.v.value[id];
      float ry;
      chs_draw_row(vis, i, name, NULL, &ry);
      img_draw("images/types", v > 0 ? menu_type_frames[v - 1] : "unknown", chs_value_x(), ry + 1, 1, 0);
      continue;
    }
    if (id == CHALLENGES_SINGLE_GENERATION) {
      /* SingleGenerationChallenge.getValue: settings:off at 0, else starterSelectUiHandler:gen<value> */
      const int v = C.m.v.value[id];
      if (v > 0) snprintf(key, sizeof key, "starterSelectUiHandler:gen%d", v);
      else snprintf(key, sizeof key, "settings:off");
    } else {
      snprintf(key, sizeof key, "challenges:%s.value.%d", chm_key(id), (int)C.m.v.value[id]);
    }
    i18n_t(text, sizeof text, key, NULL);
    chs_draw_row(vis, i, name, text, NULL);
  }
  /* Start, or None Selected (dim) until a challenge has a value */
  i18n_t(text, sizeof text, chm_can_start(&C.m) ? "common:start" : "challenges:noneSelected", NULL);
  chs_draw_footer(vis, text, C.m.cursor - C.m.scroll);
  /* what the highlighted challenge does at its value */
  const int id = chm_current(&C.m);
  if (id == CHALLENGES_SINGLE_TYPE) {
    /* SingleTypeChallenge.getDescription: descDefault at 0, else desc with the type's name (upstream also colours it: not here) */
    const int v = C.m.v.value[id];
    snprintf(key, sizeof key, v > 0 ? "challenges:singleType.desc" : "challenges:singleType.descDefault");
    if (v > 0) i18n_t(text, sizeof text, key, "type", i18n_type_name(v - 1), NULL);
    else i18n_t(text, sizeof text, key, NULL);
  } else if (id == CHALLENGES_SINGLE_GENERATION) {
    /* SingleGenerationChallenge.getDescription: descDefault at 0, else desc with gen = challenges:singleGeneration.gen.<value> */
    const int v = C.m.v.value[id];
    if (v > 0) {
      char gen[64], gen_key[64];
      snprintf(gen_key, sizeof gen_key, "challenges:singleGeneration.gen.%d", v);
      i18n_t(gen, sizeof gen, gen_key, NULL);
      snprintf(key, sizeof key, "challenges:singleGeneration.desc");
      i18n_t(text, sizeof text, key, "gen", gen, NULL);
      snprintf(key, sizeof key, "challenges:singleGeneration.desc.%d", v);   /* the description's identity: a new value restarts its scroll */
    } else {
      snprintf(key, sizeof key, "challenges:singleGeneration.descDefault");
      i18n_t(text, sizeof text, key, NULL);
    }
  } else if (id >= 0) {
    /* getDescription: desc.<value>, or the one desc of a challenge that has a single text (Inverse Battle, Flip Stat) */
    snprintf(key, sizeof key, "challenges:%s.desc.%d", chm_key(id), (int)C.m.v.value[id]);
    if (!i18n_exists(key)) snprintf(key, sizeof key, "challenges:%s.desc", chm_key(id));
    i18n_t(text, sizeof text, key, NULL);
  } else {
    key[0] = text[0] = 0;
  }
  chs_draw_desc(&C.desc, key, text);
}

/* A tap on a challenge's row puts the cursor on it and steps its value; a tap on Start starts */
static bool cs_touch(ui_screen* s, float x, float y) {
  const int row = chs_tap(chm_visible(&C.m), x, y);
  if (row == CHS_TAP_NONE) return false;
  if (row < 0) return cs_input(s, row == CHS_TAP_BACK ? BTN_CANCEL : BTN_ACTION);
  C.m.cursor = C.m.scroll + row;
  chm_step(&C.m);
  ui_play_select();
  return true;
}

static ui_screen g_screen = {"challenge-select", UI_OVERLAY, NULL, NULL, NULL, cs_input, cs_update, cs_draw, NULL, cs_touch};

void chsel_open(const chsel_args* a) {
  memset(&C, 0, sizeof C);
  C.a = *a;
  chm_init(&C.m, &a->values);
  ui_push(&g_screen);
}

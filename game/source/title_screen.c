/* The title screen (see title_screen.h). */
#include "title_screen.h"

#include <stdio.h>
#include <string.h>

#include "bgm.h"
#include "events_host.h"
#include "events_view.h"
#include "field_border.h"
#include "gm_enum_names.h"
#include "i18n.h"
#include "title_fusion.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

#define TITLE_MAX 16 /* entries: Continue and fifteen more (the list scrolls from the eleventh) */

static struct {
  title_args args;
  optlist list;
  char labels[TITLE_MAX][48];
  const char* label_ptrs[TITLE_MAX];
  title_choice choice[TITLE_MAX];
  char biome[48];
  int ev_sel; /* the picked event's place in custom-core's table, -1 = none picked (the first row) */
  bool ev_focus; /* the d-pad is on the events list, not on the option list */
  bool ev_open;  /* the picked event's window is up on the top screen */
} T;

/* ---- the timed events (custom-core's cc/tevents.h, through events_view.h) ----
 * The bottom screen lists every event in three groups (ON NOW, COMING UP, LATER), one 8 px line each, in a window left of the option list.
 * Controls (lorenzo 2026-12-28): Left goes from the option list to the events, Up / Down step through them, A shows the picked one's window at the
 * bottom of the top screen (A or B takes it away), Right goes back to the option list. A tap on a row picks it and shows its window; a second tap
 * takes the window away. Without that, nothing of the events is on the top screen. Text is only ever Emerald at 16 px (names, headings) or the
 * pixel font at 8 px (everything else): Emerald at 9 to 12 px smears on the console. */
#define EV_GREEN RR_RGBA(0x98, 0xe8, 0x98, 255)
#define EV_BLUE RR_RGBA(0x88, 0xc8, 0xf0, 255)
#define EV_GREY RR_RGBA(0xb0, 0xb0, 0xb0, 255)
#define EV_PANEL_X 4
#define EV_PANEL_TOP (-236)
#define EV_PANEL_H 232
#define EV_GAP 6      /* between the panel and the option list's window */
#define EV_PAD 12     /* the panel's text inset, from its edge */
#define EV_HEAD_H 32  /* the header and its rule, above the rows */
#define EV_FOOT_H 18  /* the hint line under the rows */

static ev_view EVV; /* ~5 KB: not on the 3DS's small stack */

static float ev_panel_w(void) { return T.list.x - T.list.w - EV_GAP - EV_PANEL_X; }
static int ev_rows_avail(void) { return EV_PANEL_H - EV_HEAD_H - EV_FOOT_H; }

/* Cuts s so that it fits `w` px in `style`, with ".." at the end (just ".." when not even one character fits). */
static void fit_to(char* s, size_t cap, text_style style, float w) {
  if (text_width(style, s, NULL) <= w) return;
  size_t len = strlen(s);
  if (len > cap - 3) len = cap - 3;
  while (len > 0) {
    len--;
    while (len > 0 && ((unsigned char)s[len] & 0xC0) == 0x80) len--; /* not in the middle of a UTF-8 character */
    char t[96];
    snprintf(t, sizeof t, "%.*s..", (int)len, s);
    if (text_width(style, t, NULL) <= w) {
      snprintf(s, cap, "%s", t);
      return;
    }
  }
  snprintf(s, cap, "..");
}

static void ev_text(text_style st, float x, float y, const char* s, rr_color color, float origin_x) {
  text_opts o = text_defaults();
  o.origin_x = origin_x;
  if (color) o.color = color;
  text_draw(st, x, y, s, &o);
}

/* The same, cut to `w` px when it is wider. */
static void ev_text_fit(text_style st, float x, float y, const char* s, rr_color color, float origin_x, float w) {
  char t[96];
  snprintf(t, sizeof t, "%s", s);
  fit_to(t, sizeof t, st, w);
  ev_text(st, x, y, t, color, origin_x);
}

static rr_color ev_group_color(ev_group g) { return g == EV_ON ? EV_GREEN : g == EV_NEXT ? EV_BLUE : EV_GREY; }

/* The picked event's place in the view (the one that was picked, else the first). */
static int ev_sel_pos(const ev_view* v) { return ev_find(v, T.ev_sel); }

/* The EVENTS window of the bottom screen (UI_BOTTOM_UI: y runs -240 at the top of the screen to 0 at its bottom), beside the option list. */
static void ev_draw_panel(const ev_view* v) {
  const float x = EV_PANEL_X, w = ev_panel_w(), top = EV_PANEL_TOP;
  const float left = x + EV_PAD, right = x + w - EV_PAD;
  ui_window(x, top, w, EV_PANEL_H, WIN_NORMAL);
  ev_text(TS_SUMMARY_GOLD, left, top + 7, "EVENTS", 0, 0);
  if (!v->ok) {
    ev_text_fit(TS_INSTRUCTIONS_TEXT, left, top + EV_HEAD_H + 4, "The console clock cannot be read.", EV_GREY, 0, right - left);
    return;
  }
  char count[24];
  snprintf(count, sizeof count, "%d on now", v->count[EV_ON]);
  ev_text(TS_INSTRUCTIONS_TEXT, right, top + 13, count, EV_GREEN, 1.0f);
  rr_rect(x + 8, top + 26, w - 16, 1, RR_RGBA(0xf8, 0xf8, 0xf8, 64));
  const int sel = ev_sel_pos(v);
  ev_panel p;
  ev_panel_layout(v, ev_rows_avail(), sel, &p);
  const float y0 = top + EV_HEAD_H;
  for (int i = 0; i < p.n; i++) {
    const ev_slot* s = &p.s[i];
    const float y = y0 + (float)s->y;
    if (s->label) {
      static const char* const LABEL[EV_GROUPS] = {"ON NOW", "COMING UP", "LATER"};
      ev_text(TS_INSTRUCTIONS_TEXT, left, y + 1, LABEL[s->group], ev_group_color(s->group), 0);
      continue;
    }
    const ev_row* r = &v->rows[s->flat];
    if (T.ev_focus && s->flat == sel) rr_rect(x + 8, y - 1, w - 16, EV_ROW_H, RR_RGBA(0xf8, 0xf8, 0xf8, 40));
    char when[40], name[EV_NAME + 8];
    ev_when(r, when, sizeof when);
    const float tw = text_width(TS_INSTRUCTIONS_TEXT, when, NULL);
    snprintf(name, sizeof name, "%s", r->name);
    fit_to(name, sizeof name, TS_INSTRUCTIONS_TEXT, right - left - tw - 8);
    ev_text(TS_INSTRUCTIONS_TEXT, left, y + 1, name, r->group == EV_LATER ? EV_GREY : 0, 0);
    ev_text(TS_INSTRUCTIONS_TEXT, right, y + 1, when, ev_group_color(r->group), 1.0f);
  }
  const float fy = top + EV_PANEL_H - EV_FOOT_H + 2;
  float hint_w = right - left;
  if (p.more_above || p.more_below) {
    char more[32];
    snprintf(more, sizeof more, "%s%d more", p.more_above ? "^" : "v", p.more_above ? p.first : v->n - 1 - p.last);
    ev_text_fit(TS_INSTRUCTIONS_TEXT, right, fy, more, EV_GREY, 1.0f, (right - left) / 2);
    hint_w -= text_width(TS_INSTRUCTIONS_TEXT, more, NULL) + 8;
  }
  if (v->n > 0) ev_text_fit(TS_INSTRUCTIONS_TEXT, left, fy, T.ev_focus ? "A: details   Right: menu" : "Left: events", EV_GREY, 0, hint_w);
}

/* The picked event's window, asked for with A: its name, when it opens or closes, what it changes and how often it comes. It stands on the bottom
 * edge of the top screen, over whatever is there (UI_PHYS_TOP). */
static void ev_draw_card(const ev_view* v) {
  const float x = 56, w = 288;
  const float y = v->ok && v->n > 0 ? 240 - 88 : 240 - 44;
  const float left = x + 12, right = x + w - 12;
  if (!v->ok || v->n <= 0) {   /* nothing to pick: a short window with the reason */
    ui_window(x, y, w, 44, WIN_NORMAL);
    ev_text_fit(TS_SUMMARY_GRAY, left, y + 7, "No event today", 0, 0, right - left);
    ev_text_fit(TS_INSTRUCTIONS_TEXT, left, y + 28, v->ok ? "No event is set up." : "The console clock cannot be read.", EV_GREY, 0, right - left);
    return;
  }
  ui_window(x, y, w, 88, WIN_NORMAL);
  const int pos = ev_sel_pos(v);
  const ev_row* r = &v->rows[pos];
  char cnt[16], name[EV_NAME + 8], status[EV_STATUS + 8], blurb[EV_BLURB + 8], sched[EV_SCHED + 24];
  snprintf(cnt, sizeof cnt, "%d/%d", pos + 1, v->n);
  const float cw = text_width(TS_INSTRUCTIONS_TEXT, cnt, NULL);
  snprintf(name, sizeof name, "%s", r->name);
  fit_to(name, sizeof name, TS_SUMMARY_GOLD, right - left - cw - 8);
  ev_text(r->group == EV_ON ? TS_SUMMARY_GOLD : TS_SUMMARY_BLUE, left, y + 7, name, 0, 0);
  ev_text(TS_INSTRUCTIONS_TEXT, right, y + 12, cnt, EV_GREY, 1.0f);
  ev_status(r, status, sizeof status);
  fit_to(status, sizeof status, TS_INSTRUCTIONS_TEXT, right - left);
  ev_text(TS_INSTRUCTIONS_TEXT, left, y + 28, status, ev_group_color(r->group), 0);
  rr_rect(x + 8, y + 41, w - 16, 1, RR_RGBA(0xf8, 0xf8, 0xf8, 64));
  snprintf(blurb, sizeof blurb, "%s", r->blurb);
  fit_to(blurb, sizeof blurb, TS_INSTRUCTIONS_TEXT, right - left);
  ev_text(TS_INSTRUCTIONS_TEXT, left, y + 48, blurb, 0, 0);
  snprintf(sched, sizeof sched, "Comes: %s", r->sched);
  fit_to(sched, sizeof sched, TS_INSTRUCTIONS_TEXT, right - left);
  ev_text(TS_INSTRUCTIONS_TEXT, left, y + 67, sched, EV_GREY, 0);
}

/* Picks the event `dir` steps from the picked one (true when there is another to pick). */
static bool ev_pick_step(int dir) {
  ev_build(eh_now(), &EVV);
  if (!EVV.ok || EVV.n <= 0) return false;
  T.ev_sel = EVV.rows[ev_step(&EVV, ev_sel_pos(&EVV), dir)].idx;
  ui_play_select();
  return true;
}

/* A tap at (x, y) of the UI_BOTTOM_UI space on a row of the panel picks it. */
static bool ev_pick_tap(float x, float y) {
  if (x < EV_PANEL_X || x >= EV_PANEL_X + ev_panel_w()) return false;
  ev_build(eh_now(), &EVV);
  if (!EVV.ok || EVV.n <= 0) return false;
  ev_panel p;
  ev_panel_layout(&EVV, ev_rows_avail(), ev_sel_pos(&EVV), &p);
  const int flat = ev_panel_hit(&p, (int)(y - (EV_PANEL_TOP + EV_HEAD_H)));
  if (flat < 0) return false;
  T.ev_open = !(T.ev_open && flat == ev_sel_pos(&EVV));
  T.ev_focus = true;
  T.ev_sel = EVV.rows[flat].idx;
  ui_play_select();
  return true;
}

/* The d-pad moves between the option list and the events. */
static void ev_focus(bool on) {
  T.ev_focus = on;
  if (!on) T.ev_open = false;
  ui_play_select();
}

static bool ts_input(ui_screen* s, ui_button b) {
  (void)s;
  if (T.ev_focus) { /* the option list gets nothing until Right */
    if (b == BTN_UP) return ev_pick_step(-1);
    if (b == BTN_DOWN) return ev_pick_step(1);
    if (b == BTN_RIGHT) {
      ev_focus(false);
      return true;
    }
    if (b == BTN_ACTION || (b == BTN_CANCEL && T.ev_open)) {
      T.ev_open = !T.ev_open;
      ui_play_select();
      return true;
    }
    if (b == BTN_CANCEL) {
      ev_focus(false);
      return true;
    }
    return false;
  }
  if (b == BTN_LEFT) {
    ev_build(eh_now(), &EVV);
    if (!EVV.ok || EVV.n <= 0) return false;
    ev_focus(true);
    return true;
  }
  if (!optlist_input(&T.list, b)) return false;
  if (T.list.chosen >= 0) {
    const title_choice c = T.choice[T.list.chosen];
    T.list.chosen = -1;
    if (T.args.on_choose) T.args.on_choose(c, T.args.arg);
  }
  return true;
}

static bool ts_touch(ui_screen* s, float x, float y) {
  (void)s;
  if (ev_pick_tap(x, ui_bottom_ui_y(y))) return true;
  if (!optlist_touch(&T.list, x, ui_bottom_ui_y(y))) return false;
  T.ev_focus = T.ev_open = false;
  if (T.list.chosen >= 0) {
    const title_choice c = T.choice[T.list.chosen];
    T.list.chosen = -1;
    if (T.args.on_choose) T.args.on_choose(c, T.args.arg);
  }
  return true;
}

/* addImage(width / 2, 8, "logo") with origin (0.5, 0) */
static void draw_logo(float x, float y) {
  if (img_has("images/logo")) {
    img_draw("images/logo", NULL, x, y, 0.5f, 0);
  } else {
    /* no logo in the packs: the name in the game's own font */
    text_opts o = text_defaults();
    o.origin_x = 0.5f;
    o.font_px = 192;
    text_draw(TS_SUMMARY, x, y + 16, "PokeRogue", &o);
  }
}

/* The title's top screen: the biome, the bands and the logo; after a Classic (Fusion) run, Infinite Fusion's title animation in front of the biome
 * with the logo over it, at the same height as ever (lorenzo 2026-12-28). */
static void draw_top(bool fusion, bool over) {
  if (ui_space(UI_PHYS_TOP)) rr_rect(0, 0, 400, 240, RR_RGBA(0, 0, 0, 255));
  if (ui_space(UI_FIELD)) {
    char k[96];
    snprintf(k, sizeof k, "images/arenas/%s_bg", T.biome);
    if (img_has(k))
      img_draw(k, NULL, 0, 0, 0, 0);
    else
      rr_rect(0, 0, 320, 180, RR_RGBA(0x88, 0xc8, 0xf0, 255));
    if (!fusion) draw_logo(160, 8);
  }
  /* the field is 320x180 on a 400x240 screen: the biome's background widened over the bands around it */
  if (ui_space(UI_PHYS_TOP)) {
    char k[96];
    snprintf(k, sizeof k, "images/arenas/%s_bg", T.biome);
    if (img_has(k)) field_border_draw(k);
    if (fusion) {
      title_fusion_draw(ui_real_now());
      if (ui_space(UI_FIELD)) draw_logo(160, 8);
    }
    if (T.ev_open && over && ui_space(UI_PHYS_TOP)) ev_draw_card(&EVV);
  }
}

void title_backdrop_draw(void) { draw_top(false, false); }

static void ts_update(ui_screen* s, float dt) {
  (void)s, (void)dt;
  if (T.args.fusion) title_fusion_update(ui_real_now());
}

static void ts_leave(ui_screen* s) {
  (void)s;
  title_fusion_stop();
}

static void ts_draw(ui_screen* s, rr_screen which) {
  (void)s;
  ev_build(eh_now(), &EVV); /* the console's clock, read at each draw: a window that opens or closes while the title is up is seen */
  if (which == RR_TOP) {
    draw_top(T.args.fusion, true);
  } else {
    if (ui_space(UI_PHYS_BOTTOM)) rr_rect(0, 0, 320, 240, RR_RGBA(0x10, 0x10, 0x18, 255));
    if (ui_space(UI_BOTTOM_UI)) {
      ev_draw_panel(&EVV);
      optlist_draw(&T.list);
    }
  }
}

/* TitlePhase.start: the title music (the slot list keeps it playing) */
static void ts_enter(ui_screen* s) {
  (void)s;
  bgm_on_title();
}

static ui_screen g_screen = {"title", UI_FADE, ts_enter, ts_leave, NULL, ts_input, ts_update, ts_draw, NULL, ts_touch};

void title_screen_open(const title_args* a) {
  memset(&T, 0, sizeof T);
  T.args = *a;
  T.ev_sel = -1;
  int n = 0;
  if (a->can_continue) {
    i18n_t(T.labels[n], sizeof T.labels[n], "menu:continue", NULL);
    T.choice[n++] = TITLE_CONTINUE;
  }
  i18n_t(T.labels[n], sizeof T.labels[n], "menu:newGame", NULL);
  T.choice[n++] = TITLE_NEW_GAME;
  i18n_t(T.labels[n], sizeof T.labels[n], "menu:loadGame", NULL);
  T.choice[n++] = TITLE_LOAD_GAME;
  i18n_t(T.labels[n], sizeof T.labels[n], "menu:runHistory", NULL);
  T.choice[n++] = TITLE_HISTORY;
  snprintf(T.labels[n], sizeof T.labels[n], "Hall of Fame"); /* the port's own entry (lorenzo 2026-12-26): no upstream string */
  T.choice[n++] = TITLE_HALL_OF_FAME;
  snprintf(T.labels[n], sizeof T.labels[n], "Nemesis Radar"); /* the custom content's own entry: no upstream string */
  T.choice[n++] = TITLE_RADAR;
  snprintf(T.labels[n], sizeof T.labels[n], "Capsule Machine"); /* the custom content's own entry: no upstream string */
  T.choice[n++] = TITLE_CAPSULE;
  snprintf(T.labels[n], sizeof T.labels[n], "Achievements"); /* the custom content's own entry: no upstream string */
  T.choice[n++] = TITLE_ACHIEVEMENTS;
  i18n_t(T.labels[n], sizeof T.labels[n], "menuUiHandler:stats", NULL); /* upstream's own string for the Game Stats entry ("Stats"; the old key "menu:stats" is not in the locale, so the entry showed the key's tail "stats") */
  T.choice[n++] = TITLE_STATS;
  i18n_t(T.labels[n], sizeof T.labels[n], "menuUiHandler:eggList", NULL); /* upstream's own string for the Egg List entry */
  T.choice[n++] = TITLE_EGGLIST;
  i18n_t(T.labels[n], sizeof T.labels[n], "menuUiHandler:pokedex", NULL); /* upstream's own string for the Pokedex entry */
  T.choice[n++] = TITLE_POKEDEX;
  i18n_t(T.labels[n], sizeof T.labels[n], "menuUiHandler:gameSettings", NULL); /* upstream's own string for the Settings entry */
  T.choice[n++] = TITLE_SETTINGS;
  snprintf(T.labels[n], sizeof T.labels[n], "Football Playoff");
  T.choice[n++] = TITLE_FOOTBALL;
  for (int i = 0; i < n; i++) T.label_ptrs[i] = T.labels[i];
  optlist_init(&T.list, T.label_ptrs, n);
  T.list.no_cancel = true; /* blockCancelButton: true */
  gm_enum_lower(GM_E_BIOME_ID, a->biome, T.biome, sizeof T.biome); /* "" for -1 or an unknown biome */
  if (!T.biome[0]) snprintf(T.biome, sizeof T.biome, "plains");
  ui_set(&g_screen);
}

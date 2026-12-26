/* The Hall of Fame screen (see halloffame_screen.h). */
#include "halloffame_screen.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "i18n.h"
#include "menus.h"
#include "run_text.h"
#include "screen_clip.h"
#include "summary_starter.h"
#include "system_data.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

_Static_assert(HOF_NAME_BYTES == MENU_NAME_BYTES, "a Pokemon's name is copied whole");

/* ---- the top screen: Infinite Fusion's Hall of Fame on 400 x 240 (its picture is 512 x 384: the bars are 32 and 96 of its 384 rows, here 20 and 60) ---- */
#define TOP_W 400
#define TOP_H 240
#define BAR_TOP_H 20
#define BAND_Y 180
#define BAND_H (TOP_H - BAND_Y)
#define STRIPE 2 /* the pictures' stripes are two rows of one colour, two of the other */
#define BG_A RR_RGBA(176, 192, 232, 255) /* hallfamebg: (176,192,232) and (160,176,232) */
#define BG_B RR_RGBA(160, 176, 232, 255)
#define BAR_A RR_RGBA(72, 80, 96, 255)   /* hallfamebars: (72,80,96) and (64,72,96) */
#define BAR_B RR_RGBA(64, 72, 96, 255)
#define WHITE RR_RGBA(248, 248, 248, 255) /* its BASECOLOR and SHADOWCOLOR */
#define BLACK RR_RGBA(0, 0, 0, 255)
#define DIM RR_RGBA(255, 255, 255, 72)    /* its OPACITY 64 of 255 for the Pokemon that is not picked */
#define FULL RR_RGBA(255, 255, 255, 255)
#define SPRITE_SCALE 1.0f /* whole sizes only: a sprite drawn at 1.5 times gets rows and columns of pixels of two sizes, which looked choppy (lorenzo 2026-12-26) */
#define SPRITE_MAX_H 120.0f /* only a very tall one is shrunk (and so loses its crispness) */
#define ICON_STAND_IN 2.0f /* a whole multiple, which keeps the icon crisp */
#define COL_GAP 130.0f
#define FEET_ONE 156.0f /* one row of up to three */
#define FEET_TOP 116.0f /* two rows: the lower one is drawn over the upper */
#define FEET_BOTTOM 180.0f
#define LINE1_Y 189.0f
#define LINE2_Y 213.0f
#define DATE_X 100.0f   /* its date at 120 of 512 and its mode at 356 of 512 */
#define MODE_X 285.0f

/* ---- the bottom screen ---- */
#define ART_BLACK RR_RGBA(0x10, 0x10, 0x10, 255) /* upstream's egg_summary_bg, as the Egg Summary uses it (egsummary_screen.c) */
#define ART_EDGE RR_RGBA(0x18, 0x18, 0x18, 255)
#define ART_BAR RR_RGBA(0x49, 0x49, 0x49, 255)
#define ART_BAR_EDGE RR_RGBA(0x38, 0x38, 0x38, 255)
#define ART_ROWS RR_RGBA(0x7b, 0x7b, 0x7b, 255)
#define ART_BAND RR_RGBA(0x9b, 0x9b, 0x9b, 255)
#define ART_DOT RR_RGBA(0x61, 0xe3, 0xf3, 255)
#define BAR_H 20
#define ROWS_Y 20
#define ROW_H 28
#define ROW_BAND 2
#define PANEL_Y (ROWS_Y + HOF_PARTY * ROW_H) /* 188 */
#define PANEL_H 34
#define HINT_X 10
#define HINT_Y 222
#define ICON_X 24.0f
#define NAME_X 50.0f
#define LEVEL_RIGHT 312.0f
#define NAME_W 190.0f
#define MOVE_W 150.0f

static const char* const HINTS[4] = {"A: summary", "B: back", "</>: team", "^/v: pick"};

static struct {
  hof_args a;
  int n;                      /* teams in the hall */
  int entry;                  /* the team shown, 0 = the newest */
  int np;                     /* its Pokemon */
  int cur;                    /* the Pokemon picked, -1 = the whole team */
  menu_mon mon[HOF_PARTY];    /* what the Summary screen reads while it is up */
  menu_sprite spr[HOF_PARTY];
  bool has[HOF_PARTY];
  int loaded;                 /* Pokemon whose sprite has been asked for (one a frame: a team's six are not read from the SD card in one) */
  bool left;
} S;

static ui_screen g_sum_screen;

static const hof_entry* team(void) { return hof_get(S.entry); }

/* ---- the Pokemon ---- */

static void to_menu_mon(const hof_mon* h, menu_mon* o) {
  const rh_mon* m = &h->mon;
  memset(o, 0, sizeof *o);
  o->species = m->species;
  o->form = m->form;
  o->gender = m->gender;
  o->shiny = m->shiny;
  o->variant = m->variant;
  o->fusion = h->fused;
  o->fusion_species = h->fusion_species;
  o->fusion_form = h->fusion_form;
  o->fusion_gender = h->fusion_gender;
  o->fusion_shiny = h->fusion_shiny;
  o->fusion_variant = h->fusion_variant;
  o->design_fixed = h->fused; /* a Pokemon with no fusion half has no choice of picture to keep */
  o->design_tag = h->design;
  snprintf(o->name, sizeof o->name, "%s", h->name);
  o->level = m->level;
  o->hp = m->hp;
  o->max_hp = m->stats[0];
  for (int i = 0; i < m->n_moves && i < 4; i++) o->moves[i] = (menu_move){m->moves[i], m->pp_used[i], m->pp_max[i], false, 0};
  o->nmoves = m->n_moves;
  o->allowed_in_battle = true;
  o->types[0] = m->types[0];
  o->types[1] = m->types[1];
  o->ability = m->ability;
  o->passive = m->passive;
  o->has_passive = m->has_passive;
  o->nature = m->nature;
  for (int i = 0; i < 6; i++) {
    o->stats[i] = m->stats[i];
    o->ivs[i] = m->ivs[i];
  }
  o->friendship = m->friendship;
  o->tera_type = m->tera_type;
  o->luck = m->luck;
  o->met_biome = -1;
  o->met_level = m->level;
}

static void free_sprites(void) {
  for (int i = 0; i < HOF_PARTY; i++) {
    if (S.has[i]) menu_sprite_free(&S.spr[i]);
    S.has[i] = false;
  }
  S.loaded = 0;
}

static void show_team(int entry) {
  free_sprites();
  S.entry = entry;
  S.cur = -1;
  const hof_entry* e = team();
  S.np = e ? (e->n_party < HOF_PARTY ? e->n_party : HOF_PARTY) : 0;
  for (int i = 0; i < S.np; i++) to_menu_mon(&e->party[i], &S.mon[i]);
}

static void play_cry(void) {
  if (S.cur < 0 || S.cur >= S.np) return;
  char key[32];
  menu_cry_key(&S.mon[S.cur], key, sizeof key);
  ui_play_sound(key);
}

/* ---- words ---- */

static const char* date_str(int64_t t, char* out, size_t n) { /* Infinite Fusion's "2024-10-18" */
  out[0] = 0;
  if (t <= 0) return out;
  const time_t tt = (time_t)t;
  const struct tm* tm = localtime(&tt);
  if (tm) snprintf(out, n, "%04d-%02d-%02d", tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday);
  return out;
}

/* `s` cut at a whole character with ".." after it until it is no wider than `w` */
static const char* fit(text_style st, const char* s, float w, char* out, size_t n) {
  snprintf(out, n, "%s", s);
  if (text_width(st, out, NULL) <= w) return out;
  size_t len = strlen(out);
  while (len > 0) {
    len--;
    while (len > 0 && ((unsigned char)out[len] & 0xC0) == 0x80) len--; /* back to the start of a UTF-8 character */
    out[len] = 0;
    char cut[HOF_NAME_BYTES + 4];
    snprintf(cut, sizeof cut, "%s..", out);
    if (text_width(st, cut, NULL) <= w) {
      snprintf(out, n, "%s", cut);
      return out;
    }
  }
  return out;
}

static text_opts white_text(float origin_x) {
  text_opts o = text_defaults();
  o.color = WHITE;
  o.shadow = BLACK;
  o.origin_x = origin_x;
  return o;
}

/* ---- the top screen ---- */

static void stripes(float x, float y, float w, float h, rr_color a, rr_color b) {
  rr_rect(x, y, w, h, a);
  for (float yy = y + STRIPE; yy < y + h; yy += 2 * STRIPE) rr_rect(x, yy, w, yy + STRIPE <= y + h ? STRIPE : y + h - yy, b);
}

/* where Pokemon i of n stands: its centre and feet, and the tallest it is drawn (a tall one in the upper row is made smaller rather than drawn into the bar).
 * Up to three in a row; four to six in two, the lower row drawn after (over) the upper */
static void slot_of(int n, int i, float* cx, float* feet, float* max_h) {
  const int top = n <= 3 ? n : (n + 1) / 2;
  const bool upper = i < top;
  const int k = n <= 3 ? n : upper ? top : n - top; /* Pokemon in its row */
  const int j = upper ? i : i - top;
  *cx = (float)TOP_W / 2 + ((float)j - (float)(k - 1) / 2) * COL_GAP;
  *feet = n <= 3 ? FEET_ONE : upper ? FEET_TOP : FEET_BOTTOM;
  *max_h = n > 3 && upper ? FEET_TOP - (float)BAR_TOP_H : SPRITE_MAX_H;
}

static void line(float x, float y, const char* s, float origin_x) {
  const text_opts o = white_text(origin_x);
  text_draw(TS_WINDOW, x, y, s, &o);
}

static void draw_band(const hof_entry* e) {
  char a[96], b[96];
  if (!e) {
    line(TOP_W / 2.0f, LINE1_Y, S.a.status == HOF_UNREADABLE ? "The Hall of Fame can't be read." : "The Hall of Fame is empty.", 0.5f);
    line(TOP_W / 2.0f, LINE2_Y, S.a.status == HOF_UNREADABLE ? "Its file is left as it is." : "Win a run to enter it.", 0.5f);
    return;
  }
  if (S.cur >= 0 && S.cur < S.np) {
    const menu_mon* m = &S.mon[S.cur];
    line(TOP_W / 2.0f, LINE1_Y, fit(TS_WINDOW, m->name, 360, a, sizeof a), 0.5f);
    snprintf(b, sizeof b, "Lv. %u", (unsigned)m->level);
    line(TOP_W / 2.0f, LINE2_Y, b, 0.5f);
    return;
  }
  line(TOP_W / 2.0f, LINE1_Y, "Welcome to the Hall of Fame!", 0.5f);
  line(DATE_X, LINE2_Y, date_str(e->time, a, sizeof a), 0.5f);
  line(MODE_X, LINE2_Y, fit(TS_WINDOW, rt_run_mode_name(e->mode, e->bizarre, e->fusion, b, sizeof b), 190, a, sizeof a), 0.5f);
}

static void draw_top(void) {
  if (!ui_space(UI_PHYS_TOP)) return;
  stripes(0, 0, TOP_W, TOP_H, BG_A, BG_B);
  stripes(0, 0, TOP_W, BAR_TOP_H, BAR_A, BAR_B);
  stripes(0, BAND_Y, TOP_W, BAND_H, BAR_A, BAR_B);
  const hof_entry* e = team();
  for (int pass = 0; pass < 2; pass++) /* the picked Pokemon last, so that none of the faded ones in front of it covers it */
    for (int i = 0; i < S.loaded; i++) {
      if ((i == S.cur) != (pass == 1)) continue;
      float cx, feet, max_h;
      slot_of(S.np, i, &cx, &feet, &max_h);
      const rr_color tint = S.cur >= 0 && S.cur != i ? DIM : FULL;
      if (S.has[i]) menu_sprite_stand_scaled(&S.spr[i], (uint32_t)ui_real_now(), cx, feet, SPRITE_SCALE, max_h, tint);
      else menu_draw_icon_tinted(&S.mon[i], cx, feet, 0.5f, 1.0f, ICON_STAND_IN, tint); /* its picture would not load (the 3DS's texture memory is small): its icon, so the team is all there */
    }
  if (e) {
    char t[48];
    snprintf(t, sizeof t, "Hall of Fame No. %d", hof_number(S.entry));
    line(TOP_W / 2.0f, 2, t, 0.5f);
  }
  draw_band(e);
}

/* ---- the bottom screen ---- */

/* a part of upstream's egg_summary_bg, repeated over a rectangle (as egsummary_screen.c does), `plain` where the picture is missing */
static void tile(int sx, int sy, int tw, int th, int x, int y, int w, int h, rr_color plain) {
  const rr_frame* bg = img_frame("images/ui/egg_summary_bg", NULL);
  if (!bg) {
    rr_rect((float)x, (float)y, (float)w, (float)h, plain);
    return;
  }
  for (int dy = 0; dy < h; dy += th)
    for (int dx = 0; dx < w; dx += tw) {
      rr_frame f = *bg;
      f.x = (int16_t)(bg->x + sx);
      f.y = (int16_t)(bg->y + sy);
      f.w = f.src_w = (int16_t)(w - dx < tw ? w - dx : tw);
      f.h = f.src_h = (int16_t)(h - dy < th ? h - dy : th);
      f.off_x = f.off_y = 0;
      rr_draw(&f, (float)(x + dx), (float)(y + dy), &RR_DEFAULT_OPTS);
    }
}

static void bar(int x, int y, int w) { /* a title bar: dark, with upstream's small blue square at its left */
  rr_rect((float)x, (float)y, (float)w, 1, ART_EDGE);
  rr_rect((float)x, (float)y + 1, (float)w, BAR_H - 2, ART_BAR);
  rr_rect((float)x, (float)y + BAR_H - 1, (float)w, 1, ART_BAR_EDGE);
  rr_rect((float)x + 5, (float)y + 5, 4, 4, ART_DOT);
}

static void draw_row(int i, const menu_mon* m, bool picked) {
  const float y = (float)(ROWS_Y + i * ROW_H);
  rr_rect(0, y, 320, ROW_H - ROW_BAND, ART_ROWS);
  rr_rect(0, y + ROW_H - ROW_BAND, 320, ROW_BAND, ART_BAND);
  menu_draw_icon(m, ICON_X, y + (ROW_H - ROW_BAND) / 2.0f, 0.5f, 0.5f);
  char a[HOF_NAME_BYTES + 4], lv[24];
  text_draw(TS_WINDOW, NAME_X, y + 5, fit(TS_WINDOW, m->name, NAME_W, a, sizeof a), NULL);
  snprintf(lv, sizeof lv, "Lv. %u", (unsigned)m->level);
  text_opts r = text_defaults();
  r.origin_x = 1.0f;
  text_draw(TS_WINDOW, LEVEL_RIGHT, y + 5, lv, &r);
  if (picked) {
    const rr_frame* f = img_frame("images/ui/select_cursor", NULL);
    if (f) rr_nineslice(f, 0, y, 320, ROW_H - ROW_BAND, 6);
  }
}

static void draw_panel(const hof_entry* e) {
  rr_rect(0, PANEL_Y, 320, PANEL_H, ART_BAR);
  rr_rect(0, PANEL_Y, 320, 1, ART_EDGE);
  rr_rect(0, PANEL_Y + PANEL_H - 1, 320, 1, ART_BAR_EDGE);
  char a[192], b[192], c[96];
  if (S.cur >= 0 && S.cur < S.np) { /* its four moves in two columns, each cut to its cell */
    const menu_mon* m = &S.mon[S.cur];
    for (int k = 0; k < 4; k++) {
      const float x = 8 + (float)(k % 2) * 160, y = (float)PANEL_Y + 3 + (float)(k / 2) * 15;
      if (k < m->nmoves) text_draw(TS_WINDOW, x, y, fit(TS_WINDOW, menu_move_name(m->moves[k].id), MOVE_W, a, sizeof a), NULL);
      else text_draw(TS_WINDOW, x, y, "-", NULL);
    }
    return;
  }
  /* the team: when and how it won, at which wave */
  snprintf(a, sizeof a, "%s   %s", date_str(e->time, b, sizeof b), rt_run_mode_name(e->mode, e->bizarre, e->fusion, c, sizeof c));
  text_draw(TS_WINDOW, 8, (float)PANEL_Y + 3, fit(TS_WINDOW, a, 304, b, sizeof b), NULL);
  char w[40];
  i18n_t(w, sizeof w, "saveSlotSelectUiHandler:wave", NULL);
  if (e->name[0]) snprintf(a, sizeof a, "%s %d   %s", w, e->wave, e->name);
  else snprintf(a, sizeof a, "%s %d", w, e->wave);
  text_draw(TS_WINDOW, 8, (float)PANEL_Y + 18, fit(TS_WINDOW, a, 304, b, sizeof b), NULL);
}

static void draw_bottom(void) {
  if (!ui_space(UI_PHYS_BOTTOM)) return;
  rr_rect(0, 0, 320, 240, ART_EDGE);
  tile(108, 8, 192, 165, 0, 0, 320, 240, RR_RGBA(0x76, 0x74, 0x74, 255));
  bar(0, 0, 320);
  const hof_entry* e = team();
  if (!e) {
    text_opts mid = text_defaults();
    mid.origin_x = mid.origin_y = 0.5f;
    text_draw(TS_WINDOW, 160, 110, S.a.status == HOF_UNREADABLE ? "The Hall of Fame can't be read." : "Nothing here yet.", &mid);
    text_draw(TS_WINDOW, hint_x(TS_WINDOW, HINT_X, HINTS + 1, 0), HINT_Y, HINTS[1], NULL);
    return;
  }
  char t[48], c[24];
  snprintf(t, sizeof t, "Hall of Fame No. %d", hof_number(S.entry));
  text_draw(TS_WINDOW, 16, 2, t, NULL);
  snprintf(c, sizeof c, "%d/%d", S.entry + 1, S.n);
  text_opts r = text_defaults();
  r.origin_x = 1.0f;
  text_draw(TS_WINDOW, 314, 2, c, &r);
  for (int i = 0; i < S.np; i++) draw_row(i, &S.mon[i], i == S.cur);
  draw_panel(e);
  for (int i = 0; i < 4; i++) text_draw(TS_WINDOW, hint_x(TS_WINDOW, HINT_X, HINTS, i), HINT_Y, HINTS[i], NULL);
}

/* ---- the Summary screen over the team (as the Run History's) ---- */

static void sum_close(void* ctx) {
  (void)ctx;
  if (ui_top() == &g_sum_screen) ui_pop();
}

static void sum_swap(void* ctx, int slot, int a, int b) { (void)ctx, (void)slot, (void)a, (void)b; /* shown until it closes; a past team is not changed */ }

static void open_summary(void) {
  summary_fill_starters(S.mon, S.np, sysd_get()); /* the candy row: the starter data as it is now, whatever run the Pokemon was in */
  summary_args a;
  memset(&a, 0, sizeof a);
  a.mode = SUMMARY_DEFAULT;
  a.page = SUMMARY_PROFILE;
  a.party = S.mon;
  a.n = S.np;
  a.index = S.cur;
  a.from_party = true;
  a.new_move_type = -1;
  static const summary_events ev = {sum_close, sum_swap, NULL, NULL};
  summary_open(&a, &ev);
  ui_push(&g_sum_screen);
}

static bool hsum_input(ui_screen* s, ui_button b) {
  (void)s;
  return summary_input((mui_button)b); /* both are upstream's Button enum, in order */
}

static void hsum_update(ui_screen* s, float dt) {
  (void)s;
  mui_tick(dt);
  summary_update(dt);
}

static void hsum_draw(ui_screen* s, rr_screen which) {
  (void)s;
  if (which != RR_BOTTOM) return;
  if (ui_space(UI_PHYS_BOTTOM)) rr_rect(0, 0, 320, 240, RR_RGBA(0, 0, 0, 255));
  mui_set_origin(RR_BOTTOM, 0, 30); /* UI_BOTTOM_CANVAS */
  summary_draw();
}

static bool hsum_touch(ui_screen* s, float x, float y) {
  (void)s;
  return summary_active() && summary_touch(x, y - 30); /* UI_BOTTOM_CANVAS: the canvas starts 30 px down */
}

static ui_screen g_sum_screen = {"halloffame-summary", UI_OVERLAY, NULL, NULL, NULL, hsum_input, hsum_update, hsum_draw, NULL, hsum_touch};

/* ---- the screen ---- */

static void pick(int cur) {
  S.cur = cur;
  ui_play_select();
  play_cry();
}

static void go_team(int step) {
  if (S.n < 2) {
    ui_play_error();
    return;
  }
  ui_play_select();
  show_team((S.entry + step + S.n) % S.n);
}

static bool hf_input(ui_screen* s, ui_button b) {
  (void)s;
  if (S.left) return true;
  switch (b) {
    case BTN_UP:
    case BTN_DOWN:
      if (S.np > 0) pick(b == BTN_DOWN ? (S.cur + 2) % (S.np + 1) - 1 : (S.cur + S.np + 1) % (S.np + 1) - 1);
      return true;
    case BTN_LEFT:
    case BTN_CYCLE_FORM:
      if (S.n > 0) go_team(1); /* the one before (older) */
      return true;
    case BTN_RIGHT:
    case BTN_CYCLE_SHINY:
      if (S.n > 0) go_team(-1);
      return true;
    case BTN_ACTION:
      if (S.np > 0) {
        if (S.cur < 0) {
          pick(0);
        } else {
          ui_play_select();
          open_summary();
        }
      }
      return true;
    case BTN_CANCEL:
      ui_play_select();
      S.left = true;
      if (S.a.on_exit) S.a.on_exit(S.a.arg);
      return true;
    default:
      return false;
  }
}

/* a tap on the bottom screen (physical px) */
static bool hf_touch(ui_screen* s, float x, float y) {
  if (S.left) return true;
  if (y >= HINT_Y - 8) {
    if (S.n == 0) return x < 80 ? hf_input(s, BTN_CANCEL) : false;
    const int h = hint_at(TS_WINDOW, HINT_X, HINTS, 4, x);
    return h == 0 ? hf_input(s, BTN_ACTION) : h == 1 ? hf_input(s, BTN_CANCEL) : false;
  }
  if (S.n == 0) return false;
  if (y < ROWS_Y) return hf_input(s, x < 160 ? BTN_LEFT : BTN_RIGHT);
  for (int i = 0; i < S.np; i++) {
    const float top = (float)(ROWS_Y + i * ROW_H);
    if (y < top || y >= top + ROW_H) continue;
    if (i == S.cur) return hf_input(s, BTN_ACTION);
    pick(i);
    return true;
  }
  return false;
}

static void hf_update(ui_screen* s, float dt) {
  (void)s, (void)dt;
  if (S.loaded < S.np) { /* one Pokemon's picture a frame */
    const int i = S.loaded++;
    S.has[i] = menu_sprite_load(&S.spr[i], &S.mon[i], false);
  }
}

static void hf_draw(ui_screen* s, rr_screen which) {
  (void)s;
  if (which == RR_TOP)
    draw_top();
  else
    draw_bottom();
}

static void hf_leave(ui_screen* s) {
  (void)s;
  free_sprites();
}

static ui_screen g_screen = {"halloffame", UI_FADE, NULL, hf_leave, NULL, hf_input, hf_update, hf_draw, NULL, hf_touch};

void halloffame_screen_open(const hof_args* a) {
  free_sprites(); /* the sprites of a visit that never left (a test) */
  memset(&S, 0, sizeof S);
  S.a = *a;
  S.n = hof_count();
  show_team(0);
  ui_set(&g_screen);
}

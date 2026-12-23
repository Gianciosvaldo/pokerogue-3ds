/* fusion_design_screen: see fusion_design_screen.h */
#include "fusion_design_screen.h"

#include <stdio.h>
#include <string.h>

#include "battle_view.h"
#include "fused_name.h"
#include "fusion_design.h"
#include "ifpak.h"
#include "menus.h"
#include "rr.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

#define WIN_H 136.0f
#define WIN_Y (-48.0f - 8.0f - WIN_H)
#define MID_Y (WIN_Y + 76.0f) /* the picture's middle: 96 px high, under the name line */

static struct {
  uint16_t head, body;
  int n, cur, opened;
  menu_sprite sprite; /* the design shown; one at a time is loaded */
  void (*on_done)(bool changed, void* arg);
  void* arg;
} D;

static const char* const HINTS[2] = {"A: Choose", "B: Back"};

static void show(int design) {
  D.cur = design;
  menu_sprite_free(&D.sprite);
  menu_sprite_load_design(&D.sprite, D.head, D.body, design);
}

static void finish(bool choose) {
  menu_sprite_free(&D.sprite); /* before the field loads the same picture again */
  const bool changed = choose && D.cur != D.opened;
  if (changed) {
    if (!fdes_choose(D.head, D.body, D.cur)) ui_play_error(); /* the card refused: it holds until the app closes */
    bv_fusion_design_changed(D.head, D.body);
  }
  void (*const done)(bool, void*) = D.on_done;
  void* const arg = D.arg;
  ui_pop();
  if (done) done(changed, arg);
}

static bool fd_input(ui_screen* s, ui_button b) {
  (void)s;
  switch (b) {
    case BTN_LEFT:
    case BTN_RIGHT:
      ui_play_select();
      show((D.cur + (b == BTN_RIGHT ? 1 : D.n - 1)) % D.n);
      return true;
    case BTN_ACTION:
    case BTN_CANCEL:
      ui_play_select();
      finish(b == BTN_ACTION);
      return true;
    default:
      return false;
  }
}

static void fd_draw(ui_screen* s, rr_screen which) {
  (void)s;
  if (which != RR_BOTTOM) return;
  if (ui_space(UI_PHYS_BOTTOM)) rr_rect(0, 0, 320, 240, RR_RGBA(0, 0, 0, 160));
  if (!ui_space(UI_BOTTOM_UI)) return;
  ui_window(60, WIN_Y, 200, WIN_H, WIN_NORMAL);
  text_opts mid = text_defaults();
  mid.origin_x = 0.5f;
  char name[96], line[48];
  fused_mon_name(name, sizeof name, D.head, D.body);
  text_draw(TS_WINDOW, 160, WIN_Y + 8, name, &mid);
  const rr_frame* f = menu_sprite_frame(&D.sprite, 0);
  if (f) {
    rr_draw_opts o = RR_DEFAULT_OPTS;
    o.origin_x = o.origin_y = 0.5f;
    rr_draw(f, 160, MID_Y, &o);
  }
  text_draw(TS_WINDOW, 74, MID_Y - 8, "<", &mid);
  text_draw(TS_WINDOW, 246, MID_Y - 8, ">", &mid);
  ui_window(0, -48, 320, 48, WIN_NORMAL);
  snprintf(line, sizeof line, "Design %d of %d%s", D.cur + 1, D.n, D.cur == D.opened ? " (in use)" : "");
  text_draw(TS_WINDOW, 12, -39, line, NULL);
  for (int i = 0; i < 2; i++) text_draw(TS_WINDOW, hint_x(TS_WINDOW, 12, HINTS, i), -23, HINTS[i], NULL);
}

static bool fd_touch(ui_screen* s, float x, float y) {
  const float uy = ui_bottom_ui_y(y);
  if (uy >= -26) {
    const int hint = hint_at(TS_WINDOW, 12, HINTS, 2, x);
    return hint >= 0 && fd_input(s, hint == 0 ? BTN_ACTION : BTN_CANCEL);
  }
  if (uy < WIN_Y || uy >= WIN_Y + WIN_H || (x >= 110 && x < 210)) return false;
  return fd_input(s, x < 160 ? BTN_LEFT : BTN_RIGHT);
}

static ui_screen g_screen = {.name = "fusion_design", .flags = UI_OVERLAY, .input = fd_input, .draw = fd_draw, .touch = fd_touch};

bool fusion_design_open(uint16_t head, uint16_t body, void (*on_done)(bool changed, void* arg), void* arg) {
  const int n = ifpak_designs(head, body);
  if (n < 2) return false;
  memset(&D, 0, sizeof D);
  D.head = head;
  D.body = body;
  D.n = n;
  D.on_done = on_done;
  D.arg = arg;
  D.opened = fdes_current(head, body);
  show(D.opened);
  ui_push(&g_screen);
  return true;
}

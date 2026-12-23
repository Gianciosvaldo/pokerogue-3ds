/* fusion_preview: see fusion_preview.h */
#include "fusion_preview.h"

#include <stdio.h>
#include <string.h>

#include "fused_name.h"
#include "i18n.h"
#include "rr.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

#define WIN_X 12.0f
#define WIN_W 296.0f
#define ROW_H 16.0f
#define ROWS 5
#define VALUE_X 76.0f /* the values' column, from the window's left edge */

static struct {
  char value[ROWS][128];
  void (*on_done)(bool go, void* arg);
  void* arg;
} P;

static const char* const HINTS[2] = {"A: Fuse", "B: Back"};
static const char* const LABEL[ROWS] = {"Fusing", "Result", "Type", "Ability", "Passive"};

static bool fp_input(ui_screen* s, ui_button b) {
  (void)s;
  if (b != BTN_ACTION && b != BTN_CANCEL) return false;
  void (*const done)(bool, void*) = P.on_done;
  void* const arg = P.arg;
  ui_play_select();
  ui_pop();
  if (done) done(b == BTN_ACTION, arg);
  return true;
}

static void fp_draw(ui_screen* s, rr_screen which) {
  (void)s;
  if (which != RR_BOTTOM) return;
  if (ui_space(UI_PHYS_BOTTOM)) rr_rect(0, 0, 320, 240, RR_RGBA(0, 0, 0, 160)); /* the party screen stays in sight, dimmed */
  if (!ui_space(UI_BOTTOM_UI)) return;
  const float h = 16 + ROWS * ROW_H, y = -48 - 8 - h;
  ui_window(WIN_X, y, WIN_W, h, WIN_NORMAL);
  text_opts v = text_defaults();
  v.wrap_w = WIN_W - VALUE_X - 8;
  v.max_lines = 1;
  for (int i = 0; i < ROWS; i++) {
    text_draw(TS_WINDOW, WIN_X + 10, y + 8 + i * ROW_H, LABEL[i], NULL);
    text_draw(TS_WINDOW, WIN_X + VALUE_X, y + 8 + i * ROW_H, P.value[i], &v);
  }
  ui_window(0, -48, 320, 48, WIN_NORMAL);
  text_draw(TS_WINDOW, 12, -39, "Go ahead with this fusion?", NULL);
  for (int i = 0; i < 2; i++) text_draw(TS_WINDOW, hint_x(TS_WINDOW, 12, HINTS, i), -23, HINTS[i], NULL);
}

/* a tap on a hint is the button it names; elsewhere nothing, so a stray tap never fuses */
static bool fp_touch(ui_screen* s, float x, float y) {
  if (ui_bottom_ui_y(y) < -26) return false;
  const int hint = hint_at(TS_WINDOW, 12, HINTS, 2, x);
  return hint >= 0 && fp_input(s, hint == 0 ? BTN_ACTION : BTN_CANCEL);
}

static ui_screen g_screen = {.name = "fusion_preview", .flags = UI_OVERLAY, .input = fp_input, .draw = fp_draw, .touch = fp_touch};

bool fusion_preview_open(gc_run* run, int keep, int donor, void (*on_done)(bool go, void* arg), void* arg) {
  gc_fusion_preview_t f;
  if (!run || !gc_fusion_preview(run, keep, donor, &f)) return false;
  memset(&P, 0, sizeof P);
  P.on_done = on_done;
  P.arg = arg;
  const pr_pokemon *a = &run->party[keep].b, *b = &run->party[donor].b;
  char na[56], nb[56];
  mon_display_name(na, sizeof na, a->species, 0, a->nickname);
  mon_display_name(nb, sizeof nb, b->species, 0, b->nickname);
  snprintf(P.value[0], sizeof P.value[0], "%s + %s", na, nb);
  mon_display_name(P.value[1], sizeof P.value[1], a->species, f.fusion_species, a->nickname);
  /* one i18n name at a time: they share a few rotating buffers */
  const size_t cap = sizeof P.value[2];
  size_t n = (size_t)snprintf(P.value[2], cap, "%s", i18n_type_name(f.types[0]));
  if (f.types[1] >= 0 && n < cap) snprintf(P.value[2] + n, cap - n, " / %s", i18n_type_name(f.types[1]));
  snprintf(P.value[3], sizeof P.value[3], "%s", i18n_ability_name(f.ability));
  if (f.has_passive && f.passive) snprintf(P.value[4], sizeof P.value[4], "%s", i18n_ability_name(f.passive));
  else snprintf(P.value[4], sizeof P.value[4], "Not unlocked");
  ui_push(&g_screen);
  return true;
}

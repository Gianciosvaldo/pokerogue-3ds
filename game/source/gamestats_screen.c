/* The Game Stats screen (see gamestats_screen.h). The 40 stats are all on the two screens at once: the first 20 on the top, the other 20 on the bottom,
 * each in two columns of ten rows (upstream shows 18 at a time on one 320 x 180 canvas and scrolls; here nothing is left empty and nothing scrolls). */
#include "gamestats_screen.h"

#include <stdio.h>
#include <string.h>

#include "gamestats_model.h"
#include "i18n.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

#define ROWS 10                       /* rows of a column: 2 screens x 2 columns x 10 = the 40 stats */
#define PER_SCREEN (GSM_COLUMNS * ROWS) /* 20 */
_Static_assert(2 * PER_SCREEN == GSM_COUNT, "the two screens hold exactly the stats");
#define MARGIN 2   /* round the windows and between the two columns */
#define PAD 4      /* a column window's frame, inside which the rows run */
#define ROW_H 20
#define COL_WIN_H (ROWS * ROW_H + 2 * PAD) /* 208 */
#define BAR_H 24                           /* the header on the top screen, the hint bar on the bottom one */
#define TOP_COL_W 197                      /* (400 - 3 * MARGIN) / 2 */
#define BOT_COL_W 157                      /* (320 - 3 * MARGIN) / 2 */
#define TOP_COL_Y (MARGIN + BAR_H + MARGIN) /* under the header */
#define BOT_COL_Y MARGIN
#define BOT_BAR_Y (BOT_COL_Y + COL_WIN_H + MARGIN) /* the hint bar under the columns, to the screen's foot */
#define TEXT_DY 1  /* a 16 px line in its row of 20 */
#define TEXT_X 8   /* label and value inset from the window's edge */
#define HINT_X 10
#define HINT_Y (BOT_BAR_Y + 7)

static const char* const HINTS[1] = {"B: back"};

static struct {
  gamestats_args args;
  gsm_row rows[GSM_COUNT];
  char abbr_store[3][8];
  const char* abbr[GSM_ABBR];
  char header[96];
  bool left;
} S;

static void build(void) {
  const uint32_t play = S.args.play_seconds ? S.args.play_seconds() : S.args.sys->gstats.play_time;
  gsm_build(S.args.sys, play, S.abbr, S.rows);
}

static bool gs_input(ui_screen* s, ui_button b) {
  (void)s;
  if (S.left) return true;
  if (b != BTN_CANCEL) return false;
  ui_play_select();
  S.left = true;
  if (S.args.on_exit) S.args.on_exit(S.args.arg);
  return true;
}

/* a tap on the bottom screen (physical px): the hint "B: back" leaves */
static bool gs_touch(ui_screen* s, float x, float y) {
  (void)y;
  if (S.left) return true;
  if (y < BOT_BAR_Y) return false;
  return hint_at(TS_INSTRUCTIONS_TEXT, HINT_X, HINTS, 1, x) == 0 ? gs_input(s, BTN_CANCEL) : false;
}

/* the two columns of a screen: stats first .. first + 19, slot 0 left, slot 1 right, row after row (upstream's order) */
static void draw_columns(int first, float col_y, float col_w) {
  for (int c = 0; c < GSM_COLUMNS; c++) ui_window((float)(MARGIN + c * (col_w + MARGIN)), col_y, col_w, (float)COL_WIN_H, WIN_NORMAL);
  for (int slot = 0; slot < PER_SCREEN; slot++) {
    const gsm_row* r = &S.rows[first + slot];
    const int col = slot & 1, row = slot >> 1;
    const float x0 = (float)(MARGIN + col * (col_w + MARGIN));
    const float y = col_y + (float)(PAD + row * ROW_H);
    if (row & 1) rr_rect(x0 + 4, y, col_w - 8, (float)ROW_H, RR_RGBA(255, 255, 255, 18)); /* every other row a shade lighter */
    char label[96];
    if (gsm_label_hidden(r))
      snprintf(label, sizeof label, "???");
    else
      i18n_t(label, sizeof label, r->label_key, NULL);
    text_draw(TS_STATS_LABEL, x0 + TEXT_X, y + TEXT_DY, label, NULL);
    text_opts o = text_defaults();
    o.origin_x = 1.0f;
    text_draw(TS_STATS_VALUE, x0 + col_w - TEXT_X, y + TEXT_DY, r->value, &o);
  }
}

static void gs_draw(ui_screen* s, rr_screen which) {
  (void)s;
  if (which == RR_TOP) {
    if (!ui_space(UI_PHYS_TOP)) return;
    rr_rect(0, 0, 400, 240, RR_RGBA(0x00, 0x68, 0x60, 255));
    ui_window(MARGIN, MARGIN, 400 - 2 * MARGIN, BAR_H, WIN_NORMAL);
    text_draw(TS_HEADER_LABEL, TEXT_X, MARGIN + 4, S.header, NULL);
    draw_columns(0, (float)TOP_COL_Y, TOP_COL_W);
    return;
  }
  if (!ui_space(UI_PHYS_BOTTOM)) return;
  rr_rect(0, 0, 320, 240, RR_RGBA(0x00, 0x68, 0x60, 255));
  draw_columns(PER_SCREEN, (float)BOT_COL_Y, BOT_COL_W);
  ui_window(MARGIN, BOT_BAR_Y, 320 - 2 * MARGIN, 240 - BOT_BAR_Y - MARGIN, WIN_NORMAL);
  text_draw(TS_INSTRUCTIONS_TEXT, hint_x(TS_INSTRUCTIONS_TEXT, HINT_X, HINTS, 0), HINT_Y, HINTS[0], NULL);
}

static ui_screen g_screen = {"gamestats", UI_FADE, NULL, NULL, NULL, gs_input, NULL, gs_draw, NULL, gs_touch};

void gamestats_screen_open(const gamestats_args* a) {
  memset(&S, 0, sizeof S);
  S.args = *a;
  /* the abbreviations of the money stat (common:abrThousand...) */
  static const char* const keys[3] = {"common:abrThousand", "common:abrMillion", "common:abrBillion"};
  static const char* const english[3] = {"k", "M", "B"};
  S.abbr[0] = "";
  for (int i = 0; i < 3; i++) {
    const char* raw = i18n_raw(keys[i]);
    snprintf(S.abbr_store[i], sizeof S.abbr_store[i], "%s", raw ? raw : english[i]);
    S.abbr[i + 1] = S.abbr_store[i];
  }
  char guest[48];
  i18n_t(guest, sizeof guest, "common:guest", NULL);
  i18n_t(S.header, sizeof S.header, "gameStatsUiHandler:stats", "username", guest, NULL);
  build();
  ui_set(&g_screen);
}

/* egglist_screen_test: the Egg List screen (source/egglist_screen.c) on the host, over the real model and a fake drawing layer.
 *
 *   make egglist_screen_test && build/egglist_screen_test
 *
 * Checks: the panel for the egg under the cursor (picture, name, date in the given time zone, hatch message and type line, at upstream's x and y and
 * with the 93 px wrap), the icons (one per egg, upstream's cells and scale, the tier's frame, the Manaphy one), the cursor and the bob of the icon
 * under it, D-pad moves with the sound only when something moved, scrolling past nine rows with the scroll bar (only over 99 eggs), a tap on an
 * icon, the empty list's message, the eggs are copied, B leaves once, the hint and nothing on the top screen; the bottom screen is filled over its
 * whole 320 x 240 (no black band), the canvas is centred on it (30 px down) with the title above and the buttons below; and the hatch message never leaves
 * its box: wrapped at 93 px it stays in the box at the font's own pitch up to three lines, a longer one is set tighter (four lines at most), whatever the
 * font's widths (lorenzo 2026-12-30: its fourth line ran into the box below). Exit 1 on a failed check. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "egglist_model.h"
#include "egglist_screen.h"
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

/* ------------------------------------------------------------------ fakes */

typedef struct {
  float x, y, wrap_w, oy; /* oy: the origin in force when it was drawn (0: physical pixels, 30: the centred canvas) */
  int screen, style;
  char text[200];
} drawn_t;
#define DRAWN_MAX 256
static drawn_t g_drawn[DRAWN_MAX];
static int n_drawn, g_which;

typedef struct {
  char key[48], frame[24];
  float x, y, scale, oy;
  int screen;
} image_t;
#define IMAGES_MAX 256
static image_t g_images[IMAGES_MAX];
static int n_images;

static ui_screen* g_top;
static int n_select, n_exit, n_rects, n_nine;
static float g_now, g_real, g_oy;
typedef struct { float x, y, w, h, oy; } rect_t;
static rect_t g_rects[16];
static float g_nine_oy;
static int n_windows;
static rect_t g_windows[16];

void ui_set(ui_screen* s) { g_top = s; }
void ui_play_select(void) { n_select++; }
void ui_play_error(void) {}
float ui_now(void) { return g_now; }
float ui_real_now(void) { return g_real; } /* what the icons bob on: Phaser's fixedInt(200) is real time at every game speed */
bool ui_space(ui_space_id sp) {
  const bool top = sp == UI_FIELD || sp == UI_FIELD_UI || sp == UI_TOP_CANVAS || sp == UI_TOP_CANVAS_UI || sp == UI_PHYS_TOP;
  if (top != (g_which == 0)) return false;
  g_oy = sp == UI_BOTTOM_CANVAS ? 30.0f : 0.0f; /* ui_space moves the origin: the centred canvas is 30 px down, the physical spaces are not moved */
  return true;
}
const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, 0};
void rr_rect(float x, float y, float w, float h, rr_color c) {
  (void)c;
  if (g_which == 1) {
    if (n_rects < 16) g_rects[n_rects] = (rect_t){x, y, w, h, g_oy};
    n_rects++;
  }
}
void rr_nineslice(const rr_frame* f, float x, float y, float w, float h, int e) {
  (void)f, (void)x, (void)y, (void)w, (void)h, (void)e;
  if (g_which == 1) {
    n_nine++;
    g_nine_oy = g_oy;
  }
}
/* a frame is a pointer into a table keyed by (key, frame): rr_draw finds which one it is drawing */
static struct {
  char key[48], frame[24];
  rr_frame f;
} g_frames[64];
static int n_frames;
const rr_frame* img_frame(const char* key, const char* frame) {
  const char* fr = frame ? frame : "";
  for (int i = 0; i < n_frames; i++)
    if (!strcmp(g_frames[i].key, key) && !strcmp(g_frames[i].frame, fr)) return &g_frames[i].f;
  if (n_frames >= 64) return NULL;
  snprintf(g_frames[n_frames].key, sizeof g_frames[n_frames].key, "%s", key);
  snprintf(g_frames[n_frames].frame, sizeof g_frames[n_frames].frame, "%s", fr);
  return &g_frames[n_frames++].f;
}
static void record(const rr_frame* f, float x, float y, float scale) {
  for (int i = 0; i < n_frames; i++)
    if (&g_frames[i].f == f && n_images < IMAGES_MAX) {
      image_t* im = &g_images[n_images++];
      snprintf(im->key, sizeof im->key, "%s", g_frames[i].key);
      snprintf(im->frame, sizeof im->frame, "%s", g_frames[i].frame);
      im->x = x;
      im->y = y;
      im->scale = scale;
      im->oy = g_oy;
      im->screen = g_which;
    }
}
void rr_draw(const rr_frame* f, float x, float y, const rr_draw_opts* o) { record(f, x, y, o->scale_x); }
void img_draw(const char* key, const char* frame, float x, float y, float ox, float oy) {
  (void)ox, (void)oy;
  record(img_frame(key, frame), x, y, 1.0f);
}
void ui_window(float x, float y, float w, float h, win_variant v) {
  (void)v;
  if (g_which == 1 && n_windows < 16) g_windows[n_windows++] = (rect_t){x, y, w, h, g_oy};
}
text_opts text_defaults(void) {
  text_opts o;
  memset(&o, 0, sizeof o);
  o.chars = TEXT_ALL;
  return o;
}
float text_width(text_style st, const char* s, const text_opts* o) {
  (void)st, (void)o;
  return 6.0f * (float)strlen(s);
}
float hint_x(text_style st, float x0, const char* const* texts, int i) {
  float x = x0;
  for (int k = 0; k < i; k++) x += text_width(st, texts[k], NULL) + HINT_GAP;
  return x;
}
int hint_at(text_style st, float x0, const char* const* texts, int n, float x) {
  for (int i = 0; i < n; i++)
    if (x < hint_x(st, x0, texts, i + 1) - HINT_GAP / 2.0f) return i;
  return -1;
}
/* The wrapping the screen asks for: the same greedy rule as source/ui_text.c's wrap_into (a word fits when it and the space after it fit; the last word of the
 * text needs no space), over a fake font g_wrap_cw px per character. */
static float g_wrap_cw = 4.0f;
static void fake_wrap(const char* s, float wrap_w, char* out, int n) {
  const float space = g_wrap_cw;
  int o = 0;
  float left = wrap_w;
  bool first = true;
  const char* w = s;
  while (1) {
    const char* sp = strchr(w, ' ');
    const char* wend = sp ? sp : w + strlen(w);
    const float ww = g_wrap_cw * (float)(wend - w), wws = ww + (sp ? space : 0);
    if (wws > left && !first) {
      if (o < n - 1) out[o++] = '\n';
      left = wrap_w;
    }
    for (const char* c = w; c < wend && o < n - 1; c++) out[o++] = *c;
    if (!sp) break;
    if (o < n - 1) out[o++] = ' ';
    left -= wws;
    w = sp + 1;
    first = false;
  }
  out[o] = 0;
}
void text_wrap(text_style st, const char* s, const text_opts* o, char* out, int n) {
  (void)st;
  if (o && o->wrap_w > 0) fake_wrap(s, o->wrap_w, out, n);
  else snprintf(out, (size_t)n, "%s", s);
}
int text_lines(text_style st, const char* s, const text_opts* o) {
  char buf[1024];
  text_wrap(st, s, o, buf, sizeof buf);
  int c = 1;
  for (const char* p = buf; *p; p++) c += *p == '\n';
  return c;
}
float text_draw(text_style st, float x, float y, const char* s, const text_opts* o) {
  if (n_drawn < DRAWN_MAX) {
    drawn_t* d = &g_drawn[n_drawn++];
    d->x = x;
    d->y = y;
    d->oy = g_oy;
    d->screen = g_which;
    d->style = (int)st;
    d->wrap_w = o ? o->wrap_w : 0.0f;
    snprintf(d->text, sizeof d->text, "%s", s);
  }
  return 6.0f * (float)strlen(s);
}
/* the locale: upstream's English texts for the keys the screen reads */
static const struct {
  const char *key, *text;
} LOCALE[] = {
    {"egg:egg", "Egg"},
    {"egg:defaultTier", "Common"},
    {"egg:greatTier", "Rare"},
    {"egg:ultraTier", "Epic"},
    {"egg:masterTier", "Legendary"},
    {"egg:manaphyTier", "Manaphy"},
    {"egg:hatchWavesMessageSoon", "Sounds can be heard coming from inside! It will hatch soon!"},
    {"egg:hatchWavesMessageClose", "It appears to move occasionally. It may be close to hatching."},
    {"egg:hatchWavesMessageNotClose", "What will hatch from this? It doesn't seem close to hatching."},
    {"egg:hatchWavesMessageLongTime", "It looks like this Egg will take a long time to hatch."},
    {"egg:gachaTypeLegendary", "Legendary Rate Up"},
    {"egg:gachaTypeMove", "Rare Egg Move Rate Up"},
    {"egg:gachaTypeShiny", "Shiny Rate Up"},
    {"egg:eventType", "Mystery Event"},
    {"egg:sameSpeciesEgg", "{{species}} will hatch from this Egg!"},
};
static const char* g_close_text; /* a test's own "close to hatching" message */
const char* i18n_raw(const char* key) {
  if (g_close_text && !strcmp(key, "egg:hatchWavesMessageClose")) return g_close_text;
  for (size_t i = 0; i < sizeof LOCALE / sizeof LOCALE[0]; i++)
    if (!strcmp(key, LOCALE[i].key)) return LOCALE[i].text;
  return NULL;
}
const char* i18n_t(char* out, int n, const char* key, ...) {
  if (!strcmp(key, "menuUiHandler:noEggs")) snprintf(out, (size_t)n, "You are not hatching\nany Eggs at the moment!");
  else snprintf(out, (size_t)n, "%s", key);
  return out;
}
const char* i18n_species_name(int id) {
  static char buf[32];
  snprintf(buf, sizeof buf, "Species%d", id);
  return buf;
}

/* ------------------------------------------------------------------ helpers */

static gc_egg eggs[150];
static int one = 1;
static int tz = 0;
static int tz_fn(uint64_t ts) {
  (void)ts;
  return tz;
}
static void exited(void* arg) { n_exit += *(int*)arg; }

static void draw(int which) {
  n_drawn = n_images = n_rects = n_nine = n_windows = 0;
  g_oy = 0;
  g_which = which;
  g_top->draw(g_top, which ? RR_BOTTOM : RR_TOP);
}
static const drawn_t* find_at(float x, float y) {
  for (int i = 0; i < n_drawn; i++)
    if (g_drawn[i].screen == 1 && g_drawn[i].x == x && g_drawn[i].y == y) return &g_drawn[i];
  return NULL;
}
static void press(ui_button b) { g_top->input(g_top, b); }
static const drawn_t* find_text(const char* needle) {
  for (int i = 0; i < n_drawn; i++)
    if (g_drawn[i].screen == 1 && strstr(g_drawn[i].text, needle)) return &g_drawn[i];
  return NULL;
}
static int count_images(const char* key) {
  int c = 0;
  for (int i = 0; i < n_images; i++)
    if (!strcmp(g_images[i].key, key)) c++;
  return c;
}
static const image_t* image_at(const char* key, float x, float y) {
  for (int i = 0; i < n_images; i++)
    if (!strcmp(g_images[i].key, key) && g_images[i].x == x && g_images[i].y == y) return &g_images[i];
  return NULL;
}

static void make_eggs(int n) {
  memset(eggs, 0, sizeof eggs);
  for (int i = 0; i < n; i++) {
    eggs[i].id = 1000 + (uint32_t)i;
    eggs[i].tier = (uint8_t)(i % 4);
    eggs[i].species = (uint16_t)(1 + i);
    eggs[i].source_type = (uint8_t)(i % 5);
    eggs[i].hatch_waves = 10 + i;
    eggs[i].timestamp_ms = 1770948693452ull + (uint64_t)i * 86400000ull;
  }
}

static const char* sp_name(int id, void* ud) {
  (void)ud;
  return i18n_species_name(id);
}
static void texts(egm_texts* t) {
  memset(t, 0, sizeof *t);
  snprintf(t->egg, sizeof t->egg, "%s", i18n_raw("egg:egg"));
  static const char* const tiers[5] = {"egg:defaultTier", "egg:greatTier", "egg:ultraTier", "egg:masterTier", "egg:manaphyTier"};
  for (int k = 0; k < 5; k++) snprintf(t->tier[k], sizeof t->tier[k], "%s", i18n_raw(tiers[k]));
  static const char* const waves[4] = {"egg:hatchWavesMessageSoon", "egg:hatchWavesMessageClose", "egg:hatchWavesMessageNotClose", "egg:hatchWavesMessageLongTime"};
  for (int k = 0; k < 4; k++) snprintf(t->waves[k], sizeof t->waves[k], "%s", i18n_raw(waves[k]));
  snprintf(t->gacha_legendary, sizeof t->gacha_legendary, "%s", i18n_raw("egg:gachaTypeLegendary"));
  snprintf(t->gacha_move, sizeof t->gacha_move, "%s", i18n_raw("egg:gachaTypeMove"));
  snprintf(t->gacha_shiny, sizeof t->gacha_shiny, "%s", i18n_raw("egg:gachaTypeShiny"));
  snprintf(t->event_type, sizeof t->event_type, "%s", i18n_raw("egg:eventType"));
  snprintf(t->same_species, sizeof t->same_species, "%s", i18n_raw("egg:sameSpeciesEgg"));
}

/* the panel shows egg `i`: its picture, name, date, hatch message and type line, where upstream puts them (the strings are the model's, checked on their own) */
static void check_panel(int i, int tz_s, const char* what) {
  egm_texts t;
  texts(&t);
  egm_details d;
  egm_describe(&eggs[i], &t, sp_name, NULL, tz_s, &d);
  draw(1);
  const drawn_t* name = find_at(8, 68);
  const drawn_t* date = find_at(8, 91);
  const drawn_t* waves = find_at(8, 108);
  const drawn_t* type = find_at(8, 152);
  CHECK(name && !strcmp(name->text, d.name) && name->style == TS_SUMMARY, "%s: name %s", what, name ? name->text : "(none)");
  CHECK(date && !strcmp(date->text, d.date) && date->style == TS_EGG_LIST, "%s: date %s, expected %s", what, date ? date->text : "(none)", d.date);
  CHECK(waves && !strcmp(waves->text, d.waves) && waves->wrap_w == 93.0f, "%s: hatch message", what);
  CHECK(type && !strcmp(type->text, d.type) && type->wrap_w == 93.0f, "%s: type line %s, expected %s", what, type ? type->text : "(none)", d.type);
  char frame[16];
  snprintf(frame, sizeof frame, "egg_%s", d.key);
  const image_t* pic = image_at("images/egg/egg", 54, 37);
  CHECK(pic && !strcmp(pic->frame, frame), "%s: the egg picture %s, expected %s", what, pic ? pic->frame : "(none)", frame);
}

/* the layout of the bottom screen after draw(1): filled whole, the canvas centred with everything of upstream's layout in it, the title above, the buttons below */
static void check_layout(const char* what, int n_eggs) {
  CHECK(n_rects >= 2 && g_rects[0].x == 0 && g_rects[0].y == 0 && g_rects[0].w == 320 && g_rects[0].h == 240 && g_rects[0].oy == 0,
        "%s: the whole 320 x 240 is filled first, in physical pixels (no black band)", what);
  CHECK(n_rects >= 2 && g_rects[1].x == 0 && g_rects[1].y == 0 && g_rects[1].w == 320 && g_rects[1].h == 180 && g_rects[1].oy == 30, "%s: then the 320 x 180 canvas, 30 px down", what);
  const image_t* bg = image_at("images/ui/egg_list_bg", 0, 0);
  CHECK(bg && bg->oy == 30, "%s: the background image is the canvas's", what);
  for (int i = 0; i < n_images; i++) CHECK(g_images[i].oy == 30, "%s: image %s (%d) is drawn in the canvas", what, g_images[i].key, i);
  const drawn_t* title = find_text("Egg List");
  CHECK(title && title->oy == 0 && title->y < 30 && title->x == 10, "%s: the title is in the band above the canvas (%.0f)", what, title ? title->y : -1.0f);
  char count[24];
  snprintf(count, sizeof count, "%d/%d", n_eggs, GC_MAX_EGGS);
  const drawn_t* cnt = find_text(count);
  CHECK(cnt && cnt->oy == 0 && cnt->y < 30, "%s: and how many eggs of the capacity (%s)", what, count);
  const drawn_t* back = find_text("B: back");
  const drawn_t* move = find_text("D-pad: move");
  CHECK(back && back->oy == 0 && back->x == 10 && back->y == 224, "%s: the B hint is in the band below the canvas", what);
  CHECK(move && move->oy == 0 && move->y == 224 && move->x > back->x, "%s: and the D-pad hint beside it", what);
  int windows_in_canvas = 0, windows_in_band = 0;
  for (int i = 0; i < n_windows && i < 16; i++) {
    if (g_windows[i].oy == 30) windows_in_canvas++;
    else if (g_windows[i].y + g_windows[i].h <= 30) windows_in_band++;
  }
  CHECK(windows_in_band == 1, "%s: one window in the band above (the title's), %d found", what, windows_in_band);
  CHECK(windows_in_canvas == (n_eggs > 0 ? 4 : 1), "%s: the canvas's own windows are in it (%d)", what, windows_in_canvas);
  for (int i = 0; i < n_drawn; i++)
    if (g_drawn[i].screen == 1 && g_drawn[i].oy == 0) CHECK(g_drawn[i].y < 30 || g_drawn[i].y >= 210, "%s: text %s drawn in physical pixels is not over the canvas (y %.0f)", what, g_drawn[i].text, g_drawn[i].y);
}
/* the icon in cell c is drawn where upstream puts it, half size, with the frame of its egg; `bob` shifts the one under the cursor up 2 px */
/* the egg panel's texts and picture are all drawn in the canvas (origin 30), checked after a draw(1) */
static bool check_panel_oy(float oy) {
  const drawn_t* name = find_at(8, 68);
  const image_t* pic = image_at("images/egg/egg", 54, 37);
  return name && name->oy == oy && pic && pic->oy == oy;
}
static void check_icons(int first_egg, int n_cells, int cursor, int bob, const char* what) {
  int found = 0;
  draw(1);
  for (int c = 0; c < EGL_ICONS; c++) {
    const float x = (float)(113 + (c % 11) * 18 - 2), y = (float)(5 + (c / 11) * 18 + 2 - (c == cursor && bob ? 2 : 0));
    const image_t* im = image_at("images/egg/egg_icons", x, y);
    if (c < n_cells) {
      char key[8];
      egm_key(&eggs[first_egg + c], key, sizeof key);
      CHECK(im && !strcmp(im->frame, key) && im->scale == 0.5f, "%s: cell %d shows egg %d as frame %s (%s)", what, c, first_egg + c, key, im ? im->frame : "none");
      if (im) found++;
    } else {
      CHECK(!im, "%s: cell %d is empty", what, c);
    }
  }
  CHECK(count_images("images/egg/egg_icons") == n_cells, "%s: %d icons drawn, expected %d", what, count_images("images/egg/egg_icons"), n_cells);
  CHECK(found == n_cells, "%s: every icon found", what);
  const image_t* cur = image_at("images/ui/select_cursor", (float)(113 + (cursor % 11) * 18 - 1), (float)(5 + (cursor / 11) * 18 + 2));
  CHECK(cur != NULL, "%s: the cursor on cell %d", what, cursor);
  CHECK(count_images("images/ui/select_cursor") == 1, "%s: one cursor", what);
}

/* The hatch message's box: its frame ends on y 106 and the type box's starts on y 147, so text may use rows 107..146. The font's own pitch is 11 + 5/6 px with
 * the baseline 11 px below the top of the text and descenders 2 px under it. Whatever the font's widths (g_wrap_cw), every message must end inside:
 * up to three lines in ONE text at the font's pitch from y 108; more as separate lines 10 px apart from y 103, four at most (the rest is not drawn). */
#define HATCH_TOP 107.0f
#define HATCH_BOTTOM 146.0f
static void check_hatch_box(void) {
  static const char* const WORDS[] = {"It",     "appears", "to",   "move",   "occasionally.", "may",   "be",   "close", "hatching,", "and",   "then", "again", "it",
                                      "might",  "well",    "not",  "who",    "can",           "really", "say", "for",   "sure?",     "Only",  "time", "will",  "tell"};
  const int n_words = (int)(sizeof WORDS / sizeof WORDS[0]);
  make_eggs(1);
  eggs[0].hatch_waves = 10; /* "close" */
  eggs[0].source_type = 3;
  egglist_args ha = {eggs, 1, tz_fn, exited, &one};
  static const float CW[] = {3.0f, 4.0f, 5.0f, 6.0f, 7.0f};
  int natural = 0, tight = 0, clipped = 0;
  for (size_t k = 0; k < sizeof CW / sizeof CW[0]; k++) {
    g_wrap_cw = CW[k];
    for (int nw = 1; nw <= 40; nw++) {
      char msg[400] = "";
      for (int i = 0; i < nw; i++) {
        if (i) strcat(msg, " ");
        strcat(msg, WORDS[i % n_words]);
      }
      g_close_text = msg;
      egglist_screen_open(&ha);
      draw(1);
      text_opts o = text_defaults();
      o.wrap_w = 93.0f;
      const int lines = text_lines(TS_EGG_LIST, msg, &o);
      char wrapped[1024];
      text_wrap(TS_EGG_LIST, msg, &o, wrapped, sizeof wrapped);
      int drawn = 0;
      float top = 0, bottom = 0; /* the first line's tallest glyph row, the last line's lowest */
      const char* p = wrapped;
      bool right_text = true;
      for (int i = 0; i < n_drawn; i++) {
        const drawn_t* d = &g_drawn[i];
        if (d->screen != 1 || d->style != TS_EGG_LIST || d->x != 8 || d->y < 100 || d->y >= 147) continue; /* the date is on y 91, the type line on y 152 */
        if (lines <= 3) {
          right_text = right_text && drawn == 0 && d->y == 108 && d->wrap_w == 93.0f && !strcmp(d->text, msg);
          bottom = d->y + 11.0f + (float)(lines - 1) * (11.0f + 5.0f / 6.0f) + 2.0f;
        } else {
          const char* nl = strchr(p, '\n');
          const size_t len = nl ? (size_t)(nl - p) : strlen(p);
          right_text = right_text && d->wrap_w == 0 && d->y == (float)(103 + 10 * drawn) && strlen(d->text) == len && !strncmp(d->text, p, len);
          p = nl ? nl + 1 : p + len;
          bottom = d->y + 11.0f + 2.0f;
        }
        if (drawn == 0) top = d->y + 11.0f - 7.0f; /* the baseline is 11 px down, the tallest letters 7 px above it */
        drawn++;
      }
      const int want = lines <= 3 ? 1 : lines < 4 ? lines : 4;
      const bool in_box = drawn > 0 && top >= HATCH_TOP && bottom <= HATCH_BOTTOM;
      CHECK(drawn == want, "cw %.0f, %d words (%d lines): %d text draws, expected %d", CW[k], nw, lines, drawn, want);
      CHECK(right_text, "cw %.0f, %d words (%d lines): the lines are the wrapped message, where the box wants them", CW[k], nw, lines);
      CHECK(in_box, "cw %.0f, %d words (%d lines): the message spans y %.1f..%.1f, inside the box (%.0f..%.0f)", CW[k], nw, lines, top, bottom, HATCH_TOP, HATCH_BOTTOM);
      if (lines <= 3) natural++;
      else if (lines <= 4) tight++;
      else clipped++;
    }
  }
  CHECK(natural > 0 && tight > 0 && clipped > 0, "the sweep reached all three paths (%d natural, %d tight, %d clipped)", natural, tight, clipped);
  g_close_text = NULL;
  g_wrap_cw = 4.0f;
}

int main(void) {
  /* ---- 5 eggs, one of each kind */
  make_eggs(5);
  eggs[2].species = 0; /* a legacy Common egg whose id is divisible by 204: the Manaphy egg */
  eggs[2].tier = 0;
  eggs[2].id = 204 * 9;
  gc_egg before[150];
  memcpy(before, eggs, sizeof eggs);
  egglist_args a = {eggs, 5, tz_fn, exited, &one};
  egglist_screen_open(&a);
  CHECK(g_top != NULL, "the screen is up");
  g_now = 0;
  check_panel(0, 0, "open");
  check_icons(0, 5, 0, 0, "open");
  CHECK(count_images("images/ui/egg_list_bg") == 1, "the background image");
  CHECK(n_nine == 0, "no scroll bar for five eggs");
  draw(1);
  check_layout("five eggs", 5);
  CHECK(check_panel_oy(30), "the panel's texts and the egg picture are in the canvas");

  /* the eggs are copied: changing the caller's list changes nothing here */
  eggs[0].tier = 3;
  eggs[0].species = 150;
  draw(1);
  CHECK(find_at(8, 68) && !strcmp(find_at(8, 68)->text, "Egg (Common)"), "copied: the name is still the original's");
  CHECK(image_at("images/egg/egg", 54, 37) && !strcmp(image_at("images/egg/egg", 54, 37)->frame, "egg_0"), "copied: and so is the picture");
  memcpy(eggs, before, sizeof before);

  /* the time zone given is the one used */
  tz = -4 * 3600;
  check_panel(0, -4 * 3600, "zone");
  {
    egm_details d;
    egm_texts t;
    texts(&t);
    egm_describe(&eggs[0], &t, sp_name, NULL, 0, &d);
    char utc[32];
    snprintf(utc, sizeof utc, "%s", d.date);
    egm_describe(&eggs[0], &t, sp_name, NULL, -4 * 3600, &d);
    CHECK(strcmp(utc, d.date) != 0, "a zone four hours behind shows another day for 02:51 UTC (%s / %s)", utc, d.date);
    draw(1);
    CHECK(find_at(8, 91) && !strcmp(find_at(8, 91)->text, d.date), "the screen shows the local one");
  }
  tz = 0;

  /* D-pad: RIGHT moves to the next egg, the panel follows; LEFT back; LEFT at the first wraps to the last of the row (the last egg) */
  int sel = n_select;
  press(BTN_RIGHT);
  CHECK(n_select == sel + 1, "a move plays the sound");
  check_panel(1, 0, "right");
  check_icons(0, 5, 1, 0, "right");
  press(BTN_LEFT);
  check_panel(0, 0, "left");
  press(BTN_LEFT);
  check_panel(4, 0, "left wraps to the last egg");
  check_icons(0, 5, 4, 0, "left wraps");
  press(BTN_RIGHT);
  check_panel(0, 0, "right wraps to the first");
  press(BTN_DOWN);
  check_panel(0, 0, "down on the only row does not leave it");
  sel = n_select;
  press(BTN_UP);
  CHECK(n_select == sel, "up on a single row of five: the cursor stays on cell 0, nothing moved, no sound");
  press(BTN_SUBMIT);
  press(BTN_MENU);
  CHECK(n_select == sel && n_exit == 0, "other buttons do nothing");

  /* the icon under the cursor bobs between 0 and -2 every 200 ms of real time: the game clock (3x at Normal speed) does not move it */
  g_real = 200;
  check_icons(0, 5, 0, 1, "bob up");
  g_real = 450;
  check_icons(0, 5, 0, 0, "bob down");
  g_now = 200, g_real = 0;
  check_icons(0, 5, 0, 0, "the game clock alone does not bob it");
  g_now = 0, g_real = 0;

  /* a tap on an icon moves the cursor there; on an empty cell or outside the grid it does nothing */
  sel = n_select;
  CHECK(g_top->touch(g_top, 113 + 3 * 18 + 5, 30 + 5 + 4), "a tap on an icon");
  check_panel(3, 0, "tap on cell 3");
  CHECK(n_select == sel + 1, "and plays the sound");
  CHECK(!g_top->touch(g_top, 113 + 8 * 18 + 5, 30 + 5 + 4), "an empty cell");
  check_panel(3, 0, "empty cell");
  CHECK(!g_top->touch(g_top, 40, 30 + 60), "outside the grid");
  CHECK(!g_top->touch(g_top, 113 + 1 * 18 + 5, 5 + 4), "the band above the canvas is not the grid: the grid's first row is 30 px lower");
  check_panel(3, 0, "band tap");
  CHECK(g_top->touch(g_top, 113 + 3 * 18 + 5, 30 + 5 + 4) && n_select == sel + 1, "a tap on the cell the cursor is on is silent");

  /* the top screen only has the background */
  draw(0);
  CHECK(n_drawn == 0 && n_images == 0, "nothing is written on the top screen");
  CHECK(memcmp(eggs, before, sizeof eggs) == 0, "the screen changes nothing of the caller's eggs");
  press(BTN_CANCEL);
  CHECK(n_exit == 1, "B leaves");
  press(BTN_CANCEL);
  g_top->touch(g_top, 12, 224);
  CHECK(n_exit == 1, "and only once");

  /* ---- 12 eggs: a second row; DOWN moves a row, the panel follows */
  make_eggs(12);
  a.n = 12;
  egglist_screen_open(&a);
  check_icons(0, 12, 0, 0, "12 eggs");
  press(BTN_DOWN);
  check_panel(11, 0, "down from cell 0 to the last egg of the second row (clamped to the list)");
  check_icons(0, 12, 11, 0, "down");
  sel = n_select;
  press(BTN_RIGHT);
  CHECK(n_select == sel, "right at the end of the list stays: nothing moved, no sound");
  check_panel(11, 0, "right at the last egg");
  /* a tap far along a row: cell 10 */
  CHECK(g_top->touch(g_top, 113 + 10 * 18 + 2, 30 + 5 + 1), "a tap on the eleventh icon");
  check_panel(10, 0, "tap on cell 10");
  /* the hint leaves from a live screen */
  n_exit = 0;
  CHECK(g_top->touch(g_top, 12, 224), "a tap on the hint");
  CHECK(n_exit == 1, "the hint leaves");

  /* ---- 99 eggs fill the grid exactly: no scroll bar yet */
  make_eggs(99);
  a.n = 99;
  egglist_screen_open(&a);
  draw(1);
  CHECK(n_nine == 0, "no scroll bar for 99 eggs (nine rows)");

  /* ---- 100 eggs (the profile's capacity): ten rows, so the scroll bar shows and the grid scrolls a row at a time */
  make_eggs(100);
  a.n = 100;
  egglist_screen_open(&a);
  check_icons(0, 99, 0, 0, "100 eggs");
  draw(1);
  CHECK(n_nine >= 1, "the scroll bar is drawn over 99 eggs");
  CHECK(g_nine_oy == 30, "and it is the canvas's");
  check_layout("100 eggs", 100);
  for (int k = 0; k < 8; k++) press(BTN_DOWN);
  check_panel(88, 0, "eight rows down");
  check_icons(0, 99, 88, 0, "row 8");
  sel = n_select;
  press(BTN_DOWN);
  CHECK(n_select == sel + 1, "scrolling plays the sound");
  check_panel(99, 0, "scrolled one row: the cursor stays on its cell and the egg under it is the 100th");
  check_icons(11, 89, 88, 0, "scrolled");
  press(BTN_UP);
  check_icons(11, 89, 77, 0, "up moves the cursor a row first");
  for (int k = 0; k < 7; k++) press(BTN_UP);
  check_icons(11, 89, 0, 0, "up to the top row of the scrolled grid");
  press(BTN_UP);
  check_icons(0, 99, 0, 0, "and one more scrolls back");
  check_panel(0, 0, "back at the first egg");

  /* ---- more eggs than the profile holds: 100 are shown */
  make_eggs(150);
  a.n = 150;
  egglist_screen_open(&a);
  draw(1);
  CHECK(count_images("images/egg/egg_icons") == 99, "at most the profile's 100 eggs are listed (99 icons: nine rows of eleven)");
  press(BTN_UP);
  press(BTN_RIGHT);
  check_panel(99, 0, "the 100th egg is the last one: right from it does not reach a 101st");

  /* ---- the hatch message stays in its box, whatever the font's widths */
  check_hatch_box();

  /* ---- no eggs: upstream does not open the list, it says so */
  a.n = 0;
  egglist_screen_open(&a);
  draw(1);
  CHECK(find_at(12, 78) && strstr(find_at(12, 78)->text, "any Eggs at the moment!") != NULL, "the empty list's message");
  CHECK(find_at(12, 78) && find_at(12, 78)->oy == 30, "it is in the canvas");
  check_layout("no eggs", 0);
  CHECK(count_images("images/egg/egg_icons") == 0 && count_images("images/ui/select_cursor") == 0, "no icons, no cursor");
  sel = n_select;
  press(BTN_DOWN);
  press(BTN_RIGHT);
  CHECK(n_select == sel, "the D-pad does nothing");
  CHECK(!g_top->touch(g_top, 120, 30 + 20), "a tap on the grid does nothing");
  n_exit = 0;
  press(BTN_CANCEL);
  CHECK(n_exit == 1, "B leaves");

  printf("egglist_screen_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

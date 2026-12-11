/* candy_bar_test: the candy bar (source/candy_bar.c), upstream's CandyBar (src/ui/containers/candy-bar.ts) and its showStarterSpeciesCandy, over fakes of the
 * sound, the starters' tints, the UI space and the drawing layer (a character is 6 px wide; the fakes record what is drawn where).
 *
 *   make candy_bar_test && build/candy_bar_test
 *
 * Checks: the text "count (+added)" and the width (the text's plus 28); the slide in (500 ms, Sine.easeOut), the wait (2.5 s, restarted by each add to the bar, 0.5 s
 * with another waiting) and the slide out (500 ms, Sine.easeIn, from wherever it was); the sound as each bar begins; the same species adds to the bar
 * while it is up (not while it leaves), another waits, the same one waiting adds to its own entry, the 5 that wait are all there is room for (a new entry
 * or an add to a waiting one past 5 is dropped); the next bar begins when the one before has left; hide (from the middle of the slide in, twice, with none up);
 * the held notes (one entry for each species, shown in order when released, forgotten by a reset); one large time step carries a bar through its whole life; what is
 * drawn: only on the top screen and only off rest, the art `ui/party_exp_bar` (34 x 14, borders 21 / 5 / 6 / 4) 18 px tall and its width, the candy and its
 * overlay (items atlas, top-centre origin, half size) in the starter's two tints, the text 22 px in and 4 down in the BATTLE_INFO style, the right 5 px
 * of the bar beyond the screen's edge, the plain window when the art is missing. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "candy_bar.h"
#include "mui.h"
#include "starter_colors.h"
#include "ui.h"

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

const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, 0xFFFFFFFFu};

static char g_sounds[32][32];
static int n_sounds;
void ui_play_sound(const char* key) {
  if (n_sounds < 32) snprintf(g_sounds[n_sounds], sizeof g_sounds[0], "%s", key);
  n_sounds++;
}

/* a starter's tints: 0x10xxxx / 0x20xxxx by species, species 999 is not listed (white) */
static int n_colors;
void starter_colors(int species, uint32_t* candy, uint32_t* overlay) {
  n_colors++;
  if (species == 999) {
    *candy = *overlay = 0xFFFFFF;
    return;
  }
  *candy = 0x100000u + (uint32_t)species;
  *overlay = 0x200000u + (uint32_t)species;
}

static bool g_top = true;
bool ui_space(ui_space_id sp) {
  (void)sp;
  return g_top;
}

int mui_text_width(mui_style s, const char* utf8) {
  (void)s;
  return (int)strlen(utf8) * 6;
}
rr_color mui_style_color(mui_style s, bool shadow) {
  (void)s;
  return shadow ? MUI_RGB(0x6b5a73) : MUI_RGB(0xf8f8f8);
}

static rr_frame g_frame;
static bool g_have_art = true;
static int n_frame, n_origin, n_nine, n_window, n_text, n_image;
static char g_frame_key[64];
static int g_origin_screen, g_origin_x, g_origin_y;
static struct {
  float art_w, art_h, x, y, w, h, l, r, t, b;
} g_nine;
static struct {
  float x, y, w, h;
} g_win;
static struct {
  int style;
  float x, y;
  char text[64];
  rr_color c, shadow;
} g_txt;
static struct {
  char key[16], frame[24];
  float x, y, ox, oy, sx, sy;
  rr_color tint;
} g_img[4];
static int order_nine, order_img0, order_text;   /* the order the pieces were drawn in */
static int g_order;

const rr_frame* mui_frame(const char* key, const char* frame) {
  (void)frame;
  n_frame++;
  snprintf(g_frame_key, sizeof g_frame_key, "%s", key);
  return g_have_art ? &g_frame : NULL;
}
void mui_set_origin(rr_screen s, int px, int py) {
  n_origin++;
  g_origin_screen = (int)s;
  g_origin_x = px;
  g_origin_y = py;
}
void mui_nineslice(const rr_frame* f, float art_w, float art_h, float x, float y, float w, float h, float left, float right, float top, float bottom) {
  (void)f;
  n_nine++;
  order_nine = ++g_order;
  g_nine.art_w = art_w, g_nine.art_h = art_h, g_nine.x = x, g_nine.y = y, g_nine.w = w, g_nine.h = h;
  g_nine.l = left, g_nine.r = right, g_nine.t = top, g_nine.b = bottom;
}
void mui_window(float x, float y, float w, float h) {
  n_window++;
  g_win.x = x, g_win.y = y, g_win.w = w, g_win.h = h;
}
bool mui_image_ex(const char* key, const char* frame, float x, float y, const rr_draw_opts* o) {
  if (n_image < 4) {
    snprintf(g_img[n_image].key, sizeof g_img[0].key, "%s", key);
    snprintf(g_img[n_image].frame, sizeof g_img[0].frame, "%s", frame ? frame : "");
    g_img[n_image].x = x, g_img[n_image].y = y;
    g_img[n_image].ox = o->origin_x, g_img[n_image].oy = o->origin_y;
    g_img[n_image].sx = o->scale_x, g_img[n_image].sy = o->scale_y;
    g_img[n_image].tint = o->tint;
  }
  if (n_image == 0) order_img0 = ++g_order;
  n_image++;
  return true;
}
int mui_text_c(mui_style s, float x, float y, const char* utf8, rr_color c, rr_color shadow) {
  n_text++;
  order_text = ++g_order;
  g_txt.style = (int)s;
  g_txt.x = x;
  g_txt.y = y;
  snprintf(g_txt.text, sizeof g_txt.text, "%s", utf8);
  g_txt.c = c;
  g_txt.shadow = shadow;
  return 0;
}

static void clear_draws(void) {
  n_frame = n_origin = n_nine = n_window = n_text = n_image = 0;
  g_order = 0;
}
static bool near(float a, float b) { return fabsf(a - b) < 0.001f; }
static float ease_out(float u) { return sinf(u * 1.5707963f); }
static float ease_in_left(float u) { return cosf(u * 1.5707963f); }   /* what is left of the distance under Sine.easeIn */
static void fresh(void) {
  candybar_reset();
  n_sounds = n_colors = 0;
  g_top = true;
  g_have_art = true;
  clear_draws();
}
/* a bar for species 25 with 12 candies, 7 just added: "12 (+7)" (7 characters, 42 px, 70 px with the padding) */
static void bar25(void) { candybar_show(25, 7, 12); }

int main(void) {
  /* ---- nothing up */
  fresh();
  CHECK(!candybar_active() && candybar_slide() == 0.0f && candybar_waiting() == 0 && candybar_held() == 0, "idle state");
  candybar_update(1000.0f);
  candybar_draw();
  CHECK(!candybar_active() && n_nine == 0 && n_text == 0 && n_image == 0 && n_origin == 0, "nothing drawn when idle");
  candybar_hide();
  CHECK(!candybar_active(), "hide with none up does nothing");

  /* ---- a bar: text, width, sound, colours */
  bar25();
  CHECK(candybar_active() && candybar_species() == 25, "the bar is up for species 25");
  CHECK(!strcmp(candybar_text(), "12 (+7)"), "text \"%s\"", candybar_text());
  CHECK(near(candybar_width(), 7 * 6 + 28), "width %f = text 42 + 28", candybar_width());
  CHECK(n_sounds == 1 && !strcmp(g_sounds[0], "se/shing"), "the sound plays once, as the bar begins (%d)", n_sounds);
  CHECK(n_colors == 1, "the tints are asked once");
  CHECK(candybar_slide() == 0.0f, "the bar starts out of sight");

  /* ---- the slide in: 500 ms, Sine.easeOut */
  const float steps[] = {50, 100, 250, 400};
  float t = 0;
  for (int i = 0; i < 4; i++) {
    const float dt = steps[i] - t;
    candybar_update(dt);
    t = steps[i];
    CHECK(near(candybar_slide(), ease_out(t / 500.0f)), "slide at %.0f ms: %f vs %f", t, candybar_slide(), ease_out(t / 500.0f));
  }
  candybar_update(100.0f);
  CHECK(near(candybar_slide(), 1.0f), "in place at 500 ms: %f", candybar_slide());

  /* ---- the wait is 2.5 s, then 500 ms out (Sine.easeIn) */
  candybar_update(2499.0f);
  CHECK(near(candybar_slide(), 1.0f) && candybar_active(), "still in place after 2499 ms");
  candybar_update(1.0f);
  CHECK(near(candybar_slide(), 1.0f) && candybar_active(), "the slide out begins at 2500 ms");
  candybar_update(250.0f);
  CHECK(near(candybar_slide(), ease_in_left(0.5f)), "half way out: %f vs %f", candybar_slide(), ease_in_left(0.5f));
  candybar_update(249.0f);
  CHECK(candybar_active() && candybar_slide() > 0.0f, "not gone before 500 ms");
  candybar_update(1.0f);
  CHECK(!candybar_active() && candybar_slide() == 0.0f, "gone after 500 ms out");
  CHECK(n_sounds == 1, "no second sound");

  /* ---- the same species while its bar is up: added, the wait restarts, no sound */
  fresh();
  bar25();
  candybar_update(500.0f + 1000.0f);   /* in, and 1 s of the wait */
  candybar_show(25, 3, 15);
  CHECK(!strcmp(candybar_text(), "15 (+10)") && near(candybar_width(), 8 * 6 + 28), "merged: \"%s\" %f", candybar_text(), candybar_width());
  CHECK(n_sounds == 1 && candybar_waiting() == 0, "merging plays no sound and queues nothing");
  candybar_update(2499.0f);
  CHECK(near(candybar_slide(), 1.0f), "the wait was restarted by the add");
  candybar_update(1.0f + 250.0f);
  CHECK(candybar_slide() < 1.0f, "then it leaves");

  /* ---- an add while the bar slides in: it counts, and the wait still begins when it is in */
  fresh();
  bar25();
  candybar_update(200.0f);
  candybar_show(25, 1, 13);
  CHECK(!strcmp(candybar_text(), "13 (+8)"), "merged during the slide in: \"%s\"", candybar_text());
  candybar_update(300.0f + 2499.0f);
  CHECK(near(candybar_slide(), 1.0f), "the wait is 2.5 s from the end of the slide in");
  candybar_update(1.0f + 100.0f);
  CHECK(candybar_slide() < 1.0f, "and then the bar leaves");

  /* ---- the same species while the bar leaves waits for the next */
  fresh();
  bar25();
  candybar_update(500.0f + 2500.0f + 100.0f);
  CHECK(candybar_slide() < 1.0f, "leaving");
  candybar_show(25, 4, 16);
  CHECK(!strcmp(candybar_text(), "12 (+7)") && candybar_waiting() == 1, "a leaving bar takes no more: waiting %d, \"%s\"", candybar_waiting(), candybar_text());
  candybar_update(400.0f);
  CHECK(candybar_active() && candybar_species() == 25 && !strcmp(candybar_text(), "16 (+4)") && n_sounds == 2, "the add shows next, as a bar of its own: \"%s\"", candybar_text());
  CHECK(candybar_slide() == 0.0f && candybar_waiting() == 0, "from out of sight");
  candybar_update(250.0f);
  CHECK(near(candybar_slide(), ease_out(0.5f)), "its slide in starts from the beginning, not from where the last slide out stopped counting: %f", candybar_slide());

  /* ---- another species waits; the wait is cut to 500 ms; the next begins when the first has left */
  fresh();
  bar25();
  candybar_update(500.0f + 1000.0f);   /* in, 1 s of the wait */
  candybar_show(7, 2, 40);
  CHECK(candybar_waiting() == 1 && candybar_species() == 25 && n_sounds == 1, "7 waits");
  candybar_update(499.0f);
  CHECK(near(candybar_slide(), 1.0f), "the wait is 500 ms from the new entry");
  candybar_update(1.0f + 500.0f);   /* leaves... */
  CHECK(candybar_active() && candybar_species() == 7 && !strcmp(candybar_text(), "40 (+2)") && candybar_waiting() == 0, "7 is up: \"%s\"", candybar_text());
  CHECK(n_sounds == 2 && n_colors == 2, "its own sound and tints");
  CHECK(candybar_slide() == 0.0f, "it starts out of sight");
  candybar_update(500.0f + 499.0f);
  CHECK(near(candybar_slide(), 1.0f), "with nothing waiting it stays the full 2.5 s");

  /* ---- an add to a waiting entry restarts the 500 ms wait */
  fresh();
  bar25();
  candybar_update(500.0f + 100.0f);
  candybar_show(7, 2, 40);
  candybar_update(300.0f);
  candybar_show(7, 1, 41);
  candybar_update(499.0f);
  CHECK(near(candybar_slide(), 1.0f) && candybar_species() == 25, "500 ms from the add to the waiting entry, not from its first");
  candybar_update(1.0f + 100.0f);
  CHECK(candybar_slide() < 1.0f, "then it leaves");

  /* ---- the same species waiting adds to its own entry; the order is first come first shown */
  fresh();
  bar25();
  candybar_show(7, 2, 40);
  candybar_show(9, 1, 5);
  candybar_show(7, 3, 43);
  CHECK(candybar_waiting() == 2, "7 and 9 wait, 7 once (%d)", candybar_waiting());
  candybar_update(500.0f + 500.0f + 500.0f);
  CHECK(candybar_species() == 7 && !strcmp(candybar_text(), "43 (+5)"), "7 first, with both adds: \"%s\"", candybar_text());
  candybar_update(500.0f + 500.0f + 500.0f);
  CHECK(candybar_species() == 9 && !strcmp(candybar_text(), "5 (+1)"), "then 9: \"%s\"", candybar_text());

  /* ---- room for 5 waiting; a 6th entry and an add to a waiting one are dropped */
  fresh();
  bar25();
  for (int sp = 1; sp <= 5; sp++) candybar_show((uint16_t)sp, 1, sp);
  CHECK(candybar_waiting() == 5, "5 wait");
  candybar_show(6, 1, 6);
  CHECK(candybar_waiting() == 5, "the 6th is dropped");
  candybar_show(3, 10, 13);
  candybar_update(500.0f + 500.0f + 500.0f);   /* 25 leaves, species 1 begins */
  candybar_update(500.0f + 500.0f + 500.0f);   /* 2 */
  candybar_update(500.0f + 500.0f + 500.0f);   /* 3 */
  CHECK(candybar_species() == 3 && !strcmp(candybar_text(), "3 (+1)"), "the add to a waiting entry past 5 is dropped too: \"%s\"", candybar_text());
  candybar_update(500.0f + 500.0f + 500.0f);   /* 4 */
  candybar_update(500.0f + 500.0f + 500.0f);   /* 5 */
  CHECK(candybar_species() == 5, "5 is the last that was kept (%d)", candybar_species());
  candybar_update(500.0f + 2500.0f + 500.0f);
  CHECK(!candybar_active() && candybar_waiting() == 0, "and then the bar is gone");

  /* ---- hide */
  fresh();
  bar25();
  candybar_update(200.0f);
  const float s_in = candybar_slide();
  candybar_hide();
  CHECK(near(candybar_slide(), s_in), "hide in mid slide-in keeps where it is");
  candybar_update(250.0f);
  CHECK(near(candybar_slide(), s_in * ease_in_left(0.5f)), "and leaves from there in 500 ms: %f vs %f", candybar_slide(), s_in * ease_in_left(0.5f));
  candybar_hide();
  candybar_update(249.0f);
  CHECK(candybar_active(), "a second hide does not restart the slide");
  candybar_update(1.0f);
  CHECK(!candybar_active(), "gone after 500 ms from the hide");
  fresh();
  bar25();
  candybar_update(500.0f + 100.0f);
  candybar_show(7, 1, 2);
  candybar_hide();
  candybar_update(500.0f);
  CHECK(candybar_active() && candybar_species() == 7, "hide lets the waiting one follow");

  /* ---- one large step carries a bar through its whole life, and the next one's slide in */
  fresh();
  bar25();
  candybar_show(7, 2, 40);
  candybar_update(500.0f + 500.0f + 500.0f + 250.0f);
  CHECK(candybar_species() == 7 && near(candybar_slide(), ease_out(0.5f)), "7 is a quarter into... half way in: %f", candybar_slide());
  candybar_update(100000.0f);
  CHECK(!candybar_active(), "a very long step ends it all");

  /* ---- big numbers */
  fresh();
  candybar_show(25, 20000, 9999);
  CHECK(!strcmp(candybar_text(), "9999 (+20000)"), "\"%s\"", candybar_text());

  /* ---- held notes */
  fresh();
  candybar_note(25, 7, 12);
  CHECK(candybar_held() == 1 && !candybar_active() && n_sounds == 0, "a held note shows nothing");
  candybar_note(7, 1, 9);
  candybar_note(25, 2, 14);
  CHECK(candybar_held() == 2, "one entry for each species (%d)", candybar_held());
  candybar_release();
  CHECK(candybar_held() == 0 && candybar_active() && candybar_species() == 25 && !strcmp(candybar_text(), "14 (+9)"), "released: 25 with both adds, latest count: \"%s\"", candybar_text());
  CHECK(candybar_waiting() == 1, "7 waits");
  candybar_release();
  CHECK(candybar_waiting() == 1 && n_sounds == 1, "a second release has nothing");
  fresh();
  for (int sp = 1; sp <= CANDYBAR_HELD_MAX + 4; sp++) candybar_note((uint16_t)sp, 1, 1);
  CHECK(candybar_held() == CANDYBAR_HELD_MAX, "the held list holds %d", candybar_held());
  candybar_release();
  CHECK(candybar_waiting() == CANDYBAR_PENDING_MAX && candybar_species() == 1, "and the bar keeps its 5 waiting: %d", candybar_waiting());
  fresh();
  candybar_note(25, 1, 1);
  bar25();
  candybar_show(8, 1, 1);
  candybar_reset();
  CHECK(!candybar_active() && candybar_held() == 0 && candybar_waiting() == 0 && candybar_slide() == 0.0f, "a reset forgets the bar, the waiting and the held");
  candybar_release();
  CHECK(!candybar_active(), "and nothing comes of it");

  /* ---- drawing */
  fresh();
  bar25();
  candybar_draw();
  CHECK(n_nine == 0 && n_text == 0 && n_image == 0, "out of sight draws nothing");
  candybar_update(250.0f);
  clear_draws();
  candybar_draw();
  const float s = ease_out(0.5f), w = 70.0f;
  CHECK(n_origin == 1 && g_origin_screen == RR_TOP && g_origin_x == 40 && g_origin_y == 30, "the field canvas is placed on the top screen");
  CHECK(n_nine == 1 && n_window == 0 && !strcmp(g_frame_key, "ui/party_exp_bar"), "the art is party_exp_bar (%s)", g_frame_key);
  CHECK(near(g_nine.art_w, 34) && near(g_nine.art_h, 14), "the art is 34 x 14");
  CHECK(near(g_nine.x, 360.0f - s * (w - 5.0f)) && near(g_nine.y, 45.0f), "the bar's corner (%f, %f)", g_nine.x, g_nine.y);
  CHECK(near(g_nine.w, w) && near(g_nine.h, 18.0f), "the bar is %f x %f", g_nine.w, g_nine.h);
  CHECK(near(g_nine.l, 21) && near(g_nine.r, 5) && near(g_nine.t, 6) && near(g_nine.b, 4), "the borders 21 / 5 / 6 / 4");
  CHECK(n_image == 2 && !strcmp(g_img[0].key, "items") && !strcmp(g_img[0].frame, "candy") && !strcmp(g_img[1].frame, "candy_overlay"), "the candy and its overlay");
  CHECK(near(g_img[0].x, g_nine.x + 14.0f) && near(g_img[0].y, 45.0f) && near(g_img[1].x, g_nine.x + 14.0f) && near(g_img[1].y, 45.0f), "the icons at (14, 0) of the bar");
  CHECK(near(g_img[0].ox, 0.5f) && near(g_img[0].oy, 0.0f) && near(g_img[0].sx, 0.5f) && near(g_img[0].sy, 0.5f), "top-centre origin, half size");
  CHECK(near(g_img[1].ox, 0.5f) && near(g_img[1].oy, 0.0f) && near(g_img[1].sx, 0.5f) && near(g_img[1].sy, 0.5f), "the overlay the same");
  CHECK(g_img[0].tint == MUI_RGB(0x100000 + 25) && g_img[1].tint == MUI_RGB(0x200000 + 25), "the tints are the starter's (%08x %08x)", (unsigned)g_img[0].tint, (unsigned)g_img[1].tint);
  CHECK(n_text == 1 && !strcmp(g_txt.text, "12 (+7)") && g_txt.style == TS_BATTLE_INFO, "the text in BATTLE_INFO");
  CHECK(near(g_txt.x, g_nine.x + 22.0f) && near(g_txt.y, 45.0f + 4.0f), "the text at (22, 4) of the bar");
  CHECK(g_txt.c == MUI_RGB(0xf8f8f8) && g_txt.shadow == MUI_RGB(0x6b5a73), "its colours");
  CHECK(order_nine < order_img0 && order_img0 < order_text, "the art first, then the candy, then the text");
  /* in place: the right 5 px stay beyond the edge of the 400 px screen (360 in the field canvas) */
  candybar_update(250.0f);
  clear_draws();
  candybar_draw();
  CHECK(near(g_nine.x + g_nine.w, 360.0f + 5.0f), "in place its right edge is 5 px beyond the screen's: %f", g_nine.x + g_nine.w);
  /* a count that grows a digit keeps the right 5 px off the edge */
  candybar_show(25, 100, 112);
  clear_draws();
  candybar_draw();
  CHECK(near(g_nine.w, 10 * 6 + 28) && near(g_nine.x + g_nine.w, 365.0f), "a wider bar stays in place: x %f w %f", g_nine.x, g_nine.w);
  /* the bottom screen */
  g_top = false;
  clear_draws();
  candybar_draw();
  CHECK(n_nine == 0 && n_text == 0 && n_image == 0 && n_origin == 0, "nothing on the bottom screen");
  g_top = true;
  /* no art: the plain window at the same place */
  g_have_art = false;
  clear_draws();
  candybar_draw();
  CHECK(n_nine == 0 && n_window == 1 && near(g_win.x, g_nine.x) && near(g_win.y, 45.0f) && near(g_win.w, 88.0f) && near(g_win.h, 18.0f), "the window without the art");
  CHECK(n_text == 1 && n_image == 2, "the rest is drawn all the same");
  /* an unlisted starter is white */
  fresh();
  candybar_show(999, 1, 1);
  candybar_update(500.0f);
  clear_draws();
  candybar_draw();
  CHECK(g_img[0].tint == MUI_RGB(0xFFFFFF) && g_img[1].tint == MUI_RGB(0xFFFFFF), "an unlisted starter's candy is white");
  /* a bar that has left draws nothing */
  candybar_update(2500.0f + 500.0f);
  clear_draws();
  candybar_draw();
  CHECK(n_nine == 0 && n_text == 0 && n_image == 0, "gone: nothing");

  printf("candy_bar_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

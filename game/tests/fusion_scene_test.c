/* fusion_scene_test: the scene of a fusion (source/fusion_scene.c) over a fake drawing layer: its timeline against Infinite Fusion's script stepped here on its
 * own, what is on screen when, the buttons, the music, and that every picture loaded is freed.   make fusion_scene_test && build/fusion_scene_test */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bgm.h"
#include "fusion_scene.h"
#include "mui.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

static int checks, failed;
#define CHECK(cond) do { checks++; if (!(cond)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

static ui_screen* top;
static rr_screen which;
static bool art, has_tune, held;
static int refuse = -1, n_live, n_load, n_reclaim, n_cry, n_bgm;
static char music[64], text[4][200];
static int n_text, tone;
void ui_push(ui_screen* s) { CHECK(!top); top = s; }
void ui_pop(void) { top = NULL; }
void ui_play_select(void) {}
bool ui_input_repeating(void) { return held; }
bool ui_space(ui_space_id s) { return which == RR_TOP ? s == UI_PHYS_TOP : s == UI_PHYS_BOTTOM || s == UI_BOTTOM_UI; }
void ui_play_sound(const char* k) { CHECK(!strcmp(k, "cry/4")); n_cry++; }
void mui_tick(float dt) { (void)dt; }
int mui_reclaim_images(void) { n_reclaim++; return 0; }
void menu_cry_key(const menu_mon* m, char* o, size_t n) { snprintf(o, n, "cry/%d", m->species); }
bool bgm_has(const char* n) { CHECK(!strcmp(n, "ifui/fusion")); return has_tune; }
const char* bgm_current(void) { return music; }
void bgm_play(const char* n) { n_bgm++; snprintf(music, sizeof music, "%s", n); }
void ui_window(float x, float y, float w, float h, win_variant v) { (void)v; CHECK(which == RR_BOTTOM && x >= 0 && x + w <= 320 && y >= -48 && y + h <= 0); }
text_opts text_defaults(void) { text_opts o; memset(&o, 0, sizeof o); return o; }
float text_draw(text_style s, float x, float y, const char* t, const text_opts* o) { (void)s, (void)x, (void)y, (void)o; snprintf(text[n_text++], 200, "%s", t); return 0; }
void rr_rect(float x, float y, float w, float h, rr_color c) { (void)x, (void)y, (void)w, (void)h, (void)c; CHECK(which == RR_BOTTOM); }
void rr_set_tone(int r, int g, int b) { CHECK(r == g && g == b); tone = r; }
const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, 0xFFFFFFFF};
static rr_frame BG = {.src_w = 256, .src_h = 192}, DNA, CONF, MON[3];
const rr_frame* mui_frame(const char* k, const char* f) { CHECK(!strcmp(k, "ifui/fusion")); return !art ? NULL : !strcmp(f, "bg") ? &BG : !strcmp(f, "splicer") ? &DNA : &CONF; }
bool menu_sprite_load(menu_sprite* s, const menu_mon* m, bool back) {
  CHECK(!back);
  const int i = m->fusion ? 2 : m->species == 4 ? 0 : 1;
  n_load++;
  if (i == refuse) return false;
  n_live++, s->n = i + 1;
  return true;
}
void menu_sprite_free(menu_sprite* s) { if (s->n) n_live--; s->n = 0; }
const rr_frame* menu_sprite_frame(const menu_sprite* s, uint32_t ms) { (void)ms; return s->n ? &MON[s->n - 1] : NULL; }
static struct { int what; float x, y, sx; int alpha, tone; } D[64];
static int nd;
void rr_draw(const rr_frame* f, float x, float y, const rr_draw_opts* o) {
  CHECK(which == RR_TOP && nd < 64);
  const int w = f == &BG ? 10 : f == &DNA ? 11 : f == &CONF ? 12 : (int)(f - MON);
  if (w == 10) CHECK(!nd && !x && !y && fabsf(o->scale_x * 256 - 400) < .01f && fabsf(o->scale_y * 192 - 240) < .01f);
  D[nd].what = w, D[nd].x = x, D[nd].y = y, D[nd].sx = o->scale_x, D[nd].alpha = (int)(o->tint & 255), D[nd++].tone = tone;
}
static void draw(void) { nd = n_text = 0; for (int w = 0; w < 2; w++) { which = (rr_screen)w; top->draw(top, which); } CHECK(!tone && D[0].what == 10); }
static int seen(int what) { int n = 0; for (int i = 0; i < nd; i++) n += D[i].what == what; return n; }
static int find(int what) { for (int i = 0; i < nd; i++) if (D[i].what == what) return i; return -1; }

static int n_done;
static void done(void* a) { CHECK(a == &n_done && !top && !n_live); n_done++; }
static const menu_mon A = {.species = 4}, B = {.species = 1}, F = {.species = 4, .fusion = true, .fusion_species = 1};
static bool open_it(void) { return fusion_scene_open(&A, &B, &F, "Charsaur", done, &n_done); }

int main(void) {
  /* nothing to show it with: no scene, nothing left loaded, nobody called back */
  snprintf(music, sizeof music, "forest");
  has_tune = true;
  CHECK(!open_it() && !n_load);
  art = true;
  for (refuse = 0; refuse < 3; refuse++) { n_reclaim = 0; CHECK(!open_it() && !top && !n_live && n_reclaim == 1); }
  refuse = -1;
  CHECK(!n_done && !n_bgm && !strcmp(music, "forest"));

  /* the whole of it, one of the script's frames at a time */
  CHECK(open_it() && n_live == 3 && !strcmp(music, "ifui/fusion"));
  double angle = 0, step = 0.1, acc = 2, major = 250, minor = 100, last = 0;   /* the script's own numbers, at its own size */
  int crossed = 0;
  for (int j = 0; j <= FSC_END + 5; j++) {
    if (j) top->update(top, 1000.0f / FSC_FPS + (j == 1 ? 0.001f : 0));
    draw();
    if (j < FSC_SPIN) {
      if (j) {   /* what frame j - 1 of the script worked out */
        if ((j - 1) % 20 == 0) { if (minor > 100) major -= 10; if (minor > 40) major -= 18; if (minor > 10) minor -= 5; step += 0.02 * acc; acc += 0.01; }
        if (j > 1) angle += step;
      }
      const int a = find(0), b = find(1);
      CHECK(a > 0 && b > 0 && !seen(12) && strstr(text[0], "being fused") && strstr(text[1], "Skip"));
      CHECK(fabs(D[a].x - 200 - major / 2 * cos(angle)) < .2 && fabs(D[a].y - 100 - minor / 2 * sin(angle)) < .2);
      CHECK(fabsf(D[a].x + D[b].x - 400) < .01f && fabsf(D[a].y + D[b].y - 200) < .01f);   /* across from each other */
      CHECK(D[a].x > 48 && D[a].x < 352);
      if (D[a].y != D[b].y) CHECK((D[a].y < D[b].y) == (a < b) && (D[a].y < 100) == (D[a].sx < 0) && (D[b].y < 100) == (D[b].sx < 0));
      CHECK(D[a].tone == D[b].tone && D[a].tone == (j < 60 ? 0 : j - 10 > 255 ? 255 : j - 10));
      CHECK(seen(11) == (j < 186) && seen(2) == (j >= 223));
      if (seen(11)) CHECK(D[1].what == 11 && D[1].x == 200 && D[1].y >= 95 && D[1].y <= 105);
      crossed += last * (D[a].y - 100) < 0;
      last = D[a].y - 100;
    } else {
      const int f = find(2);
      CHECK(!seen(0) && !seen(1) && !seen(11) && f == 1 && D[f].y == 100);
      CHECK(D[f].tone == (j < FSC_REVEAL ? 255 : 0));
      if (j < FSC_SPIN + FSC_SHAKE) CHECK(D[f].alpha == 255 && fabsf(D[f].x - 200) == 1);
      if (j == FSC_SPIN + FSC_SHAKE) CHECK(!D[f].alpha);
      if (j >= FSC_REVEAL) CHECK(D[f].x == 200 && D[f].alpha == 255 && strstr(text[0], "fused into Charsaur") && !strstr(text[1], "Skip"));
      CHECK(seen(12) == (j >= FSC_REVEAL && j < FSC_END ? 25 : 0));
    }
    CHECK(n_cry == (j >= FSC_REVEAL) && !strcmp(music, j < FSC_END ? "ifui/fusion" : "forest"));
  }
  CHECK(crossed > 10);
  /* it stays until A; a held A is not one */
  held = true; top->input(top, BTN_ACTION); held = false;
  CHECK(top && !n_done && !top->input(top, BTN_LEFT));
  top->input(top, BTN_ACTION);
  CHECK(!top && n_done == 1 && !n_live && n_bgm == 2);

  /* A or a tap skips to the reveal, the next one leaves; a long frame does not */
  for (int k = 0; k < 2; k++) {
    CHECK(open_it());
    top->update(top, 5000); draw();
    CHECK(seen(0) == 1);
    if (k) top->touch(top, 10, 10); else top->input(top, BTN_CANCEL);
    top->update(top, 16); draw();
    CHECK(!seen(0) && seen(2) == 1 && seen(12) == 25 && n_cry == 2 + k && n_done == 1 + k);
    top->input(top, BTN_ACTION);
    CHECK(!top && n_done == 2 + k && !strcmp(music, "forest") && !n_live);
  }
  /* no tune in the pack, or no music to come back to: the music is left alone */
  n_bgm = 0;
  has_tune = false; CHECK(open_it()); top->input(top, BTN_ACTION); top->update(top, 16); top->input(top, BTN_ACTION);
  has_tune = true; music[0] = 0; CHECK(open_it()); top->input(top, BTN_ACTION); top->update(top, 16); top->input(top, BTN_ACTION);
  CHECK(!n_bgm && !top && !n_live && n_done == 5);
  printf("fusion_scene_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

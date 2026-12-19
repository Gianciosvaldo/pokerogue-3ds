/* A move's background over the top screen's bands (battle_anim.c draw_bg, battle_anim.h ba_set_clip).
 *
 * Upstream draws a move's background (AnimTimedAddBgEvent: a 896 x 576 tile sprite at scale 1.25, at (bgX - 320, bgY - 284)) inside the 320 x 180 field. The
 * top screen shows 40 px more on each side and 30 px more above and below. The old code repeated the tiles over those bands, and Giga Drain's and Misty
 * Terrain's 256 x 144 image (exactly 320 x 180 at 1.25) does not repeat seamlessly: a hard line ran where the field ended (lorenzo, 2026-12-18). Now the
 * bands hold the field's picture reflected about its edges, each copy clipped to its own band.
 *
 * The oracle does not look at the order or the number of tiles. It takes every point of the screen (field coordinates -40..360 x -30..210, a 1 px grid shifted
 * by 0.25 so no point is on an edge) and asks the recorded draws which of them cover it: exactly one must (inside its clip and its quad), and the image
 * coordinates it shows must be those of the tile sprite at the point's reflection about the field's edges (the point itself inside the field). */
#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "battle_anim.h"
#include "pr_enums.h"

#define FIELD_W 320
#define FIELD_H 180
#define MAX_DRAWS 512

static int g_checks, g_failed;
#define CHECK(c)                                                        \
  do {                                                                  \
    g_checks++;                                                         \
    if (!(c)) {                                                         \
      g_failed++;                                                       \
      printf("FAIL line %d: %s\n", __LINE__, #c);                       \
    }                                                                   \
  } while (0)

/* ---- stubs ---- */
static char g_json[1024];
void* pak_read(const char* key, size_t* len) {
  (void)key;
  *len = strlen(g_json);
  return strdup(g_json);
}
static rr_frame g_frame = {NULL, 0, 0, 40, 40, 0, 0, 96, 96};
static rr_frame g_bg = {NULL, 0, 0, 256, 144, 0, 0, 256, 144};
static bool g_bg_missing;
rr_atlas* img_get(const char* key) { (void)key; return (rr_atlas*)&g_frame; }
const rr_frame* img_frame(const char* key, const char* frame) {
  (void)frame;
  if (strstr(key, "BG")) return g_bg_missing ? NULL : &g_bg;
  return &g_frame;
}
void img_drop(const char* key) { (void)key; }
void img_drop_prefix(const char* prefix) { (void)prefix; }
rr_stats rr_get_stats(void) { rr_stats s = {0}; s.linear_free = (size_t)1 << 30; return s; }
bool snd_sfx_preload(const char* key) { (void)key; return true; }
bool snd_sfx_play_ex(const char* key, float v, float r) { (void)key; (void)v; (void)r; return true; }
float snd_sfx_seconds(const char* key) { (void)key; return 0.5f; }
void rr_set_blend(rr_blend b) { (void)b; }
void rr_set_tone(int r, int g, int b) { (void)r; (void)g; (void)b; }
void rr_set_grey(int a) { (void)a; }
void rr_circle(float x, float y, float r, rr_color c) { (void)x; (void)y; (void)r; (void)c; }
const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, 0xFFFFFFFFu};

typedef struct {
  float x, y, sx, sy;
  rr_color tint;
  bool clipped;
  float cx, cy, cw, ch;
} draw_rec;
static draw_rec g_draws[MAX_DRAWS];
static int g_n_draws, g_n_rects, g_other_draws;
static rr_color g_rect_color;
static float g_rect[4];
static bool g_recording;
static bool g_clip_on;
static float g_clip[4];
static int g_clip_calls, g_clip_offs;

void rr_draw(const rr_frame* f, float x, float y, const rr_draw_opts* o) {
  if (!g_recording) return;
  if (f != &g_bg) {
    g_other_draws++;
    return;
  }
  assert(g_n_draws < MAX_DRAWS);
  draw_rec* d = &g_draws[g_n_draws++];
  d->x = x, d->y = y, d->sx = o->scale_x, d->sy = o->scale_y, d->tint = o->tint;
  d->clipped = g_clip_on;
  if (g_clip_on) memcpy(&d->cx, g_clip, sizeof g_clip);
}
void rr_rect(float x, float y, float w, float h, rr_color c) {
  if (!g_recording) return;
  g_n_rects++;
  g_rect[0] = x, g_rect[1] = y, g_rect[2] = w, g_rect[3] = h;
  g_rect_color = c;
}
static void clip_hook(float x, float y, float w, float h) {
  g_clip_calls++;
  g_clip_on = true;
  g_clip[0] = x, g_clip[1] = y, g_clip[2] = w, g_clip[3] = h;
}
static void clip_off_hook(void) {
  g_clip_offs++;
  g_clip_on = false;
}

/* ---- running one animation with a background and drawing it once ---- */
static void play_bg(const char* res, int bgx, int bgy, int opacity, int w, int h, bool hook) {
  snprintf(g_json, sizeof g_json,
           "{\"graphic\":\"G\",\"frames\":[[],[],[],[],[],[],[],[],[],[],[],[],[],[],[],[],[],[],[],[]],\"frameTimedEvents\":{\"0\":[{\"eventType\":\"AnimTimedAddBgEvent\","
           "\"resourceName\":\"%s\",\"bgX\":%d,\"bgY\":%d,\"opacity\":%d,\"duration\":0}]}}",
           res, bgx, bgy, opacity);
  g_bg.src_w = (int16_t)w, g_bg.src_h = (int16_t)h, g_bg.w = (int16_t)w, g_bg.h = (int16_t)h;
  ba_drop_moves();
  ba_set_clip(hook ? clip_hook : NULL, hook ? clip_off_hook : NULL);
  ba_mon field[4] = {{0}};
  field[0] = (ba_mon){true, true, 106, 148, 30, &g_frame, 257};
  field[2] = (ba_mon){true, false, 236, 84, 25, &g_frame, 445};
  assert(ba_play(BA_MOVE, MOVE_ID_TACKLE, 0, 2, field));
  ba_update(50.0f, field);
  g_n_draws = g_n_rects = g_other_draws = 0;
  g_clip_calls = g_clip_offs = 0;
  g_clip_on = false;
  g_recording = true;
  for (int l = 0; l < 3; l++) ba_draw((ba_layer)l, field);
  g_recording = false;
  assert(ba_active());
}

static float modf_pos(float a, float m) {
  float r = fmodf(a, m);
  return r < 0 ? r + m : r;
}
static float reflect(float p, float size) { return p < 0 ? -p : p >= size ? 2 * size - p : p; }

/* The image coordinates draw d shows at point (px, py), or false when the draw does not cover it (outside its clip or its quad). */
static bool covers(const draw_rec* d, float px, float py, float* u, float* v) {
  if (d->clipped && !(px >= d->cx && px < d->cx + d->cw && py >= d->cy && py < d->cy + d->ch)) return false;
  const float qw = g_bg.src_w * fabsf(d->sx), qh = g_bg.src_h * fabsf(d->sy);
  /* a negative scale runs the quad leftwards / upwards from its position (the renderer's flip) */
  const float qx0 = d->sx < 0 ? d->x - qw : d->x, qy0 = d->sy < 0 ? d->y - qh : d->y;
  if (!(px >= qx0 && px < qx0 + qw && py >= qy0 && py < qy0 + qh)) return false;
  const float du = (px - qx0) / fabsf(d->sx), dv = (py - qy0) / fabsf(d->sy);
  *u = d->sx < 0 ? g_bg.src_w - du : du;
  *v = d->sy < 0 ? g_bg.src_h - dv : dv;
  return true;
}

/* Checks the whole screen against the oracle. `reflected`: the bands hold the field's picture reflected out from its edges; otherwise the tiles repeat
 * (the point's own place in the tile sprite). Returns how many points were not covered exactly once or showed the wrong image point. */
static int check_screen(int bgx, int bgy, bool reflected) {
  const float sprite_x = (float)bgx - 320, sprite_y = (float)bgy - 284;
  int bad = 0;
  for (float py = -30 + 0.25f; py < 210; py += 1)
    for (float px = -40 + 0.25f; px < 360; px += 1) {
      int hits = 0;
      float u = 0, v = 0, uu, vv;
      for (int i = 0; i < g_n_draws; i++)
        if (covers(&g_draws[i], px, py, &uu, &vv)) hits++, u = uu, v = vv;
      const float rx = reflected ? reflect(px, FIELD_W) : px, ry = reflected ? reflect(py, FIELD_H) : py;
      const float eu = modf_pos((rx - sprite_x) / 1.25f, (float)g_bg.src_w), ev = modf_pos((ry - sprite_y) / 1.25f, (float)g_bg.src_h);
      /* the tile sprite (896 x 576 at 1.25) holds the point's picture only where it reaches: elsewhere nothing is drawn */
      const bool inside = rx >= sprite_x && rx < sprite_x + 896 * 1.25f && ry >= sprite_y && ry < sprite_y + 576 * 1.25f;
      const bool wrong = inside ? hits != 1 || fabsf(u - eu) > 0.01f || fabsf(v - ev) > 0.01f : hits != 0;
      if (wrong) {
        if (bad < 5) printf("  point (%.2f, %.2f): %d draws cover it, image (%.3f, %.3f), expected %s (%.3f, %.3f)\n", px, py, hits, u, v, inside ? "one at" : "none, else", eu, ev);
        bad++;
      }
    }
  return bad;
}

static void test_mirrored_bands(int bgx, int bgy, int w, int h) {
  play_bg("BG", bgx, bgy, 255, w, h, true);
  CHECK(g_n_draws > 0 && g_n_rects == 0 && g_other_draws == 0);
  CHECK(g_clip_calls == 9);   /* the field's own picture and the eight bands round it */
  CHECK(g_clip_offs == 1);
  CHECK(!g_clip_on);
  for (int i = 0; i < g_n_draws; i++) CHECK(g_draws[i].clipped);
  const int bad = check_screen(bgx, bgy, true);
  CHECK(bad == 0);
  if (bad) printf("  bg (%d, %d), image %d x %d: %d points wrong\n", bgx, bgy, w, h, bad);
}

/* The bands' clip rectangles tile the screen: the field and eight bands, none overlapping, together -40..360 x -30..210 */
static void test_clip_rects(void) {
  play_bg("BG", 0, 0, 255, 256, 144, true);
  static const float want[9][4] = {{-40, -30, 40, 30}, {0, -30, 320, 30}, {320, -30, 40, 30}, {-40, 0, 40, 180}, {0, 0, 320, 180},
                                   {320, 0, 40, 180},  {-40, 180, 40, 30}, {0, 180, 320, 30}, {320, 180, 40, 30}};
  bool seen[9] = {0};
  for (int i = 0; i < g_n_draws; i++) {
    int m = -1;
    for (int k = 0; k < 9; k++)
      if (g_draws[i].cx == want[k][0] && g_draws[i].cy == want[k][1] && g_draws[i].cw == want[k][2] && g_draws[i].ch == want[k][3]) m = k;
    CHECK(m >= 0);
    if (m >= 0) seen[m] = true;
  }
  for (int k = 0; k < 9; k++) CHECK(seen[k]);
}

/* The background's tint keeps its opacity in every copy, and none is drawn at another scale than 1.25 */
static void test_tint_and_scale(void) {
  play_bg("BG", 0, 0, 128, 256, 144, true);
  CHECK(g_n_draws > 0);
  for (int i = 0; i < g_n_draws; i++) {
    CHECK(g_draws[i].tint == RR_RGBA(255, 255, 255, 128));
    CHECK(fabsf(g_draws[i].sx) == 1.25f && fabsf(g_draws[i].sy) == 1.25f);
  }
  /* with its opacity 255 the tint is plain white */
  play_bg("BG", 0, 0, 255, 256, 144, true);
  for (int i = 0; i < g_n_draws; i++) CHECK(g_draws[i].tint == RR_RGBA(255, 255, 255, 255));
}

/* The field's own copy is not flipped: the picture inside the field is upstream's, as it was */
static void test_field_copy_is_upstream_picture(void) {
  play_bg("BG", 0, 0, 255, 256, 144, true);
  int in_field = 0;
  for (int i = 0; i < g_n_draws; i++)
    if (g_draws[i].cx == 0 && g_draws[i].cy == 0 && g_draws[i].cw == FIELD_W && g_draws[i].ch == FIELD_H) {
      in_field++;
      CHECK(g_draws[i].sx > 0 && g_draws[i].sy > 0);
    }
  CHECK(in_field > 0);
  /* a point inside the field shows what the tile sprite shows there (bgX 0: the sprite starts at -320) */
  float u, v;
  bool hit = false;
  for (int i = 0; i < g_n_draws; i++)
    if (covers(&g_draws[i], 100.25f, 50.25f, &u, &v)) {
      hit = true;
      CHECK(fabsf(u - modf_pos((100.25f + 320) / 1.25f, 256)) < 0.01f);
      CHECK(fabsf(v - modf_pos((50.25f + 284) / 1.25f, 144)) < 0.01f);
    }
  CHECK(hit);
}

/* Without the clip hook the tiles repeat over the bands as they did (the screen is covered once, nothing flipped) */
static void test_no_hook_repeats(void) {
  play_bg("BG", 0, 0, 255, 256, 144, false);
  CHECK(g_n_draws > 0 && g_clip_calls == 0 && g_clip_offs == 0);
  for (int i = 0; i < g_n_draws; i++) CHECK(!g_draws[i].clipped && g_draws[i].sx == 1.25f && g_draws[i].sy == 1.25f);
  CHECK(check_screen(0, 0, false) == 0);
  play_bg("BG", 100, -50, 255, 256, 144, false);
  CHECK(check_screen(100, -50, false) == 0);
  /* a tile's edge just inside each side of the screen: the one tile that reaches the corner must be drawn */
  play_bg("BG", 350, -56, 255, 256, 144, false);   /* tiles from x 30 and 350, y -340, -160, 20, 200 */
  CHECK(check_screen(350, -56, false) == 0);
  play_bg("BG", -35, 79, 255, 256, 144, false);    /* tiles from x -355, -35, 285, y -205, -25 */
  CHECK(check_screen(-35, 79, false) == 0);
}

/* A tile sprite that ends before the screen (its far edge x -300): nothing is drawn, though the nine clips are set and lifted */
static void test_beyond_the_sprite(void) {
  play_bg("BG", -1100, 0, 255, 256, 144, true);
  CHECK(g_n_draws == 0 && g_clip_calls == 9 && g_clip_offs == 1 && !g_clip_on);
  play_bg("BG", 0, -1000, 255, 256, 144, true);
  CHECK(g_n_draws == 0 && g_clip_calls == 9 && g_clip_offs == 1 && !g_clip_on);
}

/* A background with no image is the black rectangle, as before: no clip, no tiles */
static void test_black_rect(void) {
  play_bg("", 0, 0, 200, 256, 144, true);
  CHECK(g_n_draws == 0 && g_n_rects == 1 && g_clip_calls == 0 && g_clip_offs == 0);
  CHECK(g_rect_color == RR_RGBA(0, 0, 0, 200));
  CHECK(g_rect[0] == -320 && g_rect[1] == -284 && g_rect[2] == 1120 && g_rect[3] == 720);
}

/* An image that is not there draws nothing and leaves no clip behind */
static void test_missing_image(void) {
  g_bg_missing = true;
  play_bg("BG", 0, 0, 255, 256, 144, true);
  CHECK(g_n_draws == 0 && !g_clip_on && g_clip_calls == g_clip_offs);
  g_bg_missing = false;
}

int main(void) {
  test_mirrored_bands(0, 0, 256, 144);       /* Giga Drain, Misty Terrain: 256 x 144 at 1.25 is exactly the field */
  test_mirrored_bands(100, -50, 256, 144);
  test_mirrored_bands(-250, 80, 256, 144);
  test_mirrored_bands(0, 0, 128, 72);        /* a smaller image: four tiles to the field's width, 1.25 x 128 = 160 px */
  test_mirrored_bands(37, 11, 200, 150);     /* a tile that is not a divisor of the field */
  test_mirrored_bands(400, 100, 256, 144);   /* the tile sprite begins inside the field (x 80): nothing drawn to its left */
  test_mirrored_bands(400, 300, 256, 144);   /* ... and below the top band (y 16) */
  test_clip_rects();
  test_tint_and_scale();
  test_field_copy_is_upstream_picture();
  test_no_hook_repeats();
  test_beyond_the_sprite();
  test_black_rect();
  test_missing_image();
  printf("anim_bg_extension_test: %d checks, %d failed\n", g_checks, g_failed);
  return g_failed ? 1 : 0;
}

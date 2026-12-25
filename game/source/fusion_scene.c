/* fusion_scene: see fusion_scene.h. Infinite Fusion draws at twice its size (512 x 384): every length of its script is halved here */
#include "fusion_scene.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "bgm.h"
#include "mui.h"
#include "rr.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

#define MID_X 200.0f
#define MID_Y 100.0f
#define N_CONFETTI 25
#define PI 3.14159265f

static struct {
  menu_sprite mon[3]; /* first, second, fused */
  char name[96];
  float ms;  /* on the timeline */
  int at;    /* the frame worked out */
  float angle, step, accel, major, minor; /* the spin; the second Pokemon is half a turn behind */
  struct { float x, y, vx, vy; } confetti[N_CONFETTI];
  char music[64]; /* what played before the scene */
  bool cried, tune;
  void (*on_done)(void* arg);
  void* arg;
  char cry[48];
} S;

/* one frame of the spin and, after the reveal, of the confetti */
static void advance(void) {
  const int j = S.at++;
  if (j < FSC_SPIN) {
    if (j % 20 == 0) { /* the script's own rule: closer and faster twice a second */
      if (S.minor > 50) S.major -= 5;
      if (S.minor > 20) S.major -= 9;
      if (S.minor > 5) S.minor -= 2.5f;
      S.step += 0.02f * S.accel;
      S.accel += 0.01f;
    }
    if (j) S.angle += S.step;
  } else if (j >= FSC_REVEAL) {
    for (int i = 0; i < N_CONFETTI; i++) {
      S.confetti[i].vy += 0.2f;
      S.confetti[i].x += S.confetti[i].vx;
      S.confetti[i].y += S.confetti[i].vy;
    }
  }
}

static void music_back(void) {
  if (!S.tune) return;
  S.tune = false;
  bgm_play(S.music);
}

static void finish(void) {
  music_back();
  for (int i = 0; i < 3; i++) menu_sprite_free(&S.mon[i]); /* before the field loads the same pictures again */
  void (*const done)(void*) = S.on_done;
  void* const arg = S.arg;
  ui_pop();
  if (done) done(arg);
}

static bool fs_input(ui_screen* s, ui_button b) {
  (void)s;
  if (b != BTN_ACTION && b != BTN_CANCEL) return false;
  if (ui_input_repeating()) return true; /* the press that chose the fusion, still held */
  ui_play_select();
  if (S.at < FSC_REVEAL) S.ms = FSC_REVEAL * 1000.0f / FSC_FPS;
  else finish();
  return true;
}
static bool fs_touch(ui_screen* s, float x, float y) {
  (void)x, (void)y;
  return fs_input(s, BTN_ACTION);
}

static void fs_update(ui_screen* s, float dt) {
  (void)s;
  mui_tick(dt);
  S.ms += dt < 100 ? dt : 100; /* the frame that read the pictures and the tune from the card was a long one */
  const int to = (int)(S.ms * FSC_FPS / 1000);
  while (S.at < to && S.at < FSC_END) advance();
  if (S.at >= FSC_REVEAL && !S.cried) {
    S.cried = true;
    ui_play_sound(S.cry);
  }
  if (S.at >= FSC_END) music_back(); /* nothing moves any more: a track starts with a run of card reads (bgm.h) */
}

static void draw_mon(int i, float x, float y, bool mirror, int white, int alpha) {
  const rr_frame* f = menu_sprite_frame(&S.mon[i], (uint32_t)S.ms);
  if (!f) return;
  rr_draw_opts o = RR_DEFAULT_OPTS;
  o.origin_x = o.origin_y = 0.5f;
  if (mirror) o.scale_x = -1;
  o.tint = RR_RGBA(255, 255, 255, alpha);
  rr_set_tone(white, white, white);
  rr_draw(f, x, y, &o);
  rr_set_tone(0, 0, 0);
}

static void draw_top(void) {
  rr_draw_opts o = RR_DEFAULT_OPTS;
  const rr_frame* bg = mui_frame("ifui/fusion", "bg");
  if (bg) {
    o.scale_x = 400.0f / bg->src_w;
    o.scale_y = 240.0f / bg->src_h;
    rr_draw(bg, 0, 0, &o);
  } else rr_rect(0, 0, 400, 240, RR_RGBA(0x60, 0xE8, 0x70, 255));
  const int j = S.at;
  if (j < FSC_SPIN) {
    const rr_frame* dna = mui_frame("ifui/fusion", "splicer");
    if (dna && j < FSC_SPIN * 3 / 4) { /* it goes up and down 10 px, a pixel every 10 frames */
      const int t = j / 10 % 20;
      o = RR_DEFAULT_OPTS;
      o.origin_x = o.origin_y = 0.5f;
      rr_draw(dna, MID_X, MID_Y - 5 + (t < 10 ? t : 20 - t), &o);
    }
    const int white = j < 60 ? 0 : j - 60 + 50 > 255 ? 255 : j - 60 + 50;
    const float dx = S.major * cosf(S.angle), dy = S.minor * sinf(S.angle);
    for (int k = 0; k < 2; k++) { /* the one further back first */
      const int i = (dy > 0) ^ k;
      const float side = i ? -1 : 1;
      draw_mon(i, MID_X + side * dx, MID_Y + side * dy, side * dy < 0, white, 255);
    }
  }
  const int appear = FSC_SPIN * 9 / 10;
  if (j >= appear) {
    int alpha = 255, white = 255;
    float shake = 0;
    if (j < FSC_SPIN) {
      alpha = (j - appear + 1) * 16;
      if (alpha > 255) alpha = 255;
      shake = 1.5f * (float)alpha / 255;
    } else if (j < FSC_SPIN + FSC_SHAKE) shake = 1;
    else if (j < FSC_REVEAL) alpha = 255 * (j - FSC_SPIN - FSC_SHAKE) / FSC_FLASH;
    else white = 0;
    draw_mon(2, MID_X + (j % 6 < 3 ? shake : -shake), MID_Y, false, white, alpha);
  }
  if (j >= FSC_REVEAL && j < FSC_END) {
    const rr_frame* c = mui_frame("ifui/fusion", "confetti");
    const int left = FSC_END - j;
    o = RR_DEFAULT_OPTS;
    o.origin_x = o.origin_y = 0.5f;
    o.scale_x = o.scale_y = 0.5f;
    o.tint = RR_RGBA(255, 255, 255, left < 30 ? 255 * left / 30 : 255);
    if (c) for (int i = 0; i < N_CONFETTI; i++) rr_draw(c, S.confetti[i].x, S.confetti[i].y, &o);
  }
}

static void fs_draw(ui_screen* s, rr_screen which) {
  (void)s;
  if (which == RR_TOP) {
    if (ui_space(UI_PHYS_TOP)) draw_top();
    return;
  }
  if (ui_space(UI_PHYS_BOTTOM)) rr_rect(0, 0, 320, 240, RR_RGBA(0x10, 0x10, 0x18, 255));
  if (!ui_space(UI_BOTTOM_UI)) return;
  ui_window(0, -48, 320, 48, WIN_NORMAL);
  const bool out = S.at >= FSC_REVEAL;
  char line[160];
  if (out) snprintf(line, sizeof line, "Your Pokemon were fused into %s!", S.name);
  else snprintf(line, sizeof line, "The Pokemon are being fused!");
  text_opts o = text_defaults();
  o.wrap_w = 300;
  o.max_lines = 1;
  text_draw(TS_WINDOW, 12, -39, line, &o);
  text_draw(TS_WINDOW, 12, -23, out ? "A: go on" : "A: skip", NULL);
}

static ui_screen g_screen = {.name = "fusion_scene", .flags = UI_OVERLAY, .input = fs_input, .update = fs_update, .draw = fs_draw, .touch = fs_touch};

bool fusion_scene_open(const menu_mon* first, const menu_mon* second, const menu_mon* fused, const char* name, void (*on_done)(void* arg), void* arg) {
  if (!mui_frame("ifui/fusion", "bg")) return false;
  memset(&S, 0, sizeof S);
  const menu_mon* const m[3] = {first, second, fused};
  for (int i = 0; i < 3; i++) {
    if (menu_sprite_load(&S.mon[i], m[i], false)) continue;
    mui_reclaim_images(); /* the icon sheets of the party screen that asked, most likely */
    if (menu_sprite_load(&S.mon[i], m[i], false)) continue;
    while (i--) menu_sprite_free(&S.mon[i]);
    return false;
  }
  snprintf(S.name, sizeof S.name, "%s", name);
  menu_cry_key(fused, S.cry, sizeof S.cry);
  S.step = 0.1f;
  S.accel = 2;
  S.major = 125;
  S.minor = 50;
  uint32_t rng = 0x2545F491u ^ ((uint32_t)fused->species << 12) ^ fused->fusion_species; /* looks only: the run's own numbers are not touched */
#define RND(n) (rng = rng * 1664525u + 1013904223u, (float)((rng >> 16) % 1000) / 1000.0f * (n))
  for (int i = 0; i < N_CONFETTI; i++) {
    const float a = 2 * PI / N_CONFETTI * i + RND(0.5f), v = 2.5f + RND(4);
    S.confetti[i].x = MID_X;
    S.confetti[i].y = MID_Y;
    S.confetti[i].vx = cosf(a) * v;
    S.confetti[i].vy = sinf(a) * v - RND(2);
  }
#undef RND
  S.on_done = on_done;
  S.arg = arg;
  if (bgm_current()[0] && bgm_has("ifui/fusion")) { /* with the music off it stays off */
    snprintf(S.music, sizeof S.music, "%s", bgm_current());
    S.tune = true;
    bgm_play("ifui/fusion");
  }
  ui_push(&g_screen);
  return true;
}

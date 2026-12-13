#include "tod_widget.h"

#include <stdbool.h>
#include <stdio.h>

#include "tween.h"
#include "ui.h"
#include "ui_widgets.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define TURN_MS 2000.0f                                  /* the new icon's middle layer turns in (Bounce.easeOut) */
#define FADE_MS 800.0f                                   /* the old icon fades out (Linear) */
#define HALF_TURN ((float)M_PI / 2)                      /* the +=90 of the tween */
#define TURN_FROM (-90.0f * (3.14f / 180.0f))            /* upstream's setRotation(-90 * (3.14 / 180)): 0.0008 rad short of -pi/2 */

static const char* const TIME_NAME[TOD_COUNT] = {"dawn", "day", "dusk", "night"};
static const char* const LAYER_NAME[3] = {"bg", "mg", "fg"};

static int cur = -1;       /* the time shown (none yet) */
static int before;         /* the time that fades out */
static bool waiting;       /* changed, and not drawn since */
static float el;           /* ms of real time since the animation began */
static float last;         /* ui_now() of the last draw */

void tod_set(int time) {
  if (time < 0 || time >= TOD_COUNT || time == cur) return;
  cur = time;
  before = time > TOD_DAWN ? time - 1 : TOD_NIGHT;
  waiting = true;
}

static void layer(int time, int which, float cx, float cy, float angle, float alpha) {
  char key[40];
  snprintf(key, sizeof key, "images/ui/%s_icon_%s", TIME_NAME[time], LAYER_NAME[which]);
  rr_draw_opts o = RR_DEFAULT_OPTS;
  o.origin_x = o.origin_y = 0.5f;
  o.angle = angle;
  o.tint = RR_RGBA(255, 255, 255, (unsigned)(alpha * 255.0f + 0.5f));
  img_draw_opts(key, NULL, cx, cy, &o);
}

void tod_draw(float cx, float cy) {
  if (cur < 0) return;
  const float now = ui_now();
  if (waiting)
    el = 0;
  else
    el += (now - last) / ui_game_speed();
  waiting = false;
  last = now;

  const float turn = ease(EASE_BOUNCE_OUT, el / TURN_MS) * HALF_TURN;
  const float fade = 1.0f - el / FADE_MS;   /* the old icon's alpha; it is gone from 0 */
  /* upstream's order in the container, after its moveBelow calls: the new bg and mg, the old bg and mg, then the new fg and the old fg */
  layer(cur, 0, cx, cy, 0, 1);
  layer(cur, 1, cx, cy, TURN_FROM + turn, 1);
  if (fade > 0) {
    layer(before, 0, cx, cy, 0, fade);
    layer(before, 1, cx, cy, turn, fade);
  }
  layer(cur, 2, cx, cy, 0, 1);
  if (fade > 0) layer(before, 2, cx, cy, 0, fade);
}

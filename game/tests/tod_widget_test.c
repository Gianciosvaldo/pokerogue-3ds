/* tod_widget_test: the time-of-day widget (source/tod_widget.c), upstream's TimeOfDayWidget (src/ui/containers/time-of-day-widget.ts), over a fake clock and a drawing
 * layer that records every image (key, frame, position, origin, angle, tint).
 *
 *   make tod_widget_test && build/tod_widget_test
 *
 * Checks: nothing is drawn before the first time is set, and a time that is not one of the four is not taken; the images are images/ui/<time>_icon_<layer>, drawn
 * about their middle at the point given; the time before is the one before in the list (dawn before day, night before dawn, whatever the time really was before);
 * the first frame has the old icon whole on top (its middle layer straight, the new one's at -90 degrees); then, in the order upstream's container gives them (new bg, new mg,
 * old bg, old mg, new fg, old fg): the new middle layer turns by Bounce.easeOut over 2000 ms from -90 * (3.14 / 180) radians by a quarter turn (the values below are
 * Phaser's own, worked out by hand at five instants), the old one turns on from 0 by the same amount, the old icon fades linearly over 800 ms and is not drawn once gone;
 * the animation begins at the first draw after the change, not at the change, and goes on from there whether the widget is drawn or not; it runs in real time
 * (a game speed of 2 makes game time pass twice as fast, and the animation does not), with the speed as it is at each draw; the same time again does nothing and a new
 * time starts over, from the middle of an animation too. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "tod_widget.h"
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
const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, 0xFFFFFFFFu};

static float g_now, g_speed = 1;
float ui_now(void) { return g_now; }
float ui_game_speed(void) { return g_speed; }

typedef struct {
  char key[48];
  const char* frame;
  float x, y, ox, oy, sx, sy, angle;
  unsigned tint;
} drawn;
static drawn D[16];
static int n_drawn;
void img_draw_opts(const char* key, const char* frame, float x, float y, const rr_draw_opts* o) {
  if (n_drawn < 16) {
    drawn* d = &D[n_drawn];
    snprintf(d->key, sizeof d->key, "%s", key);
    d->frame = frame;
    d->x = x, d->y = y, d->ox = o->origin_x, d->oy = o->origin_y, d->sx = o->scale_x, d->sy = o->scale_y, d->angle = o->angle;
    d->tint = o->tint;
  }
  n_drawn++;
}

static const float TURN_FROM = -90.0f * (3.14f / 180.0f);   /* upstream's -90 * (3.14 / 180) */
static const float QUARTER = 1.57079632679f;

static void draw_at(float now) {
  g_now = now;
  n_drawn = 0;
  tod_draw(237, 47);
}
static bool near(float a, float b) { return fabsf(a - b) < 1e-5f; }
static unsigned alpha_of(const drawn* d) { return d->tint & 0xFF; }
/* the six images of a frame in the order upstream draws them: new bg, new mg, old bg, old mg, new fg, old fg */
static void keys6(const char* now_t, const char* old_t, const char* want[6]) {
  static char b[6][48];
  const char* layer[6] = {"bg", "mg", "bg", "mg", "fg", "fg"};
  for (int i = 0; i < 6; i++) {
    snprintf(b[i], sizeof b[i], "images/ui/%s_icon_%s", i == 2 || i == 3 || i == 5 ? old_t : now_t, layer[i]);
    want[i] = b[i];
  }
}

int main(void) {
  /* ---- nothing before the first time; a time that is not a time is not taken */
  draw_at(0);
  CHECK(n_drawn == 0, "drawn before any time: %d", n_drawn);
  tod_set(-1);
  tod_set(4);
  tod_set(99);
  draw_at(10);
  CHECK(n_drawn == 0, "drawn after times that are not times: %d", n_drawn);

  /* ---- the first time: day, the old icon is dawn's; first frame at 1000 ms, not at the change */
  tod_set(TOD_DAY);
  draw_at(1000);
  CHECK(n_drawn == 6, "first frame draws %d images", n_drawn);
  const char* want[6];
  keys6("day", "dawn", want);
  for (int i = 0; i < 6 && i < n_drawn; i++) {
    CHECK(!strcmp(D[i].key, want[i]), "image %d is %s, wanted %s", i, D[i].key, want[i]);
    CHECK(D[i].frame == NULL, "image %d has a frame", i);
    CHECK(D[i].x == 237 && D[i].y == 47, "image %d at (%f, %f)", i, (double)D[i].x, (double)D[i].y);
    CHECK(D[i].ox == 0.5f && D[i].oy == 0.5f && D[i].sx == 1 && D[i].sy == 1, "image %d origin/scale", i);
    CHECK((D[i].tint >> 8) == 0xFFFFFF && alpha_of(&D[i]) == 255, "image %d tint %08x", i, D[i].tint);
    CHECK(i == 1 ? near(D[i].angle, TURN_FROM) : D[i].angle == 0, "image %d angle %f", i, (double)D[i].angle);
  }

  /* ---- the turn: Bounce.Out at 0.2, 0.5, 0.9, 0.95 of 2000 ms is 0.3025, 0.765625, 0.988125, 0.984531 */
  const float at[4] = {400, 1000, 1800, 1900};
  const float bounce[4] = {0.3025f, 0.765625f, 0.988125f, 0.9845313f};
  for (int k = 0; k < 4; k++) {
    draw_at(1000 + at[k]);
    const float turn = bounce[k] * QUARTER;
    const float fade = at[k] < 800 ? 1.0f - at[k] / 800.0f : 0.0f;
    CHECK(near(D[1].angle, TURN_FROM + turn), "at %.0f ms the new middle layer is at %f, wanted %f", (double)at[k], (double)D[1].angle, (double)(TURN_FROM + turn));
    if (fade > 0) {
      CHECK(n_drawn == 6, "at %.0f ms %d images", (double)at[k], n_drawn);
      CHECK(near(D[3].angle, turn), "at %.0f ms the old middle layer is at %f, wanted %f", (double)at[k], (double)D[3].angle, (double)turn);
      const unsigned a = (unsigned)(fade * 255.0f + 0.5f);
      CHECK(alpha_of(&D[2]) == a && alpha_of(&D[3]) == a && alpha_of(&D[5]) == a, "at %.0f ms the old icon's alpha %u %u %u, wanted %u", (double)at[k], alpha_of(&D[2]), alpha_of(&D[3]), alpha_of(&D[5]), a);
      CHECK(alpha_of(&D[0]) == 255 && alpha_of(&D[1]) == 255 && alpha_of(&D[4]) == 255, "at %.0f ms the new icon is not whole", (double)at[k]);
    } else {
      CHECK(n_drawn == 3, "at %.0f ms (the old icon gone) %d images", (double)at[k], n_drawn);
      CHECK(!strcmp(D[0].key, "images/ui/day_icon_bg") && !strcmp(D[1].key, "images/ui/day_icon_mg") && !strcmp(D[2].key, "images/ui/day_icon_fg"), "the three images of the new time: %s %s %s", D[0].key, D[1].key, D[2].key);
      CHECK(D[2].angle == 0 && D[0].angle == 0, "the other layers do not turn");
    }
  }
  /* the fade: half way (400 ms) is alpha 128, at 799 ms nearly nothing, at 800 ms the icon is not drawn */
  draw_at(1000 + 400);
  CHECK(alpha_of(&D[2]) == 128, "half way the alpha is %u", alpha_of(&D[2]));
  draw_at(1000 + 799);
  CHECK(n_drawn == 6 && alpha_of(&D[2]) == 0, "at 799 ms: %d images, alpha %u", n_drawn, n_drawn > 2 ? alpha_of(&D[2]) : 999u);
  draw_at(1000 + 800);
  CHECK(n_drawn == 3, "at 800 ms %d images", n_drawn);
  /* at the end of the turn and for ever after the middle layer is where upstream leaves it: a quarter turn from -90 * (3.14 / 180), 0.0008 rad over 0 */
  draw_at(1000 + 2000);
  CHECK(near(D[1].angle, TURN_FROM + QUARTER) && D[1].angle > 0 && D[1].angle < 0.001f, "at the end the middle layer is at %f", (double)D[1].angle);
  draw_at(1000 + 60000);
  CHECK(near(D[1].angle, TURN_FROM + QUARTER) && n_drawn == 3, "a minute on: %f, %d images", (double)D[1].angle, n_drawn);

  /* ---- the same time again does nothing (the turn goes on, nothing starts over), and neither does a time that is not one */
  draw_at(61000 + 0);   /* el stays far past the end */
  tod_set(TOD_DAY);
  draw_at(61100);
  CHECK(n_drawn == 3, "after the same time again %d images", n_drawn);
  tod_set(-1);
  tod_set(4);
  tod_set(1000);
  draw_at(61200);
  CHECK(n_drawn == 3 && !strcmp(D[0].key, "images/ui/day_icon_bg") && !strcmp(D[2].key, "images/ui/day_icon_fg"), "after times that are not times: %d images, %s", n_drawn, n_drawn ? D[0].key : "-");

  /* ---- the time before is the one before in the list: dusk after day, night after dusk, dawn after night, day after dawn ... */
  const int order[5] = {TOD_DUSK, TOD_NIGHT, TOD_DAWN, TOD_DAY, TOD_DUSK};
  const char* names[4] = {"dawn", "day", "dusk", "night"};
  const char* olds[5] = {"day", "dusk", "night", "dawn", "day"};
  for (int k = 0; k < 5; k++) {
    tod_set(order[k]);
    draw_at(70000.0f + 10000.0f * (float)k);
    CHECK(n_drawn == 6, "time %s: %d images", names[order[k]], n_drawn);
    keys6(names[order[k]], olds[k], want);
    for (int i = 0; i < 6 && i < n_drawn; i++) CHECK(!strcmp(D[i].key, want[i]), "time %s image %d is %s, wanted %s", names[order[k]], i, D[i].key, want[i]);
    CHECK(near(D[1].angle, TURN_FROM) && D[3].angle == 0, "time %s starts at rest", names[order[k]]);
  }
  /* a jump of biome (the Abyss is always night) keeps upstream's rule: the one before in the list, not the real one before */
  tod_set(TOD_DAY);
  tod_set(TOD_NIGHT);
  draw_at(200000);
  keys6("night", "dusk", want);
  CHECK(!strcmp(D[0].key, want[0]) && !strcmp(D[2].key, want[2]) && !strcmp(D[3].key, want[3]), "day to night: %s %s", D[0].key, D[2].key);
  /* night is not "before" anything but dawn... and dawn's is night's */
  tod_set(TOD_DAWN);
  draw_at(300000);
  CHECK(!strcmp(D[2].key, "images/ui/night_icon_bg") && !strcmp(D[0].key, "images/ui/dawn_icon_bg"), "dawn: %s over %s", D[0].key, D[2].key);

  /* ---- the animation begins at the first draw after the change, then goes on whether it is drawn or not */
  tod_set(TOD_DAY);   /* at game time 300000 */
  draw_at(305000);    /* first draw, 5 s later: still the start */
  CHECK(n_drawn == 6 && near(D[1].angle, TURN_FROM) && alpha_of(&D[2]) == 255, "the first draw is the start (%d images, angle %f, alpha %u)", n_drawn, (double)D[1].angle, alpha_of(&D[2]));
  draw_at(305400);
  CHECK(alpha_of(&D[2]) == 128, "400 ms on the alpha is %u", alpha_of(&D[2]));
  draw_at(307000);    /* not drawn between: 2 s since the start, the turn is done and the old icon gone */
  CHECK(n_drawn == 3 && near(D[1].angle, TURN_FROM + QUARTER), "after a gap the animation went on (%d images, %f)", n_drawn, (double)D[1].angle);

  /* ---- a new time starts over, from the middle of an animation too */
  tod_set(TOD_DUSK);
  draw_at(310000);
  tod_draw(0, 0);     /* a second draw in the same frame adds nothing */
  draw_at(310200);
  CHECK(alpha_of(&D[2]) == 191 && n_drawn == 6, "200 ms into dusk the old icon's alpha is %u (%d images)", alpha_of(&D[2]), n_drawn);
  tod_set(TOD_NIGHT);
  draw_at(310300);
  CHECK(n_drawn == 6 && alpha_of(&D[2]) == 255 && near(D[1].angle, TURN_FROM) && !strcmp(D[0].key, "images/ui/night_icon_bg"), "a new time while one plays starts over: %d images, alpha %u", n_drawn, alpha_of(&D[2]));

  /* ---- real time: the game speed does not hurry the animation */
  g_speed = 2;
  tod_set(TOD_DAWN);
  draw_at(400000);                       /* the start */
  draw_at(400000 + 800);                 /* 800 ms of game time at twice the speed: 400 ms */
  CHECK(alpha_of(&D[2]) == 128, "at speed 2, 800 ms of game time: alpha %u", alpha_of(&D[2]));
  g_speed = 4;                           /* changed meanwhile: the next 400 ms of game time are 100 ms */
  draw_at(400000 + 1200);
  CHECK(alpha_of(&D[2]) == (unsigned)((1.0f - 500.0f / 800.0f) * 255.0f + 0.5f), "after the speed changed: alpha %u", alpha_of(&D[2]));
  g_speed = 1;

  printf("tod widget: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

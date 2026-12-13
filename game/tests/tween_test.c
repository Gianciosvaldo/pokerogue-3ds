/* tween_test: the Bounce.Out ease of source/tween.c (EASE_BOUNCE_OUT, the rotation of the time-of-day widget) against Phaser's own Phaser.Math.Easing.Bounce.Out.
 *
 *   make tween_test && build/tween_test [fixtures/bounce-reference.txt]
 *
 * Checks: the fixture (tools/bounce-reference.mjs: Phaser's function at 401 evenly spaced points and on both sides of each of its three joins) is read in full;
 * the C version is within 1e-6 of it at every point; it starts at 0 and ends at 1; it is continuous at its three joins; it touches 1 at the three joins
 * (the bounces), and falls back to the heights the bounces have (0.75, 0.9375, 0.984375 at their middles); values of t outside 0..1 are clamped as for every ease
 * of the file. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tween.h"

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

int main(int argc, char** argv) {
  const char* path = argc > 1 ? argv[1] : "fixtures/bounce-reference.txt";
  FILE* f = fopen(path, "r");
  if (!f) {
    printf("cannot open %s\n", path);
    return 2;
  }
  char line[256];
  int rows = 0;
  double worst = 0;
  while (fgets(line, sizeof line, f)) {
    if (line[0] == '#') continue;
    double t, want;
    if (sscanf(line, "%lf %lf", &t, &want) != 2) {
      CHECK(0, "unreadable row: %s", line);
      continue;
    }
    rows++;
    const double got = (double)ease(EASE_BOUNCE_OUT, (float)t);
    const double err = fabs(got - want);
    if (err > worst) worst = err;
    CHECK(err <= 1e-6, "ease(BOUNCE_OUT, %.10f) = %.9f, Phaser %.9f", t, got, want);
  }
  fclose(f);
  CHECK(rows == 410, "the fixture has %d rows", rows);

  CHECK(ease(EASE_BOUNCE_OUT, 0) == 0, "starts at %f", (double)ease(EASE_BOUNCE_OUT, 0));
  CHECK(ease(EASE_BOUNCE_OUT, 1) == 1, "ends at %f", (double)ease(EASE_BOUNCE_OUT, 1));
  CHECK(ease(EASE_BOUNCE_OUT, -0.5f) == 0 && ease(EASE_BOUNCE_OUT, 2) == 1, "outside 0..1 it is clamped");

  /* the joins: the curve is continuous there, and each bounce lands on 1 */
  const float joins[3] = {1 / 2.75f, 2 / 2.75f, 2.5f / 2.75f};
  for (int i = 0; i < 3; i++) {
    const float lo = ease(EASE_BOUNCE_OUT, joins[i] - 1e-4f), hi = ease(EASE_BOUNCE_OUT, joins[i] + 1e-4f);
    CHECK(fabsf(hi - lo) < 3e-3f, "join %d: %f then %f", i, (double)lo, (double)hi);
    CHECK(fabsf(ease(EASE_BOUNCE_OUT, joins[i]) - 1.0f) < 1e-5f, "join %d is %f", i, (double)ease(EASE_BOUNCE_OUT, joins[i]));
  }
  /* the middle of each bounce is its lowest point: 0.75, 0.9375, 0.984375 */
  const float mids[3] = {1.5f / 2.75f, 2.25f / 2.75f, 2.625f / 2.75f};
  const float lows[3] = {0.75f, 0.9375f, 0.984375f};
  for (int i = 0; i < 3; i++) CHECK(fabsf(ease(EASE_BOUNCE_OUT, mids[i]) - lows[i]) < 1e-6f, "bounce %d bottoms at %f", i, (double)ease(EASE_BOUNCE_OUT, mids[i]));

  printf("tween: %d checks, %d failed (%d reference rows, worst error %.2e)\n", checks, failed, rows, worst);
  return failed ? 1 : 0;
}

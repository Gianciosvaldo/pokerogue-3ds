/* quit_chord_test: the START + SELECT exit (include/quit_chord.h): both buttons have to stay down for QUIT_CHORD_MS.
 *
 *   make quit_chord_test && build/quit_chord_test
 */
#include "quit_chord.h"

#include <stdio.h>

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

int main(void)
{
  quit_chord c;
  quit_chord_reset(&c);

  /* nothing down: never */
  for (float t = 0; t < 5000; t += 16) CHECK(!quit_chord_update(&c, false, t));

  /* a quick press of both (the old behaviour quit here) does not quit */
  CHECK(!quit_chord_update(&c, true, 10000));
  CHECK(!quit_chord_update(&c, true, 10016));
  CHECK(!quit_chord_update(&c, false, 10032));

  /* held until just before the limit: no; at the limit: yes */
  quit_chord_reset(&c);
  CHECK(!quit_chord_update(&c, true, 20000));
  CHECK(!quit_chord_update(&c, true, 20000 + QUIT_CHORD_MS - 1));
  CHECK(quit_chord_update(&c, true, 20000 + QUIT_CHORD_MS));
  CHECK(quit_chord_update(&c, true, 20000 + QUIT_CHORD_MS + 16));

  /* letting go of either one starts over: a gap of one frame near the end needs the whole time again */
  quit_chord_reset(&c);
  CHECK(!quit_chord_update(&c, true, 30000));
  CHECK(!quit_chord_update(&c, true, 30000 + QUIT_CHORD_MS - 16));
  CHECK(!quit_chord_update(&c, false, 30000 + QUIT_CHORD_MS));
  CHECK(!quit_chord_update(&c, true, 30000 + QUIT_CHORD_MS + 16));
  CHECK(!quit_chord_update(&c, true, 30000 + 2 * QUIT_CHORD_MS));
  CHECK(quit_chord_update(&c, true, 30000 + QUIT_CHORD_MS + 16 + QUIT_CHORD_MS));

  /* the time base starts anywhere, including 0 */
  quit_chord_reset(&c);
  CHECK(!quit_chord_update(&c, true, 0));
  CHECK(!quit_chord_update(&c, true, QUIT_CHORD_MS - 1));
  CHECK(quit_chord_update(&c, true, QUIT_CHORD_MS));

  printf("quit_chord_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

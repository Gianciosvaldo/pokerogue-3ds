/* The app's own exit: START + SELECT held together. A quick press of both used to quit at once, from anywhere: in a battle SELECT is held to
 * see the stat changes and START opens the Save and Quit menu, so reaching for the menu with SELECT still down threw the wave away.
 * Both now have to stay down for QUIT_CHORD_MS; letting go of either one starts over. */
#ifndef QUIT_CHORD_H
#define QUIT_CHORD_H

#include <stdbool.h>

#define QUIT_CHORD_MS 1500.0f

typedef struct {
  float since;   /* real ms at which both went down, negative while they are not both down */
} quit_chord;

static inline void quit_chord_reset(quit_chord *c) { c->since = -1.0f; }

/* Call once per frame with whether both buttons are down and the real time in ms; true once they have been down for QUIT_CHORD_MS */
static inline bool quit_chord_update(quit_chord *c, bool both_down, float now_ms)
{
  if (!both_down) { c->since = -1.0f; return false; }
  if (c->since < 0.0f) c->since = now_ms;
  return now_ms - c->since >= QUIT_CHORD_MS;
}

#endif

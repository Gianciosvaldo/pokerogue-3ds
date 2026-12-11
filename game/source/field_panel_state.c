/* The panel's state: see field_panel.h. No drawing and no words here, so the run driver (run_screen.c) can keep it without the screen. */
#include <string.h>

#include "field_panel.h"

static fp_state g_state;

void fp_state_of(const pr_battle* bt, fp_state* out) {
  memset(out, 0, sizeof *out);
  if (!bt) return;
  out->weather = bt->weather;
  out->weather_left = bt->weather_turns_left;
  out->weather_max = bt->weather_max_duration;
  out->terrain = bt->terrain;
  out->terrain_left = bt->terrain_turns_left;
  out->terrain_max = bt->terrain_max_duration;
  for (int i = 0; i < bt->n_arena_tags && i < PR_MAX_ARENA_TAGS; i++) {
    const pr_arena_tag* t = &bt->arena_tags[i];
    fp_tag* o = &out->tags[out->n_tags++];
    o->type = t->type;
    o->side = t->side;
    o->turns_left = t->turn_count;
    o->max_duration = t->max_duration;
    o->layers = t->layers;
  }
}

void fp_set_state(const fp_state* st) {
  if (st) g_state = *st;
  else memset(&g_state, 0, sizeof g_state);
}

void fp_snapshot(const pr_battle* bt) { fp_state_of(bt, &g_state); }

const fp_state* fp_current(void) { return &g_state; }

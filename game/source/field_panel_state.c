/* The panel's state: see field_panel.h. No drawing and no words here, so the run driver (run_screen.c) can keep it without the screen. */
#include <stdio.h>
#include <string.h>

#include "field_panel.h"

static fp_state g_state;

/* What each foe has been seen to use, kept over the settles of a battle, by Pokemon.id (battle-flyout.ts keeps it per flyout, one per foe). The newest
 * TRACK_MAX foes are kept: a trainer has six Pokemon, a double wave two, so the oldest is only forgotten past that. */
#define TRACK_MAX 16
typedef struct {
  uint32_t id;
  int n;
  struct { uint16_t move; uint8_t used; } m[FP_FOE_MOVES];
} track;
static track g_track[TRACK_MAX];
static int g_n_track;

static track* track_of(uint32_t id) {
  for (int i = 0; i < g_n_track; i++)
    if (g_track[i].id == id) return &g_track[i];
  if (g_n_track == TRACK_MAX) {
    memmove(g_track, g_track + 1, (TRACK_MAX - 1) * sizeof g_track[0]);
    g_n_track--;
  }
  track* t = &g_track[g_n_track++];
  memset(t, 0, sizeof *t);
  t->id = id;
  return t;
}

/* A foe on the field as the panel shows it: its moves with PP used above 0 are seen (and stay seen, as upstream keeps a move listed after a Leppa Berry
 * brings its PP back; Struggle takes no PP so it never is), a seen move shows the PP used it has now, or the last it had if the Pokemon no longer has the
 * move (a Transform ended). A foe that has fainted and is not replaced yet is not on the field. */
static void read_foe(const pr_pokemon* p, const char* name, fp_foe* out) {
  memset(out, 0, sizeof *out);
  if (!p || !p->on_field || p->hp <= 0) return;
  out->present = true;
  out->id = p->id;
  snprintf(out->name, sizeof out->name, "%s", name ? name : "");
  track* t = track_of(p->id);
  const uint16_t* moves = PR_MOVES(p);
  const uint8_t* used = PR_PP_USED(p);
  const int n = PR_N_MOVES(p) < 4 ? PR_N_MOVES(p) : 4;
  for (int i = 0; i < n; i++) {
    if (moves[i] == 0 || moves[i] >= PR_MOVE_COUNT) continue;
    int k = 0;
    while (k < t->n && t->m[k].move != moves[i]) k++;
    if (k < t->n) t->m[k].used = used[i];
    else if (used[i] > 0 && t->n < FP_FOE_MOVES) {
      t->m[t->n].move = moves[i];
      t->m[t->n].used = used[i];
      t->n++;
    }
  }
  for (int k = 0; k < t->n; k++) {
    out->moves[k] = (fp_foe_move){t->m[k].move, t->m[k].used, (uint8_t)pr_moves[t->m[k].move].pp};   /* 1..40 for every move but id 0, which is skipped above */
  }
  out->n_moves = t->n;
}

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

void fp_snapshot(const pr_battle* bt, const char* name2, const char* name3) {
  fp_state_of(bt, &g_state);
  if (!bt) return;
  read_foe(bt->field[2], name2, &g_state.foes[0]);
  read_foe(bt->field[3], name3, &g_state.foes[1]);
}

void fp_set_halves(int foe, int species, int fusion_species) {
  if (foe < 0 || foe >= FP_FOES) return;
  g_state.foes[foe].species = species;
  g_state.foes[foe].fusion_species = fusion_species;
}

void fp_new_battle(void) { g_n_track = 0; }   /* track_of clears a record when it takes it */

const fp_state* fp_current(void) { return &g_state; }

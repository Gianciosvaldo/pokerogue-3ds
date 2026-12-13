/* An enemy's switch-in whose Pokemon is no longer in the battle (battle_events.c, be_view.earlier_enemy_party).
 * A trainer's last turn can hold a switch-in (the AI swaps, or sends out the next one, and it faints to Stealth Rock) and then end the battle;
 * at every tenth wave there is no reward screen, so the same batch goes on into the next wave and bt and the run already hold ITS enemy.
 * The switch-in's Pokemon (the snapshot's id) is then looked for in the party the app kept before the answer:
 *   1  without the kept party the Pokemon is not found (the stand-in: level 1), counted in view->not_found
 *   2  with it: found by its id, its own level and name, nothing counted, view->sent points at it
 *   3  a Pokemon bt still holds is the one used (the kept party is the second place to look)
 *   4  a snapshot without a known id does not look there (the appearance lookup could pick another trainer's Pokemon)
 *   5  an id that is nowhere is still counted
 *   6  the player's side never looks there
 * Host consistency of the converter, not an upstream comparison. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "battle_events.h"
#include "battle_setup.h"
#include "battle_view.h"
#include "pr/battle.h"
#include "pr/engine.h"
#include "pr/events.h"
#include "pr_enums.h"

const char* i18n_language(void) { return "en"; }
const char* i18n_species_name(int id) {
  static char name[32];
  snprintf(name, sizeof name, "Species_%d", id);
  return name;
}
char* pak_read(const char* key, size_t* len) {
  (void)key;
  if (len) *len = 0;
  return NULL;
}
void bv_play(const bv_event* ev, int n, void (*on_done)(void*), void* arg) { (void)ev; (void)n; (void)on_done; (void)arg; }

static int checks;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "enemy switch-in FAIL line %d: %s\n", __LINE__, #x); exit(1); } checks++; } while (0)

static const bv_event* summon_of(const bv_event* out, int n, int battler) {
  for (int i = 0; i < n; i++)
    if (out[i].type == BEV_SUMMON && out[i].battler == battler) return &out[i];
  return NULL;
}

static pr_event switch_in(int battler, const pr_pokemon* p, bool id_known) {
  pr_event e;
  memset(&e, 0, sizeof e);
  e.type = PR_EV_SWITCH_IN;
  e.battler = battler;
  e.target = -1;
  e.field[battler] = (pr_event_field){.species = p->species, .hp = p->stats[STAT_HP], .max_hp = p->stats[STAT_HP], .visible = true,
                                      .party_slot = 0, .pokemon_id = p->id, .pokemon_id_known = id_known};
  return e;
}

static void fresh(be_view* v) {
  memset(v, 0, sizeof *v);
  v->present[0] = true;
  v->mon[0] = (bv_mon){.species = SPECIES_ID_BLAZIKEN, .hp = 100, .max_hp = 100};
}

int main(void) {
  static bs_battle b;
  int pm[] = {MOVE_ID_TACKLE}, em[] = {MOVE_ID_SPLASH};
  bs_begin(&b, BIOME_ID_PLAINS, 30, "enemy_switch_in");
  bs_add(&b, 0, SPECIES_ID_BLAZIKEN, 50, pm, 1);
  pr_pokemon* next_wave = bs_add(&b, 1, SPECIES_ID_ZIGZAGOON, 20, em, 1);   /* the next wave's enemy: all bt holds now */
  next_wave->id = 4263;

  /* the trainer's team of the wave that ended: copies, as the app keeps them */
  static pr_pokemon old[2];
  old[0] = *next_wave;
  old[1] = *next_wave;
  old[0].species = SPECIES_ID_LUXRAY;
  old[0].level = 38;
  old[0].id = 1068344367;
  old[1].species = SPECIES_ID_ZERAORA;
  old[1].level = 40;
  old[1].id = 1315275140;
  const pr_pokemon* earlier[2] = {&old[0], &old[1]};

  be_view v;
  bv_event out[16];
  pr_event ev[2];
  int n;
  const bv_event* s;

  /* 1: nothing kept: not found */
  fresh(&v);
  ev[0] = switch_in(2, &old[0], true);
  n = be_convert_events(&b.bt, ev, 1, false, &v, out, 16);
  s = summon_of(out, n, 2);
  CHECK(s && s->mon);
  CHECK(v.not_found == 1 && v.sent[1] == NULL && s->mon->level == 1);

  /* 2: the kept party: found by its id, two switch-ins of one batch (the AI swaps, then the swapped one comes back) */
  fresh(&v);
  v.earlier_enemy_party = earlier;
  v.n_earlier_enemy_party = 2;
  ev[0] = switch_in(2, &old[0], true);
  ev[1] = switch_in(2, &old[1], true);
  n = be_convert_events(&b.bt, ev, 2, false, &v, out, 16);
  CHECK(v.not_found == 0);
  s = summon_of(out, n, 2);
  CHECK(s && s->mon && s->mon->level == 38 && s->mon->pokemon_id == 1068344367 && s->mon->species == SPECIES_ID_LUXRAY);
  CHECK(v.sent[1] == &old[1]);   /* the last one sent out */
  int summons = 0;
  for (int i = 0; i < n; i++) summons += out[i].type == BEV_SUMMON && out[i].battler == 2;
  CHECK(summons == 2);
  for (int i = 0, seen = 0; i < n; i++)
    if (out[i].type == BEV_SUMMON && out[i].battler == 2 && ++seen == 2)
      CHECK(out[i].mon->level == 40 && out[i].mon->pokemon_id == 1315275140 && out[i].mon->species == SPECIES_ID_ZERAORA);

  /* 3: bt's own enemy is found first (the kept party holds another Pokemon with the same id: the older one must not win) */
  fresh(&v);
  static pr_pokemon same_id;
  same_id = old[0];
  same_id.id = next_wave->id;
  same_id.level = 77;
  const pr_pokemon* kept_same[1] = {&same_id};
  v.earlier_enemy_party = kept_same;
  v.n_earlier_enemy_party = 1;
  ev[0] = switch_in(2, next_wave, true);
  n = be_convert_events(&b.bt, ev, 1, false, &v, out, 16);
  CHECK(v.not_found == 0 && v.sent[1] == next_wave);
  s = summon_of(out, n, 2);
  CHECK(s && s->mon && s->mon->level == 20);

  /* 4: no known id: the kept party is not looked in */
  fresh(&v);
  v.earlier_enemy_party = earlier;
  v.n_earlier_enemy_party = 2;
  ev[0] = switch_in(2, &old[0], false);
  ev[0].field[2].party_slot = -1;   /* (a slot would be the old lookup's last resort: any Pokemon of bt's party) */
  n = be_convert_events(&b.bt, ev, 1, false, &v, out, 16);
  CHECK(v.not_found == 1 && v.sent[1] == NULL);

  /* 5: an id that is in neither party: counted */
  fresh(&v);
  v.earlier_enemy_party = earlier;
  v.n_earlier_enemy_party = 2;
  static pr_pokemon stranger;
  stranger = old[0];
  stranger.id = 99;
  ev[0] = switch_in(2, &stranger, true);
  n = be_convert_events(&b.bt, ev, 1, false, &v, out, 16);
  CHECK(v.not_found == 1 && v.sent[1] == NULL);

  /* 6: the player's side: an id of the kept ENEMY party is not found there */
  fresh(&v);
  v.earlier_enemy_party = earlier;
  v.n_earlier_enemy_party = 2;
  ev[0] = switch_in(0, &old[0], true);
  n = be_convert_events(&b.bt, ev, 1, false, &v, out, 16);
  CHECK(v.not_found == 1 && v.sent[0] == NULL);

  printf("enemy switch-in test: %d checks passed\n", checks);
  return 0;
}

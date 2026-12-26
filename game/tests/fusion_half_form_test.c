/* The second Pokemon of a fusion changes form on the field (PR_DEV_FUSION_ABILITIES: Schooling, Zen Mode...): the form lands on fusion_form,
 * which the events' snapshots do not carry, so the converter (battle_events.c) tells the screen once the turn's events are over. Real turns through
 * battle-core, converted: an enemy and a player Pokemon fused with a Wishiwashi that turns Solo at the end of the turn (25% HP or less) and
 * back to School (more than 25% and level 20 or more), a Darmanitan that turns Zen at half HP, and the cases where nothing is said (no form
 * change, a first Pokemon that is the Wishiwashi).
 * make fusion_half_form_test && build/fusion_half_form_test */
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
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "fusion_half_form FAIL line %d: %s\n", __LINE__, #x); exit(1); } checks++; } while (0)
#define CHECK_EQ(a, b) do { long va_ = (long)(a), vb_ = (long)(b); if (va_ != vb_) { \
    fprintf(stderr, "fusion_half_form FAIL line %d: %s == %s (%ld vs %ld)\n", __LINE__, #a, #b, va_, vb_); exit(1); } checks++; } while (0)

enum { PLAYER_SIDE = 0, ENEMY_SIDE = 1 };

/* A battle with a Pikachu (or the fused one) on each side. `fused_side`'s lead is `first` fused with `second` in form `second_form`, with the ability
 * of the second one (a fusion's ability is the second one's) and `hp_percent` of its HP; the other side is a Pikachu that only uses Growl or Splash. */
static void setup(bs_battle* b, const char* seed, int fused_side, int first, int second, int second_form, int level, int hp_percent, int ability_index) {
  bs_begin(b, BIOME_ID_SEA, 5, seed);
  b->bt.deviations = PR_DEV_FUSION_ABILITIES;
  int quiet[] = {MOVE_ID_GROWL, MOVE_ID_SPLASH, MOVE_ID_SPLASH, MOVE_ID_SPLASH};
  pr_pokemon* fused = NULL;
  for (int side = 0; side < 2; side++) {
    const bool is_fused = side == fused_side;
    pr_pokemon* p = bs_add(b, side, is_fused ? first : SPECIES_ID_PIKACHU, is_fused ? level : 40, quiet, 4);
    CHECK(p != NULL);
    if (is_fused) fused = p;
  }
  fused->fusion_species = (uint16_t)second;
  fused->fusion_form = (uint8_t)second_form;
  fused->fusion_gender = 0;
  fused->fusion_ability_index = (int8_t)ability_index;
  const pr_form* half = pr_pokemon_fusion_form(fused);
  fused->base_ability = fused->ability = ability_index == 2 ? half->ability_hidden : ability_index == 1 ? half->ability2 : half->ability1;
  pr_update_passive(&b->bt, fused);
  pr_calculate_stats(&b->bt, fused);
  fused->hp = fused->stats[STAT_HP] * hp_percent / 100;
  if (fused->hp < 1) fused->hp = 1;
}

/* One turn run and converted from what the screen showed before it; the form-change events for the fused side's slot come back */
static int turn_with(bs_battle* b, int slot, bv_event* out, int* n_out) {
  bv_mon player = {0}, enemy = {0};
  be_mon(&b->bt, b->bt.field[0], &player);
  be_mon(&b->bt, b->bt.field[2], &enemy);
  bs_turn_fight(b, slot);
  *n_out = be_convert(&b->bt, &b->eng, &player, &enemy, out, 512);
  return bs_outcome(b);
}

static int turn(bs_battle* b, bv_event* out, int* n_out) { return turn_with(b, 0, out, n_out); }

static int count_form_changes(const bv_event* out, int n, int battler) {
  int found = 0;
  for (int i = 0; i < n; i++)
    if (out[i].type == BEV_FORM_CHANGE && out[i].battler == battler) found++;
  return found;
}
static const bv_event* form_change(const bv_event* out, int n, int battler) {
  for (int i = 0; i < n; i++)
    if (out[i].type == BEV_FORM_CHANGE && out[i].battler == battler) return &out[i];
  return NULL;
}

int main(void) {
  static bs_battle b;
  static bv_event out[512];
  int n;

  /* an enemy Pikachu/Wishiwashi in School form at 20% HP turns Solo at the end of the turn (Schooling under a quarter) */
  setup(&b, "fhf-enemy-solo", ENEMY_SIDE, SPECIES_ID_PIKACHU, SPECIES_ID_WISHIWASHI, 1, 30, 20, 0);
  CHECK_EQ(b.bt.field[2]->ability, ABILITY_ID_SCHOOLING);
  turn(&b, out, &n);
  CHECK_EQ(b.bt.field[2]->fusion_form, 0);                       /* the run: Solo */
  CHECK_EQ(b.bt.field[2]->form, 0);
  CHECK_EQ(count_form_changes(out, n, 2), 1);                    /* the screen is told, once */
  const bv_event* e = form_change(out, n, 2);
  CHECK(e && e->mon);
  CHECK_EQ(e->a, SPECIES_ID_PIKACHU);                            /* the first Pokemon's species and form (unchanged) */
  CHECK_EQ(e->b, 0);
  CHECK_EQ(e->mon->species, SPECIES_ID_PIKACHU);
  CHECK_EQ(e->mon->fusion_species, SPECIES_ID_WISHIWASHI);       /* the look it has now: the second Pokemon in its Solo form */
  CHECK_EQ(e->mon->fusion_form, 0);
  CHECK(e->mon->n_types >= 1);
  CHECK_EQ(count_form_changes(out, n, 0), 0);                    /* the other side is not told anything */

  /* the same Pokemon at 100% HP in Solo form (level 30) turns School at the end of the turn */
  setup(&b, "fhf-enemy-school", ENEMY_SIDE, SPECIES_ID_PIKACHU, SPECIES_ID_WISHIWASHI, 0, 30, 100, 0);
  turn(&b, out, &n);
  CHECK_EQ(b.bt.field[2]->fusion_form, 1);
  CHECK_EQ(count_form_changes(out, n, 2), 1);
  e = form_change(out, n, 2);
  CHECK(e && e->mon && e->mon->fusion_species == SPECIES_ID_WISHIWASHI && e->mon->fusion_form == 1);

  /* nothing changes: School at 100% HP stays School, and nothing is said */
  setup(&b, "fhf-enemy-stays", ENEMY_SIDE, SPECIES_ID_PIKACHU, SPECIES_ID_WISHIWASHI, 1, 30, 100, 0);
  turn(&b, out, &n);
  CHECK_EQ(b.bt.field[2]->fusion_form, 1);
  CHECK_EQ(count_form_changes(out, n, 2), 0);

  /* under level 20 it is Solo whatever its HP: a School one at 100% HP turns Solo */
  setup(&b, "fhf-enemy-young", ENEMY_SIDE, SPECIES_ID_PIKACHU, SPECIES_ID_WISHIWASHI, 1, 12, 100, 0);
  turn(&b, out, &n);
  CHECK_EQ(b.bt.field[2]->fusion_form, 0);
  CHECK_EQ(count_form_changes(out, n, 2), 1);

  /* the player's side the same way (the battler is the player's slot) */
  setup(&b, "fhf-player-solo", PLAYER_SIDE, SPECIES_ID_PIKACHU, SPECIES_ID_WISHIWASHI, 1, 30, 20, 0);
  turn(&b, out, &n);
  CHECK_EQ(b.bt.field[0]->fusion_form, 0);
  CHECK_EQ(count_form_changes(out, n, 0), 1);
  CHECK_EQ(count_form_changes(out, n, 2), 0);
  e = form_change(out, n, 0);
  CHECK(e && e->mon && e->mon->fusion_species == SPECIES_ID_WISHIWASHI && e->mon->fusion_form == 0);

  /* another form-changing ability on the second half: Zen Mode, a Darmanitan at 40% HP turns Zen (form 1) at the end of the turn */
  setup(&b, "fhf-zen", ENEMY_SIDE, SPECIES_ID_PIKACHU, SPECIES_ID_DARMANITAN, 0, 40, 40, 2);
  CHECK_EQ(b.bt.field[2]->ability, ABILITY_ID_ZEN_MODE);
  turn(&b, out, &n);
  CHECK_EQ(b.bt.field[2]->fusion_form, 1);
  CHECK_EQ(count_form_changes(out, n, 2), 1);
  e = form_change(out, n, 2);
  CHECK(e && e->mon && e->mon->fusion_species == SPECIES_ID_DARMANITAN && e->mon->fusion_form == 1);

  /* the Wishiwashi as the FIRST Pokemon of a fusion has the second one's ability (no Schooling): nothing changes, nothing is said */
  setup(&b, "fhf-first", ENEMY_SIDE, SPECIES_ID_WISHIWASHI, SPECIES_ID_PIKACHU, 0, 30, 20, 0);
  CHECK(b.bt.field[2]->ability != ABILITY_ID_SCHOOLING);
  turn(&b, out, &n);
  CHECK_EQ(count_form_changes(out, n, 2), 0);

  /* a fused one that faints is not told anything (its picture is gone; Schooling's own change on a faint is the run's alone) */
  int tackles[] = {MOVE_ID_GROWL, MOVE_ID_TACKLE, MOVE_ID_SPLASH, MOVE_ID_SPLASH};
  setup(&b, "fhf-faint", ENEMY_SIDE, SPECIES_ID_PIKACHU, SPECIES_ID_WISHIWASHI, 1, 30, 100, 0);
  b.bt.field[0]->moves[1] = (uint16_t)tackles[1];
  b.bt.field[2]->hp = 1;
  turn_with(&b, 1, out, &n);
  CHECK(b.bt.field[2]->hp <= 0);
  CHECK_EQ(count_form_changes(out, n, 2), 0);

  /* the first Pokemon's own form change is still the events' (an unfused Wishiwashi): one event and no second one from the fusion catch-up */
  bs_begin(&b, BIOME_ID_SEA, 5, "fhf-plain");
  b.bt.deviations = PR_DEV_FUSION_ABILITIES;
  int quiet[] = {MOVE_ID_GROWL, MOVE_ID_SPLASH, MOVE_ID_SPLASH, MOVE_ID_SPLASH};
  bs_add(&b, 0, SPECIES_ID_PIKACHU, 40, quiet, 4);
  pr_pokemon* wish = bs_add(&b, 1, SPECIES_ID_WISHIWASHI, 30, quiet, 4);
  wish->form = 1;
  pr_calculate_stats(&b.bt, wish);
  wish->hp = wish->stats[STAT_HP] / 5;
  turn(&b, out, &n);
  CHECK_EQ(wish->form, 0);
  CHECK_EQ(count_form_changes(out, n, 2), 1);
  e = form_change(out, n, 2);
  CHECK(e && !e->mon && e->a == SPECIES_ID_WISHIWASHI && e->b == 0);

  printf("fusion_half_form_test PASSED (%d checks)\n", checks);
  return 0;
}

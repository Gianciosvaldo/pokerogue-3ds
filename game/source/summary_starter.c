#include "summary_starter.h"

#include "gc/up_achv.h"
#include "pr/run.h"
#include "starter_colors.h"

void summary_fill_starter(menu_mon* m, const gc_system* sys) {
  const uint16_t root = gc_species_root_id(m->species);
  starter_colors(root, &m->candy_colors[0], &m->candy_colors[1]);
  if (!sys || root == 0 || root > GC_MAX_SPECIES_ID) return;
  const gc_starter_entry* s = &sys->starters[root];
  m->candy_count = (uint16_t)(s->candy_count < 0 ? 0 : s->candy_count > 9999 ? 9999 : s->candy_count);
  m->starter_friendship = s->friendship;
  m->friendship_cap = (uint16_t)getStarterValueFriendshipCap(gc_starter_cost(root));
  /* the root toward a starter is the species or one of its prevolutions, so it is in the table when the root is */
  m->champion = s->classic_win_count > 0 && sys->starters[gc_species_root_for_starter(m->species)].classic_win_count > 0;
  m->show_tera = gc_up_achv_unlocked(sys, GC_UACHV_TERASTALLIZE);
}

static uint32_t to_u32(double v) { return v <= 0 ? 0 : v >= 4294967295.0 ? 4294967295u : (uint32_t)v; }

void summary_fill_run_mon(menu_mon* m, const gc_mon* g, const gc_run* run) {
  if (!g) return;
  m->pokeball = g->pokeball;
  const int luck = g->luck + (g->b.fusion_species ? g->fusion_luck : 0);
  m->luck = luck > 0 ? (uint8_t)luck : 0; /* two int8_t at most: 254 */
  m->exp = to_u32(g->exp);
  m->next_lv_exp = 0;
  m->exp_ratio = 0;
  if (!run || !(g->b.level < pr_run_get_max_exp_level(&run->run, run->wave, false))) return;
  m->next_lv_exp = to_u32(gc_exp_to_next_level(g));
  m->exp_ratio = (float)gc_exp_level_fraction(g);
}

void summary_fill_starters(menu_mon* mons, int n, const gc_system* sys) {
  for (int i = 0; i < n; i++) summary_fill_starter(&mons[i], sys);
}

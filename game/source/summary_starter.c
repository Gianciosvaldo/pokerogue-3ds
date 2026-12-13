#include "summary_starter.h"

#include "starter_colors.h"

void summary_fill_starter(menu_mon* m, const gc_system* sys) {
  const uint16_t root = gc_species_root_id(m->species);
  starter_colors(root, &m->candy_colors[0], &m->candy_colors[1]);
  if (!sys || root == 0 || root > GC_MAX_SPECIES_ID) return;
  const gc_starter_entry* s = &sys->starters[root];
  m->candy_count = (uint16_t)(s->candy_count < 0 ? 0 : s->candy_count > 9999 ? 9999 : s->candy_count);
  m->starter_friendship = s->friendship;
  m->friendship_cap = (uint16_t)getStarterValueFriendshipCap(gc_starter_cost(root));
}

void summary_fill_starters(menu_mon* mons, int n, const gc_system* sys) {
  for (int i = 0; i < n; i++) summary_fill_starter(&mons[i], sys);
}

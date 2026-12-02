/* Which of the enemy side's items the foe item bar shows, and whose icon goes beside them. Upstream's ModifierBar lists a modifier only while
 * isIconVisible() holds, and a held item's icon is visible while its holder is on the field (PokemonHeldItemModifier.isIconVisible:
 * getPokemon()?.isOnField()); a token, which no Pokemon holds, always is. So a rival's benched team does not crowd the bar: only the Pokemon out
 * now. In a double battle each item also names its holder (lorenzo, 2026-12-02): the bar has no other way to tell the two foes' items apart. */
#ifndef RUN_FOE_ITEMS_H
#define RUN_FOE_ITEMS_H
#include <stdbool.h>
#include "gc/run.h"

/* the enemy Pokemon on the field that holds the item; NULL for a token and for a holder that is not out */
static inline const pr_pokemon *rs_foe_item_holder(const gc_run *run, const gc_item *it)
{
  if (!it->pokemon_id) return NULL;
  for (int b = 2; b < 4; b++) {       /* the enemy side's two places on the field */
    const pr_pokemon *p = run->bt.field[b];
    if (p && p->on_field && p->id == it->pokemon_id) return p;
  }
  return NULL;
}

static inline bool rs_foe_item_shown(const gc_run *run, const gc_item *it)
{
  return !it->pokemon_id || rs_foe_item_holder(run, it) != NULL;
}

/* the Pokemon whose icon the bar draws beside the item: its holder in a double battle, nobody in a single one or for a token */
static inline const pr_pokemon *rs_foe_item_mark(const gc_run *run, const gc_item *it)
{
  return run->bt.double_battle ? rs_foe_item_holder(run, it) : NULL;
}
#endif

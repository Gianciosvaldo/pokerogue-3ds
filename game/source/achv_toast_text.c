/* The words and art of a custom achievement's bar (see achv_toast.h): game-core's achievement table, which the queue itself does not need. */
#include <stdio.h>
#include <string.h>

#include "achv_art.h"
#include "achv_toast.h"
#include "gc/achv.h"

bool atoast_text_of(int id, atoast_text* o) {
  if (!o || id < 0 || id >= GC_ACHV_COUNT) return false;
  const gc_achv_def* d = &gc_achv_defs[id];
  memset(o, 0, sizeof *o);
  snprintf(o->title, sizeof o->title, "%s", d->name);
  snprintf(o->desc, sizeof o->desc, "%s\nReward: %s", d->desc, gc_achv_reward_name(d));
  o->icon = achv_reward_art(d, &o->tier);   /* the art by reward: see achv_art.h */
  return true;
}

void atoast_push_achv(int id) {
  atoast_text t;
  if (!atoast_text_of(id, &t)) return;
  const tv_info info = {t.title, t.desc, t.score, t.icon, t.tier};
  atoast_push(&info, true);
}

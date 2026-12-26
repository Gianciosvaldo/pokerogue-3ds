/* An entry for the run that was just won (see halloffame.h: hof_record). */
#include <stdio.h>
#include <string.h>

#include "fused_name.h"
#include "fusion_design.h"
#include "gc/run.h"
#include "halloffame.h"
#include "menus.h"

/* The Pokemon as the sprite loader sees it: what fdes_snapshot needs to know which picture it is drawn with right now. It is the size of a Summary page's
 * data, so it is kept off the 3DS's small stack. */
static menu_mon g_look;

void hof_record(const gc_run* run, int64_t now, const char* name, hof_entry* out) {
  memset(out, 0, sizeof *out);
  out->time = now;
  out->mode = run->run.mode;
  out->fusion = run->fm.on; /* Bizarre is the custom run's to know: the caller sets it */
  out->wave = run->wave;
  out->biome = run->biome;
  out->score = run->score;
  out->money = run->money <= 0 ? 0 : run->money > 9e15 ? (int64_t)9e15 : (int64_t)run->money;
  out->n_party = (uint8_t)(run->n_party < HOF_PARTY ? run->n_party : HOF_PARTY);
  for (int i = 0; i < out->n_party; i++) {
    int idx = run->party_order[i];
    if (idx < 0 || idx >= run->n_party) idx = i; /* the player's order, as the party list shows it */
    const gc_mon* gm = &run->party[idx];
    const pr_pokemon* p = &gm->b;
    hof_mon* o = &out->party[i];
    rhist_fill_mon(gm, &o->mon);
    mon_display_name(o->name, sizeof o->name, p->species, p->fusion_species, p->nickname);
    o->fused = p->fusion_species != 0;
    if (o->fused) {
      o->fusion_species = p->fusion_species;
      o->fusion_form = p->fusion_form;
      o->fusion_gender = p->fusion_gender;
      o->fusion_shiny = gm->fusion_shiny;
      o->fusion_variant = gm->fusion_variant;
    }
    memset(&g_look, 0, sizeof g_look);
    g_look.species = p->species;
    g_look.form = p->form;
    g_look.gender = p->gender;
    g_look.shiny = p->shiny;
    g_look.variant = p->variant;
    g_look.fusion = o->fused;
    g_look.fusion_species = o->fusion_species;
    g_look.fusion_form = o->fusion_form;
    g_look.fusion_gender = o->fusion_gender;
    g_look.fusion_shiny = o->fusion_shiny;
    g_look.fusion_variant = o->fusion_variant;
    o->design = fdes_snapshot(&g_look);
  }
  if (name) snprintf(out->name, sizeof out->name, "%s", name);
}

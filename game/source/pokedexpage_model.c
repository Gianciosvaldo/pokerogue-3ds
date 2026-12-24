/*
 * pokedexpage_model.c: see pokedexpage_model.h. The functions follow upstream's (pokedex-page-ui-handler.ts) by name: show, starterSetup, initStarterPrefs,
 * setSpecies, setSpeciesDetails, getCurrentDexProps, processInput.
 */
#include "pokedexpage_model.h"

#include <stdio.h>
#include <string.h>

#include "gc/data.h"
#include "gc/gacha.h"
#include "gc/run.h" /* gc_starter_value */
#include "gc/system.h"
#include "gm_pokedex_forms.h"
#include "pr/run.h"
#include "pr/reward.h"
#include "pr_data.h"
#include "pr_enums.h"

#define A_NON_SHINY 1ull
#define A_SHINY 2ull
#define A_MALE 4ull
#define A_FEMALE 8ull
#define A_VARIANT_1 16ull
#define A_VARIANT_2 32ull
#define A_VARIANT_3 64ull
#define A_FORM_0 128ull
#define SP_PIKACHU 25
#define SP_PICHU 172
#define SP_MANAPHY 490
#define SP_PHIONE 489

static int form_count(int species);

/* normalForm (data/pokemon-species.ts): species whose form 0 has no name on the form line */
static const uint16_t NORMAL_FORM[] = {25, 26, 133, 135, 136, 134, 196, 197, 470, 471, 700, 172, 479, 483, 484, 646, 649, 2658, 744, 800, 801, 802, 845, 893, 898};
/* the species with no TM move in any form (the differential checks the list over every species) */

static const pr_species* species_data(uint16_t id) {
  int lo = 0, hi = PR_SPECIES_COUNT - 1;
  while (lo <= hi) {
    const int mid = (lo + hi) / 2;
    if (pr_species_table[mid].id == id) return &pr_species_table[mid];
    if (pr_species_table[mid].id < id) lo = mid + 1;
    else hi = mid - 1;
  }
  return NULL;
}

static const gc_species_dex_info* dex_info(uint16_t id) {
  for (int i = 0; i < gc_species_dex_info_count; i++)
    if (gc_species_dex_info_data[i].species == id) return &gc_species_dex_info_data[i];
  return NULL;
}

static int n_forms(uint16_t species) {
  const pr_species* d = species_data(species);
  return d && d->nforms > 0 ? d->nforms : 1;
}

static const pr_form* form_at(uint16_t species, int form) {
  const pr_species* d = species_data(species);
  if (!d) return NULL;
  if (form < 0 || form >= d->nforms) form = 0;
  return &pr_forms[d->form0 + form];
}

static const char* form_key(uint16_t species, int form) {
  const pr_form* f = form_at(species, form);
  return f && f->form_key ? f->form_key : "";
}

static bool selectable(uint16_t species, int form) {
  const gc_species_dex_info* d = dex_info(species);
  return d && form >= 0 && form < 64 && (d->starter_forms >> form & 1);
}

static uint64_t full_unlocks(uint16_t species) { return gc_species_full_unlocks_data(species); }

/* speciesDataRegistry.getStarter: a starter is its own */
static int starter_cost(uint16_t species) {
  for (int i = 0; i < gc_starter_cost_count; i++)
    if (gc_starter_costs[i].id == species) return gc_starter_costs[i].cost;
  return -1;
}

/* speciesData.starter */
static uint16_t data_starter(uint16_t species) {
  const pr_species* d = species_data(species);
  return d && d->starter > 0 ? (uint16_t)d->starter : species;
}

/* getStarterSpeciesId (the page's own: Pikachu's plain forms are Pichu's) */
static uint16_t page_starter(const pdp_state* s) {
  if (s->species == SP_PIKACHU) return s->form_index == 0 || s->form_index == 1 || s->form_index == 8 ? SP_PICHU : SP_PIKACHU;
  return data_starter(s->species);
}

static bool in_list(const uint16_t* v, int n, uint16_t x) {
  for (int i = 0; i < n; i++)
    if (v[i] == x) return true;
  return false;
}

/* the species form's row of reward-core's tables: upstream's species.getTms(formKey), the prevolutions' included */
static const pr_tm_list* tm_list(uint16_t species, int form) {
  int lo = 0, hi = pr_reward_species_count - 1;
  while (lo <= hi) {
    const int mid = (lo + hi) / 2;
    const pr_reward_species* r = &pr_reward_species_data[mid];
    if (r->id == species) {
      const int f = r->n_forms && form >= 0 && form < r->n_forms ? form : 0;
      return &pr_tm_lists[pr_reward_forms[r->form_start + f].tms];
    }
    if (r->id < species) lo = mid + 1;
    else hi = mid - 1;
  }
  return NULL;
}

bool pdp_has_tms(uint16_t species, int form) {
  const pr_tm_list* l = tm_list(species, form);
  return l && l->n > 0;
}

/* isCaught: the dex's attributes that the species can unlock */
static uint64_t caught_of(const pdp_state* s, uint16_t species) { return s->sys->dex[species].caught_attr & full_unlocks(species); }

/* isFormCaught (this species, this.formIndex) */
static bool form_caught(const pdp_state* s) {
  const uint64_t a = caught_of(s, s->species);
  const pr_species* d = species_data(s->species);
  if (a && d && d->nforms <= 1) return true;
  return s->form_index >= 0 && s->form_index < 57 && (a & (A_FORM_0 << s->form_index));
}

static bool seen(const pdp_state* s) { return s->sys->dex[s->species].seen_attr || caught_of(s, s->starter); }

static int form_index_of_attr(uint64_t a) {
  if (a < A_FORM_0) return 0;
  int f = 0;
  while (f < 57 && !(a & (A_FORM_0 << f))) f++;
  return f;
}

/* getDexAttrProps */
static pdp_prefs attr_props(uint64_t a) {
  pdp_prefs p;
  p.shiny = !(a & A_NON_SHINY);
  p.female = !(a & A_MALE);
  p.variant = a & A_VARIANT_1 ? 0 : a & A_VARIANT_2 ? 1 : a & A_VARIANT_3 ? 2 : 0;
  p.form = form_index_of_attr(a);
  return p;
}

/* getCurrentDexProps */
static uint64_t current_props(const pdp_state* s) {
  const uint64_t a = s->sys->dex[s->species].caught_attr & s->sys->dex[page_starter(s)].caught_attr & full_unlocks(s->species);
  uint64_t p = 0;
  p += s->prefs.female == 1 || ((a & A_FEMALE) && !(a & A_MALE)) ? A_FEMALE : A_MALE;
  if (s->prefs.shiny == 1 || ((a & A_SHINY) && s->prefs.shiny != 0)) {
    p += A_SHINY;
    if (s->prefs.variant != PDP_UNSET)
      p += A_VARIANT_1 << s->prefs.variant;
    else
      p += a & A_VARIANT_3 ? A_VARIANT_3 : a & A_VARIANT_2 ? A_VARIANT_2 : A_VARIANT_1;
  } else {
    p += A_NON_SHINY;
    p += A_VARIANT_1;
  }
  p += A_FORM_0 << (s->prefs.form > 0 ? s->prefs.form : form_index_of_attr(a));
  return p;
}

static void init_prefs(pdp_state* s) {
  s->prefs = s->saved;
  const uint64_t a = caught_of(s, s->species);
  /* show() calls this before it takes the species' dex entry, so upstream's isSeen reads the entry of the page shown before (none on a first open): only the
   * starter's catch counts here, never the species' own seen attributes; when another page was up, its seen attribute counts (prev_seen) */
  if (!s->prev_seen && !caught_of(s, s->starter)) {
    s->prefs = (pdp_prefs){PDP_UNSET, PDP_UNSET, PDP_UNSET, PDP_UNSET};
    return;
  }
  const bool has_shiny = a & A_SHINY, has_plain = a & A_NON_SHINY;
  if (!has_shiny || (s->prefs.shiny == PDP_UNSET && has_plain)) {
    s->prefs.shiny = 0;
    s->prefs.variant = 0;
  } else if (!has_plain || (s->prefs.shiny == PDP_UNSET && has_shiny)) {
    s->prefs.shiny = 1;
    s->prefs.variant = 0;
  }
  s->unlocked_variants[0] = has_shiny && (a & A_VARIANT_1);
  s->unlocked_variants[1] = has_shiny && (a & A_VARIANT_2);
  s->unlocked_variants[2] = has_shiny && (a & A_VARIANT_3);
  if (s->prefs.variant < 0) {
    s->prefs.variant = 0;
  } else if (s->prefs.variant > 2 || !s->unlocked_variants[s->prefs.variant]) {
    int high = -1;
    for (int i = 0; i <= s->prefs.variant && i < 3; i++)
      if (s->unlocked_variants[i]) high = i;
    s->prefs.variant = high < 0 ? 0 : high;
  }
  if (s->prefs.female != PDP_UNSET) {
    if ((s->prefs.female == 1 && !(a & A_FEMALE)) || (s->prefs.female == 0 && !(a & A_MALE))) s->prefs.female = !s->prefs.female;
  } else if (a & A_FEMALE) {
    s->prefs.female = 1;
  } else if (a & A_MALE) {
    s->prefs.female = 0;
  }
}

static bool is_form_gender(const pdp_state* s) {
  const char* k = form_key(s->species, s->form_index);
  return !strcmp(k, "male") || !strcmp(k, "female");
}

static void starter_setup(pdp_state* s) {
  const char* k = form_key(s->species, s->form_index);
  if (is_form_gender(s) && ((s->saved.female == 1 && !strcmp(k, "male")) || (s->saved.female == 0 && !strcmp(k, "female")))) s->form_index = (s->form_index + 1) % 2;
  s->starter_id = page_starter(s);
}

static int egg_tier(uint16_t species) {
  for (int i = 0; i < gc_egg_pool_count; i++)
    if (gc_egg_pool[i].species == species) return gc_egg_pool[i].tier;
  return 0;
}

static void set_details(pdp_state* s, pdp_prefs o) {
  pdp_view* v = &s->v;
  const int n = n_forms(s->species);
  bool female_forms = false;
  for (int i = 0; i < n; i++) female_forms |= !strcmp(form_key(s->species, i), "female");
  if (female_forms) {
    if (o.female != PDP_UNSET)
      o.form = o.female ? 1 : 0;
    else if (o.form != PDP_UNSET)
      o.female = o.form == 1;
  }
  if (o.shiny == PDP_UNSET) o.shiny = s->prefs.shiny == PDP_UNSET ? 0 : s->prefs.shiny;
  if (o.female == PDP_UNSET) o.female = s->prefs.female == PDP_UNSET ? 0 : s->prefs.female;
  if (o.variant == PDP_UNSET) o.variant = s->prefs.variant == PDP_UNSET ? 0 : s->prefs.variant;
  if (o.form == PDP_UNSET) o.form = s->prefs.form == PDP_UNSET ? 0 : s->prefs.form;

  const uint64_t a = caught_of(s, s->species);
  if (!a) o = s->prefs; /* (undefined stays undefined) */

  const bool fc = form_caught(s), fs = seen(s);
  if (fc && s->n_cries < 4) {
    /* "Setting tint of the sprite": a caught form cries each time the details are set, with the crier forms[formIndex] (a species with no forms: itself) */
    const int nf = form_count(s->species);
    if (nf == 0 || (o.form >= 0 && o.form < nf)) {
      s->cries[s->n_cries].species = s->species;
      s->cries[s->n_cries].form = nf == 0 ? 0 : o.form;
      s->n_cries++;
    }
  }
  v->shiny_overlay = o.shiny == 1;
  v->number_gold = o.shiny == 1;
  v->sprite_female = o.female == 1;
  v->sprite_form = o.form;
  v->sprite_shiny = o.shiny == 1;
  v->sprite_variant = o.variant == PDP_UNSET ? 0 : o.variant;

  const bool plain = a & A_NON_SHINY, shiny = a & A_SHINY;
  const int variants = !!(a & A_VARIANT_1) + !!(a & A_VARIANT_2) + !!(a & A_VARIANT_3);
  v->can_shiny = (plain && shiny) || (shiny && variants > 1);
  v->can_gender = (a & A_MALE) && (a & A_FEMALE);
  int offered = 0;
  for (int i = 0; i < n; i++) offered += selectable(s->species, i);
  v->can_form = offered > 1;

  const gc_species_dex_info* info = dex_info(s->species);
  v->gender = a && info && info->male_percent >= 0 ? (o.female == 1) : -1;
  v->name_shown = fc || fs;
  v->category_shown = fc;
  v->category_special = 0;
  if (fc) { /* upstream reads this.formIndex here */
    const uint16_t sp = s->species;
    if ((sp == 160 || sp == 491 || sp == 678 || sp == 780) && !strcmp(form_key(sp, s->form_index), "mega")) v->category_special = 1;
    if (sp == 720 && s->form_index == 1) v->category_special = 2;
    if (sp == 898 && s->form_index > 0) v->category_special = 3;
    if (sp == 964 && s->form_index == 1) v->category_special = 4;
    if (sp == 999 && s->form_index == 1) v->category_special = 5;
  }
  v->sprite_tint = fc ? PDP_SPRITE_CLEAR : fs ? PDP_SPRITE_GREY : PDP_SPRITE_BLACK;
  v->luck = fc && (a & A_SHINY) ? (a & A_VARIANT_3 ? 3 : a & A_VARIANT_2 ? 2 : 1) : 0;
  const pr_species* d = species_data(s->species);
  v->growth = fc && d ? d->growth_rate : -1;

  const int avail = full_unlocks(s->species) & A_VARIANT_3 ? 3 : 1;
  if (fc) {
    const gc_dex_entry* e = &s->sys->dex[s->species];
    const gc_starter_entry* st = &s->sys->starters[s->starter_id];
    v->uncaught = false;
    v->caught_count = (int)e->caught_count;
    v->hatched_icon = s->species == SP_MANAPHY || s->species == SP_PHIONE ? 4 : egg_tier(s->species);
    v->hatched_count = (int)e->hatched_count;
    const pdp_prefs def = attr_props(current_props(s));
    for (int i = 0; i < 3; i++) v->icons[i] = i >= avail ? PDP_ICON_HIDDEN : !s->unlocked_variants[i] ? PDP_ICON_BLACK : o.shiny == 1 && i == def.variant ? PDP_ICON_TINT : PDP_ICON_GREY;
    v->candy = s->species == SP_PIKACHU ? 0 : st->candy_count;
    if (gc_species_prevolution(s->species) > 0) {
      v->hatched_icon = -1;
      v->form_y = 36;
    } else {
      v->form_y = 42;
      const int cap = getStarterValueFriendshipCap(starter_cost((uint16_t)s->starter_id));
      v->candy_crop = 16.0f - 16.0f * ((float)st->friendship / (float)cap);
    }
  } else {
    v->uncaught = true;
    v->caught_count = -1;
    v->hatched_icon = -1;
    v->candy = -1;
    for (int i = 0; i < 3; i++) v->icons[i] = PDP_ICON_HIDDEN;
  }

  v->type1 = v->type2 = -1;
  v->form_shown = fc || fs;
  if (fc || fs) {
    const int f = o.form == PDP_UNSET ? 0 : o.form;
    const pr_form* form = form_at(s->species, f);
    if (form) {
      v->type1 = form->type1;
      v->type2 = form->type2;
    }
    v->form_blank = o.form <= 0 && in_list(NORMAL_FORM, (int)(sizeof NORMAL_FORM / sizeof *NORMAL_FORM), s->species);
    v->form_text_of = f;
    if (!fc) v->form_y = 18;
  }
  v->form_index = s->form_index;
}

/* showStats: the chart with the IVs of the dex entry of getStarterSpeciesId */
static void show_chart(pdp_state* s) {
  s->v.chart_shown = true;
  s->v.chart_set = true;
  memcpy(s->v.chart_ivs, s->sys->dex[page_starter(s)].ivs, sizeof s->v.chart_ivs);
}

/* toggleStatsMode */
static void toggle_stats(pdp_state* s, bool on) {
  if (on) {
    show_chart(s);
    s->stats_mode = true;
    s->v.sprite_shown = false;
    return;
  }
  s->stats_mode = false;
  s->v.chart_shown = false;
  s->v.chart_set = false;
  s->v.sprite_shown = true;
}

static void set_species(pdp_state* s) {
  pdp_view* v = &s->v;
  v->dex_number = s->species % 2000;
  if (s->stats_mode) {
    if (caught_of(s, s->species)) { /* isCaught() */
      show_chart(s);
    } else {
      v->chart_shown = false;
      v->chart_set = false;
    }
  }
  const bool caught = caught_of(s, s->species) != 0;
  if (seen(s) || caught) {
    if (caught) {
      pdp_prefs p = attr_props(current_props(s));
      if (s->prefs.variant > 0 && p.shiny) p.variant = s->prefs.variant;
      if (s->prefs.form != PDP_UNSET) p.form = s->prefs.form;
      if (s->prefs.female != PDP_UNSET) p.female = s->prefs.female;
      set_details(s, p);
    } else {
      /* upstream passes getSpeciesDefaultDexAttrProps here, but for a species never caught its setSpeciesDetails replaces all of it with the preferences */
      set_details(s, (pdp_prefs){0, 0, 0, 0});
      v->sprite_tint = PDP_SPRITE_GREY;
    }
  } else {
    set_details(s, (pdp_prefs){0, 0, 0, 0});
    v->sprite_tint = PDP_SPRITE_BLACK;
  }
}

/* what lights the Ribbons entry and lets A open it: a ribbon of its own, or a classic win */
static bool has_ribbons(const pdp_state* s) { return s->sys->dex[s->species].ribbon_flags || s->sys->starters[s->species].classic_win_count; }

void pdp_open(pdp_state* s, const gc_system* sys, uint16_t species, const pdp_prefs* given) { pdp_open_carry(s, sys, species, given, NULL); }

void pdp_carry_of(const pdp_state* s, pdp_carry* c) {
  c->stats_mode = s->stats_mode;
  c->back_sprite = s->back_sprite;
  c->prev_seen = s->sys->dex[s->species].seen_attr != 0;
  memcpy(c->unlocked_variants, s->unlocked_variants, sizeof c->unlocked_variants);
}

void pdp_open_carry(pdp_state* s, const gc_system* sys, uint16_t species, const pdp_prefs* given, const pdp_carry* carry) {
  memset(s, 0, sizeof *s);
  if (carry) {
    s->stats_mode = carry->stats_mode;
    s->back_sprite = carry->back_sprite;
    s->prev_seen = carry->prev_seen;
    memcpy(s->unlocked_variants, carry->unlocked_variants, sizeof s->unlocked_variants);
  }
  s->sys = sys;
  s->species = species;
  s->starter = starter_cost(species) >= 0 ? species : data_starter(species);
  s->own_starter = data_starter(species);
  s->saved = given ? *given : (pdp_prefs){0, PDP_UNSET, 1, 0};
  s->form_index = s->saved.form == PDP_UNSET ? 0 : s->saved.form;
  s->v.candy_crop = -1;
  starter_setup(s);
  init_prefs(s);
  set_species(s);
  /* getMenuText */
  const bool sn = seen(s), starter_caught = caught_of(s, s->starter) != 0;
  for (int i = 0; i < PDP_MENU; i++) {
    s->dark[i] = !sn || (!starter_caught && (i == 6 || i == 7)) || (i == 4 && !pdp_has_tms(species, s->form_index)) || (i == 7 && !has_ribbons(s));
    s->v.menu_dark[i] = s->dark[i];
  }
  s->v.menu_cursor = s->cursor = 0;
  s->v.sprite_shown = !s->stats_mode;
}

bool pdp_can_stats(const pdp_state* s) { return caught_of(s, s->starter) != 0; }

bool pdp_input(pdp_state* s, pdp_button b) {
  const pdp_prefs props = attr_props(current_props(s));
  bool success = false;
  s->error = false;
  s->n_cries = 0;
  switch (b) {
    case PDP_TOGGLE_STATS:
      if (!pdp_can_stats(s)) { /* isStarterCaught */
        s->error = true;
        break;
      }
      toggle_stats(s, !s->stats_mode);
      success = true;
      break;
    case PDP_TOGGLE_BACK:
      s->back_sprite = !s->back_sprite;
      set_details(s, (pdp_prefs){PDP_UNSET, PDP_UNSET, PDP_UNSET, PDP_UNSET}); /* setSpeciesDetails(species, {}, true) */
      success = true;
      break;
    case PDP_UP:
    case PDP_DOWN:
      s->cursor = b == PDP_UP ? (s->cursor ? s->cursor - 1 : PDP_MENU - 1) : (s->cursor + 1 < PDP_MENU ? s->cursor + 1 : 0);
      s->v.menu_cursor = s->cursor;
      success = true;
      break;
    case PDP_CYCLE_SHINY: {
      if (!s->v.can_shiny) break;
      if (s->prefs.shiny != 1) {
        const int nv = s->prefs.variant > 0 ? s->prefs.variant : 0;
        set_details(s, (pdp_prefs){1, PDP_UNSET, PDP_UNSET, nv});
        s->prefs.shiny = s->saved.shiny = 1;
      }
      int nv = props.variant;
      do {
        nv = (nv + 1) % 3;
        const uint64_t a = caught_of(s, s->species);
        if (a & (nv == 0 ? A_VARIANT_1 : nv == 1 ? A_VARIANT_2 : A_VARIANT_3)) break;
      } while (nv != props.variant);
      s->prefs.variant = s->saved.variant = nv;
      if ((caught_of(s, s->species) & A_NON_SHINY) && nv <= props.variant) {
        set_details(s, (pdp_prefs){0, PDP_UNSET, PDP_UNSET, 0});
        s->prefs.shiny = s->saved.shiny = 0;
      } else {
        set_details(s, (pdp_prefs){PDP_UNSET, PDP_UNSET, PDP_UNSET, nv});
      }
      success = true;
      break;
    }
    case PDP_CYCLE_FORM: {
      if (!s->v.can_form) break;
      const int n = n_forms(s->species);
      int nf = s->form_index;
      const pr_form* f;
      do {
        nf = (nf + 1) % n;
        if (selectable(s->species, nf)) break;
        f = form_at(s->species, nf);
      } while (nf != props.form || (f && f->unobtainable));
      const bool gendered = is_form_gender(s);
      s->prefs.form = s->saved.form = nf;
      s->form_index = nf;
      const int female = gendered ? !props.female : props.female;
      s->prefs.female = s->saved.female = female;
      starter_setup(s);
      set_details(s, (pdp_prefs){PDP_UNSET, nf, female, PDP_UNSET});
      success = false; /* setCursor(this.cursor) moves nothing, so upstream makes no sound */
      break;
    }
    case PDP_CYCLE_GENDER: {
      if (!s->v.can_gender) break;
      s->prefs.female = s->saved.female = !props.female;
      int nf = s->form_index;
      if (is_form_gender(s)) nf = s->form_index == 0 ? 1 : 0;
      s->prefs.form = s->saved.form = nf;
      s->form_index = nf;
      starter_setup(s);
      set_details(s, (pdp_prefs){PDP_UNSET, nf, !props.female, PDP_UNSET});
      success = true;
      break;
    }
  }
  return success;
}

bool pdp_base_stats(const pdp_state* s, int out[6], int* total) {
  const pr_form* f = form_at(s->species, s->form_index);
  if (!seen(s) || !f) return false;
  for (int i = 0; i < 6; i++) out[i] = f->base_stats[i];
  *total = f->base_total;
  return true;
}

int pdp_abilities(const pdp_state* s, pdp_entry out[PDP_ENTRIES]) {
  const pr_form* f = form_at(s->species, s->form_index);
  if (!seen(s) || !f) return -1;
  const gc_starter_entry* st = &s->sys->starters[s->starter_id];
  int n = 0;
  if (f->ability1) out[n++] = (pdp_entry){PDE_ABILITY, f->ability1, st->ability_attr & 1, 0, 0, 0};
  if (f->ability2 && f->ability2 != f->ability1) out[n++] = (pdp_entry){PDE_ABILITY, f->ability2, st->ability_attr & 2, 0, 0, 0};
  if (f->ability_hidden && f->ability_hidden != f->ability1) {
    out[n++] = (pdp_entry){PDE_HIDDEN_HEADER, 0, true, 0, 0, 0};
    out[n++] = (pdp_entry){PDE_ABILITY, f->ability_hidden, st->ability_attr & 4, 0, 0, 0};
  }
  if (f->passive) {
    out[n++] = (pdp_entry){PDE_PASSIVE_HEADER, 0, true, 0, 0, 0};
    out[n++] = (pdp_entry){PDE_ABILITY, f->passive, st->passive_attr > 0, 0, 0, 0};
  }
  out[n++] = (pdp_entry){PDE_CANCEL, 0, true, 0, 0, 0};
  return n;
}

int pdp_natures(const pdp_state* s, pdp_entry out[PDP_ENTRIES]) {
  if (!caught_of(s, s->starter)) return -1;
  const uint32_t attr = s->sys->dex[page_starter(s)].nature_attr;
  int n = 0;
  for (int i = 0; i < 25; i++)
    if (attr & (1u << (i + 1))) out[n++] = (pdp_entry){PDE_NATURE, i, true, 0, 0, 0};
  out[n++] = (pdp_entry){PDE_CANCEL, 0, true, 0, 0, 0};
  return n;
}

int pdp_level_moves(const pdp_state* s, pdp_entry out[PDP_ENTRIES]) {
  static gc_learn_row rows[PDP_ENTRIES - 1];
  if (!seen(s)) return -1;
  const int got = gc_dex_level_moves(s->species, s->form_index, rows, PDP_ENTRIES - 1);
  if (got <= 0) return -1;
  for (int i = 0; i < got; i++) out[i] = (pdp_entry){PDE_MOVE, rows[i].move, true, rows[i].level, (uint8_t)rows[i].source, 0};
  out[got] = (pdp_entry){PDE_CANCEL, 0, true, 0, 0, 0};
  return got + 1;
}

int pdp_egg_moves(const pdp_state* s, pdp_entry out[PDP_ENTRIES]) {
  if (!seen(s)) return -1;
  const gc_starter_egg_moves* e = NULL;
  for (int i = 0; i < gc_starter_egg_moves_count && !e; i++)
    if (gc_starter_egg_moves_data[i].species == s->starter_id) e = &gc_starter_egg_moves_data[i];
  if (!e || !e->egg_moves[0]) return 0; /* upstream's handler throws here (Pikachu's own forms); its "no egg moves" line is what it means to say */
  const unsigned unlocked = s->sys->starters[s->starter_id].egg_moves;
  int n = 0;
  out[n++] = (pdp_entry){PDE_COMMON_HEADER, 0, true, 0, 0, 0};
  for (int i = 0; i < 4; i++) {
    if (i == 3) out[n++] = (pdp_entry){PDE_RARE_HEADER, 0, true, 0, 0, 0};
    out[n++] = (pdp_entry){PDE_MOVE, e->egg_moves[i], (unlocked & (1u << i)) != 0, 0, 0, 0};
  }
  out[n++] = (pdp_entry){PDE_CANCEL, 0, true, 0, 0, 0};
  return n;
}

int pdp_tm_moves(const pdp_state* s, pdp_name_fn name, pdp_entry out[PDP_ENTRIES]) {
  if (!seen(s)) return -1;
  const pr_tm_list* l = tm_list(s->species, s->form_index);
  if (!l || !l->n) return 0;
  int n = 0;
  for (unsigned i = 0; i < l->n && n < PDP_ENTRIES - 1; i++) {
    const int move = pr_tm_pool[l->start + i];
    char own[64]; /* the next call may reuse name()'s buffer */
    snprintf(own, sizeof own, "%s", name(move));
    int at = n++;
    for (; at > 0 && strcmp(name(out[at - 1].id), own) > 0; at--) out[at] = out[at - 1];
    out[at] = (pdp_entry){PDE_MOVE, move, true, 0, 0, 0};
  }
  out[n++] = (pdp_entry){PDE_CANCEL, 0, true, 0, 0, 0};
  return n;
}

/* ---- biomes and evolutions ---- */

enum { SP_BURMY = 412, SP_WORMADAM = 413, SP_ROTOM = 479, SP_LYCANROC = 745, LINE_MAX = 32 };

static const gc_species_evo* evos_of(int species) {
  int lo = 0, hi = gc_species_evo_count - 1;
  while (lo <= hi) {
    const int mid = (lo + hi) / 2;
    if (gc_species_evos[mid].id == species) return &gc_species_evos[mid];
    if (gc_species_evos[mid].id < species) lo = mid + 1;
    else hi = mid - 1;
  }
  return NULL;
}

static void line_add(uint16_t line[LINE_MAX], int* n, uint16_t species) {
  for (int i = 0; i < *n; i++)
    if (line[i] == species) return;
  if (*n < LINE_MAX) line[(*n)++] = species;
}

/* getEvolutionChain: depth first, in the evolutions' order */
static void chain_add(uint16_t line[LINE_MAX], int* n, uint16_t species) {
  const gc_species_evo* se = evos_of(species);
  for (int i = 0; se && i < se->n; i++) {
    const uint16_t to = gc_evo_data[se->start + i].species;
    line_add(line, n, to);
    chain_add(line, n, to);
  }
}

/* filterBiomeFormIndexes: the forms that are found only in one kind of place */
static bool biome_of_form(const pdp_state* s, int biome, unsigned tods) {
  int form = 0;
  if (s->species == SP_BURMY || s->species == SP_WORMADAM) {
    form = biome == BIOME_ID_BEACH ? 1 : biome == BIOME_ID_SLUM ? 2 : 0;
  } else if (s->species == SP_ROTOM) {
    form = biome == BIOME_ID_VOLCANO ? 1 : biome == BIOME_ID_SEA ? 2 : biome == BIOME_ID_ICE_CAVE ? 3 : biome == BIOME_ID_MOUNTAIN ? 4 : biome == BIOME_ID_TALL_GRASS ? 5 : 0;
  } else if (s->species == SP_LYCANROC) {
    const unsigned first = tods & (~tods + 1u); /* timesOfDay[0] */
    form = first == PDP_TOD_DUSK ? 2 : first == PDP_TOD_NIGHT ? 1 : 0;
  } else {
    return true;
  }
  return s->form_index == form;
}

int pdp_biomes(const pdp_state* s, pdp_entry out[PDP_ENTRIES]) {
  if (!seen(s)) return -1;
  uint16_t line[LINE_MAX];
  int lines = 0, n = 0;
  line_add(line, &lines, s->species);
  for (int p = gc_species_prevolution(s->species); p > 0; p = gc_species_prevolution((uint16_t)p)) line_add(line, &lines, (uint16_t)p);
  chain_add(line, &lines, s->species);
  /* catchableSpecies[id]: by biome, then tier; the times of day DAWN, DAY, DUSK, NIGHT, ALL (stored at TimeOfDay + 1, ALL first) */
  static const uint8_t TOD_SLOT[5] = {1, 2, 3, 4, 0};
  for (int i = 0; i < lines; i++)
    for (int b = 0; b < PR_BIOME_ID_LIMIT; b++) {
      if (!pr_biomes[b].present) continue;
      for (int tier = 0; tier < PR_BIOME_POOL_TIERS; tier++) {
        unsigned tods = 0;
        for (int t = 0; t < 5; t++) {
          const pr_pool_slice* slice = &pr_biomes[b].species[tier][TOD_SLOT[t]];
          for (int k = 0; k < slice->n; k++)
            if (pr_biome_pool_data[slice->start + k] == line[i]) tods |= 1u << t;
        }
        if (tods && biome_of_form(s, b, tods) && n < PDP_ENTRIES - 1) out[n++] = (pdp_entry){PDE_BIOME, b, true, (int16_t)tier, (uint8_t)tods, 0};
      }
    }
  if (!n) return 0;
  out[n++] = (pdp_entry){PDE_CANCEL, 0, true, 0, 0, 0};
  return n;
}

/* speciesData.forms[form]?.formKey: NULL without such a form */
static int form_count(int species) {
  const pr_species* d = species_data((uint16_t)species);
  if (!d) return 0;
  /* upstream's forms array is empty for a species without forms; battle-core's table gives it one, with the key "" */
  const char* first = d->nforms == 1 ? pr_forms[d->form0].form_key : NULL;
  return d->nforms == 1 && (!first || !*first) ? 0 : d->nforms;
}

static const char* form_key_of(int species, int form) {
  if (form < 0 || form >= form_count(species)) return NULL;
  const char* key = pr_forms[species_data((uint16_t)species)->form0 + form].form_key;
  return key ? key : "";
}

/* forms.find(f => f.formKey === key)?.formIndex ?? 0 */
static int form_of_key(int species, const char* key) {
  for (int i = 0; i < form_count(species); i++)
    if (!strcmp(form_key_of(species, i), key)) return i;
  return 0;
}

/* A gc_evo form index as its key (NULL: null). A key that no form has is, in this data, always "" (-2, and -3 for a preFormKey). */
static const char* evo_key(int species, int form) {
  if (form == -1) return NULL;
  return form >= 0 ? form_key_of(species, form) : "";
}

/* isFormCaught(species, form) */
static bool other_form_caught(const pdp_state* s, int species, int form) {
  const uint64_t a = caught_of(s, (uint16_t)species);
  if (a && form_count(species) <= 1) return true;
  return form >= 0 && form < 57 && (a & (A_FORM_0 << form));
}

static bool pre_evolution_of(const pdp_state* s, const gc_evo* e, int pre_species) {
  const char* cur = form_key_of(s->species, s->form_index);
  const char* evo = evo_key(e->species, e->evo_form);
  if (!evo || !*evo) {
    if (cur)
      for (int i = 0; i < form_count(pre_species); i++)
        if (!strcmp(form_key_of(pre_species, i), cur)) return true;
    if (form_count(pre_species) > 0 && form_count(s->species) == 0) return true;
    if (form_count(pre_species) == 0 && (form_count(s->species) == 0 || (cur && !*cur))) return true;
  }
  return evo && cur && !strcmp(evo, cur);
}

int pdp_evolutions(const pdp_state* s, pdp_entry out[PDP_ENTRIES]) {
  if (!seen(s)) return -1;
  int n = 0, found = 0;
  const char* cur = form_key_of(s->species, s->form_index);
  const int pre = gc_species_prevolution(s->species);
  const gc_species_evo* se = pre > 0 ? evos_of(pre) : NULL;
  for (int i = 0; se && i < se->n && n < PDP_ENTRIES - 4; i++) {
    const gc_evo* e = &gc_evo_data[se->start + i];
    if (e->species != s->species || !pre_evolution_of(s, e, pre)) continue;
    if (!found++) out[n++] = (pdp_entry){PDE_PREVO_HEADER, 0, true, 0, 0, 0};
    const char* key = evo_key(pre, e->pre_form);
    const char* opens = key && *key ? key : cur ? cur : "";
    out[n++] = (pdp_entry){PDE_PREVO, pre, true, 0, (uint8_t)form_of_key(pre, opens), (uint16_t)(se->start + i)};
  }
  se = evos_of(s->species);
  bool header = false;
  for (int i = 0; se && i < se->n && n < PDP_ENTRIES - 3; i++) {
    const gc_evo* e = &gc_evo_data[se->start + i];
    const char* from = evo_key(s->species, e->pre_form);
    if (cur && from && strcmp(from, cur)) continue; /* a species with forms lists those of its form, and those of any */
    if (!header) out[n++] = (pdp_entry){PDE_EVO_HEADER, 0, true, 0, 0, 0}, header = true;
    found++;
    const char* key = evo_key(e->species, e->evo_form);
    const int form = form_of_key(e->species, key && *key ? key : cur ? cur : "");
    const bool lit = caught_of(s, e->species) && other_form_caught(s, e->species, form);
    out[n++] = (pdp_entry){PDE_EVO, e->species, lit, 0, (uint8_t)form, (uint16_t)(se->start + i)};
  }
  header = false;
  for (int i = 0; cur && i < gm_pdf_change_count && n < PDP_ENTRIES - 2; i++) {
    const gm_pdf_change* c = &gm_pdf_changes[i];
    if (c->species != s->species) continue;
    const char* from = form_key_of(s->species, c->pre_form);
    if (!from || strcmp(from, cur)) continue;
    if (!header) out[n++] = (pdp_entry){PDE_FORMS_HEADER, 0, true, 0, 0, 0}, header = true;
    found++;
    if (!c->n_parts) continue;
    out[n++] = (pdp_entry){PDE_FORM, s->species, other_form_caught(s, s->species, c->form), 0, c->form, (uint16_t)i};
  }
  if (!found) return 0;
  out[n++] = (pdp_entry){PDE_CANCEL, 0, true, 0, 0, 0};
  return n;
}

int pdp_entry_form_name(const pdp_entry* e, bool* append) {
  *append = false;
  if (e->kind == PDE_FORM) return e->source;
  const gc_evo* evo = &gc_evo_data[e->ref];
  const int species = e->id;
  const char* key = e->kind == PDE_PREVO ? evo_key(species, evo->pre_form) : evo_key(species, evo->evo_form);
  if (!key || !*key) return -1;
  *append = true;
  return e->source; /* the form it opens is the first with that key */
}

/* ---- ribbons ---- */

/* orderedRibbons (utils/ribbon-utils.ts), as bit numbers: 0..17 the single types, 18..26 the single generations, then the others */
static const uint8_t RIBBON_ORDER[PDP_RIBBONS] = {27, 29, 32, 33, 34, 28, 35, 36, 37,
                                                  18, 19, 20, 21, 22, 23, 24, 25, 26,
                                                  0,  1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15, 16, 17,
                                                  38, 31, 30};

/* getAvailableRibbons: the run ribbons, and the generation and types (every form's) of the species and of all it can evolve into */
static uint64_t ribbons_available(int species) {
  uint64_t mask = ~UINT64_C(0) << 27; /* CLASSIC and up: every species */
  uint16_t line[LINE_MAX];
  int n = 0;
  line_add(line, &n, (uint16_t)species);
  chain_add(line, &n, (uint16_t)species);
  for (int i = 0; i < n; i++) {
    const pr_species* d = species_data(line[i]);
    if (!d) continue;
    if (d->generation >= 1 && d->generation <= 9) mask |= GC_RIBBON_MONO_GEN_1 << (d->generation - 1);
    for (int f = 0; f < d->nforms; f++) {
      const pr_form* form = &pr_forms[d->form0 + f];
      if (form->type1 >= 0 && form->type1 < 18) mask |= GC_RIBBON_MONO_NORMAL << form->type1;
      if (form->type2 >= 0 && form->type2 < 18) mask |= GC_RIBBON_MONO_NORMAL << form->type2;
    }
  }
  return mask;
}

int pdp_ribbons(const pdp_state* s, uint8_t out[PDP_RIBBONS]) {
  if (!caught_of(s, s->starter)) return -1;
  if (!has_ribbons(s)) return PDP_NO_RIBBONS;
  uint64_t has = s->sys->dex[s->species].ribbon_flags;
  if (s->sys->starters[s->species].classic_win_count) has |= GC_RIBBON_CLASSIC;
  if (has & GC_RIBBON_NO_SUPPORT) has |= GC_RIBBON_NO_HEAL | GC_RIBBON_NO_SHOP;
  has &= ribbons_available(s->species);
  int n = 0;
  for (int i = 0; i < PDP_RIBBONS; i++)
    if (has >> RIBBON_ORDER[i] & 1) out[n++] = RIBBON_ORDER[i];
  return n;
}

int pdp_ribbon_move(int cursor, int n, pdp_tray_dir dir) {
  if (n <= 0) return 0;
  const int cols = PDP_RIBBON_COLUMNS, row = cursor / cols, rows = (n + cols - 1) / cols;
  int to = cursor;
  switch (dir) {
    case PDP_TRAY_UP:
      if (row > 0) to = cursor - cols;
      else if (n % cols > cursor) to = n - n % cols + cursor; /* round to the last row, in this column */
      else to = n - n % cols + cursor - cols;                  /* that row is too short: the one above it */
      break;
    case PDP_TRAY_DOWN: to = row < rows - 1 && cursor + cols < n ? cursor + cols : cursor % cols; break;
    case PDP_TRAY_LEFT: to = cursor == 0 ? n - 1 : cursor - 1; break;
    case PDP_TRAY_RIGHT: to = cursor == n - 1 ? 0 : cursor + 1; break;
  }
  return to < 0 ? 0 : to;
}

/* ---- candies ---- */
uint16_t pdp_candy_starter(const pdp_state* s) { return page_starter(s); }
int pdp_candies(const pdp_state* s, pdp_candy out[PDP_CANDIES]) {
  if (!form_caught(s)) return -1; /* nothing of an uncaught species is a caught form */
  const uint16_t st = page_starter(s); /* this.starterId */
  const gc_starter_entry* e = &s->sys->starters[st];
  const int have = (int)e->candy_count;
  int n = 0;
  const int passive = gc_system_starter_unlock_cost(st);
  if (!(e->passive_attr & 1) && passive >= 0) out[n++] = (pdp_candy){PDP_CANDY_PASSIVE, have >= passive, passive, 0};
  const int reduction = gc_system_starter_reduction_cost(s->sys, st);
  if (reduction >= 0) {
    const double now = gc_starter_value(s->sys, st);
    out[n++] = (pdp_candy){PDP_CANDY_REDUCTION, have >= reduction, reduction, now > 1.0 ? now - 1.0 : now / 2.0};
  }
  const int egg = gc_system_species_egg_cost(s->sys, st);
  if (egg >= 0) out[n++] = (pdp_candy){PDP_CANDY_EGG, have >= egg, egg, 0};
  out[n++] = (pdp_candy){PDP_CANDY_CANCEL, true, 0, 0};
  return n;
}

bool pdp_tm_info(int move, int* number, int* tier) {
  if (move < 0 || move >= pr_tm_tier_count || pr_tm_tier[move] < 0) return false;
  int k = 0;
  for (int i = 0; i <= move; i++) k += pr_tm_tier[i] >= 0;
  *number = k;
  *tier = pr_tm_tier[move] & 7;
  return true;
}

pdp_note pdp_move_note(const pdp_entry* e) {
  if (e->level == 0) return PDP_NOTE_EVOLUTION;
  if (e->level == -1) return PDP_NOTE_RECALL;
  if (e->level <= 5) return PDP_NOTE_STARTER;
  return e->source > 1 ? PDP_NOTE_PREVO : PDP_NOTE_LEVEL_UP;
}

void pdp_nature_effect(int nature, int* up, int* down) {
  /* the natures go by five for each raised stat (Atk, Def, Spd, SpAtk, SpDef), the lowered one in the same order within the five */
  static const int STAT[5] = {0, 1, 4, 2, 3};
  *up = *down = -1;
  if (nature < 0 || nature >= 25 || nature / 5 == nature % 5) return;
  *up = STAT[nature / 5];
  *down = STAT[nature % 5];
}

static void list_step(pdp_list* l, bool down) {
  if (down) {
    if (l->cursor < l->rows - 1) l->cursor++;
    else if (l->scroll < l->n - l->rows) l->scroll++;
    else l->cursor = l->scroll = 0;
  } else {
    if (l->cursor > 0) l->cursor--;
    else if (l->scroll > 0) l->scroll--;
    else l->cursor = l->rows - 1, l->scroll = l->n - l->rows;
  }
}

void pdp_list_open(pdp_list* l, const pdp_entry* e, int n) {
  memset(l, 0, sizeof *l);
  l->n = n;
  l->rows = n < PDP_VISIBLE ? n : PDP_VISIBLE;
  int headers = 0;
  for (int i = 0; i < n; i++) {
    l->header[i] = e[i].kind == PDE_HIDDEN_HEADER || e[i].kind == PDE_PASSIVE_HEADER || e[i].kind == PDE_COMMON_HEADER || e[i].kind == PDE_RARE_HEADER
        || e[i].kind == PDE_BIOME || e[i].kind == PDE_PREVO_HEADER || e[i].kind == PDE_EVO_HEADER || e[i].kind == PDE_FORMS_HEADER;
    headers += l->header[i];
  }
  l->scrolls = headers == n - 1 && n > l->rows;
  if (l->scrolls) {
    l->cursor = l->rows - 1; /* shown only when the row is Cancel, at the bottom */
    return;
  }
  while (l->header[l->scroll + l->cursor]) list_step(l, true);
}

/* a list always ends with Cancel, so there is an entry to stop on */
void pdp_list_move(pdp_list* l, bool down) {
  if (l->scrolls) {
    l->scroll = down ? (l->scroll < l->n - l->rows ? l->scroll + 1 : 0) : (l->scroll > 0 ? l->scroll - 1 : l->n - l->rows);
    return;
  }
  do list_step(l, down);
  while (l->header[l->scroll + l->cursor]);
}

/* ---- from page to page ---- */
void pdp_nav_open(pdp_nav* nav, const uint16_t* order, int n_order) {
  memset(nav, 0, sizeof *nav);
  nav->order = order;
  nav->n_order = order ? n_order : 0;
}

static void nav_remember(pdp_nav* nav, const pdp_state* s) {
  if (nav->n_back == PDP_BACK) memmove(nav->back, nav->back + 1, sizeof nav->back[0] * (size_t)--nav->n_back);
  nav->back[nav->n_back].species = s->species;
  nav->back[nav->n_back++].prefs = s->saved;
}

/* show() on the page that is up: another species, the preferences it was given, what the handler keeps */
static void nav_show(pdp_state* s, uint16_t species, const pdp_prefs* prefs) {
  pdp_carry c;
  pdp_carry_of(s, &c);
  pdp_open_carry(s, s->sys, species, prefs, &c);
}

pdp_nav_result pdp_nav_step(pdp_nav* nav, pdp_state* s, bool right) {
  s->error = false;
  s->n_cries = 0;
  if (nav->order && nav->n_order <= 1) {
    s->error = true;
    return PDP_NAV_ERROR;
  }
  if (nav->n_back == 0) nav_remember(nav, s); /* "always go back to first selection after scrolling around" */
  const int len = nav->order ? nav->n_order : PR_SPECIES_COUNT;
  int at = -1; /* indexOf / findIndex: -1 when the species is not there */
  for (int i = 0; i < len && at < 0; i++)
    if ((nav->order ? nav->order[i] : pr_species_table[i].id) == s->species) at = i;
  const int to = right ? (at >= len - 1 ? 0 : at + 1) : (at <= 0 ? len - 1 : at - 1);
  const uint16_t species = nav->order ? nav->order[to] : pr_species_table[to].id;
  /* the form with the same key as the one shown, else the first form */
  const char* key = form_key_of(s->species, s->form_index);
  const int form = key ? form_of_key(species, key) : 0;
  pdp_prefs prefs = s->saved;
  prefs.form = form; /* the matching form */
  nav_show(s, species, &prefs);
  return PDP_NAV_NOTHING;
}

pdp_nav_result pdp_nav_cancel(pdp_nav* nav, pdp_state* s) {
  s->error = false;
  s->n_cries = 0;
  if (s->stats_mode) { /* B leaves the stats view first */
    toggle_stats(s, false);
    return PDP_NAV_SELECT;
  }
  if (nav->n_back > 0) {
    nav->n_back--;
    const pdp_visit v = nav->back[nav->n_back];
    nav->order = NULL; /* the pop passes no list */
    nav->n_order = 0;
    nav_show(s, v.species, &v.prefs);
    return PDP_NAV_NOTHING; /* the pop is silent */
  }
  return PDP_NAV_EXIT;
}

void pdp_nav_enter(pdp_nav* nav, pdp_state* s, uint16_t species, int form, bool keep_order) {
  nav_remember(nav, s); /* always */
  if (!keep_order) {
    nav->order = NULL;
    nav->n_order = 0;
  }
  pdp_prefs prefs = s->saved;
  prefs.form = form; /* the entry's form */
  nav_show(s, species, &prefs);
}

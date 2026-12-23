/* See egsummary_feed.h. */
#include "egsummary_feed.h"

#include <stdio.h>
#include <string.h>

#include "gc/data.h"
#include "gc/gacha.h"
#include "gm_enum_names.h"
#include "pr_data.h"

static const pr_species* species_of(int id) {
  int lo = 0, hi = PR_SPECIES_COUNT - 1;
  while (lo <= hi) {
    const int mid = (lo + hi) / 2;
    if (pr_species_table[mid].id == id) return &pr_species_table[mid];
    if (pr_species_table[mid].id < id) lo = mid + 1;
    else hi = mid - 1;
  }
  return NULL;
}

static const pr_form* form_of(int species, int form) {
  const pr_species* sp = species_of(species);
  if (!sp || sp->nforms == 0) return NULL;
  return &pr_forms[sp->form0 + (form >= 0 && form < sp->nforms ? form : 0)];
}

int esf_species_tier(int species) {
  for (int i = 0; i < gc_egg_pool_count; i++)
    if (gc_egg_pool[i].species == species) return gc_egg_pool[i].tier;
  return 0;
}

/* PokemonSpeciesForm.getAbility(index) as the species data holds it: ability 1, ability 2 (the data repeat ability 1 for a species with one ability), and the
 * hidden one, which is NONE (0) for a species without one */
static int raw_ability(const pr_form* f, int index) {
  if (!f) return 0;
  if (index == 0) return f->ability1;
  if (index == 1) return f->ability2;
  return f->ability_hidden;
}

void esf_root_abilities(int species, int out[3]) {
  const pr_species* sp = species_of(species);
  const int root = sp && sp->starter >= 0 ? sp->starter : species;
  const pr_form* f = form_of(root, 0);
  for (int i = 0; i < 3; i++) out[i] = raw_ability(f, i);
}

/* Pokemon.getAbility(true): the form's ability at the index; a NONE (a one-ability species at index 1, no hidden ability at index 2) is ability 1 */
int esf_ability(int species, int form, int ability_index) {
  const pr_form* f = form_of(species, form);
  const int id = raw_ability(f, ability_index);
  return id || !f ? id : f->ability1;
}

void esf_egg_moves(int species, int out[4]) {
  for (int i = 0; i < 4; i++) out[i] = -1;
  for (int k = 0; k < gc_starter_egg_moves_count; k++) {
    const gc_starter_egg_moves* m = &gc_starter_egg_moves_data[k];
    if (m->species != species) continue;
    if (!m->egg_moves[0]) return; /* a row with no moves: upstream has no entry for the species */
    for (int i = 0; i < 4; i++) out[i] = m->egg_moves[i];
    return;
  }
}

/* upstream's toPascalCase / toCamelCase (change-case's splitWords): words split at - _ space runs, at a lower case letter or digit followed by an upper case
 * letter, and at the second of three upper case letters when a lower case one follows; each word is its first letter in upper case and the rest in lower case
 * (camel case: the first word all in lower case). ASCII text only. */
static void to_words(const char* in, char* out, int n, bool camel) {
  int o = 0, word = -1;
  bool start = true;
  const int len = (int)strlen(in);
  for (int i = 0; i < len && o + 1 < n; i++) {
    const char c = in[i];
    if (c == '-' || c == '_' || c == ' ') {
      start = true;
      continue;
    }
    if (i > 0 && in[i - 1] != '-' && in[i - 1] != '_' && in[i - 1] != ' ') {
      const char p = in[i - 1];
      const bool lower_upper = ((p >= 'a' && p <= 'z') || (p >= '0' && p <= '9')) && c >= 'A' && c <= 'Z';
      const bool upper_upper = p >= 'A' && p <= 'Z' && c >= 'A' && c <= 'Z' && i + 1 < len && in[i + 1] >= 'a' && in[i + 1] <= 'z';
      if (lower_upper || upper_upper) start = true;
    }
    if (start) word++;
    const bool capital = start && !(camel && word == 0);
    if (capital) out[o++] = (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
    else out[o++] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
    start = false;
  }
  out[o] = 0;
}

void esf_pascal(const char* in, char* out, int n) { to_words(in, out, n, false); }

enum { SPECIES_ARCEUS = 493 };
enum { FORM_REGION_SIZE = 2000 }; /* PokemonSpecies.getRegion(): the species id / 2000 (0 normal, 1 Alola, 2 Galar, 3 Hisui, 4 Paldea) */

static bool one_of(const char* key, const char* const* list, int count) {
  for (int i = 0; i < count; i++)
    if (!strcmp(key, list[i])) return true;
  return false;
}

const char* esf_form_text(int species, int form, const esf_i18n* i18n, char* out, int n) {
  out[0] = 0;
  const pr_species* sp = species_of(species);
  if (!sp) return out;
  /* this.forms[formIndex]?.formKey ?? "" */
  const pr_form* f = form >= 0 && form < sp->nforms ? &pr_forms[sp->form0 + form] : NULL;
  const char* form_key = f && f->form_key ? f->form_key : "";
  char form_text[96], camel[96], key[200];
  esf_pascal(form_key, form_text, sizeof form_text);
  static const char* const BATTLE[] = {"mega", "mega-x", "mega-y", "mega-z", "primal", "gigantamax", "gigantamax-rapid", "gigantamax-single", "eternamax"};
  static const char* const MEGA_ALIKE[] = {"mega-original", "mega-curly", "mega-droopy", "mega-stretchy"};
  static const char* const REGION[] = {"normal", "alola", "galar", "hisui", "paldea"};
  const int region = species / FORM_REGION_SIZE;
  if (species == SPECIES_ARCEUS) { /* the type's name */
    to_words(form_text, camel, sizeof camel, true);
    snprintf(key, sizeof key, "pokemonInfo:type.%s", camel);
  } else if (one_of(form_key, BATTLE, (int)(sizeof BATTLE / sizeof *BATTLE))) {
    to_words(form_key, camel, sizeof camel, true);
    snprintf(key, sizeof key, "pokemonForm:battleForm.%s", camel);
  } else if (one_of(form_key, MEGA_ALIKE, (int)(sizeof MEGA_ALIKE / sizeof *MEGA_ALIKE))) {
    snprintf(key, sizeof key, "pokemonForm:battleForm.mega");
  } else if (region == 0 || (species == SPECIES_ID_GALAR_DARMANITAN && form > 0) || species == SPECIES_ID_PALDEA_TAUROS) {
    /* the species' own key, else the root species', else the form key in Pascal case */
    char name[96];
    snprintf(key, sizeof key, "pokemonForm:%s%s", gm_enum_camel(GM_E_SPECIES_ID, species, name, sizeof name), form_text);
    if (i18n->exists(i18n->ud, key)) {
      snprintf(out, (size_t)n, "%s", i18n->text(i18n->ud, key));
      return out;
    }
    const int root = sp->starter >= 0 ? sp->starter : species;
    snprintf(key, sizeof key, "pokemonForm:%s%s", gm_enum_camel(GM_E_SPECIES_ID, root, name, sizeof name), form_text);
    snprintf(out, (size_t)n, "%s", i18n->exists(i18n->ud, key) ? i18n->text(i18n->ud, key) : form_text);
    return out;
  } else if (species == SPECIES_ID_BLOODMOON_URSALUNA) {
    snprintf(key, sizeof key, "pokemonForm:ursalunaBloodmoon");
  } else if (species == SPECIES_ID_ETERNAL_FLOETTE) {
    snprintf(key, sizeof key, "pokemonForm:floetteEternalFlower");
  } else if (species == SPECIES_ID_BATTLE_BOND_GRENINJA) {
    snprintf(key, sizeof key, "pokemonForm:battleBondGreninja");
  } else if (species == SPECIES_ID_HISUI_BASCULIN) {
    snprintf(key, sizeof key, "pokemonForm:basculinWhiteStriped");
  } else { /* only regional forms are left */
    snprintf(key, sizeof key, "pokemonForm:regionalForm.%s", REGION[region < 5 ? region : 0]);
  }
  snprintf(out, (size_t)n, "%s", i18n->text(i18n->ud, key));
  return out;
}

void esf_hatch_of(const gc_event* e, const gc_system* sys, esm_hatch* h) {
  memset(h, 0, sizeof *h);
  h->species = (int)e->a;
  h->form = (int)e->b;
  h->gender = (int)e->c;
  h->shiny = e->egg_shiny;
  h->variant = e->egg_variant;
  h->ability_index = e->egg_ability_index;
  h->ability_id = esf_ability(h->species, h->form, h->ability_index);
  h->nature = e->egg_nature;
  for (int i = 0; i < 6; i++) {
    h->ivs[i] = e->egg_ivs[i];
    h->ivs_before[i] = e->egg_previous_ivs[i];
  }
  h->caught_before = e->egg_caught_before;
  h->nature_before = e->egg_nature_before;
  h->ability_attr_before = e->egg_ability_attr_before;
  h->egg_moves_before = e->egg_moves_before;
  h->egg_move_unlocked = e->egg_move != 0;
  h->tier = esf_species_tier(h->species);
  esf_root_abilities(h->species, h->root_ability);
  esf_egg_moves(h->species, h->egg_move);
  if (sys && h->species >= 0 && h->species <= GC_MAX_SPECIES_ID) {
    h->candy = sys->starters[h->species].candy_count;
    h->egg_moves_now = sys->starters[h->species].egg_moves;
  }
}

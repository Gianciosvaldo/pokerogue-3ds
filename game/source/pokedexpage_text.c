#include "pokedexpage_text.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "gc/data.h"
#include "gm_enum_names.h"
#include "gm_pokedex_forms.h"

enum { PART = 160, PARTS = 8, WRAP = 60 };

/* t(key), with {{name}} replaced by value (name NULL: no parameters); a second pair the same way */
static void tr(const esf_i18n* i18n, const char* key, const char* name, const char* value, const char* name2, const char* value2, char* out, int n) {
  const char* t = i18n->text(i18n->ud, key);
  int at = 0;
  while (*t && at < n - 1) {
    const char* put = NULL;
    size_t skip = 0;
    for (int k = 0; k < 2 && !put; k++) {
      const char* nm = k ? name2 : name;
      const size_t len = nm ? strlen(nm) : 0;
      if (len && !strncmp(t, "{{", 2) && !strncmp(t + 2, nm, len) && !strncmp(t + 2 + len, "}}", 2)) put = k ? value2 : value, skip = len + 4;
    }
    if (put) {
      at += snprintf(out + at, (size_t)(n - at), "%s", put);
      if (at > n - 1) at = n - 1;
      t += skip;
    } else
      out[at++] = *t++;
  }
  out[at] = 0;
}

/* "<prefix><camel name of value><suffix>" through t() */
static void tr_enum(const esf_i18n* i18n, const char* prefix, int kind, int value, const char* suffix, char* out, int n) {
  char name[96], key[160];
  snprintf(key, sizeof key, "%s%s%s", prefix, gm_enum_camel((gm_enum)kind, value, name, sizeof name), suffix);
  tr(i18n, key, NULL, NULL, NULL, NULL, out, n);
}

/* camelCase of an item key such as LIGHT_BALL */
static void camel(const char* s, char* out, int n) {
  int at = 0;
  bool up = false;
  for (; *s && at < n - 1; s++) {
    if (*s == '_' || *s == '-' || *s == ' ') {
      up = at > 0;
      continue;
    }
    out[at++] = (char)(up ? toupper((unsigned char)*s) : tolower((unsigned char)*s));
    up = false;
  }
  out[at] = 0;
}

/* one SpeciesEvolutionCondition's description; false: it has none */
static bool cond_text(const gc_evo_cond* c, const esf_i18n* i18n, char* out, int n) {
  char arg[PART], key[96], name[64];
  switch (c->key) {
    case GC_EVO_FRIENDSHIP: tr(i18n, "pokemonEvolutions:friendship", NULL, NULL, NULL, NULL, out, n); return true;
    case GC_EVO_TIME: tr_enum(i18n, "pokemonEvolutions:timeOfDay.", GM_E_TIME_OF_DAY, c->v[c->n - 1], "", out, n); return true;
    case GC_EVO_MOVE_TYPE:
    case GC_EVO_PARTY_TYPE:
      tr_enum(i18n, "pokemonInfo:type.", GM_E_POKEMON_TYPE, c->v[0], "", arg, sizeof arg);
      tr(i18n, c->key == GC_EVO_MOVE_TYPE ? "pokemonEvolutions:moveType" : "pokemonEvolutions:partyType", "type", arg, NULL, NULL, out, n);
      return true;
    case GC_EVO_GENDER: /* Gender: MALE 0, FEMALE 1 */
      tr(i18n, "pokemonEvolutions:gender", "gender", c->v[0] == 0 ? "♂" : c->v[0] == 1 ? "♀" : "", NULL, NULL, out, n);
      return true;
    case GC_EVO_MOVE:
    case GC_EVO_TYROGUE:
      tr_enum(i18n, "move:", GM_E_MOVE_ID, c->v[0], ".name", arg, sizeof arg);
      tr(i18n, "pokemonEvolutions:move", "move", arg, NULL, NULL, out, n);
      return true;
    case GC_EVO_BIOME: tr(i18n, "pokemonEvolutions:biome", NULL, NULL, NULL, NULL, out, n); return true;
    case GC_EVO_NATURE: tr(i18n, "pokemonEvolutions:nature", NULL, NULL, NULL, NULL, out, n); return true;
    case GC_EVO_WEATHER: tr(i18n, "pokemonEvolutions:weather", NULL, NULL, NULL, NULL, out, n); return true;
    case GC_EVO_SHEDINJA: tr(i18n, "pokemonEvolutions:shedinja", NULL, NULL, NULL, NULL, out, n); return true;
    case GC_EVO_TREASURE_TRACKER: tr(i18n, "pokemonEvolutions:treasure", NULL, NULL, NULL, NULL, out, n); return true;
    case GC_EVO_SPECIES_CAUGHT:
      tr_enum(i18n, "pokemon:", GM_E_SPECIES_ID, c->v[0], "", arg, sizeof arg);
      tr(i18n, "pokemonEvolutions:caught", "species", arg, NULL, NULL, out, n);
      return true;
    case GC_EVO_HELD_ITEM:
      camel(c->item_key ? c->item_key : "", name, sizeof name);
      snprintf(key, sizeof key, "pokemonEvolutions:heldItem.%s", name);
      tr(i18n, key, NULL, NULL, NULL, NULL, out, n);
      return true;
    default: return false; /* RANDOM_FORM */
  }
}

/* String.length: UTF-16 units */
static int js_length(const char* s) {
  int n = 0;
  for (; *s; s++) {
    const unsigned char c = (unsigned char)*s;
    if ((c & 0xC0) == 0x80) continue;
    n += c >= 0xF0 ? 2 : 1;
  }
  return n;
}

/* str[0].toLowerCase() + str.slice(1): ASCII and the Latin-1 capitals */
static void lower_first(char* s) {
  unsigned char* u = (unsigned char*)s;
  if (u[0] < 0x80) u[0] = (unsigned char)tolower(u[0]);
  else if (u[0] == 0xC3 && u[1] >= 0x80 && u[1] <= 0x9E && u[1] != 0x97) u[1] += 0x20;
}

void pdt_evolution_text(int evo, const esf_i18n* i18n, char* out, int n) {
  out[0] = 0;
  const gc_evo* e = &gc_evo_data[evo];
  static char part[PARTS][PART];
  int parts = 0;
  char a[PART], b[64], key[160];
  if (e->level > 1) {
    snprintf(a, sizeof a, "%d", e->level);
    tr(i18n, "pokemonEvolutions:atLevel", "lv", a, NULL, NULL, part[parts++], PART);
  }
  if (e->item) {
    snprintf(key, sizeof key, "modifierType:EvolutionItem.%s", e->item < gm_pdf_evo_item_count ? gm_pdf_evo_items[e->item] : "");
    tr(i18n, key, NULL, NULL, NULL, NULL, a, sizeof a);
    tr(i18n, e->item > 50 ? "pokemonEvolutions:ultra" : "pokemonEvolutions:great", NULL, NULL, NULL, NULL, b, sizeof b);
    tr(i18n, "pokemonEvolutions:using", "item", a, "tier", b, part[parts++], PART);
  }
  if (e->n_cond) {
    if (!parts) tr(i18n, "pokemonEvolutions:levelUp", NULL, NULL, NULL, NULL, part[parts++], PART);
    for (int i = 0; i < e->n_cond && parts < PARTS; i++)
      if (cond_text(&gc_evo_conds[e->cond_start + i], i18n, part[parts], PART)) parts++;
  }
  /* drop the empty ones, lower the first letter of all but the first, start a new line past WRAP characters; upstream adds the lengths without the spaces */
  static char joined[PARTS * PART];
  int at = 0, len = 0, index = 0;
  joined[0] = 0;
  for (int i = 0; i < parts && at < (int)sizeof joined - 1; i++) {
    char* s = part[i];
    if (!*s) continue;
    const char* lead = "";
    if (!index) len = js_length(s);
    else {
      if (len + js_length(s) > WRAP) lead = " \n", len = js_length(s);
      else lead = " ", len += js_length(s);
      lower_first(s);
    }
    at += snprintf(joined + at, sizeof joined - (size_t)at, "%s%s", lead, s);
    index++;
  }
  /* .replace(" \n", connector + "\n"): the first break only */
  const char* brk = strstr(joined, " \n");
  if (!brk) {
    snprintf(out, (size_t)n, "%s", joined);
    return;
  }
  tr(i18n, "pokemonEvolutions:connector", NULL, NULL, NULL, NULL, a, sizeof a);
  snprintf(out, (size_t)n, "%.*s%s\n%s", (int)(brk - joined), joined, a, brk + 2);
}

void pdt_biome_label(const pdp_entry* e, const esf_i18n* i18n, char* out, int n) {
  static const int TOD[5] = {0, 1, 2, 3, -1}; /* TimeOfDay of PDP_TOD_DAWN, _DAY, _DUSK, _NIGHT, _ALL */
  char biome[96], tier[96], tods[200] = "", one[64];
  tr_enum(i18n, "biome:", GM_E_BIOME_ID, e->id, "", biome, sizeof biome);
  tr_enum(i18n, "biome:", GM_E_BIOME_POOL_TIER, e->level, "", tier, sizeof tier);
  size_t at = 0;
  for (int i = 0; i < 5 && e->source != PDP_TOD_ALL; i++) {
    if (!(e->source & (1u << i))) continue;
    tr_enum(i18n, "biome:", GM_E_TIME_OF_DAY, TOD[i], "", one, sizeof one);
    at += (size_t)snprintf(tods + at, sizeof tods - at, "%s%s", at ? ", " : "", one);
    if (at >= sizeof tods) at = sizeof tods - 1;
  }
  if (e->source == PDP_TOD_ALL) snprintf(out, (size_t)n, "%s - %s", biome, tier);
  else snprintf(out, (size_t)n, "%s - %s (%s)", biome, tier, tods);
}

/* PokemonSpecies.getExpandedSpeciesName: a regional species (id 2000 and up) as "<region> <name>" */
static void expanded_name(int species, const esf_i18n* i18n, char* out, int n) {
  char name[96];
  tr_enum(i18n, "pokemon:", GM_E_SPECIES_ID, species, "", name, sizeof name);
  if (species < 2000) {
    snprintf(out, (size_t)n, "%s", name);
    return;
  }
  /* appendForm.<the first word of SpeciesId's name>, in camel case */
  const char* id = gm_enum_name(GM_E_SPECIES_ID, species);
  char region[32], key[64];
  int i = 0;
  for (; id && id[i] && id[i] != '_' && i < (int)sizeof region - 1; i++) region[i] = (char)tolower((unsigned char)id[i]);
  region[i] = 0;
  snprintf(key, sizeof key, "pokemonForm:appendForm.%s", region);
  tr(i18n, key, "pokemonName", name, NULL, NULL, out, n);
}

void pdt_species_label(const pdp_entry* e, const esf_i18n* i18n, char* out, int n) {
  const int species = e->id;
  bool append;
  const int form = pdp_entry_form_name(e, &append);
  char name[96], ret[160];
  tr_enum(i18n, "pokemon:", GM_E_SPECIES_ID, species, "", name, sizeof name);
  if (form < 0) {
    expanded_name(species, i18n, out, n);
    return;
  }
  if (!append) { /* a form change: getFormNameToDisplay(form) || species.name */
    esf_form_text(species, form, i18n, ret, sizeof ret);
    snprintf(out, (size_t)n, "%s", *ret ? ret : name);
    return;
  }
  /* getFormNameToDisplay(form, true). No evolution names a mega or gigantamax form, or a regional species, with a form key (pokedexpage_biomes_test walks
   * every list), so only its generic branch is here. */
  esf_form_text(species, form, i18n, ret, sizeof ret);
  tr(i18n, "pokemonForm:appendForm.generic", "pokemonName", name, "formName", ret, out, n);
}

void pdt_form_text(int change, const esf_i18n* i18n, char* out, int n) {
  static const char* const KEY[] = {"ability", "item", "deactivateItem", "timeOfDay", "enter", "leave", "moveLearned", "moveForgotten", "preMove", "postMove",
                                    "weather", "weatherRevert"};
  const gm_pdf_change* c = &gm_pdf_changes[change];
  out[0] = 0;
  int at = 0;
  for (int i = 0; i < c->n_parts && at < n - 1; i++) {
    const gm_pdf_part* p = &gm_pdf_parts[c->part_start + i];
    char key[160], arg[PART], one[PART];
    snprintf(key, sizeof key, "pokemonEvolutions:forms.%s", KEY[p->kind]);
    const char* param = NULL;
    if (p->kind == GM_PDF_ITEM || p->kind == GM_PDF_DEACTIVATE_ITEM) {
      char item[160];
      snprintf(item, sizeof item, "modifierType:FormChangeItem.%s", gm_pdf_items[p->param]);
      tr(i18n, item, NULL, NULL, NULL, NULL, arg, sizeof arg);
      param = "item";
    } else if (p->kind == GM_PDF_MOVE_LEARNED || p->kind == GM_PDF_MOVE_FORGOTTEN) {
      tr_enum(i18n, "move:", GM_E_MOVE_ID, p->param, ".name", arg, sizeof arg);
      param = "move";
    }
    tr(i18n, key, param, arg, NULL, NULL, one, sizeof one);
    at += snprintf(out + at, (size_t)(n - at), "%s%s", i ? ", " : "", one);
  }
}

/* getRibbonKey (utils/ribbon-utils.ts) and ribbonFlagToAssetKey, by RibbonData's bits */
static const char* const RIBBON_KEYS[PDP_RIBBONS] = {
    "monoNormal",  "monoFighting",  "monoFlying", "monoPoison",   "monoGround", "monoRock",     "monoBug",        "monoGhost",  "monoSteel",
    "monoFire",    "monoWater",     "monoGrass",  "monoElectric", "monoPsychic", "monoIce",     "monoDragon",     "monoDark",   "monoFairy",
    "monoGen1",    "monoGen2",      "monoGen3",   "monoGen4",     "monoGen5",   "monoGen6",     "monoGen7",       "monoGen8",   "monoGen9",
    "classic",     "nuzlocke",      "friendship", "flipStats",    "inverse",    "freshStart",   "hardcore",       "limitedCatch", "noHeal",
    "noShop",      "noSupport",     "activePassives"};
static const char* const RIBBON_TYPE_ICONS[18] = {
    "ribbon_normal",   "ribbon_fighting", "ribbon_flying",   "ribbon_poison",  "ribbon_ground", "ribbon_rock",   "ribbon_bug",  "ribbon_ghost",
    "ribbon_steel",    "ribbon_fire",     "ribbon_water",    "ribbon_grass",   "ribbon_electric", "ribbon_psychic", "ribbon_ice", "ribbon_dragon",
    "ribbon_dark",     "ribbon_fairy"};
static const char* const RIBBON_GEN_ICONS[9] = {"ribbon_gen1", "ribbon_gen2", "ribbon_gen3", "ribbon_gen4", "ribbon_gen5",
                                                "ribbon_gen6", "ribbon_gen7", "ribbon_gen8", "ribbon_gen9"};

const char* pdt_ribbon_key(int bit) { return bit >= 0 && bit < PDP_RIBBONS ? RIBBON_KEYS[bit] : ""; }

const char* pdt_ribbon_icon(int bit) {
  if (bit >= 0 && bit < 18) return RIBBON_TYPE_ICONS[bit];
  if (bit >= 18 && bit < 27) return RIBBON_GEN_ICONS[bit - 18];
  if (bit == 27) return "classic_ribbon_default";
  if (bit == 29) return "ribbon_friendship";
  return "ribbon_typeless"; /* the rest have no art of their own upstream */
}

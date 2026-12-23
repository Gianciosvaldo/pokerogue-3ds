/*
 * The species page's main view (source/pokedexpage_model.c) against upstream's own PokedexPageUiHandler: the fixture of
 * pokedex-page.producer.test.ts (fixtures/pokedex-page.native.txt.gz, or the file given). Every view after show() and after each press is rebuilt from the
 * model's fields into the producer's line and compared field by field.
 *
 *   make pokedexpage_model_test && build/pokedexpage_model_test [fixture]
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gc/data.h"
#include "gm_enum_names.h"
#include "pokedexpage_model.h"

static int n_checks, n_failed, n_views, n_presses, n_cases;
#define CHECK(c, ...)                                     \
  do {                                                    \
    n_checks++;                                           \
    if (!(c)) {                                           \
      if (n_failed++ < 20) {                              \
        printf("FAIL line %d: %s: ", __LINE__, #c);       \
        printf(__VA_ARGS__);                              \
        printf("\n");                                     \
      }                                                   \
    }                                                     \
  } while (0)

static gc_system sys;
static char growth[6][32];
static struct {
  char key[40], text[64];
} catkeys[8];
static int n_catkeys;
static struct {
  int id, form;
} notm[64];
static int n_notm;
static struct {
  int id, starter, own;
  char name[64], category[64];
  char forms[40][64];
  int n_forms;
} C;

static const char* FIELD[] = {"number",  "number colour", "name",   "category", "growth label", "growth",        "shiny overlay", "gender", "luck",
                              "type 1",  "type 2",        "form",   "uncaught", "caught count", "hatched",       "candy",         "icons",  "sprite tint",
                              "sprite",  "menu dim",      "cursor", "cycle flags"};
#define N_FIELDS 22

/* the value of getVariantTint(v) */
static const char* VTINT[3] = {"16302112", "2160880", "15208520"};

static const char* category_text(const pdp_view* v) {
  static const char* const SPECIAL[] = {"", "mega", "hoopaUnboundCategory", "calyrexRiderCategory", "palafinHeroCategory", "gimmighoulRoamingCategory"};
  if (!v->category_shown) return "";
  if (!v->category_special) return C.category;
  char key[40];
  if (v->category_special == 1)
    snprintf(key, sizeof key, "mega%sCategory", C.id == 160 ? "Feraligatr" : C.id == 491 ? "Darkrai" : C.id == 678 ? "Meowstic" : "Drampa");
  else
    snprintf(key, sizeof key, "%s", SPECIAL[v->category_special]);
  for (int i = 0; i < n_catkeys; i++)
    if (!strcmp(catkeys[i].key, key)) return catkeys[i].text;
  return "?no key";
}

static const char* type_name(int t) {
  static char b[2][24];
  static int k;
  if (t < 0) return "-";
  k ^= 1;
  return gm_enum_lower(GM_E_POKEMON_TYPE, t, b[k], sizeof b[k]);
}

static void fields_of(const pdp_view* v, char out[N_FIELDS][160]) {
  snprintf(out[0], 160, "%04d", v->dex_number);
  snprintf(out[1], 160, "%s", v->number_gold ? "gold" : "plain");
  snprintf(out[2], 160, "%s", v->name_shown ? C.name : "???");
  snprintf(out[3], 160, "%s", category_text(v));
  snprintf(out[4], 160, "%d", v->growth >= 0);
  snprintf(out[5], 160, "%s", v->growth >= 0 ? growth[v->growth] : "");
  snprintf(out[6], 160, "%d", v->shiny_overlay);
  snprintf(out[7], 160, "%s", v->gender == 0 ? "♂" : v->gender == 1 ? "♀" : "");
  if (v->luck)
    snprintf(out[8], 160, "%d/%s", v->luck, VTINT[(v->luck - 1) > 2 ? 2 : v->luck - 1]);
  else
    snprintf(out[8], 160, "-");
  snprintf(out[9], 160, "%s", type_name(v->type1));
  snprintf(out[10], 160, "%s", type_name(v->type2));
  if (v->form_shown)
    snprintf(out[11], 160, "%s@%d", v->form_blank ? "" : v->form_text_of < C.n_forms ? C.forms[v->form_text_of] : "?", v->form_y);
  else
    snprintf(out[11], 160, "-");
  snprintf(out[12], 160, "%d", v->uncaught);
  if (v->caught_count >= 0)
    snprintf(out[13], 160, "%d", v->caught_count);
  else
    snprintf(out[13], 160, "-");
  if (v->caught_count >= 0 && v->hatched_icon >= 0) {
    if (v->hatched_icon == 4)
      snprintf(out[14], 160, "manaphy:%d", v->hatched_count);
    else
      snprintf(out[14], 160, "%d:%d", v->hatched_icon, v->hatched_count);
  } else
    snprintf(out[14], 160, "-");
  if (v->candy >= 0)
    snprintf(out[15], 160, "×%d/%.4f", v->candy, v->candy_crop);
  else
    snprintf(out[15], 160, "-");
  out[16][0] = 0;
  for (int i = 0; i < 3; i++) {
    const char* t = v->icons[i] == PDP_ICON_HIDDEN ? "-" : v->icons[i] == PDP_ICON_BLACK ? "0" : v->icons[i] == PDP_ICON_GREY ? "8421504" : VTINT[i];
    strcat(out[16], i ? "," : "");
    strcat(out[16], t);
  }
  snprintf(out[17], 160, "%s", v->sprite_tint == PDP_SPRITE_CLEAR ? "-1" : v->sprite_tint == PDP_SPRITE_GREY ? "8421504" : "0");
  char form[16];
  if (v->sprite_form < 0)
    snprintf(form, sizeof form, "undefined");
  else
    snprintf(form, sizeof form, "%d", v->sprite_form);
  snprintf(out[18], 160, "%d,%s,%d,%d", v->sprite_female, form, v->sprite_shiny, v->sprite_variant);
  for (int i = 0; i < PDP_MENU; i++) out[19][i] = v->menu_dark[i] ? '1' : '0';
  out[19][PDP_MENU] = 0;
  snprintf(out[20], 160, "%d", v->menu_cursor);
  snprintf(out[21], 160, "%d%d%d", v->can_shiny, v->can_form, v->can_gender);
}

/* "×12/14.4" and "×12/14.4000" are the same: the number after the slash */
static bool same(int k, const char* got, const char* want) {
  if (k != 15 || got[0] != want[0] || !strchr(got, '/') || !strchr(want, '/')) return !strcmp(got, want);
  const size_t a = (size_t)(strchr(got, '/') - got), b = (size_t)(strchr(want, '/') - want);
  return a == b && !strncmp(got, want, a) && fabs(atof(strchr(got, '/') + 1) - atof(strchr(want, '/') + 1)) < 1e-3;
}

static int split(char* line, char* f[], int max) {
  int n = 0;
  f[n++] = line;
  for (char* p = line; *p && n < max; p++)
    if (*p == '\t') {
      *p = 0;
      f[n++] = p + 1;
    }
  return n;
}

int main(int argc, char** argv) {
  const char* path = argc > 1 ? argv[1] : "fixtures/pokedex-page.native.txt.gz";
  char cmd[512];
  snprintf(cmd, sizeof cmd, "gzip -dcf '%s'", path);
  FILE* in = popen(cmd, "r");
  if (!in) return 2;
  static char line[4096];
  static pdp_state S;
  pdp_prefs given;
  bool have_given = false, open = false;
  int touched[64], n_touched = 0;
  while (fgets(line, sizeof line, in)) {
    line[strcspn(line, "\n")] = 0;
    char* f[32];
    const int n = split(line, f, 32);
    if (!strcmp(f[0], "GROWTH") && n >= 3) {
      snprintf(growth[atoi(f[1]) % 6], 32, "%s", f[2]);
    } else if (!strcmp(f[0], "CATKEY") && n >= 3 && n_catkeys < 8) {
      snprintf(catkeys[n_catkeys].key, sizeof catkeys[0].key, "%s", f[1]);
      snprintf(catkeys[n_catkeys++].text, sizeof catkeys[0].text, "%s", f[2]);
    } else if (!strcmp(f[0], "NOTM") && n >= 3 && n_notm < 64) {
      notm[n_notm].id = atoi(f[1]);
      notm[n_notm++].form = atoi(f[2]);
    } else if (!strcmp(f[0], "CASE") && n >= 7) {
      for (int i = 0; i < n_touched; i++) {
        memset(&sys.dex[touched[i]], 0, sizeof sys.dex[0]);
        memset(&sys.starters[touched[i]], 0, sizeof sys.starters[0]);
      }
      n_touched = 0;
      C.id = atoi(f[2]);
      C.starter = atoi(f[3]);
      C.own = atoi(f[4]);
      snprintf(C.name, sizeof C.name, "%s", f[5]);
      snprintf(C.category, sizeof C.category, "%s", f[6]);
      C.n_forms = 0;
      open = false;
      n_cases++;
    } else if (!strcmp(f[0], "FT") && n >= 3) {
      const int i = atoi(f[1]);
      if (i >= 0 && i < 40) {
        snprintf(C.forms[i], 64, "%s", f[2]);
        C.n_forms = i + 1;
      }
    } else if (!strcmp(f[0], "DEX") && n >= 6) {
      const int id = atoi(f[1]);
      sys.dex[id].seen_attr = strtoull(f[2], NULL, 10);
      sys.dex[id].caught_attr = strtoull(f[3], NULL, 10);
      sys.dex[id].caught_count = (uint32_t)atoi(f[4]);
      sys.dex[id].hatched_count = (uint32_t)atoi(f[5]);
      touched[n_touched++] = id;
    } else if (!strcmp(f[0], "STARTER") && n >= 8) {
      const int id = atoi(f[1]);
      sys.starters[id].candy_count = atoi(f[2]);
      sys.starters[id].friendship = atoi(f[3]);
      sys.starters[id].classic_win_count = atoi(f[6]);
      touched[n_touched++] = id;
    } else if (!strcmp(f[0], "PREF") && n >= 6) {
      have_given = atoi(f[1]) != 0;
      given = (pdp_prefs){atoi(f[2]), atoi(f[3]), atoi(f[4]), atoi(f[5])};
    } else if (!strcmp(f[0], "PRESS") && n >= 3) {
      static const char* const NAMES[] = {"UP", "DOWN", "CYCLE_SHINY", "CYCLE_FORM", "CYCLE_GENDER"};
      int b = -1;
      for (int i = 0; i < 5; i++)
        if (!strcmp(f[1], NAMES[i])) b = i;
      CHECK(open && b >= 0, "a press %s", f[1]);
      if (!open || b < 0) continue;
      const bool ok = pdp_input(&S, (pdp_button)b);
      n_presses++;
      CHECK(ok == (atoi(f[2]) != 0), "case %d species %d press %s: success %d, upstream %s", n_cases - 1, C.id, f[1], ok, f[2]);
    } else if (!strcmp(f[0], "VIEW")) {
      if (!open) {
        const pdp_prefs g = given;
        pdp_open(&S, &sys, (uint16_t)C.id, have_given ? &g : NULL);
        open = true;
        CHECK(S.starter == C.starter && S.own_starter == C.own, "species %d: starters %d/%d, upstream %d/%d", C.id, S.starter, S.own_starter, C.starter, C.own);
      }
      static char got[N_FIELDS][160];
      fields_of(&S.v, got);
      CHECK(n == N_FIELDS + 1, "a view of %d fields", n - 1);
      if (n != N_FIELDS + 1) continue;
      n_views++;
      for (int k = 0; k < N_FIELDS; k++) CHECK(same(k, got[k], f[k + 1]), "case %d species %d view %d, %s: \"%s\", upstream \"%s\"", n_cases - 1, C.id, n_views, FIELD[k], got[k], f[k + 1]);
    } else if (!strcmp(f[0], "CRASH")) {
      CHECK(false, "upstream crashed: %s", n > 1 ? f[1] : "");
    }
  }
  pclose(in);
  /* the species with no TM move */
  for (int i = 0; i < gc_species_dex_info_count; i++) {
    const int id = gc_species_dex_info_data[i].species;
    bool none = false;
    for (int k = 0; k < n_notm; k++) none |= notm[k].id == id;
    CHECK(pdp_has_tms((uint16_t)id, 0) == !none, "TM moves of species %d", id);
  }
  CHECK(n_cases > 0 && n_views > n_cases, "a fixture with cases: %d, %d views", n_cases, n_views);
  printf("pokedexpage_model_test: %d cases, %d views, %d presses, %d checks, %d failed\n", n_cases, n_views, n_presses, n_checks, n_failed);
  return n_failed ? 1 : 0;
}

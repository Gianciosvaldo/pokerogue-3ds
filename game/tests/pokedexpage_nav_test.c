/*
 * The species page's moves between pages and its view toggles (source/pokedexpage_model.c: pdp_nav_*, PDP_TOGGLE_STATS, PDP_TOGGLE_BACK, the cries) against
 * upstream's own PokedexPageUiHandler: the fixture of pokedex-nav.producer.test.ts (fixtures/pokedex-nav.native.txt.gz, or the file given). A case opens a page
 * from a list (a filtered list, none, or species that share a form key) and presses LEFT, RIGHT, B, X, ZR and the lane A buttons; after the opening and after each
 * press the page it is on (species, form, the pages B returns to, the list, both preference sets, the stats view, the back sprite, the variants it remembers),
 * the sounds, the cries played (species and form, and their sound key) and the lane A view are compared field by field.
 *
 *   make pokedexpage_nav_test && build/pokedexpage_nav_test [fixture]
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gc/data.h"
#include "gm_enum_names.h"
#include "menus.h"
#include "pokedexpage_model.h"
#include "pr_data.h"

static int n_checks, n_failed, n_views, n_presses, n_cases, n_cries, n_exits, n_enters;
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
#define MAX_NAMES 1200
static struct {
  int id;
  char name[64], category[64];
} names[MAX_NAMES];
static int n_names;
#define MAX_FT 8192
static struct {
  int id, form;
  char text[64];
} ft[MAX_FT];
static int n_ft;

static const char* FIELD[] = {"number",  "number colour", "name",   "category", "growth label", "growth",        "shiny overlay", "gender", "luck",
                              "type 1",  "type 2",        "form",   "uncaught", "caught count", "hatched",       "candy",         "icons",  "sprite tint",
                              "sprite",  "menu dim",      "cursor", "cycle flags"};
#define N_FIELDS 22
static const char* VTINT[3] = {"16302112", "2160880", "15208520"};

static const char* name_of(int id) {
  for (int i = 0; i < n_names; i++)
    if (names[i].id == id) return names[i].name;
  return "?no name";
}
static const char* category_of(int id) {
  for (int i = 0; i < n_names; i++)
    if (names[i].id == id) return names[i].category;
  return "?no category";
}
static const char* form_text(int id, int form) {
  for (int i = 0; i < n_ft; i++)
    if (ft[i].id == id && ft[i].form == form) return ft[i].text;
  return "?no form";
}

static const char* category_text(const pdp_view* v, int id) {
  static const char* const SPECIAL[] = {"", "mega", "hoopaUnboundCategory", "calyrexRiderCategory", "palafinHeroCategory", "gimmighoulRoamingCategory"};
  if (!v->category_shown) return "";
  if (!v->category_special) return category_of(id);
  char key[40];
  if (v->category_special == 1)
    snprintf(key, sizeof key, "mega%sCategory", id == 160 ? "Feraligatr" : id == 491 ? "Darkrai" : id == 678 ? "Meowstic" : "Drampa");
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

/* lane A's fields, with the sprite's `back` appended */
static void fields_of(const pdp_state* S, char out[N_FIELDS][160]) {
  const pdp_view* v = &S->v;
  snprintf(out[0], 160, "%04d", v->dex_number);
  snprintf(out[1], 160, "%s", v->number_gold ? "gold" : "plain");
  snprintf(out[2], 160, "%s", v->name_shown ? name_of(S->species) : "???");
  snprintf(out[3], 160, "%s", category_text(v, S->species));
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
    snprintf(out[11], 160, "%s@%d", v->form_blank ? "" : form_text(S->species, v->form_text_of), v->form_y);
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
  snprintf(out[18], 160, "%d,%s,%d,%d,%d", v->sprite_female, form, v->sprite_shiny, v->sprite_variant, S->back_sprite);
  for (int i = 0; i < PDP_MENU; i++) out[19][i] = v->menu_dark[i] ? '1' : '0';
  out[19][PDP_MENU] = 0;
  snprintf(out[20], 160, "%d", v->menu_cursor);
  snprintf(out[21], 160, "%d%d%d", v->can_shiny, v->can_form, v->can_gender);
}

/* the candy field is "×n/crop" with a fractional crop: the producer's number is compared after the slash, to a thousandth */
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

static void prefs_text(const pdp_prefs* p, char* out, size_t n) { snprintf(out, n, "%d,%d,%d,%d", p->shiny, p->form, p->female, p->variant); }

int main(int argc, char** argv) {
  const char* path = argc > 1 ? argv[1] : "fixtures/pokedex-nav.native.txt.gz";
  char cmd[512];
  snprintf(cmd, sizeof cmd, "gzip -dcf '%s'", path);
  FILE* in = popen(cmd, "r");
  if (!in) return 2;
  static char line[16384];
  static pdp_state S;
  static pdp_nav nav;
  static uint16_t order[64];
  int n_order = -1, start = 0;
  pdp_prefs given;
  bool have_given = false, open = false;
  int touched[512], n_touched = 0;
  bool all_checked = false;
  while (fgets(line, sizeof line, in)) {
    line[strcspn(line, "\n")] = 0;
    char* f[40];
    const int n = split(line, f, 40);
    if (!strcmp(f[0], "GROWTH") && n >= 3) {
      snprintf(growth[atoi(f[1]) % 6], 32, "%s", f[2]);
    } else if (!strcmp(f[0], "CATKEY") && n >= 3 && n_catkeys < 8) {
      snprintf(catkeys[n_catkeys].key, sizeof catkeys[0].key, "%s", f[1]);
      snprintf(catkeys[n_catkeys++].text, sizeof catkeys[0].text, "%s", f[2]);
    } else if (!strcmp(f[0], "ALL") && n >= 2) {
      /* the order LEFT and RIGHT walk with no list is the table's: every species, by number */
      int count = 0;
      bool same_order = true;
      for (char* p = f[1]; *p;) {
        const int id = atoi(p);
        same_order &= count < PR_SPECIES_COUNT && pr_species_table[count].id == id;
        count++;
        p = strchr(p, ',') ? strchr(p, ',') + 1 : p + strlen(p);
      }
      CHECK(count == PR_SPECIES_COUNT && same_order, "all species: %d, the table has %d", count, PR_SPECIES_COUNT);
      all_checked = true;
    } else if (!strcmp(f[0], "CASE") && n >= 5) {
      for (int i = 0; i < n_touched; i++) {
        memset(&sys.dex[touched[i]], 0, sizeof sys.dex[0]);
        memset(&sys.starters[touched[i]], 0, sizeof sys.starters[0]);
      }
      n_touched = 0;
      n_names = n_ft = 0;
      start = atoi(f[2]);
      n_order = -1;
      if (strcmp(f[3], "-")) {
        n_order = 0;
        for (char* p = f[3]; *p && n_order < 64;) {
          order[n_order++] = (uint16_t)atoi(p);
          p = strchr(p, ',') ? strchr(p, ',') + 1 : p + strlen(p);
        }
      }
      open = false;
      n_cases++;
    } else if (!strcmp(f[0], "NAME") && n >= 4 && n_names < MAX_NAMES) {
      names[n_names].id = atoi(f[1]);
      snprintf(names[n_names].name, 64, "%s", f[2]);
      snprintf(names[n_names++].category, 64, "%s", f[3]);
    } else if (!strcmp(f[0], "FT") && n >= 4 && n_ft < MAX_FT) {
      ft[n_ft].id = atoi(f[1]);
      ft[n_ft].form = atoi(f[2]);
      snprintf(ft[n_ft++].text, 64, "%s", f[3]);
    } else if (!strcmp(f[0], "DEX") && n >= 7) {
      const int id = atoi(f[1]);
      sys.dex[id].seen_attr = strtoull(f[2], NULL, 10);
      sys.dex[id].caught_attr = strtoull(f[3], NULL, 10);
      sys.dex[id].caught_count = (uint32_t)atoi(f[4]);
      sys.dex[id].hatched_count = (uint32_t)atoi(f[5]);
      int k = 0;
      for (char* p = f[6]; *p && k < 6; k++) {
        sys.dex[id].ivs[k] = (uint8_t)atoi(p);
        p = strchr(p, ',') ? strchr(p, ',') + 1 : p + strlen(p);
      }
      if (n_touched < 512) touched[n_touched++] = id;
    } else if (!strcmp(f[0], "STARTER") && n >= 8) {
      const int id = atoi(f[1]);
      sys.starters[id].candy_count = atoi(f[2]);
      sys.starters[id].friendship = atoi(f[3]);
      sys.starters[id].classic_win_count = atoi(f[6]);
      if (n_touched < 512) touched[n_touched++] = id;
    } else if (!strcmp(f[0], "PREF") && n >= 6) {
      have_given = atoi(f[1]) != 0;
      given = (pdp_prefs){atoi(f[2]), atoi(f[3]), atoi(f[4]), atoi(f[5])};
    } else if (!strcmp(f[0], "PRESS") && n >= 6) {
      if (!open) continue;
      /* ok, sel, err and exit as upstream's processInput gives them: its return, the select sound, the error sound, and whether B left the page */
      int ok, sel, err, ex = 0;
      if (!strncmp(f[1], "EVO:", 4)) {
        /* the menu goes down to Evolutions, A lists them; entry k of those that can be chosen opens its page (the sounds of opening the list are lane E's) */
        const int k = atoi(f[1] + 4);
        while (S.cursor != 8) pdp_input(&S, PDP_DOWN);
        static pdp_entry entries[PDP_ENTRIES];
        const int n_entries = S.dark[8] ? -1 : pdp_evolutions(&S, entries);
        int at = -1, seen_ok = 0;
        for (int i = 0; i < n_entries; i++) {
          if (entries[i].kind != PDE_PREVO && entries[i].kind != PDE_EVO && entries[i].kind != PDE_FORM) continue;
          if (seen_ok++ == k) at = i;
        }
        CHECK((k >= 0) == (seen_ok > 0), "case %d press %s on species %d: %d entries to choose, upstream chose %d", n_cases - 1, f[1], S.species, seen_ok, k);
        if (k >= 0 && at >= 0) {
          pdp_nav_enter(&nav, &S, entries[at].id, entries[at].source, entries[at].kind == PDE_FORM);
          n_enters++;
        } else {
          S.n_cries = 0;
        }
        n_presses++;
        continue;
      }
      if (!strcmp(f[1], "LEFT") || !strcmp(f[1], "RIGHT") || !strcmp(f[1], "CANCEL")) {
        const pdp_nav_result r = f[1][0] == 'C' ? pdp_nav_cancel(&nav, &S) : pdp_nav_step(&nav, &S, f[1][0] == 'R');
        ok = r != PDP_NAV_NOTHING;
        sel = r == PDP_NAV_SELECT || r == PDP_NAV_EXIT;
        err = r == PDP_NAV_ERROR;
        ex = r == PDP_NAV_EXIT;
      } else {
        static const struct {
          const char* name;
          pdp_button b;
        } BUTTONS[] = {{"UP", PDP_UP},           {"DOWN", PDP_DOWN},          {"CYCLE_SHINY", PDP_CYCLE_SHINY},   {"CYCLE_FORM", PDP_CYCLE_FORM},
                       {"CYCLE_GENDER", PDP_CYCLE_GENDER}, {"CYCLE_TERA", PDP_TOGGLE_STATS}, {"CYCLE_ABILITY", PDP_TOGGLE_BACK}};
        int found = -1;
        for (size_t i = 0; i < sizeof BUTTONS / sizeof *BUTTONS; i++)
          if (!strcmp(f[1], BUTTONS[i].name)) found = (int)i;
        CHECK(found >= 0, "a press %s", f[1]);
        if (found < 0) continue;
        sel = pdp_input(&S, BUTTONS[found].b);
        err = S.error;
        ok = sel || err;
      }
      n_presses++;
      CHECK(ok == atoi(f[2]) && sel == atoi(f[3]) && err == atoi(f[4]) && ex == atoi(f[5]), "case %d press %s on species %d: ok %d sel %d err %d exit %d, upstream %s/%s/%s/%s", n_cases - 1,
            f[1], S.species, ok, sel, err, ex, f[2], f[3], f[4], f[5]);
      if (ex) {
        n_exits++;
        open = false;
      }
    }
    /* the views that follow */
    else if (!strcmp(f[0], "CRY") || !strcmp(f[0], "WHERE") || !strcmp(f[0], "VIEW")) {
      if (!open) {
        const pdp_prefs g = given;
        pdp_open(&S, &sys, (uint16_t)start, have_given ? &g : NULL);
        pdp_nav_open(&nav, n_order >= 0 ? order : NULL, n_order);
        open = true;
      }
      if (!strcmp(f[0], "CRY")) {
        /* "species:form=key|..." in the order they were played */
        int got = 0;
        char* p = n >= 2 ? f[1] : (char*)"";
        while (*p) {
          const int sp = atoi(p);
          const char* colon = strchr(p, ':');
          const int form = colon ? atoi(colon + 1) : -1;
          const char* eq = strchr(p, '=');
          char key[48] = "";
          if (eq) {
            size_t len = strcspn(eq + 1, "|");
            if (len >= sizeof key) len = sizeof key - 1;
            memcpy(key, eq + 1, len);
            key[len] = 0;
          }
          CHECK(got < S.n_cries, "case %d: upstream cried %d times, the model %d", n_cases - 1, got + 1, S.n_cries);
          if (got < S.n_cries) {
            CHECK(S.cries[got].species == sp && S.cries[got].form == form, "case %d cry %d: %d:%d, upstream %d:%d", n_cases - 1, got, S.cries[got].species, S.cries[got].form, sp, form);
            menu_mon m;
            memset(&m, 0, sizeof m);
            m.species = (uint16_t)S.cries[got].species;
            m.form = (uint8_t)S.cries[got].form;
            char mine[48];
            menu_cry_key(&m, mine, sizeof mine);
            CHECK(!strcmp(mine, key), "case %d cry %d of species %d form %d: key \"%s\", upstream \"%s\"", n_cases - 1, got, sp, form, mine, key);
          }
          got++;
          n_cries++;
          p = strchr(p, '|') ? strchr(p, '|') + 1 : p + strlen(p);
        }
        CHECK(got == S.n_cries, "case %d: upstream cried %d times, the model %d", n_cases - 1, got, S.n_cries);
      } else if (!strcmp(f[0], "WHERE")) {
        CHECK(n == 15, "a where line of %d fields", n - 1);
        if (n != 15) continue;
        char want[64], mine[160];
        CHECK(S.species == atoi(f[1]), "case %d: on species %d, upstream %s", n_cases - 1, S.species, f[1]);
        CHECK(S.form_index == atoi(f[2]), "case %d species %d: form %d, upstream %s", n_cases - 1, S.species, S.form_index, f[2]);
        CHECK(nav.n_back == atoi(f[3]), "case %d: %d pages to return to, upstream %s", n_cases - 1, nav.n_back, f[3]);
        mine[0] = 0;
        for (int i = 0; i < nav.n_back; i++) snprintf(mine + strlen(mine), sizeof mine - strlen(mine), "%s%d", i ? "," : "", nav.back[i].species);
        CHECK(!strcmp(mine, f[4]), "case %d: pages \"%s\", upstream \"%s\"", n_cases - 1, mine, f[4]);
        CHECK((nav.order ? nav.n_order : -1) == atoi(f[5]), "case %d: list of %d, upstream %s", n_cases - 1, nav.order ? nav.n_order : -1, f[5]);
        prefs_text(&S.saved, mine, sizeof mine);
        snprintf(want, sizeof want, "%s", f[6]);
        CHECK(!strcmp(mine, want), "case %d species %d: saved preferences %s, upstream %s", n_cases - 1, S.species, mine, want);
        prefs_text(&S.prefs, mine, sizeof mine);
        CHECK(!strcmp(mine, f[7]), "case %d species %d: starter preferences %s, upstream %s", n_cases - 1, S.species, mine, f[7]);
        CHECK(S.stats_mode == (atoi(f[8]) != 0), "case %d species %d: stats mode %d, upstream %s", n_cases - 1, S.species, S.stats_mode, f[8]);
        CHECK(S.v.chart_shown == (atoi(f[9]) != 0), "case %d species %d: chart shown %d, upstream %s", n_cases - 1, S.species, S.v.chart_shown, f[9]);
        if (S.v.chart_set)
          snprintf(mine, sizeof mine, "%d,%d,%d,%d,%d,%d", S.v.chart_ivs[0], S.v.chart_ivs[1], S.v.chart_ivs[2], S.v.chart_ivs[3], S.v.chart_ivs[4], S.v.chart_ivs[5]);
        else
          snprintf(mine, sizeof mine, "-");
        CHECK(!strcmp(mine, f[10]), "case %d species %d: chart IVs %s, upstream %s", n_cases - 1, S.species, mine, f[10]);
        CHECK(S.v.sprite_shown == (atoi(f[11]) != 0), "case %d species %d: sprite shown %d, upstream %s", n_cases - 1, S.species, S.v.sprite_shown, f[11]);
        CHECK(S.back_sprite == (atoi(f[12]) != 0), "case %d species %d: back sprite %d, upstream %s", n_cases - 1, S.species, S.back_sprite, f[12]);
        CHECK((sys.dex[S.species].seen_attr != 0) == (atoi(f[13]) != 0), "case %d species %d: own seen attribute, upstream %s", n_cases - 1, S.species, f[13]);
        snprintf(mine, sizeof mine, "%d%d%d", S.unlocked_variants[0], S.unlocked_variants[1], S.unlocked_variants[2]);
        CHECK(!strcmp(mine, f[14]), "case %d species %d: unlocked variants %s, upstream %s", n_cases - 1, S.species, mine, f[14]);
      } else {
        static char got[N_FIELDS][160];
        fields_of(&S, got);
        CHECK(n == N_FIELDS + 1, "a view of %d fields", n - 1);
        if (n != N_FIELDS + 1) continue;
        n_views++;
        for (int k = 0; k < N_FIELDS; k++) CHECK(same(k, got[k], f[k + 1]), "case %d species %d view %d, %s: \"%s\", upstream \"%s\"", n_cases - 1, S.species, n_views, FIELD[k], got[k], f[k + 1]);
      }
    } else if (!strcmp(f[0], "CRASH")) {
      CHECK(false, "upstream crashed: %s", n > 1 ? f[1] : "");
    }
  }
  pclose(in);
  CHECK(all_checked, "the order of all species is in the fixture");
  CHECK(n_cases > 0 && n_views > n_cases && n_cries > 0 && n_exits > 0 && n_enters > 0, "a fixture with cases: %d, %d views, %d cries, %d exits, %d entries", n_cases, n_views, n_cries, n_exits, n_enters);
  printf("pokedexpage_nav_test: %d cases, %d views, %d presses, %d cries, %d exits, %d evolution entries, %d checks, %d failed\n", n_cases, n_views, n_presses, n_cries, n_exits, n_enters, n_checks, n_failed);
  return n_failed ? 1 : 0;
}

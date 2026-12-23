/* egsummary_feed_test: the port's data lookups behind the Egg Summary (source/egsummary_feed.c) against upstream's own: the species' egg tier, the root
 * species' three abilities, the hatched Pokemon's ability, the species' four egg moves, the form text and the type of each egg move, for every hatch
 * the model's fixture lists (fixtures/egg-summary.native.txt.gz, made by egg-summary.producer.test.ts). Also esf_hatch_of over a hatch event.
 *
 *   make egsummary_feed_test && build/egsummary_feed_test fixtures/egg-summary.native.txt.gz
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "egsummary_feed.h"
#include "pr_data.h"

static int checks, failed;
#define CHECK(cond, ...)                               \
  do {                                                 \
    checks++;                                          \
    if (!(cond)) {                                     \
      failed++;                                        \
      if (failed < 30) {                               \
        printf("FAIL line %d: %s: ", __LINE__, #cond); \
        printf(__VA_ARGS__);                           \
        printf("\n");                                  \
      }                                                \
    }                                                  \
  } while (0)

static gc_system SYS;

/* the locale strings the fixture carries ("LOCALE key<TAB>text") */
static struct {
  char key[96];
  char text[96];
} loc[1024];
static int n_loc;
static bool loc_exists(void* ud, const char* key) {
  (void)ud;
  for (int i = 0; i < n_loc; i++)
    if (!strcmp(loc[i].key, key)) return true;
  return false;
}
static const char* loc_text(void* ud, const char* key) {
  (void)ud;
  for (int i = 0; i < n_loc; i++)
    if (!strcmp(loc[i].key, key)) return loc[i].text;
  return "";
}
static const esf_i18n I18N = {loc_exists, loc_text, NULL};

static void run_fixture(const char* path) {
  char cmd[512];
  FILE* f;
  const size_t plen = strlen(path);
  if (plen > 3 && !strcmp(path + plen - 3, ".gz")) {
    snprintf(cmd, sizeof cmd, "gzip -dc '%s'", path);
    f = popen(cmd, "r");
  } else {
    f = fopen(path, "r");
  }
  if (!f) {
    printf("FAIL: cannot open %s\n", path);
    failed++;
    return;
  }
  static char line[8192];
  int hatches = 0, forms = 0, formall = 0, pascal = 0, moves = 0;
  while (fgets(line, sizeof line, f)) {
    line[strcspn(line, "\n")] = 0;
    if (!strncmp(line, "HATCH ", 6)) {
      long long v[40];
      int nv = 0;
      char* p = line + 6;
      char* end;
      while (nv < 40) {
        v[nv] = strtoll(p, &end, 10);
        if (end == p) break;
        nv++;
        p = end;
      }
      if (nv != 36) {
        CHECK(0, "bad HATCH line");
        continue;
      }
      const int species = (int)v[1], form = (int)v[2], gender = (int)v[3], ability_index = (int)v[6], ability_id = (int)v[7];
      const int tier = (int)v[26];
      hatches++;
      CHECK(esf_species_tier(species) == tier, "species %d tier: ours %d upstream %d", species, esf_species_tier(species), tier);
      int root[3];
      esf_root_abilities(species, root);
      for (int i = 0; i < 3; i++) CHECK(root[i] == (int)v[27 + i], "species %d root ability %d: ours %d upstream %lld", species, i, root[i], v[27 + i]);
      CHECK(esf_ability(species, form, ability_index) == ability_id, "species %d form %d ability index %d: ours %d upstream %d", species, form, ability_index,
            esf_ability(species, form, ability_index), ability_id);
      int em[4];
      esf_egg_moves(species, em);
      for (int i = 0; i < 4; i++) CHECK(em[i] == (int)v[30 + i], "species %d egg move %d: ours %d upstream %lld", species, i, em[i], v[30 + i]);
      /* a Pokemon is genderless exactly when the species is */
      const pr_species* sp = NULL;
      for (int i = 0; i < PR_SPECIES_COUNT; i++)
        if (pr_species_table[i].id == species) sp = &pr_species_table[i];
      CHECK(sp != NULL, "species %d is in the table", species);
      if (sp) CHECK((gender == -1) == (sp->male_permille < 0), "species %d gender %d, male_permille %d", species, gender, sp->male_permille);
    } else if (!strncmp(line, "LOCALE ", 7)) {
      char* tab = strchr(line + 7, '\t');
      if (tab && n_loc < 1024) {
        *tab = 0;
        snprintf(loc[n_loc].key, sizeof loc[n_loc].key, "%s", line + 7);
        snprintf(loc[n_loc].text, sizeof loc[n_loc].text, "%s", tab + 1);
        n_loc++;
      }
    } else if (!strncmp(line, "FORM ", 5)) {
      int species, form, off = 0;
      if (sscanf(line + 5, "%d %d %n", &species, &form, &off) >= 2) {
        char ours[96];
        esf_form_text(species, form, &I18N, ours, sizeof ours);
        forms++;
        CHECK(!strcmp(ours, line + 5 + off), "species %d form %d: ours '%s' upstream '%s'", species, form, ours, line + 5 + off);
      }
    } else if (!strncmp(line, "FORMALL ", 8)) { /* every form of every starter, not only the hatched ones */
      int species, form, off = 0;
      if (sscanf(line + 8, "%d %d %n", &species, &form, &off) >= 2) {
        char ours[96];
        esf_form_text(species, form, &I18N, ours, sizeof ours);
        formall++;
        CHECK(!strcmp(ours, line + 8 + off), "species %d form %d (all species): ours '%s' upstream '%s'", species, form, ours, line + 8 + off);
      }
    } else if (!strncmp(line, "PASCAL ", 7)) { /* toPascalCase over the form keys and some awkward words: the input, a tab, upstream's output */
      char* tab = strchr(line + 7, '\t');
      if (tab) {
        *tab = 0;
        char ours[96];
        esf_pascal(line + 7, ours, sizeof ours);
        pascal++;
        CHECK(!strcmp(ours, tab + 1), "toPascalCase('%s'): ours '%s' upstream '%s'", line + 7, ours, tab + 1);
      }
    } else if (!strncmp(line, "MOVE ", 5)) {
      int id, type;
      if (sscanf(line + 5, "%d %d", &id, &type) == 2) {
        moves++;
        CHECK(id > 0 && id < PR_MOVE_COUNT && pr_moves[id].type == type, "move %d type: ours %d upstream %d", id, id > 0 && id < PR_MOVE_COUNT ? pr_moves[id].type : -1, type);
      }
    }
  }
  if (plen > 3 && !strcmp(path + plen - 3, ".gz")) pclose(f);
  else fclose(f);
  printf("fixture: %d hatches, %d hatched form texts, %d form texts of all species, %d toPascalCase words (%d locale strings), %d move types\n", hatches, forms, formall, pascal,
         n_loc, moves);
  CHECK(hatches > 0 && forms > 0 && formall > 1000 && pascal > 100 && moves > 0 && n_loc > 100, "the fixture is empty");
}

static void units(void) {
  gc_event e;
  memset(&e, 0, sizeof e);
  e.kind = GC_EV_EGG_HATCH;
  e.a = 415; /* Combee */
  e.b = 2; /* a form, apart from the species and the gender, so a field read from the wrong place shows */
  e.c = 1; /* female */
  e.egg_shiny = true;
  e.egg_variant = 2;
  e.egg_ability_index = 2;
  e.egg_nature = 7;
  for (int i = 0; i < 6; i++) {
    e.egg_ivs[i] = (uint8_t)(10 + i);
    e.egg_previous_ivs[i] = (uint8_t)(20 + i);
  }
  e.egg_move = 681;
  e.egg_caught_before = 0x1234;
  e.egg_nature_before = 0xabcd;
  e.egg_ability_attr_before = 5;
  e.egg_moves_before = 3;
  memset(&SYS, 0, sizeof SYS);
  SYS.starters[415].candy_count = 77;
  SYS.starters[415].egg_moves = 9;
  esm_hatch h;
  esf_hatch_of(&e, &SYS, &h);
  CHECK(h.species == 415 && h.form == 2 && h.gender == 1 && h.shiny && h.variant == 2 && h.ability_index == 2 && h.nature == 7, "identity fields");
  CHECK(h.ability_id == 55, "Combee's hidden ability is Hustle (55): %d", h.ability_id);
  CHECK(h.ivs[0] == 10 && h.ivs[5] == 15 && h.ivs_before[0] == 20 && h.ivs_before[5] == 25, "IVs");
  CHECK(h.caught_before == 0x1234 && h.nature_before == 0xabcd && h.ability_attr_before == 5 && h.egg_moves_before == 3, "before-hatch state");
  CHECK(h.egg_move_unlocked && h.candy == 77 && h.egg_moves_now == 9, "unlock and the profile now");
  e.egg_move = 0;
  esf_hatch_of(&e, NULL, &h);
  CHECK(!h.egg_move_unlocked && h.candy == 0 && h.egg_moves_now == 0, "no unlock, no profile");
}

/* a locale of a few keys, to run the form text over cases the fixture's real locale cannot reach */
static const char* U_KEY[3];
static const char* U_TEXT[3];
static int U_N;
static bool u_exists(void* ud, const char* key) {
  (void)ud;
  for (int i = 0; i < U_N; i++)
    if (!strcmp(U_KEY[i], key)) return true;
  return false;
}
static const char* u_text(void* ud, const char* key) {
  (void)ud;
  for (int i = 0; i < U_N; i++)
    if (!strcmp(U_KEY[i], key)) return U_TEXT[i];
  return "";
}

/* the port's own checks of what the fixture cannot reach: starters are their own roots, so upstream's fall-back to the root species' key and the root's
 * abilities are only ever asked of an evolved species here (written from reading getFormNameToDisplay, not compared) */
static void form_units(void) {
  const esf_i18n u = {u_exists, u_text, NULL};
  char out[96];
  U_N = 0;
  esf_form_text(413, 1, &u, out, sizeof out); /* Wormadam, Sandy Cloak: no key at all -> the form key in Pascal case */
  CHECK(!strcmp(out, "Sandy"), "no key: '%s'", out);
  U_KEY[0] = "pokemonForm:burmySandy";
  U_TEXT[0] = "ROOT";
  U_N = 1;
  esf_form_text(413, 1, &u, out, sizeof out); /* the root species' key (Burmy) */
  CHECK(!strcmp(out, "ROOT"), "the root's key: '%s'", out);
  U_KEY[1] = "pokemonForm:wormadamSandy";
  U_TEXT[1] = "OWN";
  U_N = 2;
  esf_form_text(413, 1, &u, out, sizeof out); /* its own key first */
  CHECK(!strcmp(out, "OWN"), "the species' own key: '%s'", out);
  U_KEY[0] = "pokemonInfo:type.fighting";
  U_TEXT[0] = "FIGHT";
  U_N = 1;
  esf_form_text(493, 1, &u, out, sizeof out); /* Arceus shows its type, from the type's key in camel case */
  CHECK(!strcmp(out, "FIGHT"), "Arceus: '%s'", out);
  esf_form_text(0, 0, &u, out, sizeof out);
  CHECK(out[0] == 0, "species 0 has no form text: '%s'", out);
  for (int i = 0; i < PR_SPECIES_COUNT; i++) {
    if (pr_species_table[i].id < 2000) continue; /* the regional species show their region's name: the summary's own form line is not drawn for them here */
    esf_form_text(pr_species_table[i].id, 0, &u, out, sizeof out);
    CHECK(out[0] == 0, "regional species %d: '%s'", pr_species_table[i].id, out);
    break;
  }
  U_KEY[0] = "pokemonForm:wormadam";
  U_TEXT[0] = "BARE";
  U_KEY[1] = "pokemonForm:wormadamPlant";
  U_TEXT[1] = "PLANT";
  U_N = 2;
  esf_form_text(413, 0, &u, out, sizeof out);
  CHECK(!strcmp(out, "PLANT"), "form 0: '%s'", out);
  esf_form_text(413, 99, &u, out, sizeof out); /* a form the species lacks has no form key (upstream: forms[99]?.formKey ?? "") */
  CHECK(!strcmp(out, "BARE"), "form 99: '%s'", out);
  /* a form without a hidden ability has ability 1 at index 2 (Pokemon.getAbility(true)); Arceus has none: 121 Multitype */
  CHECK(esf_ability(493, 0, 2) == 121 && esf_ability(493, 0, 0) == 121, "Arceus' abilities: %d %d", esf_ability(493, 0, 2), esf_ability(493, 0, 0));
  /* the form picks the abilities: the first species whose form 1 has another first ability than form 0 */
  for (int i = 0; i < PR_SPECIES_COUNT; i++) {
    const pr_species* sp = &pr_species_table[i];
    if (sp->nforms < 2 || pr_forms[sp->form0].ability1 == pr_forms[sp->form0 + 1].ability1) continue;
    CHECK(esf_ability(sp->id, 1, 0) == pr_forms[sp->form0 + 1].ability1 && esf_ability(sp->id, 0, 0) == pr_forms[sp->form0].ability1, "species %d: the form picks the ability", sp->id);
    break;
  }
  int a[3], b[3];
  esf_root_abilities(413, a); /* an evolved species has its root's abilities (Burmy's) */
  esf_root_abilities(412, b);
  CHECK(a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[0] != 0, "Wormadam's root abilities are Burmy's: %d/%d/%d", a[0], a[1], a[2]);
  esf_root_abilities(2, a);
  esf_root_abilities(1, b);
  CHECK(a[0] == b[0] && a[2] == b[2] && b[0] == 65 && b[2] == 34, "Ivysaur's root abilities are Bulbasaur's (Overgrow, Chlorophyll): %d/%d/%d", a[0], a[1], a[2]);
}

int main(int argc, char** argv) {
  form_units();
  units();
  if (argc > 1) run_fixture(argv[1]);
  else printf("no fixture given: unit checks only\n");
  printf("egsummary_feed_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

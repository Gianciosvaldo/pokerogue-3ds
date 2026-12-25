/* pokedexpage_biomes_test: the species page's biome and evolution lists (source/pokedexpage_model.c), their rows and condition texts
 * (source/pokedexpage_text.c) and the list's cursor, against upstream's real handler. The fixture is made by pokedex-biomes.producer.test.ts (see it for the
 * format): the locale's strings first, so the port's texts are built from the strings upstream used.
 *
 * One rule of the port's own, checked here and not against upstream: the cursor walks a biome list's rows. Upstream skips them all (nothing but Cancel can be
 * chosen), so its arrows do nothing on a short list and Up recurses until the stack ends on a long one (the fixture's cursor tokens for biome lists).
 *
 *   make pokedexpage_biomes_test && build/pokedexpage_biomes_test [fixture]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gc/system.h"
#include "pokedexpage_model.h"
#include "pokedexpage_text.h"

static int checks, failed, line_no, case_no;
static void fail(const char* what, const char* got, const char* want) {
  failed++;
  if (failed <= 20) printf("FAIL case %d line %d, %s: port '%s', upstream '%s'\n", case_no, line_no, what, got, want);
}
static void eq_int(const char* what, long long got, long long want) {
  checks++;
  if (got == want) return;
  char a[32], b[32];
  snprintf(a, sizeof a, "%lld", got), snprintf(b, sizeof b, "%lld", want);
  fail(what, a, b);
}
static void eq_str(const char* what, const char* got, const char* want) {
  checks++;
  if (strcmp(got, want)) fail(what, got, want);
}

/* ---- the locale ---- */
typedef struct { char *key, *value; } entry;
static entry* table;
static int table_n, table_cap;
static bool table_sorted;
static int by_key(const void* a, const void* b) { return strcmp(((const entry*)a)->key, ((const entry*)b)->key); }
static const entry* find(const char* key) {
  if (!table_sorted) qsort(table, (size_t)table_n, sizeof *table, by_key), table_sorted = true;
  const entry want = {(char*)key, NULL};
  return bsearch(&want, table, (size_t)table_n, sizeof *table, by_key);
}
static bool has(void* ud, const char* key) { (void)ud; return find(key) != NULL; }
static const char* text(void* ud, const char* key) {
  (void)ud;
  const entry* e = find(key);
  return e ? e->value : key;
}
static const esf_i18n I18N = {has, text, NULL};

/* the fixture's escapes: \n and \\ */
static void unescape(char* s) {
  char* out = s;
  for (; *s; s++) {
    if (*s == '\\' && s[1]) {
      s++;
      *out++ = *s == 'n' ? '\n' : *s;
    } else
      *out++ = *s;
  }
  *out = 0;
}

/* Upstream appends " (P)" / " (N)" to the names of moves it has only partly or not at all; the app's names leave it out (menus/move_names.c) */
static void drop_marks(char* s) {
  for (const char* const* m = (const char* const[]){" (P)", " (N)", NULL}; *m; m++)
    for (char* at; (at = strstr(s, *m));) memmove(at, at + 4, strlen(at + 4) + 1);
}

/* ---- the page ---- */
static gc_system sys;
static pdp_state page;
static bool opened;
static int case_species, case_form;
static void open_page(void) {
  if (opened) return;
  /* the producer's preferences: only a form, or upstream's defaults */
  const pdp_prefs given = {PDP_UNSET, case_form, PDP_UNSET, PDP_UNSET};
  pdp_open(&page, &sys, (uint16_t)case_species, case_form >= 0 ? &given : NULL);
  opened = true;
}

static pdp_entry list[PDP_ENTRIES];
static int list_n = -1, list_i;
static bool biome_list;

enum { STYLE_PLAIN_LIT = 2, STYLE_HEADER = 30, STYLE_DARK = 56 }; /* TextStyle.WINDOW, MONEY_WINDOW, SHADOW_TEXT: the producer prints the numbers */

static void list_done(void) {
  if (list_n >= 0) eq_int("entries in the list", list_i, list_n);
  list_n = -1;
}

static void check_entry(char* f[]) {
  if (list_n < 0 || list_i >= list_n) {
    eq_int("an entry too many", list_i, list_n);
    return;
  }
  const pdp_entry* e = &list[list_i++];
  char label[200], hover[1024], opens[32] = "-";
  unescape(f[1]);
  unescape(f[4]);
  drop_marks(f[4]);
  const bool header = e->kind == PDE_BIOME || e->kind == PDE_PREVO_HEADER || e->kind == PDE_EVO_HEADER || e->kind == PDE_FORMS_HEADER;
  eq_int("can be chosen", !header, atoi(f[3]));
  int style = -1;
  label[0] = 0;
  hover[0] = 0;
  switch (e->kind) {
    case PDE_CANCEL: snprintf(label, sizeof label, "%s", text(NULL, "menu:cancel")); break;
    case PDE_BIOME: pdt_biome_label(e, &I18N, label, sizeof label); break;
    case PDE_PREVO_HEADER: snprintf(label, sizeof label, "%s", text(NULL, "pokedexUiHandler:prevolutions")), style = STYLE_HEADER; break;
    case PDE_EVO_HEADER: snprintf(label, sizeof label, "%s", text(NULL, "pokedexUiHandler:evolutions")), style = STYLE_HEADER; break;
    case PDE_FORMS_HEADER: snprintf(label, sizeof label, "%s", text(NULL, "pokedexUiHandler:forms")), style = STYLE_HEADER; break;
    case PDE_PREVO:
    case PDE_EVO:
      pdt_species_label(e, &I18N, label, sizeof label);
      pdt_evolution_text(e->ref, &I18N, hover, sizeof hover);
      style = e->kind == PDE_EVO ? (e->lit ? STYLE_PLAIN_LIT : STYLE_DARK) : -1;
      break;
    case PDE_FORM:
      pdt_species_label(e, &I18N, label, sizeof label);
      pdt_form_text(e->ref, &I18N, hover, sizeof hover);
      style = e->lit ? STYLE_PLAIN_LIT : STYLE_DARK;
      break;
    default: eq_int("an entry of another list", e->kind, -1); return;
  }
  eq_str("label", label, f[1]);
  eq_int("colour", style, !strcmp(f[2], "-") ? -1 : atoi(f[2]));
  if (e->kind == PDE_PREVO || e->kind == PDE_EVO || e->kind == PDE_FORM) {
    eq_str("the condition shown", hover, f[4]);
    snprintf(opens, sizeof opens, "%d:%d", e->id, e->source);
  }
  if (e->kind != PDE_CANCEL) eq_str("the page it opens", opens, f[5]);
}

/* the port's own rule for a biome list: it opens on its first row, Down and Up move one row at a time over all of them and wrap, the window follows */
static int walked, walked_long;
static void check_walks(const pdp_list* from) {
  pdp_list l = *from;
  eq_int("opens at the top", l.scroll, 0);
  eq_int("on the first row", l.cursor, 0);
  for (int i = 1; i < l.n; i++) {
    pdp_list_move(&l, true);
    eq_int("a row down", l.scroll + l.cursor, i);
    eq_int("the row under the cursor is in the window", l.cursor >= 0 && l.cursor < l.rows && l.scroll >= 0 && l.scroll <= l.n - l.rows, 1);
  }
  pdp_list_move(&l, true);
  eq_int("down from Cancel", l.scroll + l.cursor, 0);
  pdp_list_move(&l, false);
  eq_int("up from the top", l.scroll + l.cursor, l.n - 1);
  eq_int("shows the last rows", l.scroll, l.n - l.rows);
  if (l.n > 1) pdp_list_move(&l, false), eq_int("a row up", l.scroll + l.cursor, l.n - 2);
  walked++;
  if (l.n > l.rows) walked_long++;
}

static void check_cursor(char* f[], int nf) {
  if (list_n <= 0) return;
  pdp_list l;
  pdp_list_open(&l, list, list_n);
  if (biome_list) {
    check_walks(&l);
    return;
  }
  for (int i = 1; i < nf; i++) {
    const char* t = f[i];
    if (i > 1) pdp_list_move(&l, *t++ == 'D');
    if (strstr(t, "CRASH")) {
      eq_str("upstream's cursor", "a list the port does not scroll", "upstream crashed on it");
      return;
    }
    int at = -1, scroll = -1;
    sscanf(t, "%d:%d", &at, &scroll);
    eq_int("the entry under the cursor", l.scroll + l.cursor, at);
    eq_int("the window", l.scroll, scroll);
  }
}

int main(int argc, char** argv) {
  const char* path = argc > 1 ? argv[1] : "fixtures/pokedex-biomes.native.txt.gz";
  char cmd[1024];
  snprintf(cmd, sizeof cmd, "gzip -dcf '%s'", path);
  FILE* in = popen(cmd, "r");
  if (!in) return 2;
  static char line[16384];
  int cases = 0, biomes = 0, evos = 0, rows = 0, texts = 0, refused = 0, empty = 0;
  while (fgets(line, sizeof line, in)) {
    line_no++;
    line[strcspn(line, "\n")] = 0;
    char* f[64];
    int nf = 0;
    for (char* p = line; p && nf < 64; nf++) {
      f[nf] = p;
      p = strchr(p, '\t');
      if (p) *p++ = 0;
    }
    if (!strcmp(f[0], "T") && nf >= 3) {
      unescape(f[2]);
      /* a later line for a key replaces it (the producer's long strings, for the line breaks) */
      entry* had = cases ? (entry*)find(f[1]) : NULL;
      if (had) {
        free(had->value), had->value = strdup(f[2]);
      } else {
        if (table_n == table_cap) table = realloc(table, (size_t)(table_cap = table_cap ? table_cap * 2 : 4096) * sizeof *table);
        table[table_n].key = strdup(f[1]), table[table_n].value = strdup(f[2]), table_n++, table_sorted = false;
      }
    } else if (!strcmp(f[0], "CASE") && nf >= 4) {
      list_done();
      memset(&sys, 0, sizeof sys);
      case_no = atoi(f[1]), case_species = atoi(f[2]), case_form = atoi(f[3]);
      opened = false;
      cases++;
    } else if (!strcmp(f[0], "DEX") && nf >= 4) {
      gc_dex_entry* e = &sys.dex[atoi(f[1])];
      e->seen_attr = strtoull(f[2], NULL, 10);
      e->caught_attr = strtoull(f[3], NULL, 10);
    } else if (!strcmp(f[0], "PRESS") && nf >= 2) {
      open_page();
      pdp_input(&page, !strcmp(f[1], "CYCLE_SHINY") ? PDP_CYCLE_SHINY : !strcmp(f[1], "CYCLE_FORM") ? PDP_CYCLE_FORM : PDP_CYCLE_GENDER);
    } else if ((!strcmp(f[0], "BIOMES") || !strcmp(f[0], "EVOS")) && nf >= 2) {
      open_page();
      list_done();
      biome_list = f[0][0] == 'B';
      list_n = biome_list ? pdp_biomes(&page, list) : pdp_evolutions(&page, list);
      list_i = 0;
      /* a list ends with Cancel; without it the cursor below would not stop */
      if (list_n > 0) eq_int("ends with Cancel", list[list_n - 1].kind, PDE_CANCEL);
      if (list_n > 0 && list[list_n - 1].kind != PDE_CANCEL) list_n = -1;
      if (atoi(f[1]) < 0) {
        /* refused: never seen (no line), or nothing to list (upstream's line) */
        const bool said = nf > 2 && f[2][0];
        eq_int("no list", list_n, said ? 0 : -1);
        if (said) eq_str("upstream's line", f[2], text(NULL, biome_list ? "pokedexUiHandler:noBiomes" : "pokedexUiHandler:noEvolutions")), empty++;
        else refused++;
        list_n = -1;
        continue;
      }
      eq_int("options in the list", list_n, atoi(f[1]));
      biome_list ? biomes++ : evos++;
    } else if (!strcmp(f[0], "E") && nf >= 6) {
      check_entry(f);
      rows++;
      if (strcmp(f[4], "-")) texts++;
    } else if (!strcmp(f[0], "CUR") && nf >= 2) {
      check_cursor(f, nf);
    } else if (!strcmp(f[0], "CRASH") || (nf > 1 && !strcmp(f[1], "CRASH"))) {
      eq_str("upstream ran", f[0], "no crash");
    }
  }
  list_done();
  pclose(in);
  printf("pokedexpage_biomes_test: %d cases, %d biome lists, %d evolution lists, %d rows, %d with a text shown, %d refused, %d empty, %d biome lists walked (%d longer than the window); %d checks, %d failed\n",
         cases, biomes, evos, rows, texts, refused, empty, walked, walked_long, checks, failed);
  return failed || cases < 100 || !walked_long || walked == walked_long ? 1 : 0;
}

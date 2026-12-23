/* egsummary_model_test: the Egg Summary's model (source/egsummary_model.c, source/scroll_grid.c) against upstream's own EggSummaryUiHandler.
 *
 *   make egsummary_model_test && build/egsummary_model_test fixtures/egg-summary.native.txt.gz
 *
 * The fixture is made by egg-summary.producer.test.ts in the pinned upstream checkout (Node 22, TZ=UTC): the real handler and info container, headless,
 * over random batches of hatched eggs (1 to 130 eggs, random profiles: caught forms / shinies / variants / genders, natures, abilities, egg moves, IVs,
 * candy). Per batch this builds the same esm_hatch records, and compares
 *   - the order show() lists the hatches in (egg tier, then species number, ties in hatch order),
 *   - for every hatch the info panel: every text (number, name, candy, gender and its (+), form, ability, nature, shiny (+), the six IVs with their
 *     differences, the four egg moves with their (+) and type bars, the tier frame) and the colour of each label,
 *   - the grid of icons after show(): which of the four decorations each icon has and the animation mode it was last given,
 *   - 300 random UP / DOWN / LEFT / RIGHT presses from a freshly opened summary: the result, the cursor, the scroll position, the hatch in the panel
 *     and every icon of the grid again (decorations and animation mode, hidden icons as "--").
 * Also unit checks. Exit 1 on a failed check. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "egsummary_model.h"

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

/* ------------------------------------------------------------------ the names the fixture ends with */
static char species_n[10000][64];
static char ability_n[1100][64];
static char nature_n[25][32];
static char move_n[1200][64];
static int move_t[1200];
static char stat_n[6][16];
static struct {
  int species, form;
  char name[64];
} forms[2048];
static int n_forms;

static const char* n_species(void* ud, int id) {
  (void)ud;
  return id >= 0 && id < 10000 && species_n[id][0] ? species_n[id] : "?";
}
static const char* n_form(void* ud, int species, int form) {
  (void)ud;
  for (int i = 0; i < n_forms; i++)
    if (forms[i].species == species && forms[i].form == form) return forms[i].name;
  return "";
}
static const char* n_ability(void* ud, int id) {
  (void)ud;
  return id >= 0 && id < 1100 && ability_n[id][0] ? ability_n[id] : "?";
}
static const char* n_nature(void* ud, int id) {
  (void)ud;
  return id >= 0 && id < 25 && nature_n[id][0] ? nature_n[id] : "?";
}
static const char* n_move(void* ud, int id) {
  (void)ud;
  return id >= 0 && id < 1200 && move_n[id][0] ? move_n[id] : "?";
}
static int n_move_type(void* ud, int id) {
  (void)ud;
  return id >= 0 && id < 1200 ? move_t[id] : -1;
}
static const char* n_stat(void* ud, int s) {
  (void)ud;
  return s >= 0 && s < 6 ? stat_n[s] : "?";
}
static const esm_names NAMES = {n_species, n_form, n_ability, n_nature, n_move, n_move_type, n_stat, NULL};

/* ------------------------------------------------------------------ the batch */
#define MAXH 200
static esm_hatch H[MAXH];       /* in hatch order, as the fixture lists them */
static int n_h;
static int order[MAXH];          /* sorted position -> index into H */
static uint8_t animate[MAXH];    /* per sorted position */
static ess_state S;

static const char* colour(bool blue) { return blue ? "blue" : "window"; }

/* the INFO line's fields, as the producer prints them */
static void render_info(const esm_info* o, char* out, size_t cap) {
  char nat[200];
  size_t k = 0;
  for (const char* p = o->nature; *p && k + 3 < sizeof nat; p++) {
    if (*p == '\n') {
      nat[k++] = '\\';
      nat[k++] = 'n';
    } else {
      nat[k++] = *p;
    }
  }
  nat[k] = 0;
  char ivs[300];
  ivs[0] = 0;
  for (int i = 0; i < 6; i++) {
    char d[16];
    if (o->iv[i].diff == ESM_NO_DIFF) d[0] = 0;
    else if (o->iv[i].diff < 0) snprintf(d, sizeof d, "-");
    else snprintf(d, sizeof d, "+%d", o->iv[i].diff);
    snprintf(ivs + strlen(ivs), sizeof ivs - strlen(ivs), "%s%d:%d:%s", i ? "," : "", o->iv[i].value, o->iv[i].perfect ? 1 : 0, d);
  }
  char em[500];
  em[0] = 0;
  for (int i = 0; i < 4; i++) snprintf(em + strlen(em), sizeof em - strlen(em), "%s%s~%d", i ? "," : "", o->egg_move[i].label, o->egg_move[i].type);
  char tier[16];
  if (o->manaphy) snprintf(tier, sizeof tier, "manaphy");
  else snprintf(tier, sizeof tier, "%d", o->tier);
  snprintf(out, cap,
           "num=%04d\tname=%s\tcandy=\xC3\x97%d\trainbow=%d\tgvis=%d\tgtext=%s\tgnew=%d\tfvis=%d\tftext=%s\tflabel=%s\tability=%s\tacolour=%s\talabel=%s\t"
           "nature=%s\tnlabel=%s\tshiny=%d\tsnew=%d\tivs=%s\tem=%s\ttier=%s",
           o->dex_number, o->name, o->candy, o->rainbow ? 1 : 0, o->gender_visible ? 1 : 0,
           o->gender_visible ? (o->gender == 0 ? "\xE2\x99\x82" : "\xE2\x99\x80") : "", o->gender_new ? 1 : 0, o->form_visible ? 1 : 0,
           o->form_visible ? o->form : "", o->form_visible ? colour(o->form_label_blue) : "none", o->ability, o->ability_money ? "money" : "window",
           colour(o->ability_label_blue), nat, colour(o->nature_label_blue), o->shiny ? 1 : 0, o->shiny_new ? 1 : 0, ivs, em, tier);
}

/* the grid as the producer prints it: per container "--" (hidden) or the decorations (shiny 1, hidden ability 2, owned 4, egg move 8) and the animation mode */
static void grid_sig(char* out, size_t cap) {
  size_t o = 0;
  for (int c = 0; c < ess_cell_count(&S) && o + 3 < cap; c++) {
    const int h = ess_cell_hatch(&S, c);
    if (h < 0) {
      out[o++] = '-';
      out[o++] = '-';
    } else {
      esm_icon ic;
      esm_icon_of(&H[order[h]], &ic);
      const int flags = (ic.shiny ? 1 : 0) | (ic.hidden_ability ? 2 : 0) | (ic.owned ? 4 : 0) | (ic.egg_move ? 8 : 0);
      o += (size_t)snprintf(out + o, cap - o, "%x%d", flags, (int)S.mode[c]);
    }
  }
  out[o] = 0;
}

static void open_batch(void) {
  esm_order(H, n_h, order);
  for (int k = 0; k < n_h; k++) {
    esm_icon ic;
    esm_icon_of(&H[order[k]], &ic);
    animate[k] = ic.animate ? 1 : 0;
  }
  ess_open(&S, n_h, animate);
}

static void load_names(const char* path) {
  char cmd[512];
  FILE* f;
  const size_t plen = strlen(path);
  if (plen > 3 && !strcmp(path + plen - 3, ".gz")) {
    snprintf(cmd, sizeof cmd, "gzip -dc '%s'", path);
    f = popen(cmd, "r");
  } else {
    f = fopen(path, "r");
  }
  if (!f) return;
  static char line[8192];
  while (fgets(line, sizeof line, f)) {
    line[strcspn(line, "\n")] = 0;
    int a, b, t, off = 0;
    if (!strncmp(line, "STAT ", 5)) {
      if (sscanf(line + 5, "%d %n", &a, &off) >= 1 && a >= 0 && a < 6) snprintf(stat_n[a], sizeof stat_n[a], "%s", line + 5 + off);
    } else if (!strncmp(line, "SPN ", 4)) {
      if (sscanf(line + 4, "%d %n", &a, &off) >= 1 && a >= 0 && a < 10000) snprintf(species_n[a], sizeof species_n[a], "%s", line + 4 + off);
    } else if (!strncmp(line, "FORM ", 5)) {
      if (sscanf(line + 5, "%d %d %n", &a, &b, &off) >= 2 && n_forms < 2048) {
        forms[n_forms].species = a;
        forms[n_forms].form = b;
        snprintf(forms[n_forms].name, sizeof forms[n_forms].name, "%s", line + 5 + off);
        n_forms++;
      }
    } else if (!strncmp(line, "ABIL ", 5)) {
      if (sscanf(line + 5, "%d %n", &a, &off) >= 1 && a >= 0 && a < 1100) snprintf(ability_n[a], sizeof ability_n[a], "%s", line + 5 + off);
    } else if (!strncmp(line, "NAT ", 4)) {
      if (sscanf(line + 4, "%d %n", &a, &off) >= 1 && a >= 0 && a < 25) snprintf(nature_n[a], sizeof nature_n[a], "%s", line + 4 + off);
    } else if (!strncmp(line, "MOVE ", 5)) {
      if (sscanf(line + 5, "%d %d %n", &a, &t, &off) >= 2 && a >= 0 && a < 1200) {
        move_t[a] = t;
        snprintf(move_n[a], sizeof move_n[a], "%s", line + 5 + off);
      }
    }
  }
  if (plen > 3 && !strcmp(path + plen - 3, ".gz")) pclose(f);
  else fclose(f);
}

static void run_fixture(const char* path) {
  load_names(path); /* the names are written last: read them first */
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
  int cases = 0, infos = 0, steps = 0, in_case = 0;
  while (fgets(line, sizeof line, f)) {
    line[strcspn(line, "\n")] = 0;
    if (!strncmp(line, "CASE ", 5)) {
      int c, total;
      sscanf(line + 5, "%d %d", &c, &total);
      CHECK(total >= 1 && total <= MAXH, "total %d", total);
      n_h = 0;
      memset(H, 0, sizeof H);
      in_case = 1;
      cases++;
    } else if (!strncmp(line, "HATCH ", 6) && in_case) {
      /* HATCH i species form gender shiny variant abilityIndex abilityId nature iv0..5 caughtBefore natureBefore ivBefore0..5 abilityAttrBefore
       * eggMovesBefore eggMoveUnlocked tier rootAbility0..2 eggMove0..3 candyNow eggMovesNow */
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
        CHECK(0, "bad HATCH line (%d values) %s", nv, line);
        continue;
      }
      CHECK(v[0] == n_h, "hatch order");
      esm_hatch* h = &H[n_h < MAXH ? n_h : MAXH - 1];
      int k = 1;
      h->species = (int)v[k++];
      h->form = (int)v[k++];
      h->gender = (int)v[k++];
      h->shiny = v[k++] != 0;
      h->variant = (int)v[k++];
      h->ability_index = (int)v[k++];
      h->ability_id = (int)v[k++];
      h->nature = (int)v[k++];
      for (int j = 0; j < 6; j++) h->ivs[j] = (int)v[k++];
      h->caught_before = (uint64_t)v[k++];
      h->nature_before = (uint32_t)v[k++];
      for (int j = 0; j < 6; j++) h->ivs_before[j] = (int)v[k++];
      h->ability_attr_before = (uint32_t)v[k++];
      h->egg_moves_before = (uint32_t)v[k++];
      h->egg_move_unlocked = v[k++] != 0;
      h->tier = (int)v[k++];
      for (int j = 0; j < 3; j++) h->root_ability[j] = (int)v[k++];
      for (int j = 0; j < 4; j++) h->egg_move[j] = (int)v[k++];
      h->candy = (int)v[k++];
      h->egg_moves_now = (uint32_t)v[k++];
      n_h++;
    } else if (!strncmp(line, "ORDER ", 6)) {
      esm_order(H, n_h, order);
      char ours[1500] = "";
      for (int k = 0; k < n_h; k++) snprintf(ours + strlen(ours), sizeof ours - strlen(ours), "%s%d", k ? " " : "", order[k]);
      CHECK(!strcmp(ours, line + 6), "order of %d hatches: ours '%s', upstream '%s'", n_h, ours, line + 6);
    } else if (!strncmp(line, "INFO ", 5)) {
      int i, off = 0;
      sscanf(line + 5, "%d%n", &i, &off);
      const char* upstream = line + 5 + off + 1; /* after the tab */
      CHECK(i >= 0 && i < n_h, "info index %d", i);
      if (i < 0 || i >= n_h) continue;
      esm_info o;
      esm_info_of(&H[i], &NAMES, &o);
      char ours[2000];
      render_info(&o, ours, sizeof ours);
      infos++;
      CHECK(!strcmp(ours, upstream), "hatch %d of %d (species %d): ours\n  %s\nupstream\n  %s", i, n_h, H[i].species, ours, upstream);
    } else if (!strncmp(line, "ICON ", 5)) {
      int n, off = 0;
      sscanf(line + 5, "%d %n", &n, &off);
      open_batch();
      char ours[1500];
      grid_sig(ours, sizeof ours);
      CHECK(n == ess_cell_count(&S), "cells: ours %d upstream %d", ess_cell_count(&S), n);
      CHECK(!strcmp(ours, line + 5 + off), "icons after show on %d hatches: ours '%s' upstream '%s'", n_h, ours, line + 5 + off);
    } else if (!strncmp(line, "NAV0 ", 5)) {
      int cur, scroll, detail, off = 0;
      sscanf(line + 5, "%d %d %d %n", &cur, &scroll, &detail, &off);
      open_batch();
      char ours[1500];
      grid_sig(ours, sizeof ours);
      CHECK(S.cursor == cur && S.grid.scroll == scroll, "open: cursor %d scroll %d, upstream %d %d", S.cursor, S.grid.scroll, cur, scroll);
      CHECK(order[S.detail] == detail, "open: panel shows %d, upstream %d", order[S.detail], detail);
      CHECK(!strcmp(ours, line + 5 + off), "open: icons ours '%s' upstream '%s'", ours, line + 5 + off);
      steps++;
    } else if (!strncmp(line, "NAV ", 4)) {
      int b, ok, cur, scroll, detail, off = 0;
      sscanf(line + 4, "%d %d %d %d %d %n", &b, &ok, &cur, &scroll, &detail, &off);
      const bool r = ess_input(&S, (sg_dir)b);
      char ours[1500];
      grid_sig(ours, sizeof ours);
      CHECK(r == (ok != 0), "press %d on %d hatches: ours %d upstream %d", b, n_h, r, ok);
      CHECK(S.cursor == cur && S.grid.scroll == scroll, "press %d on %d hatches: cursor %d scroll %d, upstream %d %d", b, n_h, S.cursor, S.grid.scroll, cur, scroll);
      CHECK(order[S.detail] == detail, "press %d on %d hatches: panel shows %d, upstream %d", b, n_h, order[S.detail], detail);
      CHECK(!strcmp(ours, line + 4 + off), "press %d on %d hatches (cursor %d scroll %d): icons ours '%s' upstream '%s'", b, n_h, cur, scroll, ours, line + 4 + off);
      steps++;
    }
  }
  if (plen > 3 && !strcmp(path + plen - 3, ".gz")) pclose(f);
  else fclose(f);
  printf("fixture: %d batches, %d info panels, %d navigation steps\n", cases, infos, steps);
  CHECK(cases > 0 && infos > 0 && steps > 0, "the fixture is empty");
}

/* ------------------------------------------------------------------ unit checks */
static const char* long_form(void* ud, int species, int form) {
  (void)ud;
  (void)species;
  (void)form;
  return "Thirteen Chars+++"; /* 17 characters */
}
static const char* sixteen_form(void* ud, int species, int form) {
  (void)ud;
  (void)species;
  (void)form;
  return "Sixteen Chars!!!"; /* exactly 16: not cut */
}

static void units(void) {
  esm_hatch h;
  memset(&h, 0, sizeof h);
  h.species = 25;
  h.gender = 0;
  h.caught_before = 0;
  h.ability_index = 0;
  for (int i = 0; i < 6; i++) h.ivs[i] = 31;
  h.egg_move[0] = h.egg_move[1] = h.egg_move[2] = h.egg_move[3] = -1;
  esm_names nm = NAMES;
  esm_info o;

  /* a species with no egg moves: four unknown bars and "???" */
  esm_info_of(&h, &nm, &o);
  for (int i = 0; i < 4; i++) CHECK(o.egg_move[i].type == -1 && !strcmp(o.egg_move[i].label, "???"), "no egg moves: bar %d", i);
  CHECK(o.iv[0].diff == ESM_NO_DIFF && o.iv[0].perfect, "a first catch has no IV differences");
  CHECK(o.gender_new && o.rainbow == false, "a first catch: new gender");

  /* the form text is cut at more than 16 characters (13 and "..."), not at 16 */
  nm.form = long_form;
  esm_info_of(&h, &nm, &o);
  CHECK(!strcmp(o.form, "Thirteen Char..."), "the cut form: '%s'", o.form);
  nm.form = sixteen_form;
  esm_info_of(&h, &nm, &o);
  CHECK(!strcmp(o.form, "Sixteen Chars!!!"), "16 characters stay whole: '%s'", o.form);

  /* the tier frame of Manaphy and Phione */
  h.species = 490;
  esm_info_of(&h, &NAMES, &o);
  CHECK(o.manaphy, "Manaphy");
  h.species = 489;
  esm_info_of(&h, &NAMES, &o);
  CHECK(o.manaphy, "Phione");
  h.species = 488;
  esm_info_of(&h, &NAMES, &o);
  CHECK(!o.manaphy, "Cresselia");

  /* the icon rule */
  esm_icon ic;
  memset(&h, 0, sizeof h);
  h.species = 1;
  esm_icon_of(&h, &ic);
  CHECK(ic.owned && ic.animate, "nothing caught: owned ball and bounce");
  h.caught_before = 1 | 4 | 16 | 128; /* non-shiny, male, default variant, default form */
  esm_icon_of(&h, &ic);
  CHECK(!ic.owned && !ic.animate && !ic.shiny && !ic.hidden_ability && !ic.egg_move, "an ordinary repeat hatch: no decoration, no bounce");
  h.form = 1;
  esm_icon_of(&h, &ic);
  CHECK(ic.owned && ic.animate, "a new form");
  h.form = 0;
  h.shiny = true;
  esm_icon_of(&h, &ic);
  CHECK(ic.shiny && !ic.owned && ic.animate, "a first shiny bounces but has no owned ball");
  h.variant = 1;
  h.shiny = false;
  esm_icon_of(&h, &ic);
  CHECK(ic.animate, "a new variant bit bounces");

  /* the order: tier first, then species, ties in hatch order */
  esm_hatch o4[4];
  memset(o4, 0, sizeof o4);
  o4[0].tier = 2; o4[0].species = 5;
  o4[1].tier = 0; o4[1].species = 9;
  o4[2].tier = 0; o4[2].species = 9;
  o4[3].tier = 0; o4[3].species = 3;
  int ord[4];
  esm_order(o4, 4, ord);
  CHECK(ord[0] == 3 && ord[1] == 1 && ord[2] == 2 && ord[3] == 0, "order %d %d %d %d", ord[0], ord[1], ord[2], ord[3]);

  /* the grid: 99 hatches never scroll, 100 scroll once */
  uint8_t anim[130];
  memset(anim, 0, sizeof anim);
  ess_state s;
  ess_open(&s, 99, anim);
  CHECK(ess_cell_count(&s) == 99 && ess_cell_shown(&s) == 99, "99 hatches fill the grid");
  for (int i = 0; i < 12; i++) ess_input(&s, SG_DOWN);
  CHECK(s.grid.scroll == 0, "99 hatches: no scrolling");
  ess_open(&s, 100, anim);
  for (int i = 0; i < 9; i++) ess_input(&s, SG_DOWN);
  CHECK(s.grid.scroll == 1 && ess_cell_shown(&s) == 89 && ess_cell_hatch(&s, 88) == 99 && ess_cell_hatch(&s, 89) == -1, "100 hatches: one scroll, 89 shown");
  ess_open(&s, 1, anim);
  CHECK(s.cursor == 0 && s.detail == 0 && s.mode[0] == ESS_ANIM_ACTIVE, "one hatch: the cursor icon is active");
  CHECK(!ess_input(&s, SG_LEFT) || s.cursor == 0, "one hatch: the cursor stays");
  CHECK(!ess_select_cell(&s, 1), "a tap on an empty cell does nothing");
}

int main(int argc, char** argv) {
  units();
  if (argc > 1) run_fixture(argv[1]);
  else printf("no fixture given: unit checks only\n");
  printf("egsummary_model_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

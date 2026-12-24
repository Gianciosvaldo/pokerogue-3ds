/* pokedexpage_moves_test: the species page's level moves, egg moves and TM moves (source/pokedexpage_model.c), and the figures of the move box (battle-core's
 * move table), against upstream's real handler. The fixtures are made by pokedex-moves.producer.test.ts and pokedex-tm.producer.test.ts (see them for the format).
 *
 *   make pokedexpage_moves_test && build/pokedexpage_moves_test [fixture]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gc/system.h"
#include "gm_enum_names.h"
#include "pokedexpage_model.h"
#include "pr_data.h"

static int checks, failed, line_no, case_no;
static void fail(const char* what, const char* got, const char* want) {
  failed++;
  if (failed <= 20) printf("FAIL case %d line %d, %s: model '%s', upstream '%s'\n", case_no, line_no, what, got, want);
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

#define NMV 1000
static struct { int power, accuracy, pp, type, category; char name[40]; } mv[NMV];
static char hdr_common[32], hdr_rare[32], hdr_cancel[32];
static char note_evo[96], note_recall[96], note_starter[96], note_level[96], note_cancel[96], note_prevo[128];
static int style_value, style_shadow, style_money;
static char note_no_tm[96], note_tm[128], tier_name[8][24];
static const char* move_name(int id) { return id > 0 && id < NMV ? mv[id].name : ""; }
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

/* one list's expected lines: the model's entries, then upstream's E lines are compared one by one */
static pdp_entry list[PDP_ENTRIES];
static int list_n, list_i;
static bool list_is_egg, list_is_tm;

static void check_move(int id) {
  if (id <= 0 || id >= NMV || id >= PR_MOVE_COUNT || !mv[id].name[0]) {
    eq_int("a move the fixture names", -1, id);
    return;
  }
  eq_int("move power", pr_moves[id].power, mv[id].power);
  eq_int("move accuracy", pr_moves[id].accuracy, mv[id].accuracy);
  eq_int("move pp", pr_moves[id].pp, mv[id].pp);
  eq_int("move type", pr_moves[id].type, mv[id].type);
  eq_int("move category", pr_moves[id].category, mv[id].category);
}

static void check_entry(char* f[], int nf) {
  if (nf < 7) return;
  if (list_i >= list_n) {
    eq_int("an entry more than the model has", list_i, list_n - 1);
    list_i++;
    return;
  }
  const pdp_entry* e = &list[list_i++];
  char label[96], color[16], line[160], icon[16];
  int selectable = 1, shown = -1;
  strcpy(color, "-");
  strcpy(line, "-");
  strcpy(icon, "-");
  if (e->kind == PDE_MOVE && list_is_tm) {
    shown = e->id;
    check_move(e->id);
    snprintf(label, sizeof label, "  %s", move_name(e->id));
    char type[24];
    snprintf(icon, sizeof icon, "tm_%s", gm_enum_lower(GM_E_POKEMON_TYPE, pr_moves[e->id].type, type, sizeof type));
    int number = 0, tier = 0;
    eq_int("a TM", pdp_tm_info(e->id, &number, &tier), 1);
    char num[12];
    snprintf(num, sizeof num, "%03d", number);
    const char* n = strstr(note_tm, "%N%");
    const char* t = strstr(note_tm, "%T%");
    if (!n || !t || t < n) eq_str("the TM line's places", note_tm, "%N% then %T%");
    else snprintf(line, sizeof line, "%.*s%s%.*s%s%s", (int)(n - note_tm), note_tm, num, (int)(t - (n + 3)), n + 3, tier_name[tier & 7], t + 3);
  } else if (e->kind == PDE_MOVE) {
    shown = e->id;
    check_move(e->id);
    const char* name = e->id > 0 && e->id < NMV ? mv[e->id].name : "?";
    if (list_is_egg) {
      snprintf(label, sizeof label, "%s", name);
      snprintf(color, sizeof color, "%d", e->lit ? style_value : style_shadow);
    } else {
      /* the level, padded to three with figure spaces */
      char num[24] = "";
      if (e->level > 0) snprintf(num, sizeof num, "%d", e->level);
      label[0] = 0;
      for (size_t i = strlen(num); i < 3; i++) strcat(label, "\xe2\x80\x87");
      snprintf(label + strlen(label), sizeof label - strlen(label), "%s %s", num, name);
      if (e->source > 1) strcpy(icon, "big_mushroom");
      const pdp_note note = pdp_move_note(e);
      const char* t = note == PDP_NOTE_EVOLUTION ? note_evo : note == PDP_NOTE_RECALL ? note_recall : note == PDP_NOTE_STARTER ? note_starter : note_level;
      snprintf(line, sizeof line, "%s", t);
      if (note == PDP_NOTE_PREVO) {
        const char* at = strstr(note_prevo, "%L%");
        snprintf(line, sizeof line, "%.*s%d%s", at ? (int)(at - note_prevo) : 0, note_prevo, e->level, at ? at + 3 : "?");
      }
    }
  } else if (e->kind == PDE_COMMON_HEADER || e->kind == PDE_RARE_HEADER) {
    snprintf(label, sizeof label, "%s", e->kind == PDE_COMMON_HEADER ? hdr_common : hdr_rare);
    snprintf(color, sizeof color, "%d", style_money);
    selectable = 0;
  } else {
    snprintf(label, sizeof label, "%s", e->kind == PDE_CANCEL ? hdr_cancel : "?");
    if (!list_is_egg && !list_is_tm) snprintf(line, sizeof line, "%s", note_cancel);
  }
  char a[16];
  snprintf(a, sizeof a, "%d", shown);
  eq_str("entry label", label, f[1]);
  eq_str("entry colour", color, f[2]);
  eq_int("entry selectable", selectable, atoi(f[3]));
  eq_str("the move shown", a, f[4]);
  eq_str("the line under the list", line, f[5]);
  eq_str("entry icon", icon, f[6]);
}

static void list_done(void) {
  if (list_n >= 0 && list_i != list_n) eq_int("entries", list_n, list_i);
  list_n = -1;
  list_i = 0;
}

int main(int argc, char** argv) {
  const char* path = argc > 1 ? argv[1] : "fixtures/pokedex-moves.native.txt.gz";
  char cmd[1024];
  snprintf(cmd, sizeof cmd, "gzip -dcf '%s'", path);
  FILE* in = popen(cmd, "r");
  if (!in) return 2;
  static char line[4096];
  int cases = 0, levels = 0, eggs = 0, none = 0, moved = 0, tms = 0, no_tms = 0;
  list_n = -1;
  while (fgets(line, sizeof line, in)) {
    line_no++;
    line[strcspn(line, "\n")] = 0;
    char* f[48];
    int nf = 0;
    for (char* p = line; p && nf < 48; nf++) {
      f[nf] = p;
      p = strchr(p, '\t');
      if (p) *p++ = 0;
    }
    if (!strcmp(f[0], "HDR") && nf >= 3) {
      snprintf(!strcmp(f[1], "common") ? hdr_common : !strcmp(f[1], "rare") ? hdr_rare : hdr_cancel, 32, "%s", f[2]);
    } else if (!strcmp(f[0], "STYLE") && nf >= 4) {
      style_value = atoi(f[1]), style_shadow = atoi(f[2]), style_money = atoi(f[3]);
    } else if (!strcmp(f[0], "NOTE") && nf >= 3) {
      if (!strcmp(f[1], "onlyEvolutionMove")) snprintf(note_evo, sizeof note_evo, "%s", f[2]);
      else if (!strcmp(f[1], "onlyRecallMove")) snprintf(note_recall, sizeof note_recall, "%s", f[2]);
      else if (!strcmp(f[1], "onStarterSelectMove")) snprintf(note_starter, sizeof note_starter, "%s", f[2]);
      else if (!strcmp(f[1], "byLevelUpMove")) snprintf(note_level, sizeof note_level, "%s", f[2]);
      else if (!strcmp(f[1], "showLevelMoves")) snprintf(note_cancel, sizeof note_cancel, "%s", f[2]);
      else if (!strcmp(f[1], "prevoRelearnMove")) snprintf(note_prevo, sizeof note_prevo, "%s", f[2]);
      else if (!strcmp(f[1], "noTmMoves")) snprintf(note_no_tm, sizeof note_no_tm, "%s", f[2]);
      else if (!strcmp(f[1], "tmMove")) snprintf(note_tm, sizeof note_tm, "%s", f[2]);
    } else if (!strcmp(f[0], "TIER") && nf >= 3) {
      snprintf(tier_name[atoi(f[1]) & 7], 24, "%s", f[2]);
    } else if (!strcmp(f[0], "MOVE") && nf >= 8) {
      const int id = atoi(f[1]);
      if (id > 0 && id < NMV) {
        mv[id].power = atoi(f[2]), mv[id].accuracy = atoi(f[3]), mv[id].pp = atoi(f[4]), mv[id].type = atoi(f[5]), mv[id].category = atoi(f[6]);
        snprintf(mv[id].name, sizeof mv[id].name, "%s", f[7]);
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
    } else if (!strcmp(f[0], "STARTER") && nf >= 3) {
      sys.starters[atoi(f[1])].egg_moves = (uint8_t)atoi(f[2]);
    } else if (!strcmp(f[0], "PRESS") && nf >= 2) {
      open_page();
      pdp_input(&page, !strcmp(f[1], "CYCLE_SHINY") ? PDP_CYCLE_SHINY : !strcmp(f[1], "CYCLE_FORM") ? PDP_CYCLE_FORM : PDP_CYCLE_GENDER);
    } else if (!strcmp(f[0], "TM") && nf >= 2) {
      open_page();
      list_done();
      list_is_egg = false, list_is_tm = true;
      list_n = pdp_tm_moves(&page, move_name, list);
      list_i = 0;
      if (atoi(f[1]) < 0) {
        /* refused: never seen (no line), or no TM to show (upstream's line) */
        const bool said = nf > 2 && f[2][0];
        eq_int("no TM list", list_n, said ? 0 : -1);
        if (said) eq_str("upstream's line", f[2], note_no_tm), no_tms++;
        list_n = -1;
        continue;
      }
      eq_int("TM moves", list_n, atoi(f[1]));
      if (list_n > 1 && nf >= 3) eq_int("the move shown first", list[0].id, atoi(f[2]));
      tms += list_n > 0;
    } else if ((!strcmp(f[0], "LEVEL") || !strcmp(f[0], "EGG")) && nf >= 2) {
      open_page();
      list_done();
      list_is_egg = f[0][0] == 'E', list_is_tm = false;
      list_n = list_is_egg ? pdp_egg_moves(&page, list) : pdp_level_moves(&page, list);
      list_i = 0;
      if (!strcmp(f[1], "CRASH")) {
        /* upstream throws building the list of a starter with no egg moves; the model says there are none */
        eq_int("egg moves of a starter without them", list_n, 0);
        eq_int("upstream's error is the missing name", nf > 2 && strstr(f[2], "reading 'name'") != NULL, 1);
        none++;
        list_n = -1;
        continue;
      }
      eq_int(list_is_egg ? "egg moves" : "level moves", list_n, atoi(f[1]));
      if (atoi(f[1]) < 0) {
        list_n = -1;
        continue;
      }
      if (list_n > 1 && nf >= 3) eq_int("the move shown first", list[list_is_egg ? 1 : 0].id, atoi(f[2]));
      *(list_is_egg ? &eggs : &levels) += list_n > 0;
    } else if (!strcmp(f[0], "E") && list_n >= 0) {
      check_entry(f, nf);
    } else if (!strcmp(f[0], "CUR") && list_n > 0 && nf >= 2) {
      pdp_list l;
      pdp_list_open(&l, list, list_n);
      int at = 0, scroll = 0;
      for (int i = 1; i < nf; i++) {
        const char* s = f[i];
        if (i > 1) pdp_list_move(&l, *s++ == 'D');
        if (sscanf(s, "%d:%d", &at, &scroll) != 2) break;
        eq_int("list cursor", l.scroll + l.cursor, at);
        eq_int("list scroll", l.scroll, scroll);
        moved++;
      }
    } else if (!strcmp(f[0], "CRASH")) {
      failed++;
      printf("FAIL the producer crashed: %s\n", nf > 1 ? f[1] : "");
    }
  }
  list_done();
  pclose(in);
  if (!cases || (!(levels && eggs && none) && !(tms && no_tms))) {
    printf("FAIL nothing compared (%d cases, %d level lists, %d egg lists, %d without)\n", cases, levels, eggs, none);
    failed++;
  }
  if (!moved) {
    printf("FAIL no list was walked\n");
    failed++;
  }
  if (tms) printf("pokedexpage_moves_test: %d cases, %d TM lists, %d without a TM, %d cursor places, %d checks, %d failed\n", cases, tms, no_tms, moved, checks, failed);
  else printf("pokedexpage_moves_test: %d cases, %d level lists, %d egg lists, %d without egg moves, %d cursor places, %d checks, %d failed\n", cases, levels, eggs, none, moved, checks, failed);
  return failed ? 1 : 0;
}

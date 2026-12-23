/* pokedexpage_candy_test: the species page's candy menu (source/pokedexpage_model.c) and the purchases it makes through game-core, against upstream's real
 * handler. The fixture is made by pokedex-candy.producer.test.ts (see it for the format): the locale's strings first.
 *
 * The oracle is the pin with the balance and egg-price overlays (battle-core/tools/), so an egg costs upstream 1.12.3.0's flat price as it does in game-core.
 *
 *   make pokedexpage_candy_test && build/pokedexpage_candy_test [fixture]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gc/gacha.h"
#include "gc/system.h"
#include "pokedexpage_model.h"
#include "pr/run.h"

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

static char t_passive[128], t_reduce[128], t_egg[128], t_cancel[64], t_full[128];

static gc_system sys;
static pdp_state page;
static bool opened;
static int case_species, case_form;
static pdp_candy list[PDP_CANDIES];
static int list_n, list_i;

static void open_page(void) {
  if (opened) return;
  const pdp_prefs given = {PDP_UNSET, case_form, PDP_UNSET, PDP_UNSET};
  pdp_open(&page, &sys, (uint16_t)case_species, case_form >= 0 ? &given : NULL);
  list_n = pdp_candies(&page, list);
  list_i = 0;
  opened = true;
}

int main(int argc, char** argv) {
  const char* path = argc > 1 ? argv[1] : "fixtures/pokedex-candy.native.txt.gz";
  char cmd[1024];
  snprintf(cmd, sizeof cmd, "gzip -dcf '%s'", path);
  FILE* in = popen(cmd, "r");
  if (!in) return 2;
  static char line[4096];
  int cases = 0, menus = 0, refused = 0, rows = 0, bought[4] = {0}, denied = 0, full = 0;
  while (fgets(line, sizeof line, in)) {
    line_no++;
    line[strcspn(line, "\n")] = 0;
    char* f[16];
    int nf = 0;
    for (char* p = line; p && nf < 16; nf++) {
      f[nf] = p;
      p = strchr(p, '\t');
      if (p) *p++ = 0;
    }
    if (!strcmp(f[0], "T")) {
      char* to = !strcmp(f[1], "pokedexUiHandler:unlockPassive")     ? t_passive
                 : !strcmp(f[1], "starterSelectUiHandler:reduceCost") ? t_reduce
                 : !strcmp(f[1], "pokedexUiHandler:sameSpeciesEgg")   ? t_egg
                 : !strcmp(f[1], "menu:cancel")                       ? t_cancel
                                                                      : t_full;
      snprintf(to, 64, "%s", f[2]);
    } else if (!strcmp(f[0], "CASE")) {
      case_no = atoi(f[1]), case_species = atoi(f[2]), case_form = atoi(f[3]);
      memset(&sys, 0, sizeof sys);
      opened = false;
      cases++;
    } else if (!strcmp(f[0], "DEX")) {
      const int s = atoi(f[1]);
      sys.dex[s].seen_attr = strtoull(f[2], NULL, 10);
      sys.dex[s].caught_attr = strtoull(f[3], NULL, 10);
      sys.dex[s].hatched_count = (uint32_t)atoi(f[4]);
    } else if (!strcmp(f[0], "SD")) {
      const int s = atoi(f[1]);
      sys.starters[s].candy_count = (uint32_t)atoi(f[2]);
      sys.starters[s].passive_attr = (uint8_t)atoi(f[3]);
      sys.starters[s].value_reduction = (uint8_t)atoi(f[4]);
    } else if (!strcmp(f[0], "EGGS")) {
      sys.n_eggs = atoi(f[1]);
    } else if (!strcmp(f[0], "CRASH") || (!strcmp(f[0], "STATS") && !strcmp(f[1], "CRASH"))) {
      eq_str("upstream", "a page the port opens", "upstream crashed on it");
    } else if (!strcmp(f[0], "STATS")) {
      open_page();
      const int n = atoi(f[1]);
      eq_int("options in the menu", list_n, n);
      if (n < 0) {
        eq_str("the error sound", "E", f[2]);
        refused++;
      } else {
        menus++;
      }
    } else if (!strcmp(f[0], "OPT")) {
      if (list_i >= list_n) {
        eq_int("an option too many", list_i, list_n);
        continue;
      }
      const pdp_candy* c = &list[list_i++];
      char label[200] = "";
      if (c->kind == PDP_CANDY_PASSIVE) snprintf(label, sizeof label, "\xC3\x97%d %s", c->cost, t_passive);
      else if (c->kind == PDP_CANDY_REDUCTION) {
        const char* at = strstr(t_reduce, "{{newCost}}");
        if (at) snprintf(label, sizeof label, "\xC3\x97%d %.*s%.17g%s", c->cost, (int)(at - t_reduce), t_reduce, c->value, at + 11);
      } else if (c->kind == PDP_CANDY_CANCEL) snprintf(label, sizeof label, "%s", t_cancel);
      else snprintf(label, sizeof label, "\xC3\x97%d %s", c->cost, t_egg);
      eq_str("the row", label, f[1]);
      eq_int("lit", c->lit ? 2 : 56, atoi(f[2]));
      rows++;
    } else if (!strcmp(f[0], "FROM")) {
      eq_int("the starter it spends from", pdp_candy_starter(&page), atoi(f[1]));
    } else if (!strcmp(f[0], "PICK")) {
      const int i = atoi(f[1]), taken = atoi(f[2]);
      if (i < 0 || i >= list_n) {
        eq_int("a choice the port has", i, list_n);
        continue;
      }
      const uint16_t st = (uint16_t)pdp_candy_starter(&page);
      const pdp_candy* c = &list[i];
      bool mine = true;
      const char* why = NULL;
      if (c->kind == PDP_CANDY_PASSIVE) mine = gc_system_buy_starter_unlock(&sys, st, false);
      else if (c->kind == PDP_CANDY_REDUCTION) mine = gc_system_buy_starter_reduction(&sys, st);
      else if (c->kind == PDP_CANDY_EGG) {
        const uint32_t before = sys.starters[st].candy_count;
        const int eggs = sys.n_eggs;
        gc_gacha_ctx ctx = {0};
        pr_seedstr seed;
        pr_seed_from_ascii(&seed, "candy");
        pr_rng_sow(&ctx.entropy, &seed);
        mine = gc_system_buy_species_egg(&sys, st, &ctx, &why);
        if (mine) eq_int("the egg's price taken", before - sys.starters[st].candy_count, c->cost), eq_int("an egg more", sys.n_eggs, eggs + 1);
        if (why && !strcmp(why, "egg:tooManyEggs") && !strcmp(f[7], t_full)) full++;
      }
      eq_int("taken", mine, taken);
      eq_int("candies left", sys.starters[st].candy_count, atoi(f[3]));
      eq_int("passive", sys.starters[st].passive_attr, atoi(f[4]));
      eq_int("cost reductions", sys.starters[st].value_reduction, atoi(f[5]));
      eq_int("eggs", sys.n_eggs, atoi(f[6]));
      if (mine) bought[c->kind]++;
      else denied++;
    }
  }
  pclose(in);
  printf("pokedexpage_candy_test: %d cases, %d menus, %d refused, %d rows, bought %d passives %d reductions %d eggs, %d denied, %d egg list full; %d checks, %d failed\n", cases,
         menus, refused, rows, bought[0], bought[1], bought[2], denied, full, checks, failed);
  if (!menus || !refused || !bought[0] || !bought[1] || !bought[2] || !denied || !full) {
    printf("FAIL: the fixture doesn't reach every case\n");
    return 1;
  }
  return failed ? 1 : 0;
}

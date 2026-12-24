/* pokedexpage_ribbons_test: the species page's ribbon tray (source/pokedexpage_model.c), its icons and descriptions (source/pokedexpage_text.c) and its
 * cursor, against upstream's real handler. The fixture is made by pokedex-ribbons.producer.test.ts (see it for the format): the locale's strings first.
 *
 * One rule of the port's own, checked here: upstream's tray says the bare key ("classic") because it asks the locale for "ribbons:<key>" and the pin's
 * locale keeps the descriptions under "ribbons:achieved.<key>". The port shows that string. Upstream's line is checked to be the port's key.
 *
 *   make pokedexpage_ribbons_test && build/pokedexpage_ribbons_test [fixture]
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

/* the locale's keys the fixture carries */
static char keys[256][64];
static int nkeys;
static bool has_key(const char* key) {
  for (int i = 0; i < nkeys; i++)
    if (!strcmp(keys[i], key)) return true;
  return false;
}

static gc_system sys;
static pdp_state page;
static int case_species;
static bool opened;
static uint8_t tray[PDP_RIBBONS];
static int tray_n;

static void open_page(void) {
  if (opened) return;
  pdp_open(&page, &sys, (uint16_t)case_species, NULL);
  tray_n = pdp_ribbons(&page, tray);
  opened = true;
}

int main(int argc, char** argv) {
  const char* path = argc > 1 ? argv[1] : "fixtures/pokedex-ribbons.native.txt.gz";
  char cmd[1024];
  snprintf(cmd, sizeof cmd, "gzip -dcf '%s'", path);
  FILE* in = popen(cmd, "r");
  if (!in) return 2;
  static char line[16384];
  int cases = 0, trays = 0, icons = 0, presses = 0, refused = 0, none = 0, empty = 0, dimmed = 0;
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
    if (!strcmp(f[0], "T")) {
      if (nkeys < 256) snprintf(keys[nkeys++], sizeof keys[0], "%s", f[1]);
    } else if (!strcmp(f[0], "CASE")) {
      case_no = atoi(f[1]), case_species = atoi(f[2]);
      memset(&sys, 0, sizeof sys);
      sys.dex[case_species].ribbon_flags = strtoull(f[3], NULL, 10);
      sys.starters[case_species].classic_win_count = (uint16_t)atoi(f[4]);
      opened = false;
      cases++;
    } else if (!strcmp(f[0], "DEX")) {
      const int s = atoi(f[1]);
      sys.dex[s].seen_attr = strtoull(f[2], NULL, 10);
      sys.dex[s].caught_attr = strtoull(f[3], NULL, 10);
    } else if (!strcmp(f[0], "CRASH")) {
      eq_str("upstream", "a page the port opens", "upstream crashed on it");
    } else if (!strcmp(f[0], "DIM")) {
      open_page();
      eq_int("the menu's Ribbons entry is dimmed", page.dark[7], atoi(f[1]));
      dimmed += page.dark[7];
    } else if (!strcmp(f[0], "OPEN")) {
      open_page();
      const int n = atoi(f[1]);
      if (n < 0) {
        if (!strcmp(f[2], "-")) {
          eq_int("refused", tray_n, -1);
          refused++;
        } else {
          eq_int("no ribbons", tray_n, PDP_NO_RIBBONS);
          none++;
        }
        eq_str("the error sound", "E", f[3]);
      } else {
        eq_int("ribbons in the tray", tray_n, n);
        eq_str("the select sound", "S", f[3]);
        trays++;
        empty += n == 0;
      }
    } else if (!strcmp(f[0], "R")) {
      eq_int("ribbons shown", tray_n, nf - 1);
      for (int i = 1; i < nf && i - 1 < tray_n; i++) {
        char mine[64];
        snprintf(mine, sizeof mine, "%d:%s", tray[i - 1], pdt_ribbon_icon(tray[i - 1]));
        eq_str("ribbon and icon", mine, f[i]);
        icons++;
      }
    } else if (!strcmp(f[0], "P")) {
      int cursor = 0;
      for (int i = 1; i < nf; i++) {
        char dir[8], said[64], sound[8];
        int at = -1;
        if (sscanf(f[i], "%7[^:]:%d:%63[^:]:%7s", dir, &at, said, sound) != 4) {
          eq_str("a press", "readable", f[i]);
          break;
        }
        const pdp_tray_dir d = !strcmp(dir, "UP") ? PDP_TRAY_UP : !strcmp(dir, "DOWN") ? PDP_TRAY_DOWN : !strcmp(dir, "LEFT") ? PDP_TRAY_LEFT : PDP_TRAY_RIGHT;
        cursor = pdp_ribbon_move(cursor, tray_n, d);
        eq_int("the tray's cursor", cursor, at);
        eq_str("no sound", "-", sound);
        if (cursor >= 0 && cursor < tray_n) {
          const char* key = pdt_ribbon_key(tray[cursor]);
          eq_str("the key upstream says", key, said);
          char full[96];
          snprintf(full, sizeof full, "ribbons:achieved.%s", key);
          eq_int("the locale has the description", has_key(full), 1);
        }
        presses++;
      }
    } else if (!strcmp(f[0], "CLOSE")) {
      eq_int("B closes the tray", atoi(f[1]), 0);
      eq_int("the menu stays on Ribbons", atoi(f[2]), 7);
      eq_str("the select sound", "S", f[3]);
    }
  }
  pclose(in);
  printf("pokedexpage_ribbons_test: %d cases, %d trays (%d empty), %d icons, %d presses, %d refused, %d with no ribbons, %d dimmed; %d checks, %d failed\n", cases, trays, empty, icons,
         presses, refused, none, dimmed, checks, failed);
  if (!cases || !trays || !presses || !refused || !none) {
    printf("FAIL: the fixture doesn't reach every case\n");
    return 1;
  }
  return failed ? 1 : 0;
}

/* A fused Pokemon whose second half is Wishiwashi changes its stats with Schooling: the picture follows (source/fusion_design.c). The player's design
 * named "...s" shows in School form, the others in Solo form. Over the real pack reader and fixtures/ifpak_school.txt, a fake card.
 * make fusion_school_test && build/fusion_school_test fixtures/ifpak_school.txt */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fusion_design.h"
#include "game_settings.h"
#include "ifpak.h"
#include "pr_enums.h"
#include "save.h"

static int checks, failed;
#define CHECK(x) do { checks++; if (!(x)) { failed++; fprintf(stderr, "fusion_school FAIL line %d: %s\n", __LINE__, #x); } } while (0)

int LZ4_decompress_safe(const char* s, char* d, int n, int cap) { (void)s, (void)d, (void)n; return cap; } /* the pictures are never read here */

static bool g_setting = true;
save_result save_read(const char* name, char** out, size_t* len, bool* b) {
  (void)name, (void)out, (void)len, (void)b;
  return SAVE_NOT_FOUND;
}
save_result save_write(const char* name, const void* d, size_t len) {
  (void)name, (void)d, (void)len;
  return SAVE_OK;
}
const char* menu_form_key(uint16_t species, int form) { return species == SPECIES_ID_WISHIWASHI && form ? "school" : form ? "alola" : ""; }
bool gset_fusion_sprites(void) { return g_setting; }

static int unhex(int c) { return c >= 'a' ? c - 'a' + 10 : c - '0'; }

int main(int argc, char** argv) {
  static char line[400000];
  FILE* f = argc > 1 ? fopen(argv[1], "r") : NULL;
  if (!f) { fputs("usage: fusion_school_test <fixture>\n", stderr); return 2; }
  const char* path = "fusion_school_test.tmp.pak";
  while (fgets(line, sizeof line, f))
    if (line[0] == 'P') {
      FILE* o = fopen(path, "wb");
      for (const char* h = line + 2; h[0] >= '0' && h[1] >= '0'; h += 2) fputc(unhex(h[0]) * 16 + unhex(h[1]), o);
      fclose(o);
    }
  fclose(f);
  const int W = SPECIES_ID_WISHIWASHI;
  CHECK(ifpak_open(path) && ifpak_designs(1, (uint16_t)W) == 2 && ifpak_designs(122, (uint16_t)W) == 1);

  menu_mon solo = {.species = 1, .fusion = true, .fusion_species = (uint16_t)W};
  menu_mon school = solo;
  school.fusion_form = 1;
  CHECK(fdes_shown(&solo) == 0);
  CHECK(fdes_shown(&school) == 1);
  CHECK(!fdes_applies(&school) && !fdes_has_choice(&school)); /* nothing to choose while it schools */

  g_setting = false;
  CHECK(fdes_shown(&school) == FDES_OWN);
  g_setting = true;

  /* the first half in an ordinary other form keeps PokeRogue's sprite */
  menu_mon other = school;
  other.form = 1;
  CHECK(fdes_shown(&other) == FDES_OWN);

  /* Wishiwashi has no shiny colours of Infinite Fusion's */
  menu_mon shiny = school;
  shiny.fusion_shiny = true;
  CHECK(fdes_shown(&shiny) == FDES_OWN);

  /* only a School picture: PokeRogue's sprite while Solo, the picture while it schools */
  menu_mon only = {.species = 122, .fusion = true, .fusion_species = (uint16_t)W};
  CHECK(fdes_shown(&only) == FDES_OWN);
  only.fusion_form = 1;
  CHECK(fdes_shown(&only) == 0);

  /* a past team keeps the picture it had */
  menu_mon past = school;
  past.design_tag = fdes_snapshot(&school);
  past.design_fixed = true;
  CHECK(past.design_tag == 's' && fdes_shown(&past) == 1);
  past = solo;
  past.design_tag = fdes_snapshot(&solo);
  past.design_fixed = true;
  CHECK(fdes_shown(&past) == 0);

  /* Wishiwashi first: it has its partner's ability, and there is no picture of the pair the other way round */
  menu_mon first = {.species = (uint16_t)W, .form = 1, .fusion = true, .fusion_species = 1};
  CHECK(fdes_shown(&first) == FDES_OWN);

  ifpak_close();
  remove(path);
  printf("fusion_school_test: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}

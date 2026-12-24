/* The species page's door to the menus layer's sprites (see pokedexpage_assets.h). */
#include "pokedexpage_assets.h"

#include <string.h>

#include "menus.h"

static menu_sprite g_sprite;
static bool g_loaded;

bool ppa_sprite_load(int species, int form, bool female, bool shiny, int variant, bool back) {
  ppa_sprite_free();
  menu_mon m;
  memset(&m, 0, sizeof m);
  m.species = (uint16_t)species;
  m.form = (uint8_t)form;
  m.gender = female ? MG_FEMALE : MG_MALE;
  m.shiny = shiny;
  m.variant = (uint8_t)variant;
  g_loaded = menu_sprite_load(&g_sprite, &m, back);
  return g_loaded;
}

void ppa_sprite_free(void) {
  if (g_loaded) menu_sprite_free(&g_sprite);
  g_loaded = false;
}

bool ppa_sprite_draw(float x, float feet, uint32_t ms, float max_h, rr_color tint) {
  return g_loaded && menu_sprite_stand(&g_sprite, ms, x, feet, max_h, tint);
}

void ppa_cry_key(int species, int form, char* out, size_t n) {
  menu_mon m;
  memset(&m, 0, sizeof m);
  m.species = (uint16_t)species;
  m.form = (uint8_t)(form > 0 ? form : 0);
  menu_cry_key(&m, out, n);
}

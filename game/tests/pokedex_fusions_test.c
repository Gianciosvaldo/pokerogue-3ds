/* pokedex_fusions_test: the Pokedex page's Fusions screen (source/pokedex_fusions.c) over the real species list (source/pokedex_model.c), the real pack
 * reader (menus/ifpak.c) with the pack of made-up pictures in fixtures/ifpak.txt (pairs 1/1, 1/122 and 122/1; 1 is Bulbasaur, 122 Mr. Mime) and a fake
 * drawing layer.
 *
 *   make pokedex_fusions_test && build/pokedex_fusions_test fixtures/ifpak.txt
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "i18n.h"
#include "ifpak.h"
#include "menus.h"
#include "pokedex_assets.h"
#include "pokedex_fusions.h"
#include "pokedex_model.h"
#include "scroll_bar.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

static int checks, failed;
#define CHECK(cond) do { checks++; if (!(cond)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

int LZ4_decompress_safe(const char* s, char* d, int n, int cap) { (void)s, (void)d, (void)n; return cap; }

static ui_screen* g_top;
static int n_live, n_loads, n_drawn_sprite;
static menu_mon g_mon;
void ui_push(ui_screen* s) { g_top = s; }
void ui_pop(void) { if (g_top->leave) g_top->leave(g_top); g_top = NULL; }
void ui_play_select(void) {}
void ui_play_error(void) {}
bool ui_space(ui_space_id sp) { (void)sp; return true; }
float ui_now(void) { return 0; }
static float g_real;
float ui_real_now(void) { return g_real; } /* the picture plays 10 fps of real time, whatever the game speed (the game clock above never moves here) */
void rr_rect(float x, float y, float w, float h, rr_color c) { (void)x, (void)y, (void)w, (void)h, (void)c; }
void ui_window(float x, float y, float w, float h, win_variant v) { (void)x, (void)y, (void)w, (void)h, (void)v; }
void ui_platform(const char* biome, float x, float y) { (void)biome, (void)x, (void)y; }
void scroll_bar_draw(float x, float y, float h, float first, int visible, int total) { (void)x, (void)y, (void)h, (void)first, (void)visible, (void)total; }
text_opts text_defaults(void) { text_opts o; memset(&o, 0, sizeof o); return o; }
static char g_text[2048];
float text_draw(text_style st, float x, float y, const char* s, const text_opts* o) {
  (void)st, (void)x, (void)y, (void)o;
  snprintf(g_text + strlen(g_text), sizeof g_text - strlen(g_text), "%s|", s);
  return 0;
}
float hint_x(text_style st, float x0, const char* const* t, int i) { (void)st, (void)t; return x0 + 90.0f * (float)i; }
int hint_at(text_style st, float x0, const char* const* t, int n, float x) { (void)st, (void)t; const int i = (int)((x - x0) / 90.0f); return i >= 0 && i < n ? i : -1; }
const char* i18n_species_name(int id) { static char b[4][16]; static int k; k = (k + 1) % 4; snprintf(b[k], 16, "S%d", id); return b[k]; }
/* the icons of the cells drawn, and each one's tint */
static int n_icons, icon_sp[64];
static rr_color icon_tint[64];
void pxa_icon(int species, float x, float y, float scale, rr_color tint) { (void)x, (void)y, (void)scale; if (n_icons < 64) icon_sp[n_icons] = species, icon_tint[n_icons] = tint, n_icons++; }
void pxa_tick(float dt_ms) { (void)dt_ms; }
bool menu_sprite_load(menu_sprite* s, const menu_mon* m, bool back) {
  CHECK(!back && m->fusion && !s->atlas && !n_live);
  g_mon = *m;
  s->atlas = (rr_atlas*)&g_mon;
  n_live++, n_loads++;
  return true;
}
void menu_sprite_free(menu_sprite* s) { if (s->atlas) n_live--; memset(s, 0, sizeof *s); }
static uint32_t g_stand_ms;
bool menu_sprite_stand(const menu_sprite* s, uint32_t ms, float x, float feet, float max_h, rr_color tint) { g_stand_ms = ms; (void)x, (void)feet, (void)max_h, (void)tint; n_drawn_sprite += s->atlas != NULL; return true; }

static void draw(rr_screen which) { g_text[0] = 0; n_icons = 0; g_top->draw(g_top, which); }
static bool shows(rr_screen which, const char* part) { draw(which); return strstr(g_text, part) != NULL; }
static bool press(ui_button b) { return g_top->input(g_top, b); }
static void rest(void) { for (int i = 0; i < 4; i++) g_top->update(g_top, 100); }
static int unhex(int c) { return c >= 'a' ? c - 'a' + 10 : c - '0'; }
#define BRIGHT RR_RGBA(255, 255, 255, 255)

int main(int argc, char** argv) {
  static char line[400000];
  static gc_system sys;
  static pdx_state list;
  FILE* f = argc > 1 ? fopen(argv[1], "r") : NULL;
  if (!f) { fputs("usage: pokedex_fusions_test <fixture>\n", stderr); return 2; }
  const char* path = "pokedex_fusions_test.tmp.pak";
  while (fgets(line, sizeof line, f))
    if (line[0] == 'P') {
      FILE* o = fopen(path, "wb");
      for (const char* h = line + 2; h[0] >= '0' && h[1] >= '0'; h += 2) fputc(unhex(h[0]) * 16 + unhex(h[1]), o);
      fclose(o);
    }
  fclose(f);
  CHECK(ifpak_open(path));
  pdx_open(&list, &sys);
  const int n = list.n;
  CHECK(n > 1000);
  char t[64];

  /* Bulbasaur as head: every species a cell, by number; only 1 and 122 in full colour */
  pokedex_fusions_open(&sys, 1);
  CHECK(g_top != NULL);
  snprintf(t, sizeof t, "2 / %d with sprite", n);
  CHECK(shows(RR_BOTTOM, t) && shows(RR_BOTTOM, "As head") && shows(RR_BOTTOM, "As body"));
  draw(RR_BOTTOM);
  CHECK(n_icons == 45 && icon_sp[0] == list.ids[0] && icon_sp[44] == list.ids[44] && icon_tint[0] == BRIGHT && icon_tint[1] != BRIGHT);
  /* the sprite waits for the cursor to rest, one at a time */
  g_top->update(g_top, 100);
  CHECK(n_loads == 0);
  g_real = 5000; /* the real clock when the picture loads */
  rest();
  CHECK(n_loads == 1 && g_mon.species == 1 && g_mon.fusion_species == 1);
  rest();
  CHECK(n_loads == 1);
  CHECK(shows(RR_TOP, "|S1 + S1|Custom sprite|") && n_drawn_sprite == 1);
  g_real = 5120;
  draw(RR_TOP);
  CHECK(g_stand_ms == 120); /* the real time since the load, not the game clock (stuck at 0 here) */
  press(BTN_RIGHT);
  CHECK(shows(RR_TOP, "S1 + S2|No custom sprite|"));
  g_top->update(g_top, 100);
  CHECK(n_live == 0 && n_loads == 1); /* the last cell's picture went at once */
  press(BTN_RIGHT);
  rest();
  CHECK(n_loads == 2 && g_mon.fusion_species == 3 && n_live == 1);
  press(BTN_LEFT);
  press(BTN_LEFT);
  press(BTN_LEFT); /* stops at the first */
  CHECK(shows(RR_TOP, "S1 + S1|"));
  press(BTN_DOWN);
  snprintf(t, sizeof t, "S1 + S%d|", list.ids[9]);
  CHECK(shows(RR_TOP, t));
  press(BTN_UP);
  press(BTN_UP); /* round to the last row, same column */
  snprintf(t, sizeof t, "S1 + S%d|", list.ids[(n - 1) / 9 * 9]);
  CHECK(shows(RR_TOP, t));
  press(BTN_DOWN); /* and round again */
  CHECK(shows(RR_TOP, "S1 + S1|"));
  /* X: only the ones with a picture */
  press(BTN_CYCLE_TERA);
  draw(RR_BOTTOM);
  CHECK(n_icons == 2 && icon_sp[0] == 1 && icon_sp[1] == 122 && icon_tint[1] == BRIGHT && strstr(g_text, "X: show all"));
  press(BTN_RIGHT);
  press(BTN_RIGHT);
  rest();
  CHECK(g_mon.species == 1 && g_mon.fusion_species == 122);
  /* R: as body, the partner under the cursor kept */
  press(BTN_CYCLE_SHINY);
  rest();
  CHECK(g_mon.species == 122 && g_mon.fusion_species == 1 && shows(RR_TOP, "S122 + S1|Custom sprite|") && n_live == 1);
  press(BTN_CYCLE_TERA); /* all of them again, still on 122 */
  CHECK(shows(RR_TOP, "S122 + S1|"));
  press(BTN_CYCLE_FORM); /* L: head again */
  CHECK(shows(RR_TOP, "S1 + S122|"));
  /* taps: a cell, a tab, the hints (on the screen opened afresh, so the first row is shown) */
  press(BTN_CANCEL);
  CHECK(g_top == NULL && n_live == 0);
  pokedex_fusions_open(&sys, 1);
  CHECK(g_top->touch(g_top, 5 + 34 + 3, 32 + 3) && shows(RR_TOP, "S1 + S2|"));
  CHECK(g_top->touch(g_top, 90, 10) && shows(RR_TOP, "S2 + S1|"));
  CHECK(g_top->touch(g_top, 10, 10) && shows(RR_TOP, "S1 + S2|"));
  CHECK(g_top->touch(g_top, 10 + 90 * 2 + 5, 228) && shows(RR_BOTTOM, "X: show all"));
  CHECK(!g_top->touch(g_top, 300, 205));
  CHECK(g_top->touch(g_top, 12, 228) && g_top == NULL && n_live == 0); /* B */

  /* a species with no picture either way: the filter leaves nothing, and says so */
  pokedex_fusions_open(&sys, 4);
  press(BTN_CYCLE_TERA);
  CHECK(shows(RR_TOP, "No fusion here has a sprite.|"));
  rest();
  press(BTN_DOWN), press(BTN_UP), press(BTN_LEFT), press(BTN_RIGHT);
  CHECK(n_live == 0);
  press(BTN_CANCEL);
  CHECK(g_top == NULL);

  /* no pack on the card */
  ifpak_close();
  pokedex_fusions_open(&sys, 1);
  snprintf(t, sizeof t, "0 / %d with sprite", n);
  CHECK(shows(RR_BOTTOM, t));
  rest();
  CHECK(shows(RR_TOP, "S1 + S1|No custom sprite|"));
  press(BTN_CYCLE_TERA);
  CHECK(shows(RR_TOP, "No Infinite Fusion pack on the card.|"));
  press(BTN_CANCEL);
  CHECK(n_live == 0);

  remove(path);
  printf("pokedex_fusions_test: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}

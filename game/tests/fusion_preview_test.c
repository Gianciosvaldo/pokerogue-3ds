/* fusion_preview_test: the message before a fusion (source/fusion_preview.c) with a fake game-core answer and a fake drawing layer.
 * That game-core's answer is what the fusion then is has its own test (game-core/tests/fusion_host_test.c preview); the driver's use of it is in runtest.
 *
 *   make fusion_preview_test && build/fusion_preview_test
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "fusion_preview.h"
#include "i18n.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

static int checks, failed;
#define CHECK(cond) do { checks++; if (!(cond)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

static bool g_ok = true;
static gc_fusion_preview_t g_pv;
static int g_keep = -1, g_donor = -1;
bool gc_fusion_preview(gc_run* run, int primary, int donor, gc_fusion_preview_t* out) {
  (void)run;
  g_keep = primary, g_donor = donor;
  if (g_ok) *out = g_pv;
  return g_ok;
}

/* the reversed Pokemon as game-core works it out: the halves the other way round */
static int g_reversed = -1;
bool gc_fusion_reverse_preview(gc_run* run, int member, gc_mon* out) {
  g_reversed = member;
  if (!g_ok) return false;
  memset(out, 0, sizeof *out);
  out->b.species = run->party[member].b.fusion_species, out->b.fusion_species = run->party[member].b.species;
  out->b.base_ability = 77, out->b.passive = 88;
  return true;
}
int pr_get_types(const pr_pokemon* p, int8_t* out, uint32_t flags) { (void)flags; out[0] = (int8_t)(p->species == 94 ? 7 : 9); out[1] = 3; return 2; }

/* one buffer for every name: a caller that keeps two pointers at once shows the wrong text */
static char g_buf[64];
const char* i18n_species_name(int id) { snprintf(g_buf, sizeof g_buf, "S%d", id); return g_buf; }
const char* i18n_type_name(int id) { snprintf(g_buf, sizeof g_buf, "T%d", id); return g_buf; }
const char* i18n_ability_name(int id) { snprintf(g_buf, sizeof g_buf, "A%d", id); return g_buf; }
size_t pr_fused_species_name(const char* a, const char* b, char* out, size_t cap) { return (size_t)snprintf(out, cap, "%s~%s", a, b); }

static ui_screen* g_top;
static int n_pop, n_select, g_which, n_drawn;
static struct { float x, y; char text[128]; } D[32];
static float g_win_bottom, g_win_top;
void ui_push(ui_screen* s) { g_top = s; }
void ui_pop(void) { g_top = NULL; n_pop++; }
void ui_play_select(void) { n_select++; }
bool ui_space(ui_space_id sp) { return (sp == UI_PHYS_BOTTOM || sp == UI_BOTTOM_UI) == (g_which == 1); }
void rr_rect(float x, float y, float w, float h, rr_color c) { (void)x, (void)y, (void)w, (void)h, (void)c; }
void ui_window(float x, float y, float w, float h, win_variant v) {
  (void)v;
  CHECK(x >= 0 && x + w <= 320 && y >= -240 && y + h <= 0);
  if (y < g_win_top) g_win_top = y, g_win_bottom = y + h;
}
text_opts text_defaults(void) { text_opts o; memset(&o, 0, sizeof o); return o; }
float text_draw(text_style st, float x, float y, const char* s, const text_opts* o) {
  (void)st, (void)o;
  if (n_drawn < 32) { D[n_drawn].x = x, D[n_drawn].y = y; snprintf(D[n_drawn++].text, sizeof D[0].text, "%s", s); }
  return 0;
}
float hint_x(text_style st, float x0, const char* const* t, int i) { (void)st, (void)t; return x0 + 60.0f * i; }
int hint_at(text_style st, float x0, const char* const* t, int n, float x) { (void)st, (void)t; return x < x0 + 60.0f * n ? (x < x0 + 60 ? 0 : 1) : -1; }

static void draw(int which) {
  n_drawn = 0, g_win_top = 0, g_which = which;
  g_top->draw(g_top, which ? RR_BOTTOM : RR_TOP);
}
/* the value on the line of `label` */
static const char* value(const char* label) {
  for (int i = 0; i < n_drawn; i++)
    if (!strcmp(D[i].text, label))
      for (int k = 0; k < n_drawn; k++)
        if (k != i && D[k].y == D[i].y && D[k].x > D[i].x) return D[k].text;
  return "";
}

static int n_done, g_go;
static bool popped_first;
static void done(bool go, void* arg) { n_done++, g_go = go, popped_first = g_top == NULL && arg == &n_done; }

static gc_run run;

int main(void) {
  run.n_party = 3;
  run.party[1].b.species = 6;
  run.party[2].b.species = 94;
  g_pv = (gc_fusion_preview_t){.fusion_species = 94, .types = {9, 7}, .ability = 26, .passive = 34, .has_passive = true};

  CHECK(fusion_preview_open(&run, 1, 2, done, &n_done));
  CHECK(g_top && (g_top->flags & UI_OVERLAY) && g_keep == 1 && g_donor == 2 && !n_done);
  draw(1);
  CHECK(!strcmp(value("Fusing"), "S6 + S94"));
  CHECK(!strcmp(value("Result"), "S6~S94"));
  CHECK(!strcmp(value("Type"), "T9 / T7"));
  CHECK(!strcmp(value("Ability"), "A26"));
  CHECK(!strcmp(value("Passive"), "A34"));
  CHECK(g_win_bottom <= -48); /* clear of the message strip */
  draw(0);
  CHECK(n_drawn == 0); /* the top screen is left alone */

  /* nothing but A and B answers */
  CHECK(!g_top->input(g_top, BTN_UP) && !g_top->input(g_top, BTN_MENU) && g_top && !n_done);
  CHECK(!g_top->touch(g_top, 100, 60) && !g_top->touch(g_top, 300, 225) && !n_done);
  CHECK(g_top->input(g_top, BTN_ACTION) && n_done == 1 && g_go == 1 && popped_first && n_pop == 1);

  CHECK(fusion_preview_open(&run, 1, 2, done, &n_done));
  CHECK(g_top->input(g_top, BTN_CANCEL) && n_done == 2 && g_go == 0 && popped_first);
  CHECK(fusion_preview_open(&run, 1, 2, done, &n_done) && g_top->touch(g_top, 20, 225) && n_done == 3 && g_go == 1);
  CHECK(fusion_preview_open(&run, 1, 2, done, &n_done) && g_top->touch(g_top, 80, 225) && n_done == 4 && g_go == 0);

  /* one type, no passive, nicknames */
  g_pv.types[1] = -1, g_pv.has_passive = false;
  strcpy(run.party[1].b.nickname, "Rex");
  CHECK(fusion_preview_open(&run, 1, 2, done, &n_done));
  draw(1);
  CHECK(!strcmp(value("Fusing"), "Rex + S94") && !strcmp(value("Result"), "Rex"));
  CHECK(!strcmp(value("Type"), "T9") && !strcmp(value("Passive"), "Not unlocked"));
  g_top->input(g_top, BTN_CANCEL);

  /* Classic (Fusion)'s Reverse: what the fused member is the other way round, worked out by game-core, and its own word for A */
  run.party[1].b.nickname[0] = 0;
  run.party[1].b.fusion_species = 94;
  n_done = 0;
  CHECK(fusion_preview_reverse(&run, 1, done, &n_done) && g_reversed == 1);
  draw(1);
  CHECK(!strcmp(value("Reversed"), "S94~S6") && !strcmp(value("Type"), "T7 / T3") && !strcmp(value("Ability"), "A77"));
  bool said = false;
  for (int i = 0; i < n_drawn; i++) said |= strstr(D[i].text, "Reverse") != NULL;
  CHECK(said && run.party[1].b.species == 6);
  CHECK(g_top->input(g_top, BTN_CANCEL) && n_done == 1 && g_go == 0);
  CHECK(fusion_preview_reverse(&run, 1, done, &n_done) && g_top->input(g_top, BTN_ACTION) && n_done == 2 && g_go == 1);

  /* a refused pair opens nothing */
  g_ok = false;
  n_done = 0;
  CHECK(!fusion_preview_open(&run, 1, 2, done, &n_done) && !fusion_preview_reverse(&run, 1, done, &n_done) && !g_top && !n_done);

  printf("fusion_preview_test: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}

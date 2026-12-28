/* The title's fusion animation (source/title_fusion.c) over fake packs and a fake drawing layer: which pictures are read and when they are freed, where the
 * two and the fused one are drawn, the whitening, the timing, and that nothing is shown without the art. make title_fusion_test && build/title_fusion_test */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fusion_design.h"
#include "ifpak.h"
#include "menus.h"
#include "rr.h"
#include "title_fusion.h"

const rr_draw_opts RR_DEFAULT_OPTS = {.scale_x = 1, .scale_y = 1};
static int checks;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "title_fusion FAIL line %d: %s\n", __LINE__, #x); exit(1); } checks++; } while (0)

static bool g_pack = true, g_applies = true, g_has_base = true, g_design = true;
static int n_opens, n_atlas, n_sprites, n_loads, n_draws, g_tone;
static struct { float x, y, sx; int white; const rr_frame* f; } D[4];
/* 96x96 frames trimmed to different feet: the lowest drawn row is 96 - off_y - h above the cell's foot */
static const rr_frame F_BASE = {.w = 50, .h = 60, .off_x = 20, .off_y = 26, .src_w = 96, .src_h = 96};
static const rr_frame F_FUSED = {.w = 60, .h = 70, .off_x = 10, .off_y = 20, .src_w = 96, .src_h = 96};

bool ifpak_open_default(void) { n_opens++; return g_pack; }
bool ifpak_has(uint16_t h, uint16_t b) { return h && b && h <= 1025 && b <= 1025; }
bool fdes_applies(const menu_mon* m) { CHECK(m->fusion && m->species != m->fusion_species); return g_applies; }
rr_atlas* rr_atlas_load_key(const char* key) {
  CHECK(!strncmp(key, "images/ifui/title/", 18));
  if (!g_has_base) return NULL;
  n_atlas++;
  return (rr_atlas*)malloc(1);
}
void rr_atlas_free(rr_atlas* a) { if (a) n_atlas--; free(a); }
const rr_frame* rr_atlas_frame(const rr_atlas* a, int i) { (void)i; CHECK(a != NULL); return &F_BASE; }
bool menu_sprite_load(menu_sprite* s, const menu_mon* m, bool back) {
  CHECK(!back && m->fusion);
  memset(s, 0, sizeof *s);
  s->design = g_design;
  n_sprites++;
  n_loads++;
  return true;
}
void menu_sprite_free(menu_sprite* s) { n_sprites--; memset(s, 0, sizeof *s); }
const rr_frame* menu_sprite_frame(const menu_sprite* s, uint32_t ms) { (void)s, (void)ms; return &F_FUSED; }
void rr_set_tone(int r, int g, int b) { CHECK(r == g && g == b); g_tone = r; }
void rr_draw(const rr_frame* f, float x, float y, const rr_draw_opts* o) {
  CHECK(n_draws < 4 && o->origin_x == 0.5f && o->origin_y == 1.0f && o->scale_x == 2.0f && o->scale_y == 2.0f);
  D[n_draws].f = f, D[n_draws].x = x, D[n_draws].y = y, D[n_draws].white = g_tone;
  n_draws++;
}

static bool draw(float ms) {
  n_draws = 0;
  return title_fusion_draw(ms);
}
/* the screen row under the lowest drawn one */
static float foot(int i) { return D[i].y - 2.0f * (float)(D[i].f->src_h - D[i].f->off_y - D[i].f->h); }
static float at(int frame) { return 1000.0f + (float)frame * 25.0f + 1.0f; }

int main(void) {
  CHECK(!draw(0) && n_draws == 0); /* nothing before the first update */
  title_fusion_update(1000.0f);
  CHECK(n_atlas == 2 && n_sprites == 1);

  /* the start: 215 px each side of the middle, not white, both on the bottom edge */
  CHECK(draw(1000.0f) && n_draws == 2);
  CHECK(fabsf(D[0].x - (200 - 214.84f)) < 0.1f && fabsf(D[1].x - (200 + 214.84f)) < 0.1f);
  CHECK(foot(0) == 238 && foot(1) == 238 && D[0].white == 0 && D[1].white == 0 && D[0].f == &F_BASE);
  CHECK(g_tone == 0); /* put back */
  /* they close 2 px of Infinite Fusion's screen a frame each */
  CHECK(draw(at(40)) && fabsf(D[1].x - (200 + 195.0f * 400 / 512)) < 0.1f);
  /* white over the last part, 15 a frame, full well before they meet */
  CHECK(draw(at(112)) && D[0].white == 0);
  CHECK(draw(at(113)) && D[0].white == 15 && D[1].white == 15);
  CHECK(draw(at(137)) && D[0].white == 255 && fabsf(D[1].x - (200 + 1.0f * 400 / 512)) < 0.1f);
  title_fusion_update(at(137));
  CHECK(n_loads == 1); /* the next pair waits for the hold */
  /* met: the fused one alone, in the middle, not white */
  CHECK(draw(at(138)) && n_draws == 1 && D[0].f == &F_FUSED && D[0].x == 200 && D[0].white == 0 && foot(0) == 238);
  /* the next pair is read during the hold, once */
  title_fusion_update(at(138));
  CHECK(n_loads == 2 && n_atlas == 4 && n_sprites == 2);
  title_fusion_update(at(200));
  CHECK(n_loads == 2);
  title_fusion_update(at(287));
  CHECK(n_atlas == 4 && draw(at(287)) && n_draws == 1);
  /* after 150 frames of holding the next two come in, and the old pictures are gone */
  title_fusion_update(at(288));
  CHECK(n_atlas == 2 && n_sprites == 1);
  CHECK(draw(at(288)) && n_draws == 2 && D[0].x < 0 && D[1].x > 400);

  title_fusion_stop();
  CHECK(n_atlas == 0 && n_sprites == 0 && !draw(at(300)));
  title_fusion_stop(); /* twice is harmless */

  /* no art, no animation, and it is not looked for at every frame; a stop lets it try again */
  g_has_base = false;
  n_opens = 0;
  title_fusion_update(1000.0f);
  title_fusion_update(1016.0f);
  CHECK(n_opens == 1 && !draw(1016.0f) && n_atlas == 0 && n_sprites == 0);
  g_has_base = true;
  title_fusion_stop();
  g_pack = false;
  title_fusion_update(1000.0f);
  CHECK(!draw(1000.0f) && n_atlas == 0);
  g_pack = true;
  title_fusion_stop();
  g_applies = false; /* Settings > Fusion Sprites Off */
  title_fusion_update(1000.0f);
  CHECK(!draw(1000.0f) && n_atlas == 0 && n_sprites == 0);
  g_applies = true;
  title_fusion_stop();
  g_design = false; /* PokeRogue's own recolour is not shown here */
  title_fusion_update(1000.0f);
  CHECK(!draw(1000.0f) && n_atlas == 0 && n_sprites == 0);

  printf("title_fusion: %d checks, 0 failures\n", checks);
  return 0;
}

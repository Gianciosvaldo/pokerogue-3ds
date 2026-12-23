/* An Infinite Fusion picture in battle (lorenzo, 2026-12-23, on his 3DS): "whenever a move animation plays out, the sprite flips 180 degrees horizontally"
 * and "the sprite in battle is different than the one in the pc (some pixels seem to be rounded out incorrectly)".
 *
 * The player's side shows such a picture mirrored (it has no back view), which the copies battle_anim.c draws in the Pokemon's place did not know; and the
 * field's zoom of 1.2 doubled every fifth row and column of it. The real battle_view.c (draw_field) and the real battle_anim.c run over a recording drawing
 * layer that works out, as rr.c does, the rectangle of the screen each picture covers and whether it is flipped:
 *   1  a still Infinite Fusion picture covers exactly its own size, on either side, mirrored on the player's only, its lowest row on the platform
 *   2  a move animation whose first frame changes nothing (100%, no turn, on the Pokemon) covers the same rectangle, flipped the same way, for the
 *      user and the target, from both sides; a frame that mirrors turns it round
 *   3  PokeRogue's own sprites keep the field's zoom, not mirrored, in both too; a Gigantamax one (1.5x) keeps its size with Infinite Fusion's picture
 *   4  the second half of a fusion evolves: the picture is loaded again for the new pair, before any recall ("the sprite that came back was still the
 *      one before the evolution")
 * No console: what the GPU makes of it is not checked. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef BV_FILE
#define BV_FILE "../source/battle_view.c"
#endif
#include BV_FILE

const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, 0xffffffff};
const char* i18n_language(void) { return "en"; }
/* the picture: 60 x 56 drawn pixels, off the middle, 20 empty rows under it */
static rr_frame pic = {.w = 60, .h = 56, .off_x = 10, .off_y = 20, .src_w = 96, .src_h = 96}, other = {.w = 4, .h = 4, .src_w = 4, .src_h = 4};
rr_atlas* img_get(const char* k) { (void)k; return NULL; }
int rr_atlas_count(const rr_atlas* a) { return a != NULL; }
const rr_frame* rr_atlas_frame(const rr_atlas* a, int i) { (void)a, (void)i; return &pic; }
const rr_frame* img_frame(const char* key, const char* name) { (void)key, (void)name; return &other; }
const rr_frame* mui_frame(const char* key, const char* frame) { (void)key, (void)frame; return &other; }
const rr_frame* img_anim_frame(const char* key, int frame) { (void)key, (void)frame; return &other; }
const rr_frame* menu_sprite_frame(const menu_sprite* s, uint32_t ms) { (void)ms; return s->n ? &pic : NULL; }
bool img_has(const char* key) { (void)key; return true; }
void img_draw(const char* key, const char* frame, float x, float y, float ox, float oy) { (void)key, (void)frame, (void)x, (void)y, (void)ox, (void)oy; }
void img_draw_opts(const char* key, const char* frame, float x, float y, const rr_draw_opts* o) { (void)key, (void)frame, (void)x, (void)y, (void)o; }
void img_drop(const char* key) { (void)key; }
void img_drop_prefix(const char* prefix) { (void)prefix; }
void rr_rect(float x, float y, float w, float h, rr_color c) { (void)x, (void)y, (void)w, (void)h, (void)c; }
void rr_set_tone(int r, int g, int b) { (void)r, (void)g, (void)b; }
void rr_set_grey(int a) { (void)a; }
void rr_circle(float x, float y, float r, rr_color c) { (void)x, (void)y, (void)r, (void)c; }
void rr_set_blend(rr_blend b) { (void)b; }
rr_stats rr_get_stats(void) { rr_stats s = {0}; s.linear_free = (size_t)1 << 30; return s; }
int rr_frame_alpha(const rr_frame* f, int x, int y) { (void)f, (void)x, (void)y; return 255; }
float ui_now(void) { return 0; }
bool snd_sfx_preload(const char* key) { (void)key; return true; }
bool snd_sfx_play_ex(const char* key, float v, float r) { (void)key, (void)v, (void)r; return true; }
float snd_sfx_seconds(const char* key) { (void)key; return 0; }
float text_draw(text_style st, float x, float y, const char* s, const text_opts* o) { (void)st, (void)x, (void)y, (void)s, (void)o; return 0; }
float text_width(text_style st, const char* s, const text_opts* o) { (void)st, (void)s, (void)o; return 0; }
text_opts text_defaults(void) { text_opts o; memset(&o, 0, sizeof o); return o; }
rr_color text_color(text_style s, bool shadow) { (void)s, (void)shadow; return 0; }
int mui_reclaim_images(void) { return 0; }
void ui_play_sound(const char* key) { (void)key; }
float ui_sound_seconds(const char* key) { (void)key; return 0; }
void chs_show(const char* a, const char* v) { (void)a, (void)v; }
void chs_set_variant(const char* v) { (void)v; }
void chs_hide(void) {}
void chs_reset(void) {}
bool chs_busy(void) { return false; }
const char* i18n_t(char* out, int n, const char* key, ...) { (void)key; if (n > 0) out[0] = 0; return out; }
const char* i18n_ability_name(int id) { (void)id; return ""; }
void msgbox_show(msgbox* m, const char* t, float d, bool p) { (void)m, (void)t, (void)d, (void)p; }
void msgbox_clear(msgbox* m) { (void)m; }
bool msgbox_done(const msgbox* m) { (void)m; return true; }
const char* msgbox_take_variant(msgbox* m) { (void)m; return NULL; }
void menu_sprite_free(menu_sprite* s) { memset(s, 0, sizeof *s); }
static menu_mon loaded; /* the last one asked for */
static int n_loads;
bool menu_sprite_load(menu_sprite* s, const menu_mon* m, bool back) { loaded = *m, n_loads++; s->atlas = (rr_atlas*)&pic, s->n = 1, s->design = true, s->mirror = back; return true; }

/* the animation: both Pokemon as they stand (frame 1), then both mirrored */
static const char ANIM[] =
#define SPRITE(target, focus, x, y, mirror) "{\"x\":" x ",\"y\":" y ",\"zoomX\":100,\"zoomY\":100,\"visible\":true,\"opacity\":255,\"mirror\":" mirror ",\"target\":" target ",\"focus\":" focus "}"
#define FRAME(mirror) "[" SPRITE("0", "2", "0", "0", mirror) "," SPRITE("1", "1", "128", "-64", mirror) "]"
    "{\"graphic\":\"\",\"frames\":[" FRAME("false") "," FRAME("true") "],\"frameTimedEvents\":{}}";
void* pak_read(const char* key, size_t* len) { (void)key; *len = strlen(ANIM); return strdup(ANIM); }

/* ---- what is on the screen, as rr.c puts it there */
typedef struct { float l, t, r, b; bool flipped; } box;
static box drawn[16];
static int n_drawn;
static float zoom = 1, zoom_x, zoom_y;
void rr_set_zoom(float z, float ax, float ay) { zoom = z, zoom_x = ax, zoom_y = ay; }
static void cover(const rr_frame* f, float x, float y, int ch, const rr_draw_opts* o) {
  if (f != &pic || n_drawn == 16) return;
  const float sx = fabsf(o->scale_x) * zoom, sy = o->scale_y * zoom;
  const int h = f->off_y + f->h > ch ? ch - f->off_y : f->h;
  if (h <= 0) return;
  x = zoom_x + (x - zoom_x) * zoom, y = zoom_y + (y - zoom_y) * zoom;
  const float before = o->origin_x * f->src_w - f->off_x; /* drawn columns left of the pivot */
  box* d = &drawn[n_drawn++];
  d->flipped = o->scale_x < 0;
  d->l = x - (d->flipped ? f->w - before : before) * sx;
  d->r = d->l + f->w * sx;
  d->t = y - (o->origin_y * f->src_h - f->off_y) * sy;
  d->b = d->t + h * sy;
}
void rr_draw(const rr_frame* f, float x, float y, const rr_draw_opts* o) { cover(f, x, y, f->src_h, o ? o : &RR_DEFAULT_OPTS); }
void rr_draw_cropped(const rr_frame* f, float x, float y, int w, int h, const rr_draw_opts* o) { (void)w; cover(f, x, y, h, o); }

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d (%s): %s\n", __LINE__, what, #c); } } while (0)
static const char* what = "";
static bool near(float a, float b) { return fabsf(a - b) < 0.01f; }
static bool same(const box* a, const box* b) { return near(a->l, b->l) && near(a->t, b->t) && near(a->r, b->r) && near(a->b, b->b) && a->flipped == b->flipped; }

static void put(int battler, bool design) {
  side* sd = side_of(battler);
  memset(sd, 0, sizeof *sd);
  sd->present = sd->info_on = sd->sprite_on = true;
  sd->mon.species = 6, sd->mon.level = 10, sd->mon.max_hp = sd->mon.hp = 30;
  sd->scale = 1;
  sd->sprite.atlas = (rr_atlas*)&pic;
  sd->sprite.n = 1;
  sd->sprite.design = design;
  sd->sprite.mirror = design && battler < 2;
}
static void scene(bool doubles, bool design) {
  memset(&B, 0, sizeof B);
  B.field_scale = 1;
  B.setup.doubles = doubles;
  snprintf(B.biome, sizeof B.biome, "plains");
  for (int b = 0; b < 4; b += doubles ? 1 : 2) put(b, design);
}
static int draw(void) { n_drawn = 0; draw_field(); return n_drawn; }

/* the user and the target of a move, still and then in its first two frames */
static void move(int user, int target) {
  const int n = draw();
  box still[4];
  memcpy(still, drawn, sizeof still);
  ba_mon field[4];
  anim_field(field);
  CHECK(ba_play(BA_MOVE, MOVE_ID_TACKLE, user, target, field));
  for (int turned = 0; turned < 2; turned++) {
    anim_field(field);
    ba_update(50, field);
    CHECK(ba_active() && ba_hidden(user) && ba_hidden(target) && draw() == n);
    for (int i = 0; i < n; i++) {
      bool found = false;
      for (int k = 0; k < n; k++) {
        box want = still[i];
        /* mirrored by the animation: about the picture's middle, which is 8 px right of the drawn part's (10 + 60 / 2 = 40 of 48) */
        const bool of_move = side_of(user)->present;
        const float s = (want.r - want.l) / 60, mid = want.flipped ? want.l + 22 * s : want.l + 38 * s;
        if (of_move && turned) { const float l = 2 * mid - want.r; want.r = 2 * mid - want.l, want.l = l, want.flipped = !want.flipped; }
        found |= same(&drawn[k], &want) || (n == 4 && same(&drawn[k], &still[i]));
      }
      CHECK(found);
    }
  }
  ba_update(5000, field);
  CHECK(!ba_active() && draw() == n && !memcmp(still, drawn, (size_t)n * sizeof *still));
}

int main(void) {
  what = "a design, still";
  scene(false, true);
  draw_field(); /* the zoom is known from the frame before */
  CHECK(draw() == 2);
  for (int i = 0; i < n_drawn; i++) {
    const bool player = drawn[i].l + drawn[i].r < 320;
    CHECK(near(drawn[i].r - drawn[i].l, 60) && near(drawn[i].b - drawn[i].t, 56) && drawn[i].flipped == player);
    CHECK(near(drawn[i].b, 132 + ((player ? PLAYER_Y : 84) - 132) * FIELD_ZOOM)); /* its feet: where the zoom puts them */
  }
  what = "a design falls";
  side_of(2)->drop = 30;
  draw();
  { int foe = drawn[0].flipped; CHECK(n_drawn == 2 && near(drawn[foe].r - drawn[foe].l, 60) && near(drawn[foe].b, 132 + (84 - 132) * FIELD_ZOOM + 20)); }
  what = "a design, the player's move"; scene(false, true); move(0, 2);
  what = "a design, the foe's move"; scene(false, true); move(2, 0);
  what = "designs in a double battle"; scene(true, true); move(1, 2); scene(true, true); move(3, 0);

  what = "PokeRogue's sprite";
  scene(false, false);
  CHECK(draw() == 2);
  for (int i = 0; i < n_drawn; i++) CHECK(near(drawn[i].r - drawn[i].l, 60 * FIELD_ZOOM) && near(drawn[i].b - drawn[i].t, 56 * FIELD_ZOOM) && !drawn[i].flipped);
  move(0, 2); scene(false, false); move(2, 0);

  what = "a big form with a design"; /* the sprite's loader decides it */
  scene(false, true);
  side_of(2)->mon.sprite_scale = 1.5f;
  load_mon_sprite(side_of(2), false), load_mon_sprite(side_of(0), true);
  CHECK(art_scale(side_of(2)) == 1 && art_scale(side_of(0)) != 1 && side_of(0)->sprite.mirror && !side_of(2)->sprite.mirror);

  what = "a fusion's second half evolves"; /* "the sprite that came back was still the one before the evolution" */
  scene(false, true);
  side* mine = side_of(0);
  mine->mon.species = 150, mine->mon.fusion_species = 4, mine->mon.hp = 21;
  load_mon_sprite(mine, true);
  const int loads = n_loads;
  bv_mon now = mine->mon;
  now.fusion_species = 5, now.hp = 40, now.max_hp = 50, now.n_types = 2, now.types[0] = 13, now.types[1] = 9;
  const bv_event evolved = {.type = BEV_FORM_CHANGE, .battler = 0, .a = 150, .b = 0, .mon = &now};
  bv_play(&evolved, 1, NULL, NULL);
  for (int i = 0; i < 100 && B.cur < B.n_ev; i++) run_event(10);
  CHECK(n_loads == loads + 1 && loaded.species == 150 && loaded.fusion_species == 5);
  CHECK(mine->mon.fusion_species == 5 && mine->mon.n_types == 2 && mine->mon.types[0] == 13 && mine->mon.types[1] == 9);
  CHECK(mine->mon.hp == 21); /* the bar moves in an event of its own */

  ba_drop_moves();
  printf("fusion_look_test: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}

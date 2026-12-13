/* Unit test for animation details (tone gray calculation and Substitute target selection).
 * Expected values derived directly from upstream's source code:
 * 1. tone gray formula: sprite-frag-shader.frag lines 218-222:
 *    luma = dot(color.rgb, vec3(.299, .587, .114))
 *    color.rgb = mix(color.rgb, vec3(luma), tone.w) + tone.rgb * (a / 255.0)
 * 2. Substitute target selection: battle-anims.ts lines 778 & 852:
 *    targetSubstitute = onSubstitute && user !== target ? target.getTag(BattlerTagType.SUBSTITUTE) : null
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#include <string.h>

#include "battle_anim.h"
#include "pr_enums.h"

/* a move's animation with one graphic, one background and one sound, for the preload test */
static const char k_anim[] =
    "{\"graphic\":\"G\",\"frames\":[[]],\"frameTimedEvents\":{\"0\":[{\"eventType\":\"AnimTimedAddBgEvent\",\"resourceName\":\"BG\"},"
    "{\"eventType\":\"AnimTimedSoundEvent\",\"resourceName\":\"S.wav\"}]}}";
/* the same with two backgrounds, the second added a frame later */
static const char k_anim2[] =
    "{\"graphic\":\"G\",\"frames\":[[],[],[]],\"frameTimedEvents\":{\"0\":[{\"eventType\":\"AnimTimedAddBgEvent\",\"resourceName\":\"BG\"}],"
    "\"1\":[{\"eventType\":\"AnimTimedAddBgEvent\",\"resourceName\":\"BG2\"}]}}";
static bool g_serve_anim, g_two_bg;
static int g_img_gets, g_sfx_preloads, g_drops;
static size_t g_linear_free = (size_t)1 << 30;
void* pak_read(const char* key, size_t* len) {
  if (!g_serve_anim) return NULL;
  *len = strlen(g_two_bg ? k_anim2 : k_anim);
  return strdup(g_two_bg ? k_anim2 : k_anim);
}
static rr_frame g_frame = {NULL, 0, 0, 40, 40, 0, 0, 96, 96};
rr_atlas* img_get(const char* key) { g_img_gets++; return (rr_atlas*)&g_frame; }
/* the backgrounds ("BG", "BG2") only load while texture memory is free (g_room, and one image takes it again when g_one_image_fills_room); a failed
 * load is remembered until img_drop, as ui_widgets.c's is */
static bool g_room = true, g_one_image_fills_room, g_loaded[2], g_cached_miss[2];
static int g_bg_drops, g_sheets, g_reclaims;
static bool g_freed_makes_room;
static int bg_index(const char* key) { return strstr(key, "BG2") ? 1 : strstr(key, "BG") ? 0 : -1; }
const rr_frame* img_frame(const char* key, const char* frame) {
  int i = bg_index(key);
  if (i >= 0 && !g_loaded[i]) {
    if (g_cached_miss[i] || !g_room) {
      g_cached_miss[i] = true;
      return NULL;
    }
    g_loaded[i] = true;
    if (g_one_image_fills_room) g_room = false;
  }
  return &g_frame;
}
void img_drop(const char* key) {
  int i = bg_index(key);
  if (i >= 0) {
    g_cached_miss[i] = g_loaded[i] = false;
    g_bg_drops++;
  }
}
/* the menus' idle icon sheets: g_sheets of them, freed all at once, which makes room */
static int fake_reclaim(void) {
  g_reclaims++;
  int n = g_sheets;
  if (n && g_freed_makes_room) g_room = true;
  g_sheets = g_one_image_fills_room && n > 0 ? n - 1 : 0;   /* one at a time when an image takes the room each */
  return n;
}
void img_drop_prefix(const char* prefix) { if (!strcmp(prefix, "images/battle_anims/")) g_drops++; }
rr_stats rr_get_stats(void) { rr_stats s = {0}; s.linear_free = g_linear_free; return s; }
bool snd_sfx_preload(const char* key) { g_sfx_preloads++; return true; }
bool snd_sfx_play_ex(const char* key, float v, float r) { return true; }
float snd_sfx_seconds(const char* key) { return 0.5f; }
void rr_set_blend(rr_blend b) {}
void rr_set_tone(int r, int g, int b) {}
void rr_set_grey(int a){(void)a;}
void rr_circle(float x,float y,float r,rr_color c){(void)x;(void)y;(void)r;(void)c;}
void rr_draw(const rr_frame* f, float x, float y, const rr_draw_opts* o) {}
void rr_rect(float x, float y, float w, float h, rr_color c) {}
const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, 0xFFFFFFFFu};

static void test_anim_get_target_is_substitute(void) {
  /* user != target, onSubstitute = true, target_has_substitute = true -> true */
  assert(anim_get_target_is_substitute(0, 2, true, true) == true);

  /* user == target (self move), onSubstitute = true, target_has_substitute = true -> false */
  assert(anim_get_target_is_substitute(2, 2, true, true) == false);

  /* onSubstitute = false -> false */
  assert(anim_get_target_is_substitute(0, 2, false, true) == false);

  /* target_has_substitute = false -> false */
  assert(anim_get_target_is_substitute(0, 2, true, false) == false);

  printf("test_anim_get_target_is_substitute PASSED\n");
}

static void test_anim_apply_tone_gray(void) {
  uint8_t out[3];

  /* Test case 1: tone = [0, 0, 0, 0] (no gray, no RGB offset) */
  int16_t tone0[4] = {0, 0, 0, 0};
  anim_apply_tone_gray(100, 150, 200, 255, tone0, out);
  assert(out[0] == 100);
  assert(out[1] == 150);
  assert(out[2] == 200);

  /* Test case 2: tone = [0, 0, 0, 255] (full gray / 100% luma desaturation)
   * r=100, g=150, b=200
   * luma = 0.299*100 + 0.587*150 + 0.114*200 = 29.9 + 88.05 + 22.8 = 140.75
   * rounded: 141 for r, g, b
   */
  int16_t tone_gray[4] = {0, 0, 0, 255};
  anim_apply_tone_gray(100, 150, 200, 255, tone_gray, out);
  assert(out[0] == 141);
  assert(out[1] == 141);
  assert(out[2] == 141);

  /* Test case 3: tone = [10, -20, 30, 128] (50% gray mix, with RGB tone offset)
   * r=100, g=150, b=200, a=255
   * luma = 140.75
   * tone_w = 128 / 255.0 = 0.50196078
   * mr = 100 + (140.75 - 100) * 0.50196078 + 10 * 1.0 = 100 + 20.4549 + 10 = 130.4549 -> 130
   * mg = 150 + (140.75 - 150) * 0.50196078 - 20 * 1.0 = 150 - 4.6431 - 20 = 125.3569 -> 125
   * mb = 200 + (140.75 - 200) * 0.50196078 + 30 * 1.0 = 200 - 29.7412 + 30 = 200.2588 -> 200
   */
  int16_t tone_mixed[4] = {10, -20, 30, 128};
  anim_apply_tone_gray(100, 150, 200, 255, tone_mixed, out);
  assert(out[0] == 130);
  assert(out[1] == 125);
  assert(out[2] == 200);

  printf("test_anim_apply_tone_gray PASSED\n");
}

/* Preloading the animations of a party's moves must leave the texture memory the Pokemon's sprites need: with 8 MB or more free it loads
 * the graphic, the background and the sound, and with less it loads nothing (they load when the move plays). */
static void test_preload_leaves_room(void) {
  g_serve_anim = true;
  g_linear_free = (size_t)64 << 20;
  g_img_gets = g_sfx_preloads = 0;
  ba_preload_move(MOVE_ID_TACKLE);
  assert(g_img_gets == 2 && g_sfx_preloads == 1);

  ba_drop_moves();
  g_linear_free = ((size_t)8 << 20) - 1;
  g_img_gets = g_sfx_preloads = 0;
  ba_preload_move(MOVE_ID_TACKLE);
  assert(g_img_gets == 0 && g_sfx_preloads == 0);

  g_linear_free = (size_t)8 << 20;
  ba_preload_move(MOVE_ID_TACKLE);
  assert(g_img_gets == 2 && g_sfx_preloads == 1);

  /* the idle animation images can be freed for a sprite, and are not while one plays */
  g_drops = 0;
  assert(!ba_active() && ba_release_graphics() && g_drops == 1);

  ba_drop_moves();
  g_serve_anim = false;
  printf("test_preload_leaves_room PASSED\n");
}

/* A wave holds a trainer's six Pokemon's moves, ours, and the common animations kept from earlier waves: far more than 64 files. The table
 * used to stop at 64 and every move after that played Tackle's animation and sound instead of its own. Every one of 200 moves must load
 * its own file (the stub serves one animation with one sound per file, so one sound is preloaded per file). */
static void test_many_files_each_load(void) {
  g_serve_anim = true;
  g_linear_free = (size_t)1 << 30;
  g_img_gets = g_sfx_preloads = 0;
  for (int m = 1; m <= 200; m++) ba_preload_move(m);
  assert(g_sfx_preloads == 200);

  /* and a move played late in the list is its own animation, found again without reading the file a second time */
  ba_mon field[4] = {{0}};
  field[0] = (ba_mon){true, true, 106, 148, 30, &g_frame, 257};
  field[2] = (ba_mon){true, false, 236, 84, 25, &g_frame, 445};
  assert(ba_play(BA_MOVE, 200, 0, 2, field));
  for (int i = 0; i < 200 && ba_active(); i++) ba_update(50.0f, field);
  assert(!ba_active());

  ba_drop_moves();
  g_serve_anim = false;
  printf("test_many_files_each_load PASSED\n");
}

/* The debug row says what the last animation found: the file, whether the background was there when drawn, and how many sounds played. */
static void test_debug_text(void) {
  char t[200];
  g_serve_anim = true;
  g_linear_free = (size_t)1 << 30;
  ba_mon field[4] = {{0}};
  field[0] = (ba_mon){true, true, 106, 148, 30, &g_frame, 257};
  field[2] = (ba_mon){true, false, 236, 84, 25, &g_frame, 445};
  assert(ba_play(BA_MOVE, MOVE_ID_SLUDGE_WAVE, 0, 2, field));
  for (int i = 0; i < 200 && ba_active(); i++) {
    ba_update(50.0f, field);
    for (int l = 0; l < 3; l++) ba_draw((ba_layer)l, field);
  }
  ba_debug_text(t, sizeof t);
  assert(strstr(t, "anim sludge-wave") && strstr(t, "bg ok") && strstr(t, "snd 1/1"));
  assert(!strstr(t, "played")); /* its own file was used, not a fallback */
  ba_drop_moves();
  g_serve_anim = false;
  printf("test_debug_text PASSED\n");
}

/* A background that does not load while its animation plays (Sludge Wave on the console: "bg MISS", no picture) frees the menus' idle sheets, forgets the
 * failed load and loads again, once, and the debug row marks it with a "+". Without sheets to free, or without the hook, it stays missing and nothing is
 * asked again every frame. */
static void run_sludge(char* t, size_t n) {
  ba_mon field[4] = {{0}};
  field[0] = (ba_mon){true, true, 106, 148, 30, &g_frame, 257};
  field[2] = (ba_mon){true, false, 236, 84, 25, &g_frame, 445};
  g_loaded[0] = g_loaded[1] = g_cached_miss[0] = g_cached_miss[1] = false;
  g_bg_drops = g_reclaims = 0;
  assert(ba_play(BA_MOVE, MOVE_ID_SLUDGE_WAVE, 0, 2, field));
  for (int i = 0; i < 200 && ba_active(); i++) {
    ba_update(50.0f, field);
    for (int l = 0; l < 3; l++) ba_draw((ba_layer)l, field);
  }
  ba_debug_text(t, n);
}

static void test_bg_reclaim(void) {
  char t[200];
  g_serve_anim = true;
  g_linear_free = (size_t)1 << 30;
  ba_set_reclaim(fake_reclaim);
  /* room: loads at once, nothing is freed or marked */
  g_room = true;
  g_sheets = 2;
  run_sludge(t, sizeof t);
  assert(strstr(t, "bg ok  ") && g_reclaims == 0 && g_bg_drops == 0 && g_sheets == 2);
  /* no room, idle sheets to free: freed once, loaded the second time, marked */
  g_room = false;
  g_sheets = 2;
  g_freed_makes_room = true;
  run_sludge(t, sizeof t);
  assert(strstr(t, "bg ok+") && g_reclaims == 1 && g_bg_drops == 1 && g_sheets == 0 && !strstr(t, "MISS"));
  /* no room and nothing idle to free: still missing, asked once for the whole animation (not each frame), nothing dropped, no mark */
  g_room = false;
  g_sheets = 0;
  run_sludge(t, sizeof t);
  assert(strstr(t, "bg MISS  ") && g_reclaims == 1 && g_bg_drops == 0 && !strstr(t, "+"));
  /* sheets freed and the image still does not load: marked, missing, one second try and no more */
  g_room = false;
  g_sheets = 2;
  g_freed_makes_room = false;
  run_sludge(t, sizeof t);
  assert(strstr(t, "bg MISS+") && g_reclaims == 1 && g_bg_drops == 1);
  /* no hook: no second try */
  g_room = false;
  g_sheets = 2;
  ba_set_reclaim(NULL);
  run_sludge(t, sizeof t);
  assert(strstr(t, "bg MISS  ") && g_reclaims == 0 && g_bg_drops == 0 && g_sheets == 2);
  /* two backgrounds in one animation: each gets its own second try (the room the first took is freed again for the second) */
  g_two_bg = true;
  ba_drop_moves();
  ba_set_reclaim(fake_reclaim);
  g_room = false;
  g_sheets = 2;
  g_freed_makes_room = true;
  g_one_image_fills_room = true;
  run_sludge(t, sizeof t);
  assert(strstr(t, "bg ok+") && g_reclaims == 2 && g_bg_drops == 2 && !strstr(t, "MISS"));
  g_two_bg = g_one_image_fills_room = false;
  ba_drop_moves();
  g_room = true;
  g_serve_anim = false;
  printf("test_bg_reclaim PASSED\n");
}

int main(void) {
  test_anim_get_target_is_substitute();
  test_anim_apply_tone_gray();
  test_preload_leaves_room();
  test_many_files_each_load();
  test_debug_text();
  test_bg_reclaim();
  printf("All animation detail tests passed successfully.\n");
  return 0;
}

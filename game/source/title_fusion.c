/* title_fusion: see title_fusion.h */
#include "title_fusion.h"

#include <stdio.h>
#include <string.h>

#include "fusion_design.h"
#include "ifpak.h"
#include "menus.h"
#include "rr.h"

#define SPECIES_MAX 1025 /* the national dex: regional forms are left out of the draw */
#define MID_X 200.0f
#define IF_W 512.0f /* the width IntroScreen.rb's numbers are in */

typedef struct {
  bool ok;
  rr_atlas* base[2]; /* the first species (Infinite Fusion's head), on the left, and the second (its body), on the right */
  menu_sprite fused;
} pair;

static struct {
  pair cur, next;
  float start; /* when `cur` began to slide in */
  bool running, failed;
  uint32_t rng;
} S;

static void pair_free(pair* p) {
  for (int i = 0; i < 2; i++)
    if (p->base[i]) rr_atlas_free(p->base[i]);
  if (p->ok) menu_sprite_free(&p->fused);
  memset(p, 0, sizeof *p);
}

void title_fusion_stop(void) {
  pair_free(&S.cur);
  pair_free(&S.next);
  S.running = S.failed = false;
}

static uint16_t roll(void) {
  S.rng = S.rng * 1664525u + 1013904223u;
  return (uint16_t)(1 + (S.rng >> 16) % SPECIES_MAX);
}

static rr_atlas* base_of(uint16_t species) {
  char key[48];
  snprintf(key, sizeof key, "images/ifui/title/%u", (unsigned)species);
  return rr_atlas_load_key(key);
}

/* A pair the pack has a picture of, with both Pokemon's own; false after TFU_TRIES misses */
static bool pair_load(pair* p) {
  memset(p, 0, sizeof *p);
  for (int t = 0; t < TFU_TRIES; t++) {
    const uint16_t head = roll(), body = roll();
    if (head == body || !ifpak_has(head, body)) continue;
    menu_mon m;
    memset(&m, 0, sizeof m);
    m.species = head;
    m.fusion = true;
    m.fusion_species = body;
    m.gender = m.fusion_gender = -1;
    if (!fdes_applies(&m)) continue; /* Fusion Sprites off */
    p->base[0] = base_of(head);
    p->base[1] = base_of(body);
    p->ok = p->base[0] && p->base[1] && menu_sprite_load(&p->fused, &m, false);
    if (p->ok && p->fused.design) return true; /* not PokeRogue's recolour, which the player may have chosen for this pair */
    pair_free(p);
  }
  return false;
}

static int frame_at(float now_ms) {
  const int f = (int)((now_ms - S.start) * TFU_FPS / 1000.0f);
  return f < 0 ? 0 : f;
}

void title_fusion_update(float now_ms) {
  if (S.failed) return;
  if (!S.running) {
    if (!ifpak_open_default()) {
      S.failed = true;
      return;
    }
    S.rng ^= (uint32_t)now_ms * 2654435761u;
    if (!pair_load(&S.cur)) {
      S.failed = true; /* no pictures in the packs: not tried again at every frame */
      return;
    }
    S.start = now_ms;
    S.running = true;
    return;
  }
  const int f = frame_at(now_ms);
  /* the next pair is read while the fused one stands still, where a slow card does not show */
  if (f >= TFU_SLIDE && !S.next.ok) pair_load(&S.next);
  if (f >= TFU_SLIDE + TFU_HOLD) {
    if (S.next.ok) {
      pair_free(&S.cur);
      S.cur = S.next;
      memset(&S.next, 0, sizeof S.next);
    }
    S.start = now_ms;
  }
}

/* `f` twice its size, centred on x, its lowest drawn row just above TFU_FEET */
static void stand(const rr_frame* f, float x, int white) {
  if (!f) return;
  rr_draw_opts o = RR_DEFAULT_OPTS;
  o.origin_x = 0.5f;
  o.origin_y = 1.0f;
  o.scale_x = o.scale_y = 2.0f;
  rr_set_tone(white, white, white);
  rr_draw(f, x, (float)(TFU_FEET + 2 * (f->src_h - f->off_y - f->h)), &o);
  rr_set_tone(0, 0, 0);
}

bool title_fusion_draw(float now_ms) {
  if (!S.running) return false;
  const int f = frame_at(now_ms);
  if (f >= TFU_SLIDE) {
    stand(menu_sprite_frame(&S.cur.fused, 0), MID_X, 0);
    return true;
  }
  const float apart = (275.0f - 2.0f * (float)f) * 400.0f / IF_W;
  int white = f < TFU_WHITE_FROM ? 0 : (f - TFU_WHITE_FROM + 1) * 15;
  if (white > 255) white = 255;
  stand(rr_atlas_frame(S.cur.base[0], 0), MID_X - apart, white);
  stand(rr_atlas_frame(S.cur.base[1], 0), MID_X + apart, white);
  return true;
}

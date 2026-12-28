/* Classic (Fusion)'s Fusion Modifiers screen (see fusion_modifiers.h). */
#include <stdio.h>
#include <string.h>

#include "challenge_select.h"
#include "fusion_modifiers.h"
#include "ui.h"

/* the rows as shown (the game's own words: upstream has no such screen) */
static const struct {
  uint8_t mod;
  const char* name;
  const char* desc;
} ROWS[FMM_COUNT] = {
    {GC_FM_WILD_CUSTOM, "Wild Custom Sprites", "Fused wild Pok\xC3\xA9mon only come in pairs that have an Infinite Fusion picture."},
    {GC_FM_TRAINER_CUSTOM, "Trainer Custom Sprites", "Fused trainer Pok\xC3\xA9mon only come in pairs that have an Infinite Fusion picture."},
    {GC_FM_FUSE_ALL, "Fuse Everything", "Every wild Pok\xC3\xA9mon is met already fused. Off: one in four."},
    {GC_FM_RANDOM_WILD, "Randomize Wild", "Wild Pok\xC3\xA9mon are replaced by random species."},
    {GC_FM_WILD_DEGREE, "Wild Randomness", "How far a replacement's base stat total may differ. Higher is more random."},
    {GC_FM_WILD_LEGENDS, "Wild Legendaries", "On: any wild Pok\xC3\xA9mon can turn into a legendary. Off: only legendaries do."},
    {GC_FM_RANDOM_TRAINERS, "Randomize Trainers", "Trainers' Pok\xC3\xA9mon are replaced by random species."},
    {GC_FM_TRAINER_DEGREE, "Trainer Randomness", "How far a replacement's base stat total may differ. Higher is more random."},
    {GC_FM_NO_REVIVING, "No Reviving", "Fainted Pok\xC3\xA9mon cannot be revived."},
    {GC_FM_HARD, "Difficulty", "Hard: trainers' Pok\xC3\xA9mon are 10% higher in level."},
    {FMM_LOTTERY, "Starter Lottery", "A spinning wheel draws your three starters, 10 points at most."},
};

static bool is_degree(int mod) { return gc_fm_mod_max(mod) > 1; }
static int lowest(int mod) { return is_degree(mod) ? 1 : 0; }
static bool locked(const fmm_model* m, int row) {
  return !m->pictures && (ROWS[row].mod == GC_FM_WILD_CUSTOM || ROWS[row].mod == GC_FM_TRAINER_CUSTOM);
}

int fmm_mod(int row) { return ROWS[row].mod; }

void fmm_init(fmm_model* m, const uint8_t* initial, bool pictures) {
  memset(m, 0, sizeof *m);
  m->pictures = pictures;
  for (int row = 0; row < FMM_COUNT; row++) {
    const int mod = ROWS[row].mod;
    m->v[mod] = is_degree(mod) ? GC_FM_DEGREE_DEFAULT : 0;
    if (initial && initial[mod] >= lowest(mod) && initial[mod] <= gc_fm_mod_max(mod) && !locked(m, row)) m->v[mod] = initial[mod];
  }
}

int fmm_visible(const fmm_model* m) {
  (void)m;
  return FMM_COUNT < CHM_VISIBLE ? FMM_COUNT : CHM_VISIBLE;
}

void fmm_move(fmm_model* m, int dir) {
  m->cursor = ((m->cursor + dir) % FMM_COUNT + FMM_COUNT) % FMM_COUNT;
  const int vis = fmm_visible(m);
  if (m->cursor < m->scroll) m->scroll = m->cursor;
  if (m->cursor >= m->scroll + vis) m->scroll = m->cursor - vis + 1;
}

bool fmm_change(fmm_model* m, int dir) {
  const int mod = ROWS[m->cursor].mod, next = m->v[mod] + (dir > 0 ? 1 : -1);
  if (locked(m, m->cursor) || next < lowest(mod) || next > gc_fm_mod_max(mod)) return false;
  m->v[mod] = (uint8_t)next;
  return true;
}

bool fmm_step(fmm_model* m) {
  const int mod = ROWS[m->cursor].mod;
  if (locked(m, m->cursor)) return false;
  m->v[mod] = (uint8_t)(m->v[mod] >= gc_fm_mod_max(mod) ? lowest(mod) : m->v[mod] + 1);
  return true;
}

const char* fmm_name(int row) { return ROWS[row].name; }

const char* fmm_value(int row, int value, char out[8]) {
  if (is_degree(ROWS[row].mod)) {
    snprintf(out, 8, "%d", value * GC_FM_DEGREE_STEP);
    return out;
  }
  if (ROWS[row].mod == GC_FM_HARD) return value ? "Hard" : "Normal";
  return value ? "On" : "Off";
}

const char* fmm_desc(const fmm_model* m, int row) {
  return locked(m, row) ? "Needs the Infinite Fusion pictures (ifusion.pak) on the SD card." : ROWS[row].desc;
}

/* ---- the screen ---- */
static struct {
  fmsel_args a;
  fmm_model m;
  chs_desc desc;
} F;

static void fm_update(ui_screen* s, float dt) {
  (void)s;
  F.desc.ms += dt;
}

static bool fm_input(ui_screen* s, ui_button b) {
  (void)s;
  switch (b) {
    case BTN_UP:
    case BTN_DOWN:
      fmm_move(&F.m, b == BTN_DOWN ? 1 : -1);
      ui_play_select();
      return true;
    case BTN_LEFT:
    case BTN_RIGHT:
      if (fmm_change(&F.m, b == BTN_RIGHT ? 1 : -1)) ui_play_select();
      else if (locked(&F.m, F.m.cursor)) ui_play_error();
      return true;
    case BTN_MENU:
    case BTN_ACTION: {
      ui_play_select();
      const fmsel_args a = F.a;
      uint8_t v[FMM_COUNT];
      memcpy(v, F.m.v, sizeof v);
      ui_pop();
      if (a.on_start) a.on_start(v, a.arg);
      return true;
    }
    case BTN_CANCEL: {
      ui_play_select();
      const fmsel_args a = F.a;
      ui_pop();
      if (a.on_back) a.on_back(a.arg);
      return true;
    }
    default:
      return false;
  }
}

static void fm_draw(ui_screen* s, rr_screen which) {
  (void)s;
  if (!chs_draw_ground(which)) return;
  const int vis = fmm_visible(&F.m);
  chs_draw_window("Fusion Modifiers", vis);
  for (int i = 0; i < vis; i++) {
    const int row = F.m.scroll + i;
    char number[8];
    chs_draw_row(vis, i, fmm_name(row), fmm_value(row, F.m.v[fmm_mod(row)], number), NULL);
  }
  chs_draw_footer(vis, "Start", F.m.cursor - F.m.scroll);
  chs_draw_desc(&F.desc, fmm_name(F.m.cursor), fmm_desc(&F.m, F.m.cursor));
}

static bool fm_touch(ui_screen* s, float x, float y) {
  const int row = chs_tap(fmm_visible(&F.m), x, y);
  if (row == CHS_TAP_NONE) return false;
  if (row < 0) return fm_input(s, row == CHS_TAP_BACK ? BTN_CANCEL : BTN_ACTION);
  F.m.cursor = F.m.scroll + row;
  if (fmm_step(&F.m)) ui_play_select();
  else ui_play_error();
  return true;
}

static ui_screen g_screen = {"fusion-modifiers", UI_OVERLAY, NULL, NULL, NULL, fm_input, fm_update, fm_draw, NULL, fm_touch};

void fmsel_open(const fmsel_args* a) {
  memset(&F, 0, sizeof F);
  F.a = *a;
  fmm_init(&F.m, a->values, a->pictures);
  ui_push(&g_screen);
}

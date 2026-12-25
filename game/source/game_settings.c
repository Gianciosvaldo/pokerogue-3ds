/* The options of upstream's Settings menu that the port obeys (see game_settings.h). */
#include "game_settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FILE_NAME "options"

static struct {
  gset_values v;
  bool have_v;
  gset_io io;
  bool have_io;
  void (*hook)(float, float);
  void (*window_hook)(int);
} G;

static save_result do_read(char** out, size_t* len, bool* used_backup) {
  return G.have_io ? G.io.read(FILE_NAME, out, len, used_backup) : save_read(FILE_NAME, out, len, used_backup);
}

static save_result do_write(const void* data, size_t len) {
  return G.have_io ? G.io.write(FILE_NAME, data, len) : save_write(FILE_NAME, data, len);
}

void gset_set_io(const gset_io* io) {
  G.have_io = io != NULL;
  if (io) G.io = *io;
}

void gset_defaults(gset_values* v) {
  v->battle_style = GSET_BATTLE_SWITCH;
  v->hp_bar_speed = GSET_BAR_NORMAL;
  v->exp_speed = GSET_BAR_NORMAL;
  v->move_anims = true;
  v->type_icons = true;
  v->fusion_sprites = true;
  v->exp_sprites = false;
  v->window_style = GSET_WINDOW_STYLE_DEFAULT;
  v->audio = true;
  v->uninterrupted_bgm = false;
  v->egg_skip = GSET_EGG_ASK;
  v->master = v->music = v->sound = GSET_VOLUME_MAX;
}

static bool in_range(const gset_values* v) {
  if (v->window_style < GSET_WINDOW_STYLE_MIN || v->window_style > GSET_WINDOW_STYLE_MAX) return false;
  if (v->egg_skip < GSET_EGG_NEVER || v->egg_skip > GSET_EGG_ALWAYS) return false;
  return v->battle_style >= GSET_BATTLE_SWITCH && v->battle_style <= GSET_BATTLE_SET && v->hp_bar_speed >= GSET_BAR_NORMAL && v->hp_bar_speed <= GSET_BAR_SKIP &&
         v->exp_speed >= GSET_BAR_NORMAL && v->exp_speed <= GSET_BAR_SKIP && v->master >= 0 && v->master <= GSET_VOLUME_MAX && v->music >= 0 &&
         v->music <= GSET_VOLUME_MAX && v->sound >= 0 && v->sound <= GSET_VOLUME_MAX;
}

/* a whole number from a value's text, or -1 when it is anything else */
static int number(const char* s, size_t n) {
  if (n == 0 || n > 3) return -1;
  int v = 0;
  for (size_t i = 0; i < n; i++) {
    if (s[i] < '0' || s[i] > '9') return -1;
    v = v * 10 + (s[i] - '0');
  }
  return v;
}

/* one line `key=value`: the key's own value when it is in its range, else nothing changes */
static void set_key(gset_values* v, const char* key, size_t kn, int val) {
#define IS(name) (kn == strlen(name) && !memcmp(key, name, kn))
  if (IS("battle_style") && val >= GSET_BATTLE_SWITCH && val <= GSET_BATTLE_SET) v->battle_style = val;
  else if (IS("hp_bar_speed") && val >= GSET_BAR_NORMAL && val <= GSET_BAR_SKIP) v->hp_bar_speed = val;
  else if (IS("exp_speed") && val >= GSET_BAR_NORMAL && val <= GSET_BAR_SKIP) v->exp_speed = val;
  else if (IS("move_anims") && (val == 0 || val == 1)) v->move_anims = val == 1;
  else if (IS("type_icons") && (val == 0 || val == 1)) v->type_icons = val == 1;
  else if (IS("fusion_sprites") && (val == 0 || val == 1)) v->fusion_sprites = val == 1;
  else if (IS("exp_sprites") && (val == 0 || val == 1)) v->exp_sprites = val == 1;
  else if (IS("window_style") && val >= GSET_WINDOW_STYLE_MIN && val <= GSET_WINDOW_STYLE_MAX) v->window_style = val;
  else if (IS("audio") && (val == 0 || val == 1)) v->audio = val == 1;
  else if (IS("uninterrupted_bgm") && (val == 0 || val == 1)) v->uninterrupted_bgm = val == 1;
  else if (IS("egg_skip") && val >= GSET_EGG_NEVER && val <= GSET_EGG_ALWAYS) v->egg_skip = val;
  else if (IS("master") && val >= 0 && val <= GSET_VOLUME_MAX) v->master = val;
  else if (IS("music") && val >= 0 && val <= GSET_VOLUME_MAX) v->music = val;
  else if (IS("sound") && val >= 0 && val <= GSET_VOLUME_MAX) v->sound = val;
#undef IS
}

bool gset_load(gset_values* v) {
  gset_defaults(v);
  char* text = NULL;
  size_t len = 0;
  bool backup = false;
  if (do_read(&text, &len, &backup) != SAVE_OK || !text) return false;
  size_t i = 0;
  while (i < len) {
    size_t e = i;
    while (e < len && text[e] != '\n') e++;
    const char* eq = memchr(text + i, '=', e - i);
    if (eq) {
      const int val = number(eq + 1, (size_t)(text + e - (eq + 1)));
      if (val >= 0) set_key(v, text + i, (size_t)(eq - (text + i)), val);
    }
    i = e + 1;
  }
  free(text);
  return true;
}

bool gset_save(const gset_values* v) {
  if (!v || !in_range(v)) return false;
  char buf[256];
  const int n = snprintf(buf, sizeof buf, "battle_style=%d\nhp_bar_speed=%d\nexp_speed=%d\nmove_anims=%d\ntype_icons=%d\nwindow_style=%d\naudio=%d\nuninterrupted_bgm=%d\nmaster=%d\nmusic=%d\nsound=%d\nfusion_sprites=%d\negg_skip=%d\nexp_sprites=%d\n", v->battle_style,
                         v->hp_bar_speed, v->exp_speed, v->move_anims ? 1 : 0, v->type_icons ? 1 : 0, v->window_style, v->audio ? 1 : 0, v->uninterrupted_bgm ? 1 : 0, v->master, v->music, v->sound, v->fusion_sprites ? 1 : 0, v->egg_skip, v->exp_sprites ? 1 : 0);
  if (n <= 0 || n >= (int)sizeof buf) return false;
  return do_write(buf, (size_t)n) == SAVE_OK;
}

const gset_values* gset_get(void) {
  if (!G.have_v) {
    gset_defaults(&G.v);
    G.have_v = true;
  }
  return &G.v;
}

static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void gset_set_sound_hook(void (*fn)(float, float)) { G.hook = fn; }
void gset_set_window_hook(void (*fn)(int)) { G.window_hook = fn; }

void gset_set(const gset_values* v) {
  gset_values c = *v;
  c.battle_style = clamp(c.battle_style, GSET_BATTLE_SWITCH, GSET_BATTLE_SET);
  c.hp_bar_speed = clamp(c.hp_bar_speed, GSET_BAR_NORMAL, GSET_BAR_SKIP);
  c.exp_speed = clamp(c.exp_speed, GSET_BAR_NORMAL, GSET_BAR_SKIP);
  c.master = clamp(c.master, 0, GSET_VOLUME_MAX);
  c.music = clamp(c.music, 0, GSET_VOLUME_MAX);
  c.sound = clamp(c.sound, 0, GSET_VOLUME_MAX);
  c.window_style = clamp(c.window_style, GSET_WINDOW_STYLE_MIN, GSET_WINDOW_STYLE_MAX);
  c.egg_skip = clamp(c.egg_skip, GSET_EGG_NEVER, GSET_EGG_ALWAYS);
  G.v = c;
  G.have_v = true;
  if (G.hook) G.hook(gset_music_gain(), gset_sound_gain());
  if (G.window_hook) G.window_hook(c.window_style);
}

bool gset_ask_switch(void) { return gset_get()->battle_style == GSET_BATTLE_SWITCH; }
bool gset_move_anims(void) { return gset_get()->move_anims; }
bool gset_type_icons(void) { return gset_get()->type_icons; }
bool gset_fusion_sprites(void) { return gset_get()->fusion_sprites; }
bool gset_exp_sprites(void) { return gset_get()->exp_sprites; }
int gset_window_style(void) { return gset_get()->window_style; }
bool gset_audio_enabled(void) { return gset_get()->audio; }
bool gset_uninterrupted_bgm(void) { return gset_get()->uninterrupted_bgm; }
int gset_egg_skip(void) { return gset_get()->egg_skip; }

/* upstream: `if (speed) duration = speed >= 3 ? 0 : duration / Math.pow(2, speed)` */
static float scaled(float ms, int speed) {
  if (speed <= GSET_BAR_NORMAL) return ms;
  if (speed >= GSET_BAR_SKIP) return 0.0f;
  return ms / (float)(1 << speed);
}
float gset_hp_ms(float ms) { return scaled(ms, gset_get()->hp_bar_speed); }
float gset_exp_ms(float ms) { return scaled(ms, gset_get()->exp_speed); }

float gset_music_gain(void) { return !gset_get()->audio ? 0.0f : (float)gset_get()->master / (float)GSET_VOLUME_MAX * (float)gset_get()->music / (float)GSET_VOLUME_MAX; }
float gset_sound_gain(void) { return !gset_get()->audio ? 0.0f : (float)gset_get()->master / (float)GSET_VOLUME_MAX * (float)gset_get()->sound / (float)GSET_VOLUME_MAX; }

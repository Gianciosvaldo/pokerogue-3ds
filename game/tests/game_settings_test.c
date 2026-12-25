/* game_settings_test: the options the port obeys (source/game_settings.c) over a fake file.
 *
 *   make game_settings_test && build/game_settings_test
 *
 * Checks: the defaults; the file's exact text; every combination written is read back as it was; a missing, empty, partial, damaged, out-of-range or duplicated file is
 * read key by key (the default for what is not valid); a read never writes; a save with a value out of range, or one the card refuses, says so (and the first writes
 * nothing); gset_set puts values in force, clamps them and tells the sound hook the gains; the HP and EXP bar durations at each speed (upstream's `duration /
 * 2^speed`, none for Skip), each bar on its own setting; Battle Style and Move Animations as what the game reads; Window Type (the key window_style, 1..5, default 5 = the
 * grey of the reference screenshots; a missing or bad value is the default) and the window hook gset_set tells with the style in force. Exit 1 on a failed check. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game_settings.h"

static int checks, failed;
#define CHECK(cond, ...)                                  \
  do {                                                    \
    checks++;                                             \
    if (!(cond)) {                                        \
      failed++;                                           \
      if (failed < 40) {                                  \
        printf("FAIL line %d: %s: ", __LINE__, #cond);    \
        printf(__VA_ARGS__);                              \
        printf("\n");                                     \
      }                                                   \
    }                                                     \
  } while (0)

/* the fake file */
static char g_file[512];
static size_t g_len;
static bool g_exists, g_refuse_write, g_unreadable;
static int n_reads, n_writes;
static save_result fake_read(const char* name, char** out, size_t* len, bool* used_backup) {
  n_reads++;
  (void)used_backup;
  if (strcmp(name, "options") || !g_exists) return SAVE_NOT_FOUND;
  if (g_unreadable) return SAVE_CORRUPT;
  *out = malloc(g_len + 1);
  memcpy(*out, g_file, g_len);
  (*out)[g_len] = 0;
  *len = g_len;
  return SAVE_OK;
}
static save_result fake_write(const char* name, const void* data, size_t len) {
  n_writes++;
  if (strcmp(name, "options") || g_refuse_write || len >= sizeof g_file) return SAVE_IO_ERROR;
  memcpy(g_file, data, len);
  g_len = len;
  g_exists = true;
  return SAVE_OK;
}
static void put(const char* text) {
  g_len = strlen(text);
  memcpy(g_file, text, g_len);
  g_exists = true;
  g_unreadable = false;
}

static bool same(const gset_values* a, const gset_values* b) {
  return a->battle_style == b->battle_style && a->hp_bar_speed == b->hp_bar_speed && a->exp_speed == b->exp_speed && a->move_anims == b->move_anims && a->type_icons == b->type_icons && a->fusion_sprites == b->fusion_sprites && a->exp_sprites == b->exp_sprites && a->window_style == b->window_style && a->audio == b->audio && a->uninterrupted_bgm == b->uninterrupted_bgm && a->egg_skip == b->egg_skip &&
         a->master == b->master && a->music == b->music && a->sound == b->sound;
}

static float last_music = -1, last_sound = -1;
static int n_hook;
static void hook(float music, float sound) {
  last_music = music;
  last_sound = sound;
  n_hook++;
}

static bool near(float a, float b) { return (a > b ? a - b : b - a) < 0.001f; }

static int n_window_hook, last_window;
static void window_hook(int style) {
  last_window = style;
  n_window_hook++;
}

int main(void) {
  const gset_io io = {fake_read, fake_write};
  gset_set_io(&io);

  /* the defaults */
  gset_values d, v;
  gset_defaults(&d);
  CHECK(d.battle_style == GSET_BATTLE_SWITCH && d.hp_bar_speed == GSET_BAR_NORMAL && d.exp_speed == GSET_BAR_NORMAL && d.move_anims && d.type_icons && d.fusion_sprites && gset_fusion_sprites() && !d.exp_sprites && !gset_exp_sprites() && d.window_style == 5 && d.audio && !d.uninterrupted_bgm && d.egg_skip == GSET_EGG_ASK && gset_egg_skip() == GSET_EGG_ASK && d.master == 10 && d.music == 10 &&
            d.sound == 10,
        "the defaults: Switch, Normal, Normal, animations on, type icons on, window 5 (grey), audio on, music not locked, Egg Skip Ask, full volume");
  CHECK(same(gset_get(), &d), "and in force before anything is set");
  CHECK(gset_ask_switch() && gset_move_anims() && gset_type_icons() && gset_window_style() == 5 && gset_hp_ms(1000) == 1000 && gset_exp_ms(1000) == 1000 && near(gset_music_gain(), 1.0f) && near(gset_sound_gain(), 1.0f),
        "which the game reads: ask to switch, animations, bars as they are, full gain");

  /* the file's text */
  CHECK(gset_save(&d) && !strncmp(g_file, "battle_style=0\nhp_bar_speed=0\nexp_speed=0\nmove_anims=1\ntype_icons=1\nwindow_style=5\naudio=1\nuninterrupted_bgm=0\nmaster=10\nmusic=10\nsound=10\nfusion_sprites=1\negg_skip=1\nexp_sprites=0\n", g_len) && g_len == strlen("battle_style=0\nhp_bar_speed=0\nexp_speed=0\nmove_anims=1\ntype_icons=1\nwindow_style=5\naudio=1\nuninterrupted_bgm=0\nmaster=10\nmusic=10\nsound=10\nfusion_sprites=1\negg_skip=1\nexp_sprites=0\n"),
        "the file is lines of key=value");

  /* every combination written is read as it was */
  int combos = 0;
  bool all_ok = true;
  static const int VOL[3] = {0, 5, 10};
  for (int b = 0; b < 2; b++)
    for (int h = 0; h < 4; h++)
      for (int e = 0; e < 4; e++)
        for (int m = 0; m < 2; m++)
          for (int a = 0; a < 3; a++)
            for (int mu = 0; mu < 3; mu++)
              for (int s = 0; s < 3; s++)
                for (int au = 0; au < 2; au++)
                  for (int un = 0; un < 2; un++)
                    for (int ty = 0; ty < 2; ty++)
                     for (int eg = GSET_EGG_NEVER; eg <= GSET_EGG_ALWAYS; eg++)
                      for (int ws = GSET_WINDOW_STYLE_MIN; ws <= GSET_WINDOW_STYLE_MAX; ws++) {
                const gset_values w = {.battle_style = b, .hp_bar_speed = h, .exp_speed = e, .move_anims = m == 1, .type_icons = ty == 1, .fusion_sprites = (m + ty) % 2 == 0, .exp_sprites = (b + eg) % 2 == 0, .window_style = ws, .audio = au == 1,
                                       .uninterrupted_bgm = un == 1, .egg_skip = eg, .master = VOL[a], .music = VOL[mu], .sound = VOL[s]};
                gset_values r;
                g_exists = false;
                combos++;
                all_ok &= gset_save(&w) && gset_load(&r) && same(&r, &w);
              }
  CHECK(all_ok && combos == 207360, "%d combinations survive a save and a load", combos);
  for (int vol = 0; vol <= 10; vol++) {
    gset_values w = d;
    w.master = vol;
    w.music = 10 - vol;
    w.sound = vol;
    gset_values r;
    CHECK(gset_save(&w) && gset_load(&r) && same(&r, &w), "volumes %d / %d survive", vol, 10 - vol);
  }

  /* no file, an unreadable one */
  g_exists = false;
  v = d;
  v.master = 3;
  CHECK(!gset_load(&v) && same(&v, &d), "no file: all defaults, and it says so");
  put("battle_style=1\n");
  g_unreadable = true;
  n_writes = 0;
  CHECK(!gset_load(&v) && same(&v, &d) && n_writes == 0, "an unreadable file: all defaults, nothing written");
  g_unreadable = false;
  put("");
  CHECK(gset_load(&v) && same(&v, &d), "an empty file is read: the defaults");

  /* partial and damaged files are read key by key */
  put("master=3\n");
  CHECK(gset_load(&v) && v.master == 3 && v.music == 10 && v.sound == 10 && v.battle_style == 0 && v.move_anims, "a file with one key: that key, the defaults for the rest");
  put("battle_style=1\nhp_bar_speed=3\nexp_speed=2\nmove_anims=0\nmaster=0\nmusic=7\nsound=9");   /* no final newline */
  CHECK(gset_load(&v) && v.battle_style == 1 && v.hp_bar_speed == 3 && v.exp_speed == 2 && !v.move_anims && v.master == 0 && v.music == 7 && v.sound == 9, "a last line with no newline is read");
  /* the type icons switch (lorenzo 2026-12-18): a file from before it has no key and shows them; 0 hides, 1 shows, anything else is the default */
  put("master=3\n");
  CHECK(gset_load(&v) && v.type_icons, "a file with no type_icons key (an older one): the icons are shown");
  put("type_icons=0\n");
  CHECK(gset_load(&v) && !v.type_icons && v.master == 10 && v.move_anims, "type_icons=0: hidden, nothing else changes");
  put("type_icons=0\ntype_icons=1\n");
  CHECK(gset_load(&v) && v.type_icons, "a key twice: the last one");
  /* Fusion Sprites (lorenzo 2026-12-23): same rules */
  put("master=3\n");
  CHECK(gset_load(&v) && v.fusion_sprites, "a file with no fusion_sprites key: the custom fusion sprites are on");
  put("fusion_sprites=0\n");
  CHECK(gset_load(&v) && !v.fusion_sprites && v.type_icons && v.master == 10, "fusion_sprites=0: off, nothing else changes");
  put("exp_sprites=1\n");
  CHECK(gset_load(&v) && v.exp_sprites && v.fusion_sprites && v.master == 10, "exp_sprites=1: Experimental, nothing else changes");
  gset_set(&v);
  CHECK(gset_exp_sprites(), "and in force it is what the loader reads");
  gset_set(&d);
  put("exp_sprites=7\n");
  CHECK(gset_load(&v) && !v.exp_sprites, "exp_sprites=7 is out of range: the default (Consistent)");
  put("fusion_sprites=7\n");
  CHECK(gset_load(&v) && v.fusion_sprites, "fusion_sprites=7 is out of range: the default (on)");
  /* Egg Skip: a file from before it has no key and is Ask (upstream's default); 0 Never, 1 Ask, 2 Always, anything else the default */
  put("master=3\n");
  CHECK(gset_load(&v) && v.egg_skip == GSET_EGG_ASK, "a file with no egg_skip key: Ask");
  put("egg_skip=0\n");
  CHECK(gset_load(&v) && v.egg_skip == GSET_EGG_NEVER && v.fusion_sprites && v.master == 10, "egg_skip=0: Never, nothing else changes");
  put("egg_skip=2\n");
  CHECK(gset_load(&v) && v.egg_skip == GSET_EGG_ALWAYS, "egg_skip=2: Always");
  put("egg_skip=3\n");
  CHECK(gset_load(&v) && v.egg_skip == GSET_EGG_ASK, "egg_skip=3 is out of range: the default (Ask)");
  put("egg_skip=0\negg_skip=3\n");
  CHECK(gset_load(&v) && v.egg_skip == GSET_EGG_NEVER, "a later out-of-range line leaves the earlier one");
  {
    gset_values bad = d;
    bad.egg_skip = 3;
    CHECK(!gset_save(&bad), "a value out of range is not written");
    bad.egg_skip = -1;
    CHECK(!gset_save(&bad), "nor a negative one");
    gset_set(&bad);
    CHECK(gset_egg_skip() == GSET_EGG_NEVER, "gset_set clamps it into range");
    bad.egg_skip = 9;
    gset_set(&bad);
    CHECK(gset_egg_skip() == GSET_EGG_ALWAYS, "at both ends");
    gset_set(&d);
  }
  put("type_icons=2\n");
  CHECK(gset_load(&v) && v.type_icons, "type_icons=2 is out of range: the default (shown)");
  put("type_icons=\ntype_icons=-1\ntype_icons=x\ntype_icons=0x0\n");
  CHECK(gset_load(&v) && v.type_icons, "an empty, a negative and a text value are not a 0: the default");
  /* Window Type: 1..5, a file from before it has no key and is the grey 5; anything outside 1..5 is the default */
  put("master=3\n");
  CHECK(gset_load(&v) && v.window_style == 5, "a file with no window_style key (an older one): the grey 5");
  for (int ws = 1; ws <= 5; ws++) {
    char line[64];
    snprintf(line, sizeof line, "window_style=%d\n", ws);
    put(line);
    CHECK(gset_load(&v) && v.window_style == ws && v.master == 10 && v.type_icons && v.move_anims && v.battle_style == 0, "window_style=%d is read, nothing else changes", ws);
  }
  put("window_style=1\nwindow_style=3\n");
  CHECK(gset_load(&v) && v.window_style == 3, "a key twice: the last one");
  put("window_style=1\nwindow_style=bad\nwindow_style=9\n");
  CHECK(gset_load(&v) && v.window_style == 1, "a bad value does not undo an earlier good one");
  put("window_style=0\n");
  CHECK(gset_load(&v) && v.window_style == 5, "window_style=0 is out of range: the default (no 0-based index)");
  put("window_style=6\n");
  CHECK(gset_load(&v) && v.window_style == 5, "window_style=6 is out of range: the default");
  put("window_style=\nwindow_style=-1\nwindow_style=x\nwindow_style=0x3\nwindow_style=3a\nwindow_style= 3\n");
  CHECK(gset_load(&v) && v.window_style == 5, "an empty, a negative, a text and a hex value are not a style: the default");
  put("window_styles=2\nwindow_style2=2\nxwindow_style=2\nwindow_=2\n");
  CHECK(gset_load(&v) && v.window_style == 5, "a key that only starts or ends like it is not it");
  put("battle_style=2\nhp_bar_speed=4\nexp_speed=9\nmove_anims=2\nmaster=11\nmusic=-1\nsound=99999\n");
  CHECK(gset_load(&v) && same(&v, &d), "every value out of its range is the default");
  put("battle_style=2\nhp_bar_speed=4\nexp_speed=4\nmove_anims=2\nmaster=11\nmusic=11\nsound=11\n");
  CHECK(gset_load(&v) && same(&v, &d), "one past the end of every range (2, 4, 4, 2, 11, 11, 11): the defaults");
  put("master=1-\nmusic=1.\nsound=1+\nhp_bar_speed=1/\nexp_speed=2:\n");
  CHECK(gset_load(&v) && same(&v, &d), "a digit followed by a sign, a dot or a colon is not a number");
  put("master=\nmusic=\nsound=\n");
  CHECK(gset_load(&v) && same(&v, &d), "an empty value is not zero");
  put("battle_style=x\nhp_bar_speed=\nexp_speed\n=3\nmove_anims==1\nmaster=1 0\nmusic=0x5\nsound= 5\n");
  CHECK(gset_load(&v) && same(&v, &d), "values that are not whole numbers, lines with no key or no =: defaults");
  put("battle_style=1\nbogus=3\nmaster=4\n\n\nmusic=5\n");
  CHECK(gset_load(&v) && v.battle_style == 1 && v.master == 4 && v.music == 5 && v.sound == 10, "an unknown key and empty lines are skipped");
  put("master=2\nmaster=6\n");
  CHECK(gset_load(&v) && v.master == 6, "a key twice: the last one");
  put("audio=0\nuninterrupted_bgm=1\n");
  CHECK(gset_load(&v) && !v.audio && v.uninterrupted_bgm && v.master == 10 && v.battle_style == 0, "the audio keys are read, the rest stays the default");
  put("battle_style=1\nmaster=4\n");
  CHECK(gset_load(&v) && v.audio && !v.uninterrupted_bgm && v.master == 4, "a file written before the audio keys: audio on, music not locked");
  put("audio=2\nuninterrupted_bgm=2\n");
  CHECK(gset_load(&v) && same(&v, &d), "audio and uninterrupted_bgm out of their range (2): the defaults");
  put("audio=\nuninterrupted_bgm=x\n");
  CHECK(gset_load(&v) && same(&v, &d), "an empty or non-numeric audio value is the default");
  put("master=010\nmusic=005\nsound=0\n");
  CHECK(gset_load(&v) && v.master == 10 && v.music == 5 && v.sound == 0, "leading zeros are plain numbers");
  put("hp_bar_speed=1\r\nexp_speed=2\r\n");
  CHECK(gset_load(&v) && v.hp_bar_speed == 0 && v.exp_speed == 0, "a line ending of CR LF is not a number: defaults (the game writes LF only)");
  put("battle_style_x=1\nxbattle_style=1\nbattle_styl=1\nbattle_style1=1\n");
  CHECK(gset_load(&v) && same(&v, &d), "a key that only starts or ends like one is not it");
  put("music=3\nmusic=bad\n");
  CHECK(gset_load(&v) && v.music == 3, "a bad value does not undo an earlier good one");
  {
    char big[300];
    memset(big, 'a', sizeof big);
    big[sizeof big - 1] = 0;
    put(big);
    CHECK(gset_load(&v) && same(&v, &d), "a long line of nothing is read");
  }

  /* a read never writes */
  n_writes = 0;
  put("master=3\n");
  gset_load(&v);
  CHECK(n_writes == 0, "reading writes nothing");

  /* a save refuses what is out of range, and what the card refuses */
  const char before[64] = "";
  (void)before;
  put("master=3\n");
  const size_t len0 = g_len;
  n_writes = 0;
  gset_values bad = d;
  bad.battle_style = 2;
  CHECK(!gset_save(&bad) && n_writes == 0 && g_len == len0, "Battle Style 2: refused, nothing written");
  bad = d;
  bad.hp_bar_speed = -1;
  CHECK(!gset_save(&bad) && n_writes == 0, "HP Bar Speed -1");
  bad = d;
  bad.hp_bar_speed = 4;
  CHECK(!gset_save(&bad) && n_writes == 0, "HP Bar Speed 4");
  bad = d;
  bad.exp_speed = 4;
  CHECK(!gset_save(&bad) && n_writes == 0, "EXP Gains Speed 4");
  bad = d;
  bad.exp_speed = -1;
  CHECK(!gset_save(&bad) && n_writes == 0, "EXP Gains Speed -1");
  bad = d;
  bad.master = 11;
  CHECK(!gset_save(&bad) && n_writes == 0, "Master 11");
  bad = d;
  bad.music = -1;
  CHECK(!gset_save(&bad) && n_writes == 0, "Music -1");
  bad = d;
  bad.music = 11;
  CHECK(!gset_save(&bad) && n_writes == 0, "Music 11");
  bad = d;
  bad.sound = 11;
  CHECK(!gset_save(&bad) && n_writes == 0, "Sound 11");
  bad = d;
  bad.sound = -1;
  CHECK(!gset_save(&bad) && n_writes == 0, "Sound -1");
  bad = d;
  bad.master = -1;
  CHECK(!gset_save(&bad) && n_writes == 0, "Master -1");
  bad = d;
  bad.battle_style = -1;
  CHECK(!gset_save(&bad) && n_writes == 0, "Battle Style -1");
  bad = d;
  bad.window_style = 0;
  CHECK(!gset_save(&bad) && n_writes == 0 && g_len == len0, "Window Type 0: refused, nothing written");
  bad = d;
  bad.window_style = 6;
  CHECK(!gset_save(&bad) && n_writes == 0, "Window Type 6");
  bad = d;
  bad.window_style = -1;
  CHECK(!gset_save(&bad) && n_writes == 0, "Window Type -1");
  CHECK(!gset_save(NULL), "no values");
  g_refuse_write = true;
  CHECK(!gset_save(&d) && n_writes == 1, "a card that refuses the write: false");
  g_refuse_write = false;
  CHECK(gset_save(&d), "and then it is written");

  /* in force: clamped, and the sound hook told */
  gset_set_sound_hook(hook);
  v = d;
  v.master = 5;
  v.music = 5;
  v.sound = 10;
  gset_set(&v);
  CHECK(same(gset_get(), &v) && n_hook == 1 && near(last_music, 0.25f) && near(last_sound, 0.5f), "set: in force, the hook has the gains (%.3f, %.3f)", last_music, last_sound);
  CHECK(near(gset_music_gain(), 0.25f) && near(gset_sound_gain(), 0.5f), "and the game reads the same gains");
  v.master = 0;
  gset_set(&v);
  CHECK(near(last_music, 0.0f) && near(last_sound, 0.0f), "master 0 mutes both");
  v.master = 10;
  v.music = 0;
  v.sound = 3;
  gset_set(&v);
  CHECK(near(last_music, 0.0f) && near(last_sound, 0.3f), "music 0 mutes the music alone");
  gset_values wild = {.battle_style = 7, .hp_bar_speed = 9, .exp_speed = -3, .move_anims = true, .audio = true, .master = 99, .music = -4, .sound = 12};
  gset_set(&wild);
  CHECK(gset_get()->battle_style == GSET_BATTLE_SET && gset_get()->hp_bar_speed == GSET_BAR_SKIP && gset_get()->exp_speed == GSET_BAR_NORMAL && gset_get()->master == 10 &&
            gset_get()->music == 0 && gset_get()->sound == 10,
        "values out of range are clamped when put in force (%d %d %d %d %d %d)", gset_get()->battle_style, gset_get()->hp_bar_speed, gset_get()->exp_speed, gset_get()->master,
        gset_get()->music, gset_get()->sound);
  {
    gset_values q;
    gset_defaults(&q);
    q.audio = false;
    gset_set(&q);
    CHECK(!gset_audio_enabled() && near(last_music, 0.0f) && near(last_sound, 0.0f) && near(gset_music_gain(), 0.0f) && near(gset_sound_gain(), 0.0f),
          "Enable Audio Off: both gains are 0 whatever the volumes (%.2f, %.2f)", last_music, last_sound);
    q.audio = true;
    q.uninterrupted_bgm = true;
    gset_set(&q);
    CHECK(gset_audio_enabled() && gset_uninterrupted_bgm() && near(last_music, 1.0f) && near(last_sound, 1.0f), "On again: the gains are back; the music lock is read");
  }
  gset_set_sound_hook(NULL);
  n_hook = 0;
  gset_set(&d);
  CHECK(n_hook == 0 && same(gset_get(), &d), "no hook: set still works");

  /* Window Type: gset_set clamps it to 1..5 and tells the window hook, each time, with the style in force; no hook is fine */
  {
    n_window_hook = 0;
    last_window = -1;
    gset_set_window_hook(window_hook);
    gset_values q = d;
    for (int ws = 1; ws <= 5; ws++) {
      q.window_style = ws;
      gset_set(&q);
      CHECK(gset_window_style() == ws && gset_get()->window_style == ws && last_window == ws && n_window_hook == ws, "Window Type %d: in force, the hook has it (%d, %d calls)", ws, last_window, n_window_hook);
    }
    q.window_style = 0;
    gset_set(&q);
    CHECK(gset_window_style() == 1 && last_window == 1, "0 is clamped to 1: in force and told as 1 (%d)", last_window);
    q.window_style = 6;
    gset_set(&q);
    CHECK(gset_window_style() == 5 && last_window == 5, "6 is clamped to 5 (%d)", last_window);
    q.window_style = -40;
    gset_set(&q);
    CHECK(gset_window_style() == 1 && last_window == 1, "-40 is clamped to 1 (%d)", last_window);
    q.window_style = 12345;
    gset_set(&q);
    CHECK(gset_window_style() == 5 && last_window == 5, "12345 is clamped to 5 (%d)", last_window);
    const int calls = n_window_hook;
    gset_load(&q);
    gset_save(&d);
    CHECK(n_window_hook == calls, "loading and saving do not tell the hook (only gset_set puts a style in force)");
    q = d;
    q.window_style = 2;
    q.master = 4;
    gset_set(&q);
    CHECK(last_window == 2 && gset_get()->master == 4, "the style is told with the other options of the same set");
    gset_set_window_hook(NULL);
    last_window = -1;
    q.window_style = 4;
    gset_set(&q);
    CHECK(last_window == -1 && gset_window_style() == 4, "no hook: set still puts the style in force");
    gset_set(&d);
  }

  /* the bars: each speed on its own */
  v = d;
  for (int speed = 0; speed < 4; speed++) {
    v.hp_bar_speed = speed;
    v.exp_speed = GSET_BAR_NORMAL;
    gset_set(&v);
    const float want = speed == 3 ? 0.0f : 1000.0f / (float)(1 << speed);
    CHECK(near(gset_hp_ms(1000), want) && gset_exp_ms(1000) == 1000, "HP Bar Speed %d: %.0f ms of 1000, the EXP bar untouched", speed, gset_hp_ms(1000));
    v.hp_bar_speed = GSET_BAR_NORMAL;
    v.exp_speed = speed;
    gset_set(&v);
    CHECK(near(gset_exp_ms(1000), want) && gset_hp_ms(1000) == 1000, "EXP Gains Speed %d: %.0f ms of 1000, the HP bar untouched", speed, gset_exp_ms(1000));
  }
  v.hp_bar_speed = GSET_BAR_FAST;
  gset_set(&v);
  CHECK(near(gset_hp_ms(250), 125.0f) && near(gset_hp_ms(5000), 2500.0f) && gset_hp_ms(0) == 0, "Fast halves any duration");

  /* what the game reads */
  v = d;
  v.battle_style = GSET_BATTLE_SET;
  v.move_anims = false;
  gset_set(&v);
  CHECK(!gset_ask_switch() && !gset_move_anims(), "Set: no question; animations off");
  v.battle_style = GSET_BATTLE_SWITCH;
  v.move_anims = true;
  gset_set(&v);
  CHECK(gset_ask_switch() && gset_move_anims(), "Switch: the question; animations on");
  v.type_icons = false;
  gset_set(&v);
  CHECK(!gset_type_icons() && gset_move_anims() && gset_ask_switch(), "Type Icons off: the getter says so and nothing else moves");
  v.type_icons = true;
  gset_set(&v);
  CHECK(gset_type_icons(), "Type Icons on again");

  printf("game_settings_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

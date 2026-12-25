#!/bin/sh
# The options the port obeys: show game_settings_test can fail. Each plant changes one line of a copy of source/game_settings.c, rebuilds the test with it and runs
# it; every copy must fail (a non-zero exit: the test's own, or the sanitizers').
# Usage: tests/game_settings_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/game-settings-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/game_settings.c" "$WORK/game_settings.c"
  sed -i "$EXPR" "$WORK/game_settings.c"
  n=$(diff "$HERE/../source/game_settings.c" "$WORK/game_settings.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" GSET_SRC="$WORK/game_settings.c" GSET_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-120)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
plant default-style-set          's/  v->battle_style = GSET_BATTLE_SWITCH;/  v->battle_style = GSET_BATTLE_SET;/'
plant default-hp-fast            's/  v->hp_bar_speed = GSET_BAR_NORMAL;/  v->hp_bar_speed = GSET_BAR_FAST;/'
plant default-exp-fast           's/  v->exp_speed = GSET_BAR_NORMAL;/  v->exp_speed = GSET_BAR_FAST;/'
plant default-no-animations      's/  v->move_anims = true;/  v->move_anims = false;/'
plant default-volume-half        's/  v->master = v->music = v->sound = GSET_VOLUME_MAX;/  v->master = v->music = v->sound = 5;/'
plant load-no-defaults           's/^  gset_defaults(v);$/  ;/'
plant load-says-no               's/^  free(text);$/  free(text); return false;/'
plant load-reads-after-fail      's/  if (do_read(\&text, \&len, \&backup) != SAVE_OK || !text) return false;/  if (do_read(\&text, \&len, \&backup) != SAVE_OK || !text) text = (char*)"";/'
plant key-prefix-matches         's/#define IS(name) (kn == strlen(name) \&\& !memcmp(key, name, kn))/#define IS(name) (kn >= strlen(name) \&\& !memcmp(key, name, strlen(name)))/'
plant style-accepts-2            's/val >= GSET_BATTLE_SWITCH \&\& val <= GSET_BATTLE_SET) v->battle_style = val;/val >= GSET_BATTLE_SWITCH \&\& val <= 2) v->battle_style = val;/'
plant hp-accepts-4               's/val >= GSET_BAR_NORMAL \&\& val <= GSET_BAR_SKIP) v->hp_bar_speed = val;/val >= GSET_BAR_NORMAL \&\& val <= 4) v->hp_bar_speed = val;/'
plant exp-accepts-4              's/val >= GSET_BAR_NORMAL \&\& val <= GSET_BAR_SKIP) v->exp_speed = val;/val >= GSET_BAR_NORMAL \&\& val <= 4) v->exp_speed = val;/'
plant anims-accepts-2            's/(val == 0 || val == 1)) v->move_anims = val == 1;/val >= 0) v->move_anims = val == 1;/'
plant anims-inverted             's/v->move_anims = val == 1;/v->move_anims = val == 0;/'
plant master-accepts-11          's/IS("master") \&\& val >= 0 \&\& val <= GSET_VOLUME_MAX/IS("master") \&\& val >= 0 \&\& val <= 11/'
plant music-accepts-11           's/IS("music") \&\& val >= 0 \&\& val <= GSET_VOLUME_MAX/IS("music") \&\& val >= 0 \&\& val <= 11/'
plant sound-accepts-11           's/IS("sound") \&\& val >= 0 \&\& val <= GSET_VOLUME_MAX/IS("sound") \&\& val >= 0 \&\& val <= 11/'
plant master-key-sound           's/IS("master") \&\&/IS("sound") \&\&/'
plant number-accepts-signs       's/    if (s\[i\] < .0. || s\[i\] > .9.) return -1;/    if (s[i] < 0x2b || s[i] > 0x39) return -1;/'
plant number-empty-is-zero       's/  if (n == 0 || n > 3) return -1;/  if (n == 0) return 0;/'
plant range-style                's/  return v->battle_style >= GSET_BATTLE_SWITCH \&\& v->battle_style <= GSET_BATTLE_SET \&\&/  return v->battle_style >= GSET_BATTLE_SWITCH \&\& v->battle_style <= 2 \&\&/'
plant range-hp-low               's/v->hp_bar_speed >= GSET_BAR_NORMAL \&\& v->hp_bar_speed <= GSET_BAR_SKIP \&\&/v->hp_bar_speed >= -1 \&\& v->hp_bar_speed <= GSET_BAR_SKIP \&\&/'
plant range-hp-high              's/v->hp_bar_speed >= GSET_BAR_NORMAL \&\& v->hp_bar_speed <= GSET_BAR_SKIP \&\&/v->hp_bar_speed >= GSET_BAR_NORMAL \&\& v->hp_bar_speed <= 4 \&\&/'
plant range-exp                  's/         v->exp_speed >= GSET_BAR_NORMAL \&\& v->exp_speed <= GSET_BAR_SKIP \&\& v->master >= 0 \&\& v->master <= GSET_VOLUME_MAX \&\& v->music >= 0 \&\&/         v->exp_speed >= -1 \&\& v->exp_speed <= 4 \&\& v->master >= 0 \&\& v->master <= GSET_VOLUME_MAX \&\& v->music >= 0 \&\&/'
plant range-master               's/v->master >= 0 \&\& v->master <= GSET_VOLUME_MAX \&\& v->music >= 0 \&\&/v->master >= -1 \&\& v->master <= 11 \&\& v->music >= 0 \&\&/'
plant range-music-sound          's/         v->music <= GSET_VOLUME_MAX \&\& v->sound >= 0 \&\& v->sound <= GSET_VOLUME_MAX;/         v->music <= 11 \&\& v->sound >= -1 \&\& v->sound <= 11;/'
plant save-ignores-range         's/  if (!v || !in_range(v)) return false;/  if (!v) return false;/'
plant save-ignores-write-result  's/  return do_write(buf, (size_t)n) == SAVE_OK;/  do_write(buf, (size_t)n); return true;/'
plant save-anims-inverted        's/v->move_anims ? 1 : 0, v->type_icons/v->move_anims ? 0 : 1, v->type_icons/'
plant clamp-no-high              's/static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }/static int clamp(int v, int lo, int hi) { (void)hi; return v < lo ? lo : v; }/'
plant clamp-no-low               's/static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }/static int clamp(int v, int lo, int hi) { (void)lo; return v > hi ? hi : v; }/'
plant set-not-kept               's/^  G.v = c;$/  ;/'
plant set-no-hook                's/  if (G.hook) G.hook(gset_music_gain(), gset_sound_gain());/  ;/'
plant hook-swapped               's/  if (G.hook) G.hook(gset_music_gain(), gset_sound_gain());/  if (G.hook) G.hook(gset_sound_gain(), gset_music_gain());/'
plant ask-switch-inverted        's/bool gset_ask_switch(void) { return gset_get()->battle_style == GSET_BATTLE_SWITCH; }/bool gset_ask_switch(void) { return gset_get()->battle_style == GSET_BATTLE_SET; }/'
plant anims-read-inverted        's/bool gset_move_anims(void) { return gset_get()->move_anims; }/bool gset_move_anims(void) { return !gset_get()->move_anims; }/'
plant skip-only-at-four          's/  if (speed >= GSET_BAR_SKIP) return 0.0f;/  if (speed > GSET_BAR_SKIP) return 0.0f;/'
plant fast-is-quarter            's/  return ms \/ (float)(1 << speed);/  return ms \/ (float)(1 << (speed + 1));/'
plant hp-reads-exp               's/float gset_hp_ms(float ms) { return scaled(ms, gset_get()->hp_bar_speed); }/float gset_hp_ms(float ms) { return scaled(ms, gset_get()->exp_speed); }/'
plant exp-reads-hp               's/float gset_exp_ms(float ms) { return scaled(ms, gset_get()->exp_speed); }/float gset_exp_ms(float ms) { return scaled(ms, gset_get()->hp_bar_speed); }/'
plant music-gain-ignores-master  's/float gset_music_gain(void) { return !gset_get()->audio ? 0.0f : (float)gset_get()->master \/ (float)GSET_VOLUME_MAX \* /float gset_music_gain(void) { return !gset_get()->audio ? 0.0f : /'
plant sound-gain-ignores-master  's/float gset_sound_gain(void) { return !gset_get()->audio ? 0.0f : (float)gset_get()->master \/ (float)GSET_VOLUME_MAX \* /float gset_sound_gain(void) { return !gset_get()->audio ? 0.0f : /'
plant music-gain-reads-sound     's/(float)gset_get()->music \/ (float)GSET_VOLUME_MAX; }/(float)gset_get()->sound \/ (float)GSET_VOLUME_MAX; }/'
plant sound-gain-reads-music     's/(float)gset_get()->sound \/ (float)GSET_VOLUME_MAX; }$/(float)gset_get()->music \/ (float)GSET_VOLUME_MAX; }/'
plant default-audio-off          's/  v->audio = true;/  v->audio = false;/'
plant default-music-locked       's/  v->uninterrupted_bgm = false;/  v->uninterrupted_bgm = true;/'
plant audio-accepts-2            's/IS("audio") \&\& (val == 0 || val == 1)) v->audio = val == 1;/IS("audio") \&\& val >= 0) v->audio = val == 1;/'
plant audio-inverted             's/v->audio = val == 1;/v->audio = val == 0;/'
plant default-icons-off          's/  v->type_icons = true;/  v->type_icons = false;/'
plant icons-accepts-2            's/IS("type_icons") \&\& (val == 0 || val == 1)) v->type_icons = val == 1;/IS("type_icons") \&\& val >= 0) v->type_icons = val == 1;/'
plant icons-inverted             's/v->type_icons = val == 1;/v->type_icons = val == 0;/'
plant icons-key-is-anims         's/IS("type_icons")/IS("move_anims")/'
plant save-icons-inverted        's/v->type_icons ? 1 : 0/v->type_icons ? 0 : 1/'
plant icons-read-inverted        's/bool gset_type_icons(void) { return gset_get()->type_icons; }/bool gset_type_icons(void) { return !gset_get()->type_icons; }/'
plant icons-read-anims           's/bool gset_type_icons(void) { return gset_get()->type_icons; }/bool gset_type_icons(void) { return gset_get()->move_anims; }/'
plant locked-key-is-audio        's/IS("uninterrupted_bgm") \&\&/IS("audio") \&\&/'
plant save-audio-inverted        's/v->audio ? 1 : 0, v->uninterrupted_bgm ? 1 : 0/v->audio ? 0 : 1, v->uninterrupted_bgm ? 1 : 0/'
plant save-locked-inverted       's/v->audio ? 1 : 0, v->uninterrupted_bgm ? 1 : 0/v->audio ? 1 : 0, v->uninterrupted_bgm ? 0 : 1/'
plant audio-off-still-music      's/^float gset_music_gain(void) { return !gset_get()->audio ? 0.0f :/float gset_music_gain(void) { return false ? 0.0f :/'
plant audio-off-still-sound      's/^float gset_sound_gain(void) { return !gset_get()->audio ? 0.0f :/float gset_sound_gain(void) { return false ? 0.0f :/'
plant audio-read-inverted        's/bool gset_audio_enabled(void) { return gset_get()->audio; }/bool gset_audio_enabled(void) { return !gset_get()->audio; }/'
plant locked-read-inverted       's/bool gset_uninterrupted_bgm(void) { return gset_get()->uninterrupted_bgm; }/bool gset_uninterrupted_bgm(void) { return !gset_get()->uninterrupted_bgm; }/'
plant default-window-first       's/  v->window_style = GSET_WINDOW_STYLE_DEFAULT;/  v->window_style = GSET_WINDOW_STYLE_MIN;/'
plant window-range-low           's/  if (v->window_style < GSET_WINDOW_STYLE_MIN || v->window_style > GSET_WINDOW_STYLE_MAX) return false;/  if (v->window_style < 0 || v->window_style > GSET_WINDOW_STYLE_MAX) return false;/'
plant window-range-high          's/  if (v->window_style < GSET_WINDOW_STYLE_MIN || v->window_style > GSET_WINDOW_STYLE_MAX) return false;/  if (v->window_style < GSET_WINDOW_STYLE_MIN || v->window_style > 6) return false;/'
plant window-range-unchecked     's/  if (v->window_style < GSET_WINDOW_STYLE_MIN || v->window_style > GSET_WINDOW_STYLE_MAX) return false;/  ;/'
plant window-accepts-0           's/IS("window_style") \&\& val >= GSET_WINDOW_STYLE_MIN \&\& val <= GSET_WINDOW_STYLE_MAX/IS("window_style") \&\& val >= 0 \&\& val <= GSET_WINDOW_STYLE_MAX/'
plant window-accepts-6           's/IS("window_style") \&\& val >= GSET_WINDOW_STYLE_MIN \&\& val <= GSET_WINDOW_STYLE_MAX/IS("window_style") \&\& val >= GSET_WINDOW_STYLE_MIN \&\& val <= 6/'
plant window-accepts-anything    's/IS("window_style") \&\& val >= GSET_WINDOW_STYLE_MIN \&\& val <= GSET_WINDOW_STYLE_MAX/IS("window_style")/'
plant window-key-is-master       's/IS("window_style")/IS("master")/'
plant window-read-off-by-one     's/v->window_style = val;/v->window_style = val + 1;/'
plant save-window-key-misspelt   's/type_icons=%d\\nwindow_style=%d\\naudio=%d/type_icons=%d\\nwindow_stile=%d\\naudio=%d/'
plant save-window-is-master      's/v->type_icons ? 1 : 0, v->window_style, v->audio ? 1 : 0/v->type_icons ? 1 : 0, v->master, v->audio ? 1 : 0/'
plant set-window-not-clamped     's/^  c.window_style = clamp(c.window_style, GSET_WINDOW_STYLE_MIN, GSET_WINDOW_STYLE_MAX);/  ;/'
plant set-window-clamp-low       's/^  c.window_style = clamp(c.window_style, GSET_WINDOW_STYLE_MIN, GSET_WINDOW_STYLE_MAX);/  c.window_style = clamp(c.window_style, 0, GSET_WINDOW_STYLE_MAX);/'
plant set-window-clamp-high      's/^  c.window_style = clamp(c.window_style, GSET_WINDOW_STYLE_MIN, GSET_WINDOW_STYLE_MAX);/  c.window_style = clamp(c.window_style, GSET_WINDOW_STYLE_MIN, 6);/'
plant window-hook-not-called     's/^  if (G.window_hook) G.window_hook(c.window_style);/  ;/'
plant window-hook-gets-raw       's/^  if (G.window_hook) G.window_hook(c.window_style);/  if (G.window_hook) G.window_hook(v->window_style);/'
plant window-hook-is-sound-hook  's/^void gset_set_window_hook(void (\*fn)(int)) { G.window_hook = fn; }/void gset_set_window_hook(void (*fn)(int)) { (void)fn; }/'
plant window-hook-gets-default   's/^  if (G.window_hook) G.window_hook(c.window_style);/  if (G.window_hook) G.window_hook(GSET_WINDOW_STYLE_DEFAULT);/'
plant window-read-is-master      's/^int gset_window_style(void) { return gset_get()->window_style; }/int gset_window_style(void) { return gset_get()->master; }/'
plant default-egg-skip-never     's/  v->egg_skip = GSET_EGG_ASK;/  v->egg_skip = GSET_EGG_NEVER;/'
plant egg-skip-accepts-3         's/IS("egg_skip") \&\& val >= GSET_EGG_NEVER \&\& val <= GSET_EGG_ALWAYS/IS("egg_skip") \&\& val >= GSET_EGG_NEVER \&\& val <= 3/'
plant egg-skip-range-high        's/v->egg_skip > GSET_EGG_ALWAYS) return false;/v->egg_skip > 3) return false;/'
plant egg-skip-not-saved         's/fusion_sprites=%d\\negg_skip=%d\\n/fusion_sprites=%d\\negg_skip=1%d\\n/'
plant egg-skip-not-clamped       's/^  c.egg_skip = clamp(c.egg_skip, GSET_EGG_NEVER, GSET_EGG_ALWAYS);/  ;/'
plant egg-skip-read-wrong        's/^int gset_egg_skip(void) { return gset_get()->egg_skip; }/int gset_egg_skip(void) { return GSET_EGG_ASK; }/'
plant default-sprites-experimental 's/  v->exp_sprites = false;/  v->exp_sprites = true;/'
plant sprites-not-read           's/IS("exp_sprites") \&\& (val == 0 || val == 1)/IS("exp_spritez") \&\& (val == 0 || val == 1)/'
plant sprites-accepts-7          's/IS("exp_sprites") \&\& (val == 0 || val == 1)) v->exp_sprites = val == 1;/IS("exp_sprites")) v->exp_sprites = val != 0;/'
plant sprites-not-saved          's/v->egg_skip, v->exp_sprites ? 1 : 0);/v->egg_skip, 0);/'
plant sprites-read-wrong         's/^bool gset_exp_sprites(void) { return gset_get()->exp_sprites; }/bool gset_exp_sprites(void) { return false; }/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

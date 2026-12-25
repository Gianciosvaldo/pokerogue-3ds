/*
 * game_settings: the options of upstream's Settings menu that the port obeys, kept on the SD card in the file "options" (save.h: CRC, backup, atomic replace).
 *
 *   Battle Style     Switch (default: "Will you switch?" at a wild battle's start) or Set (upstream's settings.general.battleStyle; game-core's run->ask_switch)
 *   HP Bar Speed     Normal, Fast, Faster, Skip: the HP bar's tween takes its time / 2^speed, Skip none (battle-info.ts updatePokemonHp)
 *   EXP Gains Speed  the same for the EXP bar (player-battle-info.ts doUpdateExpAnimation)
 *   Move Animations  On (default) or Off: a move's animation is not played (battle-anims.ts: enableMoveAnimations)
 *   Type Icons       On (default) or Off: the type icons on the battle info boxes (upstream always shows them: this switch is the port's own, lorenzo 2026-12-18)
 *   Sprite Set       Consistent (default) or Experimental (upstream's expSpritesEnabled): animated Pokemon sprites where upstream has them (menus/sprite.c)
 *   Window Type      1 .. 5 (upstream's uiWindowStyle: 1 red, 2 teal, 3 white, 4 yellow, 5 grey), which window art every window, the message strip's background and the
 *                    name box use. Upstream's default is 1; the port's is 5, the grey of the reference screenshots (lorenzo, 2026-10-12). gset_set tells the window hook
 *                    at once, so the screen the player is on is redrawn in the new style the next frame
 *   Master / Music / Sound Effects Volume   0 (Mute) .. 10 (steps of 10%); the music plays at master x music, the effects at master x effects. All three default to 10:
 *                    the game's own loudness (upstream's own defaults are lower: this is a handheld with its own volume slider)
 *   Egg Skip         Never, Ask (default) or Always: with two or more eggs ready to hatch together, Never plays each hatch, Ask offers to skip to the Egg Summary
 *                    and Always skips to it (upstream's eggSkipPreference, read by EggLapsePhase)
 *   Enable Audio     On (default) or Off: no music and no sound effect is started, and what plays is stopped (upstream's audio.enableAudio; upstream loads no
 *                    sound when it is Off and asks for a reload, here it takes hold at once and the music resumes where the scene asks for it when On again)
 *   Uninterrupted Music   Off (default) or On: during a run the music is the biome's, whatever the battle, the trainer or the encounter (audio.uninterruptedBiomeBgm)
 *
 * Game Speed is the run settings' (run_settings.h) and is shown on the same screen. The values in force are `gset_get`; gset_set puts new ones in force at once (the
 * volumes through the sound hook). The file is lines of `key=value`: a missing key, a value out of range and a line that is not one are the default, the
 * rest of the file is read; a file that cannot be read is all defaults and is never written over by a read.
 */
#ifndef GM_GAME_SETTINGS_H
#define GM_GAME_SETTINGS_H

#include <stdbool.h>
#include <stddef.h>

#include "save.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GSET_VOLUME_MAX 10
#define GSET_WINDOW_STYLE_MIN 1
#define GSET_WINDOW_STYLE_MAX 5
#define GSET_WINDOW_STYLE_DEFAULT 5   /* ui_widgets.h's GM_DEFAULT_WINDOW_STYLE (settings_screen.c checks they are the same) */

enum { GSET_BATTLE_SWITCH = 0, GSET_BATTLE_SET = 1 };
enum { GSET_BAR_NORMAL = 0, GSET_BAR_FAST = 1, GSET_BAR_FASTER = 2, GSET_BAR_SKIP = 3 };
/* upstream's EggSkipPreference (the saved numbers are its own): what happens when two or more eggs are ready to hatch together */
enum { GSET_EGG_NEVER = 0, GSET_EGG_ASK = 1, GSET_EGG_ALWAYS = 2 };

typedef struct {
  int battle_style;   /* GSET_BATTLE_* */
  int hp_bar_speed;   /* GSET_BAR_* */
  int exp_speed;      /* GSET_BAR_* */
  bool move_anims;
  bool type_icons;          /* the type icons on the battle info boxes */
  bool fusion_sprites;      /* Infinite Fusion's own fusion sprites where ifusion.pak has the pair (default On; lorenzo 2026-12-23) */
  bool exp_sprites;         /* Sprite Set is Experimental (default off: Consistent) */
  int window_style;         /* GSET_WINDOW_STYLE_MIN..MAX: upstream's uiWindowStyle */
  bool audio;               /* Enable Audio */
  bool uninterrupted_bgm;   /* Uninterrupted Music */
  int egg_skip;             /* GSET_EGG_*: Egg Skip (upstream's settings.general.eggSkipPreference, default Ask) */
  int master, music, sound;   /* 0..GSET_VOLUME_MAX */
} gset_values;

void gset_defaults(gset_values* v);

/* Reads the file into `v`. True when a file was read (a missing key is the default), false when there is none or it cannot be read (all defaults). */
bool gset_load(gset_values* v);
/* Writes the file. False when the card refused, or a value is out of range (nothing is written). */
bool gset_save(const gset_values* v);

/* The values in force (the defaults until gset_set). */
const gset_values* gset_get(void);
/* Puts `v` in force (out-of-range values are clamped to their range) and tells the sound hook. */
void gset_set(const gset_values* v);
/* The hook that makes the volumes heard (the app gives it snd_bgm_volume / snd_sfx_volume): called by gset_set with the music's and the effects' gain, 0..1. */
void gset_set_sound_hook(void (*fn)(float music_gain, float sound_gain));
/* The hook that puts the window style in force (the app gives it ui_set_window_style + mui_set_window_style): called by gset_set with the style, 1..5. */
void gset_set_window_hook(void (*fn)(int style));

/* What the game reads. */
bool gset_ask_switch(void);            /* Battle Style is Switch */
bool gset_move_anims(void);
bool gset_fusion_sprites(void);         /* Fusion Sprites is On */
bool gset_exp_sprites(void);           /* Sprite Set is Experimental */
bool gset_type_icons(void);            /* Type Icons is On */
int gset_window_style(void);           /* Window Type, 1..5 */
bool gset_audio_enabled(void);         /* Enable Audio is On */
bool gset_uninterrupted_bgm(void);     /* Uninterrupted Music is On */
int gset_egg_skip(void);               /* Egg Skip: GSET_EGG_NEVER / ASK / ALWAYS */
float gset_hp_ms(float ms);            /* the HP bar's tween of `ms` at the speed in force */
float gset_exp_ms(float ms);           /* the same for the EXP bar */
float gset_music_gain(void);           /* master x music, 0..1 (0 with Enable Audio Off) */
float gset_sound_gain(void);           /* master x effects, 0..1 (0 with Enable Audio Off) */

typedef struct {
  save_result (*read)(const char* name, char** out, size_t* len, bool* used_backup);
  save_result (*write)(const char* name, const void* data, size_t len);
} gset_io;
void gset_set_io(const gset_io* io);   /* NULL: save_read / save_write. For tests */

#ifdef __cplusplus
}
#endif
#endif

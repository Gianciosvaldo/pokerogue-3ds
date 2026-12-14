/*
 * settings_screen: the title's Settings entry (upstream's Settings menu, src/ui/settings/*: the part of it the port obeys, see game_settings.h).
 *
 *   Game Speed        Slow, Normal, Fast, Turbo (the run settings' row: run_settings.h; applies at once, kept on the card with B)
 *   Battle Style      Switch or Set
 *   HP Bar Speed      Normal, Fast, Faster, Skip
 *   EXP Gains Speed   Normal, Fast, Faster, Skip
 *   Move Animations   On, Off
 *   Enable Audio      On, Off (Off: no music and no sound effect is started)
 *   Master Volume, BGM Volume, SFX Volume    Mute, 10 .. 100
 *   Uninterrupted Music   Off, On (On: during a run the music is the biome's)
 *
 * Up / Down choose a row; Left / Right step its value (the ends stay, as upstream's menu); A steps it on and wraps (a tap on a row is the cursor on it and A); B
 * saves what changed and leaves (on_exit). Every change is in force at once (the volumes heard, the next battle's bars). Opens over the screen below it
 * (the title stays on the top screen).
 */
#ifndef GM_SETTINGS_SCREEN_H
#define GM_SETTINGS_SCREEN_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  void (*on_exit)(void* arg); /* after B (the screen has popped itself) */
  void* arg;
} settings_args;

void settings_screen_open(const settings_args* a);

#ifdef __cplusplus
}
#endif
#endif

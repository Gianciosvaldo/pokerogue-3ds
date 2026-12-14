/*
 * bgm: the app's music. Which track a scene plays is upstream's (bgm_choose.h); this plays it from bgm.pak on the DSP
 * (assets-pipeline/app-src/snd.h) and says, scene by scene, when to switch.
 *
 * Upstream's AudioManager (src/audio/audio-manager.ts) keeps one current track: playBgm(name) with the track already
 * playing does nothing, otherwise the old track ends and the new one starts, looping from its loop point (the pack's track
 * carries it). The same here, with one difference the console forces: a track starts with a short run of SD card reads on
 * the main thread (the file, its seek table and about 1.7 s of audio), so a track is only ever started where the screen is
 * black or a scene begins, never while something moves (see the scene calls below).
 *
 * Without bgm.pak, or without the DSP firmware, every call here is silent and does nothing else.
 */
#ifndef GM_BGM_H
#define GM_BGM_H

#include <stdbool.h>

#include "gc/run.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- the player (bgm_player.c) ---- */
/* AudioManager.playBgm(name): the pack's audio/bgm/<name>, looping. Nothing happens when it is the track already playing. A track
 * the pack lacks leaves silence (upstream's load failure destroys the old track too). NULL or "" stops the music. */
void bgm_play(const char* name);
void bgm_stop(void);
/* AudioManager.fadeOutBgm: the volume falls to 0 over `ms`, then the track is dropped */
void bgm_fade_out(float ms);
void bgm_tick(float dt_ms);    /* once per frame (ui_tick): runs the fade and a delayed start */
/* AudioManager.playBgm(name, true): nothing when it is the track playing (or already coming). With a track playing, it fades out over `fade_ms`
 * and the new one starts `delay_ms` after this call (upstream: fadeDuration 500 and fadeDuration + 250); with none, it starts at once. Any other
 * bgm_play, bgm_stop or fade cancels the wait. */
void bgm_play_faded(const char* name, float fade_ms, float delay_ms);
const char* bgm_current(void); /* the track playing ("" = none) */
/* The Settings' volume changed: puts the music at the fade's share (1 when none) times the new Master x Music volume */
void bgm_refresh_volume(void);
/* The pack has the track `name` (audio/bgm/<name>). The project's own tracks (the JoJo themes, "custom/<id>") come from the builder's
 * extra-audio folder, which the user fills; a scene asks for one only after this says yes, and otherwise plays what it always did. */
bool bgm_has(const char* name);

/* The JoJo trainer of the battle on screen (his id, "jotaro"), or NULL for none. The app registers it once; with it, a battle against him plays
 * "custom/<id>" from the wave's start to its end (not the trainer class's encounter and battle music) when the pack has that track. Esidisi, Wamuu and
 * Kars, who only appear in the Pillar Men encounter, play "custom/pillar_men" unless they have a track of their own. The class's victory music stays. */
void bgm_set_foe_source(const char* (*foe_id)(const gc_run* run));

/* ---- the scenes (bgm.c): each is called where upstream starts or changes the music ---- */
/* TitlePhase.start: title, or winter_title from December to January 15. Call as the title screen comes up (at black). */
void bgm_on_title(void);
/* SelectStarterPhase.start: menu. Call as the starter select comes up (at black). */
void bgm_on_starter_select(void);
/* EncounterPhase / NextEncounterPhase / NewBiomeEncounterPhase.doEncounter: playBgm(undefined, true), the battle's own music or the
 * biome's. `coming`: the scene is about to fade out (the old music fades with it, only when the track changes); then, at black,
 * `on_wave` starts the new one. battle_type is the WAVE event's BattleType. */
void bgm_on_wave_coming(const gc_run* run, int wave, int biome, int battle_type);
void bgm_on_wave(const gc_run* run, int wave, int biome, int battle_type);
/* QuietFormChangePhase.end of the Classic final boss: playBgm() with the boss now Eternamax (the music was faded out before its first stage's
 * speech). The phase-two music if the pack has it. */
void bgm_on_final_boss_phase_two(const gc_run* run);
/* A trainer sent out its first Pokemon: Battle.started becomes true, the encounter music gives way to the battle music
 * (EncounterPhase's doSummon). Harmless when the battle is not a trainer's or the music is already the battle's. */
void bgm_on_foe_sent_out(const gc_run* run);
/* TrainerVictoryPhase.start: the beaten trainer's victory music (TrainerConfig.victoryBgm). The type comes from the event, not from the
 * run: a win on a wave with no reward screen (a gym leader, the Champion) is played after the next wave has started */
/* custom: the battle was a custom team's (a JoJo character's, the event's b). His own theme (custom/..., bgm_set_foe_source) keeps playing
 * through the win until the next wave's music; without one it is the replaced trainer class's victory music (lorenzo 2026-12-01; the rival's
 * is TrainerConfig's default one, so DIO Over Heaven without a track in the pack has the ordinary trainer victory) */
void bgm_on_trainer_defeated(int trainer_type, bool custom);
/* Football Playoffs: a match begins (the kickoff screen comes up) with an upbeat battle track, a different one each round; the title music
 * returns when the match is over (bgm_on_title). */
void bgm_on_football_match(unsigned seed, unsigned round);
/* A mystery encounter's visuals begin (withOnVisualsStart): Weird Dream, Delibirdy-y, Fun and Games and the Global Trade System start their own
 * track, 500 ms fade over the old one. Nothing for the other encounters. */
void bgm_on_mystery(int type);
/* (The Pillar Men encounter, which has no upstream track, plays "custom/pillar_men" when the pack has it.) */
/* The first stage of the Classic final boss falls: the music fades out over 2 s (run_screen.c), unless Uninterrupted Music holds it. */
void bgm_on_final_boss_stage_one_down(void);
/* The Settings' Uninterrupted Music changed during a run: the music the scene now allows takes over with a fade (BattleScene.setSetting). Once per frame. */
void bgm_settings_tick(void);
/* GameOverPhase.handleGameOver: the music fades out, over 10 s after a win and 5 s after a loss */
void bgm_on_run_end(bool clear);

#ifdef __cplusplus
}
#endif
#endif

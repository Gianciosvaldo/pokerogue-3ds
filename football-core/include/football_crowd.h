#ifndef FOOTBALL_CROWD_H
#define FOOTBALL_CROWD_H
#include <stdbool.h>
#include <stdint.h>
#include "football_live.h"
#include "football_sound.h"
/* The stadium's looping crowd: three beds (a murmur, a roar and clapping) whose levels follow one excitement value, as in lorenzo's own game
 * (tools/football-sfx/recipes/audio-crowd.js, his `Crowd` class). This is the C port of its model, run on the screen's own clock; the screen hands the
 * three levels to looping voices (ui_loop_*). It never touches the match: it reads it (football_crowd_situation) and the sounds the match earned
 * (football_crowd_hear), so a crowd cannot change a result.
 *
 * HIS, ported number for number (tests/crowd_test.c compares it with his own class tick by tick, tests/crowd_reference.txt): the excitement `ex`
 * that rises toward its target in 0.12 s and falls in 0.7 s, the target = base + drive + an impulse that decays, the three layers' level curves,
 * their 1 dB steps and how fast each follows a step (0.08 s up, 0.35 s down), the three slow breathing waves (0.113, 0.339 and 0.83 Hz), the fade-in (0.4 s).
 * MINE, because the code that tells his model what happens in the game was not sent: every number in football_crowd_situation and football_crowd_hear
 * (what raises the base and the drive, how big each moment's impulse is), the muffled level in the pause menu (his is a 520 Hz low-pass the DSP cannot
 * do here), the fade-out at the end of the match, the fixed starting phases of the breathing waves (his are random), and the headroom (the DSP has no limiter).
 * LEFT OUT: his pink-noise bed and brown-noise rumble layers, the roar's moving low-pass, the fan whistles and the DE-FENSE chant. */
enum { FB_CROWD_MURMUR, FB_CROWD_ROAR, FB_CROWD_CLAPS, FB_CROWD_LAYERS };
typedef struct {
    double ex;                        /* excitement, smoothed (0..1.7) */
    double base, drive, imp, imp_tau; /* the situation, the live play, the decaying impulse and its time constant (seconds) */
    double time;                      /* seconds the crowd has been running (the breathing) */
    double fade, fade_to, fade_tau;   /* the master level: in at the start, out at the end */
    double mute, mute_to;             /* the pause menu's muffling (1 = not) */
    int8_t step[FB_CROWD_LAYERS];     /* each layer's level in 1 dB steps (127: not set yet, -99: silent) */
    double want[FB_CROWD_LAYERS];     /* the linear gain that step asks for */
    double tau[FB_CROWD_LAYERS];      /* how fast the layer follows it (seconds) */
    double gain[FB_CROWD_LAYERS];     /* the layer's smoothed gain, in his scale */
    float volume[FB_CROWD_LAYERS];    /* what the looping voice is given: gain x breathing x fade x muffling x the 3DS level */
    bool stopping;
} FootballCrowd;
/* Starts a crowd at his starting point (ex 0.2, base 0.2), silent, fading in. */
void football_crowd_start(FootballCrowd *c);
/* His pump: a push to the excitement that fades with time constant `tau` seconds (capped at 1.6 in all). */
void football_crowd_pump(FootballCrowd *c,double amount,double tau);
/* Sets the situation (base) and the live drivers (drive) from the match, as it stands now. */
void football_crowd_situation(FootballCrowd *c,const FootballLive *m);
/* A sound the match earned: the big moments push the excitement. */
void football_crowd_hear(FootballCrowd *c,FootballSound sound);
/* Moves the crowd on by `seconds` (a frame; more than half a second counts as half a second, as in his model; zero, negative or not a number does nothing)
 * and works out the three volumes. */
void football_crowd_step(FootballCrowd *c,double seconds);
/* The pause menu: the stadium goes distant (on) and comes back (off). */
void football_crowd_muffle(FootballCrowd *c,bool on);
/* The end of the match: the crowd fades out, and football_crowd_done says when it is silent. */
void football_crowd_stop(FootballCrowd *c);
bool football_crowd_done(const FootballCrowd *c);
/* The layers' sounds in the pack ("se/football/crowd_murmur", ...). */
const char *football_crowd_key(unsigned layer);
#endif

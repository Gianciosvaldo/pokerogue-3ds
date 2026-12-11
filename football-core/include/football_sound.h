#ifndef FOOTBALL_SOUND_H
#define FOOTBALL_SOUND_H
#include "football_live.h"
/* The sounds of a live match. The engine stays silent and unchanged: a watcher looks at the match once per frame, compares it with
 * what it saw the frame before, and lists the sounds that frame earned (an impact for each new fx record, a snap, a throw or a kick,
 * a first down, a score, the end of a quarter, the final whistle). The screen plays the list. The watcher keeps its own state and
 * never writes to the match, so it cannot change a result, and the same match gives the same sounds at any frame rate.
 *
 * The human always plays HOME: a score, a turnover or a first down is told "for" the human when HOME gains by it. */
typedef enum {
    FB_SND_NONE,
    FB_SND_SNAP,
    /* The ball leaves a hand (a short, a middle and a long pass, told by its flight time) or a foot (a field goal or extra point, a punt, a kickoff). */
    FB_SND_THROW_SHORT,FB_SND_THROW,FB_SND_THROW_LONG,FB_SND_KICK,FB_SND_PUNT,FB_SND_KICKOFF,
    FB_SND_CATCH,FB_SND_INCOMPLETE,FB_SND_JUKE,FB_SND_DIVE,FB_SND_TACKLE,FB_SND_SACK,
    FB_SND_FUMBLE,FB_SND_INTERCEPTION,FB_SND_BLOCKED,FB_SND_MUFF,
    FB_SND_TOUCHDOWN_FOR,FB_SND_TOUCHDOWN_AGAINST,FB_SND_SCORE_FOR,FB_SND_SCORE_AGAINST,FB_SND_NO_GOOD,
    FB_SND_FIRST_DOWN,FB_SND_TURNOVER_GAIN,FB_SND_TURNOVER_LOSS,FB_SND_PERIOD_END,FB_SND_WIN,FB_SND_LOSS,
    /* The crowd's reactions (his sample bank's cheer, ooh and aww), told on top of the sound of the play that earned them: a small cheer, a big one
     * with a deeper cheer under it, an "oooh" and an "aww". */
    FB_SND_CROWD_CHEER,FB_SND_CROWD_CHEER_BIG,FB_SND_CROWD_CHEER_LOW,FB_SND_CROWD_OOH,FB_SND_CROWD_AWW,
    /* The football menus. The watcher never lists these; the screen asks for them by name. */
    FB_SND_UI_MOVE,FB_SND_UI_CHOOSE,FB_SND_UI_BACK,FB_SND_UI_ERROR,FB_SND_UI_LOCK,FB_SND_UI_PAUSE,FB_SND_UI_RESUME,
    FB_SND_COUNT
} FootballSound;
/* A frame is at most 100 ms of the match, so a handful of sounds is all it can hold. */
#define FB_SOUND_MAX 16
typedef struct {
    bool seen;                 /* a first look has been taken (football_sound_reset) */
    bool flying,ended;
    uint8_t phase,offense,quarter;
    uint32_t snaps;
    uint16_t score[2];
    uint8_t fx_kind[FB_FX_COUNT];uint32_t fx_step[FB_FX_COUNT];
    uint32_t react_at[3]; /* the match step + 1 of the crowd's last cheer, ooh and aww (0: none yet), so one moment is not answered twice */
} FootballSoundWatch;
/* Takes the first look without making a sound: call it when a match begins, or when the watcher starts looking at a match already going. */
void football_sound_reset(FootballSoundWatch *w,const FootballLive *m);
/* Compares the match with the last look, remembers it, and writes the sounds in the order they happened. Returns how many (0..FB_SOUND_MAX). */
unsigned football_sound_scan(FootballSoundWatch *w,const FootballLive *m,FootballSound out[FB_SOUND_MAX]);
/* The sound pack's key for a sound, NULL for FB_SND_NONE: lorenzo's own football sound when there is one ("se/football/tackle", rendered from his
 * recipes by tools/football-sfx into sd-builder/extra-audio/se/football/), else upstream's ("se/hit", "ui/select", ...). */
const char *football_sound_key(FootballSound sound);
/* How loud and at what pitch the pack's sound is played: a volume (0..1 of the recording, as the 3DS mixes it; the recipes' own levels are in their
 * files, so 1.0) and a playback rate picked between two bounds by r in [0,1) (the crowd is never the same twice: his bank varies each reaction by a few
 * percent). Sounds the table does not shape are 1.0 and 1.0. */
float football_sound_volume(FootballSound sound);
float football_sound_rate(FootballSound sound,float r);
/* What to play when the pack has no football sounds (an SD card built before they existed): the upstream sound this one replaced. NULL when
 * the sound has no own file (football_sound_key already is upstream's) or nothing played here before. */
const char *football_sound_fallback_key(FootballSound sound);
#endif

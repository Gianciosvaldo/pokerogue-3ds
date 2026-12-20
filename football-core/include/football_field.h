#ifndef FOOTBALL_FIELD_H
#define FOOTBALL_FIELD_H
#include <stdint.h>
/* The field's weather and terrain: lorenzo's own design (2026-12-19), see LIVE.md "Weather and terrain".
 * Nothing is in force at kickoff. A Pokemon whose ability can set one (Drizzle, Surge...) may do it once a game, from the playcall; the condition
 * then lasts the half it was set in, and either team can override the other's. */
typedef enum { FB_WEATHER_CLEAR,FB_WEATHER_SUN,FB_WEATHER_RAIN,FB_WEATHER_SAND,FB_WEATHER_SNOW,FB_WEATHER_WINDS,FB_WEATHER_COUNT } FootballWeather;
typedef enum { FB_TERRAIN_NONE,FB_TERRAIN_ELECTRIC,FB_TERRAIN_GRASSY,FB_TERRAIN_MISTY,FB_TERRAIN_PSYCHIC,FB_TERRAIN_COUNT } FootballTerrain;
/* What an ability does to the field: set a weather, set a terrain, or (Cloud Nine, Air Lock) clear the weather. */
typedef enum { FB_FIELD_SET_WEATHER,FB_FIELD_SET_TERRAIN,FB_FIELD_CLEAR_WEATHER } FootballFieldAction;
/* One thing a team can do this play: `member` of the side's 22 uses its ability (action, value = the weather or terrain). locked: Desolate Land,
 * Primordial Sea and Delta Stream, whose weather nothing overrides while the half lasts. `ability` is the one that does it: the member's own, or
 * (`passive` set) its passive when its own does nothing to the field. */
typedef struct { uint8_t member,action,value,locked,passive;uint16_t ability; } FootballFieldOption;
/* What happened at the last call, in the order the messages play before the snap: the fastest summoner first, the slowest (whose condition stays,
 * `stuck`) last, weather before terrain. */
#define FB_FIELD_NOTES 4
typedef struct { uint8_t side,member,action,value,stuck; } FootballFieldNote;
typedef struct {
    uint8_t weather,terrain,locked,half;  /* the conditions in force; half is 1 or 2 while one is, 0 when none */
    uint8_t weather_side,terrain_side;    /* the team that set each (FootballSide) */
    uint8_t pending[2];                   /* the member + 1 each team has picked for the coming play, 0 for none (not saved) */
    uint32_t used[2];                     /* bit per member: has used its ability this match */
    FootballFieldNote note[FB_FIELD_NOTES];uint8_t notes; /* not saved */
} FootballField;
#endif

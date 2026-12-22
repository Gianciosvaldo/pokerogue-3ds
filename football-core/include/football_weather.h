#ifndef FOOTBALL_WEATHER_H
#define FOOTBALL_WEATHER_H
#include "football_live.h"
/* Weather and terrain (see football_field.h and LIVE.md). This file is the activation rules; what a condition does to the players is below. */
const char *football_weather_name(unsigned weather);
const char *football_terrain_name(unsigned terrain);
/* What an ability does to the field. False for an ability that does nothing there. `out` gets action, value, locked and ability (member is the caller's). */
bool football_field_ability(unsigned ability,FootballFieldOption *out);
/* Works out each member's ability (and, for the home team, passive: the roster mon's, when it has it on) for the match: the home team's from its roster form and ability slot, the away team's drawn from the form's abilities
 * with a hash of `seed` (never the match's own random stream). Call after football_live_begin; a mega holder's is set with football_weather_set_ability. */
void football_weather_prepare(FootballLive *match,const FootballRoster *roster,uint32_t seed);
void football_weather_set_ability(FootballLive *match,unsigned side,unsigned member,unsigned ability);
/* The ability a form has in the roster's ability slot (0 the first, 1 the second, 2 the hidden one), as football_weather_prepare reads a member's. */
unsigned football_weather_slot_ability(unsigned species,unsigned form,unsigned slot);
/* The passive a form has (0 for none), whether or not a Pokemon has it on: football_weather_prepare reads a member's from the roster mon (pr_get_passive_ability) when it does. */
unsigned football_weather_form_passive(unsigned species,unsigned form);
/* What an ability brings to the field, for the draft's tags: FB_ROLE_SETS (a summoner: sets a weather or terrain), FB_ROLE_CLEARS (Cloud Nine, Air Lock), FB_ROLE_USES (does
 * something in a weather or terrain, as the effects below say) or FB_ROLE_NONE; phrase ("Sets Rain", "Faster in Rain") and tag ("Rain") are filled when given. */
enum { FB_ROLE_NONE,FB_ROLE_USES,FB_ROLE_CLEARS,FB_ROLE_SETS };
unsigned football_weather_ability_role(unsigned ability,char *phrase,size_t psize,char *tag,size_t tsize);
/* A member whose form changed (a mega): its types (-1 for none) and ability. */
void football_weather_set_form(FootballLive *match,unsigned side,unsigned member,int type1,int type2,unsigned ability);
/* The half of the match (1 or 2; overtime is the second) and the field once it has changed, called whenever a play lines up. */
unsigned football_weather_half(const FootballLive *match);
void football_weather_expire(FootballLive *match);
/* What `member` of `side` could do to the field: its ability if that sets or clears something, else its passive (an `out` with passive set). False for neither.
 * `out`'s member is not filled. Whether it has been used already is football_weather_options' business. */
bool football_weather_summoner(const FootballLive *match,unsigned side,unsigned member,FootballFieldOption *out);
/* What `side` could do at this playcall, in member order (at most 22): unused members whose ability (or passive) would change the field. */
unsigned football_weather_options(const FootballLive *match,unsigned side,FootballFieldOption out[22]);
/* The human's pick for the coming play: `member` among the options, or -1 to take it back. False when it is not one of them. */
bool football_weather_choose(FootballLive *match,unsigned side,int member);
/* The call: the CPU's pick (a team the CPU runs, the picks of nobody it can see), then both teams' picks resolve, the slowest summoner's condition
 * standing. Fills field.notes. Called by football_live_call / football_live_special. */
void football_weather_commit(FootballLive *match);

/* What a condition does (lorenzo's numbers, and mine where he left them to me: every number is in FootballWeatherTuning, and LIVE.md lists them).
 * A percent is of the attribute (like Film Study's), points are added to it afterwards, and every attribute stays between 1 and 99. Terrain only
 * touches grounded Pokemon: not Flying types, not Levitate. */
typedef struct {
    float speed_ability;                      /* % of spd for Swift Swim (rain), Chlorophyll (sun), Sand Rush (sand), Slush Rush (snow), Surge Surfer (electric terrain), and Steam Engine (rain and sun: the water and fire hits it answers to in the base game) */
    float heal_ability;                       /* % of tak and sta for Rain Dish and Dry Skin in rain, Ice Body in snow; Dry Skin loses it in sun */
    float sun_water_points,rain_fire_points;  /* points off each of the eight attributes */
    float sun_scatter;                        /* sun: extra error of a throw of deep_yards or more, in yards per yard thrown (not for a Fire QB) */
    float deep_yards;                         /* what counts as a deep or high-arc pass */
    float rain_fumble;                        /* per mille chance a tackle makes the carrier fumble in rain (8 without) */
    float rain_contested_drop;                /* points on the chance a contested catch is dropped in rain */
    float rain_fg_yards;                      /* rain: the field goal is kicked as if this many yards longer, and the range is this much shorter */
    float sand_penalty,sand_bonus;            /* sand: % off cth, tak and tha; % on the five physical attributes of Ground and Rock */
    float snow_ice,snow_others_speed;         /* snow: % on tak and sta of Ice types; % off spd of everybody else */
    float winds_flying_speed;                 /* strong winds: % of spd for Flying types */
    float winds_pass_scale,winds_pass_extra;  /* strong winds: a deep pass's error times (1 + scale) plus extra yards per yard thrown, either way round */
    float winds_punt_yards,winds_kick_points; /* strong winds: a punt's length swings by up to this many yards, a goal kick's chance by this many points */
    float grassy,electric_all,electric_type;  /* % of spd (and agi for electric) */
    float misty_points,misty_dragon,psychic;  /* misty: points on every attribute of Fairy types, % off every attribute of Dragons; psychic: % on cth and tha of Psychic types */
    float lightning_per_mille,paralysis,overcharge; /* rain: chance per play, the speed factors of the struck */
    float sand_ability;                       /* % of agi for Sand Veil (evasion) and of str for Sand Force (power) in a sandstorm; his choice 2026-12-22 */
    float best_ability;                       /* % of the highest of the eight attributes for Protosynthesis (harsh sunlight) and Quark Drive (Electric Terrain); his choice 2026-12-20 */
} FootballWeatherTuning;
extern FootballWeatherTuning football_weather_tuning; /* the defaults; only tests and tools change it */
/* `member` of `side` as the conditions in force would make it. Pure: the same field, types, ability and attributes give the same answer. */
void football_weather_attributes(const FootballLive *match,unsigned side,unsigned member,FootballAttributes *out);
/* The attributes a Pokemon of these types, ability and passive (0 for none) would have under a weather and a terrain, from its attributes without them: what the draft shows of a
 * species before it is picked. The same code as football_weather_attributes (a member of a match is one such Pokemon). */
void football_weather_preview(const FootballAttributes *base,int type1,int type2,unsigned ability,unsigned passive,unsigned weather,unsigned terrain,FootballAttributes *out);
/* Whether the conditions help (+1), hurt (-1) or leave (0) an actor of the lineup, by the sum of what they change in its attributes. */
int football_weather_actor_trend(const FootballLive *match,unsigned actor);
/* Formation: this snap's 22 actors get the changed attributes (before Film Study's). */
void football_weather_apply(FootballLive *match);
/* Lightning in rain: the roll at the snap, the strike during the play, and the speed factor of an actor (1 for the unstruck). */
void football_weather_snap(FootballLive *match);
void football_weather_step(FootballLive *match);
float football_weather_zap_scale(unsigned zap);
/* The error of a throw of `range` yards by `qb`, given the usual error. */
float football_weather_pass_error(const FootballLive *match,const FootballLiveActor *qb,float range,float error);
/* Per mille chance that a tackle of `carrier` makes him fumble; points added to the chance a contested catch by `receiver` is dropped. */
unsigned football_weather_fumble(const FootballLive *match,const FootballLiveActor *carrier);
unsigned football_weather_contested_drop(const FootballLive *match,const FootballLiveActor *receiver);
/* Yards a field goal by `kicker` counts as longer (and its range shorter) in rain; and what wind does to a kick: a goal kick's chance moves by
 * this many points either way, a punt's length by this many yards either way (both 0, and no random draw, without wind). */
float football_weather_fg_yards(const FootballLive *match,const FootballLiveActor *kicker);
float football_weather_goal_swing(FootballLive *match);
float football_weather_punt_swing(FootballLive *match);
#endif

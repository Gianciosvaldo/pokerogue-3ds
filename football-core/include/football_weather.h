#ifndef FOOTBALL_WEATHER_H
#define FOOTBALL_WEATHER_H
#include "football_live.h"
/* Weather and terrain (see football_field.h and LIVE.md). This file is the activation rules; what a condition does to the players is below. */
const char *football_weather_name(unsigned weather);
const char *football_terrain_name(unsigned terrain);
/* What an ability does to the field. False for an ability that does nothing there. `out` gets action, value, locked and ability (member is the caller's). */
bool football_field_ability(unsigned ability,FootballFieldOption *out);
/* Works out each member's ability for the match: the home team's from its roster form and ability slot, the away team's drawn from the form's abilities
 * with a hash of `seed` (never the match's own random stream). Call after football_live_begin; a mega holder's is set with football_weather_set_ability. */
void football_weather_prepare(FootballLive *match,const FootballRoster *roster,uint32_t seed);
void football_weather_set_ability(FootballLive *match,unsigned side,unsigned member,unsigned ability);
/* The half of the match (1 or 2; overtime is the second) and the field once it has changed, called whenever a play lines up. */
unsigned football_weather_half(const FootballLive *match);
void football_weather_expire(FootballLive *match);
/* What `side` could do at this playcall, in member order (at most 22): unused members whose ability would change the field. */
unsigned football_weather_options(const FootballLive *match,unsigned side,FootballFieldOption out[22]);
/* The human's pick for the coming play: `member` among the options, or -1 to take it back. False when it is not one of them. */
bool football_weather_choose(FootballLive *match,unsigned side,int member);
/* The call: the CPU's pick (a team the CPU runs, the picks of nobody it can see), then both teams' picks resolve, the slowest summoner's condition
 * standing. Fills field.notes. Called by football_live_call / football_live_special. */
void football_weather_commit(FootballLive *match);
#endif

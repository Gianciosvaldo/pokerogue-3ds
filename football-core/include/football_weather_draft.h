#ifndef FOOTBALL_WEATHER_DRAFT_H
#define FOOTBALL_WEATHER_DRAFT_H
#include "football_weather.h"
#include "football_roster.h"
/* The draft's side of weather and terrain (lorenzo 2026-12-19: "show if a Pokemon, or a future evolution, can set weather or carries a weather-related ability", and
 * the ability is picked in the draft): which abilities the profile lets a species be drafted with, and what each brings to the field, for it and for what it evolves into.
 * An evolution keeps the ability SLOT of the one it evolves from (the first, the second or the hidden one), so Wingull's second ability becomes Pelipper's second, Drizzle. */

/* The abilities the profile lets `species` be drafted with: the slot (0..2) and ability of each, an ability only once (its first slot). Returns how many (0 for a
 * species that cannot be drafted). */
unsigned football_draft_abilities(const gc_system *profile,unsigned species,uint8_t slots[3],uint16_t abilities[3]);
/* What drafting `species` with the ability in `slot` brings: `now` the role (FB_ROLE_*) of that ability and `later` the best role that a form it evolves into
 * (at any depth) has in the same slot, with that ability and the species it is found in; all 0 for nothing. With `passive` (the profile has the species' passive
 * on) the passive counts too, by the same rules as in the match: a Pokemon offers its ability when that is the better role, else its passive; now_passive and
 * later_passive say that the ability named is the passive. */
typedef struct { uint8_t now,later,now_passive,later_passive;uint16_t now_ability,later_ability,later_species; } FootballWeatherNote;
void football_weather_draft_note(unsigned species,unsigned slot,bool passive,FootballWeatherNote *out);
/* The best of football_weather_draft_note over the abilities the profile allows (and its passive when the profile has it on): for the list's tag. */
void football_weather_draft_summary(const gc_system *profile,unsigned species,FootballWeatherNote *out);
#endif

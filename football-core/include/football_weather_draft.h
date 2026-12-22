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
/* What the conditions do to a Pokemon's attributes (lorenzo 2026-12-21: "the typing-boosted stats aren't shown"): for each weather and terrain that changes at least one of them, the change
 * in each attribute (in the order spd, agi, str, tak, sta, thp, tha, cth) from its own, for a Pokemon of these types with this ability and passive (0 for none). `kind` is 1 for a weather
 * (`value` a FootballWeather), 2 for a terrain (a FootballTerrain). Worked out by football_weather_preview, the code the match uses, so the draft says what the match does. Returns how
 * many conditions change something (at most FB_DRAFT_EFFECT_MAX, in the order sun, rain, sand, snow, winds, then the terrains). */
enum { FB_DRAFT_EFFECT_MAX=FB_WEATHER_COUNT-1+FB_TERRAIN_COUNT-1 };
typedef struct { uint8_t kind,value;int8_t delta[8]; } FootballDraftEffect;
unsigned football_weather_draft_effects(const FootballAttributes *base,int type1,int type2,unsigned ability,unsigned passive,FootballDraftEffect out[FB_DRAFT_EFFECT_MAX]);
/* The name of the condition an effect is of ("Rain", "Electric Terrain"). */
const char *football_weather_draft_effect_name(const FootballDraftEffect *effect);
/* An effect told in short pieces for a line of the screen, each with the sign it is drawn in (+1 a gain, -1 a loss): "SPD +5", and when several attributes move the same way "All -5"
 * (all eight), "Physical +4 to +9" (speed, agility, strength, tackling and stamina, all changed the same way; the range is from the smallest change to the biggest) before whatever else
 * changed ("THA +18"). An attribute that stands out of the physical five by three points or more comes first on its own ("SPD +23, Other physical +7 to +9": Sand Rush on a Ground
 * type), and when all eight changed and five or more by the same amount, the odd ones come alone and the rest as "Others -5" ("SPD +7, Others -5": Steam Engine on a Fire type in
 * rain). Returns how many pieces (at most 8). */
typedef struct { char text[24];int8_t sign; } FootballDraftDelta;
unsigned football_weather_draft_deltas(const FootballDraftEffect *effect,FootballDraftDelta out[8]);
#endif

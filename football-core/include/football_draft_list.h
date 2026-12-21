#ifndef FOOTBALL_DRAFT_LIST_H
#define FOOTBALL_DRAFT_LIST_H
#include <stdbool.h>
#include <stdint.h>
#include "football_stats.h"
/* The draft's list of species with a filter and a sort (lorenzo 2026-12-21: "no way to quickly access a pokemon, sort them out, or select only some, you are forced to
 * scroll through 1000 of them"). The filter is the Pokedex's and starter select's (generation, type, rarity) plus what a draft is about: the position a species is best
 * at, what it does to the weather, whether it is already picked, whether it fits the points left. Plain data: the screen builds one entry per species once, and every change
 * of the filter or the sort asks football_draft_apply for the list again. */
typedef enum {
    FB_DRAFT_SORT_NUMBER,FB_DRAFT_SORT_COST,FB_DRAFT_SORT_NAME,
    FB_DRAFT_SORT_SPD,FB_DRAFT_SORT_AGI,FB_DRAFT_SORT_STR,FB_DRAFT_SORT_TAK,FB_DRAFT_SORT_STA,FB_DRAFT_SORT_THP,FB_DRAFT_SORT_THA,FB_DRAFT_SORT_CTH,
    FB_DRAFT_SORT_COUNT
} FootballDraftSort;
/* A species' weather role for the filter: does nothing, uses a condition, or sets / clears one (football_weather_ability_role, the best of now and what it evolves into). */
typedef enum { FB_DRAFT_WEATHER_ANY,FB_DRAFT_WEATHER_SETS,FB_DRAFT_WEATHER_USES,FB_DRAFT_WEATHER_EITHER } FootballDraftWeather;
typedef enum { FB_DRAFT_PICKED_SHOW,FB_DRAFT_PICKED_HIDE } FootballDraftPicked;
typedef struct {
    uint16_t species;
    const char *name;
    float cost;
    uint8_t position,generation,rarity; /* FootballPosition; 1..9; the species' rarity (0 ordinary, 1 sub-legendary, 2 legendary, 4 mythical) */
    int8_t type1,type2;
    uint8_t role;                       /* 0 nothing, 1 uses, 2 sets or clears: the best of what the species and what it evolves into bring (set by the screen when it is known) */
    FootballAttributes attributes;
} FootballDraftEntry;
#define FB_DRAFT_POSITIONS_ALL 0x3fu
#define FB_DRAFT_TYPES_ALL 0x3ffffu
#define FB_DRAFT_GENERATIONS_ALL 0x1ffu
#define FB_DRAFT_RARITY_ALL 15u /* bit 1 ordinary, 2 sub-legendary, 4 legendary, 8 mythical */
typedef struct {
    uint8_t positions;      /* bit per FootballPosition */
    uint32_t types;         /* bit per type: a species fits when either of its types is on */
    uint16_t generations;   /* bit g-1 */
    uint8_t rarity,weather,picked,affordable; /* rarity bits; FootballDraftWeather; FootballDraftPicked; 1 = only what the points left pay for */
    uint8_t sort,descending;
} FootballDraftFilter;
void football_draft_filter_reset(FootballDraftFilter *f);
/* How many of the filter's columns differ from the default, for the "Filter (3)" button. The sort is not a filter (it has its own button, and a list in another order is no shorter). */
unsigned football_draft_filter_active(const FootballDraftFilter *f);
const char *football_draft_sort_name(unsigned sort);
const char *football_draft_weather_name(unsigned weather);
/* Whether one entry passes the filter (the sort is not a filter). `picked`: it is already in the team. `left`: the points left to spend. */
bool football_draft_fits(const FootballDraftEntry *e,const FootballDraftFilter *f,bool picked,double left);
/* The indices of the entries that pass, in the sort's order (the species' number on a tie), into out (room for n). Returns how many. picked[i] is nonzero for a picked entry (may be NULL). */
unsigned football_draft_apply(const FootballDraftEntry *all,unsigned n,const FootballDraftFilter *f,const uint8_t *picked,double left,uint16_t *out);
#endif

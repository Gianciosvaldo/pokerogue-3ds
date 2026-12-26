#ifndef FOOTBALL_MVP_H
#define FOOTBALL_MVP_H
#include <stdbool.h>
#include "football_live.h"
#include "football_rating.h"
#include "rr.h"
/* The two grade pages at the end of a match, Offense and Defense (lorenzo 2026-12-26: "an mvp in offense and defense screen at the end of the game, with stat lines for every
 * player on your team and ratings from F to S"). The top screen lists the eleven Pokemon of the unit in a striped table (position, name, the figures of his match, grade);
 * the bottom screen is the card of the one under the cursor (it starts on the MVP): his picture on a platform, his grade and what it means, his figures. The grades are
 * football_rating.h's. Drawing only, with the little state the two pages need; football_live_screen.c decides when they show. Physical pixels, as football_menu.h. */
enum { MVP_ROWS=11,MVP_UNITS=2 };
typedef struct {
    FootballRatingRow rows[MVP_UNITS][MVP_ROWS];   /* the home team's offense (0) and defense (1), in slot order */
    unsigned best[MVP_UNITS];                      /* the row of each unit's MVP */
    char name[MVP_UNITS][MVP_ROWS][24];            /* the Pokemon's name in each row */
    char figures[MVP_UNITS][MVP_ROWS][64];         /* the figures of its match, as football_rating_summary tells them */
    unsigned unit,cursor;                          /* the page shown (0 offense, 1 defense) and the row on the cursor */
    unsigned score[2],round;                       /* the final score (home, away) and the round, for the background */
} FootballMvp;
/* Reads both units from a finished match. name(member) gives the name of the home team's member (NULL for none). The page is the offense, the cursor on its MVP. */
void football_mvp_fill(FootballMvp *v,const FootballLive *match,unsigned round,const char *(*name)(unsigned member));
/* The cursor one row down (+1) or up (-1), wrapping. */
void football_mvp_move(FootballMvp *v,int delta);
/* The page for a unit (0 offense, 1 defense; anything else is taken modulo 2), the cursor on its MVP. */
void football_mvp_unit(FootballMvp *v,unsigned unit);
/* The row on the cursor, and the roster member in it. */
const FootballRatingRow *football_mvp_row(const FootballMvp *v);
/* The top screen: the table. */
void football_mvp_draw_top(const FootballMvp *v);
/* The bottom screen: the card of the player on the cursor, with `front` as his picture (NULL draws the platform alone). The main button reads "A: defense" on the
 * offense page and "A: continue" on the defense page. */
void football_mvp_draw_bottom(const FootballMvp *v,const rr_frame *front);
/* What a touch on the bottom screen lands on. */
typedef enum { MVP_HIT_NONE=0,MVP_HIT_PREVIOUS,MVP_HIT_NEXT,MVP_HIT_BACK,MVP_HIT_MAIN } FootballMvpHit;
FootballMvpHit football_mvp_hit(float x,float y);
#endif

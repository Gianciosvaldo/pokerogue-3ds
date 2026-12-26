#ifndef FOOTBALL_HALF_H
#define FOOTBALL_HALF_H
#include "football_live.h"
/* The halftime card (lorenzo 2026-12-26: "a screen that notifies the coming of halftime, and you being able to switch positions for the next half"). While the match waits at the
 * half (football_live_halftime_waiting) the top screen says so and sums up the first half of the human's team, and the bottom screen offers the two ways on: change who plays each
 * position (the lineup screen, football_live_screen.c) or start the second half. Drawing only, with the little state the card needs. Physical pixels, as football_menu.h. */
enum { HALF_ROWS=6 };
typedef struct {
    unsigned round,score[2];             /* the round (the background) and the score at the half (home, away) */
    unsigned kicker;                     /* who kicks off the second half: FB_HOME or FB_AWAY */
    unsigned cursor;                     /* the button on the cursor: 0 change positions, 1 the second half */
    char label[HALF_ROWS][16],value[HALF_ROWS][48]; /* the first half of the human's team: passing, rushing, receiving, defense, kicking, giveaways */
} FootballHalf;
/* Reads the first half from a match that waits at the half: the cursor on the second half's button (the lineup is changed only when asked for). */
void football_half_fill(FootballHalf *h,const FootballLive *match,unsigned round);
/* The other button. */
void football_half_move(FootballHalf *h);
/* The top screen: the banner and the first half. The bottom screen: the two buttons. */
void football_half_draw_top(const FootballHalf *h);
void football_half_draw_bottom(const FootballHalf *h);
/* What a touch on the bottom screen lands on. */
typedef enum { HALF_HIT_NONE=0,HALF_HIT_CHANGE,HALF_HIT_CONTINUE } FootballHalfHit;
FootballHalfHit football_half_hit(float x,float y);
#endif

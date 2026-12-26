#ifndef FOOTBALL_RATING_H
#define FOOTBALL_RATING_H
#include "football_live.h"
#include <stddef.h>
/* The end-of-match grades (lorenzo 2026-12-26: "an mvp in offense and defense ... with stat lines for every player on your team and ratings from F to S").
 * He did not say how a grade is worked out, so this is my own formula, for the screen only: nothing in the match reads it. It is meant to be changed, so
 * every number is in football_rating.c in one place, and a grade means one thing for every position:
 *   1. a line is worth points (a pass yard, a tackle, a block won ...), in tenths of a point;
 *   2. the points are ranked against what Pokemon of the same position group got in matches the CPU played against itself (a table measured by
 *      tests/rating_calibrate.c), which gives the standing: where in that crowd this match falls, 0 (the worst) to 1000 (the best), in tenths of a percent;
 *   3. the standing gives the grade: S is about the best 5% of matches at that position, A the next 10%, B the next 20%, C the middle 30%, D the next 20%,
 *      E the next 10% and F the worst 5%.
 * So a grade says where a match falls among the matches of that position, and a lineman's C is as common as a quarterback's C; the MVP of a unit is the Pokemon
 * with the highest standing. */
typedef enum { FB_GRADE_F,FB_GRADE_E,FB_GRADE_D,FB_GRADE_C,FB_GRADE_B,FB_GRADE_A,FB_GRADE_S,FB_GRADE_COUNT } FootballGrade;
typedef enum { FB_UNIT_OFFENSE,FB_UNIT_DEFENSE } FootballUnit;
/* The positions of the 22 slots (football_slot_names): the quarterback (who also kicks and punts in this engine), the running back, the four receivers and tight
 * ends, the five linemen; the four defensive linemen, three linebackers, two corners and two safeties. */
typedef enum { FB_GROUP_QB,FB_GROUP_RB,FB_GROUP_RECEIVER,FB_GROUP_OL,FB_GROUP_DL,FB_GROUP_LB,FB_GROUP_CB,FB_GROUP_S,FB_GROUP_COUNT } FootballGroup;
FootballGroup football_rating_group(unsigned slot);
/* What a line is worth, in tenths of a point (a stat line of one match; yards and counts are the line's own). */
int football_rating_points(const FootballLine *line);
/* Where in the usual matches of its group those points fall: 0 (the worst) to 1000 (the best); a match the table has seen many times over, like doing nothing, is
 * in the middle of that stretch. */
int football_rating_standing(FootballGroup group,int points);
/* The same for any table of 21 points (the value at 0%, 5% ... 100% of the matches, never going down): 0 below the first, 1000 above the last, the stretch's
 * middle for points the table repeats, else the straight line between its two neighbours. */
int football_rating_place(const int16_t quantiles[21],int points);
FootballGrade football_rating_grade(int standing);
const char *football_grade_letter(FootballGrade grade);
/* One player of a unit: his slot (0..10 offense, 11..21 defense), his roster member, group, points, standing and grade. */
typedef struct { uint8_t slot,member,group,grade;int16_t points,standing; } FootballRatingRow;
/* The 11 players of a side's offense or defense, as the lineup has them now, in slot order; *best is the row of the MVP (the highest standing: a tie goes to the
 * most touchdowns, then the lower slot). Returns 11, or 0 for a bad argument. A Pokemon moved to the other unit at the half has one line, and it counts with the slot he ends in. */
unsigned football_rating_unit(const FootballLive *match,FootballSide side,FootballUnit unit,FootballRatingRow rows[11],unsigned *best);
/* The few figures that tell a position's match, as many as fit in `capacity` bytes (including the end): "12/18 214y 2TD 1INT", "31-9 blocks", "6 tkl 2 sck". */
void football_rating_summary(const FootballLine *line,FootballGroup group,char *out,size_t capacity);
#endif

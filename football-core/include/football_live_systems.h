#ifndef FOOTBALL_LIVE_SYSTEMS_H
#define FOOTBALL_LIVE_SYSTEMS_H
#include "football_live.h"
#define FB_BODY_RADIUS .65f
#define FB_BODY_DIAMETER (2*FB_BODY_RADIUS)
#define FB_NO_ACTOR 255
/* CPU decisions inside a play (football_live_ai.c). */
#define FB_AI_HOLD -1
#define FB_AI_THROW_AWAY 5
#define FB_AI_SCRAMBLE 6
uint32_t football_live_random(FootballLive *match);
/* A handoff that has not happened after this long happens anyway. */
#define FB_LIVE_HANDOFF_MAX 1.1f
/* Where the QB hands the ball over on this run (football_live.c). */
void football_live_mesh_point(const FootballLive *match,float *x,float *y);
/* Goal-line squeeze for the defense (football_live_defense.c): how far past the goal line the deep players and the others may stand, and the
 * distance from the line of scrimmage to the goal line the offense attacks. */
#define FB_LIVE_DEEP_BEHIND 2.5f
#define FB_LIVE_SHALLOW_BEHIND 1.f
/* Where the corners of Cover 4 and Zone Blitz start, yards off the ball (they drop to the deep third or quarter unless a receiver stays short). */
#define FB_LIVE_SQUAT_START 12.f
float football_live_goal_room(const FootballLive *match);
/* The same for a named runner: the screen asks before the snap, while hand_to is still empty (football_live_physics.c). */
void football_live_mesh_point_for(const FootballLive *match,unsigned runner,float *x,float *y);
/* The route lines drawn before the snap: the called path of the eligible player of this rank (1 RB, 2/3/4 WR1/2/3, 5 TE) as up to `max`
 * field points, the first being his own spot, and whether he stops at the last (see the definition). 0 when he has none. */
unsigned football_live_route_line(const FootballLive *match,unsigned rank,float *x,float *y,unsigned max,bool *settles);
/* The point `look` yards further along the called run's path than the runner is now (he is `depth` yards past the line and `lat` yards
 * to the run_side of the middle of the field), in field coordinates (football_live_ai.c). */
bool football_live_run_path(const FootballLive *match,float depth,float lat,float look,float *x,float *y);
/* Play action: for this long after the snap the back meshes with the QB and the second level steps up. HB Screen: the line lets the
 * rush come, then three linemen release to a wall ahead of the back. */
#define FB_LIVE_FAKE .8f
#define FB_LIVE_SCREEN_RELEASE .5f
bool football_live_fake_active(const FootballLive *match);
void football_live_fake_point(const FootballLive *match,float *x,float *y);
bool football_live_screen_wall(const FootballLive *match,unsigned rank,float *x,float *y);
/* Film Study (football_live_film.c). note: a scrimmage call was made with the defense already chosen (counts is false for the try's
 * two-point play); it sets film_stacks for the snap and tallies the call. apply: the stacks make the eleven defenders (actors from
 * defense_base) better for this snap, called by the formation. */
void football_live_film_note(FootballLive *match,FootballPlayId play,bool counts);
void football_live_film_apply(FootballLive *match,unsigned defense_base);
/* Shared movement step for a player's intended direction (-1..1 per axis). */
void football_live_move(FootballLiveActor *actor,float x,float y,bool sprint);
/* Kick plays (football_live_special.c): formation, one fixed step, and the end of the dead ball. */
void football_live_special_arrange(FootballLive *match);
void football_live_special_step(FootballLive *match,FootballLiveInput input);
/* Credit the actor (0..21) with a play: tallies it for the match and lists it for the dead ball. */
void football_live_credit(FootballLive *match,unsigned actor,FootballCreditKind kind);
/* The stat line of the member who is `actor` (0..21) now, or NULL for nobody. fb_count adds to a counter (stopping at its
 * ceiling) and fb_yards to a yard total. */
static inline FootballLine *football_live_line(FootballLive *match,unsigned actor)
{
    if(!match || actor>=22)return NULL;
    const unsigned member=match->actors[actor].roster;
    return member<22?&match->lines[actor<11?FB_HOME:FB_AWAY][member]:NULL;
}
static inline void fb_count(uint16_t *field){if(field && *field<UINT16_MAX)++*field;}
static inline void fb_yards(int16_t *field,int yards){if(!field)return;int v=*field+yards;*field=(int16_t)(v<INT16_MIN?INT16_MIN:v>INT16_MAX?INT16_MAX:v);}
#define FB_LINE_COUNT(m,actor,field) do{FootballLine *line_=football_live_line((m),(actor));if(line_)fb_count(&line_->field);}while(0)
#define FB_LINE_YARDS(m,actor,field,n) do{FootballLine *line_=football_live_line((m),(actor));if(line_)fb_yards(&line_->field,(n));}while(0)
/* Records a moment for the screen: where `actor` is now, or the ball for an interception. The oldest is overwritten. */
void football_live_fx(FootballLive *match,FootballFxKind kind,unsigned actor,unsigned other,int side);
/* The ball is dead and the rules ran: decide whether a try or a kickoff follows (football_live.c). */
void football_live_after_play(FootballLive *match);
/* The try after a touchdown ended (a kick or a play): rules, banner, then the kickoff. */
void football_live_conversion_done(FootballLive *match,unsigned points,FootballLiveEvent event);
/* A return ended (tackle, sideline, goal line, fumble): rules, banner and dead ball. */
void football_live_special_finish(FootballLive *match,FootballResultKind kind,float x);
/* A carrier's steering: the scripted lane of a run play, then reading the defenders. */
void football_live_ai_carrier(const FootballLive *match,unsigned actor,float *x,float *y);
/* The QB's read: FB_AI_HOLD, a receiver 0..4, FB_AI_THROW_AWAY or FB_AI_SCRAMBLE. */
int football_live_ai_qb(FootballLive *match);
/* A receiver's nudge away from the closest defender, in field axes. */
float football_live_ai_separation(const FootballLive *match,unsigned actor);
/* Follow a receiver's route by field progress and steer around coverage bodies. */
void football_live_ai_receiver(FootballLive *match,unsigned actor,float *x,float *y);
FootballDefenseId football_live_ai_defense(FootballLive *match);
/* Snap-local state only: rebuilt at formation setup, not serialized. */
void football_live_defense_setup(FootballLive *match);
void football_live_defense_intent(FootballLive *match,unsigned actor,float *x,float *y);
bool football_live_is_blocker(const FootballLive *match,unsigned actor);
unsigned football_live_block_target(const FootballLive *match,unsigned blocker);
void football_live_physics(FootballLive *match);
void football_live_update_facing(FootballLive *match);
bool football_live_faces_left(const FootballLive *match,unsigned actor);
#endif

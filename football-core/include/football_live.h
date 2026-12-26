#ifndef FOOTBALL_LIVE_H
#define FOOTBALL_LIVE_H
#include "football_roster.h"
#include "football_rules.h"
#include "football_playbook.h"
#include "football_defense.h"
#include "football_opponent.h"
#include "football_field.h"
#define FB_LIVE_ACTORS 22
#define FB_LIVE_STEP (1.0f/60.0f)
typedef enum { FB_LIVE_CALL,FB_LIVE_SET,FB_LIVE_PLAY,FB_LIVE_DEAD,FB_LIVE_END } FootballLivePhase;
/* A kick played in place of a scrimmage play, and where in its flight it is. The return stage hands the ball
 * to the receiving team: rules.offense flips to it, so carrier, blockers and pursuit work as on any run.
 * The kickoff is never chosen from a playcall: it starts the drive that follows a score or the half. */
typedef enum { FB_SPECIAL_NONE,FB_SPECIAL_PUNT,FB_SPECIAL_FIELD_GOAL,FB_SPECIAL_EXTRA_POINT,FB_SPECIAL_KICKOFF } FootballSpecial;
typedef enum { FB_STAGE_SNAP,FB_STAGE_FLIGHT,FB_STAGE_ROLL,FB_STAGE_RETURN } FootballKickStage;
/* What just happened, for the banner the screen shows during the dead ball. */
typedef enum {
    FB_EVENT_NONE,FB_EVENT_TOUCHDOWN,FB_EVENT_INTERCEPTION,FB_EVENT_SACK,FB_EVENT_FUMBLE,FB_EVENT_SAFETY,
    FB_EVENT_PUNT,FB_EVENT_FAIR_CATCH,FB_EVENT_TOUCHBACK,FB_EVENT_OUT_OF_BOUNDS,FB_EVENT_MUFF,FB_EVENT_BLOCKED,
    FB_EVENT_FIELD_GOAL,FB_EVENT_FIELD_GOAL_MISSED,FB_EVENT_EXTRA_POINT,FB_EVENT_EXTRA_POINT_MISSED,
    FB_EVENT_TWO_POINT,FB_EVENT_TWO_POINT_FAILED,FB_EVENT_KICKOFF
} FootballLiveEvent;
/* What the dead ball leads to: the try after a touchdown, or a kickoff (after a score, a safety or at the half). */
typedef enum { FB_AFTER_NONE,FB_AFTER_CONVERSION,FB_AFTER_KICKOFF } FootballLiveAfter;
/* Plays that name one player on the field: the engine tallies them per team member (stats) and lists the ones of the
 * dead ball in credits, for the career to turn into species candy. */
typedef enum { FB_CREDIT_NONE,FB_CREDIT_INTERCEPTION,FB_CREDIT_SACK,FB_CREDIT_TOUCHDOWN } FootballCreditKind;
typedef struct { uint8_t side,member,kind; } FootballCredit;
/* Species candy points for the human team's Pokemon: every one of the 22 gets FB_CANDY_PLAYED at the end of a match (and
 * FB_CANDY_WIN more for a win); the player who makes the play gets the rest, when the ball is dead. A point is not a candy: it
 * adds FB_CANDY_FRIENDSHIP_PER_POINT to the species' candy bar, which is as long as its friendship cap in the classic game
 * (25 for a cost 1 starter, 600 for a cost 10), so a touchdown is several candies to a common Pokemon and half of one to a
 * legendary. */
enum { FB_CANDY_PLAYED=1,FB_CANDY_WIN=1,FB_CANDY_SACK=2,FB_CANDY_INTERCEPTION=4,FB_CANDY_TOUCHDOWN=5,FB_CANDY_FRIENDSHIP_PER_POINT=45 };
static inline unsigned football_credit_candy(unsigned kind)
{
    return kind==FB_CREDIT_INTERCEPTION?FB_CANDY_INTERCEPTION:kind==FB_CREDIT_SACK?FB_CANDY_SACK:kind==FB_CREDIT_TOUCHDOWN?FB_CANDY_TOUCHDOWN:0;
}
/* What one player did in the match, for the stat lines of the result screen (lorenzo 2026-12-26: "stat lines for every player on your team"). lines[side][member]
 * is the member's own, whatever slot he plays (a lineup change at the half moves the member and his line stays with him). The engine only counts: it draws no
 * random number and no play reads them. The two-point try counts like any play except that its yards and its touchdown are not counted (it is not a touchdown). Yards are the play's, from the line of scrimmage (gross, as the rules see them).
 *   passing: pass_att are throws (a throw away too), pass_cmp catches, pass_yds the yards of those plays, pass_td/pass_int, sacked the times he was brought down
 *            behind the line before the throw; the same plays are the catcher's catches/rec_yds/rec_td;
 *   rushing: carries (a QB scramble too), rush_yds, rush_td; fumbles are the ball carrier's fumbles, forced_fumbles the hits that caused them;
 *   defense: tackles (a sack is a tackle), tackles_loss the ones behind the line, sacks, ints, pass_defended (the defender nearest an incomplete pass), def_td (a pick or a
 *            fumble run back);
 *   kicking: fg_att/fg_made, xp_att/xp_made (a blocked kick is an attempt), punts and punt_yds (gross); returns: returns, ret_yds, ret_td of kickoffs and punts;
 *   duels: every time a blocker and a rusher engage, one wins (the edge of that contest, the one that sets how long it holds) and one loses: blocks_won/blocks_lost are the
 *          blocker's, rushes_won/rushes_lost the rusher's (a Pokemon who plays both sides of the ball at the half has both). */
#define FB_LINE_COUNT_FIELDS(X) X(pass_att) X(pass_cmp) X(pass_td) X(pass_int) X(sacked) X(carries) X(rush_td) X(catches) X(rec_td) X(fumbles) X(forced_fumbles) \
    X(tackles) X(tackles_loss) X(sacks) X(ints) X(pass_defended) X(def_td) X(fg_att) X(fg_made) X(xp_att) X(xp_made) X(punts) X(returns) X(ret_td) X(blocks_won) X(blocks_lost) X(rushes_won) X(rushes_lost)
#define FB_LINE_YARD_FIELDS(X) X(pass_yds) X(rush_yds) X(rec_yds) X(punt_yds) X(ret_yds)
/* The fields, once: the counts are uint16_t (they stop at 65535), the yards int16_t. The checkpoint and the tests walk them with these two lists. */
#define FB_LINE_DECLARE_COUNT(f) uint16_t f;
#define FB_LINE_DECLARE_YARDS(f) int16_t f;
typedef struct { FB_LINE_COUNT_FIELDS(FB_LINE_DECLARE_COUNT) FB_LINE_YARD_FIELDS(FB_LINE_DECLARE_YARDS) } FootballLine;
/* Moments the screen dresses up with motion. Not serialized (a checkpoint is always taken at a call) and cleared when the
 * next play lines up. Each is stamped with `steps`, so an animation follows the match clock and never the frame time. */
typedef enum {
    FB_FX_NONE,FB_FX_JUKE,FB_FX_DIVE,FB_FX_TACKLE,FB_FX_SACK,FB_FX_INTERCEPTION,FB_FX_FUMBLE,FB_FX_CATCH,FB_FX_TOUCHDOWN,FB_FX_INCOMPLETE
} FootballFxKind;
#define FB_FX_COUNT 8
/* A dive lies on the turf this long (launch, lie flat, get up: the pose in game/source/football_live_fx.c). A press of A while it lasts is the same dive, not a new moment: ten presses
 * in a second used to stack ten poses on the one player (the sprite flew off and spun) and fill the ring of eight, pushing out the tackle or the touchdown (lorenzo 2026-12-22). */
#define FB_FX_DIVE_SECONDS 1.4f
/* actor made it happen (for an incomplete pass the receiver it was meant for), other is who it happened to (22 for nobody; for an incomplete pass
 * the defender who got a hand on it), x,y of an incomplete pass is where the ball came down, side is the direction it points (-1 or +1: the run
 * of the play along the field for a tackle, a dive or a touchdown; the cut for a juke); x, y are where. */
typedef struct { uint8_t kind,actor,other;int8_t side;uint32_t step;float x,y; } FootballFx;
/* The dead ball waits this long before the next playcall: a touchdown is celebrated, a turnover or a sack is let sink in. */
#define FB_LIVE_HOLD_TOUCHDOWN 2.4f
#define FB_LIVE_HOLD_TURNOVER 1.4f
/* FB_LIVE_UNDO: before the snap, take the called play back to the playcall (football_live_undo). */
enum { FB_LIVE_ACTION=1,FB_LIVE_JUKE=2,FB_LIVE_SWITCH=4,FB_LIVE_UNDO=8,FB_LIVE_SWITCH_BACK=16 };
typedef struct { float x,y;unsigned pressed;int receiver; } FootballLiveInput;
/* route_* is snap-local release state: route_peer is defender + 1, or 0.
 * Formation setup clears it; checkpoints rebuild actors rather than storing it. */
typedef struct { FootballAttributes attributes;float x,y,vx,vy,stun,contact,block_time,block_cooldown,block_edge,route_y;
    uint8_t roster,block_peer,route_peer;int8_t route_side,facing;bool home;
    uint8_t zap; /* a lightning strike this play: 0 none, 1 paralysis (speed halved), 2 overcharge (speed up); see football_weather.h */ } FootballLiveActor;
/* Film Study (lorenzo 2026-12-18, "Defensive Adaptation"): each drive remembers what the team with the ball has called. Call a category
 * (Run or Pass, the playbook's own types) a third time and the other team's eleven have seen it: for that snap their speed, agility, tackling
 * and hands are FB_FILM_BONUS_PERCENT higher per stack, the third call of the drive being one stack, the fourth two, the fifth and later three
 * (FB_FILM_STACK_MAX). It works the same both ways: the Kanto trainer's defense reads the human's offense, and the human's defense reads the
 * trainer's. Kicks and the two-point play are not tallied. The tally belongs to one drive: it starts again when the ball changes hands, after
 * any kick, and at the half. The defense's calls are kept too (Man, Zone, Blitz) so the screen can show the trainer's lean; they give no bonus.
 * Not serialized: a checkpoint is taken at a call, and a drive resumed from a save starts clean. */
#define FB_FILM_PIPS 8
#define FB_FILM_STACK_MAX 3
#define FB_FILM_BONUS_PERCENT 8
/* The call a pip stands for: offense 0 Run, 1 Pass; defense 0 Man (and Cover 1), 1 Zone (Cover 2/3/4), 2 Blitz (and Cover 0). */
enum { FB_FILM_RUN,FB_FILM_PASS };
enum { FB_FILM_MAN,FB_FILM_ZONE,FB_FILM_BLITZ };
typedef struct {
    bool live;         /* a drive is being tallied */
    uint8_t side,half; /* the team with the ball in it, and the half it began in (0 first, 1 second and overtime) */
    uint8_t calls[2];  /* Run and Pass calls this drive */
    uint8_t off_n,def_n,off[FB_FILM_PIPS],def[FB_FILM_PIPS]; /* the latest calls, oldest first, for the screen */
} FootballFilm;
typedef struct {
    FootballRules rules;
    FootballLiveActor actors[22];
    FootballAttributes units[2][22];
    uint8_t lineup[2][22];
    uint16_t away_species[22];uint8_t away_form[22];
    FootballLivePhase phase;
    FootballPlayId play;
    FootballDefenseId defense;
    uint8_t coverage[11];
    float zone_x[11],zone_y[11];
    uint32_t rng,steps,pending;
    int pending_receiver;
    float accumulator,elapsed,dead_time,juke,cooldown;
    float ball_x,ball_y,ball_z,from_x,from_y,to_x,to_y,flight,flight_time,los;
    uint8_t controlled,carrier,target,snap_offense;
    bool flying,thrown,caught,loose,scramble;
    /* Not serialized: the CPU's last three calls (play id + 1), the side a scripted run bends toward
     * (-1/+1), and bit 0 set to let the CPU play the HOME side too (host tests, demos). */
    uint8_t recent[3],autoplay;int8_t run_side;
    /* Not serialized (the formation is set up again at every call). snap_x/snap_y are where the offense's eleven lined up at the snap,
     * slot 0 the QB; flip says the alignment was mirrored about the middle of the field. A run starts with the ball on the QB and
     * hand_to naming the runner (255 once the ball is his): the handoff completes when he reaches the mesh point beside the QB. */
    float snap_x[11],snap_y[11];uint8_t align,flip,hand_to;
    /* Kicks (not serialized: a checkpoint is always taken at a call). kick_yards is the gross distance of the
     * last punt from the line of scrimmage; the landing spot is to_x/to_y while the ball flies. */
    uint8_t special,stage,kick_side,event;bool fair_catch,kick_good;int16_t kick_yards,return_yards;
    /* Not serialized. An interception does not end the play: while turnover is set the defender who took it carries the ball for his team
     * (rules.offense is flipped to it, as on a kick return), interceptor is who took it, catch_x is where, and football_live_turnover_finish ends it. */
    bool turnover;uint8_t interceptor;
    /* The try after a touchdown: conversion is 1 while the scoring team chooses a kick or a two-point play, and 2 while
     * that play is run. after/after_side say what the next call is (the scorer, or the kicker); next_offense is
     * who gets the ball once the try is over. catch_x/catch_time mark where and when a kick was caught. */
    uint8_t after,after_side,next_offense,conversion;uint16_t snap_score[2];float catch_x,catch_time;
    /* Credits (not serialized: the career pays them out the moment the ball is dead). stats[side][member][kind-1] counts
     * the match; `credited` names the defender who recovered a loose ball or intercepted, for a touchdown that follows. */
    FootballCredit credits[4];uint8_t credit_count,credited;uint8_t stats[2][22][3];
    /* The stat lines of the match, by side and member (see FootballLine). The human's are in the checkpoint (save version 6); the opponent's are not. */
    FootballLine lines[2][22];
    FootballFx fx[FB_FX_COUNT];uint8_t fx_next;
    /* Not serialized. What the human's playcall changed, kept until the snap so football_live_undo can put it back: the rules (a kick from the
     * try moves the ball), the call's random state (so the same call, or any other, meets the same defense), the last play and defense. */
    FootballRules undo_rules;uint32_t undo_rng;uint8_t undo_play,undo_defense;bool undo_valid;
    /* Film Study (see FootballFilm). film is the tally of the drive being played; film_stacks is how many stacks the defense of THIS snap carries
     * (set by the call, used by the formation, 0 for kicks and the try); undo_film is the tally as it was before the human's call. */
    FootballFilm film,undo_film;uint8_t film_stacks;
    FootballResolvedPlay result;
    unsigned snaps;
    /* Weather and terrain (football_weather.h): what is in force, who may still set one, and the ability each of the 22 of a side has this match
     * (derived, not saved), and the passive of each (0 for none: only the home team's, when the profile has it on). undo_field is the field as the call found it, for football_live_undo. */
    FootballField field,undo_field;uint16_t ability[2][22],passive[2][22];
    /* The two types of each of the 22 of a side (-1 for none), derived like the ability. Lightning of the play in rain: zap_at is the time it
     * strikes (negative for none), zap_actor who it struck (22 for nobody yet) and zap_kind what it did (as FootballLiveActor.zap). Not saved. */
    int8_t type[2][22][2];float zap_at;uint8_t zap_actor,zap_kind;
    /* The half (see FootballHalftime). Not saved: a checkpoint is taken at a call, so a resumed match sets it again with football_live_halftime_arm. */
    uint8_t halftime;
} FootballLive;
/* Halftime. OFF (0, what football_live_begin leaves) plays straight through, as the engine always has. A screen that offers the human a pause at the
 * half arms it: when the dead ball after the half's last play (and, if that play was a touchdown, after its try) has been held long enough, the
 * match WAITS, nothing moves and no call is taken, until football_live_halftime_continue starts the second half. The first half's lineup may be
 * changed in between; stat lines, attributes and credits are kept by member, so they follow a Pokemon to its new position. */
typedef enum { FB_HALFTIME_OFF=0, FB_HALFTIME_ARMED, FB_HALFTIME_WAITING, FB_HALFTIME_DONE } FootballHalftime;
/* ARMED while the first half is being played (quarter 1 or 2), DONE when a match is picked up in the second half or later. */
void football_live_halftime_arm(FootballLive *m);
bool football_live_halftime_waiting(const FootballLive *m);
/* Ends the wait. lineup is the home team's 22 members by slot (NULL keeps the one it has): it must be each of 0..21 once, or nothing changes and
 * this returns false. Also false when the match is not waiting. */
bool football_live_halftime_continue(FootballLive *m,const uint8_t lineup[22]);
bool football_live_begin(FootballLive *m,const FootballRoster *roster,uint32_t seed,unsigned round);
bool football_live_call(FootballLive *m,FootballPlayId play);
/* Takes the human's play (or kick) back before the snap: the line-up stays set until A, and this returns to the playcall as it was, the rules
 * and the random state too, so the CPU's defense is the one it had already chosen, and the same call lines up the same way. False once the ball
 * is snapped, for the CPU's plays, and for a kickoff (there is no playcall before it). */
bool football_live_undo(FootballLive *m);
bool football_live_can_undo(const FootballLive *m);
/* Film Study. stacks: how many stacks the defense would carry if the team with the ball called this category now (0 when this drive has not
 * yet called it twice, or when no drive is being tallied for the team with the ball). The trends are the latest calls of the team with the ball
 * (Run/Pass kinds) and of the team defending (Man/Zone/Blitz kinds) this drive, oldest first, up to max; 0 when the tally is not for this possession. */
unsigned football_live_film_stacks(const FootballLive *m,FootballPlayType category);
unsigned football_live_film_offense_trend(const FootballLive *m,uint8_t *kinds,unsigned max);
unsigned football_live_film_defense_trend(const FootballLive *m,uint8_t *kinds,unsigned max);
/* The category of a defensive call. */
unsigned football_live_film_scheme(FootballDefenseId id);
/* Forget the drive (a checkpoint load, a kick, a kickoff). */
void football_live_film_reset(FootballLive *m);
/* Input axes are screen/world axes, normalized; receiver -1 or 0..4.
 * Edges consumed once even when a frame advances several fixed steps. */
void football_live_tick(FootballLive *m,unsigned milliseconds,FootballLiveInput input);
bool football_live_defend(FootballLive *m,FootballDefenseId defense);
/* The CPU's play for the current situation: down, distance, field position, score and clock decide the
 * run/pass mix and the call, and a play it just ran is rarely repeated. Records the call in recent[]. */
FootballPlayId football_live_ai_call(FootballLive *m);
/* True when the CPU runs that side (always AWAY; HOME too when autoplay is set). */
bool football_live_cpu(const FootballLive *m,FootballSide side);
void football_live_switch(FootballLive *m);
/* The human defender's switch (R: FB_LIVE_SWITCH, L: FB_LIVE_SWITCH_BACK). The eleven are ordered by their distance to the ball, nearest
 * first, and the switch moves one place along that order from the player now steered (+1 farther from the ball, -1 nearer), wrapping at
 * the ends, so a press never sends the player across the field when a closer one is next. */
void football_live_switch_step(FootballLive *m,int step);
/* The same order for a kick, where the human steers the kicking side's coverage or the return team: any of actors 0..10. */
void football_live_cycle_controlled(FootballLive *m,int step);
/* Special teams, CALL phase only. A punt is always allowed; a field goal only within kick range of the goal. The
 * kicker is the QB slot of the offense unit, so its throw power and accuracy set the kick. */
bool football_live_special(FootballLive *m,FootballSpecial kind);
bool football_live_special_allowed(const FootballLive *m,FootballSpecial kind);
/* Field-goal kick length in yards (line of scrimmage to goal line plus the end zone and the holder) and the
 * percent chance this kicker makes it. */
unsigned football_live_fg_distance(const FootballLive *m);
unsigned football_live_fg_chance(const FootballLive *m);
/* What the CPU does on this down: FB_SPECIAL_NONE (run a play), a punt or a field goal. */
FootballSpecial football_live_ai_special(const FootballLive *m);
/* The try after a touchdown (conversion == 1): the scoring team kicks FB_SPECIAL_EXTRA_POINT (football_live_special),
 * or plays it out from the 4-yard line for two points (football_live_go_for_two, then an ordinary playcall). */
bool football_live_go_for_two(FootballLive *m);
unsigned football_live_extra_point_chance(const FootballLive *m);
/* The CPU's choice at the try: true to go for two. Reads score and clock only (no randomness consumed). */
bool football_live_ai_goes_for_two(const FootballLive *m);
/* Camera focus: the controlled returner throughout a receiving kick, otherwise
 * the controlled player, the ball in flight, or the kicker before a kick. */
void football_live_focus(const FootballLive *m,float *x,float *y,float *vx);
#endif

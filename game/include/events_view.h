/*
 * events_view: what the title screen says about the timed events (custom-core's cc/tevents.h): which are on now and how long they stay,
 * which open within the next day, and which come later. Pure: the console's local time is an argument (events_host.h's eh_now() gives
 * it), so the host test pins it. The drawing is title_screen.c's.
 *
 * The title shows ALL the events at once, in three groups (ON NOW, COMING UP, LATER), one line each, and the top screen says the full
 * story of the one that is picked: what it changes, when it opens or closes, and how often it comes.
 */
#ifndef GM_EVENTS_VIEW_H
#define GM_EVENTS_VIEW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "cc/tevents.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EV_ROWS 16            /* custom-core's CC_TEVENTS_MAX */
#define EV_NAME 32
#define EV_BLURB 56
#define EV_SCHED 40
#define EV_STATUS 72
#define EV_COMING_SECONDS 86400   /* an event that opens within a day is "coming up"; one that opens later is "later" */
#define EV_ROW_H 11           /* the panel's pixels per row, and per group label ("ON NOW", "COMING UP", "LATER") */
#define EV_LABEL_H 10

typedef enum { EV_ON, EV_NEXT, EV_LATER, EV_GROUPS } ev_group;

typedef struct {
  int idx;                /* the event's place in custom-core's table: what a pick remembers, because the rows move as the clock does */
  ev_group group;
  char name[EV_NAME];
  char blurb[EV_BLURB];   /* what it changes, one short line */
  char sched[EV_SCHED];   /* how often it comes: "Every day, all day", "Every 3 days, all day", "Every day, 13:00 - 14:00" */
  int64_t secs;           /* on: seconds until it closes; next and later: seconds until it opens (always > 0) */
  int period;             /* the schedule's days between two openings: where two events open or close together, the rarer one is listed first */
  int day_offset;         /* next and later: calendar days until it opens (0 = today, 1 = tomorrow, 2 = the day after...) */
  int start_hour, start_minute;   /* next and later: when it opens, the console's local time */
  int end_hour, end_minute;       /* on: when it closes */
} ev_row;

typedef struct {
  bool ok;                /* false: the clock could not be read, nothing below is valid */
  int n;                  /* rows used */
  int count[EV_GROUPS];   /* how many rows each group has */
  ev_row rows[EV_ROWS];   /* ON NOW (the one that closes first at the top), then COMING UP (the first to open at the top), then LATER; where two
                             open or close together the rarer one (longer period) comes first, then the table's order */
} ev_view;

/* The view at local_s (eh_local_seconds' unit). A negative or out-of-range time gives ok = false and no rows. */
void ev_build(int64_t local_s, ev_view *out);
/* The same over any table (the host test's own: minutes that are not 0, a bad schedule, more events than rows); ev_build is this over custom-core's. */
void ev_build_in(const cc_tevent *ev, unsigned count, int64_t local_s, ev_view *out);

/* The flat position in v->rows of the row whose table index is `idx`; 0 when it is not listed (idx < 0 means "none picked"). -1 when the view has no rows. */
int ev_find(const ev_view *v, int idx);
/* One step through the rows from `pos` (dir -1 or +1), wrapping round. */
int ev_step(const ev_view *v, int pos, int dir);

/* How the panel lays its rows out, in pixels below the top of its rows area: `avail` pixels hold as many rows as fit (EV_ROW_H a row, EV_LABEL_H for
 * a label above the first row of each group that has one on show). Everything fits when it can; when it cannot, the list starts as late as it must to
 * keep row `sel` on show (never less than row 0, and a label tops the first group). */
typedef struct {
  bool label;             /* a group label (group) or a row (flat, the position in ev_view.rows) */
  ev_group group;
  int flat;
  int y;
} ev_slot;
typedef struct {
  int n;
  ev_slot s[EV_ROWS + EV_GROUPS];
  int first, last;        /* the flat positions of the first and last row on show (-1 when there is none) */
  bool more_above, more_below;
} ev_panel;
void ev_panel_layout(const ev_view *v, int avail, int sel, ev_panel *out);
/* The flat position of the row on show at pixel y below the rows area's top, -1 when y is on a label or no row. */
int ev_panel_hit(const ev_panel *p, int y);

/* The line saying what an event changes: the numbers are written from its effects (so a table change shows), the item and species
 * ones are worded here by event id. An event with nothing to say gets EV_BLURB_NONE (the host test fails on it, so a new event cannot
 * ship without its line). */
#define EV_BLURB_NONE "A special event"
void ev_blurb(const cc_tevent *e, char *out, size_t n);

/* How often an event comes, from its schedule: "Every day, all day", "Every 3 days, all day", "Every day, 20:00 - 21:00". */
void ev_schedule_text(const cc_tevent_schedule *s, char *out, size_t n);

/* "30 min", "3 h 30 min", "5 h": the time rounded up to the minute. */
void ev_left(int64_t secs, char *out, size_t n);

/* The time column of a row: an open event says how long it stays ("3 h 30 min"), one that is coming says when ("today 20:00", "tomorrow 00:00"),
 * a later one how far off ("in 2 days"). */
void ev_when(const ev_row *r, char *out, size_t n);

/* The status line of an event's details: "On now: closes at 00:00, in 12 h", "Opens today at 13:00, in 1 h", "Opens in 2 days, at 00:00". */
void ev_status(const ev_row *r, char *out, size_t n);

#ifdef __cplusplus
}
#endif
#endif

/* The title screen's events lines (source/events_view.c) on the shipped table (custom-core's tevents_table.c), at hand-picked instants.
 * Expectations are written from the table's design (which events are open on which day and hour), and the open set is cross-checked
 * against the module's own cc_tevents_active_in on random instants.
 * make events_view_test && build/events_view_test */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "events_view.h"

static int checks;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "events_view FAIL line %d: %s\n", __LINE__, #x); exit(1); } checks++; } while (0)
#define CHECK_EQ(a, b) do { long long va_ = (long long)(a), vb_ = (long long)(b); if (va_ != vb_) { \
    fprintf(stderr, "events_view FAIL line %d: %s == %s (%lld vs %lld)\n", __LINE__, #a, #b, va_, vb_); exit(1); } checks++; } while (0)
#define CHECK_STR(a, b) do { if (strcmp((a), (b))) { \
    fprintf(stderr, "events_view FAIL line %d: %s is \"%s\", wanted \"%s\"\n", __LINE__, #a, (a), (b)); exit(1); } checks++; } while (0)

/* local seconds of a day number (days since 1970-01-01) at h:m. 2026-11-16 is day 20773. */
static int64_t T(int64_t day, int h, int m) { return day * 86400 + h * 3600 + m * 60; }

static ev_view V;

static const ev_row *find(const ev_view *v, const char *name) {
    for (int i = 0; i < v->n; i++) if (!strcmp(v->rows[i].name, name)) return &v->rows[i];
    return NULL;
}

int main(void) {
    char t[96];

    /* durations */
    static const struct { int64_t secs; const char *text; } LEFT[] = {
        {1, "1 min"}, {59, "1 min"}, {60, "1 min"}, {61, "2 min"}, {1800, "30 min"}, {3540, "59 min"}, {3541, "1 h"}, {3600, "1 h"},
        {3601, "1 h 1 min"}, {12600, "3 h 30 min"}, {17400, "4 h 50 min"}, {43200, "12 h"}, {86400, "24 h"}, {0, "0 min"}, {-5, "0 min"},
    };
    for (unsigned i = 0; i < sizeof LEFT / sizeof LEFT[0]; i++) { ev_left(LEFT[i].secs, t, sizeof t); CHECK_STR(t, LEFT[i].text); }

    /* day 20773 (an odd day; 20773 % 3 == 1) at 12:00 */
    ev_build(T(20773, 12, 0), &V);
    CHECK(V.ok);
    CHECK_EQ(V.n, 13);   /* every event of the table is listed, once */
    CHECK_EQ(V.count[EV_ON] + V.count[EV_NEXT] + V.count[EV_LATER], V.n);
    /* open: the daily ones, Voucher Plus Day (odd days) and Delibirdy Day (day % 3 == 1); all close at midnight, so the rarer ones come first
     * (a 3-day event, then a 2-day one, then the daily ones in the table's order) */
    CHECK_EQ(V.count[EV_ON], 6);
    static const char *const ON[6] = {"Delibirdy Day", "Voucher Plus Day", "Lucky Catch", "Sweet Tooth", "Waiting Room", "Snowy Town"};
    for (int i = 0; i < 6; i++) {
        CHECK_STR(V.rows[i].name, ON[i]);
        CHECK_EQ(V.rows[i].group, EV_ON);
        CHECK_EQ(V.rows[i].secs, 43200);
        CHECK_EQ(V.rows[i].end_hour, 0);
        CHECK_EQ(V.rows[i].end_minute, 0);
    }
    CHECK(!find(&V, "Shiny Day") || find(&V, "Shiny Day")->group != EV_ON);     /* day % 3 == 0 only */
    CHECK(find(&V, "Fusion Day")->group != EV_ON);    /* day % 3 == 2 only */
    CHECK(find(&V, "Candy Jar Day")->group != EV_ON); /* even days only */
    /* coming within a day: the four hours today, then the two that open at midnight (even day 20774, 20774 % 3 == 2), the 3-day one first */
    CHECK_EQ(V.count[EV_NEXT], 6);
    static const struct { const char *name; int64_t secs; int day, h, m; } NEXT[6] = {
        {"Shiny Trainers", 3600, 0, 13, 0}, {"Lucky Species Hour", 14400, 0, 16, 0}, {"Charm Hour", 21600, 0, 18, 0},
        {"Golden Hour", 28800, 0, 20, 0}, {"Fusion Day", 43200, 1, 0, 0}, {"Candy Jar Day", 43200, 1, 0, 0},
    };
    for (int i = 0; i < 6; i++) {
        const ev_row *r = &V.rows[6 + i];
        CHECK_STR(r->name, NEXT[i].name);
        CHECK_EQ(r->group, EV_NEXT);
        CHECK_EQ(r->secs, NEXT[i].secs);
        CHECK_EQ(r->day_offset, NEXT[i].day);
        CHECK_EQ(r->start_hour, NEXT[i].h);
        CHECK_EQ(r->start_minute, NEXT[i].m);
    }
    ev_when(&V.rows[6], t, sizeof t); CHECK_STR(t, "today 13:00");
    ev_when(&V.rows[10], t, sizeof t); CHECK_STR(t, "tomorrow 00:00");
    ev_when(&V.rows[0], t, sizeof t); CHECK_STR(t, "12 h");
    /* Shiny Day (day 20775) is two days off: listed last, as a later one */
    CHECK_EQ(V.count[EV_LATER], 1);
    CHECK_STR(V.rows[12].name, "Shiny Day");
    CHECK_EQ(V.rows[12].group, EV_LATER);
    CHECK_EQ(V.rows[12].secs, 129600);
    CHECK_EQ(V.rows[12].day_offset, 2);
    ev_when(&V.rows[12], t, sizeof t); CHECK_STR(t, "in 2 days");
    ev_status(&V.rows[0], t, sizeof t); CHECK_STR(t, "On now: closes at 00:00, in 12 h");
    ev_status(&V.rows[6], t, sizeof t); CHECK_STR(t, "Opens today at 13:00, in 1 h");
    ev_status(&V.rows[10], t, sizeof t); CHECK_STR(t, "Opens tomorrow at 00:00, in 12 h");
    ev_status(&V.rows[12], t, sizeof t); CHECK_STR(t, "Opens in 2 days, at 00:00");
    CHECK_STR(V.rows[12].sched, "Every 3 days, all day");
    CHECK_STR(find(&V, "Golden Hour")->sched, "Every day, 20:00 - 21:00");

    /* 13:30: Shiny Trainers is on with 30 minutes left and closes first */
    ev_build(T(20773, 13, 30), &V);
    CHECK_EQ(V.count[EV_ON], 7);
    CHECK_STR(V.rows[0].name, "Shiny Trainers");
    CHECK_EQ(V.rows[0].secs, 1800);
    CHECK_EQ(V.rows[0].end_hour, 14);
    ev_status(&V.rows[0], t, sizeof t); CHECK_STR(t, "On now: closes at 14:00, in 30 min");
    CHECK_STR(find(&V, "Shiny Trainers")->blurb, "Trainer shiny chance 1 in 10");
    /* the minute it opens, and the second it closes */
    ev_build(T(20773, 13, 0), &V);
    CHECK_STR(V.rows[0].name, "Shiny Trainers");
    CHECK_EQ(V.rows[0].secs, 3600);
    ev_build(T(20773, 14, 0), &V);
    CHECK_EQ(find(&V, "Shiny Trainers")->group, EV_NEXT);   /* its next opening is tomorrow 13:00, 23 h away: coming up */

    /* exactly a day before an opening is still "coming up": day 20773 at 00:00 is 86400 s before Candy Jar Day and Fusion Day open (day 20774) */
    ev_build(T(20773, 0, 0), &V);
    CHECK_EQ(find(&V, "Candy Jar Day")->group, EV_NEXT);
    CHECK_EQ(find(&V, "Fusion Day")->group, EV_NEXT);
    CHECK_EQ(find(&V, "Fusion Day")->secs, 86400);
    ev_left(86400, t, sizeof t); CHECK_STR(t, "24 h");
    ev_build(T(20773, 0, 1), &V);   /* a minute later it is a minute under a day */
    CHECK_EQ(find(&V, "Fusion Day")->secs, 86340);
    ev_build(T(20773, 23, 59), &V);   /* the day's last minute: Shiny Day (day 20775) is a day and a minute off, but two calendar days */
    CHECK_EQ(find(&V, "Shiny Day")->group, EV_LATER);
    CHECK_EQ(find(&V, "Shiny Day")->secs, 86460);
    CHECK_EQ(find(&V, "Shiny Day")->day_offset, 2);

    /* a later event that opens tomorrow at some hour says so instead of "in 1 days" */
    {
        ev_row late;
        memset(&late, 0, sizeof late);
        late.group = EV_LATER; late.day_offset = 1; late.start_hour = 13; late.start_minute = 5; late.secs = 90000;
        ev_when(&late, t, sizeof t); CHECK_STR(t, "tomorrow 13:05");
        ev_status(&late, t, sizeof t); CHECK_STR(t, "Opens tomorrow at 13:05");
        late.day_offset = 3; late.start_hour = 7; late.start_minute = 45;
        ev_when(&late, t, sizeof t); CHECK_STR(t, "in 3 days");
        ev_status(&late, t, sizeof t); CHECK_STR(t, "Opens in 3 days, at 07:45");
    }

    /* the schedule's words, on the shipped table and on the corners */
    static const struct { const char *id, *text; } SCHED[] = {
        {"lucky_catch", "Every day, all day"}, {"sweet_tooth", "Every day, all day"}, {"shiny_day", "Every 3 days, all day"},
        {"voucher_plus_day", "Every 2 days, all day"}, {"shiny_trainers", "Every day, 13:00 - 14:00"}, {"golden_hour", "Every day, 20:00 - 21:00"},
        {"charm_hour", "Every day, 18:00 - 19:00"}, {"lucky_species_hour", "Every day, 16:00 - 17:00"}, {"candy_jar_day", "Every 2 days, all day"},
        {"delibirdy_day", "Every 3 days, all day"}, {"fusion_day", "Every 3 days, all day"}, {"waiting_room", "Every day, all day"},
        {"snowy_town", "Every day, all day"},
    };
    for (unsigned k = 0; k < sizeof SCHED / sizeof SCHED[0]; k++) {
        const cc_tevent *e = NULL;
        for (unsigned i = 0; i < cc_tevent_count; i++) if (!strcmp(cc_tevents[i].id, SCHED[k].id)) e = &cc_tevents[i];
        CHECK(e != NULL);
        ev_schedule_text(&e->when, t, sizeof t);
        CHECK_STR(t, SCHED[k].text);
    }
    { cc_tevent_schedule w = {1, 0, 1380, 120}; ev_schedule_text(&w, t, sizeof t); CHECK_STR(t, "Every day, 23:00 - 01:00"); }   /* past midnight */
    { cc_tevent_schedule w = {1, 0, 725, 65}; ev_schedule_text(&w, t, sizeof t); CHECK_STR(t, "Every day, 12:05 - 13:10"); }
    { cc_tevent_schedule w = {2, 1, 0, 2880}; ev_schedule_text(&w, t, sizeof t); CHECK_STR(t, "Always on"); }   /* as long as its period: it never closes */
    { cc_tevent_schedule w = {1, 0, 720, 1440}; ev_schedule_text(&w, t, sizeof t); CHECK_STR(t, "Always on"); }
    { cc_tevent_schedule w = {7, 3, 0, 1440}; ev_schedule_text(&w, t, sizeof t); CHECK_STR(t, "Every 7 days, all day"); }
    { cc_tevent_schedule w = {3, 0, 60, 1440}; ev_schedule_text(&w, t, sizeof t); CHECK_STR(t, "Every 3 days, 24 h from 01:00"); }   /* a whole day from 01:00 */
    { cc_tevent_schedule w = {3, 0, 60, 1501}; ev_schedule_text(&w, t, sizeof t); CHECK_STR(t, "Every 3 days, 1501 min from 01:00"); }

    { cc_tevent_schedule w = {3, 0, 60, 1470}; ev_schedule_text(&w, t, sizeof t); CHECK_STR(t, "Every 3 days, 1470 min from 01:00"); }

    /* a table of its own: windows that open and close at minutes that are not 0, a schedule that is refused (left out), more events than rows (the
     * first EV_ROWS are listed) */
    {
        static const cc_tevent MINE[] = {
            {"a", "Quarter Past", {1, 0, 13 * 60 + 15, 45}, {.luck_boost = 1}},       /* 13:15 to 14:00 */
            {"b", "Bad", {0, 0, 0, 60}, {.luck_boost = 1}},                           /* a period of 0 days: refused */
            {"c", "Twenty Five", {2, 1, 17 * 60 + 25, 95}, {.candy_mult = 2}},       /* odd days 17:25 to 19:00 */
        };
        ev_build_in(MINE, 3, T(20773, 13, 30) + 30, &V);   /* day 20773 is odd; 13:30:30 */
        CHECK(V.ok && V.n == 2);
        CHECK_STR(V.rows[0].name, "Quarter Past");
        CHECK_EQ(V.rows[0].group, EV_ON);
        CHECK_EQ(V.rows[0].idx, 0);
        CHECK_EQ(V.rows[0].secs, 29 * 60 + 30);
        CHECK_EQ(V.rows[0].end_hour, 14);
        CHECK_EQ(V.rows[0].end_minute, 0);
        CHECK_STR(V.rows[1].name, "Twenty Five");
        CHECK_EQ(V.rows[1].group, EV_NEXT);
        CHECK_EQ(V.rows[1].idx, 2);
        CHECK_EQ(V.rows[1].secs, 3 * 3600 + 54 * 60 + 30);
        CHECK_EQ(V.rows[1].day_offset, 0);
        CHECK_EQ(V.rows[1].start_hour, 17);
        CHECK_EQ(V.rows[1].start_minute, 25);
        ev_status(&V.rows[0], t, sizeof t); CHECK_STR(t, "On now: closes at 14:00, in 30 min");
        ev_status(&V.rows[1], t, sizeof t); CHECK_STR(t, "Opens today at 17:25, in 3 h 55 min");
        /* closing at a minute that is not 0, and a later one opening at one */
        ev_build_in(MINE, 3, (T(20773, 17, 30) + 0), &V);
        CHECK_EQ(V.n, 2);
        CHECK_STR(V.rows[0].name, "Twenty Five");
        CHECK_EQ(V.rows[0].end_hour, 19);
        CHECK_EQ(V.rows[0].end_minute, 0);
        ev_status(&V.rows[0], t, sizeof t); CHECK_STR(t, "On now: closes at 19:00, in 1 h 30 min");
        ev_build_in(MINE, 3, (T(20775, 18, 0) + 0), &V);   /* an odd day (20775), 18:00: Twenty Five is on until 19:00; the quarter-past one is next, tomorrow-ish */
        CHECK_STR(V.rows[0].name, "Twenty Five");
        CHECK_STR(V.rows[1].name, "Quarter Past");
        CHECK_EQ(V.rows[1].group, EV_NEXT);
        CHECK_EQ(V.rows[1].day_offset, 1);
        CHECK_EQ(V.rows[1].start_hour, 13);
        CHECK_EQ(V.rows[1].start_minute, 15);
        ev_when(&V.rows[1], t, sizeof t); CHECK_STR(t, "tomorrow 13:15");
        ev_build_in(MINE, 3, (T(20774, 13, 20) + 0), &V);   /* an even day, 13:20: Twenty Five opens tomorrow 17:25, 28 h 5 min off: later, tomorrow */
        CHECK_STR(V.rows[0].name, "Quarter Past");
        CHECK_STR(V.rows[1].name, "Twenty Five");
        CHECK_EQ(V.rows[1].group, EV_LATER);
        CHECK_EQ(V.rows[1].day_offset, 1);
        ev_when(&V.rows[1], t, sizeof t); CHECK_STR(t, "tomorrow 17:25");
        ev_status(&V.rows[1], t, sizeof t); CHECK_STR(t, "Opens tomorrow at 17:25");
        static const cc_tevent TEN = {"d", "Ten To", {1, 0, 13 * 60 + 20, 35}, {.luck_boost = 1}};   /* 13:20 to 13:55 */
        ev_build_in(&TEN, 1, T(20773, 13, 30), &V);
        CHECK(V.n == 1 && V.rows[0].group == EV_ON);
        CHECK_EQ(V.rows[0].end_hour, 13);
        CHECK_EQ(V.rows[0].end_minute, 55);
        CHECK_EQ(V.rows[0].secs, 25 * 60);
        ev_status(&V.rows[0], t, sizeof t); CHECK_STR(t, "On now: closes at 13:55, in 25 min");
        /* a table over the cap: only the first EV_ROWS are listed */
        static cc_tevent big[EV_ROWS + 4];
        for (int i = 0; i < EV_ROWS + 4; i++) big[i] = MINE[0];
        ev_build_in(big, EV_ROWS + 4, (T(20773, 13, 30) + 0), &V);
        CHECK_EQ(V.n, EV_ROWS);
        ev_build_in(NULL, 0, (T(20773, 13, 30) + 0), &V);
        CHECK(V.ok && V.n == 0);
    }
    ev_build(CC_TEVENT_TIME_MAX, &V);
    CHECK(V.ok);   /* the last instant the module takes is a time */

    /* no clock, no rows */
    ev_build(-1, &V);
    CHECK(!V.ok && V.n == 0);
    ev_build(CC_TEVENT_TIME_MAX + 1, &V);
    CHECK(!V.ok && V.n == 0);
    ev_build(0, &V);
    CHECK(V.ok);   /* 1970-01-01 00:00 is a time */

    /* what every event says: never the fallback, short enough for the panel, numbers from the table */
    for (unsigned i = 0; i < cc_tevent_count; i++) {
        ev_blurb(&cc_tevents[i], t, sizeof t);
        CHECK(strcmp(t, EV_BLURB_NONE) != 0);
        CHECK(strlen(t) <= 34);
        CHECK(strlen(cc_tevents[i].name) <= 20);
    }
    static const struct { const char *id, *text; } SAYS[] = {
        {"lucky_catch", "Shiny catch rate x3"}, {"sweet_tooth", "Classic candy rate x4"}, {"shiny_day", "Wild shiny odds x2"},
        {"voucher_plus_day", "Bosses give the upgraded voucher"}, {"shiny_trainers", "Trainer shiny chance 1 in 10"}, {"golden_hour", "Party luck +1"},
        {"charm_hour", "Charms after waves 8 and 25"}, {"lucky_species_hour", "Eevee line: luck +1 each"}, {"candy_jar_day", "Candy Jar after wave 25"},
        {"delibirdy_day", "Delibird-y is common, +1 charm"}, {"fusion_day", "Fusions feed candy faster"}, {"waiting_room", "Mega + Dynamax items at wave 115"},
        {"snowy_town", "The Town is always snowing"},
    };
    for (unsigned k = 0; k < sizeof SAYS / sizeof SAYS[0]; k++) {
        const cc_tevent *e = NULL;
        for (unsigned i = 0; i < cc_tevent_count; i++) if (!strcmp(cc_tevents[i].id, SAYS[k].id)) e = &cc_tevents[i];
        CHECK(e != NULL);
        ev_blurb(e, t, sizeof t);
        CHECK_STR(t, SAYS[k].text);
    }
    /* a numeric event with two effects says both, and an unknown event with none says the fallback */
    cc_tevent two = {"x", "X", {1, 0, 0, 1440}, {.luck_boost = 2, .candy_mult = 5}};
    ev_blurb(&two, t, sizeof t); CHECK_STR(t, "Classic candy rate x5; Party luck +2");
    cc_tevent none = {"unknown_new_event", "New", {1, 0, 0, 1440}, {.flags = CC_TFX_TOWN_SNOW}};
    ev_blurb(&none, t, sizeof t); CHECK_STR(t, EV_BLURB_NONE);
    ev_blurb(NULL, t, sizeof t); CHECK_STR(t, EV_BLURB_NONE);

    /* the picked event: found by its table index, the first row when there is none (-1) or it is not listed, wrapping round at the ends */
    ev_build(T(20773, 12, 0), &V);
    CHECK_EQ(ev_find(&V, -1), 0);
    CHECK_EQ(ev_find(&V, 999), 0);
    for (int i = 0; i < V.n; i++) CHECK_EQ(ev_find(&V, V.rows[i].idx), i);
    CHECK_EQ(ev_step(&V, 0, 1), 1);
    CHECK_EQ(ev_step(&V, 0, -1), 12);
    CHECK_EQ(ev_step(&V, 12, 1), 0);
    CHECK_EQ(ev_step(&V, 5, -1), 4);
    {
        ev_view none;
        memset(&none, 0, sizeof none);
        CHECK_EQ(ev_find(&none, 0), -1);
        CHECK_EQ(ev_step(&none, 0, 1), -1);
        none.ok = true;
        CHECK_EQ(ev_find(&none, 0), -1);
        CHECK_EQ(ev_step(&none, 0, -1), -1);
    }

    /* the panel's layout of the 13 rows (three labels): all of it on show from 182 px up, a label above each group, rows EV_ROW_H apart */
    ev_panel P;
    ev_panel_layout(&V, 182, 0, &P);
    CHECK_EQ(P.n, 16);
    CHECK_EQ(P.first, 0);
    CHECK_EQ(P.last, 12);
    CHECK(!P.more_above && !P.more_below);
    CHECK(P.s[0].label && P.s[0].group == EV_ON && P.s[0].y == 0);
    CHECK(!P.s[1].label && P.s[1].flat == 0 && P.s[1].y == EV_LABEL_H);
    CHECK(!P.s[6].label && P.s[6].flat == 5 && P.s[6].y == EV_LABEL_H + 5 * EV_ROW_H);
    CHECK(P.s[7].label && P.s[7].group == EV_NEXT && P.s[7].y == EV_LABEL_H + 6 * EV_ROW_H);
    CHECK(P.s[8].flat == 6 && P.s[8].y == 2 * EV_LABEL_H + 6 * EV_ROW_H);
    CHECK(P.s[14].label && P.s[14].group == EV_LATER && P.s[14].y == 2 * EV_LABEL_H + 12 * EV_ROW_H);
    CHECK(!P.s[15].label && P.s[15].flat == 12 && P.s[15].y + EV_ROW_H == 3 * EV_LABEL_H + 13 * EV_ROW_H);
    CHECK_EQ(3 * EV_LABEL_H + 13 * EV_ROW_H, 173);
    ev_panel_layout(&V, 173, 12, &P);
    CHECK_EQ(P.n, 16);   /* exactly enough */
    ev_panel_layout(&V, 172, 12, &P);
    CHECK_EQ(P.first, 1);   /* one pixel short: the list starts a row later, to keep the picked row on show */
    CHECK(P.more_above && !P.more_below);
    CHECK(P.s[0].label && P.s[0].group == EV_ON && P.s[1].flat == 1);
    ev_panel_layout(&V, 172, 0, &P);
    CHECK_EQ(P.first, 0);
    CHECK_EQ(P.last, 11);   /* and with the first row picked, the last one is what goes */
    CHECK(!P.more_above && P.more_below);
    /* a view that is not ok, or empty, has nothing on show */
    ev_panel_layout(&V, 0, 0, &P); CHECK(P.n == 2 && P.s[0].label && P.first == 0 && P.last == 0);   /* a single row (and its label) is placed even when it does not fit */
    {
        ev_view none;
        memset(&none, 0, sizeof none);
        ev_panel_layout(&none, 182, 0, &P); CHECK(P.n == 0 && P.first == -1 && P.last == -1);
        none.ok = true;
        ev_panel_layout(&none, 182, 0, &P); CHECK(P.n == 0 && P.first == -1 && P.last == -1);
    }
    /* a bad pick (negative, past the end) is the first row */
    ev_panel_layout(&V, 60, -4, &P); CHECK_EQ(P.first, 0);
    ev_panel_layout(&V, 60, 99, &P); CHECK_EQ(P.first, 0);
    /* hits: a row is hit over its 11 pixels, a label and the space below the rows are not */
    ev_panel_layout(&V, 182, 0, &P);
    CHECK_EQ(ev_panel_hit(&P, 0), -1);                       /* the label */
    CHECK_EQ(ev_panel_hit(&P, EV_LABEL_H - 1), -1);
    CHECK_EQ(ev_panel_hit(&P, EV_LABEL_H), 0);
    CHECK_EQ(ev_panel_hit(&P, EV_LABEL_H + EV_ROW_H - 1), 0);
    CHECK_EQ(ev_panel_hit(&P, EV_LABEL_H + EV_ROW_H), 1);
    CHECK_EQ(ev_panel_hit(&P, EV_LABEL_H + 6 * EV_ROW_H), -1);   /* COMING UP's label */
    CHECK_EQ(ev_panel_hit(&P, 2 * EV_LABEL_H + 6 * EV_ROW_H), 6);
    CHECK_EQ(ev_panel_hit(&P, 3 * EV_LABEL_H + 13 * EV_ROW_H - 1), 12);
    CHECK_EQ(ev_panel_hit(&P, 3 * EV_LABEL_H + 13 * EV_ROW_H), -1);
    CHECK_EQ(ev_panel_hit(&P, -1), -1);

    /* the layout's invariants for any space and any pick: the pick is on show; rows and labels are stacked without gaps and fit (apart from a lone row
     * that cannot); a label opens each group on show; the list starts no later than it has to */
    for (int avail = 0; avail <= 200; avail++) {
        for (int sel = 0; sel < V.n; sel++) {
            ev_panel_layout(&V, avail, sel, &P);
            CHECK(P.n >= 1);
            CHECK(P.first <= sel && sel <= P.last);
            CHECK_EQ(P.more_above, P.first > 0);
            CHECK_EQ(P.more_below, P.last < V.n - 1);
            int y = 0, group = -1, rows_on_show = 0, next = P.first;
            for (int i = 0; i < P.n; i++) {
                CHECK_EQ(P.s[i].y, y);
                if (P.s[i].label) {
                    CHECK_EQ(P.s[i].flat, next);
                    CHECK(P.s[i].group != (ev_group)group);
                    group = P.s[i].group;
                    CHECK_EQ(V.rows[next].group, group);
                    y += EV_LABEL_H;
                } else {
                    CHECK_EQ(P.s[i].flat, next);
                    CHECK_EQ(P.s[i].group, V.rows[next].group);
                    CHECK_EQ(V.rows[next].group, group);   /* a label came first */
                    next++;
                    rows_on_show++;
                    y += EV_ROW_H;
                }
            }
            CHECK_EQ(next - 1, P.last);
            CHECK(rows_on_show == 1 || y <= avail);
            if (P.last < V.n - 1) {   /* the next row would not have fit */
                const int need = EV_ROW_H + (V.rows[P.last + 1].group != V.rows[P.last].group ? EV_LABEL_H : 0);
                CHECK(y + need > avail);
            }
            if (P.first > 0) {   /* starting a row earlier would have lost the pick: the rows first-1..sel do not fit */
                int h = 0, g = -1;
                for (int i = P.first - 1; i <= sel; i++) {
                    if ((int)V.rows[i].group != g) h += EV_LABEL_H;
                    g = V.rows[i].group;
                    h += EV_ROW_H;
                }
                CHECK(h > avail);
            }
        }
    }

    /* random instants over three years: the open set is the module's own, every event is listed once, the groups are in order and inside their limits,
     * and a daily all-day event closes at midnight */
    uint64_t x = 0x9E3779B97F4A7C15ull;
    for (int i = 0; i < 20000; i++) {
        x ^= x << 13; x ^= x >> 7; x ^= x << 17;
        const int64_t now = T(20000, 0, 0) + (int64_t)(x % (3 * 365 * 86400ull));
        ev_build(now, &V);
        CHECK(V.ok);
        CHECK_EQ(V.n, (int)cc_tevent_count);
        const uint32_t mask = cc_tevents_active_in(cc_tevents, cc_tevent_count, now);
        CHECK_EQ(V.count[EV_ON], __builtin_popcount(mask));
        CHECK_EQ(V.count[EV_ON] + V.count[EV_NEXT] + V.count[EV_LATER], V.n);
        uint32_t seen = 0;
        for (int k = 0; k < V.n; k++) {
            const ev_row *r = &V.rows[k];
            CHECK(r->idx >= 0 && r->idx < (int)cc_tevent_count);
            CHECK(!((seen >> r->idx) & 1));   /* listed once */
            seen |= 1u << r->idx;
            CHECK_STR(r->name, cc_tevents[r->idx].name);
            CHECK_EQ(r->group == EV_ON, (mask >> r->idx) & 1);
            CHECK_EQ(r->period, cc_tevents[r->idx].when.period_days);
            CHECK(r->secs > 0);
            if (k) {   /* in order: group, then the time, then the rarer one, then the table */
                const ev_row *p = &V.rows[k - 1];
                CHECK(p->group < r->group || (p->group == r->group && (p->secs < r->secs || (p->secs == r->secs && (p->period > r->period || (p->period == r->period && p->idx < r->idx))))));
            }
            if (r->group == EV_ON) {
                CHECK(r->secs <= 86400);
                const int64_t at = now + r->secs;   /* the clock time it closes is now plus what is left */
                CHECK_EQ(r->end_hour, at % 86400 / 3600);
                CHECK_EQ(r->end_minute, at % 3600 / 60);
            } else {
                CHECK(r->group == EV_NEXT ? r->secs <= EV_COMING_SECONDS : r->secs > EV_COMING_SECONDS);
                const int64_t at = now + r->secs;   /* the clock time it opens is now plus the wait */
                CHECK_EQ(r->start_hour, at % 86400 / 3600);
                CHECK_EQ(r->start_minute, at % 3600 / 60);
                CHECK_EQ(r->day_offset, at / 86400 - now / 86400);
                CHECK(r->group == EV_NEXT ? (r->day_offset == 0 || r->day_offset == 1) : r->day_offset >= 1);
            }
            char w[40], st[EV_STATUS];
            ev_when(r, w, sizeof w);
            ev_status(r, st, sizeof st);
            CHECK(w[0] && st[0]);
            CHECK(strlen(st) < EV_STATUS - 1);
        }
        CHECK_EQ(seen, (1u << cc_tevent_count) - 1u);
        const ev_row *lc = find(&V, "Lucky Catch");
        CHECK(lc != NULL && lc->group == EV_ON);
        CHECK_EQ(lc->secs, 86400 - now % 86400);
    }

    printf("events_view: %d checks, 0 failures\n", checks);
    return 0;
}

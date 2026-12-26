/* The title screen (source/title_screen.c) with the timed events: the EVENTS list on the bottom screen (every event, three groups, one line each)
 * and the picked event's window on the top one, over the real events table and the real clock adapter pinned to known instants, with a fake
 * drawing layer that records every window, rectangle and text.
 * Checks what is drawn and where (inside the list's window, clear of the option list, inside the top window), that nothing overflows at three
 * font widths (the text is cut, never drawn past its box), that only the two readable sizes are used (Emerald at 16 px, the pixel font at 8 px),
 * that nothing turns by itself, and the picking: Left / Right and L / R step through the events, a tap on a row picks it, the pick follows the
 * event when the clock moves it from one group to another, and a new title starts with none picked.
 * make title_events_test && build/title_events_test */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "events_host.h"
#include "gm_enum_names.h"
#include "title_screen.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

static int checks;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "title_events FAIL line %d: %s\n", __LINE__, #x); exit(1); } checks++; } while (0)

/* ------------------------------------------------------------------ fakes */
typedef struct { float x, y, origin_x, w; int style, font_px; unsigned color; char text[160]; } drawn_t;
typedef struct { float x, y, w, h; } win_t;
typedef struct { float x, y, w, h; unsigned color; } rect_t;
#define MAX 256
static drawn_t g_text[MAX];
static win_t g_win[16];
static rect_t g_rect[32];
static int n_text, n_win, n_rect, g_which, n_selects;
static float g_char_w = 6.0f;   /* the fake font's width of one character, set per run */
static ui_screen* g_top;
#define LIST_W 108.0f           /* the option list's window: the width of the real one with the title's entries */

void ui_set(ui_screen* s) { g_top = s; }
bool ui_space(ui_space_id sp) {
  const bool top = sp == UI_FIELD || sp == UI_FIELD_UI || sp == UI_TOP_CANVAS || sp == UI_TOP_CANVAS_UI || sp == UI_PHYS_TOP;
  return top == (g_which == 0);
}
void rr_rect(float x, float y, float w, float h, rr_color c) {
  if (n_rect < 32) g_rect[n_rect++] = (rect_t){x, y, w, h, (unsigned)c};
}
void ui_window(float x, float y, float w, float h, win_variant v) {
  (void)v;
  if (n_win < 16) g_win[n_win++] = (win_t){x, y, w, h};
}
void ui_play_select(void) { n_selects++; }
void ui_play_error(void) {}
text_opts text_defaults(void) { text_opts o; memset(&o, 0, sizeof o); o.chars = TEXT_ALL; return o; }
/* the small style is narrower than the others, as upstream's 8 px against its 16 px fonts */
static float width_of(text_style st, const char* s) { return (st == TS_INSTRUCTIONS_TEXT ? 0.8f : 1.0f) * g_char_w * (float)strlen(s); }
float text_width(text_style st, const char* s, const text_opts* o) { (void)o; return width_of(st, s); }
float text_draw(text_style st, float x, float y, const char* s, const text_opts* o) {
  if (n_text < MAX) {
    drawn_t* d = &g_text[n_text++];
    d->x = x; d->y = y; d->origin_x = o ? o->origin_x : 0; d->w = width_of(st, s); d->style = (int)st;
    d->font_px = o ? o->font_px : 0; d->color = o ? (unsigned)o->color : 0;
    snprintf(d->text, sizeof d->text, "%s", s);
  }
  return width_of(st, s);
}
bool img_has(const char* k) { (void)k; return false; }
void img_draw(const char* k, const char* f, float x, float y, float ox, float oy) { (void)k, (void)f, (void)x, (void)y, (void)ox, (void)oy; }
void field_border_draw(const char* k) { (void)k; }
void bgm_on_title(void) {}
const char* i18n_t(char* out, int n, const char* key, ...) { snprintf(out, (size_t)n, "%s", key); return out; }
const char* gm_enum_lower(gm_enum e, int value, char* out, int n) { (void)e, (void)value; snprintf(out, (size_t)n, "plains"); return out; }
/* the option list: the labels it was given (a test can read the entries) and, with g_pick >= 0, A chooses that entry; a tap is never on it */
static char g_labels[24][64];
static int g_nlabels, g_pick = -1, n_list_touches;
void optlist_init(optlist* l, const char* const* labels, int n) {
    memset(l, 0, sizeof *l);
    l->n = n;
    l->x = 319;
    l->w = LIST_W;
    l->chosen = -1;
    g_nlabels = n < 24 ? n : 24;
    for (int i = 0; i < g_nlabels; i++) snprintf(g_labels[i], sizeof g_labels[i], "%s", labels[i]);
}
bool optlist_input(optlist* l, ui_button b) {
    if (g_pick < 0 || b != BTN_ACTION) return false;
    l->chosen = g_pick;
    return true;
}
bool optlist_touch(optlist* l, float x, float y) { (void)l, (void)x, (void)y; n_list_touches++; return false; }
void optlist_draw(const optlist* l) { (void)l; }

void gc_run_set_events(struct gc_run *run, const gc_event_source *src) { (void)run, (void)src; }

/* ------------------------------------------------------------------ helpers */
static int64_t T(int64_t day, int h, int m, int s) { return day * 86400 + h * 3600 + m * 60 + s; }
static void draw(int which) {
    n_text = n_win = n_rect = 0;
    g_which = which;
    g_top->draw(g_top, which ? RR_BOTTOM : RR_TOP);
}
static bool has(const char* needle) {
    for (int i = 0; i < n_text; i++) if (strstr(g_text[i].text, needle)) return true;
    return false;
}
static const drawn_t* find(const char* exact) {
    for (int i = 0; i < n_text; i++) if (!strcmp(g_text[i].text, exact)) return &g_text[i];
    return NULL;
}
static float left_of(const drawn_t* d) { return d->origin_x > 0.5f ? d->x - d->w : d->x; }
static float right_of(const drawn_t* d) { return d->origin_x > 0.5f ? d->x : d->x + d->w; }

/* the sizes that read on the console: Emerald at 16 px (the summary styles, the option list's) and the pixel font at 8 px; nothing else, and no size override
 * apart from the logo stand-in's */
static void check_readable_styles(void) {
    for (int i = 0; i < n_text; i++) {
        const drawn_t* d = &g_text[i];
        if (!strcmp(d->text, "PokeRogue")) continue;   /* the logo stand-in */
        CHECK(d->style == TS_INSTRUCTIONS_TEXT || d->style == TS_SUMMARY_GOLD || d->style == TS_SUMMARY_BLUE || d->style == TS_SUMMARY_GRAY);
        CHECK(d->font_px == 0);
    }
}

/* every text of the bottom screen lies inside the EVENTS window, which ends before the option list's window begins; two texts on one line do not run into each other */
static void check_panel_geometry(void) {
    CHECK(n_win == 1);
    const win_t w = g_win[0];
    CHECK(w.x >= 0 && w.x + w.w + 4 <= 319 - LIST_W);   /* at least a gap of 4 to the option list's window */
    CHECK(w.y >= -240 && w.y + w.h <= 0);
    for (int i = 0; i < n_text; i++) {
        const drawn_t* d = &g_text[i];
        if (left_of(d) < w.x + 8 - 0.01f || right_of(d) > w.x + w.w - 8 + 0.01f) {
            fprintf(stderr, "text \"%s\" at %.1f..%.1f is outside the window %.1f..%.1f\n", d->text, left_of(d), right_of(d), w.x + 8, w.x + w.w - 8);
            exit(1);
        }
        CHECK(d->y >= w.y && d->y + 8 <= w.y + w.h);
        for (int k = 0; k < i; k++) {
            const drawn_t* p = &g_text[k];
            if (p->y > d->y + 3 || p->y < d->y - 3) continue;   /* another line */
            CHECK(right_of(p) + 2 <= left_of(d) || right_of(d) + 2 <= left_of(p));
        }
    }
    for (int i = 0; i < n_rect; i++) {   /* the highlight and the rule lie inside the window (the screen's own black fill is not one of them) */
        if (g_rect[i].w >= 320) continue;
        CHECK(g_rect[i].x >= w.x && g_rect[i].x + g_rect[i].w <= w.x + w.w);
        CHECK(g_rect[i].y >= w.y && g_rect[i].y + g_rect[i].h <= w.y + w.h);
    }
    check_readable_styles();
}

/* the top screen: one window in the field (UI_FIELD: 320x180), every text inside it */
static void check_card_geometry(void) {
    CHECK(n_win == 1);
    const win_t w = g_win[0];
    CHECK(w.x >= 0 && w.x + w.w <= 320 && w.y >= 0 && w.y + w.h <= 180);
    CHECK(w.y >= 41);   /* under the logo (8 px from the top, 33 px high) */
    for (int i = 0; i < n_text; i++) {
        const drawn_t* d = &g_text[i];
        if (!strcmp(d->text, "PokeRogue")) continue;   /* the logo stand-in */
        if (left_of(d) < w.x + 8 - 0.01f || right_of(d) > w.x + w.w - 8 + 0.01f) {
            fprintf(stderr, "text \"%s\" at %.1f..%.1f is outside the window %.1f..%.1f\n", d->text, left_of(d), right_of(d), w.x + 8, w.x + w.w - 8);
            exit(1);
        }
        CHECK(d->y >= w.y && d->y + 8 <= w.y + w.h);
        for (int k = 0; k < i; k++) {
            const drawn_t* p = &g_text[k];
            if (!strcmp(p->text, "PokeRogue") || p->y > d->y + 3 || p->y < d->y - 3) continue;
            CHECK(right_of(p) + 2 <= left_of(d) || right_of(d) + 2 <= left_of(p));
        }
    }
    check_readable_styles();
}

static int n_chosen = -1, g_choice;
static void on_choose(title_choice c, void* arg) { (void)arg; g_choice = (int)c; n_chosen++; }

/* the events of the shipped table at day 20773, 12:00, in the order the list shows them */
static const char *const ORDER[13] = {"Delibirdy Day", "Voucher Plus Day", "Lucky Catch", "Sweet Tooth", "Waiting Room", "Snowy Town",
                                      "Shiny Trainers", "Lucky Species Hour", "Charm Hour", "Golden Hour", "Fusion Day", "Candy Jar Day", "Shiny Day"};

/* the picked event: the name in the top window (the one text drawn in the gold or blue summary style) and its place, as the counter says it */
static const char* picked_name(void) {
    draw(0);
    for (int i = 0; i < n_text; i++)
        if (g_text[i].style == TS_SUMMARY_GOLD || g_text[i].style == TS_SUMMARY_BLUE) return g_text[i].text;
    return "";
}
static bool press(ui_button b) { return g_top->input(g_top, b); }

int main(void) {
    title_args a = {true, -1, on_choose, NULL};
    title_screen_open(&a);
    CHECK(g_top != NULL);

    /* the entries: Settings (upstream's own "Game Settings" string) follows the Pokedex and comes before the Football Playoff; choosing it says TITLE_SETTINGS */
    {
        int dex = -1, set = -1, foot = -1;
        for (int i = 0; i < g_nlabels; i++) {
            if (!strcmp(g_labels[i], "menuUiHandler:pokedex")) dex = i;
            if (!strcmp(g_labels[i], "menuUiHandler:gameSettings")) set = i;
            if (!strcmp(g_labels[i], "Football Playoff")) foot = i;
        }
        CHECK(dex >= 0 && set == dex + 1 && foot == set + 1);
        int n_set = 0;
        for (int i = 0; i < g_nlabels; i++) n_set += !strcmp(g_labels[i], "menuUiHandler:gameSettings");
        CHECK(n_set == 1);
        g_pick = set;
        CHECK(g_top->input(g_top, BTN_ACTION));
        CHECK(n_chosen == 0 && g_choice == TITLE_SETTINGS);
        g_pick = -1;
    }

    /* the Hall of Fame follows Run History (lorenzo 2026-12-26); choosing it says TITLE_HALL_OF_FAME and nothing else */
    {
        int his = -1, hof = -1, n_hof = 0;
        for (int i = 0; i < g_nlabels; i++) {
            if (!strcmp(g_labels[i], "menu:runHistory")) his = i;
            if (!strcmp(g_labels[i], "Hall of Fame")) { hof = i; n_hof++; }
        }
        CHECK(his >= 0 && n_hof == 1 && hof == his + 1);
        const int before = n_chosen;
        g_pick = hof;
        CHECK(g_top->input(g_top, BTN_ACTION));
        CHECK(n_chosen == before + 1 && g_choice == TITLE_HALL_OF_FAME);
        g_pick = -1;
    }

    /* day 20773, 12:00: six open (all closing at midnight), six coming within a day, one later: all thirteen on one list, no pages */
    eh_use_fixed_clock(T(20773, 12, 0, 0));
    for (int pass = 0; pass < 3; pass++) {
        g_char_w = pass == 0 ? 6.0f : pass == 1 ? 9.0f : 12.0f;   /* a narrow and two wide fonts: the same boxes hold at all, by cutting the text */
        draw(1);
        CHECK(find("EVENTS") != NULL);
        CHECK(find("6 on now") != NULL);
        CHECK(find("ON NOW") != NULL && find("COMING UP") != NULL && find("LATER") != NULL);
        CHECK(pass ? has("Left") : find("Left / Right: details") != NULL);   /* the wide fonts cut it */
        CHECK(!has("1/") && !has("2/"));                   /* nothing is paged */
        if (pass == 0) {
            for (int i = 0; i < 13; i++) CHECK(find(ORDER[i]) != NULL);
            CHECK(find("12 h") != NULL && find("today 13:00") != NULL && find("tomorrow 00:00") != NULL && find("in 2 days") != NULL);
            /* top to bottom: the groups' labels and rows in order, a row's line 11 px under the last, the label 10 above its first row */
            float y = find("ON NOW")->y;
            for (int i = 0; i < 13; i++) {
                const float ny = find(ORDER[i])->y;
                if (i == 0) CHECK(ny == y + 10);
                else if (i == 6) CHECK(ny == find("COMING UP")->y + 10 && find("COMING UP")->y == find(ORDER[5])->y + 11);
                else if (i == 12) CHECK(ny == find("LATER")->y + 10 && find("LATER")->y == find(ORDER[11])->y + 11);
                else CHECK(ny == find(ORDER[i - 1])->y + 11);
            }
            CHECK(find(ORDER[0])->x == find(ORDER[12])->x);   /* one column of names */
            /* where the header, the first label and the hint stand in the window (-236..-4 of the bottom screen's UI space), and the sides the texts keep */
            CHECK(find("EVENTS")->y == -229 && find("EVENTS")->x == 16);
            CHECK(find("6 on now")->y == -223 && find("6 on now")->x == 4 + g_win[0].w - 12 && find("6 on now")->origin_x == 1.0f);
            CHECK(find("ON NOW")->y == -203 && find("ON NOW")->x == 16);
            CHECK(find("Left / Right: details")->y == -20 && find("Left / Right: details")->x == 16);
            CHECK(g_win[0].x == 4 && g_win[0].y == -236 && g_win[0].h == 232 && g_win[0].w == 319 - LIST_W - 6 - 4);
            CHECK(find("today 13:00")->y == find("Shiny Trainers")->y && find("12 h")->y == find(ORDER[0])->y);   /* a row's time is on its name's line */
            CHECK(find("12 h")->origin_x == 1.0f && find("12 h")->x == find("6 on now")->x && find("today 13:00")->x == find("12 h")->x);
            /* the colours: open green, coming blue, later grey; names white (the style's own) except the later ones */
            CHECK(find("12 h")->color == RR_RGBA(0x98, 0xe8, 0x98, 255) && find("ON NOW")->color == RR_RGBA(0x98, 0xe8, 0x98, 255) && find("6 on now")->color == RR_RGBA(0x98, 0xe8, 0x98, 255));
            CHECK(find("today 13:00")->color == RR_RGBA(0x88, 0xc8, 0xf0, 255) && find("COMING UP")->color == RR_RGBA(0x88, 0xc8, 0xf0, 255));
            CHECK(find("in 2 days")->color == RR_RGBA(0xb0, 0xb0, 0xb0, 255) && find("LATER")->color == RR_RGBA(0xb0, 0xb0, 0xb0, 255) && find("Shiny Day")->color == RR_RGBA(0xb0, 0xb0, 0xb0, 255));
            CHECK(find("Lucky Catch")->color == 0 && find("Charm Hour")->color == 0);
            CHECK(find("Left / Right: details")->color == RR_RGBA(0xb0, 0xb0, 0xb0, 255));
            /* the rule under the header: one pixel, the window's width less 8 px each side; the highlight the same width, a row tall */
            int n_rule = 0;
            for (int i = 0; i < n_rect; i++)
                if (g_rect[i].h == 1) { n_rule++; CHECK(g_rect[i].x == g_win[0].x + 8 && g_rect[i].w == g_win[0].w - 16 && g_rect[i].y == -236 + 26); }
            CHECK(n_rule == 1);
            for (int i = 0; i < n_rect; i++)
                if (g_rect[i].h == 11) CHECK(g_rect[i].x == g_win[0].x + 8 && g_rect[i].w == g_win[0].w - 16);
        }
        check_panel_geometry();
        /* the highlight is behind the picked row (the first, when nothing is picked): one rectangle, a row tall, 2 px above its text */
        int n_hl = 0;
        for (int i = 0; i < n_rect; i++)
            if (g_rect[i].h == 11) {
                n_hl++;
                if (pass == 0) CHECK(g_rect[i].y == find(ORDER[0])->y - 2);
            }
        CHECK(n_hl == 1);
        /* five seconds on, a minute on: the list is the same (nothing turns by itself) */
        char before[16][160];
        const int nb = n_text < 16 ? n_text : 16;
        for (int i = 0; i < nb; i++) snprintf(before[i], sizeof before[i], "%s", g_text[i].text);
        eh_use_fixed_clock(T(20773, 12, 0, 5));
        draw(1);
        for (int i = 0; i < nb; i++) CHECK(!strcmp(before[i], g_text[i].text));
        eh_use_fixed_clock(T(20773, 12, 0, 0));
    }
    g_char_w = 6.0f;

    /* the top screen: the first row's event (nothing is picked yet) in one window under the logo */
    draw(0);
    CHECK(has("Delibirdy Day") && find("1/13") != NULL);
    CHECK(find("On now: closes at 00:00, in 12 h") != NULL);
    CHECK(find("Delibird-y is common, +1 charm") != NULL);
    CHECK(find("Comes: Every 3 days, all day") != NULL);
    CHECK(find("Delibirdy Day")->style == TS_SUMMARY_GOLD);   /* an open event in gold */
    CHECK(find("On now: closes at 00:00, in 12 h")->color != 0);
    check_card_geometry();
    /* the window under the logo: 288x88 at (16, 62); name, counter, status, rule, what it changes, how often */
    CHECK(g_win[0].x == 16 && g_win[0].y == 62 && g_win[0].w == 288 && g_win[0].h == 88);
    CHECK(find("Delibirdy Day")->x == 28 && find("Delibirdy Day")->y == 69);
    CHECK(find("1/13")->x == 292 && find("1/13")->y == 74 && find("1/13")->origin_x == 1.0f && find("1/13")->color == RR_RGBA(0xb0, 0xb0, 0xb0, 255));
    CHECK(find("On now: closes at 00:00, in 12 h")->x == 28 && find("On now: closes at 00:00, in 12 h")->y == 90);
    CHECK(find("On now: closes at 00:00, in 12 h")->color == RR_RGBA(0x98, 0xe8, 0x98, 255));
    CHECK(find("Delibird-y is common, +1 charm")->x == 28 && find("Delibird-y is common, +1 charm")->y == 110 && find("Delibird-y is common, +1 charm")->color == 0);
    CHECK(find("Comes: Every 3 days, all day")->x == 28 && find("Comes: Every 3 days, all day")->y == 129);
    CHECK(find("Comes: Every 3 days, all day")->color == RR_RGBA(0xb0, 0xb0, 0xb0, 255));
    {
        int n_rule = 0;
        for (int i = 0; i < n_rect; i++)
            if (g_rect[i].h == 1) { n_rule++; CHECK(g_rect[i].x == 24 && g_rect[i].w == 272 && g_rect[i].y == 103); }
        CHECK(n_rule == 1);
    }
    for (int pass = 0; pass < 3; pass++) {   /* wide fonts cut the lines to the window */
        g_char_w = pass == 0 ? 6.0f : pass == 1 ? 9.0f : 12.0f;
        draw(0);
        check_card_geometry();
    }
    g_char_w = 12.0f;
    draw(0);
    CHECK(has(".."));
    g_char_w = 14.0f;   /* so wide that even the longest name (Lucky Species Hour, picked at 16:30) has to be cut in the top window */
    eh_use_fixed_clock(T(20773, 16, 30, 0));
    draw(0);
    CHECK(!has("Lucky Species Hour") && has("Lucky Species"));
    check_card_geometry();
    eh_use_fixed_clock(T(20773, 12, 0, 0));
    g_char_w = 6.0f;

    /* absurdly wide letters: not even a name's first letter fits beside its time, so each name is its first letter and "..", and the names still do
     * not run into the times */
    g_char_w = 30.0f;
    draw(1);
    CHECK(find("Shiny Trainers") == NULL && find("Lucky Species Hour") == NULL && find("..") != NULL);   /* beside a long time not even one letter fits: just ".." */
    CHECK(find("D..") != NULL && find("V..") != NULL && find("L..") != NULL && find("S..") != NULL && find("W..") != NULL);
    for (int i = 0; i < n_text; i++) {
        const drawn_t* tm = &g_text[i];
        if (strcmp(tm->text, "12 h")) continue;   /* the times of the open rows (the others are wider than the window at this size, whatever is done) */
        for (int k = 0; k < n_text; k++) {
            const drawn_t* nm = &g_text[k];
            if (k != i && nm->origin_x < 0.5f && nm->y == tm->y && nm->x == 16) CHECK(right_of(nm) + 2 <= left_of(tm));
        }
    }
    g_char_w = 6.0f;

    /* the picking: RIGHT and R go on, LEFT and L go back, round the ends */
    n_selects = 0;
    CHECK(press(BTN_RIGHT));
    CHECK(!strcmp(picked_name(), "Voucher Plus Day") && find("2/13") != NULL);
    CHECK(find("Opens today at 13:00, in 1 h") == NULL && find("On now: closes at 00:00, in 12 h") != NULL);
    CHECK(find("Comes: Every 2 days, all day") != NULL);
    CHECK(n_selects == 1);                                   /* the select sound, as the option list's cursor makes it */
    CHECK(press(BTN_CYCLE_SHINY));
    CHECK(!strcmp(picked_name(), "Lucky Catch") && find("3/13") != NULL);
    CHECK(press(BTN_CYCLE_FORM));
    CHECK(!strcmp(picked_name(), "Voucher Plus Day"));
    CHECK(press(BTN_LEFT));
    CHECK(!strcmp(picked_name(), "Delibirdy Day"));
    CHECK(press(BTN_LEFT));                                  /* the first, back: the last */
    CHECK(!strcmp(picked_name(), "Shiny Day") && find("13/13") != NULL);
    CHECK(find("Opens in 2 days, at 00:00") != NULL && find("Wild shiny odds x2") != NULL && find("Comes: Every 3 days, all day") != NULL);
    CHECK(find("Shiny Day")->style == TS_SUMMARY_BLUE);      /* one that is not open in blue */
    CHECK(n_selects == 5);
    check_card_geometry();
    CHECK(press(BTN_RIGHT));                                 /* the last, on: the first */
    CHECK(!strcmp(picked_name(), "Delibirdy Day"));
    /* the highlight follows the pick on the list */
    CHECK(press(BTN_RIGHT));
    draw(1);
    {
        int n_hl = 0;
        for (int i = 0; i < n_rect; i++)
            if (g_rect[i].h == 11) { n_hl++; CHECK(g_rect[i].y == find("Voucher Plus Day")->y - 2); }
        CHECK(n_hl == 1);
    }
    /* the other buttons are not the picking's: the option list gets them, and the pick stays */
    g_pick = 3;
    CHECK(press(BTN_ACTION));
    CHECK(g_choice == TITLE_HISTORY);   /* the choice went to the option list (entry 3), not to the picking */
    g_pick = -1;
    CHECK(!press(BTN_CANCEL) && !press(BTN_UP) && !press(BTN_DOWN));
    CHECK(!strcmp(picked_name(), "Voucher Plus Day"));

    /* a tap on a row picks it; on a label, the header, outside the list's window or below the rows it picks nothing and goes on to the option list */
    draw(1);
    {
        const float ty = find("Charm Hour")->y;
        n_selects = 0;
        n_list_touches = 0;
        CHECK(g_top->touch(g_top, 30, ty + 240 + 3));
        CHECK(!strcmp(picked_name(), "Charm Hour") && n_selects == 1 && n_list_touches == 0);
        draw(1);
        CHECK(!g_top->touch(g_top, 30, find("COMING UP")->y + 240 + 2));      /* a label */
        CHECK(!g_top->touch(g_top, 30, find("EVENTS")->y + 240 + 2));         /* the header */
        CHECK(!g_top->touch(g_top, 250, ty + 240 + 3));                       /* beside the panel, on the option list's side */
        CHECK(!g_top->touch(g_top, 2, ty + 240 + 3));                         /* left of the panel, on the screen's edge */
        CHECK(!g_top->touch(g_top, 30, 239));                                 /* below the rows */
        CHECK(n_list_touches == 5 && n_selects == 1);
        CHECK(!strcmp(picked_name(), "Charm Hour"));
        draw(1);
        CHECK(g_top->touch(g_top, 30, find("Shiny Day")->y + 240 + 9));        /* the last pixel row of a row counts... */
        CHECK(!strcmp(picked_name(), "Shiny Day"));
        draw(1);
        CHECK(!g_top->touch(g_top, 30, find("Delibirdy Day")->y + 240 - 2));   /* ...and the one above the first row does not (it is the label's) */
        CHECK(g_top->touch(g_top, 30, find("Delibirdy Day")->y + 240 - 1));    /* ...and the first one does */
        CHECK(!strcmp(picked_name(), "Delibirdy Day"));
    }

    /* the pick is the EVENT, not a place on the list: Charm Hour picked at 12:00 (coming up, 9th) is still the picked one when it opens at 18:00 (on now, first) */
    draw(1);
    CHECK(g_top->touch(g_top, 30, find("Charm Hour")->y + 240 + 3));
    CHECK(!strcmp(picked_name(), "Charm Hour") && find("9/13") != NULL && find("Opens today at 18:00, in 6 h") != NULL);
    eh_use_fixed_clock(T(20773, 18, 30, 0));
    CHECK(!strcmp(picked_name(), "Charm Hour") && find("1/13") != NULL && find("On now: closes at 19:00, in 30 min") != NULL);
    CHECK(find("Charm Hour")->style == TS_SUMMARY_GOLD);
    draw(1);
    {
        int n_hl = 0;
        for (int i = 0; i < n_rect; i++)
            if (g_rect[i].h == 11) { n_hl++; CHECK(g_rect[i].y == find("Charm Hour")->y - 2); }
        CHECK(n_hl == 1);
    }
    eh_use_fixed_clock(T(20773, 12, 0, 0));

    /* a new title starts with nothing picked */
    title_screen_open(&a);
    CHECK(!strcmp(picked_name(), "Delibirdy Day") && find("1/13") != NULL);

    /* the top window follows the clock: 13:30, Shiny Trainers closes first and is the first row */
    eh_use_fixed_clock(T(20773, 13, 30, 0));
    CHECK(!strcmp(picked_name(), "Shiny Trainers"));
    CHECK(find("On now: closes at 14:00, in 30 min") != NULL && find("Trainer shiny chance 1 in 10") != NULL && find("Comes: Every day, 13:00 - 14:00") != NULL);
    check_card_geometry();
    draw(1);
    CHECK(find("7 on now") != NULL && find("30 min") != NULL);
    check_panel_geometry();
    /* the longest name of the table, at the hour it is first: cut in a wide font, whole in a narrow one */
    eh_use_fixed_clock(T(20773, 16, 30, 0));
    g_char_w = 6.0f;
    CHECK(!strcmp(picked_name(), "Lucky Species Hour"));
    g_char_w = 12.0f;
    draw(0);
    CHECK(has("Lucky Species"));
    check_card_geometry();
    g_char_w = 6.0f;

    /* a clock that cannot be read: said on both screens, nothing to pick */
    eh_use_fixed_clock(-1);
    draw(0);
    CHECK(has("No event today") && has("The console clock cannot be read."));
    CHECK(n_win == 1 && g_win[0].h < 60);   /* a short window */
    check_card_geometry();
    draw(1);
    CHECK(find("EVENTS") != NULL && has("The console clock cannot be read."));
    CHECK(!has("ON NOW") && !has("Left / Right"));
    check_panel_geometry();
    CHECK(!press(BTN_LEFT) && !press(BTN_RIGHT) && !press(BTN_CYCLE_FORM) && !press(BTN_CYCLE_SHINY));
    CHECK(!g_top->touch(g_top, 30, -204 + 240 + 5));
    CHECK(find("The console clock cannot be read.")->y == -236 + 32 + 4 && find("The console clock cannot be read.")->x == 16);

    eh_use_live_clock();
    printf("title_events: %d checks, 0 failures\n", checks);
    return 0;
}

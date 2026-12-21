#ifndef FOOTBALL_DRAFT_H
#define FOOTBALL_DRAFT_H
#include <stdbool.h>
#include "football_roster.h"
#include "ui.h"
/* The draft screen's list (lorenzo 2026-12-21: "in the draft menu there is no way to quickly access a pokemon, sort them out, only select some", "the typing-boosted stats aren't
 * shown"). The bottom screen is the Pokedex's look: a Filter button, a sort button, the species as icons in a grid with their cost under each, the points and the buttons in a
 * bar; the top screen shows the species under the cursor with its types, ability, attributes and what weather and terrain do to it. The filter and sort model is
 * football_draft_list.h (host-tested); this file draws it and moves the cursor, the live screen (football_live_screen.c) owns the pick, the undo and the sounds.
 * The module keeps its state in one place and allocates its list in football_draft_open. */
typedef enum {
    FD_NONE,     /* nothing happened */
    FD_MOVED,    /* the cursor or the ability moved, the list or the sort changed */
    FD_REFUSED,  /* the press could not do anything (one ability only, an empty list) */
    FD_PICK,     /* the highlighted species is to be drafted (a tap on the cell that is already highlighted) */
    FD_MENU      /* the filter menu was opened */
} FootballDraftResult;
/* Builds the list of what the profile can draft. roster is the live roster (kept by pointer: its count, cost and picks decide what is shown as picked or too dear). */
bool football_draft_open(const gc_system *profile,const FootballRoster *roster);
void football_draft_close(void);
/* How many species the profile can draft, before any filter, and how many pass the filter. */
unsigned football_draft_total(void);
unsigned football_draft_shown(void);
/* The species under the cursor (0 when the filter shows none), and the starter it would be drafted as: with the ability that was cycled to. */
unsigned football_draft_species(void);
bool football_draft_starter(gc_starter *out);
/* The cost of the n cheapest species together. */
double football_draft_cheapest(unsigned n);
/* The roster changed (a pick or an undo): picked species, the points left and so the list. The cursor stays on its species, or at its place when that left the list. */
void football_draft_changed(void);
/* D-pad moves in the grid, L and R page, X opens the filter menu, Y steps the sort, SELECT or ZR steps the ability. */
FootballDraftResult football_draft_input(ui_button button);
/* A tap on the bottom screen: a button, a cell. A cell that is not the highlighted one is highlighted, the one that is highlighted is picked. */
FootballDraftResult football_draft_touch(float x,float y);
void football_draft_tick(float dt_ms);
/* `note` is a line that replaces the buttons' hint (the last refusal). */
void football_draft_draw_bottom(const char *note);
/* The species' name under the sprite, the right window and the tip bar; the live screen draws the header and the sprite's window. */
void football_draft_draw_top(void);
#endif

/* pc_screen: see pc_screen.h */
#include "pc_screen.h"

#include <stdio.h>
#include <string.h>

#include "fused_name.h"
#include "fusion_ops.h"
#include "i18n.h"
#include "menus.h"
#include "party_screen.h"
#include "rr.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

/* the places: 0-5 the party in its order, then the box row by row; both are six wide, so the cursor walks one 6 x 6 grid */
#define COLS 6
#define ROWS (1 + GC_BOX_SLOTS / COLS)
#define N_PLACES (COLS * ROWS)
#define CELL_W 32.0f
#define CELL_H 27.0f
#define GRID_X 8.0f
#define PARTY_Y -232.0f
#define PARTY_H 42.0f
#define BOX_Y (-240.0f + PARTY_H)
#define BOX_H 150.0f
#define GRID_W (2 * GRID_X + COLS * CELL_W)
#define INFO_LINES 9

static struct {
  gc_run* run;
  int cursor, carry; /* carry: the place the picked-up Pokemon came from, -1 = none */
  float t;
  char line[INFO_LINES][64]; /* what the Pokemon under the cursor is */
  char note[96];             /* said instead of the hints until the next button */
  void (*on_choice)(const gc_choice*, void*);
  void* arg;
} C = {.carry = -1};

static const char* const HINTS[2] = {"A: Choose", "B: Leave"};
static const char* const CARRY_HINTS[2] = {"A: Put here", "B: Put back"};

/* ------------------------------------------------------------------ the places */

static bool is_party(int place) { return place < COLS; }
/* the party index of a party place, -1 = nobody there */
static int member_at(int place) { return place < C.run->n_party ? C.run->party_order[place] : -1; }
static bool taken(int place) { return is_party(place) ? member_at(place) >= 0 : C.run->fm.box[place - COLS].species != 0; }

/* the Pokemon in a place as a party member would be; the box's is made from its record */
static const gc_mon* mon_at(int place) {
  static gc_mon boxed; /* 4 KB: off the 3DS stack */
  if (!taken(place)) return NULL;
  if (is_party(place)) return &C.run->party[member_at(place)];
  return gc_box_mon(C.run, place - COLS, &boxed) ? &boxed : NULL;
}

static float place_x(int place) { return GRID_X + (place % COLS) * CELL_W; }
static float place_y(int place) { return is_party(place) ? PARTY_Y - 1 : BOX_Y + 7 + (place / COLS - 1) * CELL_H; }

/* The Pokemon that can still fight in the party without `member` */
static int able_without(int member) {
  int n = 0;
  for (int i = 0; i < C.run->n_party; i++) n += i != member && C.run->party[i].b.hp > 0;
  return n;
}

static void describe(void) {
  memset(C.line, 0, sizeof C.line);
  const gc_mon* m = mon_at(C.cursor);
  if (!m) return;
  const pr_pokemon* p = &m->b;
  int items = 0;
  if (is_party(C.cursor)) {
    for (int i = 0; i < C.run->n_items; i++) items += C.run->items[i].pokemon_id == p->id && !C.run->items[i].detached;
  } else {
    const gc_item* held[GC_BOX_ITEMS];
    items = gc_box_held_items(C.run, C.cursor - COLS, held, GC_BOX_ITEMS);
  }
  mon_display_name(C.line[0], sizeof C.line[0], p->species, p->fusion_species, p->nickname);
  snprintf(C.line[1], sizeof C.line[1], "Lv.%d", (int)p->level);
  int8_t types[PR_MAX_TYPES];
  const int nt = pr_get_types(p, types, 0);
  /* one i18n name at a time: they share a few rotating buffers */
  if (nt > 0) snprintf(C.line[2], sizeof C.line[2], "%s", i18n_type_name(types[0]));
  if (nt > 1) snprintf(C.line[3], sizeof C.line[3], "%s", i18n_type_name(types[1]));
  snprintf(C.line[4], sizeof C.line[4], "Ability");
  snprintf(C.line[5], sizeof C.line[5], "%s", i18n_ability_name(p->base_ability));
  if (p->passive) {
    snprintf(C.line[6], sizeof C.line[6], "Passive");
    snprintf(C.line[7], sizeof C.line[7], "%s", i18n_ability_name(p->passive));
  }
  if (items) snprintf(C.line[8], sizeof C.line[8], "%d item%s", items, items == 1 ? "" : "s");
}

static void go_to(int place) {
  C.cursor = place;
  describe();
}

/* ------------------------------------------------------------------ choices */

static void choose(const gc_choice* c) {
  C.carry = -1;
  void (*const f)(const gc_choice*, void*) = C.on_choice;
  void* const arg = C.arg;
  ui_pop();
  if (f) f(c, arg);
}
static void choose3(int kind, int a, int b) {
  const gc_choice c = {.kind = (uint8_t)kind, .a = (int16_t)a, .b = (int16_t)b};
  choose(&c);
}
static void refuse(const char* note) {
  ui_play_error();
  snprintf(C.note, sizeof C.note, "%s", note);
}
static void op_done(const gc_choice* c, void* arg) {
  (void)arg;
  if (c) choose(c);
}

/* The Pokemon of place `from` goes to place `to`; one that is there takes its place */
static void move(int from, int to) {
  if (from == to) {
    C.carry = -1;
    return;
  }
  if (is_party(from) && is_party(to)) {
    if (!taken(to)) to = C.run->n_party - 1; /* past the last one: to the end */
    if (from != to && !gc_run_swap_party(C.run, from, to)) {
      refuse("These two can't trade places.");
      return;
    }
    choose(NULL);
    return;
  }
  if (!is_party(from) && !is_party(to)) {
    choose3(GC_CH_PC_MOVE, from - COLS, to - COLS);
    return;
  }
  const int in_party = is_party(from) ? from : to, in_box = (is_party(from) ? to : from) - COLS;
  const int member = member_at(in_party);
  const bool boxed = C.run->fm.box[in_box].species != 0;
  if (member >= 0 && boxed) choose3(GC_CH_PC_SWAP, member, in_box);
  else if (member < 0) choose3(GC_CH_PC_WITHDRAW, in_box, 0);
  else if (!able_without(member)) refuse("One that can fight has to stay with you.");
  else choose3(GC_CH_PC_DEPOSIT, member, in_box);
}

static void summary_closed(void* arg) { (void)arg; }

enum { DO_TAKE, DO_MOVE, DO_SUMMARY, DO_FUSE, DO_UNFUSE, DO_REVERSE, DO_RELEASE };
static int g_do[FOP_ANSWERS];

static void release_sure(int answer, void* arg) {
  (void)arg;
  if (answer == 0) choose3(GC_CH_PC_RELEASE, C.cursor - COLS, 0);
}

static void menu_done(int answer, void* arg) {
  (void)arg;
  if (answer < 0) return;
  const int at = C.cursor, member = is_party(at) ? member_at(at) : -1;
  switch (g_do[answer]) {
    case DO_TAKE:
      if (member >= 0) {
        if (gc_box_count(C.run) >= GC_BOX_SLOTS) refuse("The box is full.");
        else if (!able_without(member)) refuse("One that can fight has to stay with you.");
        else choose3(GC_CH_PC_DEPOSIT, member, -1);
      } else if (C.run->n_party >= COLS) refuse("Your party is full.");
      else choose3(GC_CH_PC_WITHDRAW, at - COLS, 0);
      break;
    case DO_MOVE:
      C.carry = at;
      break;
    case DO_SUMMARY:
      ps_open_summary(C.run, mon_at(at), summary_closed, NULL);
      break;
    case DO_FUSE:
      fop_fuse(C.run, member, op_done, NULL);
      break;
    case DO_UNFUSE:
      fop_unfuse(C.run, member, op_done, NULL);
      break;
    case DO_REVERSE:
      fop_reverse(C.run, member, op_done, NULL);
      break;
    case DO_RELEASE: {
      char q[160];
      snprintf(q, sizeof q, "Release %s? It will be gone for good.", C.line[0]);
      fop_ask(q, (const char*[]){"Release", "Go back"}, 2, release_sure, NULL);
      break;
    }
  }
}

static void open_menu(void) {
  const gc_mon* m = mon_at(C.cursor);
  if (!m) return;
  const char* l[FOP_ANSWERS];
  int n = 0;
#define ADD(what, text) (g_do[n] = (what), l[n++] = (text))
  const bool party = is_party(C.cursor);
  ADD(DO_TAKE, party ? "Deposit" : "Withdraw");
  ADD(DO_MOVE, "Move");
  ADD(DO_SUMMARY, "Summary");
  if (party && m->b.fusion_species) {
    ADD(DO_UNFUSE, "Unfuse");
    ADD(DO_REVERSE, "Reverse");
  } else if (party) ADD(DO_FUSE, "Fuse");
  if (!party) ADD(DO_RELEASE, "Release");
#undef ADD
  char q[160];
  snprintf(q, sizeof q, "What will you do with %s?", C.line[0]);
  fop_ask(q, l, n, menu_done, NULL);
}

static void leave_sure(int yes, void* arg) {
  (void)arg;
  if (yes) choose3(GC_CH_SKIP, 0, 0);
  else C.note[0] = 0;
}

/* ------------------------------------------------------------------ the screen */

static bool pc_input(ui_screen* s, ui_button b) {
  (void)s;
  C.note[0] = 0;
  const int x = C.cursor % COLS, y = C.cursor / COLS;
  switch (b) {
    case BTN_LEFT: go_to(y * COLS + (x + COLS - 1) % COLS); ui_play_select(); return true;
    case BTN_RIGHT: go_to(y * COLS + (x + 1) % COLS); ui_play_select(); return true;
    case BTN_UP: go_to((y + ROWS - 1) % ROWS * COLS + x); ui_play_select(); return true;
    case BTN_DOWN: go_to((y + 1) % ROWS * COLS + x); ui_play_select(); return true;
    case BTN_ACTION:
      if (ui_input_repeating()) return true; /* the press that closed a menu, still held */
      if (C.carry >= 0) {
        ui_play_select();
        move(C.carry, C.cursor);
      } else if (taken(C.cursor)) {
        ui_play_select();
        open_menu();
      }
      return true;
    case BTN_CANCEL:
    case BTN_MENU:
      if (ui_input_repeating()) return true;
      ui_play_select();
      if (C.carry >= 0) {
        go_to(C.carry);
        C.carry = -1;
        return true;
      }
      snprintf(C.note, sizeof C.note, "Leave the PC?");
      ui_push_confirm(leave_sure, NULL);
      return true;
    default:
      return false;
  }
}

static void pc_update(ui_screen* s, float dt) {
  (void)s;
  mui_tick(dt); /* the icons are menus' images: their loads and retries run on its clock */
  C.t += dt;
}

/* What an icon is drawn from, straight from the record: no Pokemon is worked out for it */
static void icon_of(int place, menu_mon* m) {
  memset(m, 0, sizeof *m);
#define TAKE(p, g) (m->species = (p)->species, m->form = (p)->form, m->gender = (p)->gender, m->shiny = (p)->shiny, m->variant = (g)->variant, \
                    m->fusion = (p)->fusion_species != 0, m->fusion_species = (p)->fusion_species, m->fusion_form = (p)->fusion_form, \
                    m->fusion_gender = (p)->fusion_gender, m->fusion_shiny = (g)->fusion_shiny, m->fusion_variant = (g)->fusion_variant)
  if (is_party(place)) {
    const gc_mon* g = &C.run->party[member_at(place)];
    TAKE(&g->b, g);
  } else {
    const gc_stored* g = &C.run->fm.box[place - COLS];
    TAKE(g, g);
  }
#undef TAKE
}

static void draw_icon(int place, float x, float y) {
  static menu_mon m;
  icon_of(place, &m);
  const bool fainted = is_party(place) && C.run->party[member_at(place)].b.hp <= 0;
  menu_draw_icon_tinted(&m, x, y, 0.5f, 0.5f, 0.8f, fainted ? RR_RGBA(255, 255, 255, 110) : RR_RGBA(255, 255, 255, 255));
}

static void pc_draw(ui_screen* s, rr_screen which) {
  (void)s;
  if (which != RR_BOTTOM) return;
  if (ui_space(UI_PHYS_BOTTOM)) rr_rect(0, 0, 320, 240, RR_RGBA(0x10, 0x10, 0x18, 255));
  if (!ui_space(UI_BOTTOM_UI)) return;
  ui_window(0, -240, GRID_W, PARTY_H, WIN_NORMAL);
  ui_window(0, BOX_Y, GRID_W, BOX_H, WIN_NORMAL);
  ui_window(GRID_W, -240, 320 - GRID_W, PARTY_H + BOX_H, WIN_NORMAL);
  ui_window(0, -48, 320, 48, WIN_NORMAL);
  /* the place under the cursor, and the one a carried Pokemon came from */
  if (C.carry >= 0) rr_rect(place_x(C.carry), place_y(C.carry), CELL_W, CELL_H, RR_RGBA(248, 208, 80, 70));
  rr_rect(place_x(C.cursor), place_y(C.cursor), CELL_W, CELL_H, RR_RGBA(255, 255, 255, 80));
  for (int i = 0; i < N_PLACES; i++)
    if (i != C.carry && taken(i)) draw_icon(i, place_x(i) + CELL_W / 2, place_y(i) + CELL_H / 2);
  if (C.carry >= 0) draw_icon(C.carry, place_x(C.cursor) + CELL_W / 2, place_y(C.cursor) + CELL_H / 2 - 6);

  static const float LINE_Y[INFO_LINES] = {-232, -216, -200, -184, -164, -148, -128, -112, -92};
  text_opts o = text_defaults();
  o.wrap_w = 320 - GRID_W - 14;
  o.max_lines = 1;
  for (int i = 0; i < INFO_LINES; i++)
    if (C.line[i][0]) text_draw(i == 4 || i == 6 ? TS_SHADOW_TEXT : TS_WINDOW, GRID_W + 8, LINE_Y[i], C.line[i], &o);

  char count[64];
  snprintf(count, sizeof count, "Party %d/%d   PC %d/%d", C.run->n_party, COLS, gc_box_count(C.run), GC_BOX_SLOTS);
  text_draw(TS_WINDOW, 12, -39, count, NULL);
  const char* const* hints = C.carry >= 0 ? CARRY_HINTS : HINTS;
  if (C.note[0]) text_draw(TS_WINDOW, 12, -23, C.note, NULL);
  else for (int i = 0; i < 2; i++) text_draw(TS_WINDOW, hint_x(TS_WINDOW, 12, hints, i), -23, hints[i], NULL);
}

/* A tap on a place puts the cursor there; on the place it is on already, or with a Pokemon in hand, it is A */
static bool pc_touch(ui_screen* s, float x, float y) {
  const float uy = ui_bottom_ui_y(y);
  if (uy >= -26) {
    const int hint = C.note[0] ? -1 : hint_at(TS_WINDOW, 12, C.carry >= 0 ? CARRY_HINTS : HINTS, 2, x);
    return hint >= 0 && pc_input(s, hint == 0 ? BTN_ACTION : BTN_CANCEL);
  }
  for (int i = 0; i < N_PLACES; i++) {
    if (x < place_x(i) || x >= place_x(i) + CELL_W || uy < place_y(i) || uy >= place_y(i) + CELL_H) continue;
    if (i == C.cursor || C.carry >= 0) {
      go_to(i);
      return pc_input(s, BTN_ACTION);
    }
    C.note[0] = 0;
    ui_play_select();
    go_to(i);
    return true;
  }
  return false;
}

static ui_screen g_screen = {.name = "pc", .flags = UI_OVERLAY, .input = pc_input, .update = pc_update, .draw = pc_draw, .touch = pc_touch};

void pc_open(gc_run* run, bool fresh, void (*on_choice)(const gc_choice*, void*), void* arg) {
  C.run = run;
  C.carry = -1;
  C.note[0] = 0;
  C.on_choice = on_choice;
  C.arg = arg;
  go_to(fresh ? 0 : C.cursor);
  ui_push(&g_screen);
}

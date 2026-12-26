/* pc_screen: see pc_screen.h */
#include "pc_screen.h"

#include <stdio.h>
#include <string.h>

#include "fused_name.h"
#include "fusion_design_screen.h"
#include "fusion_ops.h"
#include "i18n.h"
#include "menus.h"
#include "mui.h"
#include "party_screen.h"
#include "pr_enums.h"
#include "rr.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

/* the places: 0-5 the party in its order, then the box row by row; both are six wide, so the cursor walks one 6 x 6 grid */
#define COLS 6
#define ROWS (1 + GC_BOX_SLOTS / COLS)
#define N_PLACES (COLS * ROWS)
/* The bottom screen is the places, wide enough for the icons at their own size (40 x 30; lorenzo, 2026-12-23: at 0.8 in Infinite Fusion's 24 px places they
 * could not be made out), over one line of hints; what the Pokemon under the cursor is goes on the top screen. The backdrop, the box's wallpaper and the
 * hand come from the optional ifui.pak (assets-pipeline/infinite-fusion/if_ui.py, which lays the backdrop out for these numbers); without it: windows and
 * a bright place */
#define CELL_W 52.0f
#define CELL_H 34.0f
#define GRID_X 4.0f
#define PARTY_Y -239.0f
#define PARTY_H 36.0f
#define BOX_Y -204.0f
#define BOX_H 172.0f
#define HINT_H 32.0f
/* the top screen, in its own pixels */
#define INFO_W 196.0f
#define PIC_Y 91.0f /* the middle of the picture's frame */
#define PIC_MOST 116.0f
#define PLATE_X 206.0f
#define PLATE_W 184.0f
#define COUNT_Y 36.0f
#define COUNT_H 30.0f
#define MOVES_Y 76.0f
#define MOVES_H 110.0f
#define PIC_WAIT_MS 200.0f      /* the picture is loaded once the cursor has rested: it reads the card */
#define MOVE_LINES 4
#define INFO_LINES (6 + MOVE_LINES)
enum { L_NAME, L_LEVEL, L_TYPES, L_ABILITY, L_PASSIVE, L_ITEMS, L_MOVE };

static struct {
  gc_run* run;
  int cursor, carry; /* carry: the place the picked-up Pokemon came from, -1 = none */
  float t, rest;     /* ms: since the screen came up, since the cursor moved */
  float pic_t0;      /* ui_real_now() when the picture was read: its frames run on real time, not the game speed (ui.h) */
  menu_sprite pic;   /* the Pokemon under the cursor; one at a time is loaded */
  bool pic_tried;
  char line[INFO_LINES][64]; /* what the Pokemon under the cursor is */
  char note[96];             /* said instead of the hints until the next button */
  void (*on_choice)(const gc_choice*, void*);
  void* arg;
} C = {.carry = -1};

static const char* const HINTS[2] = {"A: choose", "B: leave"};
static const char* const CARRY_HINTS[2] = {"A: put here", "B: put back"};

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
static float place_y(int place) { return is_party(place) ? PARTY_Y : BOX_Y + 1 + (place / COLS - 1) * CELL_H; }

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
  if (nt > 0) snprintf(C.line[L_TYPES], sizeof C.line[0], "%s", i18n_type_name(types[0]));
  if (nt > 1) {
    const size_t at = strlen(C.line[L_TYPES]);
    snprintf(C.line[L_TYPES] + at, sizeof C.line[0] - at, " / %s", i18n_type_name(types[1]));
  }
  snprintf(C.line[L_ABILITY], sizeof C.line[0], "%s", i18n_ability_name(p->base_ability));
  if (p->passive) snprintf(C.line[L_PASSIVE], sizeof C.line[0], "%s", i18n_ability_name(p->passive));
  if (items) snprintf(C.line[L_ITEMS], sizeof C.line[0], "%d item%s", items, items == 1 ? "" : "s");
  for (int i = 0; i < MOVE_LINES; i++)
    if (p->moves[i]) snprintf(C.line[L_MOVE + i], sizeof C.line[0], "%s", i18n_move_name(p->moves[i]));
}

static void drop_picture(void) {
  menu_sprite_free(&C.pic);
  C.pic_tried = false;
  C.rest = 0;
}

static void go_to(int place) {
  C.cursor = place;
  drop_picture();
  describe();
}

/* ------------------------------------------------------------------ choices */

static void choose(const gc_choice* c) {
  C.carry = -1;
  drop_picture(); /* the field may be about to load the same one */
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

static void icon_of(int place, menu_mon* m);
static void design_closed(bool changed, void* arg) {
  (void)changed, (void)arg;
  drop_picture(); /* it comes back in the design chosen */
}
static void open_design(int place) {
  static menu_mon m;
  icon_of(place, &m);
  drop_picture();
  C.pic_tried = true; /* the picker has the one picture meanwhile */
  if (!fusion_design_open(&m, design_closed, NULL)) {
    drop_picture();
    refuse("There is no other design for this one.");
  }
}

enum { DO_TAKE, DO_MOVE, DO_SUMMARY, DO_FUSE, DO_UNFUSE, DO_REVERSE, DO_DESIGN, DO_RELEASE };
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
    case DO_DESIGN:
      open_design(at);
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
  if (m->b.fusion_species) ADD(DO_DESIGN, "Design"); /* always there: with nothing to choose it says so */
  if (!party) ADD(DO_RELEASE, "Release");
#undef ADD
  char q[160];
  snprintf(q, sizeof q, "What will you do with %s?", C.line[0]);
  fop_ask(q, l, n, menu_done, NULL);
}

static void leave_sure(int yes, void* arg) {
  (void)arg;
  if (yes) {
    ui_play_sound("se/ifui/pc_close");
    choose3(GC_CH_SKIP, 0, 0);
  }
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

static void pc_update(ui_screen* s, float dt) {
  (void)s;
  mui_tick(dt); /* the icons are menus' images: their loads and retries run on its clock */
  C.t += dt;
  C.rest += dt;
  if (!C.pic_tried && C.rest >= PIC_WAIT_MS && taken(C.cursor)) {
    static menu_mon m;
    icon_of(C.cursor, &m);
    C.pic_tried = true;
    menu_sprite_load(&C.pic, &m, false);
    C.pic_t0 = ui_real_now();
  }
}

static void draw_icon(int place, float x, float y) {
  static menu_mon m;
  icon_of(place, &m);
  const bool fainted = is_party(place) && C.run->party[member_at(place)].b.hp <= 0;
  menu_draw_icon_tinted(&m, x, y, 0.5f, 0.5f, 1, fainted ? RR_RGBA(255, 255, 255, 110) : RR_RGBA(255, 255, 255, 255));
}

/* The box's wallpaper is the biome's (cosmetic): Infinite Fusion's numbers 0-16 are forest, city, desert, savanna, crag, volcano, snow, cave, beach,
 * sea floor, river, sky, Pokemon Center, machine, checks, simple, space */
static int wallpaper(int biome) {
  switch (biome) {
    case BIOME_ID_METROPOLIS: case BIOME_ID_SLUM: case BIOME_ID_CONSTRUCTION_SITE: return 1;
    case BIOME_ID_DESERT: case BIOME_ID_RUINS: return 2;
    case BIOME_ID_BADLANDS: case BIOME_ID_WASTELAND: return 3;
    case BIOME_ID_MOUNTAIN: case BIOME_ID_GRAVEYARD: case BIOME_ID_TEMPLE: return 4;
    case BIOME_ID_VOLCANO: return 5;
    case BIOME_ID_ICE_CAVE: case BIOME_ID_SNOWY_FOREST: return 6;
    case BIOME_ID_CAVE: case BIOME_ID_ABYSS: return 7;
    case BIOME_ID_BEACH: case BIOME_ID_ISLAND: return 8;
    case BIOME_ID_SEABED: return 9;
    case BIOME_ID_SEA: case BIOME_ID_LAKE: case BIOME_ID_SWAMP: return 10;
    case BIOME_ID_DOJO: return 12;
    case BIOME_ID_POWER_PLANT: case BIOME_ID_FACTORY: case BIOME_ID_LABORATORY: return 13;
    case BIOME_ID_FAIRY_CAVE: return 14;
    case BIOME_ID_SPACE: case BIOME_ID_END: return 16;
    default: return 0;
  }
}

static bool image(const char* key, const char* frame, float x, float y) {
  const rr_frame* f = mui_frame(key, frame);
  if (f) rr_draw(f, x, y, NULL);
  return f != NULL;
}

/* A part of a picture without its trim, `scale` times its size */
static bool image_part(const char* key, const char* frame, int px, int py, int w, int h, float x, float y, float scale) {
  const rr_frame* f = mui_frame(key, frame);
  if (!f) return false;
  rr_frame part = *f;
  part.x += px, part.y += py;
  part.w = part.src_w = w, part.h = part.src_h = h;
  part.off_x = part.off_y = 0;
  rr_draw_opts o = RR_DEFAULT_OPTS;
  o.scale_x = o.scale_y = scale;
  rr_draw(&part, x, y, &o);
  return true;
}

static void draw_info(const char* wall) {
  rr_rect(0, 0, 400, 240, RR_RGBA(0x40, 0x68, 0xA8, 255));
  const bool art = image("ifui/pc", "top", 0, 0);
  if (!art) {
    ui_window(0, 0, INFO_W, 160, WIN_NORMAL);
    ui_window(0, 160, INFO_W, 80, WIN_NORMAL);
    ui_window(PLATE_X, COUNT_Y, PLATE_W, COUNT_H, WIN_NORMAL);
    ui_window(PLATE_X, MOVES_Y, PLATE_W, MOVES_H, WIN_NORMAL);
  }
  /* the wallpaper's own title picture */
  image_part(wall, "wall", 20, 0, 122, 24, PLATE_X + 31, 7, 1);
  text_opts mid = text_defaults();
  mid.origin_x = 0.5f;
  text_draw(TS_WINDOW, PLATE_X + PLATE_W / 2, 11, "PC", &mid);

  const rr_frame* pic = menu_sprite_frame(&C.pic, (uint32_t)(ui_real_now() - C.pic_t0));
  if (pic) {
    rr_draw_opts o = RR_DEFAULT_OPTS;
    o.origin_x = o.origin_y = 0.5f;
    const int big = pic->src_w > pic->src_h ? pic->src_w : pic->src_h;
    if (big > PIC_MOST) o.scale_x = o.scale_y = PIC_MOST / (float)big;
    rr_draw(pic, INFO_W / 2, PIC_Y, &o);
  }
  static const float LINE_Y[L_MOVE] = {3, 26, 163, 181, 199, 217};
  static const char* const LABEL[INFO_LINES] = {[L_ABILITY] = "Abil.", [L_PASSIVE] = "Pass."};
  text_opts o = text_defaults();
  if (art) o.color = RR_RGBA(0x50, 0x50, 0x58, 255), o.shadow = RR_RGBA(0xB8, 0xC0, 0xC0, 255); /* on light grey */
  for (int i = 0; i < INFO_LINES; i++) {
    if (!C.line[i][0]) continue;
    const bool move = i >= L_MOVE;
    const float x = move ? PLATE_X + 10 : 8, y = move ? MOVES_Y + 26 + 18 * (i - L_MOVE) : LINE_Y[i], label = LABEL[i] ? 32 : 0;
    if (label) text_draw(TS_WINDOW, x, y, LABEL[i], &o);
    o.wrap_w = (move ? PLATE_W - 20 : INFO_W - 14) - label;
    o.max_lines = 1;
    text_draw(TS_WINDOW, x + label, y, C.line[i], &o);
    o.wrap_w = 0;
  }
  text_draw(TS_WINDOW, PLATE_X + 10, MOVES_Y + 6, "Moves", &o);
  char count[64];
  snprintf(count, sizeof count, "Party %d/%d   PC %d/%d", C.run->n_party, COLS, gc_box_count(C.run), GC_BOX_SLOTS);
  text_draw(TS_WINDOW, PLATE_X + 10, COUNT_Y + 5, count, &o);
}

static void pc_draw(ui_screen* s, rr_screen which) {
  (void)s;
  char wall[24];
  snprintf(wall, sizeof wall, "ifui/wall_%d", wallpaper(C.run->biome));
  if (which == RR_TOP) {
    if (ui_space(UI_PHYS_TOP)) draw_info(wall);
    return;
  }
  if (!ui_space(UI_BOTTOM_UI)) return;
  rr_rect(0, -240, 320, 240, RR_RGBA(0x10, 0x10, 0x18, 255));
  if (!image("ifui/pc", "strip", 0, -240)) ui_window(0, -240, 320, PARTY_H, WIN_NORMAL);
  /* the wallpaper at twice its size: its box starts at (0, 26), and 160 x 86 of that fill the screen's width down to the hints */
  if (!image_part(wall, "wall", 1, 26, 160, 86, 0, BOX_Y, 2)) ui_window(0, BOX_Y, 320, BOX_H, WIN_NORMAL);
  ui_window(0, -HINT_H, 320, HINT_H, WIN_NORMAL);

  /* the Pokemon, and the place under the cursor and the one a carried Pokemon came from */
  if (C.carry >= 0) rr_rect(place_x(C.carry), place_y(C.carry), CELL_W, CELL_H, RR_RGBA(248, 208, 80, 110));
  const float cx = place_x(C.cursor), cy = place_y(C.cursor);
  rr_rect(cx, cy, CELL_W, CELL_H, is_party(C.cursor) ? RR_RGBA(64, 144, 240, 90) : RR_RGBA(255, 255, 255, 110)); /* the party's plate is white */
  for (int i = 0; i < N_PLACES; i++)
    if (i != C.carry && taken(i)) draw_icon(i, place_x(i) + CELL_W / 2, place_y(i) + CELL_H / 2);
  if (C.carry >= 0) draw_icon(C.carry, cx + CELL_W / 2, cy + CELL_H / 2);
  /* the finger's tip is at (8, 26) of the hand: on the icon's upper right corner, so the Pokemon stays in sight; the fist holds it by the head */
  const rr_frame* hand = mui_frame("ifui/hand", C.carry >= 0 ? "fist" : (int)(C.t / 400) & 1 ? "point_2" : "point_1");
  if (hand) rr_draw(hand, cx + (C.carry >= 0 ? 10 : 28), cy - (C.carry >= 0 ? 20 : 14), NULL);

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
  if (fresh) {
    C.t = 0;
    ui_play_sound("se/ifui/pc_open"); /* Infinite Fusion's, from ifui.pak; silent without it */
  }
  go_to(fresh ? 0 : C.cursor);
  ui_push(&g_screen);
}

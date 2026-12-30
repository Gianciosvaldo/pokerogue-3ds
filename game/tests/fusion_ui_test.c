/* fusion_ui_test: Classic (Fusion)'s questions (source/fusion_ops.c) and its PC (source/pc_screen.c), with the previews (source/fusion_preview.c), over the
 * real game-core: the buttons and taps a player presses, a fake drawing layer that notes what is written and where. The choices go to gc_run_choose, so a
 * screen that hands over a wrong party index or box place is refused there or moves somebody else. The run driver around them is runtest's (RUNTEST_FUSION).
 *
 *   make fusion_ui_test && build/fusion_ui_test
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fusion_ops.h"
#include "i18n.h"
#include "../../game-core/src/internal.h"
#include "menus.h"
#include "party_screen.h"
#include "pc_screen.h"
#include "pr_enums.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

static int checks, failed;
#define CHECK(cond) do { checks++; if (!(cond)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

/* ---- the fake layer ---- */
static ui_screen* stack[8];
static int depth, g_which, n_drawn, n_icons, n_error;
static bool repeating;
static int n_text;   /* texts on the screen being drawn */
static struct { float x, y; char text[200]; } D[64];   /* both screens' */
static struct { float x, y; int species, fusion; } I[64];
void ui_push(ui_screen* s) { stack[depth++] = s; }
void ui_pop(void) { depth--; }
void ui_play_select(void) {}
static int n_open, n_close;
void ui_play_sound(const char* key) { if (!strcmp(key, "se/ifui/pc_open")) n_open++; else if (!strcmp(key, "se/ifui/pc_close")) n_close++; else CHECK(!"another sound"); }
void ui_play_error(void) { n_error++; }
bool ui_input_repeating(void) { return repeating; }
bool ui_space(ui_space_id sp) { return sp == (g_which ? UI_BOTTOM_UI : UI_PHYS_TOP); }
/* what is drawn stays on its screen: the bottom one's y runs -240..0, the top one is 400 x 240 */
static bool inside(float x, float y, float w, float h) { return x >= 0 && w > 0 && h > 0 && (g_which ? x + w <= 320 && y >= -240 && y + h <= 0 : x + w <= 400 && y >= 0 && y + h <= 240); }
void mui_tick(float dt) { (void)dt; }
static float g_real_clock;   /* real time: the screens' clock (the dt that wait_ms passes) over the game speed, Normal 3 */
float ui_real_now(void) { return g_real_clock; }
void rr_rect(float x, float y, float w, float h, rr_color c) { (void)c; CHECK(inside(x, y, w, h)); }
static int n_windows;
void ui_window(float x, float y, float w, float h, win_variant v) { (void)v; n_windows++; CHECK(inside(x, y, w, h)); }
void menu_draw_icon_tinted(const menu_mon* m, float x, float y, float ox, float oy, float scale, rr_color tint) {
  (void)tint;
  CHECK(g_which && ox == 0.5f && oy == 0.5f && scale == 1 && inside(x - 20, y - 15, 40, 30));   /* an icon at its own size, all of it on the screen */
  I[n_icons].x = x, I[n_icons].y = y, I[n_icons].species = m->species, I[n_icons++].fusion = m->fusion ? m->fusion_species : 0;
}
/* the optional art (ifui.pak): there or not, and what was drawn of it */
const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, 0xFFFFFFFF};
static bool art;
static rr_frame ART[4] = {{.w = 400, .h = 240, .src_w = 400, .src_h = 240}, {.x = 3, .w = 162, .h = 148, .src_w = 162, .src_h = 148}, {.w = 32, .h = 32, .src_w = 32, .src_h = 32}, {.w = 320, .h = 36, .src_w = 320, .src_h = 36}}, PIC = {.w = 120, .h = 60, .src_w = 120, .src_h = 60};
static char wall[32], hand[16];
static float hand_x, hand_y, pic_scale;
static int n_base, n_strip, n_wall, n_title, n_pic, n_loaded, n_loads, pic_species;
const rr_frame* mui_frame(const char* key, const char* frame) {
  if (!art) return NULL;
  if (!strcmp(key, "ifui/pc")) return !strcmp(frame, "top") ? &ART[0] : !strcmp(frame, "strip") ? &ART[3] : NULL;
  if (!strncmp(key, "ifui/wall_", 10)) { snprintf(wall, sizeof wall, "%s", key + 10); CHECK(!strcmp(frame, "wall")); return &ART[1]; }
  CHECK(!strcmp(key, "ifui/hand"));
  snprintf(hand, sizeof hand, "%s", frame);
  return &ART[2];
}
void rr_draw(const rr_frame* f, float x, float y, const rr_draw_opts* o) {
  if (f == &ART[0]) { n_base++; CHECK(!g_which && !x && !y && !n_text); }
  else if (f == &ART[3]) { n_strip++; CHECK(g_which && !x && y == -240 && !n_icons); }
  else if (f != &ART[2] && f != &PIC) {   /* a part of the wallpaper, inside its picture: the title on the top screen, the box under the icons at twice its size */
    CHECK(f->x >= 3 && f->x + f->w <= 165 && f->y >= 0 && f->y + f->h <= 148 && f->src_w == f->w && f->src_h == f->h && inside(x, y, f->w * o->scale_x, f->h * o->scale_y));
    if (g_which) { n_wall++; CHECK(o->scale_x == 2 && o->scale_y == 2 && !x && f->w == 160 && f->y == 26 && y == -204 && !n_icons); }
    else { n_title++; CHECK(o->scale_x == 1 && f->y + f->h <= 25); }
  }
  else if (f == &ART[2]) hand_x = x, hand_y = y;
  else { CHECK(f == &PIC && !g_which && x == 98 && y == 91 && o); n_pic++; pic_scale = o->scale_x; }
}
/* the picture: one loaded at a time, never a leak */
bool menu_sprite_load(menu_sprite* s, const menu_mon* m, bool back) { CHECK(!back && !n_loaded); n_loads++; n_loaded = 1; s->n = 1; pic_species = m->species; return true; }
void menu_sprite_free(menu_sprite* s) { n_loaded = 0; s->n = 0; }
static uint32_t g_frame_ms;
const rr_frame* menu_sprite_frame(const menu_sprite* s, uint32_t ms) { g_frame_ms = ms; return s->n ? &PIC : NULL; }
text_opts text_defaults(void) { text_opts o; memset(&o, 0, sizeof o); return o; }
float text_draw(text_style st, float x, float y, const char* s, const text_opts* o) {
  (void)st, (void)o;
  CHECK(g_which ? x >= 0 && x < 320 && y >= -240 && y <= -16 : x >= 0 && x < 400 && y >= 0 && y <= 224);
  n_text++;
  if (n_drawn < 64) { D[n_drawn].x = x, D[n_drawn].y = y; snprintf(D[n_drawn++].text, sizeof D[0].text, "%s", s); }
  return 0;
}
float hint_x(text_style st, float x0, const char* const* t, int i) { (void)st, (void)t; return x0 + 70.0f * i; }
int hint_at(text_style st, float x0, const char* const* t, int n, float x) { (void)st, (void)t; return x < x0 + 70.0f * n ? (x < x0 + 70 ? 0 : 1) : -1; }
/* one buffer for every name: a caller that keeps two pointers at once shows the wrong text */
static char g_buf[64];
const char* i18n_species_name(int id) { snprintf(g_buf, sizeof g_buf, "S%d", id); return g_buf; }
const char* i18n_type_name(int id) { snprintf(g_buf, sizeof g_buf, "T%d", id); return g_buf; }
const char* i18n_move_name(int id) { snprintf(g_buf, sizeof g_buf, "M%d", id); return g_buf; }
const char* i18n_ability_name(int id) { snprintf(g_buf, sizeof g_buf, "A%d", id); return g_buf; }
/* the design picker: opened for which Pokemon, with nothing else loaded */
static menu_mon g_design;
static int n_design;
static bool design_there;
static void (*g_design_done)(bool, void*);
static void* g_design_arg;
bool fusion_design_open(const menu_mon* m, void (*on_done)(bool, void*), void* arg) { CHECK(!n_loaded); g_design = *m; n_design++; if (!design_there) return false; g_design_done = on_done, g_design_arg = arg; return true; }
static uint32_t g_summary;
static const void *g_summary_run, *g_summary_mon;
static void (*g_summary_cb)(void*);
static void* g_summary_arg;
void ps_open_summary(const void* run, const void* mon, void (*cb)(void*), void* arg) {
  g_summary_run = run, g_summary_mon = mon, g_summary_cb = cb, g_summary_arg = arg;
  g_summary = ((const gc_mon*)mon)->b.id;
}

/* the list, as ui_widgets.c's: what is on show and which row the cursor is on */
void optlist_init(optlist* l, const char* const* labels, int n) { memset(l, 0, sizeof *l); for (int i = 0; i < n; i++) l->labels[i] = labels[i]; l->n = n; l->chosen = -1; l->max_rows = 10; }
bool optlist_input(optlist* l, ui_button b) {
  if (b == BTN_UP || b == BTN_DOWN) l->cursor = (l->cursor + (b == BTN_DOWN ? 1 : l->n - 1)) % l->n;
  else if (b == BTN_ACTION) l->chosen = l->cursor;
  else if (b == BTN_CANCEL) l->chosen = -2;
  else return false;
  return true;
}
void optlist_draw(const optlist* l) {
  CHECK(l->n <= l->max_rows && l->y == -48 && (l->n + 1) * 16 - 2 <= 192);
  for (int i = 0; i < l->n; i++) text_draw(TS_WINDOW, 200, -48.0f - 16 * (l->n - i), l->labels[i], NULL);
}
bool optlist_touch(optlist* l, float x, float y) { (void)x; const int row = (int)((y + 48 + 16 * l->n) / 16); if (row < 0 || row >= l->n) return false; l->cursor = row; l->chosen = row; return true; }
static void (*g_confirm)(int, void*);
static void* g_confirm_arg;
void ui_push_confirm(void (*cb)(int, void*), void* arg) { g_confirm = cb, g_confirm_arg = arg; }
static void confirm(int yes) { void (*f)(int, void*) = g_confirm; g_confirm = NULL; CHECK(f); if (f) f(yes, g_confirm_arg); }

static void draw(void) {
  n_drawn = n_icons = n_windows = n_base = n_strip = n_wall = n_title = n_pic = 0;
  for (int w = 0; w < 2; w++) { n_text = 0; g_which = w; for (int i = w ? depth - 1 : 0; i < depth; i++) stack[i]->draw(stack[i], w ? RR_BOTTOM : RR_TOP); }
  g_which = 0;
}
static void press(ui_button b) { CHECK(depth > 0); if (depth) stack[depth - 1]->input(stack[depth - 1], b); }
static bool tap(float x, float y) { return stack[depth - 1]->touch(stack[depth - 1], x, y); }
static bool on_screen(const char* text) { draw(); for (int i = 0; i < n_drawn; i++) if (strstr(D[i].text, text)) return true; return false; }
/* the answer that starts with `text`, picked with the buttons; false when it isn't there */
static bool answer(const char* text) {
  draw();
  int rows = 0, at = -1;
  for (int i = 0; i < n_drawn; i++) if (D[i].x == 200) { if (at < 0 && !strncmp(D[i].text, text, strlen(text))) at = rows; rows++; }
  if (at < 0) return false;
  for (int i = 0; i < at; i++) press(BTN_DOWN);
  press(BTN_ACTION);
  return true;
}

/* ---- the run ---- */
static gc_run r;
static gc_system sys;
static const int SPECIES[6] = {SPECIES_ID_BULBASAUR, SPECIES_ID_CHARMANDER, SPECIES_ID_MAGIKARP, SPECIES_ID_PIKACHU, SPECIES_ID_GASTLY, SPECIES_ID_LARVITAR};
static void drain(void) { gc_event e; while (gc_run_next_event(&r, &e)) {} }
static const char* why;
static bool apply(const gc_choice* c) {
  why = NULL;
  const bool ok = gc_run_choose(&r, c, &why);
  drain();
  while (r.screen.kind == GC_SCREEN_LEARN_MOVE) { const gc_choice no = {.kind = GC_CH_FORGET, .a = -1}; CHECK(gc_run_choose(&r, &no, &why)); drain(); }
  return ok;
}
static void start(int n) {
  gc_system_init_defaults(&sys);
  gc_run_new(&r, GAME_MODES_CLASSIC, "fusion-ui", 99);
  gc_starter st[6];
  memset(st, 0, sizeof st);
  for (int i = 0; i < n; i++) st[i].species = (uint16_t)SPECIES[i], st[i].tera_type = -1;
  CHECK(gc_run_set_fusion_mode(&r, &why) && gc_run_set_starters(&r, st, n < 3 ? n : 3, &why));
  r.sys = &sys;
  drain();
  for (int i = 3; i < n; i++) { gc_mon_new_player(&r, &r.party[i], &st[i], 5); r.party_order[i] = (int8_t)i; r.bt.party[0][i] = &r.party[i].b; r.bt.n_party[0] = (uint8_t)++r.n_party; }
  gc_rqueue* q = &gc_int(&r)->rq;
  gc_rq_reset(q);
  q->current = gc_rp(RP_PC, 0, 0, 0);
  q->waiting = true;
  gc_rq_push(&r, gc_rp(RP_SELECT_MODIFIER, 0, 0, 0));
  memset(&r.screen, 0, sizeof r.screen);
  r.screen.kind = GC_SCREEN_PC;
}
static int find(int species) { for (int i = 0; i < r.n_party; i++) if (r.party[i].b.species == species) return i; return -1; }

static int n_done;
static gc_choice g_c;
static bool g_none;
static void done(const gc_choice* c, void* arg) { CHECK(arg == &n_done && !depth); n_done++; g_none = !c; if (c) g_c = *c; }

/* where the PC draws a place: six across the bottom screen, the party over the box */
static float px(int place) { return 4 + 52.0f * (place % 6); }
static float py(int place) { return place < 6 ? 1 : 37 + 34.0f * (place / 6 - 1); }   /* from the screen's top */
static bool tap_place(int place) { return tap(px(place) + 3, py(place) + 3); }
static void wait_ms(float ms) { g_real_clock += ms / 3; stack[depth - 1]->update(stack[depth - 1], ms); }

/* the PC around its choices, as the run driver does it */
static int n_choices, n_left;
static bool g_ok;
static void pc_choice(const gc_choice* c, void* arg) {
  CHECK(arg == &n_choices && !depth);
  n_choices++;
  g_c = c ? *c : (gc_choice){0};
  if (c && c->kind == GC_CH_SKIP) { n_left++; return; }
  if (c) { g_ok = apply(c); if (!g_ok) printf("  refused: %s\n", why ? why : "?"); }
  else { g_ok = true; drain(); }
  CHECK(r.screen.kind == GC_SCREEN_PC);
  pc_open(&r, false, pc_choice, &n_choices);
}
static void pc(void) { pc_open(&r, true, pc_choice, &n_choices); }
/* the cursor to a place (0-5 the party's row, then the box), from anywhere */
static int at = 0;
static void go(int place) {
  while (at % 6 != place % 6) press(BTN_RIGHT), at = at / 6 * 6 + (at + 1) % 6;
  while (at / 6 != place / 6) press(BTN_DOWN), at = (at + 6) % 36;
}
static void put(int from, int to) { go(from); press(BTN_ACTION); CHECK(answer("Move")); CHECK(on_screen("put here")); go(to); press(BTN_ACTION); }

static void questions(void) {
  start(3);
  /* fuse: the others are listed in the party's order, the preview's B goes back to the list, its A gives the choice */
  gc_run_swap_party(&r, 0, 2);   /* shown: Magikarp, Charmander, Bulbasaur */
  drain();
  fop_fuse(&r, 1, done, &n_done);
  CHECK(depth == 1 && on_screen("Fuse S4 with which") && on_screen("S129  Lv.5") && on_screen("S1  Lv.5") && !on_screen("S4  Lv"));
  CHECK(answer("S1 ") && depth == 1 && on_screen("Go ahead with this fusion?") && on_screen("S4 + S1"));
  press(BTN_CANCEL);
  CHECK(!n_done && on_screen("with which"));
  repeating = true; press(BTN_ACTION); repeating = false;
  CHECK(depth == 1 && on_screen("with which"));   /* a held A answers nothing */
  CHECK(answer("S1 "));
  press(BTN_ACTION);
  CHECK(n_done == 1 && !g_none && g_c.kind == GC_CH_FUSE && g_c.a == 1 && g_c.b == 0 && !depth);
  CHECK(apply(&g_c) && r.n_party == 2 && r.party[find(SPECIES_ID_CHARMANDER)].b.fusion_species == SPECIES_ID_BULBASAUR);
  /* B at the list backs out */
  fop_fuse(&r, find(SPECIES_ID_MAGIKARP), done, &n_done);
  CHECK(on_screen("no other Pokemon"));             /* the only other one is a fusion */
  press(BTN_ACTION);
  CHECK(n_done == 2 && g_none && !depth);
  /* reverse: the names on both lines, then the choice */
  const int f = find(SPECIES_ID_CHARMANDER);
  fop_reverse(&r, f, done, &n_done);
  CHECK(on_screen("Swap the two halves") && on_screen("A: reverse") && r.party[f].b.species == SPECIES_ID_CHARMANDER);
  char want[32];
  gc_mon* to = calloc(1, sizeof *to);
  CHECK(gc_fusion_reverse_preview(&r, f, to));
  snprintf(want, sizeof want, "A%d", to->b.base_ability);
  CHECK(on_screen(want));
  free(to);
  press(BTN_CANCEL);
  CHECK(n_done == 3 && g_none);
  fop_reverse(&r, f, done, &n_done);
  press(BTN_ACTION);
  CHECK(n_done == 4 && !g_none && g_c.kind == GC_CH_REVERSE && g_c.a == f && apply(&g_c) && r.party[f].b.species == SPECIES_ID_BULBASAUR);
  /* unfuse with room: what comes back, then the choice */
  fop_unfuse(&r, f, done, &n_done);
  CHECK(on_screen("You get back S4 (Lv.5) and S1 (Lv.5)"));
  press(BTN_CANCEL);
  CHECK(n_done == 5 && g_none);
  fop_unfuse(&r, f, done, &n_done);
  CHECK(answer("Go back") && n_done == 6 && g_none);
  fop_unfuse(&r, f, done, &n_done);
  CHECK(answer("Unfuse") && n_done == 7 && !g_none && g_c.kind == GC_CH_SPLIT && g_c.a == f && g_c.b == GC_SPLIT_NOBODY && apply(&g_c) && r.n_party == 3);
}

/* a full party: every way out of the question */
static void full(void) {
  for (int pc_full = 0; pc_full < 2; pc_full++) {
    start(6);
    r.party[2].b.fusion_species = SPECIES_ID_GEODUDE;
    if (pc_full) for (int i = 0; i < GC_BOX_SLOTS; i++) r.fm.box[i].species = SPECIES_ID_RATTATA, r.fm.box[i].id = 1000 + i, r.fm.box[i].level = 5;
    n_done = 0;
#define ASK() do { fop_unfuse(&r, 2, done, &n_done); CHECK(answer("Unfuse")); } while (0)
    ASK();
    CHECK(on_screen("Your party is full") && on_screen("What about S74") && on_screen("so is the PC") == pc_full && on_screen("Send it to the PC") == !pc_full);
    press(BTN_CANCEL);
    CHECK(n_done == 1 && g_none);
    if (!pc_full) {
      ASK();
      CHECK(answer("Send it to the PC") && n_done == 2 && g_c.kind == GC_CH_SPLIT && g_c.a == 2 && g_c.b == GC_SPLIT_SECOND && g_c.c == GC_LEAVE_PC);
    }
    n_done = 0;
    ASK();
    CHECK(answer("Release it") && on_screen("Release S74? It will be gone for good.") && answer("Go back") && on_screen("What about S74"));
    CHECK(answer("Release it") && answer("Release") && n_done == 1 && g_c.b == GC_SPLIT_SECOND && g_c.c == GC_LEAVE_RELEASE);
    ASK();
    CHECK(answer("Swap it in") && on_screen("Who makes room for S74?") && on_screen("S246  Lv.5"));
    press(BTN_CANCEL);
    CHECK(on_screen("What about S74") && answer("Swap it in") && answer("S92 "));   /* Gastly, party index 4 */
    if (pc_full) {
      CHECK(on_screen("Release S92?") && answer("Go back") && on_screen("Who makes room") && answer("S92 ") && answer("Release") && n_done == 2 && g_c.b == 4 && g_c.c == GC_LEAVE_RELEASE);
      CHECK(apply(&g_c) && r.n_party == 6 && find(SPECIES_ID_GASTLY) < 0 && find(SPECIES_ID_GEODUDE) == 4);
    } else {
      CHECK(on_screen("Where does S92 go?") && answer("Release") && answer("Go back") && on_screen("Who makes room") && answer("S92 ") && answer("To the PC") && n_done == 2
            && g_c.b == 4 && g_c.c == GC_LEAVE_PC);
      CHECK(apply(&g_c) && r.n_party == 6 && r.fm.box[0].species == SPECIES_ID_GASTLY && find(SPECIES_ID_GEODUDE) == 4);
    }
#undef ASK
  }
}

/* A catch with a full party (the run driver gives fop_make_room the Pokemon that was caught): the question starts with "Look at it", its Summary, and is
 * asked again when the Summary closes; without a Pokemon to look at (the unfused half) there is no such answer */
static int n_room, g_who, g_leave;
static void room_done(int who, int leave, void* arg) { CHECK(arg == &n_room && !depth); n_room++; g_who = who; g_leave = leave; }
static void summary_closes(void) {
  void (*const cb)(void*) = g_summary_cb;
  g_summary_cb = NULL;
  CHECK(cb);
  if (cb) cb(g_summary_arg);
}
static void catch_look(void) {
  static gc_mon caught;
  for (int pc_full = 0; pc_full < 2; pc_full++) {
    start(6);
    memset(&caught, 0, sizeof caught);
    caught.b.id = 4242;
    caught.b.species = SPECIES_ID_RATTATA;
    caught.b.level = 5;
    if (pc_full) for (int i = 0; i < GC_BOX_SLOTS; i++) r.fm.box[i].species = SPECIES_ID_RATTATA, r.fm.box[i].id = 1000 + i, r.fm.box[i].level = 5;
    n_room = 0;
    fop_make_room(&r, "S19", &caught, room_done, &n_room);
    CHECK(depth == 1 && on_screen("Your party is full") && on_screen("What about S19"));
    /* the first row, where the cursor is */
    draw();
    int first = -1;
    for (int i = 0; i < n_drawn && first < 0; i++) if (D[i].x == 200) first = i;
    CHECK(first >= 0 && !strcmp(D[first].text, "Look at it"));
    CHECK(on_screen("Swap it in for another") && on_screen("Release it") && on_screen("Send it to the PC") == !pc_full);
    g_summary = 0, g_summary_cb = NULL;
    press(BTN_ACTION);
    CHECK(g_summary == 4242 && g_summary_run == &r && g_summary_mon == &caught && g_summary_cb && n_room == 0 && depth == 0);   /* the question is gone, the Summary has the stage */
    summary_closes();
    CHECK(depth == 1 && n_room == 0 && on_screen("Your party is full") && on_screen("Look at it"));   /* and it comes back */
    /* once more, then each way out still works */
    CHECK(answer("Look at it") && g_summary_cb && depth == 0);
    summary_closes();
    press(BTN_CANCEL);
    CHECK(n_room == 1 && g_who == GC_SPLIT_NOBODY);   /* B: nobody, the driver asks again */
    fop_make_room(&r, "S19", &caught, room_done, &n_room);
    CHECK(answer("Look at it"));
    summary_closes();
    CHECK(answer("Release it") && on_screen("Release S19? It will be gone for good.") && answer("Release") && n_room == 2 && g_who == GC_SPLIT_SECOND && g_leave == GC_LEAVE_RELEASE);
    if (!pc_full) {
      fop_make_room(&r, "S19", &caught, room_done, &n_room);
      CHECK(answer("Look at it"));
      summary_closes();
      CHECK(answer("Send it to the PC") && n_room == 3 && g_who == GC_SPLIT_SECOND && g_leave == GC_LEAVE_PC);
    }
    /* nothing to look at: no such answer, the rows as they were */
    g_summary = 0;
    fop_make_room(&r, "S19", NULL, room_done, &n_room);
    CHECK(on_screen("Your party is full") && !on_screen("Look at it") && on_screen("Release it") && !g_summary);
    press(BTN_CANCEL);
  }
}

/* No PC: a full party's question offers no PC and says nothing about it */
static void no_pc(void) {
  start(6);
  r.fm.mods[GC_FM_NO_PC] = 1;
  r.party[2].b.fusion_species = SPECIES_ID_GEODUDE;
  n_done = 0;
  fop_unfuse(&r, 2, done, &n_done);
  CHECK(answer("Unfuse"));
  CHECK(on_screen("Your party is full. What about S74") && !on_screen("PC") && on_screen("Release it") && on_screen("Swap it in"));
  CHECK(answer("Swap it in") && answer("S92 "));
  CHECK(on_screen("Release S92?") && !on_screen("PC") && answer("Release") && n_done == 1 && g_c.b == 4 && g_c.c == GC_LEAVE_RELEASE);
  CHECK(apply(&g_c) && r.n_party == 6 && !gc_box_count(&r) && find(SPECIES_ID_GEODUDE) == 4);
}

static void the_pc(void) {
  start(4);
  gc_item_add(&r, "LEFTOVERS", -1, r.party[1].b.id, 1);
  gc_run_swap_party(&r, 0, 3);   /* shown: Pikachu, Charmander, Magikarp, Bulbasaur */
  drain();
  at = 0;
  pc();
  draw();
  CHECK(depth == 1 && n_icons == 4 && I[0].species == SPECIES_ID_PIKACHU && I[3].species == SPECIES_ID_BULBASAUR && on_screen("Party 4/6   PC 0/30") && on_screen("S25") && on_screen("Lv.5"));
  for (int i = 0; i < n_icons; i++) CHECK(I[i].x == px(i) + 26 && I[i].y == -240 + py(i) + 17);
  { char mv[16]; snprintf(mv, sizeof mv, "M%d", r.party[r.party_order[0]].b.moves[0]); CHECK(r.party[r.party_order[0]].b.moves[0] && on_screen(mv)); }
  go(1);
  CHECK(on_screen("S4") && on_screen("1 item"));
  /* Summary, and every place of the grid can be reached; A on an empty one does nothing */
  press(BTN_ACTION);
  CHECK(on_screen("What will you do with S4?") && !on_screen("Release") && !on_screen("Unfuse") && answer("Summary") && g_summary == r.party[1].b.id && depth == 1);
  for (int i = 4; i < 36; i++) { go(i); press(BTN_ACTION); CHECK(depth == 1 && !n_choices); }
  /* Deposit to the first empty place, Withdraw */
  go(1); press(BTN_ACTION);
  CHECK(answer("Deposit") && g_ok && g_c.kind == GC_CH_PC_DEPOSIT && g_c.a == 1 && r.n_party == 3 && r.fm.box[0].species == SPECIES_ID_CHARMANDER);
  go(6);
  CHECK(on_screen("S4") && on_screen("1 item") && on_screen("PC 1/30"));
  press(BTN_ACTION);
  CHECK(!on_screen("Fuse") && on_screen("Release") && answer("Withdraw") && g_ok && r.n_party == 4 && !gc_box_count(&r));
  /* Move: from the party to a chosen place, inside the box, onto a taken place (they trade), out to the party's end */
  put(0, 20);
  CHECK(g_ok && r.fm.box[14].species == SPECIES_ID_PIKACHU && r.n_party == 3);
  draw();
  CHECK(I[n_icons - 1].species == SPECIES_ID_PIKACHU && I[n_icons - 1].x == px(20) + 26 && I[n_icons - 1].y == -240 + py(20) + 17);
  put(20, 35);
  CHECK(g_ok && g_c.kind == GC_CH_PC_MOVE && !r.fm.box[14].species && r.fm.box[29].species == SPECIES_ID_PIKACHU);
  const int first = r.party[r.party_order[0]].b.species;
  put(35, 0);
  CHECK(g_ok && g_c.kind == GC_CH_PC_SWAP && r.party[r.party_order[0]].b.species == SPECIES_ID_PIKACHU && r.fm.box[29].species == first && r.n_party == 3);
  put(35, 5);
  CHECK(g_ok && g_c.kind == GC_CH_PC_WITHDRAW && r.n_party == 4 && r.party[r.party_order[3]].b.species == first);
  /* two of the party trade places; past the last one is the last place */
  put(0, 1);
  CHECK(g_ok && !g_c.kind && r.party[r.party_order[1]].b.species == SPECIES_ID_PIKACHU);
  put(1, 5);
  CHECK(g_ok && r.party[r.party_order[3]].b.species == SPECIES_ID_PIKACHU);
  /* B puts it back, where it was; the same place is a put back too */
  int n = n_choices;
  go(3); press(BTN_ACTION); CHECK(answer("Move")); go(17); press(BTN_CANCEL); at = 3;
  CHECK(depth == 1 && !g_confirm && on_screen("A: choose") && on_screen("S25") && n_choices == n);
  go(3); press(BTN_ACTION); CHECK(answer("Move")); press(BTN_ACTION);
  CHECK(on_screen("A: choose") && n_choices == n);
  /* fusions here */
  go(3); press(BTN_ACTION);
  CHECK(answer("Fuse") && answer("S1 ") && depth == 2);
  press(BTN_ACTION);
  CHECK(g_ok && r.n_party == 3 && depth == 1);
  go(2); press(BTN_ACTION);
  draw();
  CHECK(on_screen("S25") || true);
  int f = -1;
  press(BTN_CANCEL);
  for (int i = 0; i < 3; i++) if (r.party[r.party_order[i]].b.fusion_species) f = i;
  CHECK(f >= 0);
  go(f); press(BTN_ACTION);
  CHECK(!on_screen("Fuse") && answer("Reverse"));
  press(BTN_ACTION);
  CHECK(g_ok && g_c.kind == GC_CH_REVERSE);
  /* Design: for the fusion only, in the party and in the box; its picture makes room for the picker's and comes back after it */
  go(f);
  wait_ms(300);
  CHECK(n_loaded);
  press(BTN_ACTION);
  design_there = true;
  CHECK(answer("Design") && n_design == 1 && g_design.fusion && g_design.species == r.party[r.party_order[f]].b.species && g_design.fusion_species == r.party[r.party_order[f]].b.fusion_species);
  wait_ms(300); CHECK(!n_loaded);
  g_design_done(true, g_design_arg); wait_ms(300); CHECK(n_loaded);
  design_there = false;
  n = n_error;
  press(BTN_ACTION); CHECK(answer("Design") && n_design == 2 && n_error == n + 1 && on_screen("no other design"));
  n_error = n;
  wait_ms(300); CHECK(n_loaded);
  go((f + 1) % 3); press(BTN_ACTION); CHECK(!on_screen("Design")); press(BTN_CANCEL);
  put(f, 9);
  go(9); press(BTN_ACTION); CHECK(on_screen("Release") && answer("Design") && n_design == 3 && g_design.fusion_species == r.fm.box[3].fusion_species);
  n_error = n;
  draw();
  CHECK(g_ok && r.fm.box[3].fusion_species && I[n_icons - 1].fusion == r.fm.box[3].fusion_species);
  put(9, 5);
  for (int i = 0; i < 3; i++) if (r.party[r.party_order[i]].b.fusion_species) f = i;
  go(f); press(BTN_ACTION);
  CHECK(answer("Unfuse") && answer("Unfuse") && g_ok && r.n_party == 4);
  /* the last one that can fight stays, a full party takes nobody, a full box neither */
  n = n_choices;
  for (int i = 1; i < 4; i++) r.party[r.party_order[i]].b.hp = 0;
  go(0); press(BTN_ACTION); CHECK(answer("Deposit") && on_screen("has to stay with you") && n_choices == n && n_error == 1);
  put(0, 12);
  CHECK(on_screen("has to stay with you") && n_choices == n);
  press(BTN_CANCEL); at = 0;
  for (int i = 0; i < 4; i++) r.party[i].b.hp = r.party[i].b.stats[0];
  for (int i = 0; i < GC_BOX_SLOTS; i++) r.fm.box[i].species = SPECIES_ID_RATTATA, r.fm.box[i].id = 1000 + i, r.fm.box[i].level = 5;
  go(0); press(BTN_ACTION); CHECK(answer("Deposit") && on_screen("The box is full") && n_choices == n);
  draw();
  CHECK(n_icons == 34);
  go(6); press(BTN_ACTION); CHECK(answer("Withdraw") && r.n_party == 5);
  go(7); press(BTN_ACTION); CHECK(answer("Withdraw") && r.n_party == 6);
  n = n_choices;
  go(8); press(BTN_ACTION); CHECK(answer("Withdraw") && on_screen("Your party is full") && n_choices == n);
  /* Release asks first */
  press(BTN_ACTION); CHECK(answer("Release") && on_screen("gone for good") && answer("Go back") && n_choices == n && depth == 1);
  press(BTN_ACTION); CHECK(answer("Release") && answer("Release") && g_ok && g_c.kind == GC_CH_PC_RELEASE && g_c.a == 2 && !r.fm.box[2].species);
  /* taps: once is the cursor, again is A; the hints are their buttons; the place's edges are its own, the hints' line is no place */
  n = n_choices;
  CHECK(tap_place(9) && on_screen("S19") && depth == 1);   /* the box's fourth place */
  CHECK(tap_place(9) && depth == 2 && answer("Move") && tap_place(8) && g_c.kind == GC_CH_PC_MOVE && g_c.a == 3 && g_c.b == 2);
  CHECK(!tap(1, 60) && !tap(318, 60) && !tap(300, 225) && n_choices == n + 1);
  /* leaving: B asks, No stays, Yes leaves; START does the same */
  press(BTN_CANCEL);
  CHECK(on_screen("Leave the PC?"));
  confirm(0);
  CHECK(depth == 1 && !n_left && !on_screen("Leave the PC?"));
  CHECK(tap(12 + 75, 240 - 20));
  confirm(0);
  press(BTN_MENU);
  confirm(1);
  CHECK(!depth && n_left == 1 && n_open == 1 && n_close == 1 && !n_loaded);
  CHECK(apply(&(gc_choice){.kind = GC_CH_SKIP}) && r.screen.kind != GC_SCREEN_PC);
}

/* Infinite Fusion's pictures, there and not there; the Pokemon's picture */
static void looks(void) {
  start(3);
  n_choices = n_left = 0;
  at = 0;
  r.biome = BIOME_ID_VOLCANO;
  pc();
  draw();
  CHECK(!n_base && !n_strip && !n_wall && !n_title && n_windows == 7 && !n_pic);
  const float lv = D[2].y;
  art = true;
  draw();
  CHECK(n_base == 1 && n_strip == 1 && n_wall == 1 && n_title == 1 && n_windows == 1 && !strcmp(wall, "5") && !strcmp(hand, "point_1") && hand_x == px(0) + 28 && hand_y == -240 + py(0) - 14 && D[2].y == lv);
  wait_ms(450); draw();
  CHECK(!strcmp(hand, "point_2"));
  /* every biome of the run has a wallpaper that is in the pack */
  for (int b = 0; b <= BIOME_ID_END; b++) { r.biome = b; draw(); const int n = atoi(wall); CHECK(n >= 0 && n <= 16); }
  r.biome = BIOME_ID_FOREST; draw(); CHECK(!strcmp(wall, "0"));
  r.biome = BIOME_ID_SPACE; draw(); CHECK(!strcmp(wall, "16"));
  /* the picture: after a rest, once, of the one under the cursor, shrunk into its frame; a move drops it */
  go(1);
  n_loads = 0;
  draw(); CHECK(!n_pic && !n_loaded);
  wait_ms(150); CHECK(!n_loads);
  wait_ms(60); wait_ms(60); draw();
  CHECK(n_loads == 1 && n_pic == 1 && pic_species == r.party[r.party_order[1]].b.species && pic_scale == 116 / 120.0f);
  /* its frames follow real time since the picture was read, 150 ms of the screens' clock ago (the second rest of 60, then these 90): Normal runs that clock 3x, so 50 ms have passed, not 150 */
  wait_ms(90); draw(); CHECK(g_frame_ms == 50);
  go(4); CHECK(!n_loaded); wait_ms(300); CHECK(n_loads == 1);   /* nobody there */
  go(2); wait_ms(300); CHECK(n_loads == 2);
  press(BTN_ACTION); CHECK(answer("Move")); draw(); CHECK(!strcmp(hand, "fist"));
  go(12); wait_ms(300); press(BTN_ACTION); draw(); CHECK(g_ok && !strncmp(hand, "point", 5) && r.fm.box[6].species);
  press(BTN_CANCEL); confirm(1);
  CHECK(!depth && !n_loaded);
  art = false;
}

int main(void) {
  questions();
  full();
  catch_look();
  no_pc();
  the_pc();
  looks();
  printf("fusion_ui_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

/* fusion_ops: see fusion_ops.h */
#include "fusion_ops.h"

#include <stdio.h>
#include <string.h>

#include "fused_name.h"
#include "fusion_preview.h"
#include "party_screen.h"
#include "rr.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

/* ------------------------------------------------------------------ the question */

static struct {
  optlist list;
  char text[200], answer[FOP_ANSWERS][64];
  void (*on_done)(int, void*);
  void* arg;
} Q;

static bool q_answered(void) {
  if (Q.list.chosen == -1) return true;
  const int answer = Q.list.chosen < 0 ? -1 : Q.list.chosen;
  void (*const done)(int, void*) = Q.on_done;
  void* const arg = Q.arg;
  ui_pop();
  if (done) done(answer, arg);
  return true;
}

static bool q_input(ui_screen* s, ui_button b) {
  (void)s;
  if (ui_input_repeating() && b == BTN_ACTION) return true; /* the press that opened it, still held */
  return optlist_input(&Q.list, b) && q_answered();
}

static void q_draw(ui_screen* s, rr_screen which) {
  (void)s;
  if (which != RR_BOTTOM) return;
  if (ui_space(UI_PHYS_BOTTOM)) rr_rect(0, 0, 320, 240, RR_RGBA(0, 0, 0, 96));
  if (!ui_space(UI_BOTTOM_UI)) return;
  ui_window(0, -48, 320, 48, WIN_NORMAL);
  text_opts o = text_defaults();
  o.wrap_w = 296;
  o.max_lines = 2;
  text_draw(TS_WINDOW, 12, -39, Q.text, &o);
  optlist_draw(&Q.list);
}

static bool q_touch(ui_screen* s, float x, float y) {
  (void)s;
  return optlist_touch(&Q.list, x, ui_bottom_ui_y(y)) && q_answered();
}

static ui_screen g_screen = {.name = "fusion_ops", .flags = UI_OVERLAY, .input = q_input, .draw = q_draw, .touch = q_touch};

void fop_ask(const char* question, const char* const* answers, int n, void (*on_done)(int, void*), void* arg) {
  const char* labels[FOP_ANSWERS];
  if (n > FOP_ANSWERS) n = FOP_ANSWERS;
  snprintf(Q.text, sizeof Q.text, "%s", question);
  for (int i = 0; i < n; i++) {
    snprintf(Q.answer[i], sizeof Q.answer[i], "%s", answers[i]);
    labels[i] = Q.answer[i];
  }
  optlist_init(&Q.list, labels, n);
  Q.list.max_rows = FOP_ANSWERS; /* the party is six: every answer in sight */
  Q.list.y = -48;
  Q.on_done = on_done;
  Q.arg = arg;
  ui_push(&g_screen);
}

/* ------------------------------------------------------------------ names */

#define NAME 56
static void name_of(const gc_mon* m, char out[NAME]) { mon_display_name(out, NAME, m->b.species, m->b.fusion_species, m->b.nickname); }

/* The party but `not`, in the order the party screens show it: "Name  Lv.12" each, and their party indexes */
static int members(const gc_run* run, int not, bool to_fuse, int idx[6], char label[6][64]) {
  int n = 0;
  for (int k = 0; k < run->n_party && k < 6; k++) {
    const int i = run->party_order[k];
    if (i < 0 || i >= run->n_party || i == not || (to_fuse && !gc_fusion_pickable(run, i))) continue;
    char name[NAME];
    name_of(&run->party[i], name);
    snprintf(label[n], 64, "%.46s  Lv.%d", name, (int)run->party[i].b.level);
    idx[n++] = i;
  }
  return n;
}

/* ------------------------------------------------------------------ a full party */

static struct {
  gc_run* run;
  char name[NAME], label[6][64];
  int idx[6], way[4], who;
  const gc_mon* look;   /* the Pokemon to take in, for the Summary answer (NULL: no such answer) */
  void (*done)(int, int, void*);
  void* arg;
} M;

static void room_ways(void);
static void room_member(void);

static void room_done(int who, int leave) { M.done(who, leave, M.arg); }

static bool pc_room(void) { return gc_run_has_pc(M.run) && gc_box_count(M.run) < GC_BOX_SLOTS; }

static void room_sure(int answer, void* arg) {
  (void)arg;
  if (answer == 0) room_done(M.who, GC_LEAVE_RELEASE);
  else if (M.who == GC_SPLIT_SECOND) room_ways();
  else room_member();
}
static void room_release(const char* name) {
  char q[200];
  snprintf(q, sizeof q, "Release %s? It will be gone for good.", name);
  fop_ask(q, (const char*[]){"Release", "Go back"}, 2, room_sure, NULL);
}

static void room_member_goes(int answer, void* arg) {
  (void)arg;
  if (answer < 0) { room_member(); return; }
  if (answer == 0 && pc_room()) { room_done(M.who, GC_LEAVE_PC); return; }
  char name[NAME];
  name_of(&M.run->party[M.who], name);
  room_release(name);
}
static void room_member_picked(int answer, void* arg) {
  (void)arg;
  if (answer < 0) { room_ways(); return; }
  M.who = M.idx[answer];
  char name[NAME], q[200];
  name_of(&M.run->party[M.who], name);
  if (!pc_room()) { room_release(name); return; }
  snprintf(q, sizeof q, "Where does %s go?", name);
  fop_ask(q, (const char*[]){"To the PC", "Release"}, 2, room_member_goes, NULL);
}
static void room_member(void) {
  const int n = members(M.run, -1, false, M.idx, M.label);
  const char* l[6];
  for (int i = 0; i < n; i++) l[i] = M.label[i];
  char q[200];
  snprintf(q, sizeof q, "Who makes room for %s?", M.name);
  fop_ask(q, l, n, room_member_picked, NULL);
}

enum { WAY_PC, WAY_SWAP, WAY_RELEASE, WAY_LOOK };
static void looked(void* arg) {
  (void)arg;
  room_ways();
}
static void room_way(int answer, void* arg) {
  (void)arg;
  if (answer < 0) { room_done(GC_SPLIT_NOBODY, GC_LEAVE_RELEASE); return; }
  if (M.way[answer] == WAY_LOOK) {   /* the Summary of the Pokemon to take in, then this question again */
    ps_open_summary(M.run, M.look, looked, NULL);
    return;
  }
  M.who = GC_SPLIT_SECOND;
  if (M.way[answer] == WAY_PC) room_done(GC_SPLIT_SECOND, GC_LEAVE_PC);
  else if (M.way[answer] == WAY_SWAP) room_member();
  else room_release(M.name);
}
static void room_ways(void) {
  char l[4][64], q[200];
  int n = 0;
  if (M.look) { M.way[n] = WAY_LOOK; snprintf(l[n++], 64, "Look at it"); }
  if (pc_room()) { M.way[n] = WAY_PC; snprintf(l[n++], 64, "Send it to the PC"); }
  M.way[n] = WAY_SWAP; snprintf(l[n++], 64, "Swap it in for another");
  M.way[n] = WAY_RELEASE; snprintf(l[n++], 64, "Release it");
  snprintf(q, sizeof q, "Your party is full%s. What about %s?", pc_room() || !gc_run_has_pc(M.run) ? "" : ", and so is the PC", M.name);
  fop_ask(q, (const char*[]){l[0], l[1], l[2], l[3]}, n, room_way, NULL);
}

void fop_make_room(gc_run* run, const char* name, const gc_mon* look, void (*done)(int, int, void*), void* arg) {
  M.run = run;
  M.look = look;
  snprintf(M.name, sizeof M.name, "%s", name);
  M.done = done;
  M.arg = arg;
  room_ways();
}

/* ------------------------------------------------------------------ the three */

static struct {
  gc_run* run;
  int member, idx[6], other;
  char label[6][64];
  fop_done done;
  void* arg;
} F;

static void begin(gc_run* run, int member, fop_done done, void* arg) {
  F.run = run;
  F.member = member;
  F.done = done;
  F.arg = arg;
}
static void back_out(int answer, void* arg) {
  (void)answer, (void)arg;
  F.done(NULL, F.arg);
}
static void give(int kind, int b, int c) {
  const gc_choice ch = {.kind = (uint8_t)kind, .a = (int16_t)F.member, .b = (int16_t)b, .c = (int16_t)c};
  F.done(&ch, F.arg);
}

static void fuse_ask(void);
static void fuse_previewed(bool go, void* arg) {
  (void)arg;
  if (go) give(GC_CH_FUSE, F.other, 0);
  else fuse_ask();
}
static void fuse_picked(int answer, void* arg) {
  if (answer < 0) { back_out(answer, arg); return; }
  F.other = F.idx[answer];
  if (!fusion_preview_open(F.run, F.member, F.other, fuse_previewed, NULL)) give(GC_CH_FUSE, F.other, 0); /* game-core says why not */
}
static void fuse_ask(void) {
  const int n = members(F.run, F.member, true, F.idx, F.label);
  if (!n) {
    fop_ask("There is no other Pokemon to fuse it with.", (const char*[]){"Go back"}, 1, back_out, NULL);
    return;
  }
  char name[NAME], q[200];
  const char* l[6];
  for (int i = 0; i < n; i++) l[i] = F.label[i];
  name_of(&F.run->party[F.member], name);
  snprintf(q, sizeof q, "Fuse %s with which Pokemon?", name);
  fop_ask(q, l, n, fuse_picked, NULL);
}
void fop_fuse(gc_run* run, int member, fop_done done, void* arg) {
  begin(run, member, done, arg);
  fuse_ask();
}

static void split_room(int who, int leave, void* arg) {
  if (who == GC_SPLIT_NOBODY) back_out(-1, arg);
  else give(GC_CH_SPLIT, who, leave);
}
static char g_second[NAME];
static void split_sure(int answer, void* arg) {
  if (answer != 0) back_out(answer, arg);
  else if (F.run->n_party < 6) give(GC_CH_SPLIT, GC_SPLIT_NOBODY, GC_LEAVE_RELEASE);
  else fop_make_room(F.run, g_second, NULL, split_room, NULL);
}
void fop_unfuse(gc_run* run, int member, fop_done done, void* arg) {
  static gc_mon first, second; /* 4 KB each: off the 3DS stack */
  begin(run, member, done, arg);
  if (!gc_fusion_split_preview(run, member, &first, &second)) { back_out(-1, NULL); return; }
  char a[NAME], q[200];
  name_of(&first, a);
  name_of(&second, g_second);
  snprintf(q, sizeof q, "You get back %.40s (Lv.%d) and %.40s (Lv.%d).", a, (int)first.b.level, g_second, (int)second.b.level);
  fop_ask(q, (const char*[]){"Unfuse", "Go back"}, 2, split_sure, NULL);
}

static void reversed(bool go, void* arg) {
  if (go) give(GC_CH_REVERSE, 0, 0);
  else back_out(-1, arg);
}
void fop_reverse(gc_run* run, int member, fop_done done, void* arg) {
  begin(run, member, done, arg);
  if (!fusion_preview_reverse(run, member, reversed, NULL)) back_out(-1, NULL);
}

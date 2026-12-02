/* achv_screen_test: the Achievements list (source/achv_screen.c) on the host, over game-core's real achievement table and a fake drawing layer.
 *
 *   make achv_screen_test && build/achv_screen_test
 *
 * Checks: the list goes by Part with a title row above each section; every achievement is listed once and can be reached with the buttons (paging
 * included) and by taps; UP from the first goes to the last and DOWN from the last to the first, paging stops at the ends; a finished one says "Done", a
 * counting one how far it is, a plain one nothing; the top screen has the highlighted one in full (section, name, what it asks, reward, state) and fills
 * all 400 x 240; an achievement about a character shows his sprite (read only once the selection has rested, one at a time, freed on leaving, D'Arby's
 * and Jobin's battle sprite first; the Pillar Men set shows its three members side by side; a Part's set shows its logo); the screen changes nothing of the profile; B leaves once. Exit 1 on a failed check. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "achv_screen.h"
#include "cc/jojo.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

static int checks, failed;
#define CHECK(cond, ...)                                  \
  do {                                                    \
    checks++;                                             \
    if (!(cond)) {                                        \
      failed++;                                           \
      if (failed < 40) {                                  \
        printf("FAIL line %d: %s: ", __LINE__, #cond);    \
        printf(__VA_ARGS__);                              \
        printf("\n");                                     \
      }                                                   \
    }                                                     \
  } while (0)

/* ------------------------------------------------------------------ fakes */

typedef struct {
  float x, y;
  int screen;
  char text[400];
} drawn_t;
#define DRAWN_MAX 512
static drawn_t g_drawn[DRAWN_MAX];
static int n_drawn, g_which;
typedef struct { float x, y, w, h; int screen; } rect_t;
static rect_t g_rects[32], g_windows[8];
static int n_rects, n_windows;
static ui_screen* g_top;
static int n_select, n_exit;

const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, 0xFFFFFFFFu};

/* the sprites: which keys the SD card has, what was asked of the image layer */
static char g_exists[8][64];
static int n_exists;
static bool g_all_exist;
static int n_has, n_drops, n_pics;
static char g_has_keys[16][64], g_drop_keys[16][64];
typedef struct { char key[64]; float x, y, sx, sy, ox, oy; } pic_t;
static pic_t g_pic, g_pics[4]; /* the last picture drawn, and every one drawn since the last draw() */
static int g_img_w = 60, g_img_h = 99;

static void exists_only(const char* a, const char* b) {
  g_all_exist = false;
  n_exists = 0;
  if (a) snprintf(g_exists[n_exists++], sizeof g_exists[0], "%s", a);
  if (b) snprintf(g_exists[n_exists++], sizeof g_exists[0], "%s", b);
}
bool img_has(const char* key) {
  if (n_has < 16) snprintf(g_has_keys[n_has], sizeof g_has_keys[0], "%s", key);
  n_has++;
  if (g_all_exist) return true;
  for (int i = 0; i < n_exists; i++)
    if (!strcmp(g_exists[i], key)) return true;
  return false;
}
void img_drop(const char* key) {
  if (n_drops < 16) snprintf(g_drop_keys[n_drops], sizeof g_drop_keys[0], "%s", key);
  n_drops++;
}
int img_w(const char* key, const char* frame) { (void)key, (void)frame; return g_img_w; }
int img_h(const char* key, const char* frame) { (void)key, (void)frame; return g_img_h; }
void img_draw_opts(const char* key, const char* frame, float x, float y, const rr_draw_opts* o) {
  (void)frame;
  snprintf(g_pic.key, sizeof g_pic.key, "%s", key);
  g_pic.x = x, g_pic.y = y, g_pic.sx = o->scale_x, g_pic.sy = o->scale_y, g_pic.ox = o->origin_x, g_pic.oy = o->origin_y;
  if (n_pics < 4) g_pics[n_pics] = g_pic;
  n_pics++;
}

void ui_set(ui_screen* s) { g_top = s; }
void ui_play_select(void) { n_select++; }
void ui_play_error(void) {}
bool ui_space(ui_space_id sp) {
  const bool top = sp == UI_FIELD || sp == UI_FIELD_UI || sp == UI_TOP_CANVAS || sp == UI_TOP_CANVAS_UI || sp == UI_PHYS_TOP;
  return top == (g_which == 0);
}
void rr_rect(float x, float y, float w, float h, rr_color c) {
  (void)c;
  if (n_rects < 32) g_rects[n_rects++] = (rect_t){x, y, w, h, g_which};
}
void ui_window(float x, float y, float w, float h, win_variant v) {
  (void)v;
  if (n_windows < 8) g_windows[n_windows++] = (rect_t){x, y, w, h, g_which};
}
void ui_cursor(float x, float y) { (void)x, (void)y; }
text_opts text_defaults(void) {
  text_opts o;
  memset(&o, 0, sizeof o);
  o.chars = TEXT_ALL;
  return o;
}
float text_width(text_style st, const char* s, const text_opts* o) {
  (void)st, (void)o;
  return 6.0f * (float)strlen(s);
}
float text_height(text_style st, const char* s, const text_opts* o) {
  (void)st, (void)o;
  int lines = 1;
  for (const char* p = s; *p; p++) lines += *p == '\n';
  return 14.0f * (float)lines;
}
float hint_x(text_style st, float x0, const char* const* texts, int i) {
  float x = x0;
  for (int k = 0; k < i; k++) x += text_width(st, texts[k], NULL) + HINT_GAP;
  return x;
}
int hint_at(text_style st, float x0, const char* const* texts, int n, float x) {
  for (int i = 0; i < n; i++)
    if (x < hint_x(st, x0, texts, i + 1) - HINT_GAP / 2.0f) return i;
  return -1;
}
float text_draw(text_style st, float x, float y, const char* s, const text_opts* o) {
  (void)st, (void)o;
  if (n_drawn < DRAWN_MAX) {
    drawn_t* d = &g_drawn[n_drawn++];
    d->x = x;
    d->y = y;
    d->screen = g_which;
    snprintf(d->text, sizeof d->text, "%s", s);
  }
  return 6.0f * (float)strlen(s);
}
void text_wrap(text_style st, const char* s, const text_opts* o, char* out, int n) {
  (void)st, (void)o;
  snprintf(out, (size_t)n, "%s", s);
}

/* ------------------------------------------------------------------ helpers */

static gc_system S;
static void exited(void* arg) { n_exit += *(int*)arg; }

static void draw(int which) {
  n_drawn = n_rects = n_windows = n_pics = 0;
  g_which = which;
  g_top->draw(g_top, which ? RR_BOTTOM : RR_TOP);
}
static bool has_text(int screen, const char* needle) {
  for (int i = 0; i < n_drawn; i++)
    if (g_drawn[i].screen == screen && strstr(g_drawn[i].text, needle)) return true;
  return false;
}
/* the y of a text drawn exactly as `s` on a screen (not inside a longer one: the Phantom Blood set is also in "Part 1: Phantom Blood"), -1 if none */
static float text_y(int screen, const char* s) {
  for (int i = 0; i < n_drawn; i++)
    if (g_drawn[i].screen == screen && !strcmp(g_drawn[i].text, s)) return g_drawn[i].y;
  return -1;
}
static void press(ui_button b) { g_top->input(g_top, b); }
static void update(float ms) { g_top->update(g_top, ms); }
/* the achievement the list shows at a position (gc_achv_order) */
static const gc_achv_def* D(int pos) { return &gc_achv_defs[gc_achv_order(pos)]; }
static int pos_of_id(int id) {
  for (int p = 0; p < GC_ACHV_COUNT; p++)
    if (gc_achv_order(p) == id) return p;
  return -1;
}
/* the row of a position: a title row comes before the first position of every section, and the sections are all there */
static int row_of(int pos) { return pos + gc_achv_section(pos) + 1; }
static int cur; /* the selected position, followed by the helpers below */
static void step_to(int pos) {
  while (cur < pos) press(BTN_DOWN), cur++;
  while (cur > pos) press(BTN_UP), cur--;
}
static void reopen(const achv_args* a) {
  achv_screen_open(a);
  cur = 0;
}
static const char* key_of(const char* name) {
  static char buf[64];
  snprintf(buf, sizeof buf, "images/trainer/custom/%s", name);
  return buf;
}

int main(void) {
  gc_system_init_defaults(&S);
  int one = 1;
  const achv_args a = {&S, exited, &one};
  reopen(&a);
  CHECK(g_top != NULL, "the screen is up");
  CHECK(cc_jojo_count >= (unsigned)GC_JOJO_COUNT, "the character table covers every challenger");

  /* the first page: a title, Jonathan's two, the next Part's title and its first achievements */
  draw(1);
  char zero_of[16], four_of[16]; /* the total is the table's own: the list grows with each batch of characters */
  snprintf(zero_of, sizeof zero_of, "0/%d", GC_ACHV_COUNT);
  snprintf(four_of, sizeof four_of, "4/%d", GC_ACHV_COUNT);
  CHECK(has_text(1, "Achievements") && has_text(1, zero_of), "title and count");
  CHECK(has_text(1, "Part 1: Phantom Blood") && !has_text(1, "Part 2: Battle Tendency"), "Part 1 fills the first page (its title and six of its nine achievements)");
  CHECK(has_text(1, D(0)->name) && has_text(1, D(5)->name), "the first six achievements fill the other six rows");
  CHECK(text_y(1, D(6)->name) < 0, "the seventh is on the next page");
  CHECK(has_text(1, "1 Egg Voucher"), "the reward of a row");
  CHECK(n_rects > 0 && g_rects[0].screen == 1 && g_rects[0].x == 0 && g_rects[0].y == 0 && g_rects[0].w == 320 && g_rects[0].h == 240, "the bottom screen is filled");

  /* every achievement can be reached one step at a time; the top screen shows it in full, its section, and it is on the page with its title above when it
   * is the first of its section */
  for (int i = 0; i < GC_ACHV_COUNT; i++) {
    draw(0);
    CHECK(has_text(0, D(i)->name), "top shows %s", D(i)->name);
    CHECK(has_text(0, D(i)->desc), "top shows what %d asks", i);
    CHECK(has_text(0, gc_achv_reward_name(D(i))), "top shows the reward of %d", i);
    CHECK(has_text(0, gc_achv_section_name(gc_achv_section(i))), "top shows the section of %d", i);
    draw(1);
    CHECK(has_text(1, D(i)->name), "row %d is on the page", i);
    if (i == 0 || gc_achv_section(i) != gc_achv_section(i - 1))
      CHECK(has_text(1, gc_achv_section_name(gc_achv_section(i))), "the title of section %d is on the page with its first achievement (%d)", gc_achv_section(i), i);
    if (i < GC_ACHV_COUNT - 1) press(BTN_DOWN);
  }
  cur = GC_ACHV_COUNT - 1;

  /* DOWN from the last goes to the first, UP from the first to the last (lorenzo, 2026-11-23) */
  int sel = n_select;
  press(BTN_DOWN);
  cur = 0;
  CHECK(n_select == sel + 1, "going round plays the sound");
  draw(0);
  CHECK(has_text(0, D(0)->name), "DOWN from the last is the first");
  draw(1);
  CHECK(has_text(1, "Part 1: Phantom Blood") && has_text(1, D(0)->name), "and the list is at its top, with the first title");
  press(BTN_UP);
  cur = GC_ACHV_COUNT - 1;
  draw(0);
  CHECK(has_text(0, D(GC_ACHV_COUNT - 1)->name), "UP from the first is the last");
  draw(1);
  CHECK(has_text(1, D(GC_ACHV_COUNT - 1)->name) && has_text(1, D(GC_ACHV_COUNT - 7)->name), "and the list shows its end (the last rows)");
  for (int i = 0; i < 3; i++) press(BTN_UP), cur--;
  draw(0);
  CHECK(has_text(0, D(GC_ACHV_COUNT - 4)->name), "and walks back up from there");
  for (int i = 0; i < GC_ACHV_COUNT + 40; i++) press(BTN_UP), cur = (cur + GC_ACHV_COUNT - 1) % GC_ACHV_COUNT;
  draw(0);
  CHECK(has_text(0, D(cur)->name), "many presses of UP go round and round (at %d)", cur);

  /* paging: seven rows, a title row counts as one and is stepped over; no wrapping at the ends. From every position, against the rule written out here. */
  for (int p = 0; p < GC_ACHV_COUNT; p++) {
    for (int dir = -1; dir <= 1; dir += 2) {
      reopen(&a);
      step_to(p);
      press(dir > 0 ? BTN_RIGHT : BTN_LEFT);
      int row = row_of(p) + dir * 7;
      const int last_row = row_of(GC_ACHV_COUNT - 1);
      if (row < 0) row = 0;
      if (row > last_row) row = last_row;
      int want = -1;
      for (int q = 0; q < GC_ACHV_COUNT; q++)
        if (row_of(q) == row) want = q;
      if (want < 0) { /* a title: going on, the first achievement after it; going back, the last one before it, or the first of the list at the very top */
        for (int q = 0; q < GC_ACHV_COUNT && want < 0; q++)
          if (dir > 0 ? row_of(q) > row : row_of(q) > row) want = q;
        if (dir < 0) {
          want = -1;
          for (int q = 0; q < GC_ACHV_COUNT; q++)
            if (row_of(q) < row) want = q;
          if (want < 0) want = 0;
        }
      }
      int found = -1, n_found = 0;
      draw(0);
      for (int q = 0; q < GC_ACHV_COUNT; q++)
        if (has_text(0, D(q)->name) && has_text(0, D(q)->desc)) found = q, n_found++;
      CHECK(n_found == 1 && found == want, "%s from position %d (row %d): at %d, expected %d", dir > 0 ? "RIGHT" : "LEFT", p, row_of(p), found, want);
    }
  }
  reopen(&a);
  press(BTN_LEFT);
  draw(0);
  CHECK(has_text(0, D(0)->name), "LEFT at the start stays at the first");
  step_to(GC_ACHV_COUNT - 1);
  press(BTN_RIGHT);
  draw(0);
  CHECK(has_text(0, D(GC_ACHV_COUNT - 1)->name), "RIGHT at the end stays at the last");
  press(BTN_RIGHT);
  press(BTN_RIGHT);
  draw(0);
  CHECK(has_text(0, D(GC_ACHV_COUNT - 1)->name), "and keeps staying");

  /* states: a plain one says nothing on its row, a counting one how far it is, a finished one "Done" */
  reopen(&a);
  gc_achv_jojo_won(&S, GC_JOJO_KARS, 1, true);
  gc_achv_jojo_won(&S, GC_JOJO_WAMUU, 1, false);
  gc_achv_evaluate(&S, "x", 1, NULL);
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KARS)));
  draw(1);
  CHECK(has_text(1, "Done"), "a finished one");
  draw(0);
  CHECK(has_text(0, "Done"), "and the top screen says so");
  step_to(pos_of_id(17)); /* the Pillar Men set */
  draw(0);
  CHECK(has_text(0, gc_achv_defs[17].name) && has_text(0, "Progress: 2/3"), "the top screen says the progress of a counting one");
  draw(1);
  CHECK(has_text(1, "2/3"), "the Pillar Men set has 2 of 3");
  CHECK(has_text(1, four_of), "four finished (Kars, Wamuu, Untouched and Flawless Kars: Kars fell with nobody fainted)");
  step_to(pos_of_id(24)); /* Five Faces, in the section of the counts */
  draw(1);
  CHECK(has_text(1, "2/5"), "Five Faces has 2 of 5");
  draw(0);
  CHECK(has_text(0, "Every Part"), "and says it belongs to every Part");

  static gc_system before; /* the profile as it is from here on: the screen must leave it as it is */
  memcpy(&before, &S, sizeof S);

  /* a tap on a row points at it; a tap on a title does nothing; a tap on the hint leaves */
  reopen(&a);
  draw(1);
  sel = n_select;
  CHECK(!g_top->touch(g_top, 100, 30 + 4 + 0 * 26 + 5) && n_select == sel, "a tap on the first title does nothing");
  /* Part 1 (its title, then Jonathan's, Speedwagon's, Tarkus & Bruford's and Zeppeli's pairs and the Phantom Blood set) is longer than a page: page on
   * until Part 2's title is shown (at most three pages) */
  float part2_y = -1;
  for (int page = 0; page < 3 && part2_y < 0; page++) {
    press(BTN_RIGHT);
    draw(1);
    part2_y = text_y(1, "Part 2: Battle Tendency");
  }
  sel = n_select;
  CHECK(part2_y >= 0 && !g_top->touch(g_top, 100, part2_y + 2) && n_select == sel, "nor one on the second (on the next page)");
  reopen(&a);
  draw(1);
  sel = n_select;
  CHECK(g_top->touch(g_top, 100, 30 + 4 + 2 * 26 + 5) && n_select == sel + 1, "a tap on a row points at it (the second achievement)");
  draw(0);
  CHECK(has_text(0, D(1)->name), "the tapped row is the highlighted one");
  CHECK(g_top->touch(g_top, 100, 30 + 4 + 5 * 26 + 5), "a tap on a row further down");
  draw(0);
  CHECK(has_text(0, D(4)->name), "the sixth row (after one title) is the fifth achievement");
  CHECK(g_top->touch(g_top, 100, 30 + 4 + 4 * 26) , "a tap on the first pixel row of the fifth row");
  draw(0);
  CHECK(has_text(0, D(3)->name), "is the fourth achievement (rows: title, then five)");
  CHECK(g_top->touch(g_top, 100, 30 + 4 + 4 * 26 - 1), "and on the last pixel row of the one above");
  draw(0);
  CHECK(has_text(0, D(2)->name), "is the third");
  CHECK(!g_top->touch(g_top, 330, 100) && !g_top->touch(g_top, 2, 100), "a tap beside the list is not taken");
  CHECK(!g_top->touch(g_top, 100, 224), "a tap on a hint that is not B does nothing");
  CHECK(n_exit == 0, "not left yet");

  /* ---- the top screen: all of its 400 x 240 ---- */
  reopen(&a);
  step_to(pos_of_id(24)); /* Five Faces: no character, no members, no logo */
  draw(0);
  CHECK(n_rects > 0 && g_rects[0].screen == 0 && g_rects[0].x == 0 && g_rects[0].y == 0 && g_rects[0].w == 400 && g_rects[0].h == 240, "the top screen is filled, not just the 320 x 180 field");
  CHECK(n_windows == 1 && g_windows[0].x == 8 && g_windows[0].y == 8 && g_windows[0].w == 384 && g_windows[0].h == 224, "an achievement with no character has one window over the screen");
  CHECK(n_pics == 0, "and no picture");
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KIRA)));
  draw(0);
  CHECK(n_windows == 2 && g_windows[0].x == 8 && g_windows[0].w == 176 && g_windows[1].x == 192 && g_windows[1].x + g_windows[1].w == 392 && g_windows[1].h == 224,
        "a character's achievement has a window for the sprite and one for the words, edge to edge");

  /* ---- the sprites ---- */
  g_all_exist = true;
  reopen(&a);
  n_has = n_drops = 0;
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KIRA)));
  draw(0);
  CHECK(n_has == 0 && n_pics == 0, "nothing is read from the SD card before the selection rests");
  update(100);
  CHECK(n_has == 0, "100 ms is not resting");
  update(50);
  CHECK(n_has == 1 && !strcmp(g_has_keys[0], "images/trainer/custom/kira"), "after 140 ms Kira's sprite is looked up (%s)", g_has_keys[0]);
  draw(0);
  CHECK(n_pics == 1 && !strcmp(g_pic.key, "images/trainer/custom/kira"), "and drawn");
  CHECK(g_pic.x == 8 + 88 && g_pic.y == 8 + 224 - 10 && g_pic.ox == 0.5f && g_pic.oy == 1.0f, "centred in its window, feet near its bottom (%.0f, %.0f)", g_pic.x, g_pic.y);
  CHECK(g_pic.sx == 1.0f && g_pic.sy == 1.0f, "a 60 x 99 sprite is shown at its own size, not doubled (%.2f)", g_pic.sx);
  update(50);
  update(50);
  CHECK(n_has == 1, "and looked up once, not every frame");
  /* the Flawless one is the same character: nothing new is read */
  press(BTN_DOWN);
  cur = pos_of_id(gc_achv_jojo_id(GC_JOJO_KIRA)) + 1;
  CHECK(gc_achv_character(gc_achv_order(cur)) == GC_JOJO_KIRA, "the next one is Kira's Flawless");
  update(200);
  CHECK(n_has == 1 && n_drops == 0, "the same character keeps his sprite (no read, no drop)");
  /* another character: the first is freed and the new one read after the rest */
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_JOTARO)));
  draw(0);
  CHECK(n_pics == 0, "a new character shows no sprite until it is read");
  update(200);
  CHECK(n_drops == 1 && !strcmp(g_drop_keys[0], "images/trainer/custom/kira"), "the old sprite is freed (%s)", n_drops ? g_drop_keys[0] : "none");
  CHECK(n_has == 2 && !strcmp(g_has_keys[1], key_of(cc_jojo_chars[GC_JOJO_JOTARO].id)), "and the new one read");
  draw(0);
  CHECK(n_pics == 1 && !strcmp(g_pic.key, key_of(cc_jojo_chars[GC_JOJO_JOTARO].id)), "and drawn");
  /* a held button: the selection never rests, nothing is read */
  const int has0 = n_has;
  for (int i = 0; i < 40; i++) {
    press(BTN_DOWN);
    update(50);
  }
  cur = (cur + 40) % GC_ACHV_COUNT;
  CHECK(n_has == has0, "a held button reads nothing (%d reads)", n_has - has0);
  /* a wide sprite is not doubled when two of it would not fit; one taller than the window is shrunk */
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KIRA)));
  g_img_w = 106, g_img_h = 92;
  update(200);
  draw(0);
  CHECK(n_pics == 1 && g_pic.sx == 1.0f, "a 106 px wide sprite is shown once its size (%.2f)", g_pic.sx);
  g_img_w = 300, g_img_h = 100;
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_JOTARO)));
  update(200);
  draw(0);
  CHECK(n_pics == 1 && g_pic.sx < 1.0f && g_pic.sx * 300 <= 160 + 0.01f, "one wider than its window is shrunk to fit (%.2f)", g_pic.sx);
  g_img_w = 60, g_img_h = 99;

  /* a sprite the SD card does not have: the words stay, nothing is drawn, nothing breaks */
  exists_only(NULL, NULL);
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_GYRO)));
  update(200);
  draw(0);
  CHECK(n_pics == 0 && n_windows == 2 && has_text(0, D(cur)->name), "a missing sprite leaves the words and no picture");
  g_all_exist = true;

  /* D'Arby and Jobin: their battle sprite when the card has one, else the encounter sprite */
  exists_only("images/trainer/custom/darby_battle", "images/trainer/custom/darby");
  step_to(pos_of_id(GC_ACHV_DARBY));
  update(200);
  draw(0);
  CHECK(n_pics == 1 && !strcmp(g_pic.key, "images/trainer/custom/darby_battle"), "D'Arby's battle sprite first (%s)", g_pic.key);
  exists_only("images/trainer/custom/darby", NULL);
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KARS)));
  update(200); /* another character's sprite is the loaded one, so D'Arby's is read again */
  step_to(pos_of_id(GC_ACHV_DARBY_REMATCH));
  update(200);
  draw(0);
  CHECK(n_pics == 1 && !strcmp(g_pic.key, "images/trainer/custom/darby"), "else his encounter sprite (%s)", g_pic.key);
  exists_only("images/trainer/custom/jobin_battle", NULL);
  step_to(pos_of_id(GC_ACHV_JOBIN));
  update(200);
  draw(0);
  CHECK(n_pics == 1 && !strcmp(g_pic.key, "images/trainer/custom/jobin_battle") && has_text(0, "Part 8: JoJolion"), "Jobin's (%s), in Part 8", g_pic.key);
  step_to(pos_of_id(GC_ACHV_JOBIN_PUNISH));
  draw(0);
  CHECK(n_windows == 2, "his second achievement has a picture window too");
  g_all_exist = true;

  /* every challenger's two achievements ask for his own file (the character table's id), and the sets and counts ask for none */
  for (int j = 0; j < GC_JOJO_COUNT; j++) {
    for (int k = 0; k < 2; k++) {
      reopen(&a);
      n_has = 0;
      step_to(pos_of_id(k ? gc_achv_flawless_id(j) : gc_achv_jojo_id(j)));
      update(200);
      CHECK(n_has == 1 && !strcmp(g_has_keys[0], key_of(cc_jojo_chars[j].id)), "challenger %d (%s) %s: %s", j, cc_jojo_chars[j].id, k ? "Flawless" : "Defeat", n_has ? g_has_keys[0] : "no read");
    }
  }
  for (int id = 0; id < GC_ACHV_COUNT; id++) {   /* every other achievement is about nobody (17, the Pillar Men, has its members: see below) */
    if (id == 17 || achv_set_part(id) || gc_achv_character(id) >= 0 || id == GC_ACHV_DARBY || id == GC_ACHV_DARBY_REMATCH || id == GC_ACHV_JOBIN || id == GC_ACHV_JOBIN_PUNISH) continue;
    reopen(&a);
    n_has = 0;
    step_to(pos_of_id(id));
    update(200);
    draw(0);
    CHECK(n_has == 0 && n_pics == 0 && n_windows == 1, "achievement %d is about no character, has no members and no logo: no picture", id);
  }
  CHECK(!strcmp(key_of(cc_jojo_chars[GC_JOJO_KIRA].id), "images/trainer/custom/kira"), "Kira's file is kira");

  /* ---- the Part sets show their Part's logo (lorenzo, 2026-11-29): images/achv/part<n>, one picture in the middle of the window ---- */
  {
    int seen[10] = {0}, n_sets = 0;
    for (int id = -2; id < GC_ACHV_COUNT + 2; id++) {
      const int p = achv_set_part(id);
      if (!p) continue;
      n_sets++;
      CHECK(p >= 1 && p <= 9 && !seen[p], "achievement %d shows the logo of Part %d, which no other one shows", id, p);
      if (p >= 1 && p <= 9) seen[p] = 1;
      CHECK(id >= 0 && id < GC_ACHV_COUNT && gc_achv_section(pos_of_id(id)) == GC_SECTION_PART1 + p - 1, "achievement %d is in the section of Part %d", id, p);
      CHECK(gc_achv_character(id) < 0 && gc_achv_members(id) == 0, "achievement %d is a set about no one character", id);
    }
    CHECK(n_sets == 9 && achv_set_part(17) == 0 && achv_set_part(GC_ACHV_PHANTOM_BLOOD) == 1 && achv_set_part(18) == 2 && achv_set_part(GC_ACHV_JOJOLION) == 8 &&
          achv_set_part(GC_ACHV_JOJOLANDS) == 9,
          "nine Part sets: Phantom Blood is Part 1, Battle Tendency 2, JoJolion 8, The JoJoLands 9; the Pillar Men show their members, not a logo");
    g_all_exist = true;
    for (int id = 0; id < GC_ACHV_COUNT; id++) {
      const int p = achv_set_part(id);
      if (!p) continue;
      char want[64];
      snprintf(want, sizeof want, "images/achv/part%d", p);
      reopen(&a);
      n_has = n_drops = 0;
      step_to(pos_of_id(id));
      draw(0);
      CHECK(n_windows == 2 && g_windows[0].x == 8 && g_windows[0].w == 176 && g_windows[1].x == 192, "set %d has a picture window and the words", id);
      CHECK(n_pics == 0 && n_has == 0, "set %d: nothing read before the selection rests", id);
      update(100);
      CHECK(n_has == 0, "set %d: 100 ms is not resting", id);
      update(50);
      CHECK(n_has == 1 && !strcmp(g_has_keys[0], want), "set %d: its logo %s is looked up, and only it (%s, %d reads)", id, want, n_has ? g_has_keys[0] : "none", n_has);
      draw(0);
      CHECK(n_pics == 1 && !strcmp(g_pic.key, want), "set %d: and drawn", id);
      CHECK(g_pic.x == 8 + 88 && g_pic.y == 8 + 112 && g_pic.ox == 0.5f && g_pic.oy == 0.5f, "set %d: in the middle of the window (%.1f, %.1f, origin %.1f %.1f)", id, g_pic.x, g_pic.y, g_pic.ox, g_pic.oy);
      update(200);
      CHECK(n_has == 1 && n_drops == 0, "set %d: read once, not every frame", id);
    }
    /* the sizes: Phantom Blood's 128 x 62 and a 97 x 38 one are shown once their size; a small one is doubled */
    reopen(&a);
    step_to(pos_of_id(GC_ACHV_PHANTOM_BLOOD));
    update(200);
    g_img_w = 128, g_img_h = 62;
    draw(0);
    CHECK(n_pics == 1 && g_pic.sx == 1.0f && g_pic.sy == 1.0f, "a 128 x 62 logo is shown at its size (%.2f)", g_pic.sx);
    g_img_w = 97, g_img_h = 38;
    draw(0);
    CHECK(n_pics == 1 && g_pic.sx == 1.0f, "a 97 x 38 one too (%.2f)", g_pic.sx);
    g_img_w = 50, g_img_h = 20;
    draw(0);
    CHECK(n_pics == 1 && g_pic.sx == 2.0f, "a 50 x 20 one is doubled (%.2f)", g_pic.sx);
    g_img_w = 60, g_img_h = 99;
    /* a logo not on the card: the window stays, empty, and no trainer sprite of that name is tried */
    exists_only(NULL, NULL);
    reopen(&a);
    n_has = 0;
    step_to(pos_of_id(19));
    update(200);
    draw(0);
    CHECK(n_pics == 0 && n_windows == 2 && n_has == 1 && !strcmp(g_has_keys[0], "images/achv/part3"), "Stardust Crusaders' logo missing: no picture, the window stays, nothing else tried");
    g_all_exist = true;
    /* from a logo to a character and back: each frees the other */
    reopen(&a);
    n_has = n_drops = 0;
    step_to(pos_of_id(20));
    update(200);
    step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KIRA)));
    draw(0);
    CHECK(n_pics == 0, "Kira's sprite is not drawn before it is read, nor the logo");
    update(200);
    CHECK(n_drops == 1 && !strcmp(g_drop_keys[0], "images/achv/part4"), "Diamond Is Unbreakable's logo is freed (%s)", n_drops ? g_drop_keys[0] : "none");
    CHECK(n_has == 2 && !strcmp(g_has_keys[1], key_of(cc_jojo_chars[GC_JOJO_KIRA].id)), "and Kira's sprite read");
    step_to(pos_of_id(20));
    update(200);
    CHECK(n_drops == 2 && !strcmp(g_drop_keys[1], key_of(cc_jojo_chars[GC_JOJO_KIRA].id)) && n_has == 3 && !strcmp(g_has_keys[2], "images/achv/part4"), "back: Kira freed, the logo read again");
    draw(0);
    CHECK(n_pics == 1 && !strcmp(g_pic.key, "images/achv/part4") && g_pic.oy == 0.5f, "and drawn as a logo");
    /* one set to the next: the old logo freed, the new one read */
    step_to(pos_of_id(21));
    update(200);
    CHECK(n_drops == 3 && !strcmp(g_drop_keys[2], "images/achv/part4") && n_has == 4 && !strcmp(g_has_keys[3], "images/achv/part5"), "Golden Wind next: part4 freed, part5 read");
    /* leaving frees it */
    g_top->leave(g_top);
    CHECK(n_drops == 4 && !strcmp(g_drop_keys[3], "images/achv/part5"), "leaving frees the logo");
  }

  /* ---- the Pillar Men: a small set shows its three members side by side (lorenzo, 2026-11-29; a Part's set is to show its logo) ---- */
  CHECK(GC_JOJO_KARS < GC_JOJO_WAMUU && GC_JOJO_WAMUU < GC_JOJO_ESIDISI, "the members are read in the character table's order: Kars, Wamuu, Esidisi");
  char mkey[3][64];
  snprintf(mkey[0], sizeof mkey[0], "%s", key_of(cc_jojo_chars[GC_JOJO_KARS].id));
  snprintf(mkey[1], sizeof mkey[1], "%s", key_of(cc_jojo_chars[GC_JOJO_WAMUU].id));
  snprintf(mkey[2], sizeof mkey[2], "%s", key_of(cc_jojo_chars[GC_JOJO_ESIDISI].id));
  g_all_exist = true;
  reopen(&a);
  n_has = n_drops = 0;
  step_to(pos_of_id(17));
  draw(0);
  CHECK(n_windows == 2 && g_windows[0].x == 8 && g_windows[0].w == 176 && g_windows[1].x == 192, "the Pillar Men have a picture window and the words, like a character");
  CHECK(n_pics == 0 && n_has == 0, "no picture is read before the selection rests");
  update(100);
  CHECK(n_has == 0, "100 ms is not resting");
  update(50);
  CHECK(n_has == 3 && !strcmp(g_has_keys[0], mkey[0]) && !strcmp(g_has_keys[1], mkey[1]) && !strcmp(g_has_keys[2], mkey[2]), "then Kars, Wamuu and Esidisi are looked up, in that order (%d reads)", n_has);
  draw(0);
  CHECK(n_pics == 3 && !strcmp(g_pics[0].key, mkey[0]) && !strcmp(g_pics[1].key, mkey[1]) && !strcmp(g_pics[2].key, mkey[2]), "and drawn, left to right");
  for (int i = 0; i < 3 && n_pics == 3; i++) {
    const float centre = 8 + 176.0f * ((float)i + 0.5f) / 3.0f;
    CHECK(g_pics[i].x > centre - 0.01f && g_pics[i].x < centre + 0.01f && g_pics[i].y == 8 + 224 - 10 && g_pics[i].ox == 0.5f && g_pics[i].oy == 1.0f,
          "member %d stands in the middle of his third of the window, feet on one line (%.1f, %.1f)", i, g_pics[i].x, g_pics[i].y);
    CHECK(g_pics[i].sx == g_pics[0].sx && g_pics[i].sx == g_pics[i].sy, "all three at one scale");
    CHECK(60 * g_pics[i].sx <= 176.0f / 3.0f - 4.0f + 0.01f && g_pics[i].sx > 0.9f, "a 60 px sprite is shrunk to its third and no more (%.3f)", g_pics[i].sx);
  }
  /* small sprites stay at their own size (lorenzo 2026-12-01: one scale for all); a tall one is shrunk to the window's height */
  g_img_w = 20, g_img_h = 30;
  draw(0);
  CHECK(n_pics == 3 && g_pics[0].sx == 1.0f && g_pics[2].sx == 1.0f, "a 20 x 30 sprite is not doubled (%.2f)", g_pics[0].sx);
  g_img_w = 30, g_img_h = 400;
  draw(0);
  CHECK(n_pics == 3 && g_pics[1].sx * 400 <= 208.01f && g_pics[1].sx < 1.0f, "a sprite taller than the window is shrunk to fit (%.2f)", g_pics[1].sx);
  g_img_w = 60, g_img_h = 99;
  update(200);
  update(200);
  CHECK(n_has == 3 && n_drops == 0, "looked up once, not every frame");

  /* one of them not on the card: the others stay in their own thirds */
  exists_only(mkey[0], mkey[2]);
  reopen(&a);
  step_to(pos_of_id(17));
  update(200);
  draw(0);
  CHECK(n_pics == 2 && !strcmp(g_pics[0].key, mkey[0]) && !strcmp(g_pics[1].key, mkey[2]) && n_windows == 2, "Wamuu's file is missing: Kars and Esidisi are drawn, the window stays");
  CHECK(n_pics == 2 && g_pics[0].x < 8 + 176.0f / 3.0f && g_pics[1].x > 8 + 2 * 176.0f / 3.0f, "each in his own third: Kars on the left, Esidisi on the right, nobody moved over");
  g_all_exist = true;

  /* another achievement frees all three, and the next is read after the rest */
  reopen(&a);
  n_has = n_drops = 0;
  step_to(pos_of_id(17));
  update(200);
  CHECK(n_has == 3, "the Pillar Men are loaded");
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KIRA)));
  draw(0);
  CHECK(n_pics == 0, "Kira's sprite is not drawn before it is read, and nor are the Pillar Men's");
  update(200);
  CHECK(n_drops == 3 && !strcmp(g_drop_keys[0], mkey[0]) && !strcmp(g_drop_keys[1], mkey[1]) && !strcmp(g_drop_keys[2], mkey[2]), "all three are freed (%d drops)", n_drops);
  CHECK(n_has == 4 && !strcmp(g_has_keys[3], key_of(cc_jojo_chars[GC_JOJO_KIRA].id)), "and Kira's read");
  draw(0);
  CHECK(n_pics == 1 && !strcmp(g_pics[0].key, key_of(cc_jojo_chars[GC_JOJO_KIRA].id)), "and drawn alone");
  /* Kars's own achievement is a character's: his picture alone, centred, not a third */
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KARS)));
  update(200);
  draw(0);
  CHECK(n_pics == 1 && !strcmp(g_pics[0].key, mkey[0]) && g_pics[0].x == 8 + 88, "Kars's own achievement shows him alone, in the middle of the window (%.1f)", g_pics[0].x);
  /* the set's three straight to Kars alone: his name is the first of the three, but the three are freed and his read again */
  reopen(&a);
  n_has = n_drops = 0;
  step_to(pos_of_id(17));
  update(200);
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KARS)));
  update(200);
  draw(0);
  CHECK(n_has == 4 && n_drops == 3, "from the three to Kars alone the pictures are read again (%d reads, %d drops)", n_has, n_drops);
  CHECK(n_pics == 1 && g_pics[0].x == 8 + 88, "and he stands in the middle of the window (%.1f)", g_pics[0].x);
  /* a held button across the set reads nothing */
  reopen(&a);
  n_has = n_drops = 0;
  step_to(pos_of_id(17));
  for (int i = 0; i < 20; i++) {
    press(i % 2 ? BTN_UP : BTN_DOWN);
    update(50);
  }
  CHECK(n_has == 0, "a held button reads nothing, the set included (%d reads)", n_has);

  /* the set's pictures stay loaded when the next achievement has none (Five Faces), and leaving frees all three, once */
  reopen(&a);
  n_has = n_drops = 0;
  step_to(pos_of_id(17));
  update(200);
  step_to(pos_of_id(24));
  update(200);
  draw(0);
  CHECK(n_has == 3 && n_drops == 0 && n_pics == 0 && n_windows == 1, "an achievement with no picture has no picture window and reads nothing");
  g_top->leave(g_top);
  CHECK(n_drops == 3 && !strcmp(g_drop_keys[0], mkey[0]) && !strcmp(g_drop_keys[2], mkey[2]), "leaving frees all three (%d drops)", n_drops);
  g_top->leave(g_top);
  CHECK(n_drops == 3, "and only once");

  /* leaving frees the sprite that is loaded; a screen left reads nothing more */
  reopen(&a);
  n_has = n_drops = 0;
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_JOTARO)));
  update(200);
  g_top->leave(g_top);
  CHECK(n_drops == 1 && !strcmp(g_drop_keys[0], key_of(cc_jojo_chars[GC_JOJO_JOTARO].id)), "leaving frees the sprite");
  g_top->leave(g_top);
  CHECK(n_drops == 1, "and only once");
  reopen(&a);
  n_has = 0;
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KARS)));
  press(BTN_CANCEL);
  update(500);
  CHECK(n_has == 0, "a screen that was left reads no sprite");
  press(BTN_DOWN);
  CHECK(n_exit == 1, "B leaves once and the screen is closed to presses after that");

  /* the profile is only read */
  CHECK(!memcmp(&before, &S, sizeof S), "the screen changes nothing of the profile");
  reopen(&a);
  n_exit = 0;
  press(BTN_CANCEL);
  CHECK(n_exit == 1, "B leaves");
  press(BTN_CANCEL);
  g_top->touch(g_top, 12, 224);
  CHECK(n_exit == 1, "and only once");
  reopen(&a);
  CHECK(g_top->touch(g_top, 12, 224) && n_exit == 2, "the B hint leaves");

  printf("achv_screen_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

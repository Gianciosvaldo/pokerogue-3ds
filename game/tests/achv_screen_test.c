/* achv_screen_test: the Achievements list (source/achv_screen.c) on the host, over game-core's real achievement table and a fake drawing layer.
 *
 *   make achv_screen_test && build/achv_screen_test
 *
 * Checks: the list goes by Part with a title row above each section; every achievement is listed once and can be reached with the buttons (paging
 * included) and by taps; UP from the first goes to the last and DOWN from the last to the first, paging stops at the ends; a finished one says "Done", a
 * counting one how far it is, a plain one nothing; the top screen has the highlighted one in full (section, name, what it asks, reward, state) in one window
 * that fills all 400 x 240, with, on the right, its pictures (an achievement about a character shows his sprite; the Pillar Men set its three members
 * side by side; a Part's set its logo) or, when it has none, the icon of its reward at double size; every row has its picture in the slot left of the name
 * (the character's sprite, else the reward's icon at half size) and the name and second line at the same x as upstream's rows; whatever is not done is a
 * black shape, whatever is done is in colour; the pictures are read only once the selection has rested, one on each update, the selected achievement's
 * first, only what the page shows stays loaded and everything is freed on leaving (D'Arby's and Jobin's battle sprite first); upstream's own 76 follow as
 * one more section ("PokeRogue"): a row has its icon (a black shape while locked, "unknown" for a hidden secret one), its name ("???" until unlocked) and
 * points, the top screen its description (empty while hidden) and points, the count of the header includes them; the menus' image clock runs; the screen
 * changes nothing of the profile; B leaves
 * once. Exit 1 on a failed check. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "achv_art.h"
#include "achv_screen.h"
#include "cc/jojo.h"
#include "gc/up_achv.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"
#include "up_achv_text.h"
#include "vouchers_screen.h"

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
  float origin_x;   /* 1 = right-aligned at x */
  int screen;
  char text[400];
} drawn_t;
#define DRAWN_MAX 512
#define DRAWN_MAX_ICONS 64
static drawn_t g_drawn[DRAWN_MAX];
static int n_drawn, g_which;
typedef struct { float x, y, w, h; int screen; } rect_t;
static rect_t g_rects[32], g_windows[8];
static int n_rects, n_windows;
static ui_screen* g_top;
static int n_select, n_exit;

const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, 0xFFFFFFFFu};

/* the menus layer: what was drawn from the "items" atlas (upstream's achievement icons) and how often its clock ran */
typedef struct { char key[16], frame[40]; float x, y, scale; rr_color tint; int screen; } icon_t;
static icon_t g_icons[DRAWN_MAX_ICONS];
static int n_icons, n_mui_tick;
bool mui_image_ex(const char* key, const char* frame, float x, float y, const rr_draw_opts* o) {
  if (n_icons < DRAWN_MAX_ICONS) {
    icon_t* i = &g_icons[n_icons++];
    snprintf(i->key, sizeof i->key, "%s", key);
    snprintf(i->frame, sizeof i->frame, "%s", frame ? frame : "");
    i->x = x, i->y = y, i->scale = o->scale_x, i->tint = o->tint, i->screen = g_which;
  }
  return true;
}
void mui_tick(float dt) { (void)dt, n_mui_tick++; }
/* i18n: the key and the arguments in one string, so a test can tell what the text was made of */
const char* i18n_t(char* out, int n, const char* key, ...) {
  int len = snprintf(out, (size_t)n, "%s", key);
  va_list ap;
  va_start(ap, key);
  for (const char* k = va_arg(ap, const char*); k; k = va_arg(ap, const char*)) {
    const char* v = va_arg(ap, const char*);
    if (len < n) len += snprintf(out + len, (size_t)(n - len), "|%s=%s", k, v);
  }
  va_end(ap);
  return out;
}
const char* i18n_type_name(int type) {
  static char name[16];
  snprintf(name, sizeof name, "Type%d", type);
  return name;
}

/* the sprites: which keys the SD card has, what was asked of the image layer */
static char g_exists[8][64];
static int n_exists;
static bool g_all_exist;
static int n_has, n_drops;
#define KEYS_MAX 64
static char g_has_keys[KEYS_MAX][64], g_drop_keys[KEYS_MAX][64];
typedef struct { char key[64]; float x, y, sx, sy, ox, oy; rr_color tint; } pic_t;
#define PICS_MAX 24
static pic_t g_pic, g_pics[PICS_MAX];       /* the pictures drawn on the top screen since the last draw(), and the last of them */
static pic_t g_rowpics[PICS_MAX];           /* ... and on the bottom screen: the sprites in the rows */
static int n_pics, n_rowpics;
static int g_img_w = 60, g_img_h = 99;

static void exists_only(const char* a, const char* b) {
  g_all_exist = false;
  n_exists = 0;
  if (a) snprintf(g_exists[n_exists++], sizeof g_exists[0], "%s", a);
  if (b) snprintf(g_exists[n_exists++], sizeof g_exists[0], "%s", b);
}
bool img_has(const char* key) {
  if (n_has < KEYS_MAX) snprintf(g_has_keys[n_has], sizeof g_has_keys[0], "%s", key);
  n_has++;
  if (g_all_exist) return true;
  for (int i = 0; i < n_exists; i++)
    if (!strcmp(g_exists[i], key)) return true;
  return false;
}
void img_drop(const char* key) {
  if (n_drops < KEYS_MAX) snprintf(g_drop_keys[n_drops], sizeof g_drop_keys[0], "%s", key);
  n_drops++;
}
int img_w(const char* key, const char* frame) { (void)key, (void)frame; return g_img_w; }
int img_h(const char* key, const char* frame) { (void)key, (void)frame; return g_img_h; }
void img_draw_opts(const char* key, const char* frame, float x, float y, const rr_draw_opts* o) {
  (void)frame;
  snprintf(g_pic.key, sizeof g_pic.key, "%s", key);
  g_pic.x = x, g_pic.y = y, g_pic.sx = o->scale_x, g_pic.sy = o->scale_y, g_pic.ox = o->origin_x, g_pic.oy = o->origin_y, g_pic.tint = o->tint;
  if (g_which == 0) {
    if (n_pics < PICS_MAX) g_pics[n_pics] = g_pic;
    n_pics++;
  } else {
    if (n_rowpics < PICS_MAX) g_rowpics[n_rowpics] = g_pic;
    n_rowpics++;
  }
}

/* the Vouchers page: how it was opened */
static vouchers_args g_vouch;
static int n_vouch;
void vouchers_screen_open(const vouchers_args* a) { g_vouch = *a; n_vouch++; }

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
static struct { float x, y, h, first; int visible, total, n; } g_bar;
void scroll_bar_draw(float x, float y, float h, float first, int visible, int total) {
  g_bar.x = x, g_bar.y = y, g_bar.h = h, g_bar.first = first, g_bar.visible = visible, g_bar.total = total, g_bar.n++;
}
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
  (void)st;
  if (n_drawn < DRAWN_MAX) {
    drawn_t* d = &g_drawn[n_drawn++];
    d->x = x;
    d->y = y;
    d->origin_x = o ? o->origin_x : 0;
    d->screen = g_which;
    snprintf(d->text, sizeof d->text, "%s", s);
  }
  return 6.0f * (float)strlen(s);
}
static float g_wrap_max;   /* the widest column asked of text_wrap since the last draw */
void text_wrap(text_style st, const char* s, const text_opts* o, char* out, int n) {
  (void)st;
  if (o && o->wrap_w > g_wrap_max) g_wrap_max = o->wrap_w;
  snprintf(out, (size_t)n, "%s", s);
}

/* ------------------------------------------------------------------ helpers */

static gc_system S, SU;   /* the profile of the test (nothing unlocked at first) and one with all of upstream's unlocked */
static void exited(void* arg) { n_exit += *(int*)arg; }

static void draw(int which) {
  n_drawn = n_rects = n_windows = n_pics = n_rowpics = n_icons = g_bar.n = 0;
  g_wrap_max = 0;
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
/* every position of the list: the custom achievements, then upstream's own, whose section is one more */
#define TOTAL (GC_ACHV_COUNT + GC_UACHV_COUNT)
static int sec_of(int pos) { return pos < GC_ACHV_COUNT ? gc_achv_section(pos) : GC_SECTION_COUNT; }
/* the row of a position: a title row comes before the first position of every section, and the sections are all there */
static int row_of(int pos) { return pos + sec_of(pos) + 1; }
/* the words of upstream's achievement at a position: its name and what it asks */
static const char* up_title(int pos) {
  static upachv_text t[4];
  static int k;
  k = (k + 1) & 3;
  return upachv_text_of(pos - GC_ACHV_COUNT, &t[k]) ? t[k].title : "";
}
static const char* up_desc(int pos) {
  static upachv_text t[4];
  static int k;
  k = (k + 1) & 3;
  return upachv_text_of(pos - GC_ACHV_COUNT, &t[k]) ? t[k].desc : "";
}
/* the name of the achievement at any position, as the list shows it once it is unlocked */
static const char* name_at(int pos) { return pos < GC_ACHV_COUNT ? D(pos)->name : up_title(pos); }
/* the top screen shows the achievement at `pos` (its name and what it asks) */
static bool top_shows(int pos) {
  return pos < GC_ACHV_COUNT ? has_text(0, D(pos)->name) && has_text(0, D(pos)->desc) : has_text(0, up_title(pos)) && has_text(0, up_desc(pos));
}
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
/* the screen has rested long enough for every picture wanted to be read (one on each update) */
static void settle(void) {
  for (int i = 0; i < 16; i++) update(150);
}
static int count_in(char keys[][64], int n, const char* key) {
  int c = 0;
  for (int i = 0; i < n && i < KEYS_MAX; i++) c += !strcmp(keys[i], key);
  return c;
}
static int count_has(const char* key) { return count_in(g_has_keys, n_has, key); }
static int count_drop(const char* key) { return count_in(g_drop_keys, n_drops, key); }
/* the file of the character an achievement is about (the character table's id; D'Arby's and Jobin's own), or NULL: the oracle for the rows */
static const char* sprite_of(int id) {
  if (id == GC_ACHV_DARBY || id == GC_ACHV_DARBY_REMATCH) return "darby";
  if (id == GC_ACHV_JOBIN || id == GC_ACHV_JOBIN_PUNISH) return "jobin";
  const int j = gc_achv_character(id);
  return j >= 0 ? cc_jojo_chars[j].id : NULL;
}
/* the achievements of the page the bottom screen last drew (their names are on it), and how many of them have a character */
static int page_rows(int* with_sprite) {
  int n = 0, c = 0;
  for (int pos = 0; pos < GC_ACHV_COUNT; pos++)
    if (text_y(1, D(pos)->name) >= 0) {
      n++;
      c += sprite_of(gc_achv_order(pos)) != NULL;
    }
  if (with_sprite) *with_sprite = c;
  return n;
}
#define BLACK 0x000000FFu
#define WHITE 0xFFFFFFFFu
#define PIC_X 216   /* the picture column of the top screen: 168 px wide, from here to the window's right border */
#define PIC_MID (PIC_X + 84)

int main(void) {
  gc_system_init_defaults(&S);
  gc_system_init_defaults(&SU);
  for (int i = 0; i < GC_UACHV_COUNT; i++) CHECK(gc_up_achv_unlock(&SU, i), "upstream's achievement %d unlocks in the full profile", i);
  int one = 1;
  const achv_args a = {&S, exited, &one};
  const achv_args au = {&SU, exited, &one};
  reopen(&a);
  CHECK(g_top != NULL, "the screen is up");
  CHECK(cc_jojo_count >= (unsigned)GC_JOJO_COUNT, "the character table covers every challenger");

  /* the first page: a title, Jonathan's two, the next Part's title and its first achievements */
  draw(1);
  char zero_of[16], four_of[16]; /* the total is the table's own: the list grows with each batch of characters */
  snprintf(zero_of, sizeof zero_of, "0/%d", TOTAL);
  snprintf(four_of, sizeof four_of, "4/%d", TOTAL);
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
    CHECK(g_bar.n == 1 && g_bar.x == 310 && g_bar.visible == 7 && g_bar.total > 7 && g_bar.first >= 0 && g_bar.first + 7 <= g_bar.total,
          "the list's scroll bar (%d: %.0f of %d)", g_bar.n, g_bar.first, g_bar.total);
    for (int r = 0; r < n_rects; r++) CHECK(g_rects[r].screen != 1 || g_rects[r].x != 4 || g_rects[r].x + g_rects[r].w < g_bar.x, "row %d's highlight stops short of the bar", i);
    if (i == 0 || gc_achv_section(i) != gc_achv_section(i - 1))
      CHECK(has_text(1, gc_achv_section_name(gc_achv_section(i))), "the title of section %d is on the page with its first achievement (%d)", gc_achv_section(i), i);
    if (i < GC_ACHV_COUNT - 1) press(BTN_DOWN);
  }
  cur = GC_ACHV_COUNT - 1;

  /* the last custom achievement is followed by upstream's own, in a section of its own */
  press(BTN_DOWN);
  cur = GC_ACHV_COUNT;
  draw(0);
  CHECK(has_text(0, "PokeRogue") && has_text(0, "???"), "DOWN from the last custom one is upstream's first, locked: its section and \"???\"");
  draw(1);
  CHECK(has_text(1, "PokeRogue"), "and the title of its section comes with it");
  press(BTN_UP);
  cur = GC_ACHV_COUNT - 1;
  draw(0);
  CHECK(has_text(0, D(GC_ACHV_COUNT - 1)->name), "UP goes back to the last custom one");

  /* DOWN from the last goes to the first, UP from the first to the last (lorenzo, 2026-11-23) */
  reopen(&au);
  step_to(TOTAL - 1);
  int sel = n_select;
  press(BTN_DOWN);
  cur = 0;
  CHECK(n_select == sel + 1, "going round plays the sound");
  draw(0);
  CHECK(has_text(0, D(0)->name), "DOWN from the last is the first");
  draw(1);
  CHECK(has_text(1, "Part 1: Phantom Blood") && has_text(1, D(0)->name), "and the list is at its top, with the first title");
  press(BTN_UP);
  cur = TOTAL - 1;
  draw(0);
  CHECK(has_text(0, up_title(TOTAL - 1)) && has_text(0, "PokeRogue"), "UP from the first is the last (one of upstream's)");
  draw(1);
  CHECK(has_text(1, up_title(TOTAL - 1)) && has_text(1, up_title(TOTAL - 7)) && has_text(1, "PokeRogue") == false, "and the list shows its end (the last rows)");
  for (int i = 0; i < 3; i++) press(BTN_UP), cur--;
  draw(0);
  CHECK(has_text(0, up_title(TOTAL - 4)), "and walks back up from there");
  for (int i = 0; i < TOTAL + 40; i++) press(BTN_UP), cur = (cur + TOTAL - 1) % TOTAL;
  draw(0);
  CHECK(has_text(0, name_at(cur)), "many presses of UP go round and round (at %d)", cur);

  /* paging: seven rows, a title row counts as one and is stepped over; no wrapping at the ends. From every position, against the rule written out here
   * (upstream's own unlocked, so each is told by its name). */
  for (int p = 0; p < TOTAL; p++) {
    for (int dir = -1; dir <= 1; dir += 2) {
      reopen(&au);
      step_to(p);
      press(dir > 0 ? BTN_RIGHT : BTN_LEFT);
      int row = row_of(p) + dir * 7;
      const int last_row = row_of(TOTAL - 1);
      if (row < 0) row = 0;
      if (row > last_row) row = last_row;
      int want = -1;
      for (int q = 0; q < TOTAL; q++)
        if (row_of(q) == row) want = q;
      if (want < 0) { /* a title: going on, the first achievement after it; going back, the last one before it, or the first of the list at the very top */
        for (int q = 0; q < TOTAL && want < 0; q++)
          if (dir > 0 ? row_of(q) > row : row_of(q) > row) want = q;
        if (dir < 0) {
          want = -1;
          for (int q = 0; q < TOTAL; q++)
            if (row_of(q) < row) want = q;
          if (want < 0) want = 0;
        }
      }
      int found = -1, n_found = 0;
      draw(0);
      for (int q = 0; q < TOTAL; q++)
        if (top_shows(q)) found = q, n_found++;
      CHECK(n_found == 1 && found == want, "%s from position %d (row %d): at %d, expected %d", dir > 0 ? "RIGHT" : "LEFT", p, row_of(p), found, want);
    }
  }
  reopen(&au);
  press(BTN_LEFT);
  draw(0);
  CHECK(has_text(0, D(0)->name), "LEFT at the start stays at the first");
  step_to(TOTAL - 1);
  press(BTN_RIGHT);
  draw(0);
  CHECK(has_text(0, up_title(TOTAL - 1)), "RIGHT at the end stays at the last");
  press(BTN_RIGHT);
  press(BTN_RIGHT);
  draw(0);
  CHECK(has_text(0, up_title(TOTAL - 1)), "and keeps staying");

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
  CHECK(n_exit == 0 && n_vouch == 0, "not left yet, no Vouchers page");

  /* ---- the top screen: all of its 400 x 240, one window ---- */
  static gc_system SD;   /* a profile with Kira's Defeat done (and not his Flawless), and Kars's, Wamuu's and Esidisi's both: the Pillar Men set is done */
  gc_system_init_defaults(&SD);
  gc_achv_jojo_won(&SD, GC_JOJO_KIRA, 1, false);
  gc_achv_jojo_won(&SD, GC_JOJO_KARS, 1, true);
  gc_achv_jojo_won(&SD, GC_JOJO_WAMUU, 1, true);
  gc_achv_jojo_won(&SD, GC_JOJO_ESIDISI, 1, true);
  gc_achv_evaluate(&SD, "x", 1, NULL);
  CHECK(gc_achv_unlocked(&SD, gc_achv_jojo_id(GC_JOJO_KIRA)) && !gc_achv_unlocked(&SD, gc_achv_flawless_id(GC_JOJO_KIRA)) && gc_achv_unlocked(&SD, 17),
        "the profile with things done: Kira's Defeat but not his Flawless, the Pillar Men set");
  const achv_args ad = {&SD, exited, &one};
  reopen(&a);
  step_to(pos_of_id(24)); /* Five Faces: no character, no members, no logo */
  draw(0);
  CHECK(n_rects > 0 && g_rects[0].screen == 0 && g_rects[0].x == 0 && g_rects[0].y == 0 && g_rects[0].w == 400 && g_rects[0].h == 240, "the top screen is filled, not just the 320 x 180 field");
  CHECK(n_windows == 1 && g_windows[0].x == 8 && g_windows[0].y == 8 && g_windows[0].w == 384 && g_windows[0].h == 224, "an achievement with no character has one window over the screen");
  CHECK(n_pics == 0, "and no picture");
  {
    CHECK(n_icons == 1 && g_icons[0].screen == 0 && !strcmp(g_icons[0].key, "items") && !strcmp(g_icons[0].frame, achv_reward_art(D(cur), NULL)) && g_icons[0].scale == 2.0f &&
          g_icons[0].tint == BLACK && g_icons[0].x + 64 <= 392 && g_icons[0].x >= 192 && g_icons[0].y >= 8,
          "but the icon of its reward at double size inside the window, a black shape while it is not done (%s)", n_icons ? g_icons[0].frame : "none");
    CHECK(g_wrap_max > 0 && g_wrap_max <= g_icons[0].x - 20 - 4, "the words are wrapped to stay left of the icon (%.0f of %.0f)", g_wrap_max, g_icons[0].x - 24);
  }
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KIRA)));
  draw(0);
  CHECK(n_windows == 1 && g_windows[0].x == 8 && g_windows[0].w == 384 && g_windows[0].h == 224, "a character's achievement has the same one window, not one for the sprite and one for the words");
  CHECK(n_icons == 0, "and no reward icon: his sprite is on the right instead");
  CHECK(g_wrap_max > 0 && g_wrap_max <= PIC_X - 8 - 20 + 0.01f, "the words are wrapped to stay left of the picture column (%.0f)", g_wrap_max);
  /* every other achievement with no picture of its own shows its reward's icon, black until it is done, in colour when it is */
  {
    int shown = 0;
    for (int id = 0; id < GC_ACHV_COUNT; id++) {
      if (gc_achv_members(id) || sprite_of(id) || achv_set_part(id)) continue;
      for (int k = 0; k < 2; k++) {
        reopen(k ? &ad : &a);
        step_to(pos_of_id(id));
        draw(0);
        const bool done = gc_achv_unlocked(k ? &SD : &S, id);
        CHECK(n_icons == 1 && !strcmp(g_icons[0].frame, achv_reward_art(&gc_achv_defs[id], NULL)) && g_icons[0].scale == 2.0f && g_icons[0].tint == (done ? WHITE : BLACK) && n_pics == 0 && n_windows == 1,
              "achievement %d: its reward's icon at double size, %s", id, done ? "in colour" : "a black shape");
        shown++;
      }
    }
    CHECK(shown > 100, "and so on for every one of them (%d)", shown);
  }

  /* ---- the sprites ---- */
  g_all_exist = true;
  reopen(&a);
  n_has = n_drops = 0;
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KIRA)));
  draw(0);
  CHECK(n_has == 0 && n_pics == 0, "nothing is read from the SD card before the selection rests");
  draw(1);
  CHECK(n_rowpics == 0, "the rows have no sprite before it is read either");
  update(100);
  CHECK(n_has == 0, "100 ms is not resting");
  update(50);
  CHECK(n_has == 1 && !strcmp(g_has_keys[0], "images/trainer/custom/kira"), "after 140 ms the selected achievement's picture is read first: Kira's sprite (%d reads, %s)", n_has, g_has_keys[0]);
  draw(0);
  CHECK(n_pics == 1 && !strcmp(g_pic.key, "images/trainer/custom/kira"), "and drawn");
  CHECK(g_pic.x == PIC_MID && g_pic.y == 8 + 224 - 10 && g_pic.ox == 0.5f && g_pic.oy == 1.0f, "centred in the picture column, feet near its bottom (%.0f, %.0f)", g_pic.x, g_pic.y);
  CHECK(g_pic.sx == 1.0f && g_pic.sy == 1.0f, "a 60 x 99 sprite is shown at its own size, not doubled (%.2f)", g_pic.sx);
  CHECK(g_pic.tint == BLACK, "a black shape while the achievement is not done");
  update(50);
  CHECK(n_has == 2, "the next picture is read on the next update, one at a time (%d reads)", n_has);
  settle();
  /* the page: every row of a character shows his sprite, shrunk to the slot, feet on one line, black until done; every other row its reward's icon at half size */
  draw(1);
  {
    int with_sprite;
    const int rows = page_rows(&with_sprite);
    CHECK(rows >= 6 && with_sprite >= 4, "the page of Kira's achievement has rows, most of them a character's (%d, %d)", rows, with_sprite);
    int row_icons = 0;
    for (int i = 0; i < n_icons; i++) row_icons += g_icons[i].screen == 1;
    CHECK(n_rowpics == with_sprite && row_icons == rows - with_sprite, "each row has one picture: the sprite of its character or its reward's icon (%d sprites, %d icons, %d rows)", n_rowpics, row_icons, rows);
    bool geometry = true;
    for (int i = 0; i < n_rowpics && i < PICS_MAX; i++) {
      const float sc = 22.0f / 99.0f;   /* 60 x 99: the slot's height decides */
      geometry &= g_rowpics[i].x == 30 && g_rowpics[i].ox == 0.5f && g_rowpics[i].oy == 1.0f && g_rowpics[i].sx == g_rowpics[i].sy && g_rowpics[i].sx > sc - 0.001f && g_rowpics[i].sx < sc + 0.001f;
    }
    CHECK(geometry, "a sprite in a row: centred over the slot at x 30, feet at the bottom, scaled to the slot's 22 px height");
    /* the sprite of the row of Kira's Defeat, found by the row's own text: its feet are 21 px under the row's top, the name 1 px above it */
    const float row_top = text_y(1, D(cur)->name) + 1;
    bool found = false;
    for (int i = 0; i < n_rowpics && i < PICS_MAX; i++)
      if (!strcmp(g_rowpics[i].key, "images/trainer/custom/kira") && g_rowpics[i].y == row_top + 21) found = true;
    CHECK(found, "Kira's row has his sprite, feet 21 px under its top, and the name is at x 44 beside it");
    CHECK(g_rowpics[0].tint == BLACK, "black while it is not done");
    bool names_at_44 = true;
    for (int i = 0; i < n_drawn; i++)
      if (g_drawn[i].screen == 1 && !strcmp(g_drawn[i].text, D(cur)->name)) names_at_44 &= g_drawn[i].x == 44;
    CHECK(names_at_44, "the name is at x 44, as upstream's rows have it");
  }
  CHECK(count_has("images/trainer/custom/kira") == 1, "Kira's sprite was read once for the top screen and his row together");
  /* the same page with Kira's Defeat done (and not his Flawless, the same sprite on the next row): his sprite is in colour there and black in the other row */
  reopen(&ad);
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KIRA)));
  settle();
  draw(0);
  CHECK(n_pics == 1 && g_pic.tint == WHITE, "in colour when it is done: the top screen");
  press(BTN_DOWN);   /* his Flawless, the row below: both are on the page */
  cur++;
  settle();
  draw(1);
  {
    const char* kira = "images/trainer/custom/kira";
    const float defeat_y = text_y(1, gc_achv_defs[gc_achv_jojo_id(GC_JOJO_KIRA)].name) + 1 + 21;
    const float flawless_y = text_y(1, gc_achv_defs[gc_achv_flawless_id(GC_JOJO_KIRA)].name) + 1 + 21;
    rr_color defeat = 0, flawless = 0;
    for (int i = 0; i < n_rowpics && i < PICS_MAX; i++) {
      if (strcmp(g_rowpics[i].key, kira)) continue;
      if (g_rowpics[i].y == defeat_y) defeat = g_rowpics[i].tint;
      if (g_rowpics[i].y == flawless_y) flawless = g_rowpics[i].tint;
    }
    CHECK(defeat == WHITE && flawless == BLACK, "and in his rows: Defeat in colour, Flawless a black shape (%08x, %08x)", (unsigned)defeat, (unsigned)flawless);
  }
  reopen(&a);
  n_has = n_drops = 0;
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KIRA)));
  settle();
  update(50);
  update(50);
  CHECK(count_has("images/trainer/custom/kira") == 1, "and looked up once, not every frame");
  /* the Flawless one is the same character: nothing new is read, nothing freed */
  press(BTN_DOWN);
  cur = pos_of_id(gc_achv_jojo_id(GC_JOJO_KIRA)) + 1;
  CHECK(gc_achv_character(gc_achv_order(cur)) == GC_JOJO_KIRA, "the next one is Kira's Flawless");
  draw(0);
  CHECK(n_pics == 1 && g_pic.tint == BLACK && !strcmp(g_pic.key, "images/trainer/custom/kira"), "his sprite is there at once (no new read), a black shape: his Flawless is not done");
  settle();
  CHECK(count_has("images/trainer/custom/kira") == 1 && count_drop("images/trainer/custom/kira") == 0, "the same character keeps his sprite (no read, no drop)");
  /* another character, far down the list: the first is freed and the new one read first */
  const int far = GC_JOJO_COUNT - 1;
  CHECK(far != GC_JOJO_KIRA && abs(pos_of_id(gc_achv_jojo_id(far)) - pos_of_id(gc_achv_jojo_id(GC_JOJO_KIRA))) > 20, "the character taken for the next test is far from Kira in the list");
  step_to(pos_of_id(gc_achv_jojo_id(far)));
  draw(0);
  CHECK(n_pics == 0, "a new character shows no sprite until it is read");
  draw(1);
  CHECK(n_rowpics == 0, "nor do the rows of the new page");
  const int reads0 = n_has;
  update(200);
  CHECK(count_drop("images/trainer/custom/kira") == 1, "the sprites of the page left are freed (Kira's: %d)", count_drop("images/trainer/custom/kira"));
  CHECK(n_has == reads0 + 1 && !strcmp(g_has_keys[reads0], key_of(cc_jojo_chars[far].id)), "and the new character's is read first (%s)", g_has_keys[reads0]);
  draw(0);
  CHECK(n_pics == 1 && !strcmp(g_pic.key, key_of(cc_jojo_chars[far].id)), "and drawn");
  /* a held button: the selection never rests, nothing is read */
  settle();
  const int has0 = n_has;
  for (int i = 0; i < 40; i++) {
    press(BTN_DOWN);
    update(50);
  }
  cur = (cur + 40) % TOTAL;
  CHECK(n_has == has0, "a held button reads nothing (%d reads)", n_has - has0);
  /* a wide sprite is not doubled when two of it would not fit; one taller than the window is shrunk */
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KIRA)));
  g_img_w = 106, g_img_h = 92;
  settle();
  draw(0);
  CHECK(n_pics == 1 && g_pic.sx == 1.0f, "a 106 px wide sprite is shown once its size (%.2f)", g_pic.sx);
  draw(1);
  {
    bool fits = n_rowpics > 0;
    for (int i = 0; i < n_rowpics && i < PICS_MAX; i++) fits &= 106 * g_rowpics[i].sx <= 20.01f && 92 * g_rowpics[i].sx <= 22.01f;
    CHECK(fits, "in a row it is shrunk to the slot's 20 px width (%.3f)", g_rowpics[0].sx);
  }
  g_img_w = 300, g_img_h = 100;
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_JOTARO)));
  settle();
  draw(0);
  CHECK(n_pics == 1 && g_pic.sx < 1.0f && g_pic.sx * 300 <= 152 + 0.01f, "one wider than its column is shrunk to fit (%.2f)", g_pic.sx);
  draw(1);
  {
    bool narrow = n_rowpics > 0;
    for (int i = 0; i < n_rowpics && i < PICS_MAX; i++) narrow &= 300 * g_rowpics[i].sx <= 20.01f;
    CHECK(narrow, "and in a row (%.3f)", n_rowpics ? g_rowpics[0].sx : 0.0f);
  }
  /* a sprite smaller than the slot is not enlarged */
  g_img_w = 10, g_img_h = 12;
  reopen(&a);
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KIRA)));
  settle();
  draw(1);
  {
    bool one = n_rowpics > 0;
    for (int i = 0; i < n_rowpics && i < PICS_MAX; i++) one &= g_rowpics[i].sx == 1.0f && g_rowpics[i].sy == 1.0f;
    CHECK(one, "a 10 x 12 sprite is shown at its own size in a row, not enlarged (%.2f)", n_rowpics ? g_rowpics[0].sx : 0.0f);
  }
  g_img_w = 60, g_img_h = 99;
  /* an achievement with no picture, on a page with none: everything the pages before had is freed, nothing is read */
  reopen(&a);
  n_has = n_drops = 0;
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KIRA)));
  settle();
  const int reads_before = n_has;
  CHECK(count_has("images/trainer/custom/kira") == 1 && n_drops == 0, "Kira's page is loaded");
  step_to(GC_ACHV_COUNT - 1);   /* the last of the custom ones: the football ones, about no character */
  settle();
  draw(1);
  CHECK(n_has == reads_before && n_drops == reads_before && count_drop("images/trainer/custom/kira") == 1 && n_rowpics == 0,
        "the pictures of the page left are freed once the new page needs none, and nothing is read (%d reads, %d drops)", n_has - reads_before, n_drops);
  draw(0);
  CHECK(n_pics == 0 && n_icons == 1, "its top screen has the reward's icon only");

  /* a sprite the SD card does not have: the words stay, nothing is drawn, nothing breaks, and the file is not asked for again and again */
  exists_only(NULL, NULL);
  reopen(&a);
  n_has = 0;
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_GYRO)));
  settle();
  draw(0);
  CHECK(n_pics == 0 && n_windows == 1 && has_text(0, D(cur)->name), "a missing sprite leaves the words and no picture");
  draw(1);
  CHECK(n_rowpics == 0 && has_text(1, D(cur)->name), "nor a sprite in the rows");
  const int missing_reads = n_has;
  settle();
  settle();
  CHECK(n_has == missing_reads && count_has(key_of(cc_jojo_chars[GC_JOJO_GYRO].id)) == 1, "a file that is not there is asked for once (%d more)", n_has - missing_reads);
  g_all_exist = true;

  /* D'Arby and Jobin: their battle sprite when the card has one, else the encounter sprite; their rows show the same */
  exists_only("images/trainer/custom/darby_battle", "images/trainer/custom/darby");
  reopen(&a);
  step_to(pos_of_id(GC_ACHV_DARBY));
  settle();
  draw(0);
  CHECK(n_pics == 1 && !strcmp(g_pic.key, "images/trainer/custom/darby_battle"), "D'Arby's battle sprite first (%s)", g_pic.key);
  draw(1);
  {
    bool row = false;
    for (int i = 0; i < n_rowpics && i < PICS_MAX; i++) row |= !strcmp(g_rowpics[i].key, "images/trainer/custom/darby_battle");
    CHECK(row, "and in his row");
  }
  exists_only("images/trainer/custom/darby", NULL);
  reopen(&a);
  step_to(pos_of_id(GC_ACHV_DARBY_REMATCH));
  settle();
  draw(0);
  CHECK(n_pics == 1 && !strcmp(g_pic.key, "images/trainer/custom/darby"), "else his encounter sprite (%s)", g_pic.key);
  exists_only("images/trainer/custom/jobin_battle", NULL);
  reopen(&a);
  step_to(pos_of_id(GC_ACHV_JOBIN));
  settle();
  draw(0);
  CHECK(n_pics == 1 && !strcmp(g_pic.key, "images/trainer/custom/jobin_battle") && has_text(0, "Part 8: JoJolion"), "Jobin's (%s), in Part 8", g_pic.key);
  step_to(pos_of_id(GC_ACHV_JOBIN_PUNISH));
  draw(0);
  CHECK(n_windows == 1 && n_pics == 1, "his second achievement has the picture too");
  g_all_exist = true;

  /* every challenger's two achievements ask for his own file first (the character table's id), and the sets and counts ask for none of their own */
  for (int j = 0; j < GC_JOJO_COUNT; j++) {
    for (int k = 0; k < 2; k++) {
      reopen(&a);
      n_has = 0;
      step_to(pos_of_id(k ? gc_achv_flawless_id(j) : gc_achv_jojo_id(j)));
      update(200);
      CHECK(n_has == 1 && !strcmp(g_has_keys[0], key_of(cc_jojo_chars[j].id)), "challenger %d (%s) %s: %s", j, cc_jojo_chars[j].id, k ? "Flawless" : "Defeat", n_has ? g_has_keys[0] : "no read");
    }
  }
  CHECK(!strcmp(key_of(cc_jojo_chars[GC_JOJO_KIRA].id), "images/trainer/custom/kira"), "Kira's file is kira");

  /* ---- the rows: every achievement has its picture in the slot left of the name, whoever it is about and whatever the page ---- */
  {
    int pages = 0;
    reopen(&ad);
    for (int pos = 0; pos < GC_ACHV_COUNT; pos += 6) {
      step_to(pos);
      settle();
      draw(1);
      int with_sprite;
      const int rows = page_rows(&with_sprite);
      int row_icons = 0;
      bool art_ok = true, names_ok = true, dim_ok = true;
      for (int i = 0; i < n_icons; i++) row_icons += g_icons[i].screen == 1;
      for (int i = 0; i < n_icons; i++)
        if (g_icons[i].screen == 1) art_ok &= !strcmp(g_icons[i].key, "items") && g_icons[i].scale == 0.5f && g_icons[i].x == 22;
      for (int p = 0; p < GC_ACHV_COUNT; p++) {
        if (text_y(1, D(p)->name) < 0) continue;
        for (int i = 0; i < n_drawn; i++) {
          if (g_drawn[i].screen != 1 || strcmp(g_drawn[i].text, D(p)->name)) continue;
          names_ok &= g_drawn[i].x == 44;
          /* its second line, the reward, is under it at the same x */
          char reward[96];
          snprintf(reward, sizeof reward, "%s", gc_achv_reward_name(D(p)));
          bool under = false;
          for (int k = 0; k < n_drawn; k++) under |= g_drawn[k].screen == 1 && !strcmp(g_drawn[k].text, reward) && g_drawn[k].x == 44 && g_drawn[k].y == g_drawn[i].y + 12;
          dim_ok &= under;
        }
      }
      /* each row's own picture, against the profile: the sprite (or icon) of that achievement 21 px (2 px) under the row's top, in colour when it is done */
      bool each = true;
      for (int p = 0; p < GC_ACHV_COUNT; p++) {
        const float name_y = text_y(1, D(p)->name);
        if (name_y < 0) continue;
        const int id = gc_achv_order(p);
        const rr_color want_tint = gc_achv_unlocked(&SD, id) ? WHITE : BLACK;
        bool got = false;
        if (sprite_of(id)) {
          for (int i = 0; i < n_rowpics && i < PICS_MAX; i++)
            got |= g_rowpics[i].y == name_y + 1 + 21 && strstr(g_rowpics[i].key, sprite_of(id)) && g_rowpics[i].tint == want_tint;
        } else {
          for (int i = 0; i < n_icons; i++)
            got |= g_icons[i].screen == 1 && g_icons[i].y == name_y + 1 + 2 && !strcmp(g_icons[i].frame, achv_reward_art(&gc_achv_defs[id], NULL)) && g_icons[i].tint == want_tint;
        }
        each &= got;
      }
      CHECK(n_rowpics == with_sprite && row_icons == rows - with_sprite && art_ok, "page at %d: one picture in each of its %d rows (%d sprites, %d icons)", pos, rows, n_rowpics, row_icons);
      CHECK(each, "page at %d: every row has its own picture, in colour exactly when it is done", pos);
      CHECK(names_ok && dim_ok, "page at %d: names at x 44 with the reward under them", pos);
      pages++;
    }
    CHECK(pages > 25, "every page of the list was looked at (%d)", pages);
  }
  /* an icon in a row is a black shape until it is done, in colour when it is; the same for a sprite (the Pillar Men set, 17, is done in the profile) */
  {
    reopen(&ad);
    step_to(pos_of_id(17));
    settle();
    draw(1);
    const float top = text_y(1, gc_achv_defs[17].name) + 1;
    bool icon_color = false;
    for (int i = 0; i < n_icons; i++) icon_color |= g_icons[i].screen == 1 && g_icons[i].y == top + 2 && g_icons[i].tint == WHITE && !strcmp(g_icons[i].frame, achv_reward_art(&gc_achv_defs[17], NULL));
    CHECK(icon_color, "the done Pillar Men set has its reward's icon in colour at half size 2 px under its row's top");
    reopen(&a);
    step_to(pos_of_id(17));
    settle();
    draw(1);
    bool icon_black = false;
    for (int i = 0; i < n_icons; i++) icon_black |= g_icons[i].screen == 1 && g_icons[i].y == top + 2 && g_icons[i].tint == BLACK;
    CHECK(icon_black, "and a black shape when it is not");
  }

  /* ---- the Part sets show their Part's logo (lorenzo, 2026-11-29): images/achv/part<n>, one picture in the middle of the picture column ---- */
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
      CHECK(n_windows == 1 && g_windows[0].x == 8 && g_windows[0].w == 384, "set %d has one window, the picture column on its right", id);
      CHECK(n_pics == 0 && n_has == 0, "set %d: nothing read before the selection rests", id);
      update(100);
      CHECK(n_has == 0, "set %d: 100 ms is not resting", id);
      update(50);
      CHECK(n_has == 1 && !strcmp(g_has_keys[0], want), "set %d: its logo %s is read first, and only it (%s, %d reads)", id, want, n_has ? g_has_keys[0] : "none", n_has);
      draw(0);
      CHECK(n_pics == 1 && !strcmp(g_pic.key, want), "set %d: and drawn", id);
      CHECK(g_pic.x == PIC_MID && g_pic.y == 8 + 112 && g_pic.ox == 0.5f && g_pic.oy == 0.5f, "set %d: in the middle of the column (%.1f, %.1f, origin %.1f %.1f)", id, g_pic.x, g_pic.y, g_pic.ox, g_pic.oy);
      CHECK(g_pic.tint == BLACK, "set %d: a black shape while the set is not done", id);
      settle();
      CHECK(count_has(want) == 1 && count_drop(want) == 0, "set %d: read once, not every frame", id);
      draw(1);
      bool logo_in_row = false;
      for (int i = 0; i < n_rowpics && i < PICS_MAX; i++) logo_in_row |= !strcmp(g_rowpics[i].key, want);
      CHECK(!logo_in_row, "set %d: its row shows its reward's icon, not the logo", id);
    }
    /* the sizes: Phantom Blood's 128 x 62 and a 97 x 38 one are shown once their size; a small one is doubled */
    reopen(&a);
    step_to(pos_of_id(GC_ACHV_PHANTOM_BLOOD));
    settle();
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
    /* a done set: the logo in colour */
    reopen(&ad);
    step_to(pos_of_id(GC_ACHV_PHANTOM_BLOOD));
    gc_achv_jojo_won(&SD, GC_JOJO_JONATHAN, 1, true);
    gc_achv_evaluate(&SD, "x", 1, NULL);
    settle();
    draw(0);
    CHECK(gc_achv_unlocked(&SD, GC_ACHV_PHANTOM_BLOOD) ? g_pic.tint == WHITE : g_pic.tint == BLACK, "a logo is in colour exactly when its set is done");
    /* a logo not on the card: the column stays empty, and no trainer sprite of that name is tried */
    exists_only(NULL, NULL);
    reopen(&a);
    n_has = 0;
    step_to(pos_of_id(19));
    settle();
    draw(0);
    CHECK(n_pics == 0 && n_windows == 1 && count_has("images/achv/part3") == 1 && count_has("images/trainer/custom/part3") == 0, "Stardust Crusaders' logo missing: no picture, the window stays, nothing else tried");
    g_all_exist = true;
    /* from a logo to a character and back: each frees the other */
    reopen(&a);
    n_has = n_drops = 0;
    step_to(pos_of_id(20));
    settle();
    CHECK(count_has("images/achv/part4") == 1, "Diamond Is Unbreakable's logo is read");
    step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KIRA)));
    draw(0);
    CHECK(n_pics == 0, "Kira's sprite is not drawn before it is read, nor the logo");
    settle();
    draw(0);
    CHECK(n_pics == 1 && !strcmp(g_pic.key, key_of(cc_jojo_chars[GC_JOJO_KIRA].id)), "and drawn once it is");
    CHECK(count_drop("images/achv/part4") == 1, "Diamond Is Unbreakable's logo is freed (%d)", count_drop("images/achv/part4"));
    step_to(pos_of_id(20));
    draw(0);
    CHECK(n_pics == 0, "the logo is not drawn before it is read again");
    settle();
    CHECK(count_has("images/achv/part4") == 2, "back: the logo is read again");
    draw(0);
    CHECK(n_pics == 1 && !strcmp(g_pic.key, "images/achv/part4") && g_pic.oy == 0.5f, "and drawn as a logo");
    /* one set to the next: the old logo freed, the new one read */
    step_to(pos_of_id(21));
    settle();
    CHECK(count_drop("images/achv/part4") == 2 && count_has("images/achv/part5") == 1, "Golden Wind next: part4 freed, part5 read");
    /* leaving frees everything that was read, once */
    g_top->leave(g_top);
    CHECK(count_drop("images/achv/part5") == 1 && n_drops == n_has, "leaving frees the logo and every other picture: each one read is freed once (%d reads, %d drops)", n_has, n_drops);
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
  CHECK(n_windows == 1 && g_windows[0].x == 8 && g_windows[0].w == 384, "the Pillar Men have the one window, the pictures on its right, like a character");
  CHECK(n_pics == 0 && n_has == 0, "no picture is read before the selection rests");
  update(100);
  CHECK(n_has == 0, "100 ms is not resting");
  update(50);
  update(50);
  update(50);
  CHECK(n_has >= 3 && !strcmp(g_has_keys[0], mkey[0]) && !strcmp(g_has_keys[1], mkey[1]) && !strcmp(g_has_keys[2], mkey[2]), "then Kars, Wamuu and Esidisi are read first, in that order, one on each update (%d reads)", n_has);
  draw(0);
  CHECK(n_pics == 3 && !strcmp(g_pics[0].key, mkey[0]) && !strcmp(g_pics[1].key, mkey[1]) && !strcmp(g_pics[2].key, mkey[2]), "and drawn, left to right");
  for (int i = 0; i < 3 && n_pics == 3; i++) {
    const float centre = PIC_X + 168.0f * ((float)i + 0.5f) / 3.0f;
    CHECK(g_pics[i].x > centre - 0.01f && g_pics[i].x < centre + 0.01f && g_pics[i].y == 8 + 224 - 10 && g_pics[i].ox == 0.5f && g_pics[i].oy == 1.0f,
          "member %d stands in the middle of his third of the column, feet on one line (%.1f, %.1f)", i, g_pics[i].x, g_pics[i].y);
    CHECK(g_pics[i].sx == g_pics[0].sx && g_pics[i].sx == g_pics[i].sy, "all three at one scale");
    CHECK(60 * g_pics[i].sx <= 168.0f / 3.0f - 4.0f + 0.01f && g_pics[i].sx > 0.8f, "a 60 px sprite is shrunk to its third and no more (%.3f)", g_pics[i].sx);
    CHECK(g_pics[i].tint == BLACK, "member %d is a black shape: the set is not done", i);
  }
  /* small sprites stay at their own size (lorenzo 2026-12-01: one scale for all); a tall one is shrunk to the window's height */
  g_img_w = 20, g_img_h = 30;
  draw(0);
  CHECK(n_pics == 3 && g_pics[0].sx == 1.0f && g_pics[2].sx == 1.0f, "a 20 x 30 sprite is not doubled (%.2f)", g_pics[0].sx);
  g_img_w = 30, g_img_h = 400;
  draw(0);
  CHECK(n_pics == 3 && g_pics[1].sx * 400 <= 208.01f && g_pics[1].sx < 1.0f, "a sprite taller than the window is shrunk to fit (%.2f)", g_pics[1].sx);
  g_img_w = 60, g_img_h = 99;
  settle();
  settle();
  CHECK(count_has(mkey[0]) == 1 && count_has(mkey[1]) == 1 && count_has(mkey[2]) == 1 && n_drops == 0, "looked up once, not every frame");
  /* the set done: in colour */
  reopen(&ad);
  step_to(pos_of_id(17));
  settle();
  draw(0);
  CHECK(n_pics == 3 && g_pics[0].tint == WHITE && g_pics[1].tint == WHITE && g_pics[2].tint == WHITE, "all three in colour once the set is done");
  /* one of them not on the card: the others stay in their own thirds */
  exists_only(mkey[0], mkey[2]);
  reopen(&a);
  step_to(pos_of_id(17));
  settle();
  draw(0);
  CHECK(n_pics == 2 && !strcmp(g_pics[0].key, mkey[0]) && !strcmp(g_pics[1].key, mkey[2]) && n_windows == 1, "Wamuu's file is missing: Kars and Esidisi are drawn, the window stays");
  CHECK(n_pics == 2 && g_pics[0].x < PIC_X + 168.0f / 3.0f && g_pics[1].x > PIC_X + 2 * 168.0f / 3.0f, "each in his own third: Kars on the left, Esidisi on the right, nobody moved over");
  g_all_exist = true;

  /* another achievement frees all three (when its page does not show them), and the next is read first */
  reopen(&a);
  n_has = n_drops = 0;
  step_to(pos_of_id(17));
  settle();
  CHECK(count_has(mkey[0]) == 1 && count_has(mkey[1]) == 1 && count_has(mkey[2]) == 1, "the Pillar Men are loaded");
  step_to(pos_of_id(gc_achv_jojo_id(far)));
  draw(0);
  CHECK(n_pics == 0, "the next sprite is not drawn before it is read, and nor are the Pillar Men's");
  update(200);
  CHECK(count_drop(mkey[0]) == 1 && count_drop(mkey[1]) == 1 && count_drop(mkey[2]) == 1, "all three are freed (%d drops)", n_drops);
  CHECK(!strcmp(g_has_keys[n_has - 1], key_of(cc_jojo_chars[far].id)), "and the new character's read (%s)", g_has_keys[n_has - 1]);
  draw(0);
  CHECK(n_pics == 1 && !strcmp(g_pics[0].key, key_of(cc_jojo_chars[far].id)), "and drawn alone");
  /* Kars's own achievement is a character's: his picture alone, centred, not a third; he is still loaded when the page is the same, and not read again */
  reopen(&a);
  n_has = n_drops = 0;
  step_to(pos_of_id(17));
  settle();
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KARS)));
  draw(0);
  CHECK(n_pics == 1 && !strcmp(g_pics[0].key, mkey[0]) && g_pics[0].x == PIC_MID, "Kars's own achievement shows him alone, in the middle of the column, at once (%.1f)", n_pics ? g_pics[0].x : 0.0f);
  settle();
  CHECK(count_has(mkey[0]) == 1 && count_drop(mkey[0]) == 0, "from the three to Kars alone he is neither read again nor freed");
  /* a held button across the set reads nothing */
  reopen(&a);
  n_has = n_drops = 0;
  step_to(pos_of_id(17));
  for (int i = 0; i < 20; i++) {
    press(i % 2 ? BTN_UP : BTN_DOWN);
    update(50);
  }
  CHECK(n_has == 0, "a held button reads nothing, the set included (%d reads)", n_has);

  /* an achievement with no picture keeps what the page shows, and leaving frees everything once */
  reopen(&a);
  n_has = n_drops = 0;
  step_to(pos_of_id(17));
  settle();
  step_to(pos_of_id(24));
  settle();
  draw(0);
  CHECK(n_pics == 0 && n_windows == 1 && n_icons == 1, "an achievement with no picture has no picture: its reward's icon");
  const int loaded = n_has;
  g_top->leave(g_top);
  CHECK(loaded >= 3 && n_drops == n_has, "leaving frees what is loaded, each one read is freed once (%d reads, %d drops)", n_has, n_drops);
  g_top->leave(g_top);
  CHECK(n_drops == n_has, "and only once");

  /* leaving frees the sprites that are loaded; a screen left reads nothing more */
  reopen(&a);
  n_has = n_drops = 0;
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_JOTARO)));
  settle();
  g_top->leave(g_top);
  CHECK(count_drop(key_of(cc_jojo_chars[GC_JOJO_JOTARO].id)) == 1 && n_drops == n_has, "leaving frees the sprite (and the rest): %d reads, %d drops", n_has, n_drops);
  g_top->leave(g_top);
  CHECK(n_drops == n_has, "and only once");
  reopen(&a);
  n_has = 0;
  step_to(pos_of_id(gc_achv_jojo_id(GC_JOJO_KARS)));
  press(BTN_CANCEL);
  update(500);
  CHECK(n_has == 0, "a screen that was left reads no sprite");
  press(BTN_DOWN);
  CHECK(n_exit == 1, "B leaves once and the screen is closed to presses after that");

  /* ---- upstream's own achievements: one more section after the custom ones ---- */
  {
    static gc_system SP;
    gc_system_init_defaults(&SP);
    const achv_args ap = {&SP, exited, &one};
    CHECK(GC_UACHV_COUNT == 76 && gc_up_achv_defs[GC_UACHV_10K_MONEY].secret == 0 && gc_up_achv_defs[GC_UACHV_100K_MONEY].secret == 1 &&
          gc_up_achv_defs[GC_UACHV_100K_MONEY].parent == GC_UACHV_10K_MONEY && gc_up_achv_defs[GC_UACHV_LV_100].secret == 1 && gc_up_achv_defs[GC_UACHV_LV_100].parent < 0,
          "the table has the secret ones the tests below use");
    /* the first page of the section, reached from below so its title is the top row: the title, then six rows, each with an icon at half size, "???", its
     * points; none done */
    reopen(&ap);
    press(BTN_UP);
    cur = TOTAL - 1;
    step_to(GC_ACHV_COUNT);
    draw(1);
    CHECK(text_y(1, "PokeRogue") >= 0 && text_y(1, "250pt") >= 0 && text_y(1, "50pt") >= 0 && text_y(1, "150pt") >= 0, "the section's title and the points of its first rows (250pt, 50pt, 150pt)");
    CHECK(!has_text(1, "Done") && !has_text(1, "+250pt"), "nothing is done, and the list's points have no plus (the bar's have)");
    int rows = 0;
    for (int i = 0; i < n_icons; i++) rows += g_icons[i].screen == 1;
    CHECK(rows == 6 && n_icons == 6, "six rows, six icons (%d)", n_icons);
    bool icons_ok = true;
    for (int i = 0; i < n_icons && i < 6; i++) {
      upachv_text t;
      upachv_text_of(i, &t);
      icons_ok &= !strcmp(g_icons[i].key, "items") && !strcmp(g_icons[i].frame, t.icon) && g_icons[i].scale == 0.5f && g_icons[i].tint == BLACK && g_icons[i].x == 22;
    }
    CHECK(icons_ok, "each in the items atlas, at half size, a black shape while locked");
    int qs = 0;
    for (int i = 0; i < n_drawn; i++) qs += g_drawn[i].screen == 1 && !strcmp(g_drawn[i].text, "???");
    CHECK(qs == 6, "and each name is ??? (%d)", qs);
    draw(0);
    CHECK(has_text(0, "PokeRogue") && has_text(0, "???") && has_text(0, up_desc(GC_ACHV_COUNT)) && text_y(0, "250pt") >= 0 && text_y(0, "Not done yet") >= 0, "the top screen: section, ???, what it asks, points, not done");
    CHECK(!has_text(0, up_title(GC_ACHV_COUNT)), "and not its name");
    CHECK(n_windows == 1 && g_windows[0].x == 8 && g_windows[0].y == 8 && g_windows[0].w == 384 && g_windows[0].h == 224 && n_pics == 0, "one window over the screen, no picture");
    CHECK(g_wrap_max > 0 && g_wrap_max <= g_icons[0].x - 20 - 4, "the words are wrapped to stay left of the icon (%.0f of %.0f)", g_wrap_max, g_icons[0].x - 24);
    CHECK(n_icons == 1 && g_icons[0].screen == 0 && g_icons[0].scale == 2.0f && g_icons[0].tint == BLACK && !strcmp(g_icons[0].frame, "classic_ribbon_default") && g_icons[0].x + 64 <= 392 && g_icons[0].y >= 8,
          "and its icon at double size inside the window, black (%s)", n_icons ? g_icons[0].frame : "none");
    const int has0 = n_has;
    n_drops = 0;
    update(500);
    CHECK(n_has == has0 && n_drops == 0, "an achievement of upstream's reads no picture");
    /* a secret one whose parent is locked: the "unknown" icon, untinted, and nothing it asks */
    step_to(GC_ACHV_COUNT + GC_UACHV_100K_MONEY);
    draw(0);
    CHECK(n_icons == 1 && !strcmp(g_icons[0].frame, "unknown") && g_icons[0].tint == WHITE, "a secret one with its parent locked shows the unknown icon, untinted");
    CHECK(!has_text(0, up_desc(GC_ACHV_COUNT + GC_UACHV_100K_MONEY)) && text_y(0, "???") >= 0 && text_y(0, "25pt") >= 0, "and says nothing of what it asks, but its points");
    draw(1);
    bool unknown_row = false;
    for (int i = 0; i < n_icons; i++) unknown_row |= !strcmp(g_icons[i].frame, "unknown") && g_icons[i].screen == 1 && g_icons[i].scale == 0.5f && g_icons[i].tint == WHITE;
    CHECK(unknown_row, "its row has the unknown icon too");
    step_to(GC_ACHV_COUNT + GC_UACHV_LV_100);
    draw(0);
    CHECK(!has_text(0, up_desc(GC_ACHV_COUNT + GC_UACHV_LV_100)) && n_icons == 1 && !strcmp(g_icons[0].frame, "unknown"), "a secret one with no parent stays hidden");
    /* the parent unlocked: what it asks is shown, the icon is its own, still a shape */
    gc_up_achv_unlock(&SP, GC_UACHV_10K_MONEY);
    step_to(GC_ACHV_COUNT + GC_UACHV_10K_MONEY);
    draw(0);
    CHECK(has_text(0, up_title(GC_ACHV_COUNT + GC_UACHV_10K_MONEY)) && has_text(0, up_desc(GC_ACHV_COUNT + GC_UACHV_10K_MONEY)) && has_text(0, "Done") && !has_text(0, "???"),
          "an unlocked one: its name, what it asks, Done");
    CHECK(n_icons == 1 && !strcmp(g_icons[0].frame, "nugget") && g_icons[0].tint == WHITE, "its own icon, in colour (%s)", n_icons ? g_icons[0].frame : "none");
    step_to(GC_ACHV_COUNT + GC_UACHV_100K_MONEY);
    draw(0);
    CHECK(has_text(0, up_desc(GC_ACHV_COUNT + GC_UACHV_100K_MONEY)) && has_text(0, "???") && n_icons == 1 && !strcmp(g_icons[0].frame, "big_nugget") && g_icons[0].tint == BLACK,
          "the secret one whose parent is unlocked says what it asks and shows its icon as a shape");
    draw(1);
    CHECK(has_text(1, up_title(GC_ACHV_COUNT + GC_UACHV_10K_MONEY)) && has_text(1, "Done"), "the unlocked one's row has its name and Done");
    /* the header counts them with the custom ones */
    char count[24];
    snprintf(count, sizeof count, "1/%d", TOTAL);
    CHECK(has_text(1, count), "the header counts upstream's too (%s)", count);
    /* a tap on one of upstream's rows points at it; the title row does nothing */
    reopen(&ap);
    press(BTN_UP);
    cur = TOTAL - 1;
    step_to(GC_ACHV_COUNT);
    draw(1);
    sel = n_select;
    CHECK(!g_top->touch(g_top, 100, 30 + 4 + 5) && n_select == sel, "a tap on the title row does nothing");
    CHECK(g_top->touch(g_top, 100, 30 + 4 + 3 * 26 + 5) && n_select == sel + 1, "a tap on a row of upstream's points at it");
    draw(0);
    CHECK(has_text(0, "75pt") && has_text(0, "???"), "the top screen follows it (the third of the section, 25 Ribbons: 75pt)");
    /* the menus' image clock runs with the screen */
    const int ticks = n_mui_tick;
    update(16);
    update(16);
    CHECK(n_mui_tick == ticks + 2, "mui_tick runs on every update (%d)", n_mui_tick - ticks);
    /* every one of the 76 draws its icon and its points on both screens, whatever its state */
    for (int i = 0; i < GC_UACHV_COUNT; i++) {
      reopen(&ap);
      step_to(GC_ACHV_COUNT + i);
      draw(0);
      char pts[16];
      snprintf(pts, sizeof pts, "%dpt", gc_up_achv_defs[i].score);
      CHECK(text_y(0, pts) >= 0 && n_icons == 1 && g_icons[0].screen == 0, "achievement %d: its points %s and its icon on the top screen", i, pts);
      draw(1);
      CHECK(n_icons >= 1 && has_text(1, "PokeRogue") + 1 >= 1, "achievement %d: icons in the list", i);
    }
  }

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

  /* ---- A opens upstream's second page, the Vouchers, over the profile; its hint does the same; neither leaves the list ---- */
  reopen(&a);
  n_vouch = 0;
  n_exit = 0;
  const int selects_before = n_select;
  press(BTN_ACTION);
  CHECK(n_vouch == 1 && g_vouch.sys == &S && n_exit == 0 && n_select == selects_before + 1, "A opens the Vouchers (%d)", n_vouch);
  draw(1);
  CHECK(has_text(1, "A: vouchers") && has_text(1, "B: back"), "the hints are drawn: B and A");
  {
    /* the A hint is the fourth: a tap on it opens the page, the B hint (the first) still leaves */
    const char* const hs[4] = {"B: back", "^/v: choose", "</>: page", "A: vouchers"};
    const float x_a = hint_x(TS_INSTRUCTIONS_TEXT, 10, hs, 3) + 2;
    n_vouch = 0;
    CHECK(g_top->touch(g_top, x_a, 224) && n_vouch == 1 && n_exit == 0, "a tap on the A hint opens the Vouchers");
    const float x_mid = hint_x(TS_INSTRUCTIONS_TEXT, 10, hs, 1) + 2;
    CHECK(!g_top->touch(g_top, x_mid, 224) && n_vouch == 1, "the hints between do nothing");
  }
  reopen(&a);
  n_vouch = 0;
  press(BTN_CANCEL);
  press(BTN_ACTION);
  CHECK(n_vouch == 0, "once left, A does nothing");

  /* the points total in the header (lorenzo 2026-12-19, "1 for now"): the score of every unlocked achievement of upstream's 76 over the score of all of them;
   * the custom ones have none. It sits left of the count and right of the title. */
  {
    int sum_all = 0;
    for (int i = 0; i < GC_UACHV_COUNT; i++) sum_all += gc_up_achv_defs[i].score;
    CHECK(sum_all == 5700 && gc_up_achv_defs[GC_UACHV_10K_MONEY].score == 25 && gc_up_achv_defs[GC_UACHV_CLASSIC_VICTORY].score == 250,
          "the pinned table: the scores add up to 5700 (%d), a money one is worth 25 and the Classic victory 250", sum_all);
    static gc_system SQ;
    gc_system_init_defaults(&SQ);
    const achv_args aq = {&SQ, exited, &one};
    char want[48];
    reopen(&aq);
    draw(1);
    snprintf(want, sizeof want, "Points 0/%d", sum_all);
    CHECK(has_text(1, want), "nothing unlocked: %s", want);
    gc_up_achv_unlock(&SQ, GC_UACHV_10K_MONEY);
    reopen(&aq);
    draw(1);
    snprintf(want, sizeof want, "Points 25/%d", sum_all);
    CHECK(has_text(1, want) && !has_text(1, "Points 0/"), "one 25-point achievement: %s", want);
    gc_up_achv_unlock(&SQ, GC_UACHV_CLASSIC_VICTORY);
    reopen(&aq);
    draw(1);
    snprintf(want, sizeof want, "Points 275/%d", sum_all);
    CHECK(has_text(1, want), "and the 250-point one: %s", want);
    reopen(&au);
    draw(1);
    snprintf(want, sizeof want, "Points %d/%d", sum_all, sum_all);
    CHECK(has_text(1, want), "all unlocked: %s", want);
    /* the custom achievements add nothing: every one of them unlocked in a fresh profile is still 0 points */
    static gc_system SC;
    gc_system_init_defaults(&SC);
    for (int i = 0; i < GC_ACHV_COUNT; i++) gc_system_unlock_achievement(&SC, gc_achv_slot(i));
    const achv_args ac = {&SC, exited, &one};
    reopen(&ac);
    draw(1);
    snprintf(want, sizeof want, "Points 0/%d", sum_all);
    CHECK(has_text(1, want), "the custom ones are worth no points: %s", want);
    /* no overlap with the title on the left or the count on the right (the widest strings: all unlocked, 4-digit points) */
    static gc_system SA;
    SA = SU;
    for (int i = 0; i < GC_ACHV_COUNT; i++) gc_system_unlock_achievement(&SA, gc_achv_slot(i));
    const achv_args aa = {&SA, exited, &one};
    reopen(&aa);
    draw(1);
    char count[24], pts[48];
    snprintf(count, sizeof count, "%d/%d", TOTAL, TOTAL);
    snprintf(pts, sizeof pts, "Points %d/%d", sum_all, sum_all);
    float x_pts = -1, x_count = -1, x_title = -1, y_pts = -1, y_count = -2, y_title = -3, o_pts = 0, o_count = -1;
    for (int i = 0; i < n_drawn; i++) {
      if (g_drawn[i].screen != 1) continue;
      if (!strcmp(g_drawn[i].text, pts)) x_pts = g_drawn[i].x, y_pts = g_drawn[i].y, o_pts = g_drawn[i].origin_x;
      if (!strcmp(g_drawn[i].text, count)) x_count = g_drawn[i].x, y_count = g_drawn[i].y, o_count = g_drawn[i].origin_x;
      if (!strcmp(g_drawn[i].text, "Achievements")) x_title = g_drawn[i].x, y_title = g_drawn[i].y;
    }
    CHECK(y_pts == y_count && y_pts == y_title, "on the title's line (%.0f %.0f %.0f)", y_pts, y_count, y_title);
    CHECK(o_pts == 1 && o_count == 1, "right-aligned like the count (%.0f %.0f)", o_pts, o_count);
    CHECK(x_pts > 0 && x_count > 0 && x_title > 0, "the header's three texts are drawn (%.0f %.0f %.0f)", x_pts, x_count, x_title);
    /* right-aligned at x: the count spans x_count - width .. x_count, the points x_pts - width .. x_pts, the title x_title .. x_title + width */
    CHECK(x_pts <= x_count - text_width(TS_WINDOW, count, NULL) - 8, "a gap of 8 or more between the points and the count (%.0f, %.0f)", x_pts, x_count);
    CHECK(x_pts - text_width(TS_WINDOW, pts, NULL) >= x_title + text_width(TS_WINDOW, "Achievements", NULL) + 8, "and between the title and the points");
    CHECK(x_count <= 318, "the count stays inside the window");
  }

  printf("achv_screen_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

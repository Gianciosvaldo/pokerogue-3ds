/* vouchers_screen_test: the Vouchers page (source/vouchers_screen.c) over game-core's real table (153 vouchers), the real words (voucher_text.c) with a fake
 * i18n, and a fake drawing layer.
 *
 *   make vouchers_screen_test && build/vouchers_screen_test
 *
 * Checks: the page is pushed once (no overlay: it draws alone); seven rows at a time in upstream's order, each with its icon (half size, the type's frame, a black
 * shape while locked), what it asks (cut short of the state on the right), the voucher's name under it and "Done" when it is unlocked; the header with how many are
 * unlocked of 153; UP and DOWN go round at the ends and scroll to keep the selection in view; LEFT and RIGHT page by seven and stop at the ends; a tap on a row
 * points at it, on the B hint leaves, elsewhere on the hints nothing; B pops the page once and tells the app once; the top screen fills 400 x 240 with the
 * highlighted voucher: its icon at double size, its name, what it asks, "Done" or "voucher:locked"; the menus' image clock runs; the profile is not changed.
 * Exit 1 on a failed check. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gc/vouchers.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"
#include "voucher_text.h"
#include "vouchers_screen.h"

static int checks, failed;
#define CHECK(cond, ...)                               \
  do {                                                 \
    checks++;                                          \
    if (!(cond)) {                                     \
      failed++;                                        \
      if (failed < 40) {                               \
        printf("FAIL line %d: %s: ", __LINE__, #cond); \
        printf(__VA_ARGS__);                           \
        printf("\n");                                  \
      }                                                \
    }                                                  \
  } while (0)

/* ------------------------------------------------------------------ fakes */
typedef struct { float x, y, origin_x; int screen; unsigned color; char text[400]; } drawn_t;
#define DRAWN_MAX 256
static drawn_t g_drawn[DRAWN_MAX];
static int n_drawn, g_which;
typedef struct { float x, y, w, h; int screen; } rect_t;
static rect_t g_rects[16], g_windows[8];
static int n_rects, n_windows;
typedef struct { char key[24], frame[40]; float x, y, scale; rr_color tint; int screen; } icon_t;
static icon_t g_icons[64];
static int n_icons, n_tick, n_push, n_pop, n_select, n_exit;
static float g_cursor_y;
static int n_cursor;
static ui_screen* g_screen;

const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, 0xFFFFFFFFu};

void ui_push(ui_screen* s) { g_screen = s; n_push++; }
void ui_pop(void) { n_pop++; }
void ui_play_select(void) { n_select++; }
bool ui_space(ui_space_id sp) {
  const bool top = sp == UI_FIELD || sp == UI_FIELD_UI || sp == UI_TOP_CANVAS || sp == UI_TOP_CANVAS_UI || sp == UI_PHYS_TOP;
  return top == (g_which == 0);
}
void rr_rect(float x, float y, float w, float h, rr_color c) {
  (void)c;
  if (n_rects < 16) g_rects[n_rects++] = (rect_t){x, y, w, h, g_which};
}
void ui_window(float x, float y, float w, float h, win_variant v) {
  (void)v;
  if (n_windows < 8) g_windows[n_windows++] = (rect_t){x, y, w, h, g_which};
}
void ui_cursor(float x, float y) { (void)x; g_cursor_y = y; n_cursor++; }
bool mui_image_ex(const char* key, const char* frame, float x, float y, const rr_draw_opts* o) {
  if (n_icons < 64) {
    icon_t* i = &g_icons[n_icons++];
    snprintf(i->key, sizeof i->key, "%s", key);
    snprintf(i->frame, sizeof i->frame, "%s", frame ? frame : "");
    i->x = x, i->y = y, i->scale = o->scale_x, i->tint = o->tint, i->screen = g_which;
  }
  return true;
}
void mui_tick(float dt) { (void)dt; n_tick++; }
text_opts text_defaults(void) { text_opts o; memset(&o, 0, sizeof o); o.color = 0; return o; }
float text_width(text_style st, const char* s, const text_opts* o) { (void)st, (void)o; return 6.0f * (float)strlen(s); }
float text_height(text_style st, const char* s, const text_opts* o) {
  (void)st, (void)o;
  int lines = 1;
  for (const char* p = s; *p; p++) lines += *p == '\n';
  return 14.0f * (float)lines;
}
void text_wrap(text_style st, const char* s, const text_opts* o, char* out, int n) { (void)st, (void)o; snprintf(out, (size_t)n, "%s", s); }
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
    d->x = x, d->y = y, d->origin_x = o ? o->origin_x : 0, d->color = o ? o->color : 0, d->screen = g_which;
    snprintf(d->text, sizeof d->text, "%s", s);
  }
  return 6.0f * (float)strlen(s);
}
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
const char* i18n_resolve(char* out, int n, const char* text) {
  int o = 0;
  for (const char* p = text; *p && o < n - 1;) {
    if (!strncmp(p, "$t(", 3)) {
      const char* e = strchr(p, ')');
      if (!e) break;
      o += snprintf(out + o, (size_t)(n - o), "<%.*s>", (int)(e - (p + 3)), p + 3);
      p = e + 1;
    } else {
      out[o++] = *p++;
    }
  }
  out[o < n ? o : n - 1] = 0;
  return out;
}
static void on_exit_cb(void* arg) { (void)arg; n_exit++; }

/* ------------------------------------------------------------------ helpers */
static gc_system S;
static void draw(int which) {
  n_drawn = n_rects = n_windows = n_icons = n_cursor = 0;
  g_which = which;
  g_screen->draw(g_screen, which ? RR_BOTTOM : RR_TOP);
}
static bool press(ui_button b) { return g_screen->input(g_screen, b); }
static void reopen(void) {
  n_push = n_pop = n_select = n_exit = 0;
  const vouchers_args a = {&S, on_exit_cb, NULL};
  vouchers_screen_open(&a);
}
static const drawn_t* find(int screen, const char* exact) {
  for (int i = 0; i < n_drawn; i++)
    if (g_drawn[i].screen == screen && !strcmp(g_drawn[i].text, exact)) return &g_drawn[i];
  return NULL;
}
static bool near(float a, float b) { return (a > b ? a - b : b - a) < 0.01f; }
/* the text a row of voucher `idx` shows, cut as the page cuts it (6 px a character fits 208 px) */
static void row_text(int idx, char* out, size_t n) {
  voucher_text t;
  voucher_text_of(idx, &t);
  snprintf(out, n, "%s", t.desc);
  const size_t max = 208 / 6;   /* 34 characters */
  if (strlen(out) > max) {
    size_t len = max - 2;
    snprintf(out + len, n - len, "..");
  }
}
/* the row at screen slot k (0..6): its description line, found at its y */
static const drawn_t* row_line(int k) {
  const float y = 30 + 6 + k * 26 - 1;
  for (int i = 0; i < n_drawn; i++)
    if (g_drawn[i].screen == 1 && g_drawn[i].x == 44.0f && near(g_drawn[i].y, y)) return &g_drawn[i];
  return NULL;
}
static const drawn_t* row_name(int k) {
  const float y = 30 + 6 + k * 26 + 11;
  for (int i = 0; i < n_drawn; i++)
    if (g_drawn[i].screen == 1 && g_drawn[i].x == 44.0f && near(g_drawn[i].y, y)) return &g_drawn[i];
  return NULL;
}
static bool row_done(int k) {
  const float y = 30 + 6 + k * 26 + 4;
  for (int i = 0; i < n_drawn; i++)
    if (g_drawn[i].screen == 1 && !strcmp(g_drawn[i].text, "Done") && near(g_drawn[i].y, y)) return true;
  return false;
}
static const icon_t* row_icon(int k) {
  const float y = 30 + 6 + k * 26 + 2;
  for (int i = 0; i < n_icons; i++)
    if (g_icons[i].screen == 1 && near(g_icons[i].y, y) && near(g_icons[i].x, 22)) return &g_icons[i];
  return NULL;
}
static void check_rows(int first, const char* why) {
  for (int k = 0; k < 7; k++) {
    const int idx = first + k;
    if (idx >= gc_voucher_def_count) {
      CHECK(!row_line(k), "%s: slot %d past the end draws nothing", why, k);
      continue;
    }
    char want[400];
    row_text(idx, want, sizeof want);
    const drawn_t* l = row_line(k);
    CHECK(l && !strcmp(l->text, want), "%s: slot %d (voucher %d): '%s', wanted '%s'", why, k, idx, l ? l->text : "(none)", want);
    voucher_text t;
    voucher_text_of(idx, &t);
    const drawn_t* nm = row_name(k);
    CHECK(nm && !strcmp(nm->text, t.name), "%s: slot %d name '%s'", why, k, nm ? nm->text : "(none)");
    const icon_t* ic = row_icon(k);
    const bool done = gc_voucher_unlocked(&S, &gc_voucher_defs[idx]);
    CHECK(ic && !strcmp(ic->key, "items") && !strcmp(ic->frame, t.icon) && near(ic->scale, 0.5f), "%s: slot %d icon %s", why, k, ic ? ic->frame : "(none)");
    CHECK(ic && (ic->tint == RR_RGBA(0, 0, 0, 255)) == !done, "%s: slot %d icon tint (done %d)", why, k, done);
    CHECK(row_done(k) == done, "%s: slot %d state (done %d)", why, k, done);
  }
}

int main(void) {
  memset(&S, 0, sizeof S);
  S.classic_voucher_unlocked = true;
  S.voucher_unlocks[200] = 1;   /* Brock */
  S.voucher_unlocks[351] = 1;   /* Red */
  const gc_system before = S;
  reopen();
  CHECK(n_push == 1 && g_screen && !strcmp(g_screen->name, "vouchers") && !(g_screen->flags & UI_OVERLAY), "pushed once, not an overlay");

  /* the bottom screen: header, rows, hints */
  draw(1);
  CHECK(find(1, "voucher:vouchers") != NULL, "the header is the locale's Vouchers");
  CHECK(find(1, "3/153") != NULL, "three of 153 are unlocked");
  CHECK(find(1, "B: back") && find(1, "^/v: choose") && find(1, "</>: page"), "the hints");
  CHECK(n_windows == 2 && n_rects == 2 && n_icons == 7 && n_cursor == 1, "two windows, the background and the selection's band, seven icons, one cursor (%d %d %d %d)", n_windows, n_rects, n_icons, n_cursor);
  check_rows(0, "first page");
  CHECK(near(g_cursor_y, 30 + 6 + 10), "the cursor is on the first row (%.1f)", g_cursor_y);
  /* a long description is cut with .. and none is wider than the room it has */
  for (int k = 0; k < 7; k++) {
    const drawn_t* l = row_line(k);
    CHECK(l && 6.0f * (float)strlen(l->text) <= 208.0f, "slot %d fits (%zu chars)", k, l ? strlen(l->text) : 0);
  }
  CHECK(strstr(row_line(1)->text, "..") != NULL, "a long one is cut with ..");
  CHECK(row_line(0)->color == RR_RGBA(0x90, 0x90, 0x90, 255) && row_line(1)->color == 0, "a done row is dimmed, a locked one not");

  /* the top screen */
  draw(0);
  CHECK(n_rects == 1 && near(g_rects[0].w, 400) && near(g_rects[0].h, 240) && n_windows == 1, "the top screen is filled and has one window");
  {
    voucher_text t;
    voucher_text_of(0, &t);
    CHECK(find(0, t.name) && find(0, t.desc) && find(0, "Done"), "the top screen has the voucher's name, what it asks and Done: %s", t.name);
    CHECK(n_icons == 1 && !strcmp(g_icons[0].frame, "golden_mystic_ticket") && near(g_icons[0].scale, 2.0f) && g_icons[0].tint == RR_DEFAULT_OPTS.tint, "the icon at double size, in colour");
  }
  CHECK(press(BTN_DOWN), "Down");
  draw(0);
  {
    voucher_text t;
    voucher_text_of(1, &t);
    CHECK(find(0, t.desc) && find(0, "voucher:locked") && !find(0, "Done"), "a locked voucher says voucher:locked");
    CHECK(n_icons == 1 && near(g_icons[0].scale, 2.0f) && g_icons[0].tint == RR_RGBA(0, 0, 0, 255), "and its icon is a black shape");
  }
  press(BTN_UP);

  /* moving: Down scrolls when the selection passes the seventh row */
  reopen();
  for (int i = 0; i < 6; i++) press(BTN_DOWN);
  draw(1);
  check_rows(0, "after six downs");
  CHECK(near(g_cursor_y, 30 + 6 + 6 * 26 + 10), "the cursor is on the seventh row");
  press(BTN_DOWN);
  draw(1);
  check_rows(1, "after seven downs");
  CHECK(near(g_cursor_y, 30 + 6 + 6 * 26 + 10), "the cursor stays on the last row while the list scrolls");
  /* Up from the top goes to the last, Down from the last to the first */
  reopen();
  CHECK(press(BTN_UP), "Up from the first");
  draw(1);
  check_rows(146, "the last page");
  CHECK(near(g_cursor_y, 30 + 6 + 6 * 26 + 10), "the last voucher is the last row");
  draw(0);
  {
    voucher_text t;
    voucher_text_of(152, &t);
    CHECK(find(0, t.desc), "the top screen has the last voucher");
  }
  press(BTN_DOWN);
  draw(1);
  check_rows(0, "round to the first");
  CHECK(near(g_cursor_y, 30 + 6 + 10), "the first voucher is the first row");
  const int sounds = n_select;
  press(BTN_UP);
  press(BTN_DOWN);
  CHECK(n_select == sounds + 2, "each move is heard");

  /* paging: seven on, stopping at the ends */
  reopen();
  press(BTN_RIGHT);
  draw(1);
  check_rows(1, "one page on");
  draw(0);
  {
    voucher_text t;
    voucher_text_of(7, &t);
    CHECK(find(0, t.desc), "the seventh on is selected");
  }
  press(BTN_LEFT);
  draw(1);
  check_rows(0, "and back");
  const int s2 = n_select;
  press(BTN_LEFT);
  CHECK(n_select == s2, "paging back at the first changes nothing, no sound");
  for (int i = 0; i < 40; i++) press(BTN_RIGHT);
  draw(0);
  {
    voucher_text t;
    voucher_text_of(152, &t);
    CHECK(find(0, t.desc), "paging on stops at the last voucher (it does not go round)");
  }
  const int s3 = n_select;
  press(BTN_RIGHT);
  CHECK(n_select == s3, "no sound at the end");

  /* taps (the cursor says which row is selected: neighbours can have the same words, Maxie's two) */
  reopen();
  draw(1);
  CHECK(g_screen->touch(g_screen, 100, 30 + 4 + 3 * 26 + 5), "a tap on the fourth row");
  draw(1);
  CHECK(near(g_cursor_y, 30 + 6 + 3 * 26 + 10), "points at the fourth row (%.1f)", g_cursor_y);
  CHECK(g_screen->touch(g_screen, 100, 30 + 4 + 5 * 26 + 25), "on the last pixel row of the sixth");
  draw(1);
  CHECK(near(g_cursor_y, 30 + 6 + 5 * 26 + 10), "that is the sixth (%.1f)", g_cursor_y);
  CHECK(g_screen->touch(g_screen, 100, 30 + 4 + 6 * 26), "and on the first of the seventh");
  draw(1);
  CHECK(near(g_cursor_y, 30 + 6 + 6 * 26 + 10), "that is the seventh (%.1f)", g_cursor_y);
  CHECK(g_screen->touch(g_screen, 100, 30 + 4 + 0 * 26 + 2), "the first row");
  draw(1);
  CHECK(near(g_cursor_y, 30 + 6 + 10), "the first");
  press(BTN_RIGHT);   /* scrolled: the rows are vouchers 1..7 */
  draw(1);
  CHECK(g_screen->touch(g_screen, 100, 30 + 4 + 2 * 26 + 2), "a tap on the third row of the scrolled list");
  draw(0);
  {
    voucher_text t;
    voucher_text_of(3, &t);   /* sel was 7 with scroll 1: row 2 of the list is voucher 3 */
    CHECK(find(0, t.desc), "it is voucher 3, not row 2 of the first page");
  }
  draw(1);
  CHECK(near(g_cursor_y, 30 + 6 + 2 * 26 + 10), "and the cursor is on that row");
  CHECK(!g_screen->touch(g_screen, 330, 100) && !g_screen->touch(g_screen, 2, 100), "beside the list: not taken");
  CHECK(!g_screen->touch(g_screen, 100, 224) && n_pop == 0, "a tap on the second hint does nothing");
  CHECK(!g_screen->touch(g_screen, 100, 10), "the header is not a row");
  CHECK(n_exit == 0, "not left yet");

  /* B leaves, once */
  reopen();
  press(BTN_CANCEL);
  CHECK(n_pop == 1 && n_exit == 1 && n_select == 1, "B pops the page once and tells the app once (%d, %d)", n_pop, n_exit);
  press(BTN_CANCEL);
  press(BTN_DOWN);
  g_screen->touch(g_screen, 12, 224);
  CHECK(n_pop == 1 && n_exit == 1, "and only once");
  reopen();
  CHECK(g_screen->touch(g_screen, 12, 224) && n_pop == 1 && n_exit == 1, "the B hint leaves");
  reopen();
  CHECK(!press(BTN_ACTION) && !press(BTN_MENU), "other buttons are not taken");

  /* the clock and the profile */
  reopen();
  n_tick = 0;
  g_screen->update(g_screen, 16.0f);
  CHECK(n_tick == 1, "the menus' image clock runs");
  CHECK(!memcmp(&before, &S, sizeof S), "the page changes nothing of the profile");

  /* an empty profile: nothing is done, all rows dark, 0/153 */
  memset(&S, 0, sizeof S);
  reopen();
  draw(1);
  CHECK(find(1, "0/153") != NULL && !row_done(0), "an empty profile: 0/153, no Done");

  printf("vouchers_screen_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

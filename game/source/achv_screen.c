/* The custom Achievements list (see achv_screen.h). */
#include "achv_screen.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "achv_art.h"
#include "cc/jojo.h"
#include "gc/up_achv.h"
#include "mui.h"
#include "scroll_bar.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"
#include "up_achv_text.h"
#include "vouchers_screen.h"

#define ROW_H 26
#define VISIBLE 7
#define LIST_Y 30
#define BAR_X 310     /* the scroll bar, inside the list window's right edge */
#define ROW_HL_W 304  /* a row's highlight, short of the bar */
#define ROW_RIGHT 305 /* where a row's state ends */
#define HINT_X 10
#define HINT_Y 224
#define BG RR_RGBA(0x00, 0x68, 0x60, 255) /* a list to browse: teal, as the Pokedex */
#define TITLE_BAND RR_RGBA(0x28, 0x50, 0x70, 255)
#define GOLD RR_RGBA(0xe8, 0xe8, 0xa8, 255)

/* A row, for every achievement alike (upstream's list): its picture in the slot left of the name, the name, a second line under it, the state on the right.
 * An upstream icon is a 32 px frame at half size (16 px) at ICON_X; a character's sprite stands in a box of ROW_PIC_W x ROW_PIC_H over the same place. */
#define ICON_X 22
#define NAME_X 44
#define ROW_PIC_W 20
#define ROW_PIC_H 22
#define ROW_PIC_DROP 21   /* the sprite's feet, below the row's top */

/* the top screen, in its own 400 x 240 pixels: one window over it, the words on the left and, on the right, what the achievement looks like: the picture
 * column (a character's sprite, the members of a set, a Part's logo) or the icon at double size, as upstream's own (draw_top_up) */
#define TOP_PAD 8
#define TOP_H 224
#define PIC_W 168                              /* the picture column: from PIC_X to the window's right border */
#define PIC_X (400 - TOP_PAD - 8 - PIC_W)
#define TOP_ICON 64.0f                         /* an icon at double size */
#define SPRITE_DELAY_MS 140.0f /* the selection has to rest this long before pictures are read from the SD card */

static const char* const HINTS[4] = {"B: back", "^/v: choose", "</>: page", "A: vouchers"};

/* The positions: the custom achievements in game-core's order, then upstream's own (gc_up_achv_defs, in its table's order) as one more section. */
#define N_POS (GC_ACHV_COUNT + GC_UACHV_COUNT)
#define UP_SECTION GC_SECTION_COUNT
#define MAX_ROWS (N_POS + GC_SECTION_COUNT + 1)
#define MAX_PICS 3 /* the most members of a set shown side by side (The Pillar Men are three) */
#define PIC_CACHE (VISIBLE + MAX_PICS)   /* the pictures read at once: the selected achievement's and one for each row of the page */

/* a picture an achievement shows: a character's sprite (images/trainer/custom/<name>, "<name>_battle" first for D'Arby and Jobin) or a Part's logo
 * (images/achv/<name>, "part3") */
typedef struct {
  char name[24];   /* the file name ("kira") */
  bool battle;     /* try "<name>_battle" first */
  bool logo;
} pic_ref;
/* ... and what was read for it (or tried: a file the card does not have is not tried again) */
typedef struct {
  pic_ref ref;
  char key[64];
  bool ok;
} pic_slot;

/* The list is in gc_achv_order, a title row above the first achievement of each section: `sel` is a position in the order, `scroll` the first row shown,
 * a row is a position (>= 0) or a section's title (-1 - section). */
static struct {
  achv_args args;
  int sel, scroll;
  bool left;
  int n_rows;
  int16_t row_pos[MAX_ROWS];
  int16_t pos_row[N_POS];
  /* the pictures of the selected achievement, when it has any (a character's, or the members of a small set, or a Part's logo), left to right */
  int n_top;
  pic_ref top[MAX_PICS];
  /* how long the selection (or the page) has rested; once it has, what is not wanted any more is freed and what is wanted is read, one picture on each
   * update so a page of sprites is not a stall */
  float wait;
  int n_pics;
  pic_slot pic[PIC_CACHE];
} A;

static bool is_up(int pos) { return pos >= GC_ACHV_COUNT; }
static int section_of(int pos) { return is_up(pos) ? UP_SECTION : gc_achv_section(pos); }
static const char* section_name(int sec) { return sec == UP_SECTION ? "PokeRogue" : gc_achv_section_name(sec); }

/* the file name of the character an achievement is about, in images/trainer/custom/, or NULL: the "Defeat X" and "Flawless X" of a challenger, and D'Arby's
 * and Jobin's own */
static const char* character_file(int id, bool* battle_first)
{
  *battle_first = false;
  if (id == GC_ACHV_DARBY || id == GC_ACHV_DARBY_REMATCH) {
    *battle_first = true;
    return "darby";
  }
  if (id == GC_ACHV_JOBIN || id == GC_ACHV_JOBIN_PUNISH) {
    *battle_first = true;
    return "jobin";
  }
  const int j = gc_achv_character(id);
  return j >= 0 && (unsigned)j < cc_jojo_count ? cc_jojo_chars[j].id : NULL;
}

/* the Part (1..9) whose logo a Part set shows (lorenzo 2026-11-29), or 0: Phantom Blood, Battle Tendency, Stardust Crusaders, Diamond Is Unbreakable,
 * Golden Wind, Stone Ocean, Steel Ball Run, JoJolion, The JoJoLands (2026-11-30; images/achv/part9, his logo: 128 x 56, sd-builder/extra-images/achv/part9.png since 2026-12-23); the Pillar Men show their members instead */
int achv_set_part(int id)
{
  switch (id) {
  case GC_ACHV_PHANTOM_BLOOD: return 1;
  case 18: return 2;
  case 19: return 3;
  case 20: return 4;
  case 21: return 5;
  case 22: return 6;
  case 23: return 7;
  case GC_ACHV_JOJOLION: return 8;
  case GC_ACHV_JOJOLANDS: return 9;
  default: return 0;
  }
}

/* whether an achievement has pictures of its own on the top screen: a character's, the members of a set, or a Part set's logo (otherwise the icon of its
 * reward, as upstream's own have theirs) */
static bool has_pictures(int id)
{
  bool battle;
  return gc_achv_members(id) != 0 || character_file(id, &battle) != NULL || achv_set_part(id) != 0;
}

static void add_top(const char* name, bool battle, bool logo)
{
  if (A.n_top >= MAX_PICS) return;
  pic_ref* r = &A.top[A.n_top++];
  snprintf(r->name, sizeof r->name, "%s", name);
  r->battle = battle;
  r->logo = logo;
}

/* the pictures of the selected achievement */
static void want_picture(void)
{
  A.n_top = 0;
  A.wait = 0;
  if (is_up(A.sel)) return;   /* upstream's own have an icon, no picture */
  const int id = gc_achv_order(A.sel);
  const uint64_t members = gc_achv_members(id);
  const int logo = achv_set_part(id);
  if (logo) {
    char name[8];
    snprintf(name, sizeof name, "part%d", logo);
    add_top(name, false, true);
  } else if (members) {
    for (int j = 0; j < GC_JOJO_COUNT && j < 64 && (unsigned)j < cc_jojo_count; j++)   /* the mask holds the first 64 (the Pillar Men's set) */
      if (members >> j & 1) add_top(cc_jojo_chars[j].id, false, false);
  } else {
    bool battle;
    const char* f = character_file(id, &battle);
    if (f) add_top(f, battle, false);
  }
}

/* the picture a row shows in its slot: the sprite of the character an achievement is about (the sets show their reward's icon, as the rest do) */
static bool row_picture(int pos, pic_ref* r)
{
  if (is_up(pos)) return false;
  bool battle;
  const char* f = character_file(gc_achv_order(pos), &battle);
  if (!f) return false;
  memset(r, 0, sizeof *r);
  snprintf(r->name, sizeof r->name, "%s", f);
  r->battle = battle;
  return true;
}

static bool same_pic(const pic_ref* a, const pic_ref* b) { return a->logo == b->logo && !strcmp(a->name, b->name); }

/* the pictures wanted now: the selected achievement's first, then those of the rows on the page from the top, each once */
static int wanted(pic_ref out[PIC_CACHE])
{
  int n = 0;
  for (int i = 0; i < A.n_top && n < PIC_CACHE; i++) {
    bool dup = false;
    for (int k = 0; k < n; k++) dup |= same_pic(&out[k], &A.top[i]);
    if (!dup) out[n++] = A.top[i];
  }
  for (int i = 0; i < VISIBLE && A.scroll + i < A.n_rows && n < PIC_CACHE; i++) {
    pic_ref r;
    if (A.row_pos[A.scroll + i] < 0 || !row_picture(A.row_pos[A.scroll + i], &r)) continue;
    bool dup = false;
    for (int k = 0; k < n; k++) dup |= same_pic(&out[k], &r);
    if (!dup) out[n++] = r;
  }
  return n;
}

static pic_slot* find_pic(const pic_ref* r)
{
  for (int i = 0; i < A.n_pics; i++)
    if (same_pic(&A.pic[i].ref, r)) return &A.pic[i];
  return NULL;
}

static void select_to(int i)
{
  if (i < 0) i = 0;
  if (i >= N_POS) i = N_POS - 1;
  if (i == A.sel) return;
  A.sel = i;
  /* the title above the first achievement of a section comes into view with it */
  const int row = A.pos_row[i];
  const int top = row > 0 && A.row_pos[row - 1] < 0 ? row - 1 : row;
  if (top < A.scroll) A.scroll = top;
  if (row >= A.scroll + VISIBLE) A.scroll = row - VISIBLE + 1;
  want_picture();
  ui_play_select();
}

/* a page: seven rows on from the selected one, landing on the achievement at or after (or, going back, at or before) that row */
static void page(int dir)
{
  int row = A.pos_row[A.sel] + dir * VISIBLE;
  if (row < 0) row = 0;
  if (row >= A.n_rows) row = A.n_rows - 1;
  while (row > 0 && row < A.n_rows - 1 && A.row_pos[row] < 0) row += dir;
  if (A.row_pos[row] < 0) row += row == 0 ? 1 : -1; /* a title at either end: the achievement next to it */
  select_to(A.row_pos[row]);
}

static bool as_input(ui_screen* s, ui_button b)
{
  (void)s;
  if (A.left) return true;
  switch (b) {
    /* UP from the first goes round to the last, and DOWN from the last to the first (lorenzo, 2026-11-23) */
    case BTN_UP: select_to(A.sel == 0 ? N_POS - 1 : A.sel - 1); return true;
    case BTN_DOWN: select_to(A.sel == N_POS - 1 ? 0 : A.sel + 1); return true;
    case BTN_LEFT: page(-1); return true;
    case BTN_RIGHT: page(1); return true;
    case BTN_ACTION: {   /* upstream's second page of this menu: the Vouchers, a screen on top of the list */
      ui_play_select();
      const vouchers_args v = {A.args.sys, NULL, NULL};
      vouchers_screen_open(&v);
      return true;
    }
    case BTN_CANCEL:
      ui_play_select();
      A.left = true;
      if (A.args.on_exit) A.args.on_exit(A.args.arg);
      return true;
    default: return false;
  }
}

/* a tap on the bottom screen (physical px): the hint "B: back" leaves, a row points at it, a title does nothing */
static bool as_touch(ui_screen* s, float x, float y)
{
  if (A.left) return true;
  if (y >= HINT_Y - 8) {
    const int h = hint_at(TS_INSTRUCTIONS_TEXT, HINT_X, HINTS, 4, x);
    return h == 0 ? as_input(s, BTN_CANCEL) : h == 3 ? as_input(s, BTN_ACTION) : false;
  }
  for (int i = 0; i < VISIBLE && A.scroll + i < A.n_rows; i++) {
    const float top = LIST_Y + 4 + i * ROW_H;
    if (x < 4 || x >= 316 || y < top || y >= top + ROW_H) continue;
    if (A.row_pos[A.scroll + i] < 0) return false;
    select_to(A.row_pos[A.scroll + i]);
    return true;
  }
  return false;
}

static void drop_pictures(void)
{
  for (int i = 0; i < A.n_pics; i++)
    if (A.pic[i].key[0]) img_drop(A.pic[i].key);
  A.n_pics = 0;
}

/* reads one picture: a sprite from images/trainer/custom (the "_battle" one first when it is asked for), a logo from images/achv */
static void read_pic(const pic_ref* r)
{
  if (A.n_pics >= PIC_CACHE) return;
  pic_slot* s = &A.pic[A.n_pics++];
  memset(s, 0, sizeof *s);
  s->ref = *r;
  if (r->logo) {
    snprintf(s->key, sizeof s->key, "images/achv/%s", r->name);
    s->ok = img_has(s->key);
    return;
  }
  if (r->battle) {
    snprintf(s->key, sizeof s->key, "images/trainer/custom/%s_battle", r->name);
    s->ok = img_has(s->key);
  }
  if (!s->ok) {
    snprintf(s->key, sizeof s->key, "images/trainer/custom/%s", r->name);
    s->ok = img_has(s->key);
  }
}

/* The pictures are read once the selection has rested (a held button does not read one per achievement), and only those the page shows stay loaded: what
 * is no longer wanted is freed first, then the selected achievement's pictures and the rows' are read, one on each update. */
static void as_update(ui_screen* s, float dt)
{
  (void)s;
  mui_tick(dt);   /* the icons of upstream's achievements are the menus layer's: its image clock runs while the screen is up (menus/img_cache.c) */
  if (A.left) return;
  pic_ref w[PIC_CACHE];
  const int n = wanted(w);
  int next = -1;
  for (int i = 0; i < n && next < 0; i++)
    if (!find_pic(&w[i])) next = i;
  bool stale = false;
  for (int i = 0; i < A.n_pics && !stale; i++) {
    bool keep = false;
    for (int k = 0; k < n; k++) keep |= same_pic(&A.pic[i].ref, &w[k]);
    stale = !keep;
  }
  if (next < 0 && !stale) return;
  A.wait += dt;
  if (A.wait < SPRITE_DELAY_MS) return;
  int kept = 0;   /* freed in the order they were read, the rest keep theirs */
  for (int i = 0; i < A.n_pics; i++) {
    bool keep = false;
    for (int k = 0; k < n; k++) keep |= same_pic(&A.pic[i].ref, &w[k]);
    if (keep)
      A.pic[kept++] = A.pic[i];
    else if (A.pic[i].key[0])
      img_drop(A.pic[i].key);
  }
  A.n_pics = kept;
  if (next >= 0) read_pic(&w[next]);
}

static void as_leave(ui_screen* s)
{
  (void)s;
  drop_pictures();
}

/* "Done", "3/5" or "" for an achievement */
static void state_text(int id, char* out, int n)
{
  uint32_t have, need;
  if (gc_achv_unlocked(A.args.sys, id))
    snprintf(out, (size_t)n, "Done");
  else if (gc_achv_progress_of(A.args.sys, id, &have, &need))
    snprintf(out, (size_t)n, "%u/%u", (unsigned)have, (unsigned)need);
  else
    out[0] = 0;
}

static int unlocked_count(void)
{
  int c = 0;
  for (int i = 0; i < GC_ACHV_COUNT; i++) c += gc_achv_unlocked(A.args.sys, i);
  for (int i = 0; i < GC_UACHV_COUNT; i++) c += gc_up_achv_unlocked(A.args.sys, i);
  return c;
}

/* The points of upstream's 76 (the "250pt" of each row): what the unlocked ones add up to and what all of them would. Upstream shows only each one's own score and
 * uses it for the tier; the total is the port's own (lorenzo 2026-12-19, "1 for now"): it changes nothing in play. Your own custom achievements have no points. */
static void points_of_profile(int* earned, int* total)
{
  int e = 0, t = 0;
  for (int i = 0; i < GC_UACHV_COUNT; i++) {
    t += gc_up_achv_defs[i].score;
    if (gc_up_achv_unlocked(A.args.sys, i)) e += gc_up_achv_defs[i].score;
  }
  *earned = e;
  *total = t;
}

/* words in a column: wraps `s` to `w`, draws it at (x, y) and returns the y below it */
static float paragraph(text_style st, const char* s, float x, float y, float w, rr_color color)
{
  text_opts o = text_defaults();
  o.wrap_w = w;
  if (color) o.color = color;
  char wrapped[400];
  text_wrap(st, s, &o, wrapped, sizeof wrapped);
  text_draw(st, x, y, wrapped, &o);
  return y + text_height(st, wrapped, &o);
}

#define SILHOUETTE RR_RGBA(0, 0, 0, 255)

/* the pictures side by side in the picture column, each centred in its own part of it with its feet on one line: a character at his own size, shrunk only
 * when he does not fit (lorenzo 2026-12-01: one scale for all, as drawn; doubling the small ones made them bigger than the tall ones), a logo as large as
 * fits (a whole number of times its size when it is 1 or more, at most twice), the members of a set each in a part of the column's width over their
 * number. An achievement that is not done is a black shape, as upstream's locked ones are (lorenzo 2026-12-22). */
static void draw_pictures(bool done)
{
  if (!A.n_top) return;
  const float col = (float)PIC_W / (float)A.n_top, avail = col - (A.n_top == 1 ? 16.0f : 4.0f);
  for (int i = 0; i < A.n_top; i++) {
    const pic_slot* p = find_pic(&A.top[i]);
    if (!p || !p->ok) continue;
    const int w = img_w(p->key, NULL), h = img_h(p->key, NULL);
    if (w <= 0 || h <= 0) continue;
    const bool logo = A.top[i].logo;
    float sc = fminf(logo ? 2.0f : 1.0f, fminf(avail / (float)w, (float)(TOP_H - 16) / (float)h));
    if (sc >= 1.0f) sc = floorf(sc);
    rr_draw_opts o = RR_DEFAULT_OPTS;
    o.origin_x = 0.5f;
    o.origin_y = logo ? 0.5f : 1.0f;   /* a logo in the middle of the window, a trainer standing on its foot line */
    o.scale_x = o.scale_y = sc;
    if (!done) o.tint = SILHOUETTE;
    img_draw_opts(p->key, NULL, PIC_X + col * ((float)i + 0.5f), logo ? (float)TOP_PAD + (float)TOP_H * 0.5f : (float)(TOP_PAD + TOP_H - 10), &o);
  }
}

/* A row's sprite in its slot, left of the name: the whole sprite shrunk to the slot (never enlarged), feet on one line; a black shape until the achievement
 * is done, as an upstream icon is. Nothing until it has been read (or when the card has no file for it). */
static void draw_row_sprite(const pic_ref* r, float y, bool done)
{
  const pic_slot* p = find_pic(r);
  if (!p || !p->ok) return;
  const int w = img_w(p->key, NULL), h = img_h(p->key, NULL);
  if (w <= 0 || h <= 0) return;
  rr_draw_opts o = RR_DEFAULT_OPTS;
  o.origin_x = 0.5f;
  o.origin_y = 1.0f;
  o.scale_x = o.scale_y = fminf(1.0f, fminf((float)ROW_PIC_W / (float)w, (float)ROW_PIC_H / (float)h));
  if (!done) o.tint = SILHOUETTE;
  img_draw_opts(p->key, NULL, ICON_X - 2 + (float)ROW_PIC_W * 0.5f, y + ROW_PIC_DROP, &o);
}

/* A frame of the "items" atlas (32 px) at `scale`: the icon of an achievement's reward, a black shape while it is not done */
static void draw_reward_icon(int id, float x, float y, float scale, bool done)
{
  rr_draw_opts io = RR_DEFAULT_OPTS;
  io.scale_x = io.scale_y = scale;
  if (!done) io.tint = SILHOUETTE;
  mui_image_ex("items", achv_reward_art(&gc_achv_defs[id], NULL), x, y, &io);
}

/* An upstream achievement's icon (a frame of the "items" atlas, 32 px) at `scale`, as upstream's list draws it (achvs-ui-handler.updateIcons): a locked one is a
 * black shape, a secret one whose parent is locked too the atlas's "unknown". */
static void draw_up_icon(int idx, float x, float y, float scale)
{
  upachv_text t;
  if (!upachv_text_of(idx, &t)) return;
  const bool done = gc_up_achv_unlocked(A.args.sys, idx), hidden = gc_up_achv_hidden(A.args.sys, idx);
  rr_draw_opts io = RR_DEFAULT_OPTS;
  io.scale_x = io.scale_y = scale;
  if (!done && !hidden) io.tint = SILHOUETTE;
  mui_image_ex("items", hidden ? "unknown" : t.icon, x, y, &io);
}

/* The top screen for one of upstream's own: its icon beside the words, in a window of the whole width. As upstream's list shows it: the name is "???" until it is
 * unlocked, the description empty for a secret one whose parent is locked too, the points as "250pt". */
static void draw_top_up(void)
{
  const int idx = A.sel - GC_ACHV_COUNT;
  upachv_text t;
  if (!upachv_text_of(idx, &t)) return;
  const bool done = gc_up_achv_unlocked(A.args.sys, idx), hidden = gc_up_achv_hidden(A.args.sys, idx);
  ui_window(TOP_PAD, TOP_PAD, 400 - 2 * TOP_PAD, TOP_H, WIN_NORMAL);
  const float x = TOP_PAD + 12, w = 400 - 2 * TOP_PAD - 24 - TOP_ICON - 8;
  draw_up_icon(idx, 400 - TOP_PAD - 12 - TOP_ICON, 30, 2.0f);
  text_opts g = text_defaults();
  g.color = RR_RGBA(0xa8, 0xa8, 0xa8, 255);
  text_draw(TS_INSTRUCTIONS_TEXT, x, 18, section_name(UP_SECTION), &g);
  float y = paragraph(TS_WINDOW, done ? t.title : "???", x, 36, w, 0) + 10;
  if (!hidden) y = paragraph(TS_INSTRUCTIONS_TEXT, t.desc, x, y, w, 0);
  y += 14;
  char pts[24];
  snprintf(pts, sizeof pts, "%s", t.score + 1);   /* the list's "250pt", not the bar's "+250pt" */
  y = paragraph(TS_INSTRUCTIONS_TEXT, pts, x, y, w, 0) + 8;
  paragraph(TS_INSTRUCTIONS_TEXT, done ? "Done" : "Not done yet", x, y, w, done ? GOLD : 0);
}

/* The top screen is the whole 400 x 240: one window with the selected achievement in full on the left and, on the right, what it looks like, as upstream's own
 * (draw_top_up): the picture column when it has pictures (a character's sprite, the members of a set, a Part's logo), else the icon of its reward at double
 * size. Not done, they are black shapes. */
static void draw_top(void)
{
  if (!ui_space(UI_PHYS_TOP)) return;
  rr_rect(0, 0, 400, 240, BG);
  if (is_up(A.sel)) {
    draw_top_up();
    return;
  }
  const int pos = A.sel, id = gc_achv_order(pos);
  const gc_achv_def* d = &gc_achv_defs[id];
  const bool done = gc_achv_unlocked(A.args.sys, id);
  ui_window(TOP_PAD, TOP_PAD, 400 - 2 * TOP_PAD, TOP_H, WIN_NORMAL);
  const float x = TOP_PAD + 12;
  float w;
  if (has_pictures(id)) {
    draw_pictures(done);
    w = PIC_X - 8 - x;
  } else {
    draw_reward_icon(id, 400 - TOP_PAD - 12 - TOP_ICON, 30, 2.0f, done);
    w = 400 - 2 * TOP_PAD - 24 - TOP_ICON - 8;
  }
  const char* part = section_name(gc_achv_section(pos));
  if (part) {
    text_opts g = text_defaults();
    g.color = RR_RGBA(0xa8, 0xa8, 0xa8, 255);
    text_draw(TS_INSTRUCTIONS_TEXT, x, 18, part, &g);
  }
  float y = paragraph(TS_WINDOW, d->name, x, 36, w, 0) + 10;
  y = paragraph(TS_INSTRUCTIONS_TEXT, d->desc, x, y, w, 0) + 14;
  char t[160];
  snprintf(t, sizeof t, "Reward: %s", gc_achv_reward_name(d));
  y = paragraph(TS_INSTRUCTIONS_TEXT, t, x, y, w, 0) + 8;
  char st[48];
  state_text(id, st, sizeof st);
  if (done)
    snprintf(t, sizeof t, "Done");
  else if (st[0])
    snprintf(t, sizeof t, "Progress: %s", st);
  else
    snprintf(t, sizeof t, "Not done yet");
  paragraph(TS_INSTRUCTIONS_TEXT, t, x, y, w, done ? GOLD : 0);
}

/* a row of upstream's own: its icon (half size, as upstream's list), its name ("???" until it is unlocked), its points, "Done" when it is */
static void draw_row_up(int pos, float y)
{
  const int idx = pos - GC_ACHV_COUNT;
  upachv_text t;
  if (!upachv_text_of(idx, &t)) return;
  const bool sel = pos == A.sel, done = gc_up_achv_unlocked(A.args.sys, idx);
  if (sel) {
    rr_rect(4, y - 2, ROW_HL_W, ROW_H - 2, RR_RGBA(255, 255, 255, 30));
    ui_cursor(11, y + 10);
  }
  draw_up_icon(idx, ICON_X, y + 2, 0.5f);
  text_opts o = text_defaults();
  if (done) o.color = RR_RGBA(0x90, 0x90, 0x90, 255);
  text_draw(TS_WINDOW, NAME_X, y - 1, done ? t.title : "???", &o);
  char pts[24];
  snprintf(pts, sizeof pts, "%s", t.score + 1);
  text_opts r = text_defaults();
  r.color = RR_RGBA(0xa8, 0xa8, 0xa8, 255);
  text_draw(TS_INSTRUCTIONS_TEXT, NAME_X, y + 11, pts, &r);
  if (done) {
    text_opts e = text_defaults();
    e.origin_x = 1.0f;
    e.color = GOLD;
    text_draw(TS_WINDOW, ROW_RIGHT, y + 4, "Done", &e);
  }
}

static void draw_row(int row, float y)
{
  if (A.row_pos[row] < 0) { /* a section's title */
    rr_rect(4, y - 2, ROW_HL_W, ROW_H - 2, TITLE_BAND);
    text_opts g = text_defaults();
    g.color = GOLD;
    text_draw(TS_WINDOW, 12, y + 5, section_name(-1 - A.row_pos[row]), &g);
    return;
  }
  const int pos = A.row_pos[row];
  if (is_up(pos)) {
    draw_row_up(pos, y);
    return;
  }
  const int id = gc_achv_order(pos);
  const bool sel = pos == A.sel, done = gc_achv_unlocked(A.args.sys, id);
  if (sel) {
    rr_rect(4, y - 2, ROW_HL_W, ROW_H - 2, RR_RGBA(255, 255, 255, 30));
    ui_cursor(11, y + 10);
  }
  /* the picture: the sprite of the character it is about, else the icon of its reward (half size, as upstream's); a black shape until it is done */
  pic_ref r;
  if (row_picture(pos, &r))
    draw_row_sprite(&r, y, done);
  else
    draw_reward_icon(id, ICON_X, y + 2, 0.5f, done);
  const gc_achv_def* d = &gc_achv_defs[id];
  text_opts o = text_defaults();
  if (done) o.color = RR_RGBA(0x90, 0x90, 0x90, 255);
  text_draw(TS_WINDOW, NAME_X, y - 1, d->name, &o);
  char t[96];
  snprintf(t, sizeof t, "%s", gc_achv_reward_name(d));
  text_opts rw = text_defaults();
  rw.color = RR_RGBA(0xa8, 0xa8, 0xa8, 255);
  text_draw(TS_INSTRUCTIONS_TEXT, NAME_X, y + 11, t, &rw);
  state_text(id, t, sizeof t);
  text_opts e = text_defaults();
  e.origin_x = 1.0f;
  if (done) e.color = GOLD;
  text_draw(TS_WINDOW, ROW_RIGHT, y + 4, t, &e);
}

static void draw_bottom(void)
{
  char t[64];
  ui_window(1, 1, 318, 24, WIN_NORMAL);
  text_draw(TS_WINDOW, 10, 5, "Achievements", NULL);
  snprintf(t, sizeof t, "%d/%d", unlocked_count(), N_POS);
  text_opts o = text_defaults();
  o.origin_x = 1.0f;
  text_draw(TS_WINDOW, 310, 5, t, &o);
  /* the points total, to the left of the count (the title is on the left: 3-digit counts and 4-digit points still leave a gap between them) */
  int earned, total;
  points_of_profile(&earned, &total);
  char pts[40];
  snprintf(pts, sizeof pts, "Points %d/%d", earned, total);
  text_draw(TS_WINDOW, 310 - text_width(TS_WINDOW, t, &o) - 14, 5, pts, &o);
  ui_window(1, LIST_Y, 318, VISIBLE * ROW_H + 10, WIN_NORMAL);
  for (int i = 0; i < VISIBLE && A.scroll + i < A.n_rows; i++) draw_row(A.scroll + i, (float)(LIST_Y + 6 + i * ROW_H));
  scroll_bar_draw(BAR_X, LIST_Y + 5, VISIBLE * ROW_H, (float)A.scroll, VISIBLE, A.n_rows);
  for (int i = 0; i < 4; i++) text_draw(TS_INSTRUCTIONS_TEXT, hint_x(TS_INSTRUCTIONS_TEXT, HINT_X, HINTS, i), HINT_Y, HINTS[i], NULL);
}

static void as_draw(ui_screen* s, rr_screen which)
{
  (void)s;
  if (which == RR_TOP) {
    draw_top();
    return;
  }
  if (!ui_space(UI_PHYS_BOTTOM)) return;
  rr_rect(0, 0, 320, 240, BG);
  draw_bottom();
}

static ui_screen g_screen = {"achievements", UI_FADE, NULL, as_leave, NULL, as_input, as_update, as_draw, NULL, as_touch};

void achv_screen_open(const achv_args* a)
{
  memset(&A, 0, sizeof A);
  A.args = *a;
  /* the rows: a title before the first achievement of each section */
  int last = -1;
  for (int pos = 0; pos < N_POS; pos++) {
    const int sec = section_of(pos);
    if (sec != last && A.n_rows < MAX_ROWS) {
      A.row_pos[A.n_rows++] = (int16_t)(-1 - sec);
      last = sec;
    }
    if (A.n_rows < MAX_ROWS) {
      A.pos_row[pos] = (int16_t)A.n_rows;
      A.row_pos[A.n_rows++] = (int16_t)pos;
    }
  }
  want_picture();
  ui_set(&g_screen);
}

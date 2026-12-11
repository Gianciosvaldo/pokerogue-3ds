/* The "Music: <track>" bar (see bgm_bar.h). */
#include "bgm_bar.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "bgm.h"
#include "i18n.h"
#include "mui.h"
#include "ui.h"

/* the slide: BgmBar.toggleBgmBar's tween, 500 ms */
#define SLIDE_MS 500.0f
/* the art: 118 x 31, NineSlice(-5, -5, "bgm_bar", undefined, w, h, 0, 0, 10, 10) */
#define ART_W 118.0f
#define ART_H 31.0f
#define B_LEFT 0.0f
#define B_RIGHT 0.0f
#define B_TOP 10.0f
#define B_BOTTOM 10.0f
/* the bar: at most 230 x 100, its text plus 23 and plus 20; the text wraps at 920 / 6 px and sits 10 px in from the art's corner */
#define MAX_W 230.0f
#define MAX_H 100.0f
#define PAD_W 23.0f
#define PAD_H 20.0f
#define WRAP_W (920.0f / 6.0f)
#define TEXT_INSET 10.0f
/* the art's corner in the field canvas: 5 px beyond the top left (-5, -5), and the top screen's own edge is 40 px further out (the canvas is centred) */
#define SHOWN_X (-5.0f - 40.0f)
#define SHOWN_Y (-5.0f)
#define FONT TS_BGM_BAR

static struct {
  char track[BGMBAR_TRACK_BYTES];   /* the last track that played ("" = none yet) */
  char wrapped[BGMBAR_TEXT_BYTES];  /* "Music: Name", wrapped */
  float w, h;                       /* the bar's size */
  float s, from, to, t;             /* the slide now, where this slide began and where it goes, ms into it */
} B;

/* ---------------------------------------------------------------- upstream's string helpers (src/utils/strings.ts) */

#define WORD_MAX 24
#define WORD_BYTES 40
#define SEP '\1'

static bool lower_or_digit(int c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }
static bool upper(int c) { return c >= 'A' && c <= 'Z'; }
static bool lower(int c) { return c >= 'a' && c <= 'z'; }

/* splitWords: a word ends at a lower-case letter or digit followed by an upper-case letter, at an upper-case letter that is followed by an
 * upper-case and then a lower-case one (the regexes' own left-to-right, non-overlapping scan), and at a run of '-', '_' and ' ' */
static int split_words(const char* in, char words[][WORD_BYTES]) {
  char a[BGMBAR_TEXT_BYTES], b[BGMBAR_TEXT_BYTES * 2];
  size_t n = 0;
  size_t len = strlen(in);
  if (len >= sizeof a / 2) len = sizeof a / 2 - 1;
  /* lower / upper */
  for (size_t i = 0; i < len;) {
    if (i + 1 < len && lower_or_digit(in[i]) && upper(in[i + 1])) {
      a[n++] = in[i];
      a[n++] = SEP;
      a[n++] = in[i + 1];
      i += 2;
    } else {
      a[n++] = in[i++];
    }
  }
  /* UPPER / Upper-lower */
  size_t m = 0;
  for (size_t i = 0; i < n;) {
    if (i + 2 < n && upper(a[i]) && upper(a[i + 1]) && lower(a[i + 2])) {
      b[m++] = a[i];
      b[m++] = SEP;
      b[m++] = a[i + 1];
      b[m++] = a[i + 2];
      i += 3;
    } else {
      b[m++] = a[i++];
    }
  }
  /* delimiters, then the separators at the ends go */
  size_t k = 0;
  char c[BGMBAR_TEXT_BYTES * 2];
  for (size_t i = 0; i < m;) {
    if (b[i] == '-' || b[i] == '_' || b[i] == ' ') {
      while (i < m && (b[i] == '-' || b[i] == '_' || b[i] == ' ')) i++;
      c[k++] = SEP;
    } else {
      c[k++] = b[i++];
    }
  }
  size_t from = 0, to = k;
  while (from < to && c[from] == SEP) from++;
  while (to > from && c[to - 1] == SEP) to--;
  int nw = 0;
  size_t wl = 0;
  if (from == to) return 0;   /* no word at all: both names come out empty, as the empty word's do upstream */
  for (size_t i = from; i <= to; i++) {
    if (i == to || c[i] == SEP) {
      words[nw][wl] = 0;
      nw++;
      wl = 0;
      if (nw == WORD_MAX) break;
    } else if (wl + 1 < WORD_BYTES) {
      words[nw][wl++] = c[i];
    }
  }
  return nw;
}

static void case_word(char* w, bool first_upper) {
  for (int i = 0; w[i]; i++) w[i] = (char)(i == 0 && first_upper ? toupper((unsigned char)w[i]) : tolower((unsigned char)w[i]));
}

void bgmbar_camel(const char* in, char* out, size_t n) {
  char words[WORD_MAX][WORD_BYTES];
  const int nw = split_words(in ? in : "", words);
  size_t len = 0;
  if (n == 0) return;
  for (int i = 0; i < nw; i++) {
    case_word(words[i], i > 0);
    for (int j = 0; words[i][j] && len + 1 < n; j++) out[len++] = words[i][j];
  }
  out[len] = 0;
}

void bgmbar_title(const char* in, char* out, size_t n) {
  char words[WORD_MAX][WORD_BYTES];
  const int nw = split_words(in ? in : "", words);
  size_t len = 0;
  if (n == 0) return;
  for (int i = 0; i < nw; i++) {
    case_word(words[i], true);
    if (i > 0 && len + 1 < n) out[len++] = ' ';
    for (int j = 0; words[i][j] && len + 1 < n; j++) out[len++] = words[i][j];
  }
  out[len] = 0;
}

/* ---------------------------------------------------------------- the words */

void bgmbar_track_name(const char* track, char* out, size_t n) {
  char camel[BGMBAR_TRACK_BYTES], key[BGMBAR_TRACK_BYTES + 16], title[BGMBAR_TRACK_BYTES + 16];
  bgmbar_camel(track, camel, sizeof camel);
  snprintf(key, sizeof key, "bgmName:%s", camel);
  if (i18n_exists(key)) {
    i18n_t(out, (int)n, key, NULL);
  } else {
    bgmbar_title(track, title, sizeof title);
    i18n_t(out, (int)n, "bgmName:missingEntries", "name", title, NULL);
  }
}

void bgmbar_text(const char* track, char* out, size_t n) {
  char head[48], name[BGMBAR_TEXT_BYTES];
  i18n_t(head, sizeof head, "bgmName:music", NULL);
  bgmbar_track_name(track, name, sizeof name);
  snprintf(out, n, "%s%s", head, name);
}

/* the text, wrapped, and the bar's size (setBgmToBgmBar) */
static void measure(void) {
  char text[BGMBAR_TEXT_BYTES];
  bgmbar_text(B.track, text, sizeof text);
  mui_wrap(FONT, text, WRAP_W, B.wrapped, sizeof B.wrapped);
  B.w = (float)mui_text_width(FONT, B.wrapped) + PAD_W;
  B.h = mui_text_height(FONT, B.wrapped) + PAD_H;
  if (B.w > MAX_W) B.w = MAX_W;
  if (B.h > MAX_H) B.h = MAX_H;
}

/* the track the music player has now, when there is one and it is not the one the bar names */
static void look(void) {
  const char* cur = bgm_current();
  if (!cur || !cur[0] || !strcmp(cur, B.track)) return;
  snprintf(B.track, sizeof B.track, "%s", cur);
  measure();
}

/* ---------------------------------------------------------------- the slide */

void bgmbar_reset(void) { memset(&B, 0, sizeof B); }

float bgmbar_slide(void) { return B.s; }

bool bgmbar_active(void) { return B.s > 0.0f; }

void bgmbar_show(bool visible) {
  look();
  if (!B.track[0]) return;   /* toggleBgmBar: no text, no bar */
  if (visible) measure();    /* the language may have changed since the track began */
  B.from = B.s;
  B.to = visible ? 1.0f : 0.0f;
  B.t = 0.0f;
}

void bgmbar_update(float dt) {
  look();
  B.t += dt;
  if (B.t >= SLIDE_MS) {   /* done (or none under way: from, to and s are the same then) */
    B.s = B.to;
    return;
  }
  const float u = B.t / SLIDE_MS;
  B.s = B.from + (B.to - B.from) * (-(cosf(3.14159265f * u) - 1.0f) / 2.0f);   /* Sine.easeInOut */
}

void bgmbar_draw(void) {
  if (!bgmbar_active() || !ui_space(UI_FIELD)) return;
  mui_set_origin(RR_TOP, 40, 30);   /* the field canvas centred on the 400 x 240 screen, as the achievement bar's */
  /* the bar slides its own width and the 5 px of its overhang out of sight */
  const float x = SHOWN_X - (B.w + 5.0f) * (1.0f - B.s), y = SHOWN_Y;
  const rr_frame* f = mui_frame("ui/bgm_bar", NULL);
  if (f)
    mui_nineslice(f, ART_W, ART_H, x, y, B.w, B.h, B_LEFT, B_RIGHT, B_TOP, B_BOTTOM);
  else
    mui_window(x, y, B.w, B.h);
  mui_text_c(FONT, x + TEXT_INSET, y + TEXT_INSET, B.wrapped, mui_style_color(FONT, false), mui_style_color(FONT, true));
}

/* bgm_bar_test: the "Music: <track>" bar (source/bgm_bar.c), upstream's BgmBar (src/ui/containers/bgm-bar.ts), over a fake locale, music player, UI
 * space and drawing layer (the fakes record what is drawn where; a character is 6 px wide, a line 15 px tall unless a check says otherwise).
 *
 *   make bgm_bar_test && build/bgm_bar_test
 *
 * Checks: the C versions of upstream's toCamelCase / toTitleCase give what upstream's own functions gave for every track name the app can play and
 * for the edge cases (tests/fixtures/bgm-bar-reference.txt, made by tools/bgm-bar-reference.mjs from the pinned strings.ts and locale); the bar's text is
 * "bgmName:music" and the locale's name for the track, or "bgmName:missingEntries" with the track in Title Case when the locale has none, for every
 * one of those names; with no track played the bar never shows; the slide takes 500 ms (Sine.easeInOut) each way from where the bar is, a
 * reversal starts from there, the bar is away at rest; the bar names the track the music player has now, and keeps the last one when the music stops;
 * what is drawn: only on the top screen and only off rest, the art `ui/bgm_bar` (118 x 31, borders 0 / 0 / 10 / 10) at the corner (-45, -5) of the
 * field canvas when in, its own width and the overhang further left when away, the text 10 px in, wrapped at 920 / 6 px, in the BGM_BAR style
 * and upstream's colours; the size is the text's plus 23 by plus 20 and at most 230 by 100; the plain window when the art is missing; the text
 * is measured when the track changes and when the bar is shown, not on every frame. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bgm.h"
#include "bgm_bar.h"
#include "i18n.h"
#include "mui.h"
#include "ui.h"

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

/* ------------------------------------------------------------------ the reference table */
#define REF_MAX 256
typedef struct {
  char in[96], camel[96], title[160], locale[160];
} ref_row;
static ref_row REF[REF_MAX];
static int n_ref;

static void load_reference(const char* path) {
  FILE* f = fopen(path, "r");
  if (!f) {
    printf("cannot open %s\n", path);
    exit(2);
  }
  char line[1024];
  while (fgets(line, sizeof line, f) && n_ref < REF_MAX) {
    if (line[0] == '#') continue;
    line[strcspn(line, "\r\n")] = 0;
    char* col[4];
    char* p = line;
    for (int i = 0; i < 4; i++) {
      col[i] = p;
      char* t = strchr(p, '\t');
      if (t) {
        *t = 0;
        p = t + 1;
      } else {
        p = p + strlen(p);
      }
    }
    ref_row* r = &REF[n_ref++];
    snprintf(r->in, sizeof r->in, "%s", col[0]);
    snprintf(r->camel, sizeof r->camel, "%s", col[1]);
    snprintf(r->title, sizeof r->title, "%s", col[2]);
    snprintf(r->locale, sizeof r->locale, "%s", col[3]);
  }
  fclose(f);
}

/* ------------------------------------------------------------------ fakes */

/* the locale: bgmName:<camel> has the reference's English text where it has one */
static char g_music[24] = "Music: ";
bool i18n_exists(const char* key) {
  if (strncmp(key, "bgmName:", 8)) return false;
  if (!strcmp(key + 8, "music") || !strcmp(key + 8, "missingEntries")) return true;
  for (int i = 0; i < n_ref; i++)
    if (!strcmp(REF[i].camel, key + 8) && strcmp(REF[i].locale, "-")) return true;
  return false;
}
const char* i18n_t(char* out, int n, const char* key, ...) {
  const char* tpl = key;
  if (!strcmp(key, "bgmName:music")) tpl = g_music;
  else if (!strcmp(key, "bgmName:missingEntries")) tpl = "{{name}}";
  else if (!strncmp(key, "bgmName:", 8)) {
    for (int i = 0; i < n_ref; i++)
      if (!strcmp(REF[i].camel, key + 8) && strcmp(REF[i].locale, "-")) {
        tpl = REF[i].locale;
        break;
      }
  }
  const char* name = "";
  va_list ap;
  va_start(ap, key);
  for (const char* k = va_arg(ap, const char*); k; k = va_arg(ap, const char*)) {
    const char* v = va_arg(ap, const char*);
    if (!strcmp(k, "name")) name = v;
  }
  va_end(ap);
  char tmp[512];
  const char* hole = strstr(tpl, "{{name}}");
  if (hole) snprintf(tmp, sizeof tmp, "%.*s%s%s", (int)(hole - tpl), tpl, name, hole + 8);
  else snprintf(tmp, sizeof tmp, "%s", tpl);
  snprintf(out, (size_t)n, "%s", tmp);
  return out;
}

/* the music player */
static char g_track[96];
const char* bgm_current(void) { return g_track; }

/* the UI space: the top screen or the bottom one */
static bool g_top = true;
bool ui_space(ui_space_id sp) {
  (void)sp;
  return g_top;
}

/* the text layer: a character is g_char_w px wide, a line g_line_h px tall; mui_wrap breaks at spaces so that no line is wider than the width */
static float g_char_w = 6.0f, g_line_h = 15.0f;
static int n_wrap, n_width, n_height;
static float g_wrap_width;
static int g_wrap_style;
int mui_wrap(mui_style s, const char* in, float width, char* out, size_t n) {
  n_wrap++;
  g_wrap_width = width;
  g_wrap_style = (int)s;
  const int per_line = (int)(width / g_char_w);
  size_t o = 0;
  int line_len = 0, lines = 1;
  char word[256];
  for (const char* p = in; *p;) {
    size_t w = 0;
    while (*p && *p != ' ' && w + 1 < sizeof word) word[w++] = *p++;
    word[w] = 0;
    const bool had_space = *p == ' ';
    if (had_space) p++;
    if (line_len > 0 && line_len + 1 + (int)w > per_line) {
      if (o + 1 < n) out[o++] = '\n';
      line_len = 0;
      lines++;
    } else if (line_len > 0) {
      if (o + 1 < n) out[o++] = ' ';
      line_len++;
    }
    for (size_t i = 0; i < w && o + 1 < n; i++) out[o++] = word[i];
    line_len += (int)w;
  }
  out[o] = 0;
  return lines;
}
static int widest(const char* s) {
  int best = 0, cur = 0;
  for (; *s; s++) {
    if (*s == '\n') cur = 0;
    else if (++cur > best) best = cur;
  }
  return best;
}
static int count_lines(const char* s) {
  int n = 1;
  for (; *s; s++) n += *s == '\n';
  return n;
}
int mui_text_width(mui_style s, const char* utf8) {
  (void)s;
  n_width++;
  return (int)((float)widest(utf8) * g_char_w);
}
float mui_text_height(mui_style s, const char* utf8) {
  (void)s;
  n_height++;
  return (float)count_lines(utf8) * g_line_h;
}
rr_color mui_style_color(mui_style s, bool shadow) {
  (void)s;
  return shadow ? MUI_RGB(0x6b5a73) : MUI_RGB(0xf8f8f8);
}

/* the drawing */
static rr_frame g_frame;
static bool g_have_art = true;
static int n_frame, n_origin, n_nine, n_window, n_text;
static char g_frame_key[64];
static int g_origin_screen, g_origin_x, g_origin_y;
static struct {
  float art_w, art_h, x, y, w, h, l, r, t, b;
} g_nine;
static struct {
  float x, y, w, h;
} g_win;
static struct {
  int style;
  float x, y;
  char text[512];
  rr_color c, shadow;
} g_txt;
const rr_frame* mui_frame(const char* key, const char* frame) {
  (void)frame;
  n_frame++;
  snprintf(g_frame_key, sizeof g_frame_key, "%s", key);
  return g_have_art ? &g_frame : NULL;
}
void mui_set_origin(rr_screen s, int px, int py) {
  n_origin++;
  g_origin_screen = (int)s;
  g_origin_x = px;
  g_origin_y = py;
}
void mui_nineslice(const rr_frame* f, float art_w, float art_h, float x, float y, float w, float h, float left, float right, float top, float bottom) {
  (void)f;
  n_nine++;
  g_nine.art_w = art_w, g_nine.art_h = art_h, g_nine.x = x, g_nine.y = y, g_nine.w = w, g_nine.h = h;
  g_nine.l = left, g_nine.r = right, g_nine.t = top, g_nine.b = bottom;
}
void mui_window(float x, float y, float w, float h) {
  n_window++;
  g_win.x = x, g_win.y = y, g_win.w = w, g_win.h = h;
}
int mui_text_c(mui_style s, float x, float y, const char* utf8, rr_color c, rr_color shadow) {
  n_text++;
  g_txt.style = (int)s;
  g_txt.x = x;
  g_txt.y = y;
  snprintf(g_txt.text, sizeof g_txt.text, "%s", utf8);
  g_txt.c = c;
  g_txt.shadow = shadow;
  return 0;
}

static void clear_draws(void) { n_frame = n_origin = n_nine = n_window = n_text = 0; }
static void play(const char* track) { snprintf(g_track, sizeof g_track, "%s", track); }
static float ease(float u) { return -(cosf(3.14159265f * u) - 1.0f) / 2.0f; }
static bool near(float a, float b) { return fabsf(a - b) < 0.0005f; }

int main(int argc, char** argv) {
  load_reference(argc > 1 ? argv[1] : "fixtures/bgm-bar-reference.txt");
  CHECK(n_ref >= 150, "the reference has %d rows", n_ref);

  /* ---- upstream's own string functions, and the text of every track */
  char out[512], text[512], want[512];
  int named = 0;
  for (int i = 0; i < n_ref; i++) {
    const ref_row* r = &REF[i];
    bgmbar_camel(r->in, out, sizeof out);
    CHECK(!strcmp(out, r->camel), "camel(\"%s\") = \"%s\", upstream \"%s\"", r->in, out, r->camel);
    bgmbar_title(r->in, out, sizeof out);
    CHECK(!strcmp(out, r->title), "title(\"%s\") = \"%s\", upstream \"%s\"", r->in, out, r->title);
    bgmbar_track_name(r->in, out, sizeof out);
    snprintf(want, sizeof want, "%s", strcmp(r->locale, "-") ? r->locale : r->title);
    CHECK(!strcmp(out, want), "name of \"%s\" = \"%s\", wanted \"%s\"", r->in, out, want);
    bgmbar_text(r->in, text, sizeof text);
    snprintf(want, sizeof want, "Music: %s", strcmp(r->locale, "-") ? r->locale : r->title);
    CHECK(!strcmp(text, want), "text of \"%s\" = \"%s\", wanted \"%s\"", r->in, text, want);
    named += strcmp(r->locale, "-") != 0;
  }
  CHECK(named >= 90 && named < n_ref - 10, "%d of %d have a name in the locale", named, n_ref);
  /* a few by hand, from the locale file */
  bgmbar_text("battle_wild", text, sizeof text);
  CHECK(!strcmp(text, "Music: BW Wild Battle"), "battle_wild: %s", text);
  bgmbar_text("bw/victory_trainer", text, sizeof text);
  CHECK(!strcmp(text, "Music: Bw/victory Trainer"), "a track the locale lacks: %s", text);
  bgmbar_text("custom/dio", text, sizeof text);
  CHECK(!strcmp(text, "Music: Custom/dio"), "a project track: %s", text);
  bgmbar_camel(NULL, out, sizeof out);
  CHECK(out[0] == 0, "camel of NULL");
  bgmbar_camel("battle_wild", out, 7);   /* a short buffer is cut, not overrun */
  CHECK(!strcmp(out, "battle"), "short buffer: %s", out);
  bgmbar_title("battle_wild", out, 9);
  CHECK(!strcmp(out, "Battle W"), "short buffer: %s", out);

  /* ---- no track ever played: the bar never shows */
  bgmbar_reset();
  g_track[0] = 0;
  CHECK(!bgmbar_active() && bgmbar_slide() == 0.0f, "starts away");
  bgmbar_show(true);
  bgmbar_update(250);
  bgmbar_update(250);
  CHECK(!bgmbar_active() && bgmbar_slide() == 0.0f, "shown with no track");
  clear_draws();
  bgmbar_draw();
  CHECK(n_nine == 0 && n_window == 0 && n_text == 0, "drawn with no track");

  /* ---- the slide in: 500 ms of Sine.easeInOut */
  play("battle_wild");
  bgmbar_update(0);
  bgmbar_show(true);
  CHECK(bgmbar_slide() == 0.0f, "the slide starts at 0");
  float t = 0;
  const float steps[] = {50, 100, 100, 100, 100, 50};   /* 50 150 250 350 450 500 */
  for (int i = 0; i < 6; i++) {
    bgmbar_update(steps[i]);
    t += steps[i];
    CHECK(near(bgmbar_slide(), ease(t / 500.0f)), "at %g ms: %g, wanted %g", t, bgmbar_slide(), ease(t / 500.0f));
  }
  CHECK(bgmbar_slide() == 1.0f && bgmbar_active(), "in place");
  bgmbar_update(10000);
  CHECK(bgmbar_slide() == 1.0f, "stays in place");
  CHECK(near(ease(0.5f), 0.5f) && ease(0.25f) < 0.25f && ease(0.75f) > 0.75f, "the curve eases in and out");

  /* ---- and out */
  bgmbar_show(false);
  bgmbar_update(250);
  CHECK(near(bgmbar_slide(), 0.5f), "out at 250 ms: %g", bgmbar_slide());
  bgmbar_update(249);
  CHECK(bgmbar_slide() > 0.0f && bgmbar_active(), "almost out: %g", bgmbar_slide());
  bgmbar_update(1);
  CHECK(bgmbar_slide() == 0.0f && !bgmbar_active(), "out");
  bgmbar_update(2000);
  CHECK(bgmbar_slide() == 0.0f, "stays out");

  /* ---- a reversal starts from where the bar is and takes the full 500 ms */
  bgmbar_show(true);
  bgmbar_update(150);
  const float at = bgmbar_slide();
  CHECK(near(at, ease(0.3f)), "a third in: %g", at);
  bgmbar_show(false);
  bgmbar_update(250);
  CHECK(near(bgmbar_slide(), at - at * 0.5f), "back, halfway: %g, wanted %g", bgmbar_slide(), at * 0.5f);
  bgmbar_update(250);
  CHECK(bgmbar_slide() == 0.0f, "back out");
  bgmbar_show(true);
  bgmbar_update(100);
  bgmbar_show(true);   /* asking again restarts the slide from here */
  bgmbar_update(500);
  CHECK(bgmbar_slide() == 1.0f, "in again");

  /* ---- the track: the one the player has, kept when the music stops, changed when another starts */
  bgmbar_reset();
  play("battle_wild");
  bgmbar_update(0);
  bgmbar_show(true);
  bgmbar_update(500);
  clear_draws();
  bgmbar_draw();
  CHECK(n_text == 1 && !strcmp(g_txt.text, "Music: BW Wild Battle"), "the track: %s", g_txt.text);
  g_track[0] = 0;   /* the music stops */
  bgmbar_update(16);
  clear_draws();
  bgmbar_draw();
  CHECK(n_text == 1 && !strcmp(g_txt.text, "Music: BW Wild Battle"), "kept when the music stops: %s", g_txt.text);
  play("menu");
  bgmbar_update(16);
  clear_draws();
  bgmbar_draw();
  CHECK(n_text == 1 && !strncmp(g_txt.text, "Music: PMD EoS Welcome", 22), "another track: %s", g_txt.text);
  /* a track that starts while the bar is away is named when the bar is shown */
  bgmbar_reset();
  play("battle_wild");
  bgmbar_show(true);   /* no update in between */
  bgmbar_update(500);
  CHECK(bgmbar_slide() == 1.0f, "a track not yet looked at is looked at when shown");

  /* ---- what is drawn: one line of text */
  bgmbar_reset();
  g_char_w = 6.0f;
  g_line_h = 15.0f;
  play("battle_wild");   /* "Music: BW Wild Battle": 21 characters */
  bgmbar_update(0);
  bgmbar_show(true);
  bgmbar_update(500);
  clear_draws();
  bgmbar_draw();
  CHECK(n_origin == 1 && g_origin_screen == RR_TOP && g_origin_x == 40 && g_origin_y == 30, "origin %d %d,%d", g_origin_screen, g_origin_x, g_origin_y);
  CHECK(n_frame == 1 && !strcmp(g_frame_key, "ui/bgm_bar") && n_nine == 1 && n_window == 0, "art %s", g_frame_key);
  CHECK(g_nine.art_w == 118 && g_nine.art_h == 31 && g_nine.l == 0 && g_nine.r == 0 && g_nine.t == 10 && g_nine.b == 10, "art %g x %g, borders %g %g %g %g", g_nine.art_w, g_nine.art_h, g_nine.l, g_nine.r, g_nine.t, g_nine.b);
  CHECK(g_nine.x == -45 && g_nine.y == -5 && g_nine.w == 21 * 6 + 23 && g_nine.h == 15 + 20, "in place at %g,%g %g x %g", g_nine.x, g_nine.y, g_nine.w, g_nine.h);
  CHECK(n_text == 1 && g_txt.style == TS_BGM_BAR && g_txt.x == -35 && g_txt.y == 5 && !strcmp(g_txt.text, "Music: BW Wild Battle"), "text at %g,%g %s", g_txt.x, g_txt.y, g_txt.text);
  CHECK(g_txt.c == MUI_RGB(0xf8f8f8) && g_txt.shadow == MUI_RGB(0x6b5a73), "colours %08x %08x", (unsigned)g_txt.c, (unsigned)g_txt.shadow);
  CHECK(g_wrap_style == TS_BGM_BAR && near(g_wrap_width, 920.0f / 6.0f), "wrapped at %g in style %d", g_wrap_width, g_wrap_style);
  /* halfway in: the bar is its own width plus the overhang to the left, less the slide */
  bgmbar_show(false);
  bgmbar_update(250);
  clear_draws();
  bgmbar_draw();
  CHECK(near(g_nine.x, -45.0f - (21 * 6 + 23 + 5) * 0.5f) && g_nine.y == -5 && near(g_txt.x, g_nine.x + 10) && near(g_txt.y, 5), "halfway: %g,%g text %g,%g", g_nine.x, g_nine.y, g_txt.x, g_txt.y);
  bgmbar_update(250);
  clear_draws();
  bgmbar_draw();
  CHECK(n_nine == 0 && n_window == 0 && n_text == 0 && n_origin == 0, "nothing at rest");
  /* just before the end, the whole bar is left of the top screen's edge (field x -40) */
  bgmbar_show(true);
  bgmbar_update(1);
  clear_draws();
  bgmbar_draw();
  CHECK(n_nine == 1 && g_nine.x + g_nine.w < -40.0f, "away: right edge at %g", g_nine.x + g_nine.w);

  /* ---- a long name wraps at 920 / 6 px and makes the bar taller */
  bgmbar_reset();
  play("battle_legendary_dusk_dawn");   /* "Music: USUM Dusk Mane & Dawn Wings Necrozma Battle" */
  bgmbar_update(0);
  bgmbar_show(true);
  bgmbar_update(500);
  clear_draws();
  bgmbar_draw();
  CHECK(n_text == 1 && !strcmp(g_txt.text, "Music: USUM Dusk Mane &\nDawn Wings Necrozma\nBattle"), "wrapped: %s", g_txt.text);
  CHECK(g_nine.w == 23 * 6 + 23 && g_nine.h == 3 * 15 + 20, "long: %g x %g", g_nine.w, g_nine.h);

  /* ---- at most 230 x 100 */
  bgmbar_reset();
  g_char_w = 7.0f;   /* 21 characters a line: three lines of 90 px */
  g_line_h = 90.0f;
  play("battle_legendary_dusk_dawn");
  bgmbar_update(0);
  bgmbar_show(true);
  bgmbar_update(500);
  clear_draws();
  bgmbar_draw();
  CHECK(g_nine.h == 100, "tall: %g", g_nine.h);
  g_char_w = 12.0f;   /* 12 characters a line: "Music: USUM" is the widest line, 132 + 23 */
  g_line_h = 15.0f;
  bgmbar_reset();
  play("battle_alola_champion");   /* "Music: USUM Alola Champion Battle" */
  bgmbar_update(0);
  bgmbar_show(true);
  bgmbar_update(500);
  clear_draws();
  bgmbar_draw();
  CHECK(g_nine.w == 11 * 12 + 23, "wide: %g", g_nine.w);
  g_char_w = 30.0f;   /* 5 characters a line, and "Champion" alone on one is 240 px */
  bgmbar_reset();
  play("battle_alola_champion");
  bgmbar_update(0);
  bgmbar_show(true);
  bgmbar_update(500);
  clear_draws();
  bgmbar_draw();
  CHECK(g_nine.w == 230, "wide, capped: %g", g_nine.w);
  g_char_w = 6.0f;
  g_line_h = 15.0f;

  /* ---- the plain window when the art is not there */
  bgmbar_reset();
  g_have_art = false;
  play("battle_wild");
  bgmbar_update(0);
  bgmbar_show(true);
  bgmbar_update(500);
  clear_draws();
  bgmbar_draw();
  CHECK(n_nine == 0 && n_window == 1 && g_win.x == -45 && g_win.y == -5 && g_win.w == 21 * 6 + 23 && g_win.h == 35 && n_text == 1, "no art: %d %g,%g", n_window, g_win.x, g_win.y);
  g_have_art = true;

  /* ---- the bottom screen has none */
  clear_draws();
  g_top = false;
  bgmbar_draw();
  CHECK(n_nine == 0 && n_window == 0 && n_text == 0 && n_origin == 0, "drawn on the bottom screen");
  g_top = true;

  /* ---- measured when the track changes and when shown, not each frame */
  bgmbar_reset();
  play("battle_wild");
  n_wrap = n_width = n_height = 0;
  for (int i = 0; i < 20; i++) bgmbar_update(16);
  CHECK(n_wrap == 1 && n_width == 1 && n_height == 1, "20 frames: %d %d %d measures", n_wrap, n_width, n_height);
  bgmbar_show(true);
  CHECK(n_wrap == 2, "shown: %d", n_wrap);
  for (int i = 0; i < 40; i++) bgmbar_update(16);
  clear_draws();
  for (int i = 0; i < 10; i++) bgmbar_draw();
  CHECK(n_wrap == 2, "drawing does not measure: %d", n_wrap);
  bgmbar_show(false);
  CHECK(n_wrap == 2, "closing does not measure: %d", n_wrap);
  play("menu");
  bgmbar_update(16);
  CHECK(n_wrap == 3, "a new track: %d", n_wrap);
  /* the language changed while the bar was away: shown again, it has the new words */
  bgmbar_update(1000);
  snprintf(g_music, sizeof g_music, "Musica: ");
  bgmbar_show(true);
  bgmbar_update(500);
  clear_draws();
  bgmbar_draw();
  CHECK(!strncmp(g_txt.text, "Musica: ", 8), "new language: %s", g_txt.text);
  snprintf(g_music, sizeof g_music, "Music: ");

  /* ---- reset puts everything away */
  bgmbar_reset();
  CHECK(!bgmbar_active() && bgmbar_slide() == 0.0f, "reset");
  bgmbar_show(true);   /* the track is forgotten: the player still has one, so it is looked at again */
  bgmbar_update(500);
  CHECK(bgmbar_slide() == 1.0f, "after a reset the player's track is found again");

  printf("bgm_bar_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}

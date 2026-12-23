/* img_retry_test: the image cache of source/ui_widgets.c (img_get) does not remember a failed load for good. A load can fail for lack of
 * texture memory, which is not the pack lacking the key: the key is asked for again once something was freed (img_drop / img_drop_prefix) or after
 * enough lookups, backing off for a key that keeps failing; a key the pack does not hold costs only that. A full table gives up an entry that holds no
 * image rather than refuse every new key. Over fake loads that fail on demand.
 *
 *   make img_retry_test && build/img_retry_test */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui_widgets.h"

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

static int g_loads, g_frees, g_fail_left;  /* loads asked for; atlases freed; how many more loads fail */
static char g_absent[96];                  /* a key the "pack" does not hold: always NULL */
static int g_dummy;
rr_atlas* rr_atlas_load_key(const char* key) {
  g_loads++;
  if (!strcmp(key, g_absent)) return NULL;
  if (g_fail_left > 0 && !strncmp(key, "flaky", 5)) { g_fail_left--; return NULL; }
  if (!strncmp(key, "bad", 3)) return NULL;
  return (rr_atlas*)&g_dummy;
}
void rr_atlas_free(rr_atlas* a) { (void)a; g_frees++; }
const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, RR_RGBA(255, 255, 255, 255)};
const rr_frame* rr_atlas_find(const rr_atlas* a, const char* name) { (void)a, (void)name; return NULL; }
const rr_frame* rr_atlas_frame(const rr_atlas* a, int i) { (void)a, (void)i; return NULL; }
int rr_atlas_count(const rr_atlas* a) { (void)a; return 0; }
int rr_atlas_pages(const rr_atlas* a) { (void)a; return 0; }
rr_tex* rr_atlas_page(const rr_atlas* a, int i) { (void)a, (void)i; return NULL; }
size_t rr_tex_bytes(const rr_tex* t) { (void)t; return 0; }
void rr_draw(const rr_frame* f, float x, float y, const rr_draw_opts* o) { (void)f, (void)x, (void)y, (void)o; }
void rr_rect(float x, float y, float w, float h, rr_color c) { (void)x, (void)y, (void)w, (void)h, (void)c; }
void rr_nineslice(const rr_frame* f, float x, float y, float w, float h, int border) { (void)f, (void)x, (void)y, (void)w, (void)h, (void)border; }

text_opts text_defaults(void) {
  text_opts o;
  memset(&o, 0, sizeof o);
  o.chars = -1;
  return o;
}
int text_utf8_len(const char* s) {
  int n = 0;
  for (; *s; s++) n += ((unsigned char)*s & 0xC0) != 0x80;
  return n;
}
float text_width(text_style st, const char* s, const text_opts* o) { (void)st, (void)o; return 6.0f * (float)text_utf8_len(s); }
float text_line_width(text_style st, int font_px, const char* s, int nbytes) { (void)st, (void)font_px; return 6.0f * (float)(nbytes < 0 ? text_utf8_len(s) : nbytes); }
static char g_drawn[512];
float text_draw(text_style st, float x, float y, const char* s, const text_opts* o) {
  (void)st, (void)x, (void)y;
  /* the first o->chars characters of s */
  int n = o->chars < 0 ? text_utf8_len(s) : o->chars, bytes = 0;
  for (; s[bytes] && n > 0; bytes++)
    if (((unsigned char)s[bytes + 1] & 0xC0) != 0x80) n--;
  snprintf(g_drawn, sizeof g_drawn, "%.*s", bytes, s);
  return 0;
}
void text_wrap(text_style st, const char* s, const text_opts* o, char* out, int n) { (void)st, (void)o; snprintf(out, (size_t)n, "%s", s); }
const char* i18n_t(char* out, int n, const char* key, ...) { snprintf(out, (size_t)n, "[%s]", key); return out; }

static char g_sounds[8][24];
static int n_sounds, n_selects;
void ui_play_sound(const char* key) { if (n_sounds < 8) snprintf(g_sounds[n_sounds++], 24, "%s", key); }
void ui_play_select(void) { n_selects++; }
void ui_play_error(void) {}
void ui_push(ui_screen* s) { (void)s; }
void ui_pop(void) {}
bool ui_input_repeating(void) { return false; }
bool ui_input_below(ui_button b) { (void)b; return false; }
bool ui_space(ui_space_id sp) { (void)sp; return true; }


int main(void) {
  rr_atlas* a;
  /* a load that failed is asked for again after something was freed */
  g_fail_left = 1;
  CHECK(img_get("flaky/a") == NULL && g_loads == 1, "first load fails (%d loads)", g_loads);
  for (int i = 0; i < 20; i++) img_get("flaky/a");
  CHECK(g_loads == 1, "not asked again on every lookup (%d loads after 20 lookups)", g_loads);
  CHECK(img_get("other/x") != NULL, "an unrelated key loads");
  img_drop("other/x");  /* room was freed */
  a = img_get("flaky/a");
  CHECK(a != NULL, "asked again after a drop, and it loads now");
  int loads = g_loads;
  for (int i = 0; i < 50; i++) CHECK(img_get("flaky/a") == a, "stays cached");
  CHECK(g_loads == loads, "a loaded image is not loaded again (%d)", g_loads - loads);

  /* without a drop: after enough lookups, doubling for a key that keeps failing */
  g_fail_left = 3;
  loads = g_loads;
  CHECK(img_get("flaky/b") == NULL && g_loads == loads + 1, "flaky/b fails");
  int tried = 0, at[4] = {0};
  for (int i = 1; i <= 400 && tried < 3; i++) {
    int before = g_loads;
    a = img_get("flaky/b");
    if (g_loads != before) at[tried++] = i;
    if (a) break;
  }
  CHECK(at[0] == 30, "retried after 30 lookups (%d)", at[0]);
  CHECK(at[1] - at[0] == 60, "then after 60 more (%d)", at[1] - at[0]);
  CHECK(a != NULL, "and the third retry loads it");

  /* a key the pack does not hold: tried again rarely, never loaded, never an error */
  snprintf(g_absent, sizeof g_absent, "nothere");
  loads = g_loads;
  for (int i = 0; i < 100; i++) CHECK(img_get("nothere") == NULL, "absent stays NULL");
  CHECK(g_loads - loads >= 1 && g_loads - loads <= 4, "absent key tried %d times in 100 lookups", g_loads - loads);

  /* a full table gives up an entry with no image instead of refusing */
  for (int i = 0; i < 400; i++) {
    char k[32];
    snprintf(k, sizeof k, "bad/%d", i);
    img_get(k);
  }
  CHECK(img_get("good/new") != NULL, "a new key loads although 400 failed keys were asked for");
  CHECK(img_get("good/new") != NULL, "and stays");

  printf("img_retry_test: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}

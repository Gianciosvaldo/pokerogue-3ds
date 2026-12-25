/* The real source/ui_text.c over a fake rr: the shadow each text goes to the screen with. make text_tone_test && build/text_tone_test */
#include <stdio.h>

#include "ui_text.h"

static rr_color g_col, g_shadow;
static int g_font, g_fails, g_checks;

rr_font* rr_font_load_key(const char* key) { (void)key; return (rr_font*)&g_font; }
int rr_text_width(rr_font* f, const char* s) { (void)f; (void)s; return 6; }
int rr_font_ascent(const rr_font* f) { (void)f; return 10; }
int rr_text(rr_font* f, float x, float y, const char* s, rr_color c, rr_color shadow) {
  (void)f; (void)x; (void)y; (void)s;
  g_col = c, g_shadow = shadow;
  return 6;
}

#define RGB(h) ((rr_color)(((uint32_t)(h) << 8) | 0xFF))

static void shows(text_style st, rr_color color, rr_color shadow, uint32_t want, const char* what) {
  text_opts o = text_defaults();
  o.color = color;
  o.shadow = shadow;
  g_col = g_shadow = 1;
  text_draw(st, 0, 0, "x", &o);
  g_checks++;
  if (g_shadow != (want ? RGB(want) : 0)) {
    g_fails++;
    printf("FAIL %s: shadow %08x, want %06x\n", what, (unsigned)g_shadow, (unsigned)want);
  }
}

int main(void) {
  shows(TS_WINDOW, 0, 0, 0x6b5a73, "the style's own white keeps purple");
  shows(TS_WINDOW, RGB(0xf8f8f8), 0, 0x6b5a73, "white given as a colour keeps purple");
  shows(TS_WINDOW, RGB(0xffffff), 0, 0x6b5a73, "full white keeps purple");
  shows(TS_WINDOW, RGB(0xe8e8a8), 0, 0xa0a060, "gold takes upstream's gold");
  shows(TS_WINDOW, RGB(0xf89890), 0, 0x984038, "pink");
  shows(TS_WINDOW, RGB(0x40c8f8), 0, 0x006090, "blue");
  shows(TS_WINDOW, RGB(0x78c850), 0, 0x306850, "green");
  shows(TS_WINDOW, RGB(0xa0a0a0), 0, 0x636363, "grey");
  shows(TS_WINDOW, RGB(0xf8b050), 0, 0xc07800, "orange");
  shows(TS_WINDOW, RGB(0x808080), 0, 0x505050, "another colour is darkened");
  shows(TS_WINDOW, RGB(0xf85858), 0, 0x9b3737, "another red");
  shows(TS_WINDOW, RGB(0xe8e8a8), RGB(0x123456), 0x123456, "a given shadow wins");
  shows(TS_SUMMARY, RGB(0xe8e8a8), 0, 0x636363, "a style without purple keeps its own shadow");
  /* a faded colour's shadow is as faded */
  text_opts o = text_defaults();
  o.color = 0xa0a0a080u;
  text_draw(TS_WINDOW, 0, 0, "x", &o);
  g_checks++;
  if (g_shadow != 0x63636380u) g_fails++, printf("FAIL faded: %08x\n", (unsigned)g_shadow);
  o = text_defaults();
  o.color = RGB(0xe8e8a8);
  o.no_shadow = true;
  text_draw(TS_WINDOW, 0, 0, "x", &o);
  g_checks++;
  if (g_shadow != 0) g_fails++, printf("FAIL no_shadow: %08x\n", (unsigned)g_shadow);
  printf("text_tone_test: %d checks, %d failed\n", g_checks, g_fails);
  return g_fails != 0;
}

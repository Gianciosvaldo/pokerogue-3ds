/* fusion_design_test: the design a fusion's Infinite Fusion picture is drawn with (source/fusion_design.c) and its picker (source/fusion_design_screen.c),
 * over the real pack reader (menus/ifpak.c) and the pack of made-up pictures in fixtures/ifpak.txt (pair 1/1 has three designs: the main art, "a", "c").
 *
 *   make fusion_design_test && build/fusion_design_test fixtures/ifpak.txt
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fusion_design.h"
#include "fusion_design_screen.h"
#include "i18n.h"
#include "ifpak.h"
#include "save.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

static int checks, failed;
#define CHECK(cond) do { checks++; if (!(cond)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

int LZ4_decompress_safe(const char* s, char* d, int n, int cap) { (void)s, (void)d, (void)n; return cap; } /* the pictures' pixels are ifpak_test's */

/* ---- the card and the setting */
static char g_file[FDES_MAX * 12 + 64];
static size_t g_len;
static bool g_present, g_fail, g_setting = true;
static int n_writes;
save_result save_read(const char* name, char** out, size_t* len, bool* b) {
  (void)b;
  CHECK(!strcmp(name, "designs"));
  if (!g_present) return SAVE_NOT_FOUND;
  *out = malloc(g_len + 1);
  memcpy(*out, g_file, g_len);
  *len = g_len;
  return SAVE_OK;
}
save_result save_write(const char* name, const void* d, size_t len) {
  CHECK(!strcmp(name, "designs") && len <= sizeof g_file);
  n_writes++;
  if (g_fail) return SAVE_IO_ERROR;
  memcpy(g_file, d, len);
  g_len = len;
  g_present = true;
  return SAVE_OK;
}
/* species 1: form 1 Mega X, 2 Mega Y, 3 G-Max, 4 Primal, 5 another one; the others' form 1 is an ordinary one */
const char* menu_form_key(uint16_t species, int form) {
  static const char* const k[] = {"", "mega-x", "mega-y", "gigantamax-single", "primal", "sunny"};
  return !form ? "" : species == 1 ? k[form] : "alola";
}
bool gset_fusion_sprites(void) { return g_setting; }

/* ---- the screen's surroundings */
static ui_screen* g_top;
static int g_loaded = -1, n_live, n_errors, n_field, g_field_live;
void ui_push(ui_screen* s) { g_top = s; }
void ui_pop(void) { g_top = NULL; }
void ui_play_select(void) {}
void ui_play_error(void) { n_errors++; }
bool ui_space(ui_space_id sp) { (void)sp; return true; }
void rr_rect(float x, float y, float w, float h, rr_color c) { (void)x, (void)y, (void)w, (void)h, (void)c; }
const rr_draw_opts RR_DEFAULT_OPTS = {.scale_x = 1, .scale_y = 1};
static float g_size;
void rr_draw(const rr_frame* f, float x, float y, const rr_draw_opts* o) { (void)x, (void)y; g_size = f->src_h * o->scale_y; }
void ui_window(float x, float y, float w, float h, win_variant v) { (void)v; CHECK(x >= 0 && x + w <= 320 && y >= -240 && y + h <= 0); }
text_opts text_defaults(void) { text_opts o; memset(&o, 0, sizeof o); return o; }
static char g_text[512];
float text_draw(text_style st, float x, float y, const char* s, const text_opts* o) {
  (void)st, (void)x, (void)y, (void)o;
  snprintf(g_text + strlen(g_text), sizeof g_text - strlen(g_text), "%s|", s);
  return 0;
}
float hint_x(text_style st, float x0, const char* const* t, int i) { (void)st, (void)t; return x0 + 60.0f * i; }
int hint_at(text_style st, float x0, const char* const* t, int n, float x) { (void)st, (void)t, (void)n; return x < x0 + 60 ? 0 : x < x0 + 120 ? 1 : -1; }
const char* i18n_species_name(int id) { static char b[16]; snprintf(b, sizeof b, "S%d", id); return b; }
size_t pr_fused_species_name(const char* a, const char* b, char* out, size_t cap) { return (size_t)snprintf(out, cap, "%s~%s", a, b); }
bool menu_sprite_load_design(menu_sprite* s, const menu_mon* m, int design) {
  CHECK(((m->species == 1 && (m->fusion_species == 1 || m->fusion_species == 122)) || (m->species == 122 && m->fusion_species == 1)) && !s->atlas);
  s->atlas = (rr_atlas*)&g_loaded;
  g_loaded = design;
  n_live++;
  return true;
}
static rr_frame g_frame = {.w = 96, .h = 96, .src_w = 96, .src_h = 96};
bool menu_sprite_load_own(menu_sprite* s, const menu_mon* m, bool back) {
  CHECK((m->species == 1 || m->species == 122) && m->fusion_species && !back && !s->atlas);
  s->atlas = (rr_atlas*)&g_loaded;
  g_loaded = 100 + m->form;
  n_live++;
  return true;
}
void menu_sprite_free(menu_sprite* s) { if (s->atlas) n_live--; memset(s, 0, sizeof *s); }
const rr_frame* menu_sprite_frame(const menu_sprite* s, uint32_t ms) { (void)ms; return s->atlas ? &g_frame : NULL; }
void bv_fusion_design_changed(int head, int body) { CHECK((head == 1 && (body == 1 || body == 122)) || (head == 122 && body == 1)); n_field++; g_field_live = n_live; }

static int n_done, g_changed;
static void done(bool changed, void* arg) { CHECK(arg == &n_done && !g_top); n_done++; g_changed = changed; }
static bool shows(const char* part) { g_text[0] = 0; g_top->draw(g_top, RR_BOTTOM); return strstr(g_text, part) != NULL; }
static bool press(ui_button b) { return g_top->input(g_top, b); }

static int unhex(int c) { return c >= 'a' ? c - 'a' + 10 : c - '0'; }

/* the fusion of two species in their normal form */
static const menu_mon* of(int head, int body) {
  static menu_mon m[4];
  static int i;
  i = (i + 1) % 4;
  m[i] = (menu_mon){.species = (uint16_t)head, .fusion = true, .fusion_species = (uint16_t)body};
  return &m[i];
}

int main(int argc, char** argv) {
  static char line[400000];
  FILE* f = argc > 1 ? fopen(argv[1], "r") : NULL;
  if (!f) { fputs("usage: fusion_design_test <fixture>\n", stderr); return 2; }
  const char* path = "fusion_design_test.tmp.pak";
  while (fgets(line, sizeof line, f))
    if (line[0] == 'P') {
      FILE* o = fopen(path, "wb");
      for (const char* h = line + 2; h[0] >= '0' && h[1] >= '0'; h += 2) fputc(unhex(h[0]) * 16 + unhex(h[1]), o);
      fclose(o);
    }
  fclose(f);
  CHECK(ifpak_open(path) && ifpak_designs(1, 1) == 3);

  /* who is drawn with a picture, and who has a choice */
  menu_mon m = {.species = 1, .fusion = true, .fusion_species = 1};
  CHECK(fdes_applies(&m) && fdes_has_choice(&m));
  g_setting = false; CHECK(!fdes_applies(&m) && !fdes_has_choice(&m)); g_setting = true;
  m.shiny = true; CHECK(fdes_applies(&m) && fdes_has_choice(&m) && fdes_current(&m) == 0); m.shiny = false;
  m.fusion_shiny = true; CHECK(fdes_applies(&m) && fdes_current(&m) == 0); m.fusion_shiny = false;
  m.form = 5; CHECK(!fdes_applies(&m) && !fdes_has_choice(&m)); m.form = 0;
  m.fusion_form = 5; CHECK(!fdes_applies(&m)); m.fusion_form = 0;
  for (int f = 1; f < 5; f++) {
    m.form = (uint8_t)f; CHECK(fdes_applies(&m) && fdes_has_choice(&m) && fdes_current(&m) == FDES_OWN);
    m.fusion_form = 5; CHECK(!fdes_applies(&m)); m.fusion_form = 0;
    m.form = 0; m.fusion_form = (uint8_t)f; CHECK(fdes_applies(&m) && fdes_current(&m) == FDES_OWN); m.fusion_form = 0;
  }
  m.form = 1; m.fusion_species = 122; CHECK(fdes_has_choice(&m)); /* one design and PokeRogue's sprite */
  m.shiny = true; CHECK(fdes_has_choice(&m) && fdes_current(&m) == FDES_OWN); m.form = 0; CHECK(fdes_has_choice(&m)); m.shiny = false; m.fusion_species = 1;
  m.fusion = false; CHECK(!fdes_applies(&m)); m.fusion = true;
  m.fusion_species = 122; CHECK(fdes_has_choice(&m) && fdes_current(&m) == 0); /* one design: it, or PokeRogue's sprite */
  m.fusion_species = 29; CHECK(!fdes_applies(&m));                         /* not in the pack */

  /* the main art until one is chosen; the choice is read back from the card */
  CHECK(fdes_current(of(1, 1)) == 0 && fdes_choose(of(1, 1), 0) && n_writes == 0);
  CHECK(fdes_choose(of(1, 1), 2) && n_writes == 1 && fdes_current(of(1, 1)) == 2 && fdes_current(of(1, 122)) == 0);
  CHECK(fdes_choose(of(1, 1), 2) && n_writes == 1); /* the same again: nothing written */
  CHECK(!fdes_choose(of(1, 1), 3) && !fdes_choose(of(1, 1), -2) && !fdes_choose(of(29, 1), 0) && n_writes == 1);
  fdes_reset();
  CHECK(fdes_current(of(1, 1)) == 2 && g_len == 12);
  CHECK(fdes_choose(of(1, 1), 1) && g_len == 12 && fdes_current(of(1, 1)) == 1); /* changed, not added */
  CHECK(fdes_choose(of(1, 1), 0) && g_len == 0 && fdes_current(of(1, 1)) == 0); /* the main art is not written down */
  /* a design the pack no longer has, and a file that is not ours */
  const uint16_t gone[6] = {1, 1, 0, 0, 'z', 0};
  memcpy(g_file, gone, 12); g_len = 12; fdes_reset();
  CHECK(fdes_current(of(1, 1)) == 0);
  g_len = 7; fdes_reset();
  CHECK(fdes_current(of(1, 1)) == 0);
  /* a full file: the oldest choice makes room */
  for (int i = 0; i < FDES_MAX; i++) { const uint16_t e[6] = {(uint16_t)(500 + i), 9, 0, 0, 'a', 0}; memcpy(g_file + 12 * i, e, 12); }
  g_len = FDES_MAX * 12; fdes_reset();
  CHECK(fdes_choose(of(1, 1), 1) && g_len == FDES_MAX * 12);
  uint16_t first, last;
  memcpy(&first, g_file, 2); memcpy(&last, g_file + g_len - 12, 2);
  CHECK(first == 501 && last == 1);
  /* the card refuses: said, and in force until the app closes */
  g_fail = true; CHECK(!fdes_choose(of(1, 1), 2) && fdes_current(of(1, 1)) == 2); g_fail = false;

  /* a Mega: its own choice, PokeRogue's sprite until then; the main art is a choice like the others and is written down */
  g_present = false; fdes_reset(); n_writes = 0;
  menu_mon x = *of(1, 1), y = *of(1, 1);
  x.form = 1; y.form = 2;
  CHECK(fdes_choose(of(1, 1), 1) && fdes_current(&x) == FDES_OWN && fdes_choose(&x, FDES_OWN) && n_writes == 1);
  CHECK(fdes_choose(&x, 0) && n_writes == 2 && g_len == 24 && fdes_current(&x) == 0 && fdes_current(&y) == FDES_OWN && fdes_current(of(1, 1)) == 1);
  fdes_reset();
  CHECK(fdes_current(&x) == 0 && fdes_choose(&y, 2) && fdes_current(&y) == 2 && fdes_current(&x) == 0 && !fdes_choose(&y, 3));
  CHECK(fdes_choose(&x, FDES_OWN) && fdes_current(&x) == FDES_OWN && fdes_current(&y) == 2 && g_len == 24);
  CHECK(!fdes_choose(of(29, 1), FDES_OWN));
  /* PokeRogue's sprite for a normal fusion, of a pair with one design too: written down, read back, and undone */
  g_present = false; fdes_reset(); n_writes = 0;
  CHECK(fdes_choose(of(1, 122), FDES_OWN) && n_writes == 1 && g_len == 12 && fdes_current(of(1, 122)) == FDES_OWN && fdes_current(of(1, 1)) == 0);
  fdes_reset();
  CHECK(fdes_current(of(1, 122)) == FDES_OWN && fdes_choose(of(1, 122), 0) && g_len == 0 && fdes_current(of(1, 122)) == 0);

  /* the picture a fusion is drawn with, written down as a tag and read again (the Hall of Fame keeps it: fdes_snapshot, fdes_from_snapshot) */
  g_present = false; fdes_reset(); n_writes = 0;
  {
    menu_mon p = *of(1, 1);
    uint32_t tag1, tag2;
    CHECK(ifpak_tag(1, 1, 1, &tag1) && ifpak_tag(1, 1, 2, &tag2) && tag1 != tag2 && tag1 != 0 && tag2 != 0 && tag1 != FDES_SNAP_OWN && tag2 != FDES_SNAP_OWN);
    CHECK(fdes_snapshot(&p) == 0 && fdes_from_snapshot(&p, 0) == 0);              /* the main art is tag 0 and nothing is written for it */
    CHECK(fdes_choose(&p, 2) && fdes_snapshot(&p) == tag2 && fdes_from_snapshot(&p, tag2) == 2 && fdes_from_snapshot(&p, tag1) == 1);
    const uint32_t then = fdes_snapshot(&p);
    CHECK(fdes_choose(&p, 1) && fdes_snapshot(&p) == tag1 && fdes_snapshot(&p) != then);
    CHECK(fdes_from_snapshot(&p, then) == 2);                                      /* what it was drawn with then is still that design */
    CHECK(fdes_choose(&p, FDES_OWN) && fdes_snapshot(&p) == FDES_SNAP_OWN && fdes_from_snapshot(&p, FDES_SNAP_OWN) == FDES_OWN && fdes_from_snapshot(&p, then) == 2);
    CHECK(fdes_from_snapshot(&p, 'z') == FDES_GONE && fdes_from_snapshot(&p, 0x00ffffffu) == FDES_GONE);   /* a design the pack does not have (any more) */
    CHECK(fdes_snapshot(of(1, 122)) == 0 && fdes_from_snapshot(of(1, 122), 0) == 0 && fdes_from_snapshot(of(1, 122), tag2) == FDES_GONE); /* a pair with one design */
    CHECK(fdes_from_snapshot(of(29, 1), tag2) == FDES_GONE);                      /* a pair the pack has no picture of at all */
    menu_mon plain = {.species = 1};
    CHECK(fdes_snapshot(&plain) == FDES_SNAP_OWN && fdes_from_snapshot(&plain, tag2) == FDES_OWN); /* no fusion: nothing to choose */
    CHECK(fdes_snapshot(of(29, 1)) == FDES_SNAP_OWN);
    g_setting = false;                                                             /* Fusion Sprites Off: PokeRogue's sprite, now and in the Hall of Fame */
    CHECK(fdes_snapshot(&p) == FDES_SNAP_OWN && fdes_from_snapshot(&p, tag2) == FDES_OWN);
    g_setting = true;
    /* a Mega: PokeRogue's sprite until a design is chosen for that form; the snapshot follows it */
    menu_mon mega = *of(1, 1);
    mega.form = 1;
    CHECK(fdes_snapshot(&mega) == FDES_SNAP_OWN && fdes_choose(&mega, 1) && fdes_snapshot(&mega) == tag1 && fdes_snapshot(&p) == FDES_SNAP_OWN && fdes_from_snapshot(&mega, tag1) == 1);
    /* a form the pictures do not cover is not drawn with one */
    mega.form = 5;
    CHECK(fdes_snapshot(&mega) == FDES_SNAP_OWN);
    /* a pair drawn with its reverse fusion's pictures: the tag is that pair's, and reads back through it */
    const menu_mon rev = {.species = 122, .fusion = true, .fusion_species = 1};
    uint16_t head, body;
    if (fdes_pair(&rev, &head, &body)) {
      CHECK(fdes_choose(&rev, 1) && fdes_snapshot(&rev) != FDES_SNAP_OWN && fdes_from_snapshot(&rev, fdes_snapshot(&rev)) == 1);
    }
  }
  /* the picture a Pokemon of a past team is drawn with (the Hall of Fame): the one it had then, whatever the pair's choice is now (fdes_shown) */
  g_present = false; fdes_reset(); n_writes = 0;
  {
    menu_mon p = *of(1, 1);
    uint32_t tag1, tag2;
    CHECK(ifpak_tag(1, 1, 1, &tag1) && ifpak_tag(1, 1, 2, &tag2));
    CHECK(fdes_choose(&p, 2));
    menu_mon then = p;                                   /* what the Hall of Fame keeps: the tag, and that it is fixed */
    then.design_fixed = true;
    then.design_tag = fdes_snapshot(&p);
    CHECK(fdes_shown(&p) == 2 && fdes_shown(&then) == 2);
    CHECK(fdes_choose(&p, 1) && fdes_shown(&p) == 1);
    CHECK(fdes_shown(&then) == 2);
    CHECK(fdes_choose(&p, FDES_OWN) && fdes_shown(&p) == FDES_OWN && fdes_shown(&then) == 2);
    menu_mon own = then;
    own.design_tag = FDES_SNAP_OWN;
    CHECK(fdes_choose(&p, 1) && fdes_shown(&p) == 1 && fdes_shown(&own) == FDES_OWN);
    menu_mon gone = then;
    gone.design_tag = 'z';
    CHECK(fdes_shown(&gone) == 1);
    CHECK(fdes_choose(&p, 2) && fdes_shown(&gone) == 2);
    menu_mon plain = *of(29, 1);
    plain.design_fixed = true;
    plain.design_tag = tag2;
    CHECK(fdes_shown(&plain) == FDES_OWN);
    g_setting = false;
    CHECK(fdes_shown(&then) == FDES_OWN && fdes_shown(&p) == FDES_OWN);
    g_setting = true;
    menu_mon half = {.species = 1, .design_fixed = true, .design_tag = tag2};
    CHECK(fdes_shown(&half) == FDES_OWN);
    menu_mon mega = *of(1, 1);
    mega.form = 1;
    CHECK(fdes_choose(&mega, 1));
    menu_mon mega_then = mega;
    mega_then.design_fixed = true;
    mega_then.design_tag = fdes_snapshot(&mega);
    CHECK(fdes_choose(&mega, FDES_OWN) && fdes_shown(&mega_then) == 1 && fdes_shown(&mega) == FDES_OWN);
  }
  g_present = false; fdes_reset(); n_writes = 0;

  /* a shiny: the design of the pair until it has one of its own, which is then the shiny's only */
  g_present = false; fdes_reset(); n_writes = 0;
  menu_mon sh = *of(1, 1), other = *of(1, 1);
  sh.shiny = other.fusion_shiny = true;
  CHECK(fdes_choose(of(1, 1), 2) && fdes_current(&sh) == 2 && fdes_choose(&sh, 2) && n_writes == 1);
  CHECK(fdes_choose(&sh, FDES_OWN) && fdes_current(&sh) == FDES_OWN && fdes_current(&other) == FDES_OWN && fdes_current(of(1, 1)) == 2 && g_len == 24);
  fdes_reset();
  CHECK(fdes_current(&sh) == FDES_OWN && fdes_choose(&sh, 0) && fdes_current(&sh) == 0 && fdes_current(of(1, 1)) == 2 && g_len == 24);
  CHECK(fdes_choose(&sh, 2) && g_len == 12 && fdes_choose(of(1, 1), 1) && fdes_current(&sh) == 1);
  sh.form = 1;
  CHECK(fdes_current(&sh) == FDES_OWN && fdes_choose(&sh, 1) && fdes_current(&sh) == 1 && fdes_current(&other) == 1);
  /* a half the pack has no shiny colours for (its rules' end moved to their start): PokeRogue's sprite, no choice */
  {
    FILE* pf = fopen(path, "r+b");
    uint32_t at, from;
    CHECK(pf && !fseek(pf, 32, SEEK_SET) && fread(&at, 4, 1, pf) == 1 && !fseek(pf, (long)at + 8, SEEK_SET) && fread(&from, 4, 1, pf) == 1);
    uint32_t to;
    CHECK(!fseek(pf, (long)at + 12, SEEK_SET) && fread(&to, 4, 1, pf) == 1 && !fseek(pf, (long)at + 12, SEEK_SET) && fwrite(&from, 4, 1, pf) == 1 && !fclose(pf));
    CHECK(ifpak_open(path));
    menu_mon none = *of(1, 122);
    CHECK(fdes_applies(&none)); none.fusion_shiny = true; CHECK(!fdes_applies(&none) && !fdes_has_choice(&none));
    none.fusion_shiny = false; none.shiny = true; CHECK(fdes_applies(&none));
    none = *of(122, 1); none.shiny = true; CHECK(!fdes_applies(&none));
    (void)to;
  }

  /* ---- the picker */
  g_present = false; fdes_reset(); n_writes = 0;
  CHECK(!fusion_design_open(of(29, 1), done, &n_done) && !g_top && !n_done); /* not in the pack */
  CHECK(fusion_design_open(of(1, 122), done, &n_done) && shows("Design 1 of 1 (in use)|") && press(BTN_RIGHT) && g_loaded == 100 && shows("PokeRogue's sprite|") && press(BTN_CANCEL));
  CHECK(n_done == 1 && !g_changed); n_done = 0;
  CHECK(fusion_design_open(of(1, 1), done, &n_done) && g_top && g_loaded == 0 && n_live == 1);
  CHECK(shows("S1~S1|") && shows("Design 1 of 3 (in use)|"));
  CHECK(press(BTN_RIGHT) && g_loaded == 1 && n_live == 1 && shows("Design 2 of 3|"));
  CHECK(press(BTN_RIGHT) && press(BTN_RIGHT) && g_loaded == 100 && press(BTN_RIGHT) && g_loaded == 0);       /* round */
  CHECK(press(BTN_LEFT) && g_loaded == 100 && press(BTN_LEFT) && g_loaded == 2 && !press(BTN_UP) && !n_done);
  CHECK(press(BTN_ACTION) && n_done == 1 && g_changed && n_field == 1 && g_field_live == 0 && n_live == 0 && fdes_current(of(1, 1)) == 2 && n_writes == 1);
  CHECK(fusion_design_open(of(1, 1), done, &n_done) && g_loaded == 2 && shows("Design 3 of 3 (in use)|"));
  CHECK(press(BTN_LEFT) && press(BTN_CANCEL) && n_done == 2 && !g_changed && n_field == 1 && n_live == 0 && fdes_current(of(1, 1)) == 2 && n_writes == 1);
  CHECK(fusion_design_open(of(1, 1), done, &n_done) && press(BTN_ACTION) && n_done == 3 && !g_changed && n_field == 1 && n_writes == 1);
  /* taps: beside the picture, on it (nothing), the two hints */
  CHECK(fusion_design_open(of(1, 1), done, &n_done));
  CHECK(g_top->touch(g_top, 80, 120) && g_loaded == 1 && g_top->touch(g_top, 240, 120) && g_loaded == 2);
  CHECK(!g_top->touch(g_top, 160, 120) && !g_top->touch(g_top, 80, 10) && !g_top->touch(g_top, 300, 230) && g_loaded == 2);
  CHECK(g_top->touch(g_top, 80, 230) && n_done == 4 && !g_changed);
  CHECK(fusion_design_open(of(1, 1), done, &n_done) && g_top->touch(g_top, 80, 120));
  g_fail = true;
  CHECK(g_top->touch(g_top, 20, 230) && n_done == 5 && g_changed && n_errors == 1 && fdes_current(of(1, 1)) == 1); /* a card that refuses is heard */


  /* ---- the picker of a Mega: PokeRogue's sprite first, then the pair's designs */
  g_fail = g_present = false; fdes_reset(); n_writes = n_done = n_field = 0;
  CHECK(fusion_design_open(&x, done, &n_done) && g_loaded == 101 && n_live == 1 && shows("PokeRogue's sprite (in use)|") && g_size == 96);
  g_frame.src_h = 128; CHECK(shows("PokeRogue") && g_size == 96); g_frame.src_h = 96;
  CHECK(press(BTN_LEFT) && g_loaded == 2 && press(BTN_RIGHT) && g_loaded == 101 && press(BTN_RIGHT) && g_loaded == 0 && shows("Design 1 of 3|"));
  CHECK(press(BTN_LEFT) && g_loaded == 101 && press(BTN_RIGHT) && press(BTN_ACTION) && g_changed && n_field == 1 && n_live == 0 && fdes_current(&x) == 0);
  CHECK(fusion_design_open(&x, done, &n_done) && g_loaded == 0 && shows("Design 1 of 3 (in use)|") && press(BTN_LEFT) && shows("PokeRogue's sprite|"));
  CHECK(press(BTN_ACTION) && g_changed && fdes_current(&x) == FDES_OWN && g_len == 0);
  x.fusion_species = 122;
  CHECK(fusion_design_open(&x, done, &n_done) && g_loaded == 101 && press(BTN_RIGHT) && g_loaded == 0 && press(BTN_RIGHT) && g_loaded == 101 && press(BTN_CANCEL));

  /* ---- a pair the pack has no picture of borrows the reverse fusion's, when asked to: take 122/1 (Infinite Fusion 2/1, the last pair) out of the pack */
  {
    FILE* pf = fopen(path, "r+b");
    uint32_t n, bits;
    uint8_t byte;
    CHECK(pf && !fseek(pf, 8, SEEK_SET) && fread(&n, 4, 1, pf) == 1 && !fseek(pf, 20, SEEK_SET) && fread(&bits, 4, 1, pf) == 1);
    const uint32_t bit = 2 * n + 1;
    CHECK(!fseek(pf, (long)(bits + bit / 8), SEEK_SET) && fread(&byte, 1, 1, pf) == 1 && (byte >> (bit % 8) & 1));
    byte &= (uint8_t)~(1u << (bit % 8));
    CHECK(!fseek(pf, (long)(bits + bit / 8), SEEK_SET) && fwrite(&byte, 1, 1, pf) == 1);
    uint32_t pairs; /* and out of the header's count, which ifpak_open holds against the bits */
    CHECK(!fseek(pf, 12, SEEK_SET) && fread(&pairs, 4, 1, pf) == 1);
    pairs--;
    CHECK(!fseek(pf, 12, SEEK_SET) && fwrite(&pairs, 4, 1, pf) == 1 && !fclose(pf));
    CHECK(ifpak_open(path) && !ifpak_has(122, 1) && ifpak_has(1, 122));
  }
  g_present = false; fdes_reset(); n_writes = n_done = n_field = 0;
  uint16_t head, body;
  CHECK(fdes_pair(of(122, 1), &head, &body) && head == 1 && body == 122);
  CHECK(!fdes_pair(of(1, 122), &head, &body) && head == 1 && body == 122);
  CHECK(!fdes_pair(of(29, 1), &head, &body) && head == 29 && body == 1 && !fdes_applies(of(29, 1))); /* neither way round */
  CHECK(fdes_applies(of(122, 1)) && fdes_has_choice(of(122, 1)) && fdes_current(of(122, 1)) == FDES_OWN); /* never taken without asking */
  CHECK(fdes_choose(of(122, 1), FDES_OWN) && n_writes == 0);
  CHECK(!fdes_choose(of(122, 1), 1) && fdes_choose(of(122, 1), 0) && n_writes == 1 && g_len == 12 && fdes_current(of(122, 1)) == 0);
  uint16_t kept[2];
  memcpy(kept, g_file, sizeof kept);
  CHECK(kept[0] == 122 && kept[1] == 1 && fdes_current(of(1, 122)) == 0);
  fdes_reset();
  CHECK(fdes_current(of(122, 1)) == 0 && fdes_choose(of(122, 1), FDES_OWN) && g_len == 0 && fdes_current(of(122, 1)) == FDES_OWN);
  /* shiny: PokeRogue's until chosen, then the one chosen for the pair */
  menu_mon rs = *of(122, 1);
  rs.fusion_shiny = true; /* the Bulbasaur half: the fixture has shiny colours for it */
  CHECK(fdes_applies(&rs) && fdes_current(&rs) == FDES_OWN && fdes_choose(of(122, 1), 0) && fdes_current(&rs) == 0);
  g_present = false; fdes_reset(); n_done = n_field = 0;
  CHECK(fusion_design_open(of(122, 1), done, &n_done) && g_loaded == 100 && shows("PokeRogue's sprite (in use)|"));
  CHECK(press(BTN_RIGHT) && g_loaded == 0 && shows("Reverse design 1 of 1|") && press(BTN_ACTION) && g_changed && n_field == 1 && n_live == 0);
  CHECK(fusion_design_open(of(122, 1), done, &n_done) && g_loaded == 0 && shows("Reverse design 1 of 1 (in use)|") && press(BTN_CANCEL));

  ifpak_close();
  remove(path);
  printf("fusion_design_test: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}

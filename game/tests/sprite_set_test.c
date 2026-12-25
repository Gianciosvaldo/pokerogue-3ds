/* Settings > Sprite Set in menus/sprite.c: which sheet and colour map a Pokemon loads with Experimental on, over a fake pack. */
#include <stdio.h>
#include <string.h>

#ifndef SPRITE_FILE
#define SPRITE_FILE "../menus/sprite.c"
#endif
#include SPRITE_FILE

static int checks, fails;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* exp-sprites.json: species[s][b][f][-form] */
static const char LIST[] = "[\"743\",\"743b\",\"717s\",\"719-mega\",\"3f\",\"6sbf-mega\",\"10\",\"11\",\"8\"]";
/* the experimental files the pack has */
static const char* const FILES[] = {
    "images/pokemon/exp/743", "images/pokemon/exp/back/743", "images/pokemon/exp/shiny/717", "images/pokemon/exp/719-mega", "images/pokemon/exp/female/3",
    "images/pokemon/exp/back/shiny/female/6-mega", "images/pokemon/variant/exp/743_2", "images/pokemon/variant/exp/743.json",
    "images/pokemon/exp/shiny/8", "images/pokemon/exp/999" /* a file the list does not name */};

/* 1: a colour map over the normal sheet, 2: a sheet of its own */
static const char MASTER[] = "{\"743\":[1,2,0],\"11\":[1,0,0],\"719-mega\":[1,0,0]}";

/* the fusion colours' frame reader: counts the sheets it is given, and has none it can read */
static int n_frames;
int fp_rrt_first_frame(const void* rrt, size_t len, uint8_t* rgba, size_t cap, int* w, int* h) {
  (void)rrt, (void)len, (void)rgba, (void)cap, (void)w, (void)h;
  n_frames++;
  return 0;
}

void* pak_read(const char* key, size_t* len) {
  const char* text = !strcmp(key, "exp-sprites.json") ? LIST : !strcmp(key, "images/pokemon/variant/_masterlist.json") ? MASTER : "x";
  *len = strlen(text);
  char* d = malloc(*len + 1);
  memcpy(d, text, *len + 1);
  return d;
}
bool pak_find(rr_pak* pack, const char* key, pak_entry* e) {
  (void)pack;
  (void)e;
  for (size_t i = 0; i < sizeof FILES / sizeof FILES[0]; i++)
    if (!strcmp(FILES[i], key)) return true;
  if (!strcmp(key, "images/pokemon/25")) return true;
  return false;
}

const char* menu_form_key(uint16_t species, int form) {
  (void)species, (void)form;
  return "";
}

static bool g_on;
static bool on(void) { return g_on; }

static sheet_src pick(bool back, bool female, const char* id, bool shiny, int variant) {
  sheet_src s;
  sheet_pick(&s, back, female, id, shiny, variant);
  return s;
}
#define KEY(want, ...) do { const sheet_src s_ = pick(__VA_ARGS__); CHECK(!strcmp(s_.key, want), "%s, wanted %s", s_.key, want); } while (0)

int main(void) {
  /* off, or never told: the standard sheets */
  KEY("images/pokemon/743", false, false, "743", false, 0);
  menu_sprite_set_experimental(on);
  KEY("images/pokemon/743", false, false, "743", false, 0);
  g_on = true;
  KEY("images/pokemon/exp/743", false, false, "743", false, 0);
  KEY("images/pokemon/exp/back/743", true, false, "743", false, 0);
  KEY("images/pokemon/exp/719-mega", false, false, "719-mega", false, 0);
  KEY("images/pokemon/exp/female/3", false, true, "3", false, 0);
  KEY("images/pokemon/exp/shiny/717", false, false, "717", true, 0);
  KEY("images/pokemon/717", false, false, "717", false, 0);              /* only the shiny one is listed */
  KEY("images/pokemon/shiny/8", false, false, "8", true, 0);             /* only the plain one is listed */
  KEY("images/pokemon/exp/back/shiny/female/6-mega", true, true, "6-mega", true, 0);
  KEY("images/pokemon/10", false, false, "10", false, 0);                /* listed, no file */
  KEY("images/pokemon/999", false, false, "999", false, 0);              /* a file, not listed */
  KEY("images/pokemon/25", false, false, "25", false, 0);
  /* variants: the sheet and the colour map each go to the experimental file when there is one */
  KEY("images/pokemon/variant/exp/743_2", false, false, "743", true, 1);
  sheet_src s = pick(false, false, "743", true, 0);
  CHECK(!strcmp(s.key, "images/pokemon/exp/743") && !strcmp(s.map, "images/pokemon/variant/exp/743.json"), "colour map: %s + %s", s.key, s.map);
  s = pick(false, false, "719-mega", true, 0);
  CHECK(!strcmp(s.key, "images/pokemon/exp/719-mega") && !strcmp(s.map, "images/pokemon/variant/719-mega.json"), "no experimental map: %s + %s", s.key, s.map);
  s = pick(false, false, "11", true, 0);
  CHECK(!strcmp(s.key, "images/pokemon/11") && !strcmp(s.map, "images/pokemon/variant/11.json"), "no experimental sheet: %s + %s", s.key, s.map);

  /* a fusion's colours are worked out again when the set changes */
  const menu_mon m = {.species = 25, .fusion = true, .fusion_species = 25};
  rr_recolor_pair out[FP_MAX_PAIRS];
  g_on = false;
  fusion_pairs(&m, out);
  const int once = n_frames;
  fusion_pairs(&m, out);
  CHECK(once > 0 && n_frames == once, "kept for the same set (%d, %d)", once, n_frames);
  g_on = true;
  fusion_pairs(&m, out);
  CHECK(n_frames > once, "made again for the other set");

  g_on = false;
  KEY("images/pokemon/743", false, false, "743", false, 0);
  printf("sprite_set_test: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}

/* The type icons on the battle info boxes (BattleInfo.setTypes and the three constructTypeIcons of upstream 1.12.3.0) and Settings' Type Icons switch
 * (bv_set_type_icons). The real renderer (draw_player_info / draw_enemy_info) runs with a recording stand-in for the drawing calls:
 *   enemy-battle-info.ts   type1 (-15, -15.5)  type2 (-15, -2.5)  type3 (0, -15.5)   atlases pbinfo_enemy_type1 / _type2 / _type
 *   player-battle-info.ts  type1 (-139, -17)   type2 (-139, -1)   type3 (-154, -17)  atlases pbinfo_player_type1 / _type2 / _type; setMini moves all three by (+4, -8)
 *   battle-info.ts         the first icon is the "type1" atlas when there are two types or more, else the plain "type" one; the frame is the type's name
 *   loading-scene.ts       1.12.3.0 loads every one of them from text_images/<language>/battle_ui/: the old images/ui/pbinfo_*_type* files are not in the
 *                          art of that version (the port was packed from it on 2026-12-13, and every info box lost its types).
 * A language whose atlas the pack lacks falls back to English. A Pokemon with no type left shows "unknown". Transcribed from the pinned source (the layout
 * numbers are constants there, not the output of a ported function). */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#ifndef BV_FILE
#define BV_FILE "../source/battle_view.c"
#endif
#include BV_FILE
const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, 0xffffffff};
static const char* g_lang = "en";
const char* i18n_language(void) { return g_lang; }
rr_atlas* img_get(const char* k) { (void)k; return NULL; }
int rr_atlas_count(const rr_atlas* a) { (void)a; return 0; }
const rr_frame* rr_atlas_frame(const rr_atlas* a, int i) { (void)a; (void)i; return NULL; }

/* the pack: which atlases exist (img_frame answers NULL for the rest, as the real one does for a key that is not packed) */
static rr_frame g_frame = {.src_w = 20, .src_h = 12, .w = 20, .h = 12};
static bool g_has_de = false, g_has_old_path = false;
const rr_frame* img_frame(const char* key, const char* name) {
  (void)name;
  if (strstr(key, "text_images/en/")) return &g_frame;
  if (g_has_de && strstr(key, "text_images/de/")) return &g_frame;
  if (g_has_old_path && !strstr(key, "text_images/") && strstr(key, "pbinfo_")) return &g_frame;
  if (strstr(key, "text_images/")) return NULL;   /* another language's atlas that the pack lacks */
  return &g_frame;                                /* every other image of the info box */
}
typedef struct { char key[160], frame[24]; float x, y, ox, oy; } img_call;
static img_call imgs[64];
static int ni;
void img_draw(const char* key, const char* frame, float x, float y, float ox, float oy) {
  assert(ni < 64);
  snprintf(imgs[ni].key, sizeof imgs[ni].key, "%s", key);
  snprintf(imgs[ni].frame, sizeof imgs[ni].frame, "%s", frame ? frame : "");
  imgs[ni].x = x, imgs[ni].y = y, imgs[ni].ox = ox, imgs[ni].oy = oy;
  ni++;
}
void img_draw_opts(const char* key, const char* frame, float x, float y, const rr_draw_opts* o) { (void)o; img_draw(key, frame, x, y, 0, 0); }
void rr_rect(float x, float y, float w, float h, rr_color c) { (void)x, (void)y, (void)w, (void)h, (void)c; }
void rr_draw_cropped(const rr_frame* f, float x, float y, int w, int h, const rr_draw_opts* o) { (void)f, (void)x, (void)y, (void)w, (void)h, (void)o; }
void rr_draw(const rr_frame* f, float x, float y, const rr_draw_opts* o) { (void)f, (void)x, (void)y, (void)o; }
void rr_set_tone(int r, int g, int b) { (void)r, (void)g, (void)b; }
void rr_set_grey(int a) { (void)a; }
void rr_circle(float x, float y, float r, rr_color c) { (void)x, (void)y, (void)r, (void)c; }
float text_draw(text_style st, float x, float y, const char* s, const text_opts* o) { (void)st, (void)x, (void)y, (void)o; return (float)strlen(s) * 4; }
float text_width(text_style st, const char* s, const text_opts* o) { (void)st, (void)o; return (float)strlen(s) * 4; }
text_opts text_defaults(void) { text_opts o; memset(&o, 0, sizeof o); return o; }
rr_color text_color(text_style s, bool shadow) { (void)s, (void)shadow; return 0; }
int mui_reclaim_images(void) { return 0; }
void ba_debug_text(char* out, size_t n) { if (n) out[0] = 0; }

static int checks;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "type icons FAIL line %d: %s\n", __LINE__, #x); return 1; } checks++; } while (0)
static bool near(float a, float b) { return fabsf(a - b) < 0.001f; }
static void reset(void) { ni = 0; }

/* every call that draws a type icon (the info box's own art is not one) */
static int icons(img_call* out[8]) {
  int n = 0;
  for (int i = 0; i < ni; i++)
    if (strstr(imgs[i].key, "_type")) out[n++] = &imgs[i];
  return n;
}

static void mon(side* sd, int n, int t0, int t1, int t2) {
  memset(sd, 0, sizeof *sd);
  sd->present = sd->info_on = true;
  sd->mon.species = 25, sd->mon.level = 40, sd->mon.max_hp = sd->mon.hp = 60;
  sd->hp_shown = 60;
  snprintf(sd->mon.name, sizeof sd->mon.name, "Pikachu");
  sd->mon.n_types = n;
  sd->mon.types[0] = t0, sd->mon.types[1] = t1, sd->mon.types[2] = t2;
}

static bool shown = true;
static bool switch_fn(void) { return shown; }

enum { T_NORMAL = 0, T_FIRE = 9, T_WATER = 10, T_GHOST = 7 };

int main(void) {
  img_call* ic[8];
  /* ---- the foe's box: one type is the plain atlas at (-15, -15.5); two are the "type1" atlas there and the "type2" one 13 px below; three add the plain atlas right of the box */
  for (int boss = 0; boss <= 1; boss++) {
    memset(&B, 0, sizeof B);
    side* sd = side_of(1);
    mon(sd, 1, T_FIRE, -1, -1);
    sd->mon.boss = boss;
    const float bx = info_base_x(sd, false), by = -141;
    reset();
    draw_enemy_info(sd);
    CHECK(icons(ic) == 1);
    CHECK(!strcmp(ic[0]->key, "images/ui/text_images/en/battle_ui/pbinfo_enemy_type") && !strcmp(ic[0]->frame, "fire"));
    CHECK(near(ic[0]->x, bx - 15) && near(ic[0]->y, by - 15.5f) && near(ic[0]->ox, 0) && near(ic[0]->oy, 0));
    mon(sd, 2, T_FIRE, T_WATER, -1);
    sd->mon.boss = boss;
    reset();
    draw_enemy_info(sd);
    CHECK(icons(ic) == 2);
    CHECK(!strcmp(ic[0]->key, "images/ui/text_images/en/battle_ui/pbinfo_enemy_type1") && !strcmp(ic[0]->frame, "fire"));
    CHECK(near(ic[0]->x, bx - 15) && near(ic[0]->y, by - 15.5f));
    CHECK(!strcmp(ic[1]->key, "images/ui/text_images/en/battle_ui/pbinfo_enemy_type2") && !strcmp(ic[1]->frame, "water"));
    CHECK(near(ic[1]->x, bx - 15) && near(ic[1]->y, by - 2.5f));
    mon(sd, 3, T_FIRE, T_WATER, T_GHOST);
    sd->mon.boss = boss;
    reset();
    draw_enemy_info(sd);
    CHECK(icons(ic) == 3);
    CHECK(!strcmp(ic[0]->key, "images/ui/text_images/en/battle_ui/pbinfo_enemy_type1") && !strcmp(ic[1]->key, "images/ui/text_images/en/battle_ui/pbinfo_enemy_type2"));
    CHECK(!strcmp(ic[2]->key, "images/ui/text_images/en/battle_ui/pbinfo_enemy_type") && !strcmp(ic[2]->frame, "ghost"));
    CHECK(near(ic[2]->x, bx + 0) && near(ic[2]->y, by - 15.5f));
  }

  /* ---- the player's box: (-139, -17) and (-139, -1), the third at (-154, -17); a double's mini box moves all three by (+4, -8) */
  for (int doubles = 0; doubles <= 1; doubles++) {
    memset(&B, 0, sizeof B);
    B.setup.doubles = doubles;
    side* sd = side_of(0);
    const float dx = doubles ? 4 : 0, dy = doubles ? -8 : 0;
    mon(sd, 2, T_WATER, T_GHOST, -1);
    const float bx = info_base_x(sd, true), by = player_info_y(sd);
    reset();
    draw_player_info(sd);
    CHECK(icons(ic) == 2);
    CHECK(!strcmp(ic[0]->key, "images/ui/text_images/en/battle_ui/pbinfo_player_type1") && !strcmp(ic[0]->frame, "water"));
    CHECK(near(ic[0]->x, bx - 139 + dx) && near(ic[0]->y, by - 17 + dy));
    CHECK(!strcmp(ic[1]->key, "images/ui/text_images/en/battle_ui/pbinfo_player_type2") && !strcmp(ic[1]->frame, "ghost"));
    CHECK(near(ic[1]->x, bx - 139 + dx) && near(ic[1]->y, by - 1 + dy));
    mon(sd, 1, T_NORMAL, -1, -1);
    reset();
    draw_player_info(sd);
    CHECK(icons(ic) == 1 && !strcmp(ic[0]->key, "images/ui/text_images/en/battle_ui/pbinfo_player_type") && !strcmp(ic[0]->frame, "normal"));
    CHECK(near(ic[0]->x, bx - 139 + dx) && near(ic[0]->y, by - 17 + dy));
    mon(sd, 3, T_WATER, T_GHOST, T_FIRE);
    reset();
    draw_player_info(sd);
    CHECK(icons(ic) == 3 && !strcmp(ic[2]->key, "images/ui/text_images/en/battle_ui/pbinfo_player_type") && !strcmp(ic[2]->frame, "fire"));
    CHECK(near(ic[2]->x, bx - 154 + dx) && near(ic[2]->y, by - 17 + dy));
  }

  /* ---- the old place is never asked for, even when the pack still has files there (an older pack): the new atlases win */
  g_has_old_path = true;
  {
    memset(&B, 0, sizeof B);
    side* sd = side_of(1);
    mon(sd, 2, T_FIRE, T_WATER, -1);
    reset();
    draw_enemy_info(sd);
    for (int i = 0; i < ni; i++) CHECK(!strstr(imgs[i].key, "images/ui/pbinfo_enemy_type") && !strstr(imgs[i].key, "images/ui/pbinfo_player_type"));
    CHECK(icons(ic) == 2);
  }
  g_has_old_path = false;

  /* ---- a language: its own atlas when the pack has it, English when it does not */
  {
    memset(&B, 0, sizeof B);
    side* sd = side_of(1);
    mon(sd, 2, T_FIRE, T_WATER, -1);
    g_lang = "de";
    g_has_de = false;
    reset();
    draw_enemy_info(sd);
    CHECK(icons(ic) == 2 && !strcmp(ic[0]->key, "images/ui/text_images/en/battle_ui/pbinfo_enemy_type1") && !strcmp(ic[1]->key, "images/ui/text_images/en/battle_ui/pbinfo_enemy_type2"));
    g_has_de = true;
    reset();
    draw_enemy_info(sd);
    CHECK(icons(ic) == 2 && !strcmp(ic[0]->key, "images/ui/text_images/de/battle_ui/pbinfo_enemy_type1") && !strcmp(ic[1]->key, "images/ui/text_images/de/battle_ui/pbinfo_enemy_type2"));
    g_lang = "en";
    g_has_de = false;
  }

  /* ---- a Pokemon with no type left (Burn Up) shows "unknown" in the plain atlas, as upstream's getTypes answers UNKNOWN */
  {
    memset(&B, 0, sizeof B);
    side* sd = side_of(1);
    mon(sd, 0, T_FIRE, T_WATER, -1);   /* stale values past the count are not drawn */
    reset();
    draw_enemy_info(sd);
    CHECK(icons(ic) == 1 && !strcmp(ic[0]->key, "images/ui/text_images/en/battle_ui/pbinfo_enemy_type") && !strcmp(ic[0]->frame, "unknown"));
  }

  /* ---- Settings' Type Icons: none given = shown; Off hides them on both boxes (the rest of the box stays); On shows them again */
  {
    memset(&B, 0, sizeof B);
    side* sd = side_of(1);
    side* me = side_of(0);
    mon(sd, 2, T_FIRE, T_WATER, -1);
    mon(me, 2, T_FIRE, T_WATER, -1);
    bv_set_type_icons(NULL);
    reset();
    draw_enemy_info(sd);
    draw_player_info(me);
    CHECK(icons(ic) == 4);
    bv_set_type_icons(switch_fn);
    shown = true;
    reset();
    draw_enemy_info(sd);
    draw_player_info(me);
    CHECK(icons(ic) == 4);
    shown = false;
    reset();
    draw_enemy_info(sd);
    const int foe_calls = ni;
    draw_player_info(me);
    CHECK(icons(ic) == 0);
    CHECK(ni > foe_calls && foe_calls > 0);   /* the boxes themselves are still drawn */
    int boxes = 0;
    for (int i = 0; i < ni; i++) boxes += !strcmp(imgs[i].key, "images/ui/pbinfo_enemy_mini") || !strcmp(imgs[i].key, "images/ui/pbinfo_player");
    CHECK(boxes == 2);
    mon(sd, 3, T_FIRE, T_WATER, T_GHOST);
    reset();
    draw_enemy_info(sd);
    CHECK(icons(ic) == 0);   /* nor the third */
    shown = true;
    reset();
    draw_enemy_info(sd);
    CHECK(icons(ic) == 3);
    bv_set_type_icons(NULL);
  }

  printf("Type icons: %d checks (foe and player boxes, one to three types, mini box, localized atlases and the English fallback, no type, the Settings switch)\n", checks);
  return 0;
}

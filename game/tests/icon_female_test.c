/* Which species show their female icon (PokemonSpeciesForm.getIconId of upstream 1.12.3.0): the real icon_find / menu_draw_icon of menus/icon.c runs over
 * a fake icon pack that holds the frames of the pinned art (assets 2417b23) for the species under test. A female Pokemon of a species on upstream's list
 * draws "<id>-f", every other draws "<id>"; the list is Doduo, Dodrio, Hypno, Octillery, Torchic, Combusken, Gible, Gabite, Hippopotas, Hippowdon,
 * Unfezant, Frillish and Jellicent always, and Meganium, Steelix, Blaziken, Garchomp and Pyroar except their Mega forms (1.12.3.0 added Hypno,
 * Octillery and Steelix; Steelix's Mega has only "208-mega"). The list below is read from upstream's source, not from the port.
 * A plant changes one line of a copy of menus/icon.c: make IC_SRC=<icon.c> IC_OUT=<exe> <exe> (tests/icon_female_plant.sh). */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef IC_FILE
#define IC_FILE "../menus/icon.c"
#endif
#include IC_FILE

const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, 0xffffffff};

/* the fake pack: every frame the species under test have in the pinned art, by (atlas, name) */
typedef struct { const char* atlas; const char* name; rr_frame f; } pack_frame;
static pack_frame pack[64];
static int npack;
static void add(const char* atlas, const char* name) {
  assert(npack < 64);
  pack[npack].atlas = atlas;
  pack[npack].name = name;
  pack[npack].f.w = pack[npack].f.src_w = 32;
  pack[npack].f.h = pack[npack].f.src_h = 32;
  npack++;
}
static const pack_frame* last_drawn;
/* every picture of the last icon: its left and top edge on the screen, as rr.c places them (the trim offset is rr_draw's to add) */
static struct { float left, top; int w, h, y; } part[4];
static int nparts;
const rr_frame* mui_frame(const char* key, const char* frame) {
  for (int i = 0; i < npack; i++)
    if (!strcmp(pack[i].atlas, key) && !strcmp(pack[i].name, frame)) return &pack[i].f;
  return NULL;
}
void rr_draw(const rr_frame* f, float x, float y, const rr_draw_opts* o) {
  if (nparts < 4) {
    part[nparts].left = x - (o->origin_x * f->src_w - f->off_x) * o->scale_x, part[nparts].top = y - (o->origin_y * f->src_h - f->off_y) * o->scale_y;
    part[nparts].w = f->w, part[nparts].h = f->h, part[nparts++].y = f->y;
  }
  last_drawn = NULL;
  for (int i = 0; i < npack; i++)
    if (f == &pack[i].f) last_drawn = &pack[i];
}

static int checks, mega_z_seen;
/* what the icon of this species (form index, gender) draws, "" when it drew nothing */
static const char* drawn(int species, int form, int gender) {
  menu_mon m;
  memset(&m, 0, sizeof m);
  m.species = (uint16_t)species;
  m.form = form;
  m.gender = gender;
  last_drawn = NULL;
  menu_draw_icon(&m, 100, 100, 0.5f, 0);
  return last_drawn ? last_drawn->name : "";
}
static void expect(int species, int form, int gender, const char* want) {
  const char* got = drawn(species, form, gender);
  if (strcmp(got, want)) {
    fprintf(stderr, "species %d form %d gender %d: drew \"%s\", expected \"%s\"\n", species, form, gender, got, want);
    exit(1);
  }
  checks++;
}
/* A fused icon is the head of one icon on the body of another (addPokemonIcon), each half as far from the left as in its own icon. Both were drawn their
 * trim offset further to the right (lorenzo, 2026-12-23: "the fused pokemon icon gets offset") */
static void fused(void) {
  npack = 0;
  add("pokemon_icons_1", "1"), add("pokemon_icons_1", "4");
  pack[0].f = (rr_frame){.y = 100, .w = 20, .h = 24, .off_x = 6, .off_y = 4, .src_w = 40, .src_h = 30};
  pack[1].f = (rr_frame){.y = 200, .w = 26, .h = 20, .off_x = 11, .off_y = 8, .src_w = 40, .src_h = 30};
  menu_mon m = {.species = 1};
  nparts = 0;
  menu_draw_icon(&m, 100, 50, 0.5f, 0.5f);
  assert(nparts == 1 && part[0].left == 86 && part[0].top == 39);
  m.species = 4, nparts = 0;
  menu_draw_icon(&m, 100, 50, 0.5f, 0.5f);
  assert(nparts == 1 && part[0].left == 91 && part[0].top == 43);
  m = (menu_mon){.species = 1, .fusion = true, .fusion_species = 4}, nparts = 0;
  menu_draw_icon(&m, 100, 50, 0.5f, 0.5f);
  /* (24 + 20) / 4 = 11 rows of head, the other 9 of the body right under it, at the mean of the two heights: 35 + 6 */
  if (nparts != 2 || part[0].left != 86 || part[1].left != 91 || part[0].top != 41 || part[1].top != 52 || part[0].h != 11 || part[1].h != 9 || part[0].y != 100 || part[1].y != 211) {
    fprintf(stderr, "fused icon: %d parts, head at %g %g (%d rows), body at %g %g (%d rows)\n", nparts, part[0].left, part[0].top, part[0].h, part[1].left, part[1].top, part[1].h);
    exit(1);
  }
  checks++;
}
int main(void) {
  fused();
  npack = 0;
  /* upstream's getIconId, case by case: id, always female icon? (the rest: only when not Mega) */
  static const struct { int id; int gen; const char* base; } always[] = {
      {84, 1, "84"}, {85, 1, "85"}, {97, 1, "97"}, {224, 2, "224"}, {255, 3, "255"}, {256, 3, "256"}, {443, 4, "443"},
      {444, 4, "444"}, {449, 4, "449"}, {450, 4, "450"}, {521, 5, "521"}, {592, 5, "592"}, {593, 5, "593"}};
  static const int except_mega[] = {154, 208, 257, 445, 668};
  static char names[80][24];
  int nn = 0;
  for (size_t i = 0; i < sizeof always / sizeof *always; i++) {
    char atlas[24];
    snprintf(atlas, sizeof atlas, "pokemon_icons_%d", always[i].gen);
    snprintf(names[nn], sizeof names[nn], "%s", always[i].base);
    add(strdup(atlas), names[nn++]);
    snprintf(names[nn], sizeof names[nn], "%s-f", always[i].base);
    add(strdup(atlas), names[nn++]);
  }
  for (size_t i = 0; i < sizeof except_mega / sizeof *except_mega; i++) {
    const pr_species* sp = species_of((uint16_t)except_mega[i]);
    assert(sp);
    char atlas[24];
    snprintf(atlas, sizeof atlas, "pokemon_icons_%d", sp->generation);
    snprintf(names[nn], sizeof names[nn], "%d", except_mega[i]);
    add(strdup(atlas), names[nn++]);
    snprintf(names[nn], sizeof names[nn], "%d-f", except_mega[i]);
    add(strdup(atlas), names[nn++]);
    for (int k = 0; k < sp->nforms; k++) {
      const char* fk = pr_forms[sp->form0 + k].form_key;
      if (strcmp(fk, "mega") && strcmp(fk, "mega-z")) continue;
      snprintf(names[nn], sizeof names[nn], "%d-%s", except_mega[i], fk);
      add(strdup(atlas), names[nn++]);
    }
  }
  /* a species that is not on the list has an "-f" frame in this pack too, to show it is not picked up */
  add("pokemon_icons_1", "25");
  add("pokemon_icons_1", "25-f");

  for (size_t i = 0; i < sizeof always / sizeof *always; i++) {
    expect(always[i].id, 0, MG_FEMALE, names[2 * i + 1]);
    expect(always[i].id, 0, MG_MALE, names[2 * i]);
    expect(always[i].id, 0, MG_GENDERLESS, names[2 * i]);
  }
  for (size_t i = 0; i < sizeof except_mega / sizeof *except_mega; i++) {
    int id = except_mega[i];
    char plain[16], fem[16];
    snprintf(plain, sizeof plain, "%d", id);
    snprintf(fem, sizeof fem, "%d-f", id);
    expect(id, 0, MG_FEMALE, fem);
    expect(id, 0, MG_MALE, plain);
    /* every Mega form (Mega and Mega Z) has one icon, for both genders */
    const pr_species* sp = species_of((uint16_t)id);
    int megas = 0;
    for (int k = 0; k < sp->nforms; k++) {
      const char* fk = pr_forms[sp->form0 + k].form_key;
      if (strcmp(fk, "mega") && strcmp(fk, "mega-z")) continue;
      char want[32];
      snprintf(want, sizeof want, "%d-%s", id, fk);
      expect(id, k, MG_FEMALE, want);
      expect(id, k, MG_MALE, want);
      megas++;
    }
    assert(megas >= 1);
    mega_z_seen += megas;
  }
  expect(25, 0, MG_FEMALE, "25");      /* Pikachu is not on the list: the plain icon even for a female */
  expect(25, 0, MG_MALE, "25");
  assert(mega_z_seen >= 5);
  printf("icon_female_test: %d checks, 0 failures\n", checks);
  return 0;
}

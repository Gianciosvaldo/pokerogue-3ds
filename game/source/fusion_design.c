/* fusion_design: see fusion_design.h */
#include "fusion_design.h"

#include <stdlib.h>
#include <string.h>

#include "game_settings.h"
#include "ifpak.h"
#include "pr_enums.h"
#include "save.h"

#define FILE_NAME "designs"
#define TAG_OWN 0xFFFFFFFFu /* PokeRogue's sprite; a design's tag is ASCII letters, a form's has the top bit set (if_pack.py) */

#define TAG_SCHOOL 's' /* the design named "...s" (porygon.wishiwashis.png) is the School form's picture, when the second half is Wishiwashi */

/* the file is these, oldest choice first */
typedef struct {
  uint16_t head, body;
  uint8_t head_form, body_form; /* 0, or a Mega, Primal or Gigantamax form */
  uint8_t shiny, zero;          /* either half */
  uint32_t tag;
} entry;
_Static_assert(sizeof(entry) == 12, "the file's record");

static entry E[FDES_MAX];
static int n_entries;
static bool loaded;

void fdes_reset(void) {
  n_entries = 0;
  loaded = false;
}

static void load(void) {
  if (loaded) return;
  loaded = true;
  char* d = NULL;
  size_t len = 0;
  if (save_read(FILE_NAME, &d, &len, NULL) != SAVE_OK) return;
  if (len % sizeof(entry) == 0 && len <= sizeof E) {
    memcpy(E, d, len);
    n_entries = (int)(len / sizeof(entry));
  }
  free(d);
}

static bool is_shiny(const menu_mon* m) { return m->shiny || m->fusion_shiny; }

static int find(const menu_mon* m) {
  load();
  for (int i = 0; i < n_entries; i++)
    if (E[i].head == m->species && E[i].body == m->fusion_species && E[i].head_form == m->form && E[i].body_form == m->fusion_form &&
        E[i].shiny == is_shiny(m)) return i;
  return -1;
}

/* a form for good that Infinite Fusion's artists draw too */
static bool big(uint16_t species, uint8_t form) {
  static const char* const starts[] = {"mega", "primal", "gigantamax"};
  const char* key = form ? menu_form_key(species, form) : "";
  for (size_t i = 0; i < sizeof starts / sizeof starts[0]; i++)
    if (!strncmp(key, starts[i], strlen(starts[i]))) return true;
  return false;
}

bool fdes_pair(const menu_mon* m, uint16_t* head, uint16_t* body) {
  const bool reverse = !ifpak_has(m->species, m->fusion_species) && ifpak_has(m->fusion_species, m->species);
  *head = reverse ? m->fusion_species : m->species;
  *body = reverse ? m->species : m->fusion_species;
  return reverse;
}

bool fdes_custom_art(int species, int form, int fusion_species, int fusion_form) {
  if (!ifpak_open_default()) return true; /* no pack: nothing to choose among, and fusions stay as they are */
  return !form && !fusion_form && ifpak_has((uint16_t)species, (uint16_t)fusion_species);
}

static bool design_tag(const menu_mon* m, int design, uint32_t* tag) {
  uint16_t head, body;
  fdes_pair(m, &head, &body);
  return ifpak_tag(head, body, design, tag);
}

bool fdes_applies(const menu_mon* m) {
  if (!m->fusion || !m->fusion_species) return false;
  if ((m->form && !big(m->species, m->form)) || (m->fusion_form && !big(m->fusion_species, m->fusion_form))) return false;
  if (!gset_fusion_sprites() || !ifpak_open_default()) return false;
  uint16_t head, body;
  fdes_pair(m, &head, &body);
  return ifpak_has(head, body) && (!m->shiny || ifpak_has_shiny(m->species)) && (!m->fusion_shiny || ifpak_has_shiny(m->fusion_species));
}

static bool is_big(const menu_mon* m) { return big(m->species, m->form) || big(m->fusion_species, m->fusion_form); }

bool fdes_has_choice(const menu_mon* m) { return fdes_applies(m); }

/* The School design of a pair whose second half is Wishiwashi schooling right now, -1 when there is none to show. Infinite Fusion has no
 * Wishiwashi, so a design named "s" is one the player added for it */
static int school_design(const menu_mon* m) {
  if (!m->fusion || m->fusion_species != SPECIES_ID_WISHIWASHI || !m->fusion_form ||
      strcmp(menu_form_key(m->fusion_species, m->fusion_form), "school"))
    return -1;
  if ((m->form && !big(m->species, m->form)) || !gset_fusion_sprites() || !ifpak_open_default()) return -1;
  if ((m->shiny && !ifpak_has_shiny(m->species)) || (m->fusion_shiny && !ifpak_has_shiny(m->fusion_species))) return -1;
  uint32_t tag;
  for (int d = 0; ifpak_tag(m->species, m->fusion_species, d, &tag); d++)
    if (tag == TAG_SCHOOL) return d;
  return -1;
}

/* a pair that only has its School picture: not one to show while it is Solo */
static bool school_only(const menu_mon* m) {
  uint32_t tag;
  return m->fusion_species == SPECIES_ID_WISHIWASHI && design_tag(m, 0, &tag) && tag == TAG_SCHOOL;
}

/* what it is drawn with when nothing was chosen for it: a shiny follows the one that is not */
static int by_default(const menu_mon* m) {
  uint16_t head, body;
  if (!is_shiny(m)) return is_big(m) || fdes_pair(m, &head, &body) || school_only(m) ? FDES_OWN : 0;
  menu_mon plain = *m;
  plain.shiny = plain.fusion_shiny = false;
  return fdes_current(&plain);
}

int fdes_current(const menu_mon* m) {
  const int i = find(m);
  if (i < 0) return by_default(m);
  if (E[i].tag == TAG_OWN) return FDES_OWN;
  uint32_t tag;
  for (int d = 0; design_tag(m, d, &tag); d++)
    if (tag == E[i].tag) return d;
  return by_default(m);
}

uint32_t fdes_snapshot(const menu_mon* m) {
  if (school_design(m) >= 0) return TAG_SCHOOL;
  if (!fdes_applies(m)) return TAG_OWN;
  const int d = fdes_current(m);
  uint32_t tag;
  return d != FDES_OWN && design_tag(m, d, &tag) ? tag : TAG_OWN;
}

int fdes_from_snapshot(const menu_mon* m, uint32_t snap) {
  if (snap == TAG_OWN || !m->fusion || !m->fusion_species) return FDES_OWN;
  if (!gset_fusion_sprites()) return FDES_OWN; /* the player asked for no Infinite Fusion pictures: this is not a place to show one */
  if (!ifpak_open_default()) return FDES_GONE;
  uint32_t tag;
  for (int d = 0; design_tag(m, d, &tag); d++)
    if (tag == snap) return d;
  return FDES_GONE;
}

int fdes_shown(const menu_mon* m) {
  const int school = school_design(m);
  const int now = school >= 0 ? school : fdes_applies(m) ? fdes_current(m) : FDES_OWN;
  if (!m->design_fixed) return now;
  const int then = fdes_from_snapshot(m, m->design_tag);
  return then != FDES_GONE ? then : now;
}

bool fdes_choose(const menu_mon* m, int design) {
  const int none = by_default(m);
  uint32_t tag = TAG_OWN;
  if (design == FDES_OWN ? !fdes_applies(m) : !design_tag(m, design, &tag)) return false;
  int i = find(m);
  if (i < 0 ? design == none : E[i].tag == tag && design != none) return true; /* nothing changes */
  if (i < 0 && n_entries == FDES_MAX) i = 0;
  if (i >= 0) {
    memmove(&E[i], &E[i + 1], (size_t)(n_entries - i - 1) * sizeof(entry));
    n_entries--;
  }
  if (design != none) E[n_entries++] = (entry){m->species, m->fusion_species, m->form, m->fusion_form, is_shiny(m), 0, tag};
  return save_write(FILE_NAME, E, (size_t)n_entries * sizeof(entry)) == SAVE_OK;
}

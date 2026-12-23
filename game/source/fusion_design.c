/* fusion_design: see fusion_design.h */
#include "fusion_design.h"

#include <stdlib.h>
#include <string.h>

#include "game_settings.h"
#include "ifpak.h"
#include "save.h"

#define FILE_NAME "designs"

/* the file is these, oldest choice first */
typedef struct {
  uint16_t head, body;
  uint32_t tag;
} entry;
_Static_assert(sizeof(entry) == 8, "the file's record");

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

static int find(uint16_t head, uint16_t body) {
  load();
  for (int i = 0; i < n_entries; i++)
    if (E[i].head == head && E[i].body == body) return i;
  return -1;
}

bool fdes_applies(const menu_mon* m) {
  if (!m->fusion || !m->fusion_species || m->form || m->fusion_form || m->shiny || m->fusion_shiny) return false;
  return gset_fusion_sprites() && ifpak_open_default() && ifpak_has(m->species, m->fusion_species);
}

bool fdes_has_choice(const menu_mon* m) { return fdes_applies(m) && ifpak_designs(m->species, m->fusion_species) > 1; }

int fdes_current(uint16_t head, uint16_t body) {
  const int i = find(head, body);
  if (i < 0) return 0;
  uint32_t tag;
  for (int d = 0; ifpak_tag(head, body, d, &tag); d++)
    if (tag == E[i].tag) return d;
  return 0;
}

bool fdes_choose(uint16_t head, uint16_t body, int design) {
  uint32_t tag;
  if (!ifpak_tag(head, body, design, &tag)) return false;
  int i = find(head, body);
  if (i < 0 ? design == 0 : E[i].tag == tag && design != 0) return true; /* nothing changes */
  if (i < 0 && n_entries == FDES_MAX) i = 0;
  if (i >= 0) {
    memmove(&E[i], &E[i + 1], (size_t)(n_entries - i - 1) * sizeof(entry));
    n_entries--;
  }
  if (design != 0) E[n_entries++] = (entry){head, body, tag};
  return save_write(FILE_NAME, E, (size_t)n_entries * sizeof(entry)) == SAVE_OK;
}

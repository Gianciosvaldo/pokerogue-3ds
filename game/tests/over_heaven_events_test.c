/* DIO Over Heaven in the battle screen's events (battle_events.c): battle-core's PR_EV_OVER_HEAVEN (his side's second faint turns the fight
 * into a double) gives one BEV_OVER_HEAVEN with its battler, where it came in the stream; battle_view says the line and makes two foe columns.
 * Host consistency of the converter (custom content, no upstream counterpart). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "battle_events.h"
#include "battle_setup.h"
#include "battle_view.h"
#include "pr/battle.h"
#include "pr/engine.h"
#include "pr/events.h"
#include "pr_enums.h"

const char* i18n_language(void) { return "en"; }
const char* i18n_species_name(int id) {
  static char name[32];
  snprintf(name, sizeof name, "Species_%d", id);
  return name;
}
char* pak_read(const char* key, size_t* len) {
  (void)key;
  if (len) *len = 0;
  return NULL;
}
void bv_play(const bv_event* ev, int n, void (*on_done)(void*), void* arg) { (void)ev; (void)n; (void)on_done; (void)arg; }

static int checks;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "over heaven events FAIL line %d: %s\n", __LINE__, #x); exit(1); } checks++; } while (0)

static pr_event event(int type, int battler) {
  pr_event e;
  memset(&e, 0, sizeof e);
  e.type = type;
  e.battler = (int8_t)battler;
  e.target = -1;
  e.value = 1;
  e.field[2] = (pr_event_field){.species = SPECIES_ID_NECROZMA, .hp = 0, .max_hp = 300, .visible = true, .party_slot = 1};
  return e;
}

int main(void) {
  static bs_battle b;
  bs_begin(&b, BIOME_ID_END, 6, "over_heaven_events");
  be_view v;
  bv_event out[32];
  pr_event ev[3];
  memset(&v, 0, sizeof v);
  ev[0] = event(PR_EV_OVER_HEAVEN, 2);
  ev[1] = event(PR_EV_DOUBLE_START, -1);   /* the player's side goes to two columns after it (ToggleDoublePositionPhase) */
  ev[2] = event(PR_EV_OVER_HEAVEN, 3);
  const int n = be_convert_events(&b.bt, ev, 3, false, &v, out, 32);
  int k = 0, at[2] = {-1, -1}, doubles = -1;
  for (int i = 0; i < n; i++) {
    if (out[i].type == BEV_OVER_HEAVEN) {
      CHECK(k < 2 && out[i].battler == (k ? 3 : 2));
      at[k++] = i;
    }
    if (out[i].type == BEV_DOUBLES) doubles = i;
  }
  CHECK(k == 2 && doubles > at[0] && doubles < at[1]);
  printf("over heaven events: %d checks, 0 failed\n", checks);
  return 0;
}

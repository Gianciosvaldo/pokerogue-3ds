/* See egsummary_model.h. */
#include "egsummary_model.h"

#include <stdio.h>
#include <string.h>

#include "pr_data.h"

#define SP_PHIONE 489
#define SP_MANAPHY 490
#define DEX_NON_SHINY 1u
#define DEX_SHINY 2u
#define DEX_MALE 4u
#define DEX_DEFAULT_VARIANT_SHIFT 4 /* 1 << (variant + 4) */
#define DEX_DEFAULT_FORM 128u       /* the form bit is 128 << formIndex */
#define MAX_STARTER_CANDY_COUNT 9999
#define FORM_CUTOFF 16 /* PokemonInfoContainer.numCharsBeforeCutoff */

static uint64_t form_bit(int form) { return form >= 0 && form < 56 ? (uint64_t)DEX_DEFAULT_FORM << form : 0; }

/* HatchedPokemonContainer.updateAndAnimate and showHatchInfo both ask: is this shiny / variant new to the player */
static bool new_shiny_or_variant(const esm_hatch* h) {
  const uint64_t shiny_bit = 1u << (h->shiny ? 1 : 0);
  const uint64_t variant_bit = (uint64_t)1 << (h->variant + DEX_DEFAULT_VARIANT_SHIFT);
  return (shiny_bit & h->caught_before) == 0 || (variant_bit & h->caught_before) == 0;
}

static bool new_form(const esm_hatch* h) { return (form_bit(h->form) & h->caught_before) == 0; }

void esm_icon_of(const esm_hatch* h, esm_icon* o) {
  o->shiny = h->shiny;
  o->egg_move = h->egg_move_unlocked;
  o->hidden_ability = h->ability_index == 2;
  o->owned = h->caught_before == 0 || new_form(h);
  o->animate = h->caught_before == 0 || new_shiny_or_variant(h) || new_form(h);
}

void esm_order(const esm_hatch* h, int n, int* order) {
  /* a stable insertion sort (JavaScript's Array.sort is stable) */
  for (int i = 0; i < n; i++) order[i] = i;
  for (int i = 1; i < n; i++) {
    const int cur = order[i];
    int j = i - 1;
    while (j >= 0) {
      const esm_hatch* prev = &h[order[j]];
      const esm_hatch* c = &h[cur];
      const bool after = prev->tier > c->tier || (prev->tier == c->tier && prev->species > c->species);
      if (!after) break;
      order[j + 1] = order[j];
      j--;
    }
    order[j + 1] = cur;
  }
}

/* the number of UTF-16 units the string would have in JavaScript (the names are BMP text) */
static int js_length(const char* s) {
  int n = 0;
  for (; *s; s++)
    if (((unsigned char)*s & 0xC0) != 0x80) n++;
  return n;
}

/* the first `chars` characters of s */
static void take_chars(char* out, size_t cap, const char* s, int chars) {
  size_t o = 0;
  int seen = 0;
  for (; *s && o + 1 < cap; s++) {
    if (((unsigned char)*s & 0xC0) != 0x80) {
      if (seen == chars) break;
      seen++;
    }
    out[o++] = *s;
  }
  out[o] = 0;
}

static bool root_has_ability(const esm_hatch* h, int attr_bit_index) {
  /* Pokemon.hasSameAbilityInRootForm: the root's ability at that slot is the one this Pokemon has */
  return h->root_ability[attr_bit_index] == h->root_ability[h->ability_index];
}

static bool player_has_ability_of_starter(const esm_hatch* h) {
  const uint32_t a = h->ability_attr_before;
  if ((a & 1) && root_has_ability(h, 0)) return true;
  if ((a & 2) && root_has_ability(h, 1)) return true;
  return (a & 4) && root_has_ability(h, 2);
}

/* getNatureName(nature, true, false, false) */
static void nature_text(const esm_names* nm, int nature, char* out, size_t n) {
  int inc = -1, dec = -1;
  if (nature >= 0 && nature < PR_NATURE_COUNT) {
    for (int s = 1; s <= 5; s++) {
      const double m = pr_nature_mult[nature][s];
      if (m > 1) inc = s;
      else if (m < 1) dec = s;
    }
  }
  const char* name = nm->nature(nm->ud, nature);
  if (inc > 0 && dec > 0) snprintf(out, n, "%s\n(+%s/-%s)", name, nm->stat(nm->ud, inc), nm->stat(nm->ud, dec));
  else snprintf(out, n, "%s\n(-)", name);
}

void esm_info_of(const esm_hatch* h, const esm_names* nm, esm_info* o) {
  memset(o, 0, sizeof *o);
  const uint64_t caught = h->caught_before;

  o->dex_number = h->species % 2000;
  snprintf(o->name, sizeof o->name, "%s", nm->species(nm->ud, h->species));
  o->candy = h->candy;
  o->rainbow = h->candy >= MAX_STARTER_CANDY_COUNT;

  if (h->gender > -1) {
    o->gender_visible = true;
    o->gender = h->gender;
    o->gender_new = (((uint64_t)(1u << h->gender) * DEX_MALE) & caught) == 0;
  }

  const char* form = nm->form(nm->ud, h->species, h->form);
  if (form && form[0]) {
    o->form_visible = true;
    o->form_label_blue = new_form(h);
    if (js_length(form) > FORM_CUTOFF) {
      take_chars(o->form, sizeof o->form - 4, form, FORM_CUTOFF - 3);
      strcat(o->form, "...");
    } else {
      snprintf(o->form, sizeof o->form, "%s", form);
    }
  }

  snprintf(o->ability, sizeof o->ability, "%s", nm->ability(nm->ud, h->ability_id));
  o->ability_money = h->ability_index == 2;
  o->ability_label_blue = !player_has_ability_of_starter(h);

  nature_text(nm, h->nature, o->nature, sizeof o->nature);
  o->nature_label_blue = (h->nature_before & (1u << (h->nature + 1))) == 0;

  o->shiny = h->shiny;
  if (h->shiny) o->shiny_new = new_shiny_or_variant(h);
  else o->shiny_new = (caught & DEX_NON_SHINY) == 0 && (caught & DEX_SHINY) == DEX_SHINY; /* only shiny caught, no non-shiny */

  for (int i = 0; i < 6; i++) {
    o->iv[i].value = h->ivs[i];
    o->iv[i].perfect = h->ivs[i] == 31;
    if (caught == 0) o->iv[i].diff = ESM_NO_DIFF;
    else o->iv[i].diff = h->ivs_before[i] < h->ivs[i] ? h->ivs[i] - h->ivs_before[i] : -1;
  }

  for (int em = 0; em < 4; em++) {
    const bool has = h->egg_move[em] >= 0;
    const bool unlocked = has && (h->egg_moves_now & (1u << em)) != 0;
    o->egg_move[em].type = has ? nm->move_type(nm->ud, h->egg_move[em]) : -1;
    if (unlocked) {
      const bool was = (h->egg_moves_before & (1u << em)) != 0;
      snprintf(o->egg_move[em].label, sizeof o->egg_move[em].label, "%s%s", was ? "" : "(+) ", nm->move(nm->ud, h->egg_move[em]));
    } else {
      snprintf(o->egg_move[em].label, sizeof o->egg_move[em].label, "???");
    }
  }

  o->manaphy = h->species == SP_MANAPHY || h->species == SP_PHIONE;
  o->tier = h->tier;
}

/* ------------------------------------------------------------------ the screen's state */

static void update_grid(void* ud) {
  ess_state* s = (ess_state*)ud;
  const int offset = sg_item_offset(&s->grid);
  const int to_show = s->n - offset < ESS_ICONS ? s->n - offset : ESS_ICONS;
  for (int i = 0; i < ESS_ICONS; i++) {
    /* EggSummaryUiHandler.updatePokemonIcons: a shown icon bounces when its hatch is new, a hidden one stops */
    s->mode[i] = i < to_show && s->animate[i + offset] ? ESS_ANIM_PASSIVE : ESS_ANIM_NONE;
  }
}

static bool set_cursor(void* ud, int cursor) {
  ess_state* s = (ess_state*)ud;
  /* UiHandler.setCursor, then EggSummaryUiHandler.setCursor: when it moved, the old icon stops, the new one bounces and the panel shows the hatch */
  if (s->cursor == cursor) return false;
  const int last = s->cursor;
  s->cursor = cursor;
  if (last > -1) s->mode[last] = ESS_ANIM_NONE;
  s->mode[cursor] = ESS_ANIM_ACTIVE;
  s->detail = cursor + sg_item_offset(&s->grid);
  return true;
}

static void update_detail(void* ud, int index) { ((ess_state*)ud)->detail = index; }

void ess_open(ess_state* s, int n, const uint8_t* animate) {
  static const scroll_grid_hooks hooks = {set_cursor, update_grid, update_detail};
  memset(s, 0, sizeof *s);
  s->n = n;
  s->animate = animate;
  s->cursor = -1;
  sg_init(&s->grid, ESS_ROWS, ESS_COLS, &hooks, s);
  sg_set_total(&s->grid, n); /* setTotalElements, then updatePokemonIcons, then setCursor(0) */
  update_grid(s);
  set_cursor(s, 0);
}

bool ess_input(ess_state* s, sg_dir d) { return sg_input(&s->grid, d); }

int ess_cell_count(const ess_state* s) { return s->n < ESS_ICONS ? s->n : ESS_ICONS; }

int ess_cell_shown(const ess_state* s) {
  const int left = s->n - sg_item_offset(&s->grid);
  const int count = ess_cell_count(s);
  return left < count ? left : count;
}

int ess_cell_hatch(const ess_state* s, int cell) { return cell >= 0 && cell < ess_cell_shown(s) ? cell + sg_item_offset(&s->grid) : -1; }

bool ess_select_cell(ess_state* s, int cell) {
  if (ess_cell_hatch(s, cell) < 0) return false;
  s->grid.cursor = cell;
  return set_cursor(s, cell);
}

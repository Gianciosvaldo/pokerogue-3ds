/* The species page screen (see pokedexpage_screen.h): the state is pokedexpage_model.c's, this file looks up the words and draws. */
#include "pokedexpage_screen.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "challenge_select.h" /* chm_desc_scroll */
#include "egsummary_feed.h"
#include "gc/gacha.h"
#include "gm_enum_names.h"
#include "i18n.h"
#include "pokedex_fusions.h"
#include "pokedex_assets.h"
#include "pokedexpage_assets.h"
#include "pokedexpage_model.h"
#include "pokedexpage_text.h"
#include "pr/run.h"
#include "pr_data.h"
#include "screen_clip.h"
#include "starter_colors.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

#define TOP_W 400
#define TOP_H 240
#define SPR_X 100.0f
#define SPR_Y 104.0f
#define SPR_MAX_H 116.0f /* one species' form is taller (Mega Zygarde) */
#define FEET_Y 158.0f    /* where every species stands on the platform (lorenzo: one height for all) */
#define SPR_DELAY_MS 120.0f
#define INFO_X 214.0f
#define MENU_X 40
#define MENU_Y 6
#define MENU_W 240
#define WIDE_X 4             /* the biome and evolution lists */
#define WIDE_W 312
#define FONT_PX 96           /* TS_WINDOW and its shades, canvas px */
#define ROW_H 20
/* the menu's rows are closer than a list's: upstream's nine and the app's own "Fusions" under them (pokedex_fusions.h) */
#define MENU_ROW_H 18
#define MENU_ROWS (PDP_MENU + 1)
#define ROW_Y(i) (MENU_Y + 5 + (i) * MENU_ROW_H)
#define NOTE_Y 205      /* the line under a panel */
#define CARD_NOTE_Y 201 /* under the menu: above the second row of hints */
/* the panels */
#define LIST_Y 4
#define LIST_ROW_Y(i) (LIST_Y + 5 + (i) * ROW_H)
/* the window under a list for what the row under the cursor says */
#define DESC_BOX_Y 176
#define DESC_BOX_H 46
/* the ribbon tray: upstream's six columns, four rows of 32 px icons shown (a line with many types has up to seven) */
#define TRAY_COL_W 36
#define TRAY_ROW_H 34
#define TRAY_ROWS 4
#define TRAY_W (PDP_RIBBON_COLUMNS * TRAY_COL_W + 16)
#define TRAY_X ((320 - TRAY_W) / 2)
#define TRAY_CELL_X(i) (TRAY_X + 8 + ((i) % PDP_RIBBON_COLUMNS) * TRAY_COL_W)
#define TRAY_CELL_Y(row) (LIST_Y + 7 + (row) * TRAY_ROW_H)
#define TRAY_COUNT_Y 160
#define LEVEL_X (MENU_X + 46) /* the level's right edge in the level move list */
#define BOX_X 200            /* the move's box: the top screen's right window */
#define BAR_X 150
#define BAR_PX 0.6f /* a bar's width per point of a base stat (255 is the most) */
#define HINT_X 10
#define HINT_Y 224
#define HINT2_Y 213 /* the second row: the page's own buttons */
#define HINT_SPLIT 222 /* a tap above this (and below the note) is on the second row, from here down on the first */
/* the IV chart (upstream's StatsContainer, in the sprite's place): its corners are R from the centre, as upstream's scaled to this window */
#define CHART_CX SPR_X
#define CHART_CY SPR_Y
#define CHART_R 40.0f
#define BG_COLOR RR_RGBA(0x00, 0x68, 0x60, 255)

static const char* const MENU_KEYS[PDP_MENU] = {
    "pokedexUiHandler:menuBaseStats", "pokedexUiHandler:menuAbilities", "pokedexUiHandler:menuLevelMoves",
    "pokedexUiHandler:menuEggMoves",  "pokedexUiHandler:menuTmMoves",   "pokedexUiHandler:menuBiomes",
    "pokedexUiHandler:menuNatures",   "pokedexUiHandler:menuRibbons",   "pokedexUiHandler:menuEvolutions"};
static const char* const GROWTH_KEYS[6] = {"growth:erratic", "growth:fast", "growth:mediumFast", "growth:mediumSlow", "growth:slow", "growth:fluctuating"};
static const uint32_t VARIANT_TINT[3] = {0xf8c020, 0x20f8f0, 0xe81048}; /* getVariantTint */
static const char* const STAT_KEYS[6] = {"pokemonInfo:stat.hpShortened",    "pokemonInfo:stat.atkShortened",   "pokemonInfo:stat.defShortened",
                                         "pokemonInfo:stat.spatkShortened", "pokemonInfo:stat.spdefShortened", "pokemonInfo:stat.spdShortened"};
/* the menu entries that open something in this version (upstream MenuOptions) */
#define OPT_BASE_STATS 0
#define OPT_ABILITIES 1
#define OPT_LEVEL_MOVES 2
#define OPT_EGG_MOVES 3
#define OPT_TM_MOVES 4
#define OPT_BIOMES 5
#define OPT_NATURES 6
#define OPT_RIBBONS 7
#define OPT_EVOLUTIONS 8

typedef enum { PANEL_NONE, PANEL_STATS, PANEL_LIST, PANEL_RIBBONS, PANEL_CANDY } panel_kind;
enum { NOTE_NONE, NOTE_NO_EGG_MOVES, NOTE_NO_TMS, NOTE_NO_BIOMES, NOTE_NO_EVOLUTIONS, NOTE_NO_RIBBONS, NOTE_EGGS_FULL, NOTE_NOT_SAVED };

typedef enum { H_BACK, H_SHINY, H_FORM, H_GENDER, H_CANDY, H_COUNT } hint_id;
static const char* const HINT_TEXT[H_COUNT] = {"B: back", "R: shiny", "L: form", "ZL: gender", "SEL: candy"};
#define HINT_GENDER_SHORT "ZL: sex" /* when all five show: they would leave the screen */
/* the second row: the stat toggle, the back sprite and the neighbours (a card only) */
typedef enum { H2_STATS, H2_FLIP, H2_PREV, H2_NEXT, H2_COUNT } hint2_id;

static struct {
  pokedexpage_args args;
  pdp_state P;
  bool left;
  int note;      /* A on the menu: the line under it (NOTE_*) */
  bool on_fusions; /* the menu cursor is on "Fusions", below the model's last row (where the model's cursor stays) */
  int list_from; /* the menu entry the list came from */
  panel_kind panel;
  int stats[6], total;
  pdp_entry entries[PDP_ENTRIES];
  pdp_list list;
  uint8_t ribbons[PDP_RIBBONS];
  int n_ribbons, ribbon_at, ribbon_top; /* the tray's cursor, and the first row shown */
  pdp_candy candy[PDP_CANDIES];
  int n_candy, candy_at;
  int spr_form, spr_female, spr_shiny, spr_variant; /* the sprite the loaded one was made for */
  bool spr_tried, spr_ok;
  float spr_wait, spr_t0;
  pdp_nav nav; /* upstream's previousSpecies / previousStarterPreferences and filteredIndices: B returns to the pages left, Left / Right walk the list */
  bool spr_back; /* the sprite loaded is the back one */
  char desc[512]; /* what the window under the list says, and since when (a long one scrolls) */
  float desc_t0;
  bool desc_said; /* the window was drawn in the last frame */
} S;

/* ------------------------------------------------------------------ words */
static bool loc_exists(void* ud, const char* key) {
  (void)ud;
  return i18n_exists(key);
}
static const char* loc_text(void* ud, const char* key) {
  (void)ud;
  const char* t = i18n_raw(key);
  return t ? t : key;
}
static const esf_i18n LOCALE = {loc_exists, loc_text, NULL};

static const char* raw_or(const char* key, const char* fallback) {
  const char* t = i18n_raw(key);
  return t ? t : fallback;
}

/* "pokemonCategory:<species>Category", or the page's special texts for some forms */
static const char* category_text(int special) {
  char key[96], name[64];
  const uint16_t sp = S.P.species;
  switch (special) {
    case 1:
      snprintf(key, sizeof key, "pokemonCategory:mega%sCategory", sp == 160 ? "Feraligatr" : sp == 491 ? "Darkrai" : sp == 678 ? "Meowstic" : "Drampa");
      break;
    case 2: snprintf(key, sizeof key, "pokemonCategory:hoopaUnboundCategory"); break;
    case 3: snprintf(key, sizeof key, "pokemonCategory:calyrexRiderCategory"); break;
    case 4: snprintf(key, sizeof key, "pokemonCategory:palafinHeroCategory"); break;
    case 5: snprintf(key, sizeof key, "pokemonCategory:gimmighoulRoamingCategory"); break;
    default: snprintf(key, sizeof key, "pokemonCategory:%sCategory", gm_enum_camel(GM_E_SPECIES_ID, sp, name, sizeof name)); break;
  }
  return raw_or(key, "");
}

/* ------------------------------------------------------------------ input */
/* the cry setSpeciesDetails played during the last input or show(): one, the last (they would only sound over each other) */
static void play_cry(void) {
  if (S.P.n_cries <= 0) return;
  char key[48];
  ppa_cry_key(S.P.cries[S.P.n_cries - 1].species, S.P.cries[S.P.n_cries - 1].form, key, sizeof key);
  ui_play_sound(key);
}

static void press(pdp_button b) {
  const bool ok = pdp_input(&S.P, b);
  if (S.P.error) ui_play_error();
  else if (ok) ui_play_select();
  play_cry();
}

/* UP / DOWN on the menu: the model's nine rows and "Fusions" after the last, round in a circle */
static void menu_step(bool down) {
  const int at = S.P.v.menu_cursor;
  S.note = NOTE_NONE;
  if (S.on_fusions) {
    S.on_fusions = false;
    if (down) press(PDP_DOWN);
    else ui_play_select();
  } else if (down && at == PDP_MENU - 1) {
    S.on_fusions = true;
    ui_play_select();
  } else {
    S.on_fusions = !down && at == 0;
    press(down ? PDP_DOWN : PDP_UP);
  }
}

/* another page is up (the model has shown it): nothing of the last one stays but what the handler keeps */
static void page_changed(void) {
  S.panel = PANEL_NONE;
  S.note = NOTE_NONE;
  if (S.P.v.menu_cursor != PDP_MENU - 1) S.on_fusions = false;
  S.spr_tried = false; /* another species: its sprite is read, whatever its form */
  S.spr_wait = 0;
  play_cry();
}

/* LEFT and RIGHT: the species before or after this one in the list the page came from */
static void step_species(bool right) {
  const pdp_nav_result r = pdp_nav_step(&S.nav, &S.P, right);
  if (r == PDP_NAV_ERROR) {
    ui_play_error();
    return;
  }
  page_changed();
}

/* A on the menu: the entry's panel, or the error sound where upstream refuses (or this version has nothing to open) */
static void open_entry(void) {
  const int at = S.P.v.menu_cursor;
  if (S.on_fusions) {
    ui_play_select();
    pokedex_fusions_open(S.args.sys, S.P.species);
    return;
  }
  if (at == OPT_BASE_STATS) {
    if (pdp_base_stats(&S.P, S.stats, &S.total)) S.panel = PANEL_STATS;
  } else if (at == OPT_ABILITIES || at == OPT_NATURES || at == OPT_LEVEL_MOVES || at == OPT_EGG_MOVES || at == OPT_TM_MOVES) {
    const int n = at == OPT_ABILITIES     ? pdp_abilities(&S.P, S.entries)
                  : at == OPT_NATURES     ? pdp_natures(&S.P, S.entries)
                  : at == OPT_LEVEL_MOVES ? pdp_level_moves(&S.P, S.entries)
                  : at == OPT_EGG_MOVES   ? pdp_egg_moves(&S.P, S.entries)
                                          : pdp_tm_moves(&S.P, i18n_move_name, S.entries);
    if (n > 0) {
      pdp_list_open(&S.list, S.entries, n);
      S.list_from = at;
      S.panel = PANEL_LIST;
    } else if (at == OPT_EGG_MOVES && n == 0) {
      S.note = NOTE_NO_EGG_MOVES;
      ui_play_select(); /* upstream means to answer with its line */
      return;
    } else if (at == OPT_TM_MOVES && n == 0) {
      S.note = NOTE_NO_TMS; /* upstream's line, with the error sound */
    }
  } else if (at == OPT_BIOMES || at == OPT_EVOLUTIONS) {
    const int n = at == OPT_BIOMES ? pdp_biomes(&S.P, S.entries) : pdp_evolutions(&S.P, S.entries);
    if (n > 0) {
      pdp_list_open(&S.list, S.entries, n);
      S.list_from = at;
      S.panel = PANEL_LIST;
    } else if (n == 0) {
      S.note = at == OPT_BIOMES ? NOTE_NO_BIOMES : NOTE_NO_EVOLUTIONS; /* upstream's line, with the error sound */
    }
  } else if (at == OPT_RIBBONS) {
    const int n = pdp_ribbons(&S.P, S.ribbons);
    if (n >= 0) {
      S.n_ribbons = n;
      S.ribbon_at = S.ribbon_top = 0;
      S.panel = PANEL_RIBBONS;
    } else if (n == PDP_NO_RIBBONS) {
      S.note = NOTE_NO_RIBBONS; /* upstream's line, with the error sound */
    }
  }
  if (S.panel == PANEL_NONE) ui_play_error();
  else ui_play_select();
}

/* An entry of the evolution list: the other species' page, in the form the entry says (a form of the same species keeps the list, a species loses it) */
static void open_species(const pdp_entry* e) {
  pdp_nav_enter(&S.nav, &S.P, (uint16_t)e->id, e->source, e->kind == PDE_FORM);
  page_changed();
  ui_play_select();
}

static void close_panel(void) {
  S.panel = PANEL_NONE;
  ui_play_select();
}

/* the rows shown follow the tray's cursor */
static void tray_follow(void) {
  const int row = S.ribbon_at / PDP_RIBBON_COLUMNS;
  if (row < S.ribbon_top) S.ribbon_top = row;
  else if (row >= S.ribbon_top + TRAY_ROWS) S.ribbon_top = row - TRAY_ROWS + 1;
}

/* RibbonTray.processInput: the directions move the cursor without a sound, B closes, nothing else does anything */
static bool tray_input(ui_button b) {
  pdp_tray_dir dir;
  switch (b) {
    case BTN_UP: dir = PDP_TRAY_UP; break;
    case BTN_DOWN: dir = PDP_TRAY_DOWN; break;
    case BTN_LEFT: dir = PDP_TRAY_LEFT; break;
    case BTN_RIGHT: dir = PDP_TRAY_RIGHT; break;
    case BTN_ACTION: return true;
    case BTN_CANCEL: close_panel(); return true;
    default: return false;
  }
  S.ribbon_at = pdp_ribbon_move(S.ribbon_at, S.n_ribbons, dir);
  tray_follow();
  return true;
}

/* SELECT: the candy menu, where upstream opens it */
static void open_candy(void) {
  const int n = S.args.buy ? pdp_candies(&S.P, S.candy) : -1;
  S.note = NOTE_NONE;
  if (n < 0) {
    ui_play_error();
    return;
  }
  S.n_candy = n;
  S.candy_at = 0;
  S.panel = PANEL_CANDY;
  ui_play_select();
}

static void candy_refused(int note) {
  S.note = note;
  ui_play_error();
}

/* The purchase at the cursor, the profile written before and after it; one that cannot be written is undone. */
static void candy_choose(void) {
  const pdp_candy c = S.candy[S.candy_at];
  S.note = NOTE_NONE;
  if (c.kind == PDP_CANDY_CANCEL) {
    close_panel();
    return;
  }
  gc_system* sys = S.args.buy;
  if (!c.lit) {
    ui_play_error();
    return;
  }
  if (c.kind == PDP_CANDY_EGG && sys->n_eggs >= 99) {
    candy_refused(NOTE_EGGS_FULL);
    return;
  }
  if (!S.args.save(S.args.arg)) { /* what was already waiting to be written goes first, so that the undo is only the purchase's */
    candy_refused(NOTE_NOT_SAVED);
    return;
  }
  const uint16_t st = pdp_candy_starter(&S.P);
  const gc_starter_entry before = sys->starters[st];
  const int eggs = sys->n_eggs;
  gc_egg egg_before = {0};
  if (eggs >= 0 && eggs < GC_MAX_EGGS) egg_before = sys->eggs[eggs];
  uint8_t* pity = gc_system_starter_pity(sys, st);
  uint8_t pity_before[2] = {0, 0};
  if (pity) memcpy(pity_before, pity, sizeof pity_before);
  bool ok;
  if (c.kind == PDP_CANDY_PASSIVE) ok = gc_system_buy_starter_unlock(sys, st, false);
  else if (c.kind == PDP_CANDY_REDUCTION) ok = gc_system_buy_starter_reduction(sys, st);
  else {
    gc_gacha_ctx ctx = {0};
    pr_seedstr seed;
    char key[80];
    const time_t now = time(NULL);
    snprintf(key, sizeof key, "species-egg-%u-%u-%u-%d", (unsigned)st, (unsigned)ui_frame(), (unsigned)now, eggs);
    pr_seed_from_ascii(&seed, key);
    pr_rng_sow(&ctx.entropy, &seed);
    ctx.timestamp_ms = now > 0 ? (uint64_t)now * 1000 : 0;
    ok = gc_system_buy_species_egg(sys, st, &ctx, NULL);
  }
  if (!ok) {
    ui_play_error();
    return;
  }
  if (!S.args.save(S.args.arg)) {
    sys->starters[st] = before;
    sys->n_eggs = eggs;
    if (eggs >= 0 && eggs < GC_MAX_EGGS) sys->eggs[eggs] = egg_before;
    if (pity) memcpy(pity, pity_before, sizeof pity_before);
    candy_refused(NOTE_NOT_SAVED);
    return;
  }
  /* the page again from the profile (setSpeciesDetails: the stats view and the back sprite stay), the menu where it was */
  const pdp_prefs kept = S.P.saved;
  const int row = S.P.v.menu_cursor;
  pdp_carry carry;
  pdp_carry_of(&S.P, &carry);
  pdp_open_carry(&S.P, S.args.sys, S.P.species, &kept, &carry);
  while (S.P.v.menu_cursor != row) pdp_input(&S.P, PDP_DOWN);
  play_cry();
  close_panel();
}

static bool candy_input(ui_button b) {
  switch (b) {
    case BTN_UP:
    case BTN_DOWN:
      S.candy_at = (S.candy_at + (b == BTN_DOWN ? 1 : S.n_candy - 1)) % S.n_candy;
      S.note = NOTE_NONE;
      ui_play_select();
      return true;
    case BTN_ACTION: candy_choose(); return true;
    case BTN_CANCEL:
      S.note = NOTE_NONE;
      close_panel();
      return true;
    default: return false;
  }
}

/* a button while a panel is up; the card's own buttons do nothing then */
static bool panel_input(ui_screen* s, ui_button b) {
  (void)s;
  if (S.panel == PANEL_STATS) {
    if (b == BTN_ACTION || b == BTN_CANCEL) {
      S.panel = PANEL_NONE;
      return true; /* upstream makes no sound here */
    }
    if (b != BTN_UP && b != BTN_DOWN) return false;
    S.panel = PANEL_NONE; /* Up / Down close it and move the menu */
    menu_step(b == BTN_DOWN);
    return true;
  }
  if (S.panel == PANEL_RIBBONS) return tray_input(b);
  if (S.panel == PANEL_CANDY) return candy_input(b);
  switch (b) {
    case BTN_UP:
    case BTN_DOWN:
      pdp_list_move(&S.list, b == BTN_DOWN);
      ui_play_select();
      return true;
    case BTN_ACTION: {
      const pdp_entry* e = &S.entries[S.list.scroll + S.list.cursor];
      if (e->kind == PDE_PREVO || e->kind == PDE_EVO || e->kind == PDE_FORM) {
        const pdp_entry chosen = *e;
        open_species(&chosen);
      } else if (e->kind == PDE_CANCEL)
        close_panel();
      else
        ui_play_error(); /* an ability, a nature or a biome is only looked at */
      return true;
    }
    case BTN_CANCEL: close_panel(); return true;
    default: return false;
  }
}

static bool pp_input(ui_screen* s, ui_button b) {
  if (S.left) return true;
  if (S.panel != PANEL_NONE) return panel_input(s, b);
  switch (b) {
    case BTN_UP:
    case BTN_DOWN: menu_step(b == BTN_DOWN); return true;
    case BTN_CYCLE_SHINY: press(PDP_CYCLE_SHINY); return true;
    case BTN_CYCLE_FORM: press(PDP_CYCLE_FORM); return true;
    case BTN_CYCLE_GENDER: press(PDP_CYCLE_GENDER); return true;
    case BTN_CYCLE_TERA: press(PDP_TOGGLE_STATS); return true; /* X: the IV chart in the sprite's place */
    case BTN_CYCLE_ABILITY: press(PDP_TOGGLE_BACK); return true; /* ZR: the back sprite */
    case BTN_LEFT: step_species(false); return true;
    case BTN_RIGHT: step_species(true); return true;
    case BTN_ACTION: open_entry(); return true;
    case BTN_STATS: open_candy(); return true;
    case BTN_CANCEL: {
      /* the stats view first; then the page the evolution list or Left / Right left; then the list */
      const pdp_nav_result r = pdp_nav_cancel(&S.nav, &S.P);
      if (r == PDP_NAV_SELECT) ui_play_select();
      else if (r == PDP_NAV_NOTHING) page_changed(); /* a page popped: upstream makes no sound */
      else {
        ui_play_select();
        S.left = true;
        if (S.args.on_exit) S.args.on_exit(S.args.arg);
      }
      return true;
    }
    default: return false;
  }
}

/* the hints that apply now, in order */
static int hints(const char* out[H_COUNT], hint_id id[H_COUNT]) {
  const bool card = S.panel == PANEL_NONE; /* a panel has only B */
  pdp_candy candy[PDP_CANDIES];
  const bool on[H_COUNT] = {true, card && S.P.v.can_shiny, card && S.P.v.can_form, card && S.P.v.can_gender, card && S.args.buy && pdp_candies(&S.P, candy) >= 0};
  int n = 0;
  for (int i = 0; i < H_COUNT; i++)
    if (on[i]) {
      out[n] = i == H_GENDER && on[H_SHINY] && on[H_FORM] && on[H_CANDY] ? HINT_GENDER_SHORT : HINT_TEXT[i];
      id[n++] = (hint_id)i;
    }
  return n;
}

/* the second row, on the card only: the stats view while the starter is caught, the back sprite, and the neighbours while the list has any */
static int hints2(const char* out[H2_COUNT], hint2_id id[H2_COUNT]) {
  int n = 0;
  if (S.panel != PANEL_NONE) return 0;
  const bool walks = !(S.nav.order && S.nav.n_order <= 1);
  const bool on[H2_COUNT] = {pdp_can_stats(&S.P), true, walks, walks};
  static const char* const TEXT[H2_COUNT] = {"X: IVs", "ZR: flip", "Left: prev", "Right: next"};
  for (int i = 0; i < H2_COUNT; i++)
    if (on[i]) {
      out[n] = i == H2_STATS && S.P.stats_mode ? "X: sprite" : TEXT[i];
      id[n++] = (hint2_id)i;
    }
  return n;
}

/* a tap on the bottom screen (physical px): a hint presses its button, a menu row moves the cursor onto it */
static bool pp_touch(ui_screen* s, float x, float y) {
  if (S.left) return true;
  if (y >= HINT2_Y - 4 && y < HINT_SPLIT && S.panel == PANEL_NONE) { /* the second row */
    const char* text[H2_COUNT];
    hint2_id id[H2_COUNT];
    const int n = hints2(text, id);
    const int h = hint_at(TS_INSTRUCTIONS_TEXT, HINT_X, text, n, x);
    if (h < 0) return false;
    static const ui_button B[H2_COUNT] = {BTN_CYCLE_TERA, BTN_CYCLE_ABILITY, BTN_LEFT, BTN_RIGHT};
    return pp_input(s, B[id[h]]);
  }
  if (y >= HINT_SPLIT) {
    const char* text[H_COUNT];
    hint_id id[H_COUNT];
    const int n = hints(text, id);
    const int h = hint_at(TS_INSTRUCTIONS_TEXT, HINT_X, text, n, x);
    if (h < 0) return false;
    static const ui_button B[H_COUNT] = {BTN_CANCEL, BTN_CYCLE_SHINY, BTN_CYCLE_FORM, BTN_CYCLE_GENDER, BTN_STATS};
    return pp_input(s, B[id[h]]);
  }
  if (S.panel == PANEL_STATS) return false;
  if (S.panel == PANEL_CANDY) {
    /* a tap on a row puts the cursor there; one on the row under it chooses it */
    if (x < MENU_X || x >= MENU_X + MENU_W || y < LIST_ROW_Y(0) || y >= LIST_ROW_Y(S.n_candy)) return false;
    const int row = (int)((y - (float)LIST_ROW_Y(0)) / ROW_H);
    if (row == S.candy_at) return candy_input(BTN_ACTION);
    S.candy_at = row;
    S.note = NOTE_NONE;
    ui_play_select();
    return true;
  }
  if (S.panel == PANEL_RIBBONS) {
    /* a tap on a shown ribbon puts the cursor on it */
    const float cx = x - TRAY_CELL_X(0), cy = y - TRAY_CELL_Y(0);
    if (cx < 0 || cx >= PDP_RIBBON_COLUMNS * TRAY_COL_W || cy < 0 || cy >= TRAY_ROWS * TRAY_ROW_H) return false;
    const int i = (S.ribbon_top + (int)(cy / TRAY_ROW_H)) * PDP_RIBBON_COLUMNS + (int)(cx / TRAY_COL_W);
    if (i >= S.n_ribbons || i == S.ribbon_at) return false;
    S.ribbon_at = i;
    ui_play_select();
    return true;
  }
  if (S.panel == PANEL_LIST) {
    /* a tap on a shown row puts the cursor there; one on the row under it chooses it, as A does */
    const bool wide = S.list_from == OPT_BIOMES || S.list_from == OPT_EVOLUTIONS;
    if (x < (wide ? WIDE_X : MENU_X) || x >= (wide ? WIDE_X + WIDE_W : MENU_X + MENU_W) || y < LIST_ROW_Y(0) || y >= LIST_ROW_Y(S.list.rows)) return false;
    const int row = (int)((y - (float)LIST_ROW_Y(0)) / ROW_H);
    if (S.list.header[S.list.scroll + row]) return false;
    if (row == S.list.cursor) return panel_input(s, BTN_ACTION);
    S.list.cursor = row;
    ui_play_select();
    return true;
  }
  if (x < MENU_X || x >= MENU_X + MENU_W || y < ROW_Y(0) || y >= ROW_Y(MENU_ROWS)) return false;
  const int row = (int)((y - (float)ROW_Y(0)) / MENU_ROW_H);
  if (row == (S.on_fusions ? PDP_MENU : S.P.v.menu_cursor)) return false;
  S.note = NOTE_NONE;
  S.on_fusions = row == PDP_MENU;
  const int to = S.on_fusions ? PDP_MENU - 1 : row;
  /* the model moves a step at a time, as the D-pad does */
  for (int i = 0; i < PDP_MENU && S.P.v.menu_cursor != to; i++) pdp_input(&S.P, to > S.P.v.menu_cursor ? PDP_DOWN : PDP_UP);
  ui_play_select();
  return true;
}

/* ------------------------------------------------------------------ the sprite */
static void pp_update(ui_screen* s, float dt) {
  (void)s;
  if (S.left) return;
  const pdp_view* v = &S.P.v;
  const int form = v->sprite_form > 0 ? v->sprite_form : 0, female = v->sprite_female == 1, shiny = v->sprite_shiny == 1,
            variant = v->sprite_variant > 0 ? v->sprite_variant : 0;
  const bool back = S.P.back_sprite;
  if (form != S.spr_form || female != S.spr_female || shiny != S.spr_shiny || variant != S.spr_variant || back != S.spr_back) {
    S.spr_form = form;
    S.spr_female = female;
    S.spr_shiny = shiny;
    S.spr_variant = variant;
    S.spr_back = back;
    S.spr_tried = false;
    S.spr_wait = 0;
  }
  if (S.spr_tried || !v->sprite_shown) return; /* the IV chart is up: no sprite is wanted */
  S.spr_wait += dt; /* a button held down does not read a sprite from the SD card at every step */
  if (S.spr_wait < SPR_DELAY_MS) return;
  S.spr_ok = ppa_sprite_load(S.P.species, form, female, shiny, variant, back);
  S.spr_tried = true;
  S.spr_t0 = ui_real_now();
}

static void pp_leave(ui_screen* s) {
  (void)s;
  ppa_sprite_free();
  S.spr_ok = false;
}

/* ------------------------------------------------------------------ drawing */
static rr_color rgb(uint32_t c) { return RR_RGBA((c >> 16) & 255, (c >> 8) & 255, c & 255, 255); }

/* a filled polygon, a row of pixels at a time (the app has no polygon primitive): each row is filled between the pairs of edges it crosses, so a corner pulled to
 * the middle leaves its notch empty as it does upstream */
static void fill_polygon(const float* px, const float* py, int n, rr_color c) {
  float y_min = py[0], y_max = py[0];
  for (int i = 1; i < n; i++) {
    if (py[i] < y_min) y_min = py[i];
    if (py[i] > y_max) y_max = py[i];
  }
  for (int y = (int)y_min; (float)y < y_max; y++) {
    const float yc = (float)y + 0.5f;
    float xs[8]; /* where the edges cross this row, in order */
    int k = 0;
    for (int i = 0; i < n && k < 8; i++) {
      const int j = (i + 1) % n;
      if ((py[i] <= yc && py[j] > yc) || (py[j] <= yc && py[i] > yc)) {
        const float x = px[i] + (yc - py[i]) * (px[j] - px[i]) / (py[j] - py[i]);
        int at = k++;
        while (at > 0 && xs[at - 1] > x) xs[at] = xs[at - 1], at--;
        xs[at] = x;
      }
    }
    for (int i = 0; i + 1 < k; i += 2)
      if (xs[i + 1] > xs[i]) rr_rect(xs[i], (float)y, xs[i + 1] - xs[i], 1, c);
  }
}

static void line(float x0, float y0, float x1, float y1, rr_color c) {
  const float dx = x1 - x0, dy = y1 - y0;
  const float len = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
  const int steps = (int)len + 1;
  for (int i = 0; i <= steps; i++) {
    const float t = (float)i / (float)steps;
    rr_rect(x0 + dx * t, y0 + dy * t, 1, 1, c);
  }
}

/* upstream's StatsContainer: the six IVs as a hexagon (each corner at its IV / 31 of the way out), the stat names round it with the values under them; not
 * animated (upstream grows the shape over a second) */
static void draw_chart(void) {
  static const float MULT[6][2] = {{0, -1}, {0.825f, -0.5f}, {0.825f, 0.5f}, {-0.825f, -0.5f}, {-0.825f, 0.5f}, {0, 1}};
  static const int ORDER[6] = {0, 1, 2, 5, 4, 3}; /* the vertices in drawing order: special attack and speed swapped */
  const uint8_t* iv = S.P.v.chart_ivs;
  float bx[6], by[6], vx[6], vy[6];
  bool all31 = true;
  for (int i = 0; i < 6; i++) {
    const int k = ORDER[i];
    bx[i] = CHART_CX + CHART_R * MULT[k][0];
    by[i] = CHART_CY + CHART_R * MULT[k][1];
    const float f = S.P.v.chart_set ? (float)iv[k] / 31.0f : 0.0f;
    vx[i] = CHART_CX + CHART_R * MULT[k][0] * f;
    vy[i] = CHART_CY + CHART_R * MULT[k][1] * f;
    if (iv[k] != 31) all31 = false;
  }
  fill_polygon(bx, by, 6, RR_RGBA(0xd8, 0xe0, 0xf0, 159)); /* 0xd8e0f0 at 0.625 */
  line(CHART_CX, CHART_CY - CHART_R, CHART_CX, CHART_CY + CHART_R, RR_RGBA(255, 255, 255, 255));
  line(CHART_CX - 0.825f * CHART_R, CHART_CY - 0.5f * CHART_R, CHART_CX + 0.825f * CHART_R, CHART_CY + 0.5f * CHART_R, RR_RGBA(255, 255, 255, 255));
  line(CHART_CX + 0.825f * CHART_R, CHART_CY - 0.5f * CHART_R, CHART_CX - 0.825f * CHART_R, CHART_CY + 0.5f * CHART_R, RR_RGBA(255, 255, 255, 255));
  fill_polygon(vx, vy, 6, all31 ? RR_RGBA(0xf8, 0xd0, 0x38, 191) : RR_RGBA(0x98, 0xd8, 0xa0, 191)); /* 0.75 */
  for (int i = 0; i < 6; i++) line(bx[i], by[i], bx[(i + 1) % 6], by[(i + 1) % 6], RR_RGBA(0x48, 0x40, 0x50, 255));
  /* the names and IVs in the window face (16 px, readable, as on the Egg Summary), not upstream's small hexagon style: on one line above the top
   * corner and below the bottom one, on two lines starting right of the right corners and ending left of the left ones, so no number lies on the shape */
  for (int st = 0; st < 6; st++) {
    const float side = MULT[st][0] > 0 ? 1.0f : MULT[st][0] < 0 ? -1.0f : 0.0f;
    const char* name = raw_or(STAT_KEYS[st], "");
    char val[8];
    snprintf(val, sizeof val, "%d", iv[st]);
    text_opts o = text_defaults();
    text_opts v = o;
    if (iv[st] == 31) { /* a perfect IV, in the summary's gold */
      v.color = text_color(TS_SUMMARY_GOLD, false);
      v.shadow = text_color(TS_SUMMARY_GOLD, true);
    }
    float x = CHART_CX + CHART_R * MULT[st][0] + 4.0f * side, y = CHART_CY + CHART_R * MULT[st][1];
    if (side != 0) {
      o.origin_x = v.origin_x = side > 0 ? 0.0f : 1.0f;
      text_draw(TS_WINDOW, x, y - 16.0f, name, &o);
      text_draw(TS_WINDOW, x, y, val, &v);
    } else {
      const float gap = 4.0f, wn = text_width(TS_WINDOW, name, &o), wv = text_width(TS_WINDOW, val, &v);
      x -= (wn + gap + wv) / 2.0f;
      y += MULT[st][1] < 0 ? -18.0f : 2.0f;
      text_draw(TS_WINDOW, x, y, name, &o);
      text_draw(TS_WINDOW, x + wn + gap, y, val, &v);
    }
  }
}

static void draw_left(void) {
  const pdp_view* v = &S.P.v;
  ui_window(8, 8, 184, 224, WIN_NORMAL);
  const rr_color tint = v->sprite_tint == PDP_SPRITE_CLEAR ? RR_RGBA(255, 255, 255, 255)
                        : v->sprite_tint == PDP_SPRITE_GREY ? RR_RGBA(0x80, 0x80, 0x80, 255)
                                                            : RR_RGBA(0, 0, 0, 255);
  if (v->chart_shown) draw_chart();
  else if (v->sprite_shown) { /* with the stats view up, neither sprite nor platform */
    ui_platform("plains", SPR_X, FEET_Y - 4); /* one platform for every species, at one height: the feet a little in front of its middle */
    /* the icon at twice its size while the sprite is not there (or the packs have none) */
    if (!(S.spr_tried && S.spr_ok && ppa_sprite_draw(SPR_X, FEET_Y, (uint32_t)(ui_real_now() - S.spr_t0), SPR_MAX_H, tint)))
      pxa_icon(S.P.species, SPR_X - 32, FEET_Y - 60, 2.0f, tint);
  }

  char t[64], dex[8];
  snprintf(dex, sizeof dex, "%04d", v->dex_number);
  i18n_t(t, sizeof t, "pokedexUiHandler:pokemonNumber", "dexNo", dex, NULL);
  text_draw(v->number_gold ? TS_SUMMARY_DEX_NUM_GOLD : TS_SUMMARY_DEX_NUM, 18, 14, t, NULL);
  if (v->category_shown) {
    text_opts o = text_defaults();
    o.origin_x = 1.0f;
    text_draw(TS_SUMMARY_GRAY, 182, 30, category_text(v->category_special), &o);
  }
  text_opts c = text_defaults();
  c.origin_x = 0.5f;
  const char* name = v->name_shown ? i18n_species_name(S.P.species) : "???";
  text_draw(TS_SUMMARY, SPR_X, 180, name ? name : "???", &c);
  if (v->gender >= 0) { /* right after the name, on its line: not on its own in the sprite's space */
    text_opts g = text_defaults();
    g.color = v->gender == 1 ? RR_RGBA(0xf8, 0x98, 0x90, 255) : RR_RGBA(0x40, 0xc8, 0xf8, 255);
    g.shadow = v->gender == 1 ? RR_RGBA(0x98, 0x40, 0x38, 255) : RR_RGBA(0x00, 0x60, 0x90, 255);
    text_draw(TS_SUMMARY, SPR_X + text_width(TS_SUMMARY, name ? name : "???", NULL) / 2 + 4, 180, v->gender == 1 ? "\xE2\x99\x80" : "\xE2\x99\x82", &g);
  }
  if (v->type1 >= 0) {
    const bool two = v->type2 >= 0;
    pxa_type(v->type1, SPR_X - (two ? 36 : 16), 206);
    if (two) pxa_type(v->type2, SPR_X + 4, 206);
  }
}

/* a candy, the part not yet earned towards the next one darkened from the top */
static void draw_candy(float x, float y) {
  const pdp_view* v = &S.P.v;
  uint32_t candy = 0xffffff, overlay = 0xffffff;
  starter_colors(S.P.starter_id, &candy, &overlay);
  rr_draw_opts o = RR_DEFAULT_OPTS;
  o.tint = rgb(candy);
  img_draw_opts("images/items", "candy", x, y, &o);
  o.tint = rgb(overlay);
  img_draw_opts("images/items", "candy_overlay", x, y, &o);
  const rr_frame* f = img_frame("images/items", "candy");
  if (f && v->candy_crop > 0) {
    rr_draw_opts d = RR_DEFAULT_OPTS;
    d.tint = RR_RGBA(0, 0, 0, 128);
    rr_draw_cropped(f, x, y, f->src_w, (int)(v->candy_crop * (float)f->src_h / 16.0f), &d);
  }
}

/* ---- the right box in pieces of upstream's egg_summary_bg, as on the Egg Summary: its dotted box, a title bar, grey rows under light bands ---- */
#define ART_EDGE RR_RGBA(0x18, 0x18, 0x18, 255)
#define ART_BAR RR_RGBA(0x49, 0x49, 0x49, 255)
#define ART_BAR_EDGE RR_RGBA(0x38, 0x38, 0x38, 255)
#define ART_ROWS RR_RGBA(0x7b, 0x7b, 0x7b, 255)
#define ART_BAND RR_RGBA(0x9b, 0x9b, 0x9b, 255)
#define ART_BULLET RR_RGBA(0xa8, 0x9d, 0x9d, 255)
#define ART_DOT RR_RGBA(0x61, 0xe3, 0xf3, 255)
#define R_X 204
#define R_Y 12
#define R_W 184
#define R_H 216
#define R_BAR_H 20
#define R_BAND_H 4
#define R_ROW_MAX 40
#define R_ICON_X (R_X + 30)         /* the centre of a row's icon */
#define R_END_X (R_X + R_W - 12)    /* the right edge of a row's number */

/* the darker pattern of upstream's box, repeated; plain where the picture is missing */
static void dark_pattern(int x, int y, int w, int h) {
  const rr_frame* bg = img_frame("images/ui/egg_summary_bg", NULL);
  if (!bg) {
    rr_rect((float)x, (float)y, (float)w, (float)h, RR_RGBA(0x76, 0x74, 0x74, 255));
    return;
  }
  for (int dy = 0; dy < h; dy += 165)
    for (int dx = 0; dx < w; dx += 192) {
      rr_frame f = *bg;
      f.x = (int16_t)(bg->x + 108);
      f.y = (int16_t)(bg->y + 8);
      f.w = f.src_w = (int16_t)(w - dx < 192 ? w - dx : 192);
      f.h = f.src_h = (int16_t)(h - dy < 165 ? h - dy : 165);
      f.off_x = f.off_y = 0;
      rr_draw(&f, (float)(x + dx), (float)(y + dy), &RR_DEFAULT_OPTS);
    }
}

/* a row with its bullet and the band under it */
static void art_row(int y, int h) {
  rr_rect(R_X, (float)y, R_W, (float)h, ART_ROWS);
  rr_rect(R_X + 5, (float)(y + h / 2) - 2, 4, 4, ART_BULLET);
  rr_rect(R_X, (float)(y + h), R_W, R_BAND_H, ART_BAND);
}

static void row_number(int y, int h, const char* t) {
  text_opts o = text_defaults();
  o.origin_x = 1.0f;
  text_draw(TS_WINDOW, R_END_X, (float)(y + h / 2 - 8), t, &o);
}

/* a picture centred on a row */
static void row_picture(const char* key, const char* frame, float cx, float cy, rr_color tint) {
  rr_draw_opts o = RR_DEFAULT_OPTS;
  o.origin_x = o.origin_y = 0.5f;
  o.tint = tint;
  img_draw_opts(key, frame, cx, cy, &o);
}

/* a shiny star. Upstream's atlas gives its second and third frames a trim offset of 15 and 30 px on a picture that is not trimmed: Phaser ignores it, this
 * port's renderer used it and drew neither star */
static void star(const char* frame, float cx, float cy, rr_color tint) {
  const rr_frame* whole = img_frame("images/ui/shiny_icons", frame);
  if (!whole) return;
  rr_frame f = *whole;
  f.off_x = f.off_y = 0;
  rr_draw_opts o = RR_DEFAULT_OPTS;
  o.origin_x = o.origin_y = 0.5f;
  o.tint = tint;
  rr_draw(&f, cx, cy, &o);
}

static void draw_right(void) {
  const pdp_view* v = &S.P.v;
  ui_window(200, 8, 192, 224, WIN_NORMAL);
  dark_pattern(R_X, R_Y, R_W, R_H);
  char t[96];
  int y = R_Y;
  if (v->growth >= 0 && v->growth < 6) {
    rr_rect(R_X, (float)y, R_W, 1, ART_EDGE);
    rr_rect(R_X, (float)y + 1, R_W, R_BAR_H - 2, ART_BAR);
    rr_rect(R_X, (float)y + R_BAR_H - 1, R_W, 1, ART_BAR_EDGE);
    rr_rect(R_X + 5, (float)y + 8, 4, 4, ART_DOT);
    text_draw(TS_WINDOW, R_X + 14, (float)y + 2, raw_or("pokedexUiHandler:growthRate", "Growth Rate:"), NULL);
    y += R_BAR_H;
    art_row(y, 24);
    text_draw(TS_WINDOW, R_X + 14, (float)y + 4, raw_or(GROWTH_KEYS[v->growth], ""), NULL);
    y += 24 + R_BAND_H;
  }
  char f[96] = "";
  if (v->form_shown && !v->form_blank) esf_form_text(S.P.species, v->form_text_of, &LOCALE, f, sizeof f);
  const bool form = f[0] != 0; /* most species have no form name: no empty row for them */
  const bool stars = v->icons[0] != PDP_ICON_HIDDEN || v->icons[1] != PDP_ICON_HIDDEN || v->icons[2] != PDP_ICON_HIDDEN || v->luck > 0;
  const int n = form + (v->uncaught != 0) + (v->caught_count >= 0) + (v->hatched_icon >= 0) + (v->candy >= 0) + stars;
  if (n == 0) return;
  int h = (R_Y + R_H - y) / n - R_BAND_H;
  if (h > R_ROW_MAX) h = R_ROW_MAX;
  if (form) {
    art_row(y, h);
    text_draw(TS_WINDOW, R_X + 14, (float)(y + h / 2 - 8), f, NULL);
    y += h + R_BAND_H;
  }
  /* uncaught: the model hides everything below */
  if (v->uncaught) {
    art_row(y, h);
    text_draw(TS_WINDOW, R_X + 14, (float)(y + h / 2 - 8), raw_or("pokedexUiHandler:uncaught", "Uncaught"), NULL);
    y += h + R_BAND_H;
  }
  if (v->caught_count >= 0) {
    art_row(y, h);
    row_picture("images/items", "pb", R_ICON_X, (float)(y + h / 2), RR_RGBA(255, 255, 255, 255));
    snprintf(t, sizeof t, "%d", v->caught_count);
    row_number(y, h, t);
    y += h + R_BAND_H;
  }
  if (v->hatched_icon >= 0) {
    char frame[16];
    if (v->hatched_icon == 4) snprintf(frame, sizeof frame, "manaphy");
    else snprintf(frame, sizeof frame, "%d", v->hatched_icon);
    art_row(y, h);
    rr_draw_opts o = RR_DEFAULT_OPTS;
    o.origin_x = 0.5f; /* the egg's own 13 x 14 px lie at (14, 14) of the 40 x 30 frame */
    o.origin_y = 0.7f;
    img_draw_opts("images/egg/egg_icons", frame, R_ICON_X, (float)(y + h / 2), &o);
    snprintf(t, sizeof t, "%d", v->hatched_count);
    row_number(y, h, t);
    y += h + R_BAND_H;
  }
  if (v->candy >= 0) {
    art_row(y, h);
    draw_candy(R_ICON_X - 16, (float)(y + h / 2) - 16);
    snprintf(t, sizeof t, "\xC3\x97%d", v->candy);
    row_number(y, h, t);
    y += h + R_BAND_H;
  }
  if (stars) {
    art_row(y, h);
    for (int i = 0; i < 3; i++) {
      if (v->icons[i] == PDP_ICON_HIDDEN) continue;
      char frame[16];
      snprintf(frame, sizeof frame, "%d", i);
      rr_color tint;
      if (v->icons[i] == PDP_ICON_BLACK) tint = RR_RGBA(0, 0, 0, 255);
      else if (v->icons[i] == PDP_ICON_GREY) tint = RR_RGBA(0x50, 0x50, 0x50, 255);
      else tint = rgb(VARIANT_TINT[i]);
      star(frame, R_ICON_X + 20.0f * (float)i, (float)(y + h / 2), tint);
    }
    if (v->luck > 0) {
      text_opts o = text_defaults();
      o.color = rgb(VARIANT_TINT[v->luck - 1]);
      snprintf(t, sizeof t, "%d", v->luck);
      text_opts l = text_defaults();
      l.origin_x = 1.0f;
      text_draw(TS_WINDOW, R_END_X - 14, (float)(y + h / 2 - 8), raw_or("common:luckIndicator", "Luck:"), &l);
      text_opts num = o;
      num.origin_x = 1.0f;
      text_draw(TS_LUCK_VALUE, R_END_X, (float)(y + h / 2 - 8), t, &num);
    }
  }
}

/* the move under a move list's cursor, or NULL (Cancel, a header, another list) */
static const pr_move* cursor_move(void) {
  if (S.panel != PANEL_LIST) return NULL;
  const pdp_entry* e = &S.entries[S.list.scroll + S.list.cursor];
  if (e->kind != PDE_MOVE || e->id <= 0 || e->id >= PR_MOVE_COUNT) return NULL;
  return &pr_moves[e->id];
}

/* upstream's MoveInfoOverlay: type and category, PP, power, accuracy and the effect */
static void draw_move_box(const pr_move* m) {
  ui_window(BOX_X, 8, 192, 224, WIN_NORMAL);
  char key[96], name[64], t[400];
  img_draw("images/types", gm_enum_lower(GM_E_POKEMON_TYPE, m->type, name, sizeof name), BOX_X + 36, 28, 0.5f, 0.5f);
  img_draw("images/categories", gm_enum_lower(GM_E_MOVE_CATEGORY, m->category, name, sizeof name), BOX_X + 80, 28, 0.5f, 0.5f);
  const int value[3] = {m->pp, m->power, m->accuracy};
  static const char* const LABEL[3] = {"fightUiHandler:pp", "fightUiHandler:power", "fightUiHandler:accuracy"};
  text_opts r = text_defaults();
  r.origin_x = 1.0f;
  for (int i = 0; i < 3; i++) {
    const float y = 44.0f + 16.0f * (float)i;
    text_draw(TS_WINDOW, BOX_X + 14, y, raw_or(LABEL[i], ""), NULL);
    if (value[i] >= 0) snprintf(t, sizeof t, "%d", value[i]);
    else snprintf(t, sizeof t, "---");
    text_draw(TS_WINDOW, BOX_X + 178, y, t, &r);
  }
  snprintf(key, sizeof key, "move:%s.effect", gm_enum_camel(GM_E_MOVE_ID, m->id, name, sizeof name));
  text_opts o = text_defaults();
  o.wrap_w = 168;
  o.max_lines = 9;
  text_draw(TS_WINDOW, BOX_X + 12, 100, i18n_t(t, sizeof t, key, NULL), &o);
}

/* "Can be taught via TM007 (Common)" */
static void tm_note(int move, char* out, size_t n) {
  static const char* const TIER[6] = {"modifier:tier.common", "modifier:tier.great",  "modifier:tier.ultra",
                                      "modifier:tier.rogue",  "modifier:tier.master", "modifier:tier.luxury"};
  static const char* const NAME[6] = {"Common", "Great", "Ultra", "Rogue", "Master", "Luxury"};
  int number, tier;
  out[0] = 0;
  if (!pdp_tm_info(move, &number, &tier) || tier > 5) return;
  char num[12], name[32];
  snprintf(num, sizeof num, "%03d", number);
  snprintf(name, sizeof name, "%s", raw_or(TIER[tier], NAME[tier]));
  i18n_t(out, (int)n, "pokedexUiHandler:tmMove", "number", num, "tier", name, NULL);
}

/* the line under a move list */
static void level_note(const pdp_entry* e, char* out, size_t n) {
  if (e->kind == PDE_CANCEL) {
    snprintf(out, n, "%s", raw_or("pokedexUiHandler:showLevelMoves", ""));
    return;
  }
  static const char* const KEY[5] = {"pokedexUiHandler:onlyEvolutionMove", "pokedexUiHandler:onlyRecallMove", "pokedexUiHandler:onStarterSelectMove",
                                     "pokedexUiHandler:prevoRelearnMove", "pokedexUiHandler:byLevelUpMove"};
  char level[12];
  snprintf(level, sizeof level, "%d", e->level);
  i18n_t(out, n, KEY[pdp_move_note(e)], "level", level, NULL);
}

/* "Adamant (+Atk/-SpAtk)", "Hardy (-)": getNatureName with its effects */
static void nature_line(int nature, char* out, size_t n) {
  char name[64], key[96];
  snprintf(key, sizeof key, "nature:%s", gm_enum_camel(GM_E_NATURE, nature, name, sizeof name));
  int up, down;
  pdp_nature_effect(nature, &up, &down);
  if (up < 0) snprintf(out, n, "%s (-)", raw_or(key, name));
  else {
    char shown[64]; /* raw_or's text can be the next call's buffer */
    snprintf(shown, sizeof shown, "%s", raw_or(key, name));
    char raised[64];
    snprintf(raised, sizeof raised, "%s", raw_or(STAT_KEYS[up + 1], ""));
    snprintf(out, n, "%s (+%s/-%s)", shown, raised, raw_or(STAT_KEYS[down + 1], ""));
  }
}

static void draw_stats(void) {
  ui_window(MENU_X, LIST_Y, MENU_W, 7 * ROW_H + 16, WIN_NORMAL);
  for (int i = 0; i < 6; i++) {
    const float y = (float)LIST_ROW_Y(i);
    char t[48];
    snprintf(t, sizeof t, "%s: %d", raw_or(STAT_KEYS[i], ""), S.stats[i]);
    text_draw(TS_WINDOW, MENU_X + 14, y + 2, t, NULL);
    rr_rect(BAR_X + 1, y + 8, (float)S.stats[i] * BAR_PX, 5, RR_RGBA(0x00, 0x68, 0x60, 255));
    rr_rect(BAR_X, y + 7, (float)S.stats[i] * BAR_PX, 5, RR_RGBA(0x66, 0xaa, 0x99, 255));
  }
  char t[64];
  snprintf(t, sizeof t, "%s: %d", raw_or("pokedexUiHandler:baseTotal", "Total"), S.total);
  text_draw(TS_SUMMARY_GOLD, MENU_X + 14, (float)LIST_ROW_Y(6) + 6, t, NULL);
}

/* A row's text, its font made smaller where it would leave the window */
static void row_text(text_style st, float x, float right, float y, const char* t) {
  text_opts o = text_defaults();
  const float w = text_width(st, t, &o), room = right - x;
  if (w > room) o.font_px = (int)(FONT_PX * room / w);
  text_draw(st, x, y, t, &o);
}

/* What the row under the cursor says, in a window of its own under the list: full-size words, two lines of them. A longer one scrolls up and back as the
 * challenge descriptions do. Nothing to say, no window. */
static void desc_box(const char* t) {
  if (!t[0]) return;
  S.desc_said = true;
  if (strncmp(t, S.desc, sizeof S.desc - 1)) {
    snprintf(S.desc, sizeof S.desc, "%s", t);
    S.desc_t0 = ui_now();
  }
  ui_window(4, DESC_BOX_Y, 312, DESC_BOX_H, WIN_NORMAL);
  text_opts o = text_defaults();
  o.wrap_w = 296;
  const float h = text_height(TS_WINDOW, S.desc, &o), overflow = h - (DESC_BOX_H - 10);
  /* in the middle of the window; a longer one from its top */
  const float y = overflow > 0 ? (float)(DESC_BOX_Y + 5) : (float)DESC_BOX_Y + (DESC_BOX_H - h) / 2;
  clip_rect(8, DESC_BOX_Y + 4, 304, DESC_BOX_H - 8);
  text_draw(TS_WINDOW, 12, y - chm_desc_scroll(overflow, ui_now() - S.desc_t0), S.desc, &o);
  clip_off();
}

static void draw_list(void) {
  /* the biome and evolution lists are wider: their rows are long */
  const bool wide = S.list_from == OPT_BIOMES || S.list_from == OPT_EVOLUTIONS;
  const float left = wide ? WIDE_X : MENU_X, width = wide ? WIDE_W : MENU_W;
  ui_window(left, LIST_Y, width, S.list.rows * ROW_H + 10, WIN_NORMAL);
  for (int row = 0; row < S.list.rows; row++) {
    const pdp_entry* e = &S.entries[S.list.scroll + row];
    char t[200], name[64], key[96];
    text_style st = TS_WINDOW;
    t[0] = 0;
    switch (e->kind) {
      case PDE_ABILITY:
        snprintf(t, sizeof t, "%s", i18n_ability_name(e->id));
        st = e->lit ? TS_SETTINGS_VALUE : TS_SHADOW_TEXT;
        break;
      case PDE_HIDDEN_HEADER:
        snprintf(t, sizeof t, "%s", raw_or("pokedexUiHandler:hidden", "Hidden:"));
        st = TS_SUMMARY_GOLD;
        break;
      case PDE_PASSIVE_HEADER:
        snprintf(t, sizeof t, "%s", raw_or("pokedexUiHandler:passive", "Passive:"));
        st = TS_SUMMARY_GOLD;
        break;
      case PDE_NATURE: nature_line(e->id, t, sizeof t); break;
      case PDE_COMMON_HEADER:
      case PDE_RARE_HEADER:
        snprintf(t, sizeof t, "%s", raw_or(e->kind == PDE_COMMON_HEADER ? "pokedexUiHandler:common" : "pokedexUiHandler:rare", ""));
        st = TS_SUMMARY_GOLD;
        break;
      case PDE_MOVE:
        snprintf(t, sizeof t, "%s", i18n_move_name(e->id));
        if (S.list_from == OPT_EGG_MOVES) st = e->lit ? TS_SETTINGS_VALUE : TS_SHADOW_TEXT;
        break;
      case PDE_BIOME: pdt_biome_label(e, &LOCALE, t, sizeof t); break;
      case PDE_PREVO_HEADER:
      case PDE_EVO_HEADER:
      case PDE_FORMS_HEADER:
        snprintf(t, sizeof t, "%s",
                 e->kind == PDE_PREVO_HEADER ? raw_or("pokedexUiHandler:prevolutions", "Prevolutions:")
                 : e->kind == PDE_EVO_HEADER ? raw_or("pokedexUiHandler:evolutions", "Evolutions:")
                                             : raw_or("pokedexUiHandler:forms", "Forms:"));
        st = TS_SUMMARY_GOLD;
        break;
      case PDE_PREVO:
      case PDE_EVO:
      case PDE_FORM:
        pdt_species_label(e, &LOCALE, t, sizeof t);
        if (!e->lit) st = TS_SHADOW_TEXT;
        break;
      default: snprintf(t, sizeof t, "%s", raw_or("menu:cancel", "Cancel")); break;
    }
    float x = left + 24;
    if (e->kind == PDE_MOVE && S.list_from == OPT_TM_MOVES && e->id < PR_MOVE_COUNT) {
      char type[24], frame[32];
      snprintf(frame, sizeof frame, "tm_%s", gm_enum_lower(GM_E_POKEMON_TYPE, pr_moves[e->id].type, type, sizeof type));
      rr_draw_opts o = RR_DEFAULT_OPTS;
      o.scale_x = o.scale_y = 0.5f;
      img_draw_opts("images/items", frame, x, (float)LIST_ROW_Y(row) + 2, &o);
      x += 20;
    }
    if (e->kind == PDE_MOVE && S.list_from == OPT_LEVEL_MOVES) {
      if (e->level > 0) {
        char level[12];
        snprintf(level, sizeof level, "%d", e->level);
        text_opts r = text_defaults();
        r.origin_x = 1.0f;
        text_draw(st, LEVEL_X, (float)LIST_ROW_Y(row) + 2, level, &r);
      }
      x = LEVEL_X + 8;
      if (e->source > 1) { /* from before evolving, or not by level */
        rr_draw_opts o = RR_DEFAULT_OPTS;
        o.scale_x = o.scale_y = 0.5f;
        img_draw_opts("images/items", "big_mushroom", MENU_X + MENU_W - 24, (float)LIST_ROW_Y(row) + 2, &o);
      }
    }
    if (wide) row_text(st, x, left + width - 8, (float)LIST_ROW_Y(row) + 2, t);
    else text_draw(st, x, (float)LIST_ROW_Y(row) + 2, t, NULL);
    /* the condition of the evolution or form change under the cursor, under the list */
    if (row == S.list.cursor && (e->kind == PDE_PREVO || e->kind == PDE_EVO || e->kind == PDE_FORM)) {
      char line[400];
      if (e->kind == PDE_FORM) pdt_form_text(e->ref, &LOCALE, line, sizeof line);
      else pdt_evolution_text(e->ref, &LOCALE, line, sizeof line);
      desc_box(line);
    }
    /* the description of the ability under the cursor, under the list */
    if (row == S.list.cursor && e->kind == PDE_ABILITY) {
      snprintf(key, sizeof key, "ability:%s.description", gm_enum_camel(GM_E_ABILITY_ID, e->id, name, sizeof name));
      desc_box(raw_or(key, ""));
    }
    if (row == S.list.cursor && (S.list_from == OPT_LEVEL_MOVES || (S.list_from == OPT_TM_MOVES && e->kind == PDE_MOVE))) {
      char line[200];
      if (S.list_from == OPT_TM_MOVES) tm_note(e->id, line, sizeof line);
      else level_note(e, line, sizeof line);
      desc_box(line);
    }
  }
  ui_cursor(left + 14, (float)LIST_ROW_Y(S.list.cursor) + ROW_H / 2);
}

static void draw_ribbons(void) {
  ui_window(TRAY_X, LIST_Y, TRAY_W, TRAY_ROWS * TRAY_ROW_H + 14, WIN_NORMAL);
  const int first = S.ribbon_top * PDP_RIBBON_COLUMNS;
  for (int i = first; i < S.n_ribbons && i < first + TRAY_ROWS * PDP_RIBBON_COLUMNS; i++) {
    const float x = (float)TRAY_CELL_X(i), y = (float)TRAY_CELL_Y(i / PDP_RIBBON_COLUMNS - S.ribbon_top);
    if (i == S.ribbon_at) rr_rect(x, y, TRAY_COL_W - 2, TRAY_ROW_H - 2, RR_RGBA(0x66, 0xaa, 0x99, 255));
    const char* icon = pdt_ribbon_icon(S.ribbons[i]);
    const int w = img_w("images/items", icon), h = img_h("images/items", icon), side = w > h ? w : h;
    rr_draw_opts o = RR_DEFAULT_OPTS;
    if (side > 0) o.scale_x = o.scale_y = 32.0f / (float)side; /* upstream draws each at one size, whatever its frame */
    img_draw_opts("images/items", icon, x + 2, y + 1, &o);
  }
  if (!S.n_ribbons) return;
  char count[24], key[96];
  snprintf(count, sizeof count, "%d / %d", S.ribbon_at + 1, S.n_ribbons);
  text_opts c = text_defaults();
  c.origin_x = 0.5f;
  text_draw(TS_INSTRUCTIONS_TEXT, 160, TRAY_COUNT_Y, count, &c);
  /* upstream asks for "ribbons:<key>", which the locale does not have, and so says the bare key; the description is under "achieved" */
  snprintf(key, sizeof key, "ribbons:achieved.%s", pdt_ribbon_key(S.ribbons[S.ribbon_at]));
  desc_box(raw_or(key, pdt_ribbon_key(S.ribbons[S.ribbon_at])));
}

/* upstream's option list: "×<candies> <what>", greyed when there are not enough */
static void draw_candy_menu(void) {
  ui_window(MENU_X, LIST_Y, MENU_W, S.n_candy * ROW_H + 10, WIN_NORMAL);
  for (int i = 0; i < S.n_candy; i++) {
    const pdp_candy* c = &S.candy[i];
    char t[128], what[96], cost[16];
    if (c->kind == PDP_CANDY_REDUCTION) {
      snprintf(cost, sizeof cost, "%.3g", c->value);
      i18n_t(what, sizeof what, "starterSelectUiHandler:reduceCost", "newCost", cost, NULL);
    } else
      snprintf(what, sizeof what, "%s",
               c->kind == PDP_CANDY_PASSIVE ? raw_or("pokedexUiHandler:unlockPassive", "Unlock Passive")
               : c->kind == PDP_CANDY_EGG   ? raw_or("pokedexUiHandler:sameSpeciesEgg", "Buy an Egg")
                                            : raw_or("menu:cancel", "Cancel"));
    if (c->kind == PDP_CANDY_CANCEL) snprintf(t, sizeof t, "%s", what);
    else snprintf(t, sizeof t, "\xC3\x97%d %s", c->cost, what);
    row_text(c->lit ? TS_WINDOW : TS_SHADOW_TEXT, MENU_X + 24, MENU_X + MENU_W - 8, (float)LIST_ROW_Y(i) + 2, t);
  }
  ui_cursor(MENU_X + 14, (float)LIST_ROW_Y(S.candy_at) + ROW_H / 2);
  if (S.note) {
    text_opts o = text_defaults();
    o.origin_x = 0.5f;
    text_draw(TS_INSTRUCTIONS_TEXT, 160, NOTE_Y,
              S.note == NOTE_EGGS_FULL ? raw_or("egg:tooManyEggs", "You have too many Eggs!") : "The profile could not be saved. Nothing was changed.", &o);
  }
}

static void draw_menu(void) {
  ui_window(MENU_X, MENU_Y, MENU_W, MENU_ROWS * MENU_ROW_H + 10, WIN_NORMAL);
  for (int i = 0; i < PDP_MENU; i++)
    text_draw(S.P.v.menu_dark[i] ? TS_SHADOW_TEXT : TS_WINDOW, MENU_X + 24, (float)ROW_Y(i) + 2, raw_or(MENU_KEYS[i], MENU_KEYS[i]), NULL);
  text_draw(TS_WINDOW, MENU_X + 24, (float)ROW_Y(PDP_MENU) + 2, "Fusions", NULL);
  ui_cursor(MENU_X + 14, (float)ROW_Y(S.on_fusions ? PDP_MENU : S.P.v.menu_cursor) + ROW_H / 2);
  if (S.note) {
    text_opts o = text_defaults();
    o.origin_x = 0.5f;
    text_draw(TS_INSTRUCTIONS_TEXT, 160, CARD_NOTE_Y,
              S.note == NOTE_NO_TMS      ? raw_or("pokedexUiHandler:noTmMoves", "This Pokemon can't learn any TM.")
              : S.note == NOTE_NO_RIBBONS ? raw_or("pokedexUiHandler:noRibbons", "This Pokemon doesn't have any ribbons.")
              : S.note == NOTE_NO_BIOMES ? raw_or("pokedexUiHandler:noBiomes", "This Pokemon is not in any biome.")
              : S.note == NOTE_NO_EVOLUTIONS ? raw_or("pokedexUiHandler:noEvolutions", "This Pokemon has no evolutions.")
                                         : raw_or("pokedexUiHandler:noEggMoves", "This Pokemon has no egg moves."),
              &o);
  }
}

static void draw_bottom(void) {
  if (!S.desc_said) S.desc[0] = 0; /* nothing was said last frame: the next words start from their top */
  S.desc_said = false;
  rr_rect(0, 0, 320, 240, BG_COLOR);
  if (S.panel == PANEL_STATS) draw_stats();
  else if (S.panel == PANEL_LIST) draw_list();
  else if (S.panel == PANEL_RIBBONS) draw_ribbons();
  else if (S.panel == PANEL_CANDY) draw_candy_menu();
  else draw_menu();
  const char* text[H_COUNT];
  hint_id id[H_COUNT];
  const int n = hints(text, id);
  for (int i = 0; i < n; i++) text_draw(TS_INSTRUCTIONS_TEXT, hint_x(TS_INSTRUCTIONS_TEXT, HINT_X, text, i), HINT_Y, text[i], NULL);
  const char* text2[H2_COUNT];
  hint2_id id2[H2_COUNT];
  const int n2 = hints2(text2, id2);
  for (int i = 0; i < n2; i++) text_draw(TS_INSTRUCTIONS_TEXT, hint_x(TS_INSTRUCTIONS_TEXT, HINT_X, text2, i), HINT2_Y, text2[i], NULL);
}

static void pp_draw(ui_screen* s, rr_screen which) {
  (void)s;
  if (which == RR_TOP) {
    if (!ui_space(UI_PHYS_TOP)) return;
    rr_rect(0, 0, TOP_W, TOP_H, BG_COLOR);
    draw_left();
    const pr_move* move = cursor_move();
    if (move) draw_move_box(move);
    else draw_right();
    return;
  }
  if (!ui_space(UI_PHYS_BOTTOM)) return;
  draw_bottom();
}

static ui_screen g_screen = {"pokedex-page", UI_FADE, NULL, pp_leave, NULL, pp_input, pp_update, pp_draw, NULL, pp_touch};

void pokedexpage_screen_open(const pokedexpage_args* a) {
  memset(&S, 0, sizeof S);
  S.args = *a;
  pdp_nav_open(&S.nav, a->order, a->n_order);
  pdp_open(&S.P, a->sys, a->species, a->prefs);
  S.spr_form = -1; /* no sprite yet */
  play_cry();
  ui_push(&g_screen);
}

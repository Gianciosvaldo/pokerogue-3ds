/* The species page screen (see pokedexpage_screen.h): the state is pokedexpage_model.c's, this file looks up the words and draws. */
#include "pokedexpage_screen.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "egsummary_feed.h"
#include "gc/gacha.h"
#include "gm_enum_names.h"
#include "i18n.h"
#include "pokedex_assets.h"
#include "pokedexpage_assets.h"
#include "pokedexpage_model.h"
#include "pokedexpage_text.h"
#include "pr/run.h"
#include "pr_data.h"
#include "starter_colors.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

#define TOP_W 400
#define TOP_H 240
#define SPR_X 100.0f
#define SPR_Y 104.0f
#define SPR_MAX_H 128.0f
#define SPR_DELAY_MS 120.0f
#define INFO_X 214.0f
#define MENU_X 40
#define MENU_Y 6
#define MENU_W 240
#define WIDE_X 4             /* the biome and evolution lists */
#define WIDE_W 312
#define FONT_PX 96           /* TS_WINDOW and its shades, canvas px */
#define ROW_H 20
#define ROW_Y(i) (MENU_Y + 5 + (i) * ROW_H)
#define NOTE_Y 205
/* the panels */
#define LIST_Y 4
#define LIST_ROW_Y(i) (LIST_Y + 5 + (i) * ROW_H)
#define DESC_Y 178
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

enum { PAGES_BACK = 16 }; /* upstream has no limit; past this the oldest page is forgotten */

static struct {
  pokedexpage_args args;
  pdp_state P;
  bool left;
  int note;      /* A on the menu: the line under it (NOTE_*) */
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
  /* upstream's previousSpecies / previousStarterPreferences: the pages the evolution list was left from, B returns to them */
  struct {
    uint16_t species;
    pdp_prefs prefs;
  } back[PAGES_BACK];
  int n_back;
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
static void press(pdp_button b) {
  if (pdp_input(&S.P, b)) ui_play_select();
}

/* A on the menu: the entry's panel, or the error sound where upstream refuses (or this version has nothing to open) */
static void open_entry(void) {
  const int at = S.P.v.menu_cursor;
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

/* show(): the page of a species with these preferences, in the place of the one that is up */
static void show_page(uint16_t species, const pdp_prefs* prefs) {
  const pdp_prefs given = *prefs; /* pdp_open clears the state the caller's preferences may be in */
  S.panel = PANEL_NONE;
  S.note = NOTE_NONE;
  pdp_open(&S.P, S.args.sys, species, &given);
  S.spr_tried = false; /* another species: its sprite is read, whatever its form */
  S.spr_wait = 0;
}

/* An entry of the evolution list: the other species' page, in the form the entry says */
static void open_species(const pdp_entry* e) {
  if (S.n_back == PAGES_BACK) memmove(S.back, S.back + 1, sizeof S.back[0] * (size_t)--S.n_back);
  S.back[S.n_back].species = S.P.species;
  S.back[S.n_back++].prefs = S.P.saved;
  pdp_prefs prefs = S.P.saved;
  prefs.form = e->source;
  show_page((uint16_t)e->id, &prefs);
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
  /* the page again from the profile, the menu where it was */
  const pdp_prefs kept = S.P.saved;
  const int row = S.P.v.menu_cursor;
  pdp_open(&S.P, S.args.sys, S.P.species, &kept);
  while (S.P.v.menu_cursor != row) pdp_input(&S.P, PDP_DOWN);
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
    press(b == BTN_UP ? PDP_UP : PDP_DOWN);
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
      } else if (e->kind == PDE_CANCEL || S.list.scrolls) /* a list that scrolls has nothing else to choose */
        close_panel();
      else
        ui_play_error(); /* an ability or a nature is only looked at */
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
    case BTN_DOWN:
      S.note = NOTE_NONE;
      press(b == BTN_UP ? PDP_UP : PDP_DOWN);
      return true;
    case BTN_CYCLE_SHINY: press(PDP_CYCLE_SHINY); return true;
    case BTN_CYCLE_FORM: press(PDP_CYCLE_FORM); return true;
    case BTN_CYCLE_GENDER: press(PDP_CYCLE_GENDER); return true;
    case BTN_ACTION: open_entry(); return true;
    case BTN_STATS: open_candy(); return true;
    case BTN_CANCEL:
      ui_play_select();
      if (S.n_back) { /* back to the page the evolution list was left from */
        S.n_back--;
        show_page(S.back[S.n_back].species, &S.back[S.n_back].prefs);
        return true;
      }
      S.left = true;
      if (S.args.on_exit) S.args.on_exit(S.args.arg);
      return true;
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

/* a tap on the bottom screen (physical px): a hint presses its button, a menu row moves the cursor onto it */
static bool pp_touch(ui_screen* s, float x, float y) {
  if (S.left) return true;
  if (y >= HINT_Y - 8) {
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
  if (x < MENU_X || x >= MENU_X + MENU_W || y < ROW_Y(0) || y >= ROW_Y(PDP_MENU)) return false;
  const int row = (int)((y - (float)ROW_Y(0)) / ROW_H);
  if (row == S.P.v.menu_cursor) return false;
  /* the model moves a step at a time, as the D-pad does */
  S.note = NOTE_NONE;
  for (int i = 0; i < PDP_MENU && S.P.v.menu_cursor != row; i++) pdp_input(&S.P, row > S.P.v.menu_cursor ? PDP_DOWN : PDP_UP);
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
  if (form != S.spr_form || female != S.spr_female || shiny != S.spr_shiny || variant != S.spr_variant) {
    S.spr_form = form;
    S.spr_female = female;
    S.spr_shiny = shiny;
    S.spr_variant = variant;
    S.spr_tried = false;
    S.spr_wait = 0;
  }
  if (S.spr_tried) return;
  S.spr_wait += dt; /* a button held down does not read a sprite from the SD card at every step */
  if (S.spr_wait < SPR_DELAY_MS) return;
  S.spr_ok = ppa_sprite_load(S.P.species, form, female, shiny, variant);
  S.spr_tried = true;
  S.spr_t0 = ui_now();
}

static void pp_leave(ui_screen* s) {
  (void)s;
  ppa_sprite_free();
  S.spr_ok = false;
}

/* ------------------------------------------------------------------ drawing */
static rr_color rgb(uint32_t c) { return RR_RGBA((c >> 16) & 255, (c >> 8) & 255, c & 255, 255); }

static void draw_left(void) {
  const pdp_view* v = &S.P.v;
  ui_window(8, 8, 184, 224, WIN_NORMAL);
  const rr_color tint = v->sprite_tint == PDP_SPRITE_CLEAR ? RR_RGBA(255, 255, 255, 255)
                        : v->sprite_tint == PDP_SPRITE_GREY ? RR_RGBA(0x80, 0x80, 0x80, 255)
                                                            : RR_RGBA(0, 0, 0, 255);
  /* the icon at twice its size while the sprite is not there (or the packs have none) */
  if (!(S.spr_tried && S.spr_ok && ppa_sprite_draw(SPR_X, SPR_Y, (uint32_t)(ui_now() - S.spr_t0), SPR_MAX_H, tint)))
    pxa_icon(S.P.species, SPR_X - 32, SPR_Y - 32, 2.0f, tint);

  char t[64], dex[8];
  snprintf(dex, sizeof dex, "%04d", v->dex_number);
  i18n_t(t, sizeof t, "pokedexUiHandler:pokemonNumber", "dexNo", dex, NULL);
  text_draw(v->number_gold ? TS_SUMMARY_DEX_NUM_GOLD : TS_SUMMARY_DEX_NUM, 18, 14, t, NULL);
  if (v->category_shown) {
    text_opts o = text_defaults();
    o.origin_x = 1.0f;
    text_draw(TS_WINDOW_ALT, 182, 30, category_text(v->category_special), &o);
  }
  text_opts c = text_defaults();
  c.origin_x = 0.5f;
  const char* name = v->name_shown ? i18n_species_name(S.P.species) : "???";
  text_draw(TS_SUMMARY, SPR_X, 180, name ? name : "???", &c);
  if (v->gender >= 0) {
    text_opts g = text_defaults();
    g.origin_x = 1.0f;
    g.color = v->gender == 1 ? RR_RGBA(0xf8, 0x98, 0x90, 255) : RR_RGBA(0x40, 0xc8, 0xf8, 255);
    g.shadow = v->gender == 1 ? RR_RGBA(0x98, 0x40, 0x38, 255) : RR_RGBA(0x00, 0x60, 0x90, 255);
    text_draw(TS_SUMMARY, 184, 160, v->gender == 1 ? "\xE2\x99\x80" : "\xE2\x99\x82", &g);
  }
  if (v->type1 >= 0) {
    const bool two = v->type2 >= 0;
    pxa_type(v->type1, SPR_X - (two ? 36 : 16), 206);
    if (two) pxa_type(v->type2, SPR_X + 4, 206);
  }
}

/* a candy and its count, the part not yet earned towards the next one darkened from the top */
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
  char t[24];
  snprintf(t, sizeof t, "\xC3\x97%d", v->candy);
  text_draw(TS_WINDOW, x + 22, y + 2, t, NULL);
}

static void draw_right(void) {
  const pdp_view* v = &S.P.v;
  ui_window(200, 8, 192, 224, WIN_NORMAL);
  char t[96];
  float y = 18;
  if (v->form_shown && !v->form_blank) {
    char form[96];
    esf_form_text(S.P.species, v->form_text_of, &LOCALE, form, sizeof form);
    text_draw(TS_WINDOW, INFO_X, y, form, NULL);
  }
  y += 26;
  if (v->growth >= 0 && v->growth < 6) {
    text_draw(TS_WINDOW_ALT, INFO_X, y, raw_or("pokedexUiHandler:growthRate", "Growth Rate:"), NULL);
    text_draw(TS_GROWTH_RATE_TYPE, INFO_X + 8, y + 16, raw_or(GROWTH_KEYS[v->growth], ""), NULL);
  }
  y += 38;
  if (v->luck > 0) {
    const char* label = raw_or("common:luckIndicator", "Luck:");
    text_draw(TS_WINDOW_ALT, INFO_X, y, label, NULL);
    text_opts o = text_defaults();
    o.color = rgb(VARIANT_TINT[v->luck - 1]);
    snprintf(t, sizeof t, "%d", v->luck);
    text_draw(TS_LUCK_VALUE, INFO_X + text_width(TS_WINDOW_ALT, label, NULL) + 6, y, t, &o);
  }
  y += 26;
  /* uncaught: the model hides everything below */
  if (v->uncaught) text_draw(TS_WINDOW, INFO_X, y, raw_or("pokedexUiHandler:uncaught", "Uncaught"), NULL);
  if (v->caught_count >= 0) {
    img_draw("images/items", "pb", INFO_X, y, 0, 0);
    snprintf(t, sizeof t, "%d", v->caught_count);
    text_draw(TS_WINDOW, INFO_X + 26, y + 2, t, NULL);
  }
  if (v->hatched_icon >= 0) {
    char frame[16];
    if (v->hatched_icon == 4) snprintf(frame, sizeof frame, "manaphy");
    else snprintf(frame, sizeof frame, "%d", v->hatched_icon);
    img_draw("images/egg/egg_icons", frame, INFO_X + 90, y, 0, 0);
    snprintf(t, sizeof t, "%d", v->hatched_count);
    text_draw(TS_WINDOW, INFO_X + 120, y + 2, t, NULL);
  }
  y += 32;
  if (v->candy >= 0) draw_candy(INFO_X + 2, y);
  y += 30;
  for (int i = 0; i < 3; i++) {
    if (v->icons[i] == PDP_ICON_HIDDEN) continue;
    char frame[16];
    snprintf(frame, sizeof frame, "%d", i);
    rr_draw_opts o = RR_DEFAULT_OPTS;
    if (v->icons[i] == PDP_ICON_BLACK) o.tint = RR_RGBA(0, 0, 0, 255);
    else if (v->icons[i] == PDP_ICON_GREY) o.tint = RR_RGBA(0x80, 0x80, 0x80, 255);
    else o.tint = rgb(VARIANT_TINT[i]);
    img_draw_opts("images/ui/shiny_icons", frame, INFO_X + 2 + 20.0f * (float)i, y, &o);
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
  text_draw(TS_MONEY_WINDOW, MENU_X + 14, (float)LIST_ROW_Y(6) + 6, t, NULL);
}

/* A row's text, its font made smaller where it would leave the window */
static void row_text(text_style st, float x, float right, float y, const char* t) {
  text_opts o = text_defaults();
  const float w = text_width(st, t, &o), room = right - x;
  if (w > room) o.font_px = (int)(FONT_PX * room / w);
  text_draw(st, x, y, t, &o);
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
        st = TS_MONEY_WINDOW;
        break;
      case PDE_PASSIVE_HEADER:
        snprintf(t, sizeof t, "%s", raw_or("pokedexUiHandler:passive", "Passive:"));
        st = TS_MONEY_WINDOW;
        break;
      case PDE_NATURE: nature_line(e->id, t, sizeof t); break;
      case PDE_COMMON_HEADER:
      case PDE_RARE_HEADER:
        snprintf(t, sizeof t, "%s", raw_or(e->kind == PDE_COMMON_HEADER ? "pokedexUiHandler:common" : "pokedexUiHandler:rare", ""));
        st = TS_MONEY_WINDOW;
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
        st = TS_MONEY_WINDOW;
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
      text_opts o = text_defaults();
      o.wrap_w = 304;
      o.max_lines = 3;
      text_draw(TS_TOOLTIP_CONTENT, 8, DESC_Y, line, &o);
    }
    /* the description of the ability under the cursor, under the list */
    if (row == S.list.cursor && e->kind == PDE_ABILITY) {
      snprintf(key, sizeof key, "ability:%s.description", gm_enum_camel(GM_E_ABILITY_ID, e->id, name, sizeof name));
      text_opts o = text_defaults();
      o.wrap_w = 304;
      o.max_lines = 3;
      text_draw(TS_TOOLTIP_CONTENT, 8, DESC_Y, raw_or(key, ""), &o);
    }
    if (row == S.list.cursor && (S.list_from == OPT_LEVEL_MOVES || (S.list_from == OPT_TM_MOVES && e->kind == PDE_MOVE))) {
      char line[200];
      if (S.list_from == OPT_TM_MOVES) tm_note(e->id, line, sizeof line);
      else level_note(e, line, sizeof line);
      text_opts o = text_defaults();
      o.wrap_w = 304;
      o.max_lines = 3;
      text_draw(TS_TOOLTIP_CONTENT, 8, DESC_Y, line, &o);
    }
  }
  /* a list that scrolls has a cursor only when Cancel is in its row */
  if (!S.list.scrolls || S.entries[S.list.scroll + S.list.cursor].kind == PDE_CANCEL) ui_cursor(left + 14, (float)LIST_ROW_Y(S.list.cursor) + ROW_H / 2);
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
  text_opts o = text_defaults();
  o.wrap_w = 304;
  o.max_lines = 3;
  text_draw(TS_TOOLTIP_CONTENT, 8, DESC_Y, raw_or(key, pdt_ribbon_key(S.ribbons[S.ribbon_at])), &o);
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
  ui_window(MENU_X, MENU_Y, MENU_W, PDP_MENU * ROW_H + 10, WIN_NORMAL);
  for (int i = 0; i < PDP_MENU; i++)
    text_draw(S.P.v.menu_dark[i] ? TS_SHADOW_TEXT : TS_WINDOW, MENU_X + 24, (float)ROW_Y(i) + 2, raw_or(MENU_KEYS[i], MENU_KEYS[i]), NULL);
  ui_cursor(MENU_X + 14, (float)ROW_Y(S.P.v.menu_cursor) + ROW_H / 2);
  if (S.note) {
    text_opts o = text_defaults();
    o.origin_x = 0.5f;
    text_draw(TS_INSTRUCTIONS_TEXT, 160, NOTE_Y,
              S.note == NOTE_NO_TMS      ? raw_or("pokedexUiHandler:noTmMoves", "This Pokemon can't learn any TM.")
              : S.note == NOTE_NO_RIBBONS ? raw_or("pokedexUiHandler:noRibbons", "This Pokemon doesn't have any ribbons.")
              : S.note == NOTE_NO_BIOMES ? raw_or("pokedexUiHandler:noBiomes", "This Pokemon is not in any biome.")
              : S.note == NOTE_NO_EVOLUTIONS ? raw_or("pokedexUiHandler:noEvolutions", "This Pokemon has no evolutions.")
                                         : raw_or("pokedexUiHandler:noEggMoves", "This Pokemon has no egg moves."),
              &o);
  }
}

static void draw_bottom(void) {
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
  pdp_open(&S.P, a->sys, a->species, a->prefs);
  S.spr_form = -1; /* no sprite yet */
  ui_push(&g_screen);
}

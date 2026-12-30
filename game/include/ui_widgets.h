/*
 * ui_widgets: the building blocks upstream's screens share.
 *   img_*       images and atlases from gfx.pak, cached by key, drawn with Phaser's origin rules
 *   ui_window   upstream's addWindow (src/ui/ui-theme.ts): the 9-slice window frame
 *   msgbox      upstream's MessageUiHandler text: typing, "$" pages, the prompt arrow
 *   optlist     upstream's OptionSelectUiHandler: a window of options with a cursor
 *   confirm     upstream's ConfirmUiHandler (Yes / No)
 * Everything draws in the current ui_space (see ui.h) with upstream's coordinates.
 */
#ifndef GM_UI_WIDGETS_H
#define GM_UI_WIDGETS_H

#include <stdbool.h>

#include "rr.h"
#include "ui.h"
#include "ui_text.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- images ----
 * Keys are gfx.pak keys: upstream asset paths without ".png", e.g. "images/ui/cursor",
 * "images/pokemon/back/257", "images/arenas/plains_bg". Loaded on first use and cached
 * until dropped. A missing image is remembered as missing (no retry) and draws nothing. */
rr_atlas* img_get(const char* key);
bool img_has(const char* key);
void img_drop(const char* key);
void img_drop_prefix(const char* prefix); /* e.g. "images/pokemon/" between battles */
/* The frame named `frame` (NULL or "" = the first frame / the whole image). */
const rr_frame* img_frame(const char* key, const char* frame);
/* Frame i in upstream's animation order: frames named "0001.png", "0002.png"... sorted by
 * name (Phaser generateFrameNames), or atlas order when the names aren't numbers. */
const rr_frame* img_anim_frame(const char* key, int i);
int img_frame_count(const char* key);
/* Draws a frame like a Phaser image: (x, y) is where the origin point lands; origin is a
 * fraction of the untrimmed frame (Phaser's default for images is 0.5, 0.5). */
void img_draw(const char* key, const char* frame, float x, float y, float ox, float oy);
void img_draw_opts(const char* key, const char* frame, float x, float y, const rr_draw_opts* o);
/* Frame size (untrimmed), 0 when missing. */
int img_w(const char* key, const char* frame);
int img_h(const char* key, const char* frame);
/* Images loaded, and their GPU bytes. */
int img_count(void);
size_t img_bytes(void);

/* ---- windows ---- */
/* uiWindowStyle: upstream's default is 1 (UiWindowStyle.RED_ORANGE, red edges); the screenshots the project is matched against
 * (lorenzo, 2026-10-12) use 5 (MEDIUM_GRAY, the grey bevelled windows). It is the default of the Window Type setting (game_settings.h, GSET_WINDOW_STYLE_DEFAULT):
 * the style on the card, or the one chosen in Settings, replaces it through main.c's window hook, which tells both ui_set_window_style and the menus'
 * mui_set_window_style. */
#define GM_DEFAULT_WINDOW_STYLE 5
typedef enum { WIN_NORMAL, WIN_THIN, WIN_XTHIN } win_variant;
/* Upstream's addWindow(x, y, w, h): window_<style><variant> as a 9-slice with 8 px borders,
 * origin (0,0). ui_window_style() is upstream's uiWindowStyle setting (1..5, default GM_DEFAULT_WINDOW_STYLE). */
void ui_window(float x, float y, float w, float h, win_variant v);
int ui_window_style(void);
void ui_set_window_style(int style);
/* The cursor arrow (images/ui/cursor) with upstream's image origin (0.5, 0.5). */
void ui_cursor(float x, float y);
/* PokeRogue's battle platform of a biome (the foe's, images/arenas/<biome>_b), the middle of its oval at (x, y): what a Pokemon stands on outside battle
 * (lorenzo, 2026-12-24). Nothing when the pictures have none. */
void ui_platform(const char* biome, float x, float y);

/* ---- message box ----
 * The text part of MessageUiHandler.showText: characters appear one every `delay` ms
 * (upstream default 20), "$" splits pages, and with a prompt the arrow blinks after the last
 * character until ACTION or CANCEL. @d{frames} pauses, @s{sound} plays a sound. The owner draws
 * it where its message text object sits and forwards input to msgbox_input. */
typedef struct {
  char text[512];     /* current page, already wrapped */
  char rest[1024];    /* pages still to show after this one */
  int shown;          /* characters shown */
  int total;          /* characters on this page */
  float acc;          /* ms towards the next character */
  float delay;        /* ms per character; 0 = all at once */
  float pause;        /* ms left of an @d pause */
  bool prompt;        /* wait for a button after the text */
  bool waiting;       /* the prompt is showing */
  bool done;          /* finished (and prompt answered, if any) */
  float wait_ms;      /* callbackDelay: after the text without a prompt, wait this long */
  float t;            /* time since the page finished, for the prompt animation */
  text_style style;
  text_opts opts;     /* wrap width and max lines of the text object */
  /* @d / @s markers: character index -> value */
  short mark_at[8];
  short mark_val[8];
  char mark_kind[8];
  char mark_sound[8][24]; /* the sound of @s, the variant of @c */
  int n_marks;
  bool started;       /* the first tick of the page has passed (markers at character 0 fire on it) */
  char variant[24];   /* the last @c{variant} the typing passed; msgbox_take_variant hands it over once */
  bool variant_new;
} msgbox;

void msgbox_init(msgbox* m, text_style style, float wrap_w, int max_lines);
/* Starts showing text. delay < 0 = upstream's default 20 ms. */
void msgbox_show(msgbox* m, const char* text, float delay, bool prompt);
void msgbox_clear(msgbox* m);
void msgbox_update(msgbox* m, float dt);
/* ACTION / CANCEL answers the prompt (typing is not skipped, as upstream). True when used. */
bool msgbox_input(msgbox* m, ui_button b);
/* Draws the text at (x, y) and, while waiting, the prompt arrow after the last line. */
void msgbox_draw(const msgbox* m, float x, float y);
bool msgbox_done(const msgbox* m);
/* The variant of the @c{...} marker the typing has passed since the last call (upstream: charSprite.setVariant), or NULL. Valid until the
 * next call or the next page. */
const char* msgbox_take_variant(msgbox* m);
bool msgbox_typing(const msgbox* m);

/* ---- option list (OptionSelectUiHandler) ----
 * The window sits in the bottom-right corner of the ui container (x = 319, y = -1, origin
 * (1,1)) unless moved; rows are 16 px apart, at most max_rows visible, with scrolling. */
#define OPTLIST_MAX 32
typedef struct {
  const char* labels[OPTLIST_MAX]; /* pointers the owner keeps alive */
  text_style colors[OPTLIST_MAX];  /* TS_NONE = TS_WINDOW */
  bool disabled[OPTLIST_MAX];
  int n, cursor, scroll, max_rows;
  float x, y;         /* bottom-right corner, ui container coordinates */
  float w;            /* computed from the labels */
  int chosen;         /* -1 while open; the index picked, or -2 when cancelled */
  bool no_cancel;     /* CANCEL does nothing */
} optlist;

void optlist_init(optlist* l, const char* const* labels, int n);
bool optlist_input(optlist* l, ui_button b);
void optlist_draw(const optlist* l);
/* A tap at (x, y) in the list's own ui container coordinates (UI_BOTTOM_UI: physical y - 240): on a row it puts the cursor there and picks it
 * as ACTION does (chosen is then set, unless the row is disabled). True when the tap hit a row. */
bool optlist_touch(optlist* l, float x, float y);

/* The button hints along the bottom of a screen ("A: scout   B: back"): hint i is drawn after hint i - 1 with HINT_GAP px between them, from x0,
 * and a tap on it or on half the gap beside it is the button it names. hint_x gives where hint i starts; hint_at the index of the hint a tap at
 * x is on (-1 when it is past the last one). */
#define HINT_GAP 18
float hint_x(text_style st, float x0, const char* const* texts, int i);
int hint_at(text_style st, float x0, const char* const* texts, int n, float x);

/* A ready-made overlay screen around an optlist: push it, and on_done gets the index (or -2
 * when cancelled) after it pops itself. */
void ui_push_options(const char* const* labels, int n, bool can_cancel, void (*on_done)(int idx, void* arg),
                     void* arg);
/* Right after ui_push_options, for a menu that is rebuilt after each choice: the cursor goes to entry `index`, keeping the scroll of the list before this one
 * where the entry is in view from there. An index outside the list changes nothing. */
void ui_options_select(int index);
/* Upstream's ConfirmUiHandler: Yes / No over the bottom-right corner. on_done(1) for yes,
 * 0 for no or cancel. */
void ui_push_confirm(void (*on_done)(int yes, void* arg), void* arg);

/* Upstream's full-party question after a catch (AttemptCapturePhase's addToPartyMenuConfig, an OptionSelectUiHandler with yOffset 48 over the message
 * "Your party is full. Release a Pokemon to make room for X?"): Summary, Yes, No. Summary looks at the Pokemon that was caught and comes back to
 * the question; Yes is the member to release; No (and B, as upstream's last option) lets the caught one go. Opens on Summary, as upstream's cursor.
 * SELECT goes on to the screen under it, as the Yes / No box's does. (Upstream's second row, Pokedex, is not offered.) */
enum { CATCH_ROOM_SUMMARY = 0, CATCH_ROOM_YES = 1, CATCH_ROOM_NO = 2 };
void ui_push_catch_room(void (*on_done)(int answer, void* arg), void* arg);

#ifdef __cplusplus
}
#endif
#endif

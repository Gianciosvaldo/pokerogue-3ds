/* The candy bar (see candy_bar.h). */
#include "candy_bar.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "mui.h"
#include "starter_colors.h"
#include "ui.h"

/* the art: party_exp_bar, 34 x 14, drawn as NineSlice(0, 0, "party_exp_bar", undefined, w, 18, 21, 5, 6, 4) */
#define ART_W 34.0f
#define ART_H 14.0f
#define B_LEFT 21.0f
#define B_RIGHT 5.0f
#define B_TOP 6.0f
#define B_BOTTOM 4.0f
#define BAR_H 18.0f
/* the width: the count text's plus 28; the candy icon sits at x 14 (top-centre, scale 0.5), the text at (22, 4) */
#define PAD_W 28.0f
#define ICON_X 14.0f
#define ICON_SCALE 0.5f
#define TEXT_X 22.0f
#define TEXT_Y 4.0f
/* the bar's 5 right-most px stay beyond the screen's edge (upstream: x = canvas width - (bg.width - 5)); the edge of the 400 px screen is at 360 in the field canvas,
 * which is centred on it */
#define EDGE_X 360.0f
#define HIDDEN_PX 5.0f
/* upstream's y (updateUIPositions): 40 and half the height of the wave text, below the wave / money / luck texts of the top right, which this port draws on the
 * bottom screen: here it is where it would be with those and no enemy item row */
#define BAR_Y 45.0f
#define FONT TS_BATTLE_INFO
/* the times: the slide in and out are 500 ms; the wait is 2500 ms (resetAutoHideTimer), 500 ms while another waits */
#define IN_MS 500.0f
#define STAY_MS 2500.0f
#define STAY_PENDING_MS 500.0f
#define OUT_MS 500.0f

typedef struct { uint16_t species; int32_t added, now; } note;
enum { PH_NONE, PH_IN, PH_HOLD, PH_OUT };

static struct {
  note held[CANDYBAR_HELD_MAX];
  int n_held;
  note pend[CANDYBAR_PENDING_MAX];   /* pendingCandyAdditions */
  int n_pend;
  int phase;                         /* PH_NONE = not shown */
  float t;                           /* ms into the in / out slide */
  float s, out_from;                 /* how far in the bar is, and where the slide out began */
  float timer;                       /* ms until the auto-hide (PH_HOLD) */
  uint16_t species;
  int32_t cumulative, now;
  uint32_t candy, overlay;
  char text[CANDYBAR_TEXT_BYTES];
  float w;
} C;

static void set_text(void) {
  snprintf(C.text, sizeof C.text, "%d (+%d)", (int)C.now, (int)C.cumulative);
  C.w = (float)mui_text_width(FONT, C.text) + PAD_W;
}

/* resetAutoHideTimer: the wait is cut to 0.5 s while another waits. It is only read in PH_HOLD, which the slide in enters by arming it again, so an arm
 * before that (an add during the slide in) changes nothing, as upstream's timer that the tween's onComplete replaces */
static void reset_timer(void) { C.timer = C.n_pend > 0 ? STAY_PENDING_MS : STAY_MS; }

static void begin(uint16_t species, int32_t added, int32_t now) {
  starter_colors(species, &C.candy, &C.overlay);
  C.species = species;
  C.cumulative = added;
  C.now = now;
  set_text();
  ui_play_sound("se/shing");
  C.phase = PH_IN;
  C.t = 0.0f;
}

void candybar_show(uint16_t species, int32_t added, int32_t now) {
  if (C.n_pend >= CANDYBAR_PENDING_MAX) return;   /* "prevent forever showing candies after opening a bunch of eggs at once" */
  if (C.phase != PH_NONE) {
    if (C.phase != PH_OUT && C.species == species) {
      C.cumulative += added;
      C.now = now;
      set_text();
      reset_timer();
      return;
    }
    for (int i = 0; i < C.n_pend; i++) {
      if (C.pend[i].species == species) {
        C.pend[i].added += added;
        C.pend[i].now = now;
        reset_timer();
        return;
      }
    }
    C.pend[C.n_pend++] = (note){species, added, now};
    reset_timer();
    return;
  }
  begin(species, added, now);
}

void candybar_hide(void) {
  if (C.phase == PH_NONE || C.phase == PH_OUT) return;
  C.phase = PH_OUT;
  C.out_from = C.s;
  C.t = 0.0f;
}

void candybar_note(uint16_t species, int32_t added, int32_t now) {
  for (int i = 0; i < C.n_held; i++) {
    if (C.held[i].species == species) {
      C.held[i].added += added;
      C.held[i].now = now;
      return;
    }
  }
  if (C.n_held < CANDYBAR_HELD_MAX) C.held[C.n_held++] = (note){species, added, now};
}

void candybar_release(void) {
  const int n = C.n_held;
  note h[CANDYBAR_HELD_MAX];
  memcpy(h, C.held, sizeof(note) * (size_t)n);
  C.n_held = 0;
  for (int i = 0; i < n; i++) candybar_show(h[i].species, h[i].added, h[i].now);
}

void candybar_reset(void) { memset(&C, 0, sizeof C); }

/* the bar has left: the next one waiting begins */
static void finish(void) {
  C.phase = PH_NONE;
  C.s = 0.0f;
  if (C.n_pend > 0) {
    const note next = C.pend[0];
    memmove(C.pend, C.pend + 1, sizeof(note) * (size_t)(C.n_pend - 1));
    C.n_pend--;
    begin(next.species, next.added, next.now);
  }
}

void candybar_update(float dt) {
  while (C.phase != PH_NONE && dt > 0.0f) {
    if (C.phase == PH_IN) {
      const float left = IN_MS - C.t;
      if (dt < left) {
        C.t += dt;
        C.s = sinf(C.t / IN_MS * 1.5707963f);   /* Sine.easeOut */
        return;
      }
      dt -= left;
      C.t = IN_MS;
      C.s = 1.0f;
      C.phase = PH_HOLD;
      reset_timer();   /* the tween's onComplete */
    } else if (C.phase == PH_HOLD) {
      if (dt < C.timer) {
        C.timer -= dt;
        return;
      }
      dt -= C.timer;
      candybar_hide();
    } else {
      const float left = OUT_MS - C.t;
      if (dt < left) {
        C.t += dt;
        C.s = C.out_from * cosf(C.t / OUT_MS * 1.5707963f);   /* from where it was, Sine.easeIn */
        return;
      }
      dt -= left;
      finish();
    }
  }
}

bool candybar_active(void) { return C.phase != PH_NONE; }
float candybar_slide(void) { return C.s; }
const char* candybar_text(void) { return C.text; }
float candybar_width(void) { return C.w; }
int candybar_species(void) { return C.species; }
int candybar_waiting(void) { return C.n_pend; }
int candybar_held(void) { return C.n_held; }

void candybar_draw(void) {
  if (C.s <= 0.0f || !ui_space(UI_FIELD)) return;
  mui_set_origin(RR_TOP, 40, 30);   /* the field canvas centred on the 400 x 240 screen */
  const float x = EDGE_X - C.s * (C.w - HIDDEN_PX), y = BAR_Y;
  const rr_frame* f = mui_frame("ui/party_exp_bar", NULL);
  if (f)
    mui_nineslice(f, ART_W, ART_H, x, y, C.w, BAR_H, B_LEFT, B_RIGHT, B_TOP, B_BOTTOM);
  else
    mui_window(x, y, C.w, BAR_H);
  rr_draw_opts o = RR_DEFAULT_OPTS;
  o.origin_x = 0.5f;
  o.origin_y = 0.0f;
  o.scale_x = o.scale_y = ICON_SCALE;
  o.tint = MUI_RGB(C.candy);
  mui_image_ex("items", "candy", x + ICON_X, y, &o);
  o.tint = MUI_RGB(C.overlay);
  mui_image_ex("items", "candy_overlay", x + ICON_X, y, &o);
  mui_text_c(FONT, x + TEXT_X, y + TEXT_Y, C.text, mui_style_color(FONT, false), mui_style_color(FONT, true));
}

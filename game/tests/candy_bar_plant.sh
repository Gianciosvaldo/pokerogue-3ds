#!/bin/sh
# The candy bar: show candy_bar_test can fail. Each plant changes one line of a copy of source/candy_bar.c (two plants add the lines of a constant of the header
# after its include), rebuilds the test with it and runs it; every copy must fail (a non-zero exit: the test's own, the sanitizers', or the 30 s limit).
# Usage: tests/candy_bar_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/candy-bar-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
cd "$HERE"
F=candy_bar.c
# plant NAME SED-EXPRESSION [LINES CHANGED, default 1]
plant() {
  NAME=$1; EXPR=$2; WANT=${3:-1}
  cp "$HERE/../source/$F" "$WORK/$F"
  sed -i "$EXPR" "$WORK/$F"
  n=$(diff "$HERE/../source/$F" "$WORK/$F" | grep -c '^>' || true)
  [ "$n" = "$WANT" ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" CANDYBAR_SRC="$WORK/$F" CANDYBAR_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; timeout 30 "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
# the numbers
plant art-w                 's/^#define ART_W 34.0f/#define ART_W 33.0f/'
plant art-h                 's/^#define ART_H 14.0f/#define ART_H 13.0f/'
plant border-left           's/^#define B_LEFT 21.0f/#define B_LEFT 20.0f/'
plant border-right          's/^#define B_RIGHT 5.0f/#define B_RIGHT 6.0f/'
plant border-top            's/^#define B_TOP 6.0f/#define B_TOP 5.0f/'
plant border-bottom         's/^#define B_BOTTOM 4.0f/#define B_BOTTOM 5.0f/'
plant bar-h                 's/^#define BAR_H 18.0f/#define BAR_H 17.0f/'
plant pad-w                 's/^#define PAD_W 28.0f/#define PAD_W 27.0f/'
plant icon-x                's/^#define ICON_X 14.0f/#define ICON_X 13.0f/'
plant icon-scale            's/^#define ICON_SCALE 0.5f/#define ICON_SCALE 0.6f/'
plant text-x                's/^#define TEXT_X 22.0f/#define TEXT_X 21.0f/'
plant text-y                's/^#define TEXT_Y 4.0f/#define TEXT_Y 5.0f/'
plant edge-x                's/^#define EDGE_X 360.0f/#define EDGE_X 320.0f/'
plant hidden-px             's/^#define HIDDEN_PX 5.0f/#define HIDDEN_PX 6.0f/'
plant bar-y                 's/^#define BAR_Y 45.0f/#define BAR_Y 44.0f/'
plant font                  's/^#define FONT TS_BATTLE_INFO/#define FONT TS_BGM_BAR/'
plant in-ms                 's/^#define IN_MS 500.0f/#define IN_MS 400.0f/'
plant stay-ms               's/^#define STAY_MS 2500.0f/#define STAY_MS 2400.0f/'
plant stay-pending-ms       's/^#define STAY_PENDING_MS 500.0f/#define STAY_PENDING_MS 400.0f/'
plant out-ms                's/^#define OUT_MS 500.0f/#define OUT_MS 600.0f/'
plant pending-max           's/^#include "candy_bar.h"/#include "candy_bar.h"\n#undef CANDYBAR_PENDING_MAX\n#define CANDYBAR_PENDING_MAX 6/' 2
plant held-max              's/^#include "candy_bar.h"/#include "candy_bar.h"\n#undef CANDYBAR_HELD_MAX\n#define CANDYBAR_HELD_MAX 15/' 2
# the text
plant text-args-swapped     's/"%d (+%d)", (int)C.now, (int)C.cumulative/"%d (+%d)", (int)C.cumulative, (int)C.now/'
plant text-width-of-nothing 's/C.w = (float)mui_text_width(FONT, C.text) + PAD_W;/C.w = (float)mui_text_width(FONT, "0") + PAD_W;/'
plant timer-pending-test    's/C.timer = C.n_pend > 0 ?/C.timer = C.n_pend > 1 ?/'
plant timer-swapped         's/C.timer = C.n_pend > 0 ? STAY_PENDING_MS : STAY_MS;/C.timer = C.n_pend > 0 ? STAY_MS : STAY_PENDING_MS;/'
# a bar begins
plant begin-no-colours      's/^  starter_colors(species, &C.candy, &C.overlay);/  ;/'
plant begin-colours-swapped 's/starter_colors(species, &C.candy, &C.overlay);/starter_colors(species, \&C.overlay, \&C.candy);/'
plant begin-no-species      's/^  C.species = species;/  ;/'
plant begin-adds-up         's/^  C.cumulative = added;/  C.cumulative += added;/'
plant begin-no-count        's/^  C.now = now;/  ;/'
plant begin-no-sound        's/^  ui_play_sound("se\/shing");/  ;/'
plant begin-wrong-sound     's/ui_play_sound("se\/shing");/ui_play_sound("se\/achv");/'
plant begin-no-slide        's/^  C.phase = PH_IN;/  C.phase = PH_HOLD;/'
plant begin-keeps-t         '/^  C.phase = PH_IN;/{n;s/^  C.t = 0.0f;/  ;/}'
# showStarterSpeciesCandy
plant show-no-room-test     's/if (C.n_pend >= CANDYBAR_PENDING_MAX) return;/;/'
plant show-room-one-more    's/if (C.n_pend >= CANDYBAR_PENDING_MAX) return;/if (C.n_pend > CANDYBAR_PENDING_MAX) return;/'
plant merge-into-leaving    's/if (C.phase != PH_OUT \&\& C.species == species) {/if (C.species == species) {/'
plant merge-any-species     's/if (C.phase != PH_OUT \&\& C.species == species) {/if (C.phase != PH_OUT) {/'
plant merge-no-sum          's/^      C.cumulative += added;/      C.cumulative = added;/'
plant merge-no-count        '/^      C.cumulative += added;/{n;s/^      C.now = now;/      ;/}'
plant merge-no-text         's/^      set_text();/      ;/'
plant merge-no-timer        's/^      reset_timer();$/      ;/'
plant wait-no-merge         's/if (C.pend\[i\].species == species) {/if (0) {/'
plant wait-no-sum           's/^        C.pend\[i\].added += added;/        C.pend[i].added = added;/'
plant wait-no-count         's/^        C.pend\[i\].now = now;/        ;/'
plant wait-merge-no-timer   's/^        reset_timer();$/        ;/'
plant wait-push-no-timer    's/^    reset_timer();$/    ;/'
plant wait-push-no-count    's/C.pend\[C.n_pend++\] = (note){species, added, now};/C.pend[C.n_pend++] = (note){species, added, 0};/'
plant wait-push-no-species  's/C.pend\[C.n_pend++\] = (note){species, added, now};/C.pend[C.n_pend++] = (note){0, added, now};/'
# hide
plant hide-restarts         's/if (C.phase == PH_NONE || C.phase == PH_OUT) return;/if (C.phase == PH_NONE) return;/'
plant hide-from-nothing     's/if (C.phase == PH_NONE || C.phase == PH_OUT) return;/if (C.phase == PH_OUT) return;/'
plant hide-from-full        's/^  C.out_from = C.s;/  C.out_from = 1.0f;/'
plant hide-keeps-t          '/^  C.out_from = C.s;/{n;s/^  C.t = 0.0f;/  ;/}'
# the held notes
plant note-no-merge         's/if (C.held\[i\].species == species) {/if (0) {/'
plant note-no-sum           's/^      C.held\[i\].added += added;/      C.held[i].added = added;/'
plant note-no-count         's/^      C.held\[i\].now = now;/      ;/'
plant note-no-room-test     's/if (C.n_held < CANDYBAR_HELD_MAX) C.held\[C.n_held++\]/if (C.n_held <= CANDYBAR_HELD_MAX) C.held[C.n_held++]/'
plant release-keeps         's/^  C.n_held = 0;/  ;/'
plant release-reversed      's/for (int i = 0; i < n; i++) candybar_show(h\[i\].species, h\[i\].added, h\[i\].now);/for (int i = n - 1; i >= 0; i--) candybar_show(h[i].species, h[i].added, h[i].now);/'
plant release-no-count      's/candybar_show(h\[i\].species, h\[i\].added, h\[i\].now);/candybar_show(h[i].species, h[i].added, 0);/'
plant reset-nothing         's/^void candybar_reset(void) { memset(&C, 0, sizeof C); }/void candybar_reset(void) { }/'
# the bar leaves, the next begins
plant finish-stays-in-sight 's/^  C.s = 0.0f;/  ;/'
plant finish-lifo           's/const note next = C.pend\[0\];/const note next = C.pend[C.n_pend - 1];/'
plant finish-no-shift       's/^    memmove(C.pend, C.pend + 1, sizeof(note) \* (size_t)(C.n_pend - 1));/    ;/'
plant finish-no-next        's/^    begin(next.species, next.added, next.now);/    ;/'
plant finish-next-count     's/begin(next.species, next.added, next.now);/begin(next.species, next.added, 0);/'
# the time
plant update-one-step       's/while (C.phase != PH_NONE \&\& dt > 0.0f) {/if (C.phase != PH_NONE \&\& dt > 0.0f) {/'
plant in-linear             's/C.s = sinf(C.t \/ IN_MS \* 1.5707963f);/C.s = C.t \/ IN_MS;/'
plant in-ease-in            's/C.s = sinf(C.t \/ IN_MS \* 1.5707963f);/C.s = 1.0f - cosf(C.t \/ IN_MS * 1.5707963f);/'
plant in-ends-short         's/^      C.s = 1.0f;/      C.s = 0.9f;/'
plant in-no-timer           's/^      reset_timer();   \/\* the tween.s onComplete \*\//      ;/'
plant hold-no-timer-count   's/^        C.timer -= dt;/        ;/'
plant hold-no-leftover      's/^      dt -= C.timer;/      ;/'
plant hold-no-hide          's/^      candybar_hide();/      C.timer = 1.0f;/'
plant out-not-from-where    's/C.s = C.out_from \* cosf(C.t \/ OUT_MS \* 1.5707963f);/C.s = cosf(C.t \/ OUT_MS * 1.5707963f);/'
plant out-ease-out          's/C.s = C.out_from \* cosf(C.t \/ OUT_MS \* 1.5707963f);/C.s = C.out_from * (1.0f - sinf(C.t \/ OUT_MS * 1.5707963f));/'
plant out-no-finish         's/^      finish();/      C.phase = PH_NONE;/'
plant out-linear            's/C.s = C.out_from \* cosf(C.t \/ OUT_MS \* 1.5707963f);/C.s = C.out_from * (1.0f - C.t \/ OUT_MS);/'
plant active-by-slide       's/^bool candybar_active(void) { return C.phase != PH_NONE; }/bool candybar_active(void) { return C.s > 0.0f; }/'
# the drawing
plant draw-at-rest          's/if (C.s <= 0.0f || !ui_space(UI_FIELD)) return;/if (C.s < 0.0f || !ui_space(UI_FIELD)) return;/'
plant draw-no-screen-test   's/if (C.s <= 0.0f || !ui_space(UI_FIELD)) return;/if (C.s <= 0.0f) return;/'
plant draw-origin-screen    's/mui_set_origin(RR_TOP, 40, 30);/mui_set_origin(RR_BOTTOM, 40, 30);/'
plant draw-origin-x         's/mui_set_origin(RR_TOP, 40, 30);/mui_set_origin(RR_TOP, 0, 30);/'
plant draw-origin-y         's/mui_set_origin(RR_TOP, 40, 30);/mui_set_origin(RR_TOP, 40, 0);/'
plant draw-x-not-by-slide   's/const float x = EDGE_X - C.s \* (C.w - HIDDEN_PX), y = BAR_Y;/const float x = EDGE_X - (C.w - HIDDEN_PX), y = BAR_Y;/'
plant draw-x-by-nothing     's/const float x = EDGE_X - C.s \* (C.w - HIDDEN_PX), y = BAR_Y;/const float x = EDGE_X - C.s * C.w, y = BAR_Y;/'
plant draw-art-key          's/mui_frame("ui\/party_exp_bar", NULL);/mui_frame("ui\/exp_bar", NULL);/'
plant draw-no-window        's/^    mui_window(x, y, C.w, BAR_H);/    ;/'
plant draw-window-size      's/^    mui_window(x, y, C.w, BAR_H);/    mui_window(x, y, C.w, BAR_H + 1);/'
plant draw-nine-swapped     's/B_LEFT, B_RIGHT, B_TOP, B_BOTTOM);/B_RIGHT, B_LEFT, B_TOP, B_BOTTOM);/'
plant draw-nine-width       's/mui_nineslice(f, ART_W, ART_H, x, y, C.w, BAR_H,/mui_nineslice(f, ART_W, ART_H, x, y, C.w + 1, BAR_H,/'
plant icon-origin-x         's/^  o.origin_x = 0.5f;/  o.origin_x = 0.0f;/'
plant icon-origin-y         's/^  o.origin_y = 0.0f;/  o.origin_y = 0.5f;/'
plant icon-scale-y          's/^  o.scale_x = o.scale_y = ICON_SCALE;/  o.scale_x = ICON_SCALE;/'
plant icon-tint-swapped     's/^  o.tint = MUI_RGB(C.candy);/  o.tint = MUI_RGB(C.overlay);/'
plant overlay-tint-swapped  's/^  o.tint = MUI_RGB(C.overlay);/  o.tint = MUI_RGB(C.candy);/'
plant icon-frame            's/mui_image_ex("items", "candy", x + ICON_X, y, &o);/mui_image_ex("items", "candy_overlay", x + ICON_X, y, \&o);/'
plant icon-key              's/mui_image_ex("items", "candy", x + ICON_X, y, &o);/mui_image_ex("ui", "candy", x + ICON_X, y, \&o);/'
plant icon-y                's/mui_image_ex("items", "candy", x + ICON_X, y, &o);/mui_image_ex("items", "candy", x + ICON_X, y + 1, \&o);/'
plant overlay-x             's/mui_image_ex("items", "candy_overlay", x + ICON_X, y, &o);/mui_image_ex("items", "candy_overlay", x, y, \&o);/'
plant overlay-frame         's/mui_image_ex("items", "candy_overlay", x + ICON_X, y, &o);/mui_image_ex("items", "candy", x + ICON_X, y, \&o);/'
plant overlay-first         's/^  o.tint = MUI_RGB(C.candy);/  o.tint = MUI_RGB(C.candy); mui_text_c(FONT, 0, 0, "", 0, 0);/'
plant text-colours-swapped  's/mui_style_color(FONT, false), mui_style_color(FONT, true));/mui_style_color(FONT, true), mui_style_color(FONT, false));/'
plant text-of-nothing       's/mui_text_c(FONT, x + TEXT_X, y + TEXT_Y, C.text,/mui_text_c(FONT, x + TEXT_X, y + TEXT_Y, "",/'
plant text-y-from-top       's/mui_text_c(FONT, x + TEXT_X, y + TEXT_Y,/mui_text_c(FONT, x + TEXT_X, TEXT_Y,/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

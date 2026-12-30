#!/bin/sh
# The Egg List screen: show egglist_screen_test can fail. Each plant changes one line of a copy of source/egglist_screen.c, rebuilds the test with
# it and runs it; every copy must exit 1.
# Usage: tests/egglist_screen_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/egglist-screen-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/egglist_screen.c" "$WORK/egglist_screen.c"
  sed -i "$EXPR" "$WORK/egglist_screen.c"
  n=$(diff "$HERE/../source/egglist_screen.c" "$WORK/egglist_screen.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" ELS_SCREEN="$WORK/egglist_screen.c" ELS_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
plant name-one-pixel-down       's/text_draw(TS_SUMMARY, 8, 68,/text_draw(TS_SUMMARY, 8, 69,/'
plant date-one-pixel-down       's/text_draw(TS_EGG_LIST, 8, 91,/text_draw(TS_EGG_LIST, 8, 92,/'
plant wrap-width                's/#define WRAP_W 93.0f/#define WRAP_W 94.0f/'
plant wrap-width-the-old-90     's/#define WRAP_W 93.0f/#define WRAP_W 90.0f/'
plant hatch-text-one-pixel-down 's/#define HATCH_Y 108/#define HATCH_Y 109/'
plant hatch-four-lines-natural  's/#define HATCH_LINES 3/#define HATCH_LINES 4/'
plant tight-lines-too-far-down  's/#define HATCH_TIGHT_Y 103/#define HATCH_TIGHT_Y 104/'
plant tight-pitch-loose         's/#define HATCH_TIGHT_PITCH 10/#define HATCH_TIGHT_PITCH 12/'
plant tight-lines-over-four     's/#define HATCH_TIGHT_LINES 4/#define HATCH_TIGHT_LINES 5/'
plant tight-line-is-whole-text  's/line, NULL);/s, NULL);/'
plant natural-text-unwrapped    's/    text_draw(TS_EGG_LIST, 8, HATCH_Y, s, \&o);/    text_draw(TS_EGG_LIST, 8, HATCH_Y, s, NULL);/'
plant type-line-shows-waves     's/text_draw(TS_EGG_LIST, 8, 152, d.type, &o);/text_draw(TS_EGG_LIST, 8, 152, d.waves, \&o);/'
plant egg-picture-moved         's/img_draw("images\/egg\/egg", frame, 54, 37,/img_draw("images\/egg\/egg", frame, 54, 38,/'
plant icon-scale                's/ro.scale_x = ro.scale_y = 0.5f;/ro.scale_x = ro.scale_y = 0.6f;/'
plant icon-x-off-by-one         's/(float)(ICON_X0 + (i % EGL_COLS) \* CELL - 2)/(float)(ICON_X0 + (i % EGL_COLS) * CELL - 1)/'
plant bob-period                's/((int)(ui_real_now() \/ 200.0f)) \& 1/((int)(ui_real_now() \/ 300.0f)) \& 1/'
plant bob-on-the-game-clock     's/((int)(ui_real_now() \/ 200.0f)) \& 1/((int)(ui_now() \/ 200.0f)) \& 1/'
plant bob-moves-all-icons       's/(i == S.L.cursor \&\& bob ? 2 : 0)/(bob ? 2 : 0)/'
plant cursor-x-off-by-one       's/(float)(ICON_X0 + 1 + (c % EGL_COLS) \* CELL - 2)/(float)(ICON_X0 + (c % EGL_COLS) * CELL - 2)/'
plant zone-ignored              's/S.args.tz_offset ? S.args.tz_offset(S.eggs\[S.L.detail\].timestamp_ms) : 0/0/'
plant eggs-copied-short         's/memcpy(S.eggs, a->eggs, (size_t)S.n \* sizeof S.eggs\[0\]);/memcpy(S.eggs, a->eggs, (size_t)(S.n - 1) * sizeof S.eggs[0]);/'
plant leave-repeats             's/^      S.left = true;/      S.left = false;/'
plant bar-at-nine-rows          's/if (total_rows <= EGL_ROWS) return;/if (total_rows < EGL_ROWS) return;/'
plant empty-message-moved       's/text_draw(TS_WINDOW, 12, 78,/text_draw(TS_WINDOW, 12, 79,/'
plant left-right-swapped        's/egl_input(&S.L, (sg_dir)(b - BTN_UP))/egl_input(\&S.L, (sg_dir)(b == BTN_LEFT ? SG_RIGHT : b == BTN_RIGHT ? SG_LEFT : b - BTN_UP))/'
plant sound-on-every-press      's/if (S.n > 0 \&\& egl_input(&S.L, (sg_dir)(b - BTN_UP))) ui_play_select();/if (S.n > 0 \&\& (egl_input(\&S.L, (sg_dir)(b - BTN_UP)) || 1)) ui_play_select();/'
plant tap-cell-width            's/const int col = (int)(gx \/ CELL), row = (int)(gy \/ CELL);/const int col = (int)(gx \/ (CELL + 1)), row = (int)(gy \/ CELL);/'
plant hint-zone                 's/if (y >= HINT_Y - 8)/if (y >= HINT_Y + 8)/'
plant tap-on-empty-cell-moves   's/if (egl_cell_egg(&S.L, cell) < 0) return false; \/\* an empty cell \*\//if (egl_cell_egg(\&S.L, cell) < -1) return false; \/\* an empty cell *\//'
plant eggs-over-capacity        's/a->n > GC_MAX_EGGS ? GC_MAX_EGGS : a->n/a->n > GC_MAX_EGGS ? GC_MAX_EGGS + 1 : a->n/'
plant canvas-not-centred        's/  if (ui_space(UI_BOTTOM_CANVAS)) draw_canvas();/  if (ui_space(UI_PHYS_BOTTOM)) draw_canvas();/'
plant screen-not-filled         's/  rr_rect(0, 0, 320, 240, BG_COLOR); \/\* the whole screen: no black band round the canvas \*\//  rr_rect(0, 0, 320, 180, BG_COLOR);/'
plant touch-ignores-the-offset  's/gy = y - (float)CANVAS_Y - (float)ICON_Y0;/gy = y - (float)ICON_Y0;/'
plant title-over-the-canvas     's/    text_draw(TS_WINDOW, 10, 5, "Egg List", NULL);/    text_draw(TS_WINDOW, 10, 105, "Egg List", NULL);/'
plant count-wrong-total         's/snprintf(t, sizeof t, "%d\/%d", S.n, GC_MAX_EGGS);/snprintf(t, sizeof t, "%d\/%d", S.n, GC_MAX_EGGS - 1);/'
plant hints-over-the-canvas     's/#define HINT_Y 224/#define HINT_Y 200/'
plant hints-in-the-canvas       '/^static void draw_bottom/,/^}/s/^  if (!ui_space(UI_PHYS_BOTTOM)) return;/  ;/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

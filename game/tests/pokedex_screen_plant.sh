#!/bin/sh
# The Pokedex list screen: show pokedex_screen_test can fail. Each plant changes one line of a copy of source/pokedex_screen.c, rebuilds the test with
# it and runs it; every copy must exit 1.
# Usage: tests/pokedex_screen_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/pokedex-screen-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/pokedex_screen.c" "$WORK/pokedex_screen.c"
  sed -i "$EXPR" "$WORK/pokedex_screen.c"
  n=$(diff "$HERE/../source/pokedex_screen.c" "$WORK/pokedex_screen.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" PXS_SCREEN="$WORK/pokedex_screen.c" PXS_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
plant top-unseen-name-shown     '/^static void draw_top/,/^}/s/const char\* name = p.name_shown ? i18n_species_name(p.species) : "???";/const char* name = i18n_species_name(p.species);/'
plant grey-and-black-swapped    's/const rr_color tint = t == .c. ? RR_RGBA(255, 255, 255, 255) : t == .g. ? RR_RGBA(0x80, 0x80, 0x80, 255) : RR_RGBA(0, 0, 0, 255);/const rr_color tint = t == '"'"'c'"'"' ? RR_RGBA(255, 255, 255, 255) : t == '"'"'g'"'"' ? RR_RGBA(0, 0, 0, 255) : RR_RGBA(0x80, 0x80, 0x80, 255);/'
plant bob-period                's/((int)(ui_now() \/ 200.0f)) \& 1/((int)(ui_now() \/ 300.0f)) \& 1/'
plant bob-moves-all-icons       's/(i == S.L.cursor \&\& cur_caught \&\& bob ? 2 : 0)/(cur_caught \&\& bob ? 2 : 0)/'
plant bob-without-caught-line   's/(i == S.L.cursor \&\& cur_caught \&\& bob ? 2 : 0)/(i == S.L.cursor \&\& bob ? 2 : 0)/'
plant leave-repeats             's/^      S.left = true;/      S.left = false;/'
plant sound-on-every-press      's/} else if (moved \&\& mode == PDX_GRID) ui_play_select();/} else if (1) ui_play_select();/'
plant left-right-swapped        's/const bool moved = pdx_input(&S.L, (pdx_button)(b - BTN_UP), \&mode);/const bool moved = pdx_input(\&S.L, (pdx_button)(b == BTN_LEFT ? PDX_RIGHT : b == BTN_RIGHT ? PDX_LEFT : b - BTN_UP), \&mode);/'
plant hint-zone                 's/if (y >= HINT_Y - 8)/if (y >= HINT_Y + 8)/'
plant profile-copy-writes       's/const bool cur_caught = pdx_cell_visible(&S.L, S.L.cursor) \&\& S.args.sys->dex\[pdx_starter_of(cur_species)\].caught_attr != 0;/const bool cur_caught = (((gc_system*)S.args.sys)->dex[1].seen_attr = 0, pdx_cell_visible(\&S.L, S.L.cursor) \&\& S.args.sys->dex[pdx_starter_of(cur_species)].caught_attr != 0);/'
plant filter-button-too-wide    's/#define FILTER_W 80/#define FILTER_W 200/'
plant cursor-kept-after-filter  's/^  S.L.cursor = 0;$/  S.L.cursor = S.L.cursor;/'
plant empty-list-message-hidden 's/if (S.L.n == 0) text_draw(/if (S.L.n == -1) text_draw(/'
plant filter-applied-stale      's/pdx_apply_filter(&S.L, &S.F);/pdx_apply_filter(\&S.L, \&S.L.filter);/'
plant pokerus-not-given         's/S.L.pokerus = a->pokerus;/S.L.pokerus = NULL;/'
plant names-not-given           's/S.L.name = name_of;/S.L.name = NULL;/'
plant bar-entry-silent          '/if (mode == PDX_FILTER_BAR) {/{n;s/ui_play_select();/;/}'
plant bar-entry-no-menu         's/^        open_filter();$/        ;/'
plant up-does-not-wrap          's/if (S.L.scroll == 0 \&\& S.L.cursor < PDX_COLS) {/if (0) {/'
plant a-does-nothing            's/case BTN_ACTION: return open_page();/case BTN_ACTION: return false;/'
plant page-wrong-species        's/{S.args.sys, sp, NULL, page_closed, /{S.args.sys, (uint16_t)(sp + 1), NULL, page_closed, /'
plant page-no-way-back          's/{S.args.sys, sp, NULL, page_closed, /{S.args.sys, sp, NULL, NULL, /'
plant back-pops-nothing         's/^  ui_pop();$/  ;/'
plant empty-cell-opens          's/if (!sp) return false; \/\* an empty cell/if (0) return false; \/* an empty cell/'
plant second-tap-does-not-open  's/if (row \* PDX_COLS + col == S.L.cursor) return open_page();/if (0) return open_page();/'
plant open-hint-dead            's/h == 3 ? pd_input(s, BTN_ACTION) : false/false/'
plant wrap-silent               's/if (pdx_wrap_up(\&S.L)) ui_play_select();/pdx_wrap_up(\&S.L);/'
plant wrap-opens-filter         's/if (pdx_wrap_up(\&S.L)) ui_play_select();/if (pdx_wrap_up(\&S.L)) open_filter();/'
plant start-does-nothing        '/case BTN_MENU:/{n;s/ui_play_select();/;/}'
plant start-no-menu             '/case BTN_MENU:/{n;n;s/open_filter();/;/}'
plant start-hint-taps-nothing   's/h == 2 ? pd_input(s, BTN_MENU)/h == 9 ? pd_input(s, BTN_MENU)/'
plant band-not-filled           's/rr_rect(0, 0, 320, 240, BG_COLOR); \/\* the whole screen/rr_rect(0, 0, 320, 180, BG_COLOR); \/* the whole screen/'
plant image-cache-not-ticked    's/^  pxa_tick(dt);/  (void)dt;/'
plant sprite-read-at-once       's/#define SPR_DELAY_MS 140.0f/#define SPR_DELAY_MS 0.0f/'
plant sprite-delay-too-long     's/#define SPR_DELAY_MS 140.0f/#define SPR_DELAY_MS 400.0f/'
plant sprite-never-freed        '/^static void pd_leave/,/^}/s/  ra_sprite_free();/  ;/'
plant sprite-ignores-tint       's/ra_sprite_stand(SPR_X, FEET_Y, (uint32_t)(ui_now() - S.sprite_t0), SPR_MAX_H, tint)/ra_sprite_stand(SPR_X, FEET_Y, (uint32_t)(ui_now() - S.sprite_t0), SPR_MAX_H, RR_RGBA(255, 255, 255, 255))/'
plant icon-fallback-scale       's/ra_icon(sp, 0, 0, false, SPR_X, FEET_Y - 30, 2.0f, tint);/ra_icon(sp, 0, 0, false, SPR_X, FEET_Y - 30, 1.0f, tint);/'
plant failure-line-never        's/if (pxa_image_failure(diag, sizeof diag)) {/if (0) {/'
plant failure-line-moved        's/#define DIAG_Y 212/#define DIAG_Y 200/'
plant hint-start-missing        's/#define N_HINTS 4/#define N_HINTS 2/'
plant hint-open-missing         's/#define N_HINTS 4/#define N_HINTS 3/'
plant counts-hidden             's/text_draw(TS_INSTRUCTIONS_TEXT, COUNTS_RIGHT, COUNTS_Y, counts, \&o);/;/'
plant icon-scale                's/^#define ICON_SCALE 1.0f/#define ICON_SCALE 0.5f/'
plant icon-scale-fractional     's/^#define ICON_SCALE 1.0f/#define ICON_SCALE 1.5f/'
plant icon-x-off-by-one         's/pxa_icon(S.L.cell_species\[i\], cell_x(i) + ICON_PAD,/pxa_icon(S.L.cell_species[i], cell_x(i) + ICON_PAD + 1,/'
plant icon-y-off-by-one         's/cell_y(i) + ICON_PAD - (i == S.L.cursor/cell_y(i) + ICON_PAD + 1 - (i == S.L.cursor/'
plant icon-pad                  's/^#define ICON_PAD ((CELL - 32) \/ 2)/#define ICON_PAD ((CELL - 32) \/ 2 + 1)/'
plant cell-size                 's/^#define CELL 34/#define CELL 33/'
plant grid-x                    's/^#define GRID_X 5/#define GRID_X 6/'
plant grid-y                    's/^#define GRID_Y 32/#define GRID_Y 33/'
plant rows-shown                's/^#define VIEW_ROWS 5 /#define VIEW_ROWS 4 /'
plant list-window-width         's/^#define LIST_W 318/#define LIST_W 316/'
plant list-window-height        's/^#define LIST_H (VIEW_ROWS \* CELL + 8)/#define LIST_H (VIEW_ROWS * CELL + 6)/'
plant list-window-y             's/^#define LIST_Y 28/#define LIST_Y 29/'
plant list-window-missing       's/^  ui_window(LIST_X, LIST_Y, LIST_W, LIST_H, WIN_NORMAL);/  ;/'
plant cell-x-column-wrong       's/return (float)(GRID_X + (i % PDX_COLS) \* CELL);/return (float)(GRID_X + (i % PDX_COLS) * (CELL - 1));/'
plant cell-y-ignores-window     's/(i \/ PDX_COLS - S.view_row) \* CELL/(i \/ PDX_COLS) * CELL/'
plant window-never-follows-down 's/^  if (row >= S.view_row + VIEW_ROWS) S.view_row = row - VIEW_ROWS + 1;/  ;/'
plant window-never-follows-up   's/^  if (row < S.view_row) S.view_row = row;/  ;/'
plant window-follows-one-short  's/S.view_row = row - VIEW_ROWS + 1;/S.view_row = row - VIEW_ROWS;/'
plant draw-does-not-follow      '/^static void draw_list/,/^}/s/^  follow_cursor();/  ;/'
plant touch-does-not-follow     '/^static bool pd_touch/,/^}/s/^  follow_cursor();/  ;/'
plant touch-ignores-window      's/row = S.view_row + (int)(gy \/ CELL);/row = (int)(gy \/ CELL);/'
plant touch-cell-width          's/const int col = (int)(gx \/ CELL),/const int col = (int)(gx \/ (CELL + 1)),/'
plant touch-column-limit        's/if (col >= PDX_COLS || row >= S.view_row + VIEW_ROWS) return false;/if (col > PDX_COLS || row >= S.view_row + VIEW_ROWS) return false;/'
plant touch-row-limit           's/if (col >= PDX_COLS || row >= S.view_row + VIEW_ROWS) return false;/if (col >= PDX_COLS || row > S.view_row + VIEW_ROWS) return false;/'
plant touch-left-of-grid        's/if (gx < 0 || gy < 0) return false;/if (gy < 0) return false;/'
plant touch-above-grid          's/if (gx < 0 || gy < 0) return false;/if (gx < 0) return false;/'
plant cursor-frame-top-missing  's/^    rr_rect(cx, cy, CELL, 2, c);/    ;/'
plant cursor-frame-bottom-low   's/^    rr_rect(cx, cy + CELL - 2, CELL, 2, c);/    rr_rect(cx, cy + CELL - 1, CELL, 2, c);/'
plant cursor-frame-left-narrow  's/^    rr_rect(cx, cy, 2, CELL, c);/    rr_rect(cx, cy, 1, CELL, c);/'
plant cursor-frame-right-off    's/^    rr_rect(cx + CELL - 2, cy, 2, CELL, c);/    rr_rect(cx + CELL - 1, cy, 2, CELL, c);/'
plant cursor-frame-not-white    's/^    const rr_color c = RR_RGBA(255, 255, 255, 255);/    const rr_color c = RR_RGBA(250, 255, 255, 255);/'
plant cursor-frame-on-empty     's/^  if (pdx_cell_visible(&S.L, S.L.cursor)) {/  if (1) {/'
plant scroll-bar-never          's/^  if (total_rows <= VIEW_ROWS) return;/  if (1) return;/'
plant scroll-bar-always         's/^  if (total_rows <= VIEW_ROWS) return;/  if (0) return;/'
plant scroll-bar-x              's/^#define SCROLL_X 312/#define SCROLL_X 311/'
plant scroll-bar-height         's/^#define SCROLL_H (VIEW_ROWS \* CELL)/#define SCROLL_H (VIEW_ROWS * CELL - 1)/'
plant handle-ignores-scroll     's/(float)(S.L.scroll + S.view_row);/(float)(S.view_row);/'
plant handle-ignores-window     's/(float)(S.L.scroll + S.view_row);/(float)(S.L.scroll);/'
plant handle-height             's/\* VIEW_ROWS \/ (float)total_rows;/* (VIEW_ROWS + 1) \/ (float)total_rows;/'
plant handle-share-of-nine      's/\* VIEW_ROWS \/ (float)total_rows;/* PDX_ROWS \/ (float)total_rows;/'
plant no-name-on-the-list       's/^  if (S.L.n == 0) text_draw(TS_WINDOW, GRID_X + 6, GRID_Y + 40,/  if (S.L.n == 0) text_draw(TS_WINDOW, GRID_X + 7, GRID_Y + 40,/'
plant top-types-always-hidden   's/^  if (p \&\& p->type1 >= 0) {/  if (p \&\& p->type1 >= 99) {/'
plant bottom-name-comes-back    's/^  draw_list();/  draw_list(); text_draw(TS_SUMMARY, 10, 190, name_of(S.L.cell_species[S.L.cursor]), NULL);/'
plant platform-gone              's/^  ui_platform("plains", SPR_X, FEET_Y - 4);/  ;/'
plant platform-lower             's/ui_platform("plains", SPR_X, FEET_Y - 4);/ui_platform("plains", SPR_X, FEET_Y);/'
plant feet-moved                 's/#define FEET_Y 158 /#define FEET_Y 150 /'
plant box-pattern-gone           's/^  box_pattern();/  ;/'
plant row-band-gone              's/rr_rect(R_X, (float)y + R_ROW_H, R_W, R_BAND_H, ART_BAND);/;/'
plant row-bullet-gone            's/rr_rect(R_X + 5, (float)y + R_ROW_H \/ 2 - 2, 4, 4, ART_BULLET);/;/'
plant status-always-caught       's/tc == .c. ? "Caught" : tc == .g. ? "Seen" : "Not seen yet"/"Caught"/'
plant seen-row-says-caught       's/"%d \/ %d", S.dex_seen, S.dex_total);/"%d \/ %d", S.dex_caught, S.dex_total);/'
plant types-unaligned            's/second = R_END_X - 32;/second = R_END_X - 40;/'
plant type-unknown-silent        's/p \&\& p->type1 >= 0 ? NULL : "Unknown"/NULL/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

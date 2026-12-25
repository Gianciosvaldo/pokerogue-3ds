#!/bin/sh
# The Egg Summary screen: show egsummary_screen_test can fail. Each plant changes one line of a copy of source/egsummary_screen.c, rebuilds the test with it and
# runs it; every copy must exit 1.
# Usage: tests/egsummary_screen_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/egsummary-screen-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
# plant <name> <sed expression>
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/egsummary_screen.c" "$WORK/egsummary_screen.c"
  sed -i "$EXPR" "$WORK/egsummary_screen.c"
  n=$(diff "$HERE/../source/egsummary_screen.c" "$WORK/egsummary_screen.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" ESS_SCREEN="$WORK/egsummary_screen.c" ESS_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
# the grid
plant grid-x                       's|#define ICON_X0 ((320 - ESS_COLS \* CELL_W) / 2)|#define ICON_X0 ((320 - ESS_COLS * CELL_W) / 2 + 1)|'
plant grid-y                       's|#define ICON_Y0 3|#define ICON_Y0 4|'
plant grid-cell-width              's|#define CELL_W 28|#define CELL_W 27|'
plant grid-cell-height             's|#define CELL_H 24|#define CELL_H 23|'
plant icon-centre-x                's|x + (float)CELL_W / 2, y + 11\.0f|x + (float)CELL_W / 2 + 1.0f, y + 11.0f|'
plant icon-centre-y                's|y + 11\.0f + jump|y + 12.0f + jump|'
plant icon-scale                   's|jump, 1\.0f, RR_RGBA(255, 255, 255, 255));|jump, 0.5f, RR_RGBA(255, 255, 255, 255));|'
plant icon-faded                   's|jump, 1\.0f, RR_RGBA(255, 255, 255, 255));|jump, 1.0f, RR_RGBA(255, 255, 255, 128));|'
plant icon-form-ignored            's|ra_icon(h->species, h->form,|ra_icon(h->species, 0,|'
plant icon-shiny-ignored           's|h->gender == 1 ? 1 : 0, h->shiny, x +|h->gender == 1 ? 1 : 0, false, x +|'
plant bob-period                   's|ui_real_now() / 200\.0f|ui_real_now() / 400.0f|'
plant bob-on-the-game-clock        's|ui_real_now() / 200\.0f|ui_now() / 200.0f|'
plant sprite-time-from-the-game-clock 's|ra_sprite_draw(SPR_X, SPR_Y, (uint32_t)(ui_real_now() - S\.sprite_t0)|ra_sprite_draw(SPR_X, SPR_Y, (uint32_t)(ui_now() - S.sprite_t0)|'
plant sprite-start-on-the-game-clock 's|^  S\.sprite_t0 = ui_real_now();|  S.sprite_t0 = ui_now();|'
plant bob-active                   's|-2\.0f \* (float)bob : mode|-3.0f * (float)bob : mode|'
plant bob-passive                  's|-1\.0f \* (float)bob : 0\.0f;|-2.0f * (float)bob : 0.0f;|'
plant animate-never                's|S\.animate\[i\] = S\.icon\[i\]\.animate ? 1 : 0;|S.animate[i] = 0;|'
plant order-ignored                's|S\.H\[i\] = a->hatches\[order\[i\]\];|S.H[i] = a->hatches[i];|'
plant star-x                       's|"images/ui/shiny_small", NULL, x + 20\.0f, y, \&o);|"images/ui/shiny_small", NULL, x + 19.0f, y, \&o);|'
plant capsule-y                    's|"images/ui/ha_capsule", NULL, x + 20\.0f, y + 8\.0f|"images/ui/ha_capsule", NULL, x + 20.0f, y + 9.0f|'
plant owned-y                      's|"images/ui/icon_owned", NULL, x + 20\.0f, y + 16\.0f|"images/ui/icon_owned", NULL, x + 20.0f, y + 15.0f|'
plant egg-move-marker-x            's|"images/ui/icon_egg_move", NULL, x, y|"images/ui/icon_egg_move", NULL, x + 1.0f, y|'
plant variant-tint-1               's|0x20f8f0, 0xe81048}; /\* getVariantTint|0x20f8f1, 0xe81048}; /* getVariantTint|'
plant marks-tint-variant           's|^      o\.tint = rgb(VARIANT_TINT\[h->variant >= 0 \&\& h->variant < 3 ? h->variant : 0\], 255);|      o.tint = rgb(VARIANT_TINT[0], 255);|'
plant panel-star-tint-variant      's|^    o\.tint = rgb(VARIANT_TINT\[h->variant >= 0 \&\& h->variant < 3 ? h->variant : 0\], 255);|    o.tint = rgb(VARIANT_TINT[0], 255);|'
plant cursor-x                     's|(float)(ICON_X0 + (c % ESS_COLS) \* CELL_W)|(float)(ICON_X0 + 1 + (c % ESS_COLS) * CELL_W)|'
plant cursor-height                's|CELL_W, CELL_H, 6);|CELL_W, CELL_H - 2, 6);|'
# the two panels and the box: parts of upstream's egg_summary_bg
plant light-source                 's|{ tile(14, 40, 81, 60,|{ tile(14, 41, 81, 60,|'
plant dark-source                  's|{ tile(108, 8, 192, 165,|{ tile(108, 9, 192, 165,|'
plant tile-gap                     's|for (int dx = 0; dx < w; dx += tw) {|for (int dx = 0; dx < w; dx += tw + 1) {|'
plant tile-overflows               's|f\.w = f\.src_w = (int16_t)(w - dx < tw ? w - dx : tw);|f.w = f.src_w = (int16_t)tw;|'
plant tile-short                   's|f\.h = f\.src_h = (int16_t)(h - dy < th ? h - dy : th);|f.h = f.src_h = (int16_t)(h - dy < th ? h - dy - 1 : th);|'
plant no-art-no-colour             's|rr_rect((float)x, (float)y, (float)w, (float)h, plain);|(void)plain;|'
plant frame-colour                 's|rr_rect(LEFT_X, TOP_Y, LEFT_W, PICTURE_H, ART_FRAME);|rr_rect(LEFT_X, TOP_Y, LEFT_W, PICTURE_H, ART_BAND);|'
plant light-pattern-inset          's|light_pattern(LEFT_X + 5,|light_pattern(LEFT_X + 4,|'
plant name-bar-gone                's|bar(LEFT_X, NAME_BAR_Y, LEFT_W);|(void)0;|'
plant bar-square-gone              's|rr_rect((float)x + 5, (float)y + 5, 4, 4, ART_DOT);|(void)0;|'
plant rows-gone                    's|rr_rect(LEFT_X, ABILITY_Y, LEFT_W, BOTTOM_Y - ABILITY_Y, ART_ROWS);|(void)0;|'
plant first-band-gone              's|rr_rect(LEFT_X, ABILITY_Y + ABILITY_H, LEFT_W, BAND_H, ART_BAND);|(void)0;|'
plant second-band-gone             's|rr_rect(LEFT_X, NATURE_Y + NATURE_H, LEFT_W, BAND_H, ART_BAND);|(void)0;|'
plant ability-bullet-gone          's|rr_rect(LEFT_X + 5, ABILITY_Y + 9, 4, 4, ART_BULLET);|(void)0;|'
plant nature-bullet-gone           's|rr_rect(LEFT_X + 5, NATURE_Y + 8, 4, 4, ART_BULLET);|(void)0;|'
plant form-bullet-gone             's|rr_rect(LEFT_X + 5, FORM_Y + 8, 4, 4, ART_BULLET);|(void)0;|'
plant left-edge-gone               's|edge(LEFT_X, TOP_Y, LEFT_W, BOTTOM_Y - TOP_Y);|(void)0;|'
plant right-edge-gone              's|edge(RIGHT_X, TOP_Y, RIGHT_W, BOTTOM_Y - TOP_Y);|(void)0;|'
plant chart-pattern-gone           's|dark_pattern(RIGHT_X, TOP_Y, RIGHT_W, MOVES_BAR_Y - TOP_Y);|(void)0;|'
plant moves-bar-gone               's|bar(RIGHT_X, MOVES_BAR_Y, RIGHT_W);|(void)0;|'
plant moves-rows-gone              's|rr_rect(RIGHT_X, MOVES_BAR_Y + BAR_HEIGHT, RIGHT_W, BOTTOM_Y - MOVES_BAR_Y - BAR_HEIGHT, ART_ROWS);|(void)0;|'
plant box-pattern-gone             's|dark_pattern(0, 0, 320, GRID_H);|(void)0;|'
plant box-bottom-edge              's|rr_rect(0, GRID_H - 1, 320, 1, ART_BLACK);|(void)0;|'
plant box-side-edge                's|rr_rect(318, 0, 2, GRID_H, ART_EDGE);|(void)0;|'
# the words on the top screen
plant dex-position                 's|LEFT_X + LEFT_W - 8, NAME_BAR_Y + 2, num|LEFT_X + LEFT_W - 9, NAME_BAR_Y + 2, num|'
plant name-position                's|text_draw(TS_EGG_SUMMARY_NAME, LEFT_X + 14,|text_draw(TS_EGG_SUMMARY_NAME, LEFT_X + 15,|'
plant candy-text-position          's|text_draw(TS_SUMMARY, 36\.0f, 14\.0f, count|text_draw(TS_SUMMARY, 36.0f, 15.0f, count|'
plant candy-icon-position          's|"images/items", "candy", 6\.0f, 6\.0f|"images/items", "candy", 7.0f, 6.0f|'
plant candy-overlay-colour         's|c\.tint = rgb(overlay, 255);|c.tint = rgb(candy, 255);|'
plant candy-rainbow-colour         's|if (I->rainbow) {|if (!I->rainbow) {|'
plant tier-icon-position           's|"images/egg/egg_icons", frame, 26\.0f, 108\.0f|"images/egg/egg_icons", frame, 27.0f, 108.0f|'
plant tier-icon-scale              's|o\.scale_x = o\.scale_y = 2\.0f;|o.scale_x = o.scale_y = 1.0f;|'
plant tier-frame-manaphy           's|if (I->manaphy) snprintf(frame|if (!I->manaphy) snprintf(frame|'
plant gender-x                     's|text_draw(TS_WINDOW, 176\.0f, 10\.0f, I->gender == 1|text_draw(TS_WINDOW, 175.0f, 10.0f, I->gender == 1|'
plant gender-colours-swapped       's|g\.color = I->gender == 1 ?|g.color = I->gender == 0 ?|'
plant gender-new-x                 's|text_draw(TS_WINDOW, 174\.0f, 10\.0f, "(+)"|text_draw(TS_WINDOW, 173.0f, 10.0f, "(+)"|'
plant shiny-star-y                 's|"images/ui/shiny", NULL, 176\.0f, 31\.0f|"images/ui/shiny", NULL, 176.0f, 32.0f|'
plant shiny-new-x                  's|text_draw(TS_WINDOW, 174\.0f, 30\.0f, "(+)"|text_draw(TS_WINDOW, 175.0f, 30.0f, "(+)"|'
plant ability-row-y                's|draw_labelled(ABILITY_Y + 3,|draw_labelled(ABILITY_Y + 2,|'
plant nature-row-y                 's|draw_labelled(NATURE_Y + 2,|draw_labelled(NATURE_Y + 3,|'
plant form-row-y                   's|draw_labelled(FORM_Y + 2,|draw_labelled(FORM_Y + 3,|'
plant label-x                      's|text_draw(TS_WINDOW, LABEL_X, y, label, \&l);|text_draw(TS_WINDOW, LABEL_X + 1.0f, y, label, \&l);|'
plant text-x                       's|text_draw(TS_WINDOW, LABEL_X + 4\.0f, y, text, \&t);|text_draw(TS_WINDOW, LABEL_X + 5.0f, y, text, \&t);|'
plant label-blue-inverted          's|text_opts l = blue ? blue_text() : text_defaults();|text_opts l = !blue ? blue_text() : text_defaults();|'
plant ability-money-inverted       's|if (money) {|if (!money) {|'
plant form-hidden-ignored          's|if (I->form_visible) {|if (1) {|'
plant gender-hidden-ignored        's|if (I->gender_visible) {|if (1) {|'
plant shiny-hidden-ignored         's|if (I->shiny) {|if (1) {|'
# the hexagon
plant hex-scale                    's|#define CHART_R 32\.0f|#define CHART_R 30.0f|'
plant hex-label-distance           's|MULT\[s\]\[0\] + 4\.0f \* side;|MULT[s][0] + 2.0f * side;|'
plant hex-label-alignment          's|const float align = side > 0 ? 0\.0f : side < 0 ? 1\.0f : 0\.5f;|const float align = 0.5f;|'
plant hex-top-label-low            's|MULT\[s\]\[1\] < 0 ? y - 18\.0f : y + 2\.0f|MULT[s][1] < 0 ? y - 14.0f : y + 2.0f|'
plant hex-side-name-low            's|draw_run(x, y - 16\.0f, align, top, o, 1);|draw_run(x, y - 14.0f, align, top, o, 1);|'
plant hex-bg-alpha                 's|RR_RGBA(0xd8, 0xe0, 0xf0, 159)|RR_RGBA(0xd8, 0xe0, 0xf0, 160)|'
plant hex-fill-alpha-green         's|rgb(0x98d8a0, 191)|rgb(0x98d8a0, 190)|'
plant hex-gold-inverted            's|all31 ? rgb(0xf8d038, 191)|!all31 ? rgb(0xf8d038, 191)|'
plant hex-all31-at-30              's|if (I->iv\[k\]\.value != 31) all31 = false;|if (I->iv[k].value < 30) all31 = false;|'
plant hex-value-scaled-wrong       's|const float f = (float)I->iv\[k\]\.value / 31\.0f;|const float f = (float)I->iv[k].value / 32.0f;|'
plant hex-notches-filled           's|if (xs\[i + 1\] > xs\[i\]) rr_rect(xs\[i\], (float)y, xs\[i + 1\] - xs\[i\], 1, c);|if (xs[i + 1] > xs[i]) rr_rect(xs[0], (float)y, xs[k - 1] - xs[0], 1, c);|'
plant hex-vertex-order             's|static const int CHART_IDX\[6\] = {0, 1, 2, 5, 4, 3};|static const int CHART_IDX[6] = {0, 1, 2, 3, 4, 5};|'
plant hex-diff-misses-one          's|if (I->iv\[s\]\.diff > 0) snprintf|if (I->iv[s].diff > 1) snprintf|'
plant hex-diff-blue-lost           's|if (I->iv\[s\]\.diff > 0) {|if (0) {|'
plant hex-perfect-not-gold         's|if (I->iv\[s\]\.perfect) {|if (0) {|'
plant hex-font                     's|text_draw(TS_WINDOW, x, y, text\[i\], \&opts\[i\]);|text_draw(TS_STATS_HEXAGON, x, y, text[i], \&opts[i]);|'
# the egg moves
plant bar-y                        's|#define BAR_Y 147\.0f|#define BAR_Y 148.0f|'
plant bar-y-step                   's|#define BAR_STEP 22\.0f|#define BAR_STEP 21.0f|'
plant bar-width                    's|#define BAR_W 172\.0f|#define BAR_W 168.0f|'
plant bar-height                   's|#define BAR_H 20\.0f|#define BAR_H 17.0f|'
plant bar-type-unknown             's|if (I->egg_move\[m\]\.type >= 0) gm_enum_lower|if (0) gm_enum_lower|'
plant bar-label-x                  's|text_draw(TS_WINDOW, BAR_X + BAR_W / 2, y + 2\.0f,|text_draw(TS_WINDOW, BAR_X + BAR_W / 2 + 2.0f, y + 2.0f,|'
plant bar-label-font               's|text_draw(TS_WINDOW, BAR_X + BAR_W / 2, y + 2\.0f,|text_draw(TS_MOVE_LABEL, BAR_X + BAR_W / 2, y + 2.0f,|'
plant egg-moves-untitled           's|text_draw(TS_WINDOW, BAR_X + BAR_W / 2, MOVES_BAR_Y + 2, S\.label_moves, \&h);|(void)h;|'
# input
plant block-edge                   's|< (float)S\.args\.block_ms) {|<= (float)S.args.block_ms) {|'
plant block-ignored                's|if (ui_now() - S\.opened_ms < (float)S\.args\.block_ms) {|if (0) {|'
plant block-no-error-sound         's|ui_play_error();|(void)0;|'
plant exit-twice                   's|S\.left = true;|S.left = false;|'
plant exit-no-sound                's|      ui_play_select();$|      (void)0;|'
plant move-sound-always            's|if (ess_input(\&S\.G, (sg_dir)(b - BTN_UP))) ui_play_select();|ess_input(\&S.G, (sg_dir)(b - BTN_UP)), ui_play_select();|'
plant touch-col-edge               's|if (col >= ESS_COLS \|\| row >= ESS_ROWS) return false;|if (col > ESS_COLS \|\| row >= ESS_ROWS) return false;|'
plant touch-hint-band              's|if (y >= GRID_H) return|if (y >= GRID_H - 80) return|'
plant touch-empty-cell             's|if (ess_cell_hatch(\&S\.G, cell) < 0) return false; /\* an empty cell \*/|/* an empty cell */|'
# the sprite
plant sprite-delay                 's|#define SPR_DELAY_MS 120\.0f|#define SPR_DELAY_MS 0.0f|'
plant sprite-gender                's|ra_sprite_load(h->species, h->form, h->gender == 1 ? 1 : 0, h->shiny);|ra_sprite_load(h->species, h->form, 0, h->shiny);|'
plant sprite-form                  's|S\.sprite_ok = ra_sprite_load(h->species, h->form,|S.sprite_ok = ra_sprite_load(h->species, 0,|'
plant sprite-shiny                 's|h->gender == 1 ? 1 : 0, h->shiny);$|h->gender == 1 ? 1 : 0, false);|'
plant sprite-wait-not-reset        's|    S\.sprite_wait = 0;$|    (void)0;|'
plant sprite-tick-missing          's|^  pxa_tick(dt);|  (void)dt;|'
plant sprite-draw-position         's|ra_sprite_draw(SPR_X, SPR_Y,|ra_sprite_draw(SPR_X, SPR_Y + 1,|'
plant sprite-shrunk                's|#define SPR_MAX_H 122\.0f|#define SPR_MAX_H 84.0f|'
# the screen
plant scroll-bar-always            's|if (total_rows <= ESS_ROWS) return;|if (total_rows < ESS_ROWS) return;|'
plant scroll-bar-x                 's|#define SCROLL_X (ICON_X0 + ESS_COLS \* CELL_W)|#define SCROLL_X (ICON_X0 + ESS_COLS * CELL_W + 1)|'
plant scroll-bar-short             's|#define SCROLL_H (ESS_ROWS \* CELL_H - 6)|#define SCROLL_H (ESS_ROWS * CELL_H - 16)|'
plant bottom-not-filled            's|rr_rect(0, 0, 320, 240, ART_EDGE);|rr_rect(0, 0, 320, 230, ART_EDGE);|'
plant top-not-filled               's|rr_rect(0, 0, 400, 240, ART_BLACK);|rr_rect(0, 0, 400, 200, ART_BLACK);|'
plant top-without-details          's|^    draw_details();|    (void)0;|'
plant top-stale-details            's|^    refresh_info();|    (void)0;|'
plant hint-y                       's|#define HINT_Y 222|#define HINT_Y 224|'
plant hint-font                    's|text_draw(TS_WINDOW, hint_x(TS_WINDOW, HINT_X, HINTS, i)|text_draw(TS_INSTRUCTIONS_TEXT, hint_x(TS_WINDOW, HINT_X, HINTS, i)|'
plant empty-opens                  's|if (a->n < 1) { /\* nothing to show|if (a->n < 0) { /* nothing to show|'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

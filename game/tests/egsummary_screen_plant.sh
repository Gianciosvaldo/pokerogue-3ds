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
plant grid-x                      's|#define ICON_X0 ((CANVAS_W - ESS_COLS \* CELL) / 2)|#define ICON_X0 ((CANVAS_W - ESS_COLS * CELL) / 2 + 1)|'
plant grid-y                 's|#define ICON_Y0 9$|#define ICON_Y0 10|'
plant grid-cell              's|#define CELL 18$|#define CELL 19|'
plant icon-x-offset          's|x - 2.0f + 8.0f, y + 2.0f + 8.0f + jump|x + 8.0f, y + 2.0f + 8.0f + jump|'
plant icon-y-offset          's|x - 2.0f + 8.0f, y + 2.0f + 8.0f + jump|x - 2.0f + 8.0f, y + 8.0f + jump|'
plant icon-scale             's|jump, 0.5f, RR_RGBA(255, 255, 255, 255));|jump, 1.0f, RR_RGBA(255, 255, 255, 255));|'
plant icon-form-ignored      's|ra_icon(h->species, h->form,|ra_icon(h->species, 0,|'
plant icon-shiny-ignored     's|h->gender == 1 ? 1 : 0, h->shiny, x - 2.0f|h->gender == 1 ? 1 : 0, false, x - 2.0f|'
plant bob-period             's|ui_now() / 200.0f|ui_now() / 400.0f|'
plant bob-active             's|-2.0f \* (float)bob : mode|-3.0f * (float)bob : mode|'
plant bob-passive            's|-1.0f \* (float)bob : 0.0f;|-2.0f * (float)bob : 0.0f;|'
plant animate-never          's|S.animate\[i\] = S.icon\[i\].animate ? 1 : 0;|S.animate[i] = 0;|'
plant order-ignored          's|S.H\[i\] = a->hatches\[order\[i\]\];|S.H[i] = a->hatches[i];|'
plant star-x                 's|img_draw_opts("images/ui/shiny_small", NULL, x + 12.0f, y + 2.0f, \&o);|img_draw_opts("images/ui/shiny_small", NULL, x + 11.0f, y + 2.0f, \&o);|'
plant capsule-y              's|"images/ui/ha_capsule", NULL, x + 12.0f, y + 8.0f|"images/ui/ha_capsule", NULL, x + 12.0f, y + 9.0f|'
plant owned-y                's|"images/ui/icon_owned", NULL, x + 12.0f, y + 14.0f|"images/ui/icon_owned", NULL, x + 12.0f, y + 15.0f|'
plant egg-move-marker-x      's|"images/ui/icon_egg_move", NULL, x, y + 2.0f|"images/ui/icon_egg_move", NULL, x + 1.0f, y + 2.0f|'
plant marks-scale            's|    o.scale_x = o.scale_y = 0.5f;$|    o.scale_x = o.scale_y = 0.6f;|'
plant variant-tint-1         's|{0xf8c020, 0x20f8f0, 0xe81048}; /\* getVariantTint: the variant|{0xf8c020, 0x20f8f1, 0xe81048}; /* getVariantTint: the variant|'
plant marks-tint-variant     's|      o.tint = rgb(VARIANT_TINT\[h->variant >= 0 \&\& h->variant < 3 ? h->variant : 0\], 255);|      o.tint = rgb(VARIANT_TINT[0], 255);|'
plant cursor-x               's|(float)(ICON_X0 - 1 + (c % ESS_COLS) \* CELL)|(float)(ICON_X0 + (c % ESS_COLS) * CELL)|'
plant cursor-y               's|(float)(ICON_Y0 + 1 + (c / ESS_COLS) \* CELL)|(float)(ICON_Y0 + (c / ESS_COLS) * CELL)|'
# the panel
plant dex-position                's|text_draw(TS_EGG_SUMMARY_DEX, 18.0f, 14.0f|text_draw(TS_EGG_SUMMARY_DEX, 19.0f, 14.0f|'
plant name-position               's|#define NAME_Y 126.0f|#define NAME_Y 127.0f|'
plant name-not-centred            's|    n.origin_x = 0.5f;|    n.origin_x = 0.0f;|'
plant candy-text-position         's|text_draw(TS_SUMMARY, 30.0f, 40.0f, count|text_draw(TS_SUMMARY, 30.0f, 41.0f, count|'
plant candy-icon-position         's|"images/items", "candy", 16.0f, 42.0f|"images/items", "candy", 17.0f, 42.0f|'
plant candy-overlay-colour   's|c.tint = rgb(overlay, 255);|c.tint = rgb(candy, 255);|'
plant candy-rainbow-colour   's|    if (I->rainbow) {|    if (!I->rainbow) {|'
plant tier-icon-position          's|"images/egg/egg_icons", frame, 16.0f, 100.0f|"images/egg/egg_icons", frame, 17.0f, 100.0f|'
plant tier-icon-scale        's|o.scale_x = o.scale_y = 0.8f;|o.scale_x = o.scale_y = 0.7f;|'
plant tier-frame-manaphy     's|    if (I->manaphy) snprintf(frame|    if (!I->manaphy) snprintf(frame|'
plant gender-x                    's|text_draw(TS_WINDOW, 172.0f, 14.0f, I->gender == 1|text_draw(TS_WINDOW, 171.0f, 14.0f, I->gender == 1|'
plant gender-colours-swapped 's|g.color = I->gender == 1 ? RR_RGBA(0xf8, 0x98, 0x90, 255) : RR_RGBA(0x40, 0xc8, 0xf8, 255);|g.color = I->gender == 0 ? RR_RGBA(0xf8, 0x98, 0x90, 255) : RR_RGBA(0x40, 0xc8, 0xf8, 255);|'
plant gender-new-x                's|text_draw(TS_WINDOW, 170.0f, 14.0f, "(+)"|text_draw(TS_WINDOW, 169.0f, 14.0f, "(+)"|'
plant shiny-star-y                's|img_draw_opts("images/ui/shiny", NULL, 172.0f, 36.0f|img_draw_opts("images/ui/shiny", NULL, 172.0f, 37.0f|'
plant shiny-star-scale       's|o.scale_x = o.scale_y = 0.75f;|o.scale_x = o.scale_y = 0.8f;|'
plant shiny-new-x                 's|text_draw(TS_WINDOW, 170.0f, 34.0f, "(+)"|text_draw(TS_WINDOW, 171.0f, 34.0f, "(+)"|'
plant form-label-y                's|#define FORM_Y 146.0f|#define FORM_Y 147.0f|'
plant ability-label-y             's|#define ABILITY_Y 166.0f|#define ABILITY_Y 167.0f|'
plant nature-label-y              's|#define NATURE_Y 186.0f|#define NATURE_Y 187.0f|'
plant label-x                     's|text_draw(TS_WINDOW, LABEL_X, y, label, \&l);|text_draw(TS_WINDOW, LABEL_X + 1.0f, y, label, \&l);|'
plant text-x                      's|text_draw(TS_WINDOW, LABEL_X + 4.0f, y, text, \&t);|text_draw(TS_WINDOW, LABEL_X + 5.0f, y, text, \&t);|'
plant label-blue-inverted         's|  text_opts l = blue ? blue_text() : text_defaults();|  text_opts l = !blue ? blue_text() : text_defaults();|'
plant ability-money-inverted 's|  if (money) {|  if (!money) {|'
plant form-hidden-ignored    's|  if (I->form_visible) draw_labelled|  if (1) draw_labelled|'
plant gender-hidden-ignored  's|  if (I->gender_visible) {|  if (1) {|'
plant shiny-hidden-ignored   's|  if (I->shiny) {|  if (1) {|'
# the hexagon
plant hex-scale                   's|#define CHART_R 40.0f|#define CHART_R 38.0f|'
plant hex-label-distance          's|const float x = CHART_CX + CHART_R \* MULT\[s\]\[0\] + 4.0f \* side;|const float x = CHART_CX + CHART_R * MULT[s][0] + 2.0f * side;|'
plant hex-label-alignment         's|const float align = side > 0 ? 0.0f : side < 0 ? 1.0f : 0.5f;|const float align = 0.5f;|'
plant hex-top-label-low           's|MULT\[s\]\[1\] < 0 ? -18.0f : 3.0f);|MULT[s][1] < 0 ? -12.0f : 3.0f);|'
plant hex-bg-alpha           's|RR_RGBA(0xd8, 0xe0, 0xf0, 159)|RR_RGBA(0xd8, 0xe0, 0xf0, 160)|'
plant hex-fill-alpha-green   's|rgb(0x98d8a0, 191)|rgb(0x98d8a0, 190)|'
plant hex-gold-inverted      's|all31 ? rgb(0xf8d038, 191) : rgb(0x98d8a0, 191)|!all31 ? rgb(0xf8d038, 191) : rgb(0x98d8a0, 191)|'
plant hex-all31-at-30        's|if (I->iv\[k\].value != 31) all31 = false;|if (I->iv[k].value < 30) all31 = false;|'
plant hex-value-scaled-wrong 's|const float f = (float)I->iv\[k\].value / 31.0f;|const float f = (float)I->iv[k].value / 32.0f;|'
plant hex-notches-filled    's|if (xs\[i + 1\] > xs\[i\]) rr_rect(xs\[i\], (float)y, xs\[i + 1\] - xs\[i\], 1, c);|if (xs[i + 1] > xs[i]) rr_rect(xs[0], (float)y, xs[k - 1] - xs[0], 1, c);|'
plant hex-vertex-order       's|static const int CHART_IDX\[6\] = {0, 1, 2, 5, 4, 3};|static const int CHART_IDX[6] = {0, 1, 2, 3, 4, 5};|'
plant hex-diff-misses-one     's|if (I->iv\[s\].diff > 0) snprintf|if (I->iv[s].diff > 1) snprintf|'
plant hex-diff-blue-lost          's|      if (I->iv\[s\].diff > 0) {|      if (0) {|'
plant hex-perfect-not-gold   's|    if (I->iv\[s\].perfect) {|    if (0) {|'
plant hex-font                    's|text_draw(TS_INSTRUCTIONS_TEXT, x0, y + 8.0f, val, \&v);|text_draw(TS_STATS_HEXAGON, x0, y + 8.0f, val, \&v);|'
# the egg moves
plant bar-y-step                  's|#define BAR_STEP 18.0f|#define BAR_STEP 19.0f|'
plant bar-width                   's|#define BAR_W 168.0f|#define BAR_W 160.0f|'
plant bar-type-unknown       's|if (I->egg_move\[m\].type >= 0) gm_enum_lower|if (0) gm_enum_lower|'
plant bar-label-x                 's|text_draw(TS_MOVE_LABEL, BAR_X + BAR_W / 2, y + 4.0f|text_draw(TS_MOVE_LABEL, BAR_X + BAR_W / 2 + 2.0f, y + 4.0f|'
plant bar-label-font              's|text_draw(TS_MOVE_LABEL, BAR_X + BAR_W / 2, y + 4.0f|text_draw(TS_STATS_HEXAGON, BAR_X + BAR_W / 2, y + 4.0f|'
# input
plant block-edge             's|< (float)S.args.block_ms) {|<= (float)S.args.block_ms) {|'
plant block-ignored          's|if (ui_now() - S.opened_ms < (float)S.args.block_ms) {|if (0) {|'
plant block-no-error-sound   's|        ui_play_error();|        (void)0;|'
plant exit-twice             's|      S.left = true;|      S.left = false;|'
plant exit-no-sound          's|      ui_play_select();$|      (void)0;|'
plant move-sound-always      's|if (ess_input(\&S.G, (sg_dir)(b - BTN_UP))) ui_play_select();|ess_input(\&S.G, (sg_dir)(b - BTN_UP)), ui_play_select();|'
plant touch-col-edge         's|if (col >= ESS_COLS \|\| row >= ESS_ROWS) return false;|if (col > ESS_COLS \|\| row >= ESS_ROWS) return false;|'
plant touch-hint-band        's|if (y >= HINT_Y - 8) return|if (y >= HINT_Y - 80) return|'
plant touch-empty-cell       's|  if (ess_cell_hatch(\&S.G, cell) < 0) return false; /\* an empty cell \*/|  /* an empty cell */|'
# the sprite
plant sprite-delay           's|#define SPR_DELAY_MS 120.0f|#define SPR_DELAY_MS 0.0f|'
plant sprite-gender          's|S.sprite_ok = ra_sprite_load(h->species, h->form, h->gender == 1 ? 1 : 0, h->shiny);|S.sprite_ok = ra_sprite_load(h->species, h->form, 0, h->shiny);|'
plant sprite-form            's|S.sprite_ok = ra_sprite_load(h->species, h->form,|S.sprite_ok = ra_sprite_load(h->species, 0,|'
plant sprite-shiny           's|h->gender == 1 ? 1 : 0, h->shiny);$|h->gender == 1 ? 1 : 0, false);|'
plant sprite-wait-not-reset  's|    S.sprite_wait = 0;$|    (void)0;|'
plant sprite-tick-missing    's|^  pxa_tick(dt);|  (void)dt;|'
plant sprite-draw-position        's|ra_sprite_draw(SPR_X, SPR_Y,|ra_sprite_draw(SPR_X, SPR_Y + 1,|'
# the screen
plant scroll-bar-always      's|if (total_rows <= ESS_ROWS) return;|if (total_rows < ESS_ROWS) return;|'
plant scroll-bar-x           's|#define SCROLL_X (ICON_X0 + ESS_COLS \* CELL)|#define SCROLL_X (ICON_X0 + ESS_COLS * CELL + 1)|'
plant bottom-not-filled      's|  rr_rect(0, 0, 320, 240, BG_COLOR); /\* the whole screen|  rr_rect(0, 0, 320, 230, BG_COLOR); /* the whole screen|'
plant canvas-size            's|#define CANVAS_H 180$|#define CANVAS_H 170|'
plant top-not-filled              's|    rr_rect(0, 0, 400, 240, BG_COLOR);|    rr_rect(0, 0, 400, 200, BG_COLOR);|'
plant top-without-details         's|^    draw_details();|    (void)0;|'
plant top-stale-details           's|^    refresh_info();|    (void)0;|'
plant grid-window-moved           's|ui_window(ICON_X0 - 6, ICON_Y0 - 6,|ui_window(ICON_X0 - 5, ICON_Y0 - 6,|'
plant left-window-gone            's|  ui_window(8, 8, 184, 224, WIN_NORMAL);|  (void)0;|'
plant egg-moves-untitled          's|  text_draw(TS_WINDOW, BAR_X + BAR_W / 2, MOVES_Y, S.label_moves, \&h);|  (void)h;|'
plant hint-y                 's|#define HINT_Y 224|#define HINT_Y 220|'
plant empty-opens            's|if (a->n < 1) { /\* nothing to show|if (a->n < 0) { /* nothing to show|'
plant icon-fallback-white      's|ra_icon(h->species, h->form, h->gender == 1 ? 1 : 0, h->shiny, x - 2.0f + 8.0f, y + 2.0f + 8.0f + jump, 0.5f, RR_RGBA(255, 255, 255, 255));|ra_icon(h->species, h->form, h->gender == 1 ? 1 : 0, h->shiny, x - 2.0f + 8.0f, y + 2.0f + 8.0f + jump, 0.5f, RR_RGBA(255, 255, 255, 128));|'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

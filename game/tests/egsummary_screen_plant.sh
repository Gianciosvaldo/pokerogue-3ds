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
plant grid-x                 's|#define ICON_X0 112 |#define ICON_X0 113 |'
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
plant dex-position           's|text_draw(TS_EGG_SUMMARY_DEX, 84.0f, 107.0f|text_draw(TS_EGG_SUMMARY_DEX, 85.0f, 107.0f|'
plant dex-size               's|    t.font_px = 78;|    t.font_px = 70;|'
plant name-position          's|text_draw(TS_EGG_SUMMARY_NAME, 7.0f, 109.0f|text_draw(TS_EGG_SUMMARY_NAME, 7.0f, 110.0f|'
plant name-size              's|^    n.font_px = 64;|    n.font_px = 60;|'
plant candy-text-position    's|text_draw(TS_SUMMARY, 14.0f, 40.0f, count|text_draw(TS_SUMMARY, 14.0f, 41.0f, count|'
plant candy-icon-position    's|img_draw_opts("images/items", "candy", 4.5f, 40.0f|img_draw_opts("images/items", "candy", 5.0f, 40.0f|'
plant candy-overlay-colour   's|c.tint = rgb(overlay, 255);|c.tint = rgb(candy, 255);|'
plant candy-rainbow-colour   's|    if (I->rainbow) {|    if (!I->rainbow) {|'
plant tier-icon-position     's|"images/egg/egg_icons", frame, -5.0f, 90.0f|"images/egg/egg_icons", frame, -4.0f, 90.0f|'
plant tier-icon-scale        's|o.scale_x = o.scale_y = 0.8f;|o.scale_x = o.scale_y = 0.7f;|'
plant tier-frame-manaphy     's|    if (I->manaphy) snprintf(frame|    if (!I->manaphy) snprintf(frame|'
plant gender-x               's|(float)PX + 89.0f, (float)PY - 2.0f, I->gender == 1|(float)PX + 88.0f, (float)PY - 2.0f, I->gender == 1|'
plant gender-colours-swapped 's|g.color = I->gender == 1 ? RR_RGBA(0xf8, 0x98, 0x90, 255) : RR_RGBA(0x40, 0xc8, 0xf8, 255);|g.color = I->gender == 0 ? RR_RGBA(0xf8, 0x98, 0x90, 255) : RR_RGBA(0x40, 0xc8, 0xf8, 255);|'
plant gender-new-x           's|(float)PX + 79.0f, (float)PY - 2.0f, "(+)"|(float)PX + 78.0f, (float)PY - 2.0f, "(+)"|'
plant shiny-star-y           's|(float)PX + 82.0f, (float)PY + 87.0f, \&o|(float)PX + 82.0f, (float)PY + 88.0f, \&o|'
plant shiny-star-scale       's|o.scale_x = o.scale_y = 0.75f;|o.scale_x = o.scale_y = 0.8f;|'
plant shiny-new-x            's|(float)PX + 72.0f, (float)PY + 87.0f, "(+)"|(float)PX + 73.0f, (float)PY + 87.0f, "(+)"|'
plant form-label-y           's|draw_labelled((float)PY + 153.0f, S.label_form|draw_labelled((float)PY + 154.0f, S.label_form|'
plant ability-label-y        's|draw_labelled((float)PY + 111.0f, S.label_ability|draw_labelled((float)PY + 112.0f, S.label_ability|'
plant nature-label-y         's|draw_labelled((float)PY + 126.0f, S.label_nature|draw_labelled((float)PY + 127.0f, S.label_nature|'
plant label-x                's|text_draw(TS_WINDOW, (float)PX + 23.0f, y, label, \&l);|text_draw(TS_WINDOW, (float)PX + 24.0f, y, label, \&l);|'
plant text-x                 's|text_draw(TS_WINDOW, (float)PX + 25.0f, y, text, \&t);|text_draw(TS_WINDOW, (float)PX + 26.0f, y, text, \&t);|'
plant label-blue-inverted    's|  if (blue) {|  if (!blue) {|'
plant ability-money-inverted 's|  if (money) {|  if (!money) {|'
plant form-hidden-ignored    's|  if (I->form_visible) draw_labelled|  if (1) draw_labelled|'
plant gender-hidden-ignored  's|  if (I->gender_visible) {|  if (1) {|'
plant shiny-hidden-ignored   's|  if (I->shiny) {|  if (1) {|'
# the hexagon
plant hex-scale              's|#define CHART_SCALE 0.7f|#define CHART_SCALE 0.75f|'
plant hex-label-distance     's|CHART_R \* MULT\[s\]\[0\] \* 1.325f;|CHART_R * MULT[s][0] * 1.3f;|'
plant hex-bg-alpha           's|RR_RGBA(0xd8, 0xe0, 0xf0, 159)|RR_RGBA(0xd8, 0xe0, 0xf0, 160)|'
plant hex-fill-alpha-green   's|rgb(0x98d8a0, 191)|rgb(0x98d8a0, 190)|'
plant hex-gold-inverted      's|all31 ? rgb(0xf8d038, 191) : rgb(0x98d8a0, 191)|!all31 ? rgb(0xf8d038, 191) : rgb(0x98d8a0, 191)|'
plant hex-all31-at-30        's|if (I->iv\[k\].value != 31) all31 = false;|if (I->iv[k].value < 30) all31 = false;|'
plant hex-value-scaled-wrong 's|const float f = (float)I->iv\[k\].value / 31.0f;|const float f = (float)I->iv[k].value / 32.0f;|'
plant hex-notches-filled    's|if (xs\[i + 1\] > xs\[i\]) rr_rect(xs\[i\], (float)y, xs\[i + 1\] - xs\[i\], 1, c);|if (xs[i + 1] > xs[i]) rr_rect(xs[0], (float)y, xs[k - 1] - xs[0], 1, c);|'
plant hex-vertex-order       's|static const int CHART_IDX\[6\] = {0, 1, 2, 5, 4, 3};|static const int CHART_IDX[6] = {0, 1, 2, 3, 4, 5};|'
plant hex-diff-misses-one     's|if (I->iv\[s\].diff > 0) snprintf|if (I->iv[s].diff > 1) snprintf|'
plant hex-diff-blue-lost     's|      if (I->iv\[s\].diff > 0) {|      if (0) {|'
plant hex-perfect-not-gold   's|    if (I->iv\[s\].perfect) {|    if (0) {|'
plant hex-font                's|o.font_px = (int)(64 \* CHART_SCALE);|o.font_px = 64;|'
# the egg moves
plant bar-y-step             's|6.0f \* (float)m, w = 92.0f|7.0f * (float)m, w = 92.0f|'
plant bar-width              's|w = 92.0f \* 0.44f|w = 92.0f * 0.5f|'
plant bar-type-unknown       's|if (I->egg_move\[m\].type >= 0) gm_enum_lower|if (0) gm_enum_lower|'
plant bar-label-x            's|(float)PX + (70.0f - 46.0f) \* 0.44f, y, I->egg_move\[m\].label|(float)PX + (70.0f - 46.0f) * 0.5f, y, I->egg_move[m].label|'
plant bar-label-font         's|o.font_px = (int)(48 \* 0.44f);|o.font_px = 48;|'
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
plant sprite-draw-position   's|ra_sprite_draw(SPR_X, SPR_Y,|ra_sprite_draw(SPR_X, SPR_Y + 1,|'
# the screen
plant scroll-bar-always      's|if (total_rows <= ESS_ROWS) return;|if (total_rows < ESS_ROWS) return;|'
plant scroll-bar-x           's|#define SCROLL_X (ICON_X0 + ESS_COLS \* CELL)|#define SCROLL_X (ICON_X0 + ESS_COLS * CELL + 1)|'
plant bottom-not-filled      's|  rr_rect(0, 0, 320, 240, BG_COLOR); /\* the whole screen|  rr_rect(0, 0, 320, 230, BG_COLOR); /* the whole screen|'
plant canvas-size            's|#define CANVAS_H 180$|#define CANVAS_H 170|'
plant top-screen-drawn-on-bottom 's|    if (ui_space(UI_PHYS_TOP)) rr_rect(0, 0, 400, 240,|    if (ui_space(UI_PHYS_TOP)) rr_rect(0, 0, 400, 200,|'
plant hint-y                 's|#define HINT_Y 224|#define HINT_Y 220|'
plant empty-opens            's|if (a->n < 1) { /\* nothing to show|if (a->n < 0) { /* nothing to show|'
plant icon-fallback-white      's|ra_icon(h->species, h->form, h->gender == 1 ? 1 : 0, h->shiny, x - 2.0f + 8.0f, y + 2.0f + 8.0f + jump, 0.5f, RR_RGBA(255, 255, 255, 255));|ra_icon(h->species, h->form, h->gender == 1 ? 1 : 0, h->shiny, x - 2.0f + 8.0f, y + 2.0f + 8.0f + jump, 0.5f, RR_RGBA(255, 255, 255, 128));|'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

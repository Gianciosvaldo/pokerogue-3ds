#!/bin/sh
# A move's background over the top screen's bands: show anim_bg_extension_test can fail. Each plant changes one line of a copy of source/battle_anim.c,
# rebuilds the test over it and runs it; every copy must make the test fail.
# Usage: tests/anim_bg_extension_plant.sh   (from any folder; needs libjansson like the test)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/anim-bg-ext-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/battle_anim.c" "$WORK/battle_anim.c"
  sed -i "$EXPR" "$WORK/battle_anim.c"
  n=$(diff "$HERE/../source/battle_anim.c" "$WORK/battle_anim.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" ABG_SRC="$WORK/battle_anim.c" ABG_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
}
# the reflected copy: flipped and put with its edge on the field's edge
plant x-not-flipped             's/o.scale_x = -base->scale_x, x = 2 \* ex - x;/x = 2 * ex - x;/'
plant y-not-flipped             's/o.scale_y = -base->scale_y, y = 2 \* ey - y;/y = 2 * ey - y;/'
plant x-flipped-not-moved       's/o.scale_x = -base->scale_x, x = 2 \* ex - x;/o.scale_x = -base->scale_x;/'
plant y-flipped-not-moved       's/o.scale_y = -base->scale_y, y = 2 \* ey - y;/o.scale_y = -base->scale_y;/'
plant x-moved-about-half        's/x = 2 \* ex - x;/x = ex - x;/'
plant y-moved-about-half        's/y = 2 \* ey - y;/y = ey - y;/'
plant x-flip-sign-kept          's/o.scale_x = -base->scale_x, x/o.scale_x = base->scale_x, x/'
plant y-flip-sign-kept          's/o.scale_y = -base->scale_y, y/o.scale_y = base->scale_y, y/'
# which part of the field lands in a band
plant x-source-not-reflected    's/const float sx0 = tx ? 2 \* ex - dx1 : dx0, sx1 = tx ? 2 \* ex - dx0 : dx1,/const float sx0 = dx0, sx1 = dx1,/'
plant y-source-not-reflected    's/sy0 = ty ? 2 \* ey - dy1 : dy0, sy1 = ty ? 2 \* ey - dy0 : dy1;/sy0 = dy0, sy1 = dy1;/'
plant x-flip-flag-never         's/tx != 0, ty != 0, ex, ey/false, ty != 0, ex, ey/'
plant y-flip-flag-never         's/tx != 0, ty != 0, ex, ey/tx != 0, false, ex, ey/'
plant flip-only-right-and-below 's/tx != 0, ty != 0, ex, ey/tx > 0, ty > 0, ex, ey/'
plant right-edge-one-short      's/const float ex = tx < 0 ? 0 : FIELD_W, ey/const float ex = tx < 0 ? 0 : FIELD_W - 1, ey/'
plant left-edge-one-in          's/const float ex = tx < 0 ? 0 : FIELD_W, ey/const float ex = tx < 0 ? 1 : FIELD_W, ey/'
plant bottom-edge-one-short     's/ey = ty < 0 ? 0 : FIELD_H;/ey = ty < 0 ? 0 : FIELD_H - 1;/'
plant top-edge-one-in           's/ey = ty < 0 ? 0 : FIELD_H;/ey = ty < 0 ? 1 : FIELD_H;/'
# the nine clipped copies
plant clip-one-column-short     's/g_clip(dx0, dy0, dx1 - dx0, dy1 - dy0)/g_clip(dx0, dy0, dx1 - dx0 - 1, dy1 - dy0)/'
plant clip-one-row-short        's/g_clip(dx0, dy0, dx1 - dx0, dy1 - dy0)/g_clip(dx0, dy0, dx1 - dx0, dy1 - dy0 - 1)/'
plant clip-one-column-over      's/g_clip(dx0, dy0, dx1 - dx0, dy1 - dy0)/g_clip(dx0, dy0, dx1 - dx0 + 1, dy1 - dy0)/'
plant clip-one-row-over         's/g_clip(dx0, dy0, dx1 - dx0, dy1 - dy0)/g_clip(dx0, dy0, dx1 - dx0, dy1 - dy0 + 1)/'
plant clip-shifted-right        's/g_clip(dx0, dy0, dx1 - dx0, dy1 - dy0)/g_clip(dx0 + 1, dy0, dx1 - dx0, dy1 - dy0)/'
plant clip-shifted-down         's/g_clip(dx0, dy0, dx1 - dx0, dy1 - dy0)/g_clip(dx0, dy0 + 1, dx1 - dx0, dy1 - dy0)/'
plant clip-never-lifted         's/^  g_clip_off();$/  (void)0;/'
plant clip-never-set            's/^      g_clip(dx0, dy0, dx1 - dx0, dy1 - dy0);$/      (void)dx0;/'
plant band-width-30             's/#define BG_BAND_X 40.0f/#define BG_BAND_X 30.0f/'
plant band-height-40            's/#define BG_BAND_Y 30.0f/#define BG_BAND_Y 40.0f/'
plant top-row-skipped           's/for (int ty = -1; ty <= 1; ty++)/for (int ty = 0; ty <= 1; ty++)/'
plant bottom-row-skipped        's/for (int ty = -1; ty <= 1; ty++)/for (int ty = -1; ty < 1; ty++)/'
plant left-column-skipped       's/for (int tx = -1; tx <= 1; tx++) {/for (int tx = 0; tx <= 1; tx++) {/'
plant right-column-skipped      's/for (int tx = -1; tx <= 1; tx++) {/for (int tx = -1; tx < 1; tx++) {/'
# the picture itself
plant tint-dropped              's/^  o.tint = tint;$/  o.tint = RR_DEFAULT_OPTS.tint;/'
plant scale-one                 's/#define BG_SCALE 1.25f/#define BG_SCALE 1.0f/'
plant left-of-sprite-drawn      's/^  if (i0 < 0) i0 = 0;$/  (void)i0;/'
plant above-sprite-drawn        's/^  if (j0 < 0) j0 = 0;$/  (void)j0;/'
plant sprite-width-unbounded    's/ \&\& (float)i \* tw < BG_SPRITE_W//'
plant sprite-height-unbounded   's/ \&\& (float)j \* th < BG_SPRITE_H//'
plant one-tile-short-right      's/i1 = (int)ceilf((x1 - A.bg_x) \/ tw)/i1 = (int)floorf((x1 - A.bg_x) \/ tw)/'
plant one-tile-short-below      's/j1 = (int)ceilf((y1 - A.bg_y) \/ th)/j1 = (int)floorf((y1 - A.bg_y) \/ th)/'
plant one-tile-short-left       's/int i0 = (int)floorf((x0 - A.bg_x) \/ tw)/int i0 = (int)ceilf((x0 - A.bg_x) \/ tw)/'
plant one-tile-short-above      's/int j0 = (int)floorf((y0 - A.bg_y) \/ th)/int j0 = (int)ceilf((y0 - A.bg_y) \/ th)/'
# without the hook: the tiles repeat
plant hook-always-called        's/if (!g_clip || !g_clip_off) {/if (0) {/'
plant repeat-over-field-only    's/bg_tiles(f, \&o, -40, 360, -30, 210, false, false, 0, 0);/bg_tiles(f, \&o, 0, 320, 0, 180, false, false, 0, 0);/'
plant repeat-starts-late-x      's/bg_tiles(f, \&o, -40, 360, -30, 210, false, false, 0, 0);/bg_tiles(f, \&o, -30, 360, -30, 210, false, false, 0, 0);/'
plant repeat-starts-late-y      's/bg_tiles(f, \&o, -40, 360, -30, 210, false, false, 0, 0);/bg_tiles(f, \&o, -40, 360, -20, 210, false, false, 0, 0);/'
plant repeat-short-below        's/bg_tiles(f, \&o, -40, 360, -30, 210, false, false, 0, 0);/bg_tiles(f, \&o, -40, 360, -30, 200, false, false, 0, 0);/'
plant repeat-short-of-right     's/bg_tiles(f, \&o, -40, 360, -30, 210, false, false, 0, 0);/bg_tiles(f, \&o, -40, 340, -30, 210, false, false, 0, 0);/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

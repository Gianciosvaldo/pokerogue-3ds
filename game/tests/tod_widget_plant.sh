#!/bin/sh
# The time-of-day widget: show tod_widget_test can fail. Each plant changes one line of a copy of source/tod_widget.c, rebuilds the test with it and runs it;
# every copy must fail (a non-zero exit: the test's own, or the sanitizers').
# Usage: tests/tod_widget_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/tod-widget-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
cd "$HERE"
F=tod_widget.c
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/$F" "$WORK/$F"
  sed -i "$EXPR" "$WORK/$F"
  n=$(diff "$HERE/../source/$F" "$WORK/$F" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" TODWIDGET_SRC="$WORK/$F" TODWIDGET_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; timeout 60 "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
# the numbers
plant turn-ms                  's/^#define TURN_MS 2000.0f/#define TURN_MS 1900.0f/'
plant fade-ms                  's/^#define FADE_MS 800.0f/#define FADE_MS 700.0f/'
plant half-turn                's/^#define HALF_TURN ((float)M_PI \/ 2)/#define HALF_TURN ((float)M_PI \/ 3)/'
plant full-turn                's/^#define HALF_TURN ((float)M_PI \/ 2)/#define HALF_TURN ((float)M_PI)/'
plant turn-from-angle          's/^#define TURN_FROM (-90.0f \* (3.14f \/ 180.0f))/#define TURN_FROM (-80.0f * (3.14f \/ 180.0f))/'
plant turn-from-exact-pi       's/^#define TURN_FROM (-90.0f \* (3.14f \/ 180.0f))/#define TURN_FROM (-90.0f * (3.14159265f \/ 180.0f))/'
# the images
plant name-order               's/^static const char\* const TIME_NAME\[TOD_COUNT\] = {"dawn", "day", "dusk", "night"};/static const char* const TIME_NAME[TOD_COUNT] = {"dawn", "day", "night", "dusk"};/'
plant layer-order              's/^static const char\* const LAYER_NAME\[3\] = {"bg", "mg", "fg"};/static const char* const LAYER_NAME[3] = {"mg", "bg", "fg"};/'
plant key-prefix               's/"images\/ui\/%s_icon_%s"/"ui\/%s_icon_%s"/'
plant origin-x-only            's/^  o.origin_x = o.origin_y = 0.5f;/  o.origin_x = 0.5f;/'
plant origin-y-only            's/^  o.origin_x = o.origin_y = 0.5f;/  o.origin_y = 0.5f;/'
plant angle-dropped            's/^  o.angle = angle;/  o.angle = 0;/'
plant tint-blue                's/RR_RGBA(255, 255, 255, /RR_RGBA(255, 255, 254, /'
plant alpha-not-rounded        's/(alpha \* 255.0f + 0.5f)/(alpha * 255.0f)/'
plant alpha-254                's/(alpha \* 255.0f + 0.5f)/(alpha * 254.0f + 0.5f)/'
plant draw-x-moved             's/^  img_draw_opts(key, NULL, cx, cy, &o);/  img_draw_opts(key, NULL, cx + 1, cy, \&o);/'
plant draw-y-moved             's/^  img_draw_opts(key, NULL, cx, cy, &o);/  img_draw_opts(key, NULL, cx, cy + 1, \&o);/'
plant draw-frame-named         's/^  img_draw_opts(key, NULL, cx, cy, &o);/  img_draw_opts(key, "0001.png", cx, cy, \&o);/'
# the time
plant set-negative-taken       's/  if (time < 0 || time >= TOD_COUNT || time == cur) return;/  if (time >= TOD_COUNT || time == cur) return;/'
plant set-four-taken           's/  if (time < 0 || time >= TOD_COUNT || time == cur) return;/  if (time < 0 || time > TOD_COUNT || time == cur) return;/'
plant set-same-restarts        's/  if (time < 0 || time >= TOD_COUNT || time == cur) return;/  if (time < 0 || time >= TOD_COUNT) return;/'
plant set-nothing-taken        's/  if (time < 0 || time >= TOD_COUNT || time == cur) return;/  if (time < 0 || time >= TOD_COUNT || time == cur || cur < 0) return;/'
plant before-wraps-to-day      's/  before = time > TOD_DAWN ? time - 1 : TOD_NIGHT;/  before = time > TOD_DAWN ? time - 1 : TOD_DAY;/'
plant before-is-the-next       's/  before = time > TOD_DAWN ? time - 1 : TOD_NIGHT;/  before = time < TOD_NIGHT ? time + 1 : TOD_DAWN;/'
plant before-wrap-from-day     's/  before = time > TOD_DAWN ? time - 1 : TOD_NIGHT;/  before = time > TOD_DAY ? time - 1 : TOD_NIGHT;/'
plant set-not-waiting          's/^  waiting = true;/  waiting = false;/'
plant set-cur-not-kept         's/^  cur = time;/  cur = cur;/'
# the clock
plant draw-before-first-set    's/^  if (cur < 0) return;/  if (cur < -1) return;/'
plant first-frame-not-start    's/^    el = 0;/    el = 100;/'
plant waiting-inverted         's/^  if (waiting)/  if (!waiting)/'
plant no-speed                 's/^    el += (now - last) \/ ui_game_speed();/    el += (now - last);/'
plant speed-multiplied         's/^    el += (now - last) \/ ui_game_speed();/    el += (now - last) * ui_game_speed();/'
plant waiting-kept             's/^  waiting = false;/  ;/'
plant last-not-kept            's/^  last = now;/  ;/'
# the animation
plant turn-linear              's/ease(EASE_BOUNCE_OUT, el \/ TURN_MS)/ease(EASE_LINEAR, el \/ TURN_MS)/'
plant turn-back                's/ease(EASE_BOUNCE_OUT, el \/ TURN_MS)/ease(EASE_BACK_OUT, el \/ TURN_MS)/'
plant turn-over-fade-time      's/ease(EASE_BOUNCE_OUT, el \/ TURN_MS)/ease(EASE_BOUNCE_OUT, el \/ FADE_MS)/'
plant fade-over-turn-time      's/^  const float fade = 1.0f - el \/ FADE_MS;/  const float fade = 1.0f - el \/ TURN_MS;/'
plant fade-from-half           's/^  const float fade = 1.0f - el \/ FADE_MS;/  const float fade = 0.5f - el \/ FADE_MS;/'
plant new-bg-is-mg             's/^  layer(cur, 0, cx, cy, 0, 1);/  layer(cur, 1, cx, cy, 0, 1);/'
plant new-bg-x-y-swapped       's/^  layer(cur, 0, cx, cy, 0, 1);/  layer(cur, 0, cy, cx, 0, 1);/'
plant new-bg-old-time          's/^  layer(cur, 0, cx, cy, 0, 1);/  layer(before, 0, cx, cy, 0, 1);/'
plant new-mg-no-start          's/^  layer(cur, 1, cx, cy, TURN_FROM + turn, 1);/  layer(cur, 1, cx, cy, turn, 1);/'
plant new-mg-turns-back        's/^  layer(cur, 1, cx, cy, TURN_FROM + turn, 1);/  layer(cur, 1, cx, cy, TURN_FROM - turn, 1);/'
plant new-mg-old-time          's/^  layer(cur, 1, cx, cy, TURN_FROM + turn, 1);/  layer(before, 1, cx, cy, TURN_FROM + turn, 1);/'
plant new-mg-fades             's/^  layer(cur, 1, cx, cy, TURN_FROM + turn, 1);/  layer(cur, 1, cx, cy, TURN_FROM + turn, fade);/'
plant new-fg-is-bg             's/^  layer(cur, 2, cx, cy, 0, 1);/  layer(cur, 0, cx, cy, 0, 1);/'
plant new-fg-moved             's/^  layer(cur, 2, cx, cy, 0, 1);/  layer(cur, 2, cx + 1, cy, 0, 1);/'
plant old-bg-new-time          's/^    layer(before, 0, cx, cy, 0, fade);/    layer(cur, 0, cx, cy, 0, fade);/'
plant old-bg-no-fade           's/^    layer(before, 0, cx, cy, 0, fade);/    layer(before, 0, cx, cy, 0, 1);/'
plant old-mg-no-turn           's/^    layer(before, 1, cx, cy, turn, fade);/    layer(before, 1, cx, cy, 0, fade);/'
plant old-mg-turns-back        's/^    layer(before, 1, cx, cy, turn, fade);/    layer(before, 1, cx, cy, -turn, fade);/'
plant old-mg-no-fade           's/^    layer(before, 1, cx, cy, turn, fade);/    layer(before, 1, cx, cy, turn, 1);/'
plant old-mg-is-fg             's/^    layer(before, 1, cx, cy, turn, fade);/    layer(before, 2, cx, cy, turn, fade);/'
plant old-fg-new-time          's/^  if (fade > 0) layer(before, 2, cx, cy, 0, fade);/  if (fade > 0) layer(cur, 2, cx, cy, 0, fade);/'
plant old-fg-no-fade           's/^  if (fade > 0) layer(before, 2, cx, cy, 0, fade);/  if (fade > 0) layer(before, 2, cx, cy, 0, 1);/'
plant old-fg-no-guard          's/^  if (fade > 0) layer(before, 2, cx, cy, 0, fade);/  layer(before, 2, cx, cy, 0, fade);/'
plant old-fg-guard-late        's/^  if (fade > 0) layer(before, 2, cx, cy, 0, fade);/  if (fade > 0.01f) layer(before, 2, cx, cy, 0, fade);/'
plant old-guard-ge             's/^  if (fade > 0) {/  if (fade >= 0) {/'
plant old-guard-never          's/^  if (fade > 0) {/  if (0) {/'
plant old-guard-late           's/^  if (fade > 0) {/  if (fade > 0.01f) {/'
# the order of drawing
plant order-new-fg-first       '/^  layer(cur, 2, cx, cy, 0, 1);/d
/^  layer(cur, 0, cx, cy, 0, 1);/i\
  layer(cur, 2, cx, cy, 0, 1);'
plant order-old-fg-first       '/^  if (fade > 0) layer(before, 2, cx, cy, 0, fade);/d
/^  layer(cur, 2, cx, cy, 0, 1);/i\
  if (fade > 0) layer(before, 2, cx, cy, 0, fade);'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

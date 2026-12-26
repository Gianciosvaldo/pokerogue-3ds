#!/bin/sh
# The clock of a Pokemon's sprite frames: show sprite_clock_test can fail. Each plant changes one line of a copy of source/battle_view.c, rebuilds the
# test over it and runs it; every copy must exit 1.
# Usage: tests/sprite_clock_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/sprite-clock-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/battle_view.c" "$WORK/battle_view.c"
  sed -i "$EXPR" "$WORK/battle_view.c"
  n=$(diff "$HERE/../source/battle_view.c" "$WORK/battle_view.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" SCLK_SRC="$WORK/battle_view.c" SCLK_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
plant game-clock-for-frames         's/img_anim_frame(sd->sprite_key, (int)(sprite_ms() \* 10 \/ 1000))/img_anim_frame(sd->sprite_key, (int)(ui_now() * 10 \/ 1000))/'
plant game-clock-for-loaded-sprite  's/return menu_sprite_frame(&sd->sprite, (uint32_t)sprite_ms());/return menu_sprite_frame(\&sd->sprite, (uint32_t)ui_now());/'
plant game-clock-for-weird-dream    's/const rr_frame\* f = menu_sprite_frame(sp, (uint32_t)sprite_ms());/const rr_frame* f = menu_sprite_frame(sp, (uint32_t)ui_now());/'
plant clock-ignored                 's/static float sprite_ms(void) { return real_clock ? real_clock() : ui_now(); }/static float sprite_ms(void) { return ui_now(); }/'
plant no-fallback-without-a-clock   's/static float sprite_ms(void) { return real_clock ? real_clock() : ui_now(); }/static float sprite_ms(void) { return real_clock ? real_clock() : 0; }/'
plant frames-at-12-fps              's/img_anim_frame(sd->sprite_key, (int)(sprite_ms() \* 10 \/ 1000))/img_anim_frame(sd->sprite_key, (int)(sprite_ms() * 12 \/ 1000))/'
plant clock-halved                  's/static float sprite_ms(void) { return real_clock ? real_clock() : ui_now(); }/static float sprite_ms(void) { return real_clock ? real_clock() \/ 2 : ui_now(); }/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

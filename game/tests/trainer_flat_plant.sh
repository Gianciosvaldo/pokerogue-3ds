#!/bin/sh
# Trainers drawn 1:1 (battle_view.c draw_flat, draw_trainers, draw_player_trainer): show trainer_render_test can fail. Each plant changes one line of a copy
# of source/battle_view.c, rebuilds the test over it and runs it; every copy must fail (the test asserts, so a failure is SIGABRT, exit 134).
# Usage: tests/trainer_flat_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/trainer-flat-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/battle_view.c" "$WORK/battle_view.c"
  sed -i "$EXPR" "$WORK/battle_view.c"
  n=$(diff "$HERE/../source/battle_view.c" "$WORK/battle_view.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" TRT_SRC="$WORK/battle_view.c" TRT_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
}
DF='/^static void draw_flat/,/^}/'
plant zoom-kept-for-the-draw        "$DF"'s/if (z != 1) rr_set_zoom(1, 160, 132);/;/'
plant zoom-not-put-back             "$DF"'s/if (z != 1) rr_set_zoom(z, 160, 132);/;/'
plant feet-x-not-zoomed             's/rr_draw(f, 160 + (x - 160) \* z, 132 + (y - 132) \* z + sink, o);/rr_draw(f, x, 132 + (y - 132) * z + sink, o);/'
plant feet-y-not-zoomed             's/rr_draw(f, 160 + (x - 160) \* z, 132 + (y - 132) \* z + sink, o);/rr_draw(f, 160 + (x - 160) * z, y + sink, o);/'
plant sink-zoomed                   's/rr_draw(f, 160 + (x - 160) \* z, 132 + (y - 132) \* z + sink, o);/rr_draw(f, 160 + (x - 160) * z, 132 + (y - 132) * z + sink * z, o);/'
plant sink-dropped                  's/rr_draw(f, 160 + (x - 160) \* z, 132 + (y - 132) \* z + sink, o);/rr_draw(f, 160 + (x - 160) * z, 132 + (y - 132) * z, o);/'
plant trainers-at-the-zoom          's/    draw_flat(frame, x, y, sink, &o);/    rr_draw(frame, x, y, \&o);/'
plant player-back-at-the-zoom       's/  draw_flat(f,x,186,0,&o);   \/\* 1:1 like the trainers across: feet where the zoom puts them \*\//  rr_draw(f,x,186,\&o);/'
plant player-back-feet-moved        's/  draw_flat(f,x,186,0,&o);/  draw_flat(f,x,180,0,\&o);/'
plant pair-places-swapped           's/(pair?(k?28:-4):0)/(pair?(k?-4:28):0)/'
plant show-slide-wrong-way          's/      x+=16\*k;y-=16\*k;\n    }\n    if (B.trainer_hide_ms/&/;0,/x+=16\*k;y-=16\*k;/s//x+=16*k;y+=16*k;/'
plant hide-slide-dropped            's/float k=ease(EASE_CUBIC_IN,fminf(B.trainer_hide_ms\/750,1));/float k=0;/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

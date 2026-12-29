#!/bin/sh
# The battle info box's name row: show hud_name_room_test can fail. Each plant changes one line of a copy of source/battle_view.c, rebuilds the test over it and
# runs it; every copy must exit non-zero.
# Usage: tests/hud_name_room_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/hud-name-room-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/battle_view.c" "$WORK/battle_view.c"
  sed -i "$EXPR" "$WORK/battle_view.c"
  n=$(diff "$HERE/../source/battle_view.c" "$WORK/battle_view.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" HNR_SRC="$WORK/battle_view.c" HNR_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
}
plant no-cap                'sXif (room > 0) {Xif (0) {X'
plant gap-of-one            's/room - after - 2/room - after - 1/g'
plant too-tight             's/room - after - 2/room - after - 12/g'
plant sign-ignored          's/if (m->gender >= 0) after += text_width/if (0) after += text_width/'
plant tera-icon-ignored     's/float after = m->terastallized ? TERA_ICON_W + 1 : 0;/float after = 0;/'
plant label-width-ignored   's/(f ? (float)f->src_w : 8.0f)/0.0f/'
plant extra-digits-ignored  's/return level_container_x(lx, level) + 5.5f/return lx + 5.5f/'
plant label-never-shifts    's/return extra > 0 ? lx - 8 \* extra : lx;/return lx;/'
plant player-no-room        's/level_label_left(bx - 41, m->level) - (bx - 115));/0);/'
plant foe-no-room           's/level_label_left(bx - (boss ? 52 : 50), m->level) - name_x);/0);/'
plant player-label-wrong    's/level_label_left(bx - 41, m->level)/level_label_left(bx - 31, m->level)/'
plant foe-label-wrong       's/level_label_left(bx - (boss ? 52 : 50), m->level)/level_label_left(bx - 40, m->level)/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

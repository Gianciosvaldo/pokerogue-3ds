#!/bin/sh
# Which Pokemon an animation hides: show anim_hide_test can fail. Each plant changes one line of a copy of source/battle_view.c, rebuilds the test over
# it and runs it; every copy must exit 1.
# Usage: tests/anim_hide_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/anim-hide-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/battle_view.c" "$WORK/battle_view.c"
  sed -i "$EXPR" "$WORK/battle_view.c"
  n=$(diff "$HERE/../source/battle_view.c" "$WORK/battle_view.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" BVH_SRC="$WORK/battle_view.c" BVH_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
plant first-of-the-side         's/ba_hidden(field_of(sd))/ba_hidden(player ? 0 : 2)/'
plant sides-swapped             's/ba_hidden(field_of(sd))/ba_hidden(player ? 2 : 0)/'
plant partners-battler          's/ba_hidden(field_of(sd))/ba_hidden(field_of(sd) ^ 1)/'
plant other-side                's/ba_hidden(field_of(sd))/ba_hidden(field_of(sd) ^ 2)/'
plant by-side-only              's/ba_hidden(field_of(sd))/ba_hidden(field_of(sd) \& 2)/'
plant battler-zero-always       's/ba_hidden(field_of(sd))/ba_hidden(0)/'
plant any-hidden-hides-all      's/ba_hidden(field_of(sd))/(ba_hidden(0) || ba_hidden(1) || ba_hidden(2) || ba_hidden(3))/'
plant nothing-is-hidden         's/ba_hidden(field_of(sd))/false/'
plant hidden-battler-drawn      's/ba_hidden(field_of(sd))/!ba_hidden(field_of(sd))/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

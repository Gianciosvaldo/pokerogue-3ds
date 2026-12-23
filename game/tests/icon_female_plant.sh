#!/bin/sh
# Which species show their female icon, and where a fused icon's halves go: show icon_female_test can fail. Each plant changes one line of a copy of menus/icon.c, rebuilds the
# test over it and runs it; every copy must fail (a non-zero exit).
# Usage: tests/icon_female_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/icon-female-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../menus/icon.c" "$WORK/icon.c"
  sed -i "$EXPR" "$WORK/icon.c"
  n=$(diff "$HERE/../menus/icon.c" "$WORK/icon.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" IC_SRC="$WORK/icon.c" IC_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-120)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
plant hypno-missing        's/ case 85: case 97: case 224:/ case 85: case 224:/'
plant octillery-missing    's/ case 97: case 224: case 255:/ case 97: case 255:/'
plant steelix-missing      's/ case 154: case 208: case 257:/ case 154: case 257:/'
plant doduo-missing        's/    case 84: case 85: case 97:/    case 85: case 97:/'
plant jellicent-missing    's/ case 592: case 593:$/ case 592:/'
plant pikachu-added        's/    case 84: case 85: case 97:/    case 25: case 84: case 85: case 97:/'
plant mega-female          's/      return strcmp(form_key, "mega") \&\& strcmp(form_key, "mega-z");/      return true;/'
plant mega-z-female        's/      return strcmp(form_key, "mega") \&\& strcmp(form_key, "mega-z");/      return strcmp(form_key, "mega");/'
plant males-too            's/female \&\& female_icon(id, fk) ? "-f" : ""/female_icon(id, fk) ? "-f" : ""/'
plant never-female         's/female \&\& female_icon(id, fk) ? "-f" : ""/0 \&\& female_icon(id, fk) ? "-f" : ""/'
plant female-all           's/female \&\& female_icon(id, fk) ? "-f" : ""/female ? "-f" : ""/'
plant fused-head-offset    's/^  top.off_x = top.off_y = 0;/  top.off_y = 0;/'
plant fused-body-offset    's/^  bot.off_x = bot.off_y = 0;/  bot.off_y = 0;/'
echo "$total plants, $fails not caught"
[ "$fails" = 0 ]

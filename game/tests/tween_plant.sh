#!/bin/sh
# Bounce.Out in source/tween.c: show tween_test can fail. Each plant changes one line of a copy of source/tween.c (a constant of the curve, or the ease's place in
# the switch), rebuilds the test with it and runs it; every copy must fail (a non-zero exit: the test's own, or the sanitizers').
# Usage: tests/tween_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/tween-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
cd "$HERE"
F=tween.c
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/$F" "$WORK/$F"
  sed -i "$EXPR" "$WORK/$F"
  n=$(diff "$HERE/../source/$F" "$WORK/$F" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" TWEEN_SRC="$WORK/$F" TWEEN_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; timeout 60 "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
plant unmapped                 's/^    case EASE_BOUNCE_OUT:   /    case 99:   /'
plant first-scale              's/      if (t < 1 \/ 2.75f) return 7.5625f \* t \* t;/      if (t < 1 \/ 2.75f) return 7.56f * t * t;/'
plant first-join               's/      if (t < 1 \/ 2.75f) return 7.5625f \* t \* t;/      if (t < 1.1f \/ 2.75f) return 7.5625f * t * t;/'
plant second-join              's/      if (t < 2 \/ 2.75f) {/      if (t < 1.9f \/ 2.75f) {/'
plant second-centre            's/        t -= 1.5f \/ 2.75f;/        t -= 1.4f \/ 2.75f;/'
plant second-scale             's/        return 7.5625f \* t \* t + 0.75f;/        return 7.56f * t * t + 0.75f;/'
plant second-height            's/        return 7.5625f \* t \* t + 0.75f;/        return 7.5625f * t * t + 0.76f;/'
plant third-join               's/      if (t < 2.5f \/ 2.75f) {/      if (t < 2.4f \/ 2.75f) {/'
plant third-centre             's/        t -= 2.25f \/ 2.75f;/        t -= 2.2f \/ 2.75f;/'
plant third-scale              's/        return 7.5625f \* t \* t + 0.9375f;/        return 7.56f * t * t + 0.9375f;/'
plant third-height             's/        return 7.5625f \* t \* t + 0.9375f;/        return 7.5625f * t * t + 0.93f;/'
plant last-centre              's/      t -= 2.625f \/ 2.75f;/      t -= 2.6f \/ 2.75f;/'
plant last-scale               's/      return 7.5625f \* t \* t + 0.984375f;/      return 7.56f * t * t + 0.984375f;/'
plant last-height              's/      return 7.5625f \* t \* t + 0.984375f;/      return 7.5625f * t * t + 0.98f;/'
plant last-height-precise      's/      return 7.5625f \* t \* t + 0.984375f;/      return 7.5625f * t * t + 0.9843f;/'
plant first-scale-precise      's/      if (t < 1 \/ 2.75f) return 7.5625f \* t \* t;/      if (t < 1 \/ 2.75f) return 7.5624f * t * t;/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

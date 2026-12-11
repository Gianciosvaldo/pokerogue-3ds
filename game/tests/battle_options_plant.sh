#!/bin/sh
# Settings' options in the battle view: show battle_options_test can fail. Each plant changes one line of a copy of source/battle_view.c, rebuilds the test
# over it and runs it; every copy must fail (a non-zero exit).
# Usage: tests/battle_options_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/battle-options-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/battle_view.c" "$WORK/battle_view.c"
  sed -i "$EXPR" "$WORK/battle_view.c"
  n=$(diff "$HERE/../source/battle_view.c" "$WORK/battle_view.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" BO_SRC="$WORK/battle_view.c" BO_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-120)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
plant hp-option-ignored          's/  return OPT.hp_ms ? OPT.hp_ms(d) : d;.*/  return d;/'
plant hp-reads-exp-option        's/  return OPT.hp_ms ? OPT.hp_ms(d) : d;/  return OPT.exp_ms ? OPT.exp_ms(d) : d;/'
plant hp-applied-before-clamp    's/  d = d < 250 ? 250 : d > 5000 ? 5000 : d;/  d = OPT.hp_ms ? OPT.hp_ms(d < 250 ? 250 : d > 5000 ? 5000 : d) \/ 2 : d;/'
plant hp-floor-lower             's/  d = d < 250 ? 250 : d > 5000 ? 5000 : d;/  d = d < 200 ? 200 : d > 5000 ? 5000 : d;/'
plant hp-cap-lower               's/  d = d < 250 ? 250 : d > 5000 ? 5000 : d;/  d = d < 250 ? 250 : d > 4000 ? 4000 : d;/'
plant hp-null-crashes            's/  return OPT.hp_ms ? OPT.hp_ms(d) : d;/  return OPT.hp_ms(d);/'
plant exp-option-ignored         's/^static float exp_tween_ms(float ms) { return OPT.exp_ms ? OPT.exp_ms(ms) : ms; }/static float exp_tween_ms(float ms) { return ms; }/'
plant exp-reads-hp-option        's/^static float exp_tween_ms(float ms) { return OPT.exp_ms ? OPT.exp_ms(ms) : ms; }/static float exp_tween_ms(float ms) { return OPT.hp_ms ? OPT.hp_ms(ms) : ms; }/'
plant exp-null-crashes           's/^static float exp_tween_ms(float ms) { return OPT.exp_ms ? OPT.exp_ms(ms) : ms; }/static float exp_tween_ms(float ms) { return OPT.exp_ms(ms); }/'
plant exp-first-fill-ignored     's/exp_tween_ms(1650 \* fabsf(to - sd->exp_shown))/1650 * fabsf(to - sd->exp_shown)/'
plant exp-second-fill-ignored    's/exp_tween_ms(1650 \* (e->a \/ 1000.0f))/1650 * (e->a \/ 1000.0f)/'
plant exp-sound-always           's/        if (B.tw.active) ui_play_sound("se\/exp");/        ui_play_sound("se\/exp");/'
plant anims-option-ignored       's/if ((OPT.move_anims \&\& !OPT.move_anims()) || !ba_play(/if (!ba_play(/'
plant anims-inverted             's/if ((OPT.move_anims \&\& !OPT.move_anims()) || !ba_play(/if ((OPT.move_anims \&\& OPT.move_anims()) || !ba_play(/'
plant anims-null-means-off       's/if ((OPT.move_anims \&\& !OPT.move_anims()) || !ba_play(/if (!OPT.move_anims || !OPT.move_anims() || !ba_play(/'
plant set-drops-hp               's/^  OPT.hp_ms = hp_ms;/  ;/'
plant set-drops-exp              's/^  OPT.exp_ms = exp_ms;/  ;/'
plant set-drops-anims            's/^  OPT.move_anims = move_anims;/  ;/'
plant set-swaps-hp-exp           's/^  OPT.hp_ms = hp_ms;/  OPT.hp_ms = exp_ms;/'
plant set-swaps-exp-hp           's/^  OPT.exp_ms = exp_ms;/  OPT.exp_ms = hp_ms;/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

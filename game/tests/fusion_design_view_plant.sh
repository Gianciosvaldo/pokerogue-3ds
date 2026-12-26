#!/bin/sh
# Plants one bug at a time into a copy of battle_view.c and requires fusion_design_view_test to fail on each (exit 1 = caught).
# Usage: sh fusion_design_view_plant.sh   (from game/tests)
set -u
cd "$(dirname "$0")"
SRC=../source/battle_view.c
n=0; missed=0
plant() { # name, sed expression
  n=$((n+1))
  tmp=$(mktemp -d); cp "$SRC" "$tmp/battle_view.c"
  sed -i "$2" "$tmp/battle_view.c"
  changed=$(diff "$SRC" "$tmp/battle_view.c" | grep -c '^>')
  if [ "$changed" != 1 ]; then echo "PLANT $1: changed $changed lines, not 1"; exit 2; fi
  make -s FDV_SRC="$tmp/battle_view.c" FDV_OUT="$tmp/t" "$tmp/t" >/dev/null 2>&1 || { echo "PLANT $1: does not build"; exit 2; }
  "$tmp/t" >/dev/null 2>&1; rc=$?
  if [ "$rc" = 1 ]; then echo "caught: $1"; else echo "NOT CAUGHT: $1 (exit $rc)"; missed=$((missed+1)); fi
  rm -rf "$tmp"
}
plant "the old test, b % 2 == 0 for the player's side"       's/load_mon_sprite(sd, b < 2);/load_mon_sprite(sd, b % 2 == 0);/'
plant "the player's side is only battler 0"                  's/load_mon_sprite(sd, b < 2);/load_mon_sprite(sd, b == 0);/'
plant "everything loaded as the player's back view"          's/load_mon_sprite(sd, b < 2);/load_mon_sprite(sd, true);/'
plant "everything loaded as a front view"                    's/load_mon_sprite(sd, b < 2);/load_mon_sprite(sd, false);/'
plant "the sides swapped (enemy is the player)"              's/load_mon_sprite(sd, b < 2);/load_mon_sprite(sd, b >= 2);/'
plant "a side that is not on the field is loaded"            's/if (sd->present \&\& sd->mon.species == head/if (sd->mon.species == head/'
plant "the body is not compared"                             's/ \&\& sd->mon.fusion_species == body) load_mon_sprite/) load_mon_sprite/'
plant "the head is not compared"                             's/sd->mon.species == head \&\& sd->mon.fusion_species == body) load_mon_sprite/sd->mon.fusion_species == body) load_mon_sprite/'
plant "only the first two battlers are visited"              '/^void bv_fusion_design_changed/,/^}/s/for (int b = 0; b < 4; b++)/for (int b = 0; b < 2; b++)/'
plant "only the player's side is visited"                    '/^void bv_fusion_design_changed/,/^}/s/for (int b = 0; b < 4; b++)/for (int b = 0; b < 4; b += 2)/'
echo "fusion_design_view_plant: $n run, $missed not caught"
[ "$missed" = 0 ]

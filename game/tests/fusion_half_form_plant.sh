#!/bin/sh
# A fusion's second Pokemon changing form (fusion_half_form_test.c, battle_events.c): show the checks can fail.
# Each plant changes one line of a copy of source/battle_events.c, rebuilds fusion_half_form_test over it and runs it; every copy must fail.
# Usage: tests/fusion_half_form_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/fusion-half-form-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
cd "$HERE"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/battle_events.c" "$WORK/battle_events.c"
  sed -i "$EXPR" "$WORK/battle_events.c"
  n=$(diff "$HERE/../source/battle_events.c" "$WORK/battle_events.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  CPPFLAGS="-I$HERE/../source" make -s -C "$HERE" FHF_EVENTS="$WORK/battle_events.c" FHF_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" = 0 ] && fails=$((fails + 1)) || true
}
plant never-told                  's/live.fusion_form != seen\[k\].fusion_form) {/0) {/'
plant told-when-nothing-changed   's/live.fusion_form != seen\[k\].fusion_form) {/live.fusion_form == seen[k].fusion_form) {/'
plant wrong-battler               's/PUT(.type = BEV_FORM_CHANGE, .battler = k, .a = mon->species/PUT(.type = BEV_FORM_CHANGE, .battler = 0, .a = mon->species/'
plant no-look-carried             's/, .c = mon->gender + 2, .mon = mon);/, .c = mon->gender + 2);/'
plant old-form-in-the-look        's/mon->fusion_form = live.fusion_form;/mon->fusion_form = seen[k].fusion_form;/'
plant enemy-side-only             's/if (p->hp > 0 \&\& p->fusion_species \&\& !pr_shows_illusion(bt, p) \&\& n_sent < SENT_MAX) {/if (k >= 2 \&\& p->hp > 0 \&\& p->fusion_species \&\& !pr_shows_illusion(bt, p) \&\& n_sent < SENT_MAX) {/'
plant player-side-only            's/if (p->hp > 0 \&\& p->fusion_species \&\& !pr_shows_illusion(bt, p) \&\& n_sent < SENT_MAX) {/if (k < 2 \&\& p->hp > 0 \&\& p->fusion_species \&\& !pr_shows_illusion(bt, p) \&\& n_sent < SENT_MAX) {/'
echo "$total plants, $fails not caught"
[ "$fails" = 0 ]

#!/bin/sh
# The foe bar's holder icons: show persistent_item_bar_test can fail. Each plant changes one line of a copy of source/battle_view.c, rebuilds the test
# over it and runs it; every copy must exit non-zero.
# Usage: tests/foe_bar_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/foe-bar-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/battle_view.c" "$WORK/battle_view.c"
  sed -i "$EXPR" "$WORK/battle_view.c"
  n=$(diff "$HERE/../source/battle_view.c" "$WORK/battle_view.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" PIB_SRC="$WORK/battle_view.c" PIB_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
}
plant no-holders-seen       's/if (bar_it(i)->holder.species) return true;/if (0) return true;/'
plant cells-not-widened     's/return TBAR_CELL + (bar_has_holders() ? TBAR_HOLDER_W : 0);/return TBAR_CELL;/'
plant always-widened        's/return TBAR_CELL + (bar_has_holders() ? TBAR_HOLDER_W : 0);/return TBAR_CELL + TBAR_HOLDER_W;/'
plant twelve-always         's/return 12 \* TBAR_CELL \/ tbar_cell();/return 12;/'
plant holder-on-the-item    's/x + TBAR_CELL - 1 + TBAR_HOLDER_W \/ 2.0f/x + 12/'
plant holder-off-the-cell   's/x + TBAR_CELL - 1 + TBAR_HOLDER_W \/ 2.0f/x + 2 * TBAR_CELL/'
plant holder-scale          's/y - 1, 0.5f, 0, TBAR_HOLDER_SCALE);/y - 1, 0.5f, 0, 1.0f);/'
plant holder-only-stacks    's/if (it->holder.species) {/if (it->holder.species \&\& it->count > 1) {/'
plant holder-never          's/if (it->holder.species) {/if (0) {/'
plant fusion-half-dropped    's/visual.fusion_species = (uint16_t)h->fusion_species;/visual.fusion_species = 0;/'
plant shiny-dropped         's/\.shiny = h->shiny, \.variant = h->variant}/.shiny = false, .variant = h->variant}/'
plant scroll-by-twelve      's/B.bar_sel - tbar_icons() + 1 : 0; }/B.bar_sel - 12 + 1 : 0; }/'
plant items-on-plain-grid   's/(i - first) \* cell + 1, TBAR_Y + 3);/(i - first) * TBAR_CELL + 1, TBAR_Y + 3);/'
plant cursor-plain-width    's/(B.bar_sel - first) \* cell, TBAR_Y + 2, cell, 26);/(B.bar_sel - first) * cell, TBAR_Y + 2, 26, 26);/'
plant cursor-plain-column   's/(B.bar_sel - first) \* cell, TBAR_Y + 2, cell, 26);/(B.bar_sel - first) * TBAR_CELL, TBAR_Y + 2, cell, 26);/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

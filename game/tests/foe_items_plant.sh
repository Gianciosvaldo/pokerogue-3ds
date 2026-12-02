#!/bin/sh
# Which enemy items the foe bar shows: show foe_items_test can fail. Each plant changes one line of a copy of source/run_foe_items.h, rebuilds the
# test over it and runs it; every copy must exit 1.
# Usage: tests/foe_items_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/foe-items-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/run_foe_items.h" "$WORK/run_foe_items.h"
  sed -i "$EXPR" "$WORK/run_foe_items.h"
  n=$(diff "$HERE/../source/run_foe_items.h" "$WORK/run_foe_items.h" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" FI_HDR="$WORK/run_foe_items.h" FI_OUT="$WORK/t" foe_items_test >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
plant tokens-hidden        's/return !it->pokemon_id || rs_foe_item_holder(run, it) != NULL;/return rs_foe_item_holder(run, it) != NULL;/'
plant only-tokens          's/return !it->pokemon_id || rs_foe_item_holder(run, it) != NULL;/return !it->pokemon_id;/'
plant token-has-a-holder   's/if (!it->pokemon_id) return NULL;/if (!it->pokemon_id) return run->bt.field[2];/'
plant players-places       's/for (int b = 2; b < 4; b++)/for (int b = 0; b < 4; b++)/'
plant first-foe-only       's/for (int b = 2; b < 4; b++)/for (int b = 2; b < 3; b++)/'
plant no-foe-place         's/for (int b = 2; b < 4; b++)/for (int b = 2; b < 2; b++)/'
plant second-foe-only      's/for (int b = 2; b < 4; b++)/for (int b = 3; b < 4; b++)/'
plant benched-count        's/if (p \&\& p->on_field \&\& p->id == it->pokemon_id) return p;/if (p \&\& p->id == it->pokemon_id) return p;/'
plant any-holder-on-field  's/if (p \&\& p->on_field \&\& p->id == it->pokemon_id) return p;/if (p \&\& p->on_field) return p;/'
plant other-holders        's/if (p \&\& p->on_field \&\& p->id == it->pokemon_id) return p;/if (p \&\& p->on_field \&\& p->id != it->pokemon_id) return p;/'
plant everything-has-holder 's/^  return NULL;$/  return run->bt.field[2];/'
plant mark-in-singles       's/return run->bt.double_battle ? rs_foe_item_holder(run, it) : NULL;/return rs_foe_item_holder(run, it);/'
plant mark-never            's/return run->bt.double_battle ? rs_foe_item_holder(run, it) : NULL;/return NULL;/'
plant mark-only-in-singles  's/return run->bt.double_battle ? rs_foe_item_holder(run, it) : NULL;/return !run->bt.double_battle ? rs_foe_item_holder(run, it) : NULL;/'
plant mark-first-foe        's/return run->bt.double_battle ? rs_foe_item_holder(run, it) : NULL;/return run->bt.double_battle ? run->bt.field[2] : NULL;/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

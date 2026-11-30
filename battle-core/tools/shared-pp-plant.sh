#!/bin/sh
# tests/shared-pp-test.c can fail: replays one trace of tools/shared-pp-diff.sh (build/shared-pp-<seed>.txt) through copies of battle-core, each with one line of src/ changed.
# Every copy must exit 1.
# Usage: tools/shared-pp-plant.sh <trace>   (SHARED_PP_PLANT_FROM=<name> starts at that plant)
set -e
TRACE=$(CDPATH= cd -- "$(dirname "${1:?trace}")" && pwd)/$(basename "$1")
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
WORK=${WORK:-/tmp/battle-core-shared-pp-plant}
fails=0; total=0
started=0
plant() {
  NAME=$1; FILE=$2; EXPR=$3
  [ "$NAME" != "${SHARED_PP_PLANT_FROM:-}" ] || started=1
  [ -z "${SHARED_PP_PLANT_FROM:-}" ] || [ "$started" = 1 ] || return 0
  W="$WORK/$NAME"
  rm -rf "$W"; mkdir -p "$W"
  (cd "$HERE" && tar cf - .) | tar xf - -C "$W"   # with build/: only the changed object is made again
  sed -i "$EXPR" "$W/$FILE"
  n=$(diff "$HERE/$FILE" "$W/$FILE" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -j2 -C "$W" build/shared-pp-test >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$W/build/shared-pp-test" "$TRACE" >"$W/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(grep '^shared PP' "$W/out.txt" | sed 's/.*complete//')"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
  rm -rf "$W"
}
# the write sites
plant use-pp-not-synced src/pokemon.c 's/^    pr_sync_shared_pp(p,slot,temporary);$/    (void)0;/'
plant spite-not-synced src/move_effects.c 's/^        pr_sync_shared_pp(target, s, true);$/        (void)0;/'
plant grudge-not-synced src/battler_tags.c 's/^        pr_sync_shared_pp(source, s, true);$/        (void)0;/'
plant leppa-not-synced src/modifiers.c 's/^            pr_sync_shared_pp(p, slot, true);$/            (void)0;/'
plant heal-not-synced src/phases.c 's/^        for (int i = 0; i < PR_N_MOVES(p); i++) pr_sync_shared_pp(p, i, true);.*$/        (void)0;/'
# the sync itself
plant sync-copies-to-every-slot src/pokemon.c 's/if (t == slot || !(p->pp_shared_mask \& (1u << t))) continue;/if (t == slot) continue;/'
plant sync-skips-the-temporary-copy src/pokemon.c 's/^        if (temp \&\& (p->summon_moves_alias_mask \& (1u << t))) {$/        if (0) {/'
plant sync-effective-ignored src/pokemon.c 's/if (effective \&\& temp \&\& !(p->summon_moves_alias_mask \& (1u << slot))) return;/if (temp \&\& !(p->summon_moves_alias_mask \& (1u << slot))) return;/'
plant sync-temporary-own-move-written src/pokemon.c 's/if (effective \&\& temp \&\& !(p->summon_moves_alias_mask \& (1u << slot))) return;/(void)effective;/'
plant sync-needs-no-mask src/pokemon.c 's/if (slot < 0 || slot >= 4 || !(p->pp_shared_mask \& (1u << slot))) return;/if (slot < 0 || slot >= 4) return;/'
plant learning-keeps-the-slot-shared src/pokemon.c 's/^    p->pp_shared_mask \&= (uint8_t)~(1u << slot);.*$/    (void)0;/'
echo "$total plants, $fails not caught"
[ "$fails" = 0 ]

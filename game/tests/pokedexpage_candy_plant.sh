#!/bin/sh
# The species page's candy menu: show pokedexpage_candy_test can fail. Each plant changes one line of a copy of source/pokedexpage_model.c, rebuilds the
# test with it and runs it on the fixture; every copy must exit 1.
# Usage: tests/pokedexpage_candy_plant.sh [fixture]   (from any folder; it defaults to fixtures/pokedex-candy.native.txt.gz)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
FIX=${1:-$HERE/fixtures/pokedex-candy.native.txt.gz}
WORK=${WORK:-/tmp/pokedexpage-candy-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
# plant <name> <sed expression>
plant() {
  NAME=$1; EXPR=$2
  SRC="$HERE/../source/pokedexpage_model.c"
  cp "$SRC" "$WORK/pokedexpage_model.c"
  sed -i "$EXPR" "$WORK/pokedexpage_model.c"
  n=$(diff "$SRC" "$WORK/pokedexpage_model.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  rm -f "$WORK/t"
  make -s -C "$HERE" PPC_MODEL="$WORK/pokedexpage_model.c" PPC_EXE="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; timeout 120 "$WORK/t" "$FIX" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
M='/^int pdp_candies/,/^}/'
plant menu-for-anything           "$M"'s/if (!form_caught(s)) return -1;.*$/;/'
plant menu-for-an-uncaught-form   "$M"'s/if (!form_caught(s)) return -1;/if (!caught_of(s, s->species)) return -1;/'
plant candies-of-the-species      "$M"'s/const uint16_t st = page_starter(s); \/\* this.starterId \*\//const uint16_t st = s->species;/'
plant starter-asked-is-the-root   's/^uint16_t pdp_candy_starter(const pdp_state\* s) { return page_starter(s); }/uint16_t pdp_candy_starter(const pdp_state* s) { return s->starter; }/'
plant passive-sold-twice          "$M"'s/if (!(e->passive_attr \& 1) \&\& passive >= 0)/if (passive >= 0)/'
plant passive-needs-one-more      "$M"'s/have >= passive/have > passive/'
plant reduction-needs-one-more    "$M"'s/have >= reduction/have > reduction/'
plant egg-needs-one-more          "$M"'s/have >= egg,/have > egg,/'
plant reduction-past-the-last     "$M"'s/if (reduction >= 0) {/if (reduction >= -1) {/'
plant low-cost-loses-a-point      "$M"'s/now > 1.0 ? now - 1.0 : now \/ 2.0/now - 1.0/'
plant no-egg-sold                 "$M"'s/if (egg >= 0) out/if (egg < 0) out/'
plant cancel-greyed               "$M"'s/{PDP_CANDY_CANCEL, true, 0, 0}/{PDP_CANDY_CANCEL, false, 0, 0}/'
plant no-cancel                   "$M"'s/out\[n++\] = (pdp_candy){PDP_CANDY_CANCEL, true, 0, 0};/;/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

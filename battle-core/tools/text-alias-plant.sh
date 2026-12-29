#!/bin/sh
# tests/text-alias-test.c can fail: each copy of battle-core below has ONE line of src/text.c changed (the key_aliases that answer for the keys the shipped locale pack
# renamed, undone or bent) and the test must exit 1.
# Usage: tools/text-alias-plant.sh
set -e
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
WORK=${WORK:-/tmp/battle-core-text-alias-plant}
fails=0; total=0
plant() {
  NAME=$1; FILE=$2; shift 2
  W="$WORK/$NAME"
  rm -rf "$W"; mkdir -p "$W"
  (cd "$HERE" && tar cf - --exclude='build/*.txt' --exclude='build/*.gz' .) | tar xf - -C "$W"   # the objects stay: only the changed one is made again
  for EXPR in "$@"; do sed -i "$EXPR" "$W/$FILE"; done
  n=$(diff "$HERE/$FILE" "$W/$FILE" | grep -c '^[<>]' || true)
  [ "$n" -ge 1 ] || { echo "$NAME: the change didn't apply"; exit 2; }
  make -s -j2 -C "$W" build/text-alias-test >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$W/build/text-alias-test" >"$W/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$W/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
  rm -rf "$W"
}
plant no-alias-is-ever-found src/text.c 's/if (!strcmp(key, key_aliases\[i\].from)) return \&key_aliases\[i\];/if (0) return \&key_aliases[i];/'
plant alias-used-even-when-the-key-exists src/text.c 's/if (!s \&\& (alias = find_alias(key)) != NULL)/if ((alias = find_alias(key)) != NULL)/'
plant argument-renames-dropped src/text.c 's/arg = find_arg(m, alias->old_arg\[i\], strlen(alias->old_arg\[i\]));/arg = NULL;/'
plant second-argument-rename-dropped src/text.c 's/!arg \&\& alias \&\& i < 2; i++)/!arg \&\& alias \&\& i < 1; i++)/'
plant clamp-names-swapped src/text.c 's/{"sourcePokemonName", "pokemonNameWithAffix"}, {"sourcePokemonNameWithAffix", "pokemonName"}/{"sourcePokemonName", "pokemonNameWithAffix"}, {"pokemonName", "sourcePokemonNameWithAffix"}/'
plant fire-spin-vortex-wrong-target src/text.c 's/"battlerTags:vortexOnTrap", "battlerTags:whirlpoolOnAdd"/"battlerTags:vortexOnTrap", "battlerTags:fireSpinOnAdd"/'
plant thunder-cage-row-missing src/text.c '/"battlerTags:thunderCageOnTrap", "battlerTags:thunderCageOnAdd"/d'
plant infestation-source-not-renamed src/text.c 's/{"battlerTags:infestationOnTrap", "battlerTags:infestationOnAdd", {"sourcePokemonName", 0}, {"sourcePokemonNameWithAffix", 0}}/{"battlerTags:infestationOnTrap", "battlerTags:infestationOnAdd", {0}, {0}}/'
plant bind-row-points-at-wrap src/text.c 's/{"battlerTags:bindOnTrap", "battlerTags:bindOnAdd"/{"battlerTags:bindOnTrap", "battlerTags:wrapOnAdd"/'
echo "$total plants, $fails not caught"
[ "$fails" = 0 ]

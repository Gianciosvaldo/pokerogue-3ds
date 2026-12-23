#!/bin/sh
# Re-dump game/gen/gm_pokedex_forms.c (the form changes the Pokedex species page lists) from an upstream checkout prepared by
# battle-core/tools/setup-upstream.sh. Usage: game/tools/redump-pokedex-forms.sh <upstream dir>
set -e
UP=${1:?upstream dir}
HERE=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "$UP/test/tests/zz-dump"
cp "$HERE/tools/dump-pokedex-forms.test.ts" "$UP/test/tests/zz-dump/"
(cd "$UP" && DUMP_OUT="$HERE/gen/gm_pokedex_forms.c" npx vitest run test/tests/zz-dump/dump-pokedex-forms.test.ts >/dev/null)
echo "game/gen/gm_pokedex_forms.c"

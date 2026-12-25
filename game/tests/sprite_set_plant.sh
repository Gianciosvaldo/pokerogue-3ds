#!/bin/sh
# Settings > Sprite Set: show sprite_set_test can fail. Each plant changes one line of a copy of menus/sprite.c, rebuilds the test with it and runs it; every
# copy must fail.
# Usage: tests/sprite_set_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/sprite-set-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../menus/sprite.c" "$WORK/sprite.c"
  sed -i "$EXPR" "$WORK/sprite.c"
  n=$(diff "$HERE/../menus/sprite.c" "$WORK/sprite.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" SPS_SRC="$WORK/sprite.c" SPS_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-120)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
plant setting-ignored      's/^static bool experimental(void) { return .*/static bool experimental(void) { return g_experimental != NULL; }/'
plant never-on             's/^static bool experimental(void) { return .*/static bool experimental(void) { return false; }/'
plant list-ignored         's/if (experimental() \&\& exp_listed(back, female, id, shiny_sheet) \&\& /if (experimental() \&\& /'
plant no-shiny-mark        's/shiny ? "s" : "", back/"", back/'
plant no-back-mark         's/back ? "b" : "", female/"", female/'
plant no-female-mark       's/female ? "f" : "", id + digits/"", id + digits/'
plant form-dropped         's/female ? "f" : "", id + digits/female ? "f" : "", ""/'
plant variant-as-shiny     's/const bool shiny_sheet = .*/const bool shiny_sheet = shiny;/'
plant missing-file-taken   's/if (!pak_find(NULL, alt, \&e)) return false;/pak_find(NULL, alt, \&e);/'
plant variant-root         's/const char\* root = strncmp(path, "images\/pokemon\/variant\/", 23) ? .*/const char* root = "images\/pokemon\/";/'
plant map-left-standard    's/ \&\& s->map\[0\]) exp_file(s->map);/ \&\& s->map[0]) (void)0;/'
plant cache-one-set        's/fcache\[i\].used \&\& fcache\[i\].exp == experimental() \&\& /fcache[i].used \&\& /'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

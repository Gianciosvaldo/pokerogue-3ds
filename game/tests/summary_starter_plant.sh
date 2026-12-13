#!/bin/sh
# The candy row's data of a Pokemon the Summary shows: show summary_starter_test can fail. Each plant changes one line of a copy of source/summary_starter.c, rebuilds the
# test with it and runs it; every copy must fail (a non-zero exit: the test's own, or the sanitizers').
# Usage: tests/summary_starter_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/summary-starter-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
cd "$HERE"
F=summary_starter.c
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/$F" "$WORK/$F"
  sed -i "$EXPR" "$WORK/$F"
  n=$(diff "$HERE/../source/$F" "$WORK/$F" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" SUMSTARTER_SRC="$WORK/$F" SUMSTARTER_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; timeout 120 "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
# which species
plant root-is-the-species        's/^  const uint16_t root = gc_species_root_id(m->species);/  const uint16_t root = m->species;/'
plant cap-of-the-species         's/getStarterValueFriendshipCap(gc_starter_cost(root))/getStarterValueFriendshipCap(gc_starter_cost(m->species))/'
# the tints
plant tints-of-the-species       's/^  starter_colors(root, /  starter_colors(m->species, /'
plant tints-swapped              's/starter_colors(root, &m->candy_colors\[0\], &m->candy_colors\[1\]);/starter_colors(root, \&m->candy_colors[1], \&m->candy_colors[0]);/'
plant tints-need-system-data     's/^  starter_colors(root, \(.*\);$/  if (sys) starter_colors(root, \1;/'
plant tints-first-only           's/starter_colors(root, &m->candy_colors\[0\], &m->candy_colors\[1\]);/starter_colors(root, \&m->candy_colors[0], \&m->candy_colors[0]);/'
# the guards
plant no-system-data-crashes     's/  if (!sys || root == 0 || root > GC_MAX_SPECIES_ID) return;/  if (root == 0 || root > GC_MAX_SPECIES_ID) return;/'
plant species-zero-read          's/  if (!sys || root == 0 || root > GC_MAX_SPECIES_ID) return;/  if (!sys || root > GC_MAX_SPECIES_ID) return;/'
plant past-the-table-read        's/  if (!sys || root == 0 || root > GC_MAX_SPECIES_ID) return;/  if (!sys || root == 0) return;/'
plant last-species-left-out      's/  if (!sys || root == 0 || root > GC_MAX_SPECIES_ID) return;/  if (!sys || root == 0 || root >= GC_MAX_SPECIES_ID) return;/'
plant never-reads                's/  if (!sys || root == 0 || root > GC_MAX_SPECIES_ID) return;/  return;/'
# the numbers
plant count-negative-wraps       's/(s->candy_count < 0 ? 0 : s->candy_count > 9999 ? 9999 : s->candy_count)/(s->candy_count > 9999 ? 9999 : s->candy_count)/'
plant count-no-upper-clamp       's/(s->candy_count < 0 ? 0 : s->candy_count > 9999 ? 9999 : s->candy_count)/(s->candy_count < 0 ? 0 : s->candy_count)/'
plant count-clamp-at-9998        's/s->candy_count > 9999 ? 9999 :/s->candy_count > 9998 ? 9998 :/'
plant count-clamp-after-9999     's/s->candy_count > 9999 ? 9999 :/s->candy_count > 10000 ? 9999 :/'
plant count-clamp-to-10000       's/s->candy_count > 9999 ? 9999 :/s->candy_count > 9999 ? 10000 :/'
plant count-is-friendship        's/^  m->candy_count = (uint16_t)(s->candy_count < 0 ? 0 : /  m->candy_count = (uint16_t)(s->friendship > 9999 ? 9999 : /'
plant friendship-is-count        's/^  m->starter_friendship = s->friendship;/  m->starter_friendship = (uint16_t)s->candy_count;/'
plant friendship-not-set         's/^  m->starter_friendship = s->friendship;/  m->starter_friendship = 0;/'
plant cap-is-the-cost            's/getStarterValueFriendshipCap(gc_starter_cost(root))/gc_starter_cost(root)/'
plant cap-not-set                's/^  m->friendship_cap = (uint16_t)getStarterValueFriendshipCap(gc_starter_cost(root));/  m->friendship_cap = 0;/'
plant entry-of-species-zero      's/^  const gc_starter_entry\* s = &sys->starters\[root\];/  const gc_starter_entry* s = \&sys->starters[0];/'
# the array
plant array-one-short            's/  for (int i = 0; i < n; i++) summary_fill_starter(&mons\[i\], sys);/  for (int i = 0; i < n - 1; i++) summary_fill_starter(\&mons[i], sys);/'
plant array-one-too-many         's/  for (int i = 0; i < n; i++) summary_fill_starter(&mons\[i\], sys);/  for (int i = 0; i <= n; i++) summary_fill_starter(\&mons[i], sys);/'
plant array-first-skipped        's/  for (int i = 0; i < n; i++) summary_fill_starter(&mons\[i\], sys);/  for (int i = 1; i < n; i++) summary_fill_starter(\&mons[i], sys);/'
plant array-no-system-data       's/  for (int i = 0; i < n; i++) summary_fill_starter(&mons\[i\], sys);/  for (int i = 0; i < n; i++) summary_fill_starter(\&mons[i], NULL);/'
plant array-same-pokemon         's/  for (int i = 0; i < n; i++) summary_fill_starter(&mons\[i\], sys);/  for (int i = 0; i < n; i++) summary_fill_starter(\&mons[0], sys);/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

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
# the champion ribbon and the Tera icon
plant champion-root-is-the-starter-root 's/gc_species_root_for_starter(m->species)/gc_species_root_id(m->species)/'
plant champion-either-win               's/ && sys->starters\[gc_species_root_for_starter(m->species)\].classic_win_count > 0;/ || sys->starters[gc_species_root_for_starter(m->species)].classic_win_count > 0;/'
plant champion-first-dropped            's/m->champion = s->classic_win_count > 0 && /m->champion = /'
plant champion-second-dropped           's/ && sys->starters\[gc_species_root_for_starter(m->species)\].classic_win_count > 0;/;/'
plant champion-first-needs-two          's/m->champion = s->classic_win_count > 0 /m->champion = s->classic_win_count > 1 /'
plant champion-second-needs-two         's/\.classic_win_count > 0;/.classic_win_count > 1;/'
plant champion-never                    's/^  m->champion = .*/  m->champion = false;/'
plant tera-always                       's/^  m->show_tera = .*/  m->show_tera = true;/'
plant tera-never                        's/^  m->show_tera = .*/  m->show_tera = false;/'
plant tera-is-the-stellar-one           's/GC_UACHV_TERASTALLIZE/GC_UACHV_STELLAR_TERASTALLIZE/'
# the run's part
plant run-mon-null-crashes              's/^  if (!g) return;/  ;/'
plant ball-not-set                      's/^  m->pokeball = g->pokeball;/  m->pokeball = 0;/'
plant luck-fusion-always                's/(g->b.fusion_species ? g->fusion_luck : 0)/g->fusion_luck/'
plant luck-fusion-never                 's/(g->b.fusion_species ? g->fusion_luck : 0)/0/'
plant luck-negative-wraps               's/m->luck = luck > 0 ? (uint8_t)luck : 0;/m->luck = (uint8_t)luck;/'
plant luck-one-is-nothing               's/m->luck = luck > 0 ?/m->luck = luck > 1 ?/'
plant luck-not-set                      's/^  m->luck = luck > 0 .*/  m->luck = 0;/'
plant exp-not-set                       's/^  m->exp = to_u32(g->exp);/  m->exp = 0;/'
plant exp-no-upper-clamp                's/ v >= 4294967295.0 ? 4294967295u :/ /'
plant exp-negative-wraps                's/return v <= 0 ? 0 : /return /'
plant exp-clamp-one-short               's/4294967295u : (uint32_t)v/4294967294u : (uint32_t)v/'
plant next-not-cleared                  's/^  m->next_lv_exp = 0;/  ;/'
plant ratio-not-cleared                 's/^  m->exp_ratio = 0;/  ;/'
plant cap-ignored                       's/ || !(g->b.level < pr_run_get_max_exp_level(&run->run, run->wave, false))) return;/) return;/'
plant cap-includes-the-level            's/g->b.level < pr_run_get_max_exp_level/g->b.level <= pr_run_get_max_exp_level/'
plant cap-of-wave-one                   's/pr_run_get_max_exp_level(&run->run, run->wave, false)/pr_run_get_max_exp_level(\&run->run, 1, false)/'
plant cap-ignores-the-level-cap         's/pr_run_get_max_exp_level(&run->run, run->wave, false)/pr_run_get_max_exp_level(\&run->run, run->wave, true)/'
plant no-run-crashes                    's/if (!run || !(g->b.level/if (!(g->b.level/'
plant next-not-set                      's/^  m->next_lv_exp = to_u32(gc_exp_to_next_level(g));/  m->next_lv_exp = 0;/'
plant ratio-not-set                     's/^  m->exp_ratio = (float)gc_exp_level_fraction(g);/  m->exp_ratio = 0;/'
plant next-is-the-exp                   's/^  m->next_lv_exp = to_u32(gc_exp_to_next_level(g));/  m->next_lv_exp = to_u32(g->exp);/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

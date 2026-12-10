#!/bin/sh
# Upstream's own achievements: show the comparator can fail. Replays one trace (from tools/upachvdiff.sh) through copies of game-core, each with one line
# of gc_up_achv.c (or of gc_classic.c's ribbon call) changed, and prints each one's totals. Every copy must exit 1.
# Not planted here: the dumped table itself (gen/out/gc_achvs.c, checked by tools/redump.sh + the test's name list) and the event sites (they are
# game-core tests' business: tests/up_achv_events_test.c).
# (A loop that skips the LAST challenge, the moveset randomizer, is no fault: no ChallengeAchv asks for it as `c`.)
# Usage: [ONLY=<plant name>] tools/upachvplant.sh <trace>
set -e
TRACE=$(CDPATH= cd -- "$(dirname "${1:?trace}")" && pwd)/$(basename "$1")
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd)
WORK=${WORK:-/tmp/game-core-upachv-plant}
fails=0; total=0
# plant NAME SED-EXPRESSION FILE (a path under the repo root): the one changed line must be the only difference
plant() {
  NAME=$1; EXPR=$2; FILE=$3
  [ -z "${ONLY:-}" ] || [ "$ONLY" = "$NAME" ] || return 0
  W="$WORK/$NAME"
  rm -rf "$W"; mkdir -p "$W/game-core"
  (cd "$HERE" && tar cf - --exclude=./build .) | tar xf - -C "$W/game-core"
  for d in battle-core run-core ai-core reward-core; do ln -s "$ROOT/$d" "$W/$d"; done
  sed -i "$EXPR" "$W/$FILE"
  n=$(diff "$ROOT/$FILE" "$W/$FILE" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -j2 -C "$W/game-core" BUILD="$W/build" "$W/build/up_achv_diff_test" >/dev/null 2>&1
  st=0; "$W/build/up_achv_diff_test" "$TRACE" >"$W/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(grep 'up_achv_diff_test:' "$W/out.txt" | tail -1 | sed 's/.*up_achv_diff_test: //')"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
U=game-core/src/gc_up_achv.c
plant amount-strictly-greater 's/value >= (double)gc_up_achv_defs\[i\].amount/value > (double)gc_up_achv_defs[i].amount/' $U
plant fresh-start-value-two 's/cv == 1 \&\& plain_blocks;/cv >= 1 \&\& plain_blocks;/' $U
plant fresh-start-no-moveset-block 's/    const bool plain_blocks = .*/    const bool plain_blocks = !inverse_flip_block(v) \&\& !passives_block(v);   \/* planted *\//' $U
plant nuzlocke-needs-no-randomizer 's/nuzlocke(v) \&\& !inverse_flip_block(v) \&\& !passives_block(v);/nuzlocke(v) \&\& !inverse_flip_block(v) \&\& !passives_block(v) \&\& !moveset_block(v);/' $U
plant nuzlocke-two-of-three 's/return v\[CHALLENGES_FRESH_START\] \&\& v\[CHALLENGES_LIMITED_CATCH\] \&\& v\[CHALLENGES_HARDCORE\];/return v[CHALLENGES_FRESH_START] \&\& v[CHALLENGES_LIMITED_CATCH];/' $U
plant inverse-passives-block 's/return c == CHALLENGES_INVERSE_BATTLE \&\& cv > 0 \&\& !moveset_block(v);/return c == CHALLENGES_INVERSE_BATTLE \&\& cv > 0 \&\& !moveset_block(v) \&\& !passives_block(v);/' $U
plant flip-without-moveset-block 's/return c == CHALLENGES_FLIP_STAT \&\& cv > 0 \&\& !moveset_block(v);/return c == CHALLENGES_FLIP_STAT \&\& cv > 0;/' $U
plant passives-value-two-only 's/return c == CHALLENGES_PASSIVES \&\& cv > 0 \&\&/return c == CHALLENGES_PASSIVES \&\& cv == 2 \&\&/' $U
plant passives-blocked-by-passives 's/return c == CHALLENGES_PASSIVES \&\& cv > 0 \&\& !inverse_flip_block(v) \&\& !moveset_block(v);/return c == CHALLENGES_PASSIVES \&\& cv > 0 \&\& !inverse_flip_block(v) \&\& !moveset_block(v) \&\& !passives_block(v);/' $U
plant flip-inverse-without-inverse 's/cv > 0 \&\& v\[CHALLENGES_INVERSE_BATTLE\] > 0 \&\& !moveset_block(v);/cv > 0 \&\& !moveset_block(v);/' $U
plant inverse-block-ignores-flip 's/return v\[CHALLENGES_INVERSE_BATTLE\] > 0 || v\[CHALLENGES_FLIP_STAT\] > 0;/return v[CHALLENGES_INVERSE_BATTLE] > 0;/' $U
plant passives-block-any-value 's/return v\[CHALLENGES_PASSIVES\] == 2;/return v[CHALLENGES_PASSIVES] > 0;/' $U
plant mono-gen-off-by-one 's/cv == idx - GC_UACHV_MONO_GEN_ONE_VICTORY + 1 \&\&/cv == idx - GC_UACHV_MONO_GEN_ONE_VICTORY \&\&/' $U
plant mono-type-off-by-one 's/cv == (int)gc_up_achv_defs\[idx\].amount + 1 \&\&/cv == (int)gc_up_achv_defs[idx].amount \&\&/' $U
plant mono-type-wrong-challenge 's/return c == CHALLENGES_SINGLE_TYPE \&\& cv ==/return c == CHALLENGES_SINGLE_GENERATION \&\& cv ==/' $U
plant tier-cut 's/score >= 75 ? GC_UACHV_TIER_ROGUE/score >= 76 ? GC_UACHV_TIER_ROGUE/' $U
plant ribbons-lost 's/int gc_up_achv_ribbons(gc_system \*sys, uint32_t ribbons_owned) { return sys ?/int gc_up_achv_ribbons(gc_system *sys, uint32_t ribbons_owned) { return sys \&\& ribbons_owned < 100 ?/' $U
plant unlock-twice-counted 's/    if (!sys || slot < 0 || sys->achievement_flags\[slot\]) return false;/    if (!sys || slot < 0) return false;/' $U
plant challenge-loop-skips-first 's/for (int c = 0; c < GC_UACHV_CHALLENGES; c++) {/for (int c = 1; c < GC_UACHV_CHALLENGES; c++) {/' $U
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

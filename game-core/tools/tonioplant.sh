#!/bin/sh
# Tonio's Trattoria: show the host test can fail. Builds copies of game-core, each with one line of src/gc_tonio.c (or gc_mystery.c, gc_phases.c, gc_save.c)
# changed, and runs tests/mystery_tonio_test.c against each; every copy must be caught (exit 1 or an abort).
# Not planted: the wording and the sprites (the app's, me_screen_test), what a Pokemon's party order does (the encounter reads storage indexes only).
# Usage: tools/tonioplant.sh   (TONIO_PLANT_FROM=<name> starts at that plant)
set -e
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd)
WORK=${WORK:-/tmp/game-core-tonio-plant}
fails=0; total=0
started=0
plant() {
  NAME=$1; EXPR=$2; FILE=${3:-gc_tonio.c}
  [ "$NAME" != "${TONIO_PLANT_FROM:-}" ] || started=1
  [ -z "${TONIO_PLANT_FROM:-}" ] || [ "$started" = 1 ] || return 0
  W="$WORK/$NAME"
  rm -rf "$W"; mkdir -p "$W/game-core"
  (cd "$HERE" && tar cf - --exclude=./build .) | tar xf - -C "$W/game-core"
  for d in battle-core run-core ai-core reward-core; do ln -s "$ROOT/$d" "$W/$d"; done
  TARGET="$W/game-core/src/$FILE"; ORIG="$HERE/src/$FILE"
  sed -i "$EXPR" "$TARGET"
  n=$(diff "$ORIG" "$TARGET" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -j4 -C "$W/game-core" BUILD="$W/build" "$W/build/mystery_tonio_test" >/dev/null 2>&1
  st=0; "$W/build/mystery_tonio_test" >"$W/out.txt" 2>&1 || st=1
  echo "$NAME: exit $st, $(grep -E 'Assertion|all passed' "$W/out.txt" | tail -1 | cut -c1-150)"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
  rm -rf "$W"
}
plant fee-free 's|    run->money = fmin(fmax(run->money - cost, 0.0), 9007199254740991.0);.*|    run->money = run->money + 0 * cost;|'
plant fee-double 's|    const double cost = gc_tonio_price(run);|    const double cost = 2 * gc_tonio_price(run);|'
plant hp-halved 's|    m->b.hp = 1;|    m->b.hp = m->b.hp / 2;|'
plant hp-two 's|    m->b.hp = 1;|    m->b.hp = 2;|'
plant second-plate 's|!gc_mon_fainted(m) \&\& !gc_tonio_fed(run, m->b.id) \&\&|!gc_mon_fainted(m) \&\&|'
plant fainted-eat 's|    return !gc_mon_fainted(m) \&\&|    return 1 \&\&|'
plant no-money-check 's| \&\& run->money >= gc_tonio_price(run);|;|'
plant first-plate-free 's|    feed(run, member);|    (void)member;|'
plant menu-never-ends 's|    if (!anyone_can_eat(run)) { leave(run); return true; }|    if (0) { leave(run); return true; }|'
plant levels-three 's|#define TONIO_LEVELS 2 |#define TONIO_LEVELS 3 |'
plant levels-one 's|#define TONIO_LEVELS 2 |#define TONIO_LEVELS 1 |'
plant cap-ignored 's|        if (target > cap) target = (int)cap;|        if (0) target = (int)cap;|'
plant fainted-boosted 's|        if (m->b.hp <= 0) {|        if (0) {|'
plant no-full-heal 's|        m->b.hp = m->b.stats\[STAT_HP\];.*|        m->b.hp = m->b.hp;|'
plant exp-stale 's|            if (m->exp < total) m->exp = total;|            (void)total;|'
plant record-wrong-id 's|    in->tonio.id\[in->tonio.n++\] = m->b.id;|    in->tonio.id[in->tonio.n++] = (uint32_t)idx + 1;|'
plant record-wave-none 's|    if (in->tonio.n == 0) in->tonio.wave = (uint16_t)run->wave;|    if (in->tonio.n == 0) in->tonio.wave = 0;|'
plant same-wave-settles 's|    if (in->tonio.n == 0 \|\| run->wave <= in->tonio.wave) return;|    if (in->tonio.n == 0 \|\| run->wave < in->tonio.wave) return;|'
plant all-dead-gives 's|    if (!alive) return;.*|    (void)alive;|'
plant hp-event-missing 's|    if (ev) { ev->a = 0; ev->b = idx; ev->c = 1; }|    (void)ev;|'
plant rule-min-wave 's|\[GC_ME_TONIO\]                   = {GC_ME_COMMON,20,180,|[GC_ME_TONIO]                   = {GC_ME_COMMON,10,180,|' gc_mystery.c
plant rule-tier 's|\[GC_ME_TONIO\]                   = {GC_ME_COMMON,20,180,|[GC_ME_TONIO]                   = {GC_ME_GREAT,20,180,|' gc_mystery.c
plant fee-multiple 's|#define GC_TONIO_MONEY_MULTIPLIER 0.5|#define GC_TONIO_MONEY_MULTIPLIER 1.0|' internal.h
plant rule-multiple 's|{GC_ME_COMMON,20,180,1,0,0,GC_TONIO_MONEY_MULTIPLIER,0},|{GC_ME_COMMON,20,180,1,0,0,1.0,0},|' gc_mystery.c
plant rule-no-money 's|{GC_ME_COMMON,20,180,1,0,0,GC_TONIO_MONEY_MULTIPLIER,0},|{GC_ME_COMMON,20,180,1,0,0,0,0},|' gc_mystery.c
plant not-in-all-biomes 's|    case GC_ME_DARBY: case GC_ME_JOBIN: case GC_ME_TONIO:|    case GC_ME_DARBY: case GC_ME_JOBIN:|' gc_mystery.c
plant battle-end-hook-gone 's|^    gc_tonio_resolve(run);   /\* Tonio.s Trattoria (custom content): the wave after.*|    (void)0;|' gc_phases.c
plant no-battle-path-gone 's|        if (in->tonio.n \&\& run->wave > in->tonio.wave) {|        if (0 \&\& in->tonio.n) {|' gc_phases.c
plant save-section-not-written 's|    if (in->tonio.n) {|    if (0) {|' gc_save.c
plant save-zero-id-accepted 's|            ok_t=t.id\[i\]!=0;|            ok_t=1;|' gc_save.c
plant save-wave-zero-accepted 's|\&\&t.n<=run->n_party\&\&t.wave>=1;|\&\&t.n<=run->n_party;|' gc_save.c
echo "$total planted, $((total - fails)) caught, $fails not caught"
[ "$fails" = 0 ]

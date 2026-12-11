#!/bin/sh
# The vouchers list: show tests/vouchers_test.c can fail. Each plant changes one line of a copy of gen/out/gc_vouchers.c or src/gc_voucher_query.c, compiles it,
# links it ahead of the library (build/libgc.a, built by `make vouchers-host-test`) and runs the test; every copy must fail (a non-zero exit).
# Usage: tools/voucherplant.sh   (from any folder; build first with `make -C game-core vouchers-host-test`)
set -e
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
WORK=${WORK:-/tmp/game-core-voucher-plant}
B=$HERE/build
[ -f "$B/libgc.a" ] || { echo "build first: make -C game-core vouchers-host-test"; exit 2; }
INC="-I$HERE/include -I$HERE/../run-core/include -I$HERE/../ai-core/include -I$HERE/../reward-core/include -I$HERE/../reward-core/gen/out -I$HERE/../battle-core/include -I$HERE/../battle-core/gen/out"
LIBS="$B/libgc.a $B/reward-core/libreward.a $B/ai-core/libai.a $B/run-core/librun.a $B/run-core/battle-core/libprcore.a"
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
# plant NAME SED-EXPRESSION FILE (relative to game-core): the one changed line is the only difference
plant() {
  NAME=$1; EXPR=$2; FILE=$3
  cp "$HERE/gen/out/gc_vouchers.c" "$WORK/gc_vouchers_data.c"
  cp "$HERE/src/gc_voucher_query.c" "$WORK/gc_vouchers_logic.c"
  case "$FILE" in gen/*) T=$WORK/gc_vouchers_data.c;; *) T=$WORK/gc_vouchers_logic.c;; esac
  sed -i "$EXPR" "$T"
  n=$(diff "$HERE/$FILE" "$T" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  # both planted files are objects ahead of the library: its own gc_vouchers members are then never pulled in
  cc $INC -O1 -std=c99 -c "$WORK/gc_vouchers_data.c" -o "$WORK/data.o"
  cc $INC -O1 -std=c99 -c "$WORK/gc_vouchers_logic.c" -o "$WORK/logic.o"
  cc $INC -O1 -std=c99 "$HERE/tests/vouchers_test.c" "$WORK/data.o" "$WORK/logic.o" $LIBS -lm -o "$WORK/t"
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
}
D=gen/out/gc_vouchers.c
L=src/gc_voucher_query.c
plant count-dropped-one           's/^const int gc_voucher_def_count = 153;/const int gc_voucher_def_count = 152;/' $D
plant count-one-more              's/^const int gc_voucher_def_count = 153;/const int gc_voucher_def_count = 154;/' $D
plant classic-not-golden          's/{"CLASSIC_VICTORY", -1, 3,/{"CLASSIC_VICTORY", -1, 2,/' $D
plant classic-has-a-trainer       's/{"CLASSIC_VICTORY", -1, 3,/{"CLASSIC_VICTORY", 0, 3,/' $D
plant classic-name-changed        's/\$t(achv:classicVictory.description)/$t(achv:classicVictory.name)/' $D
plant brock-premium               's/{"BROCK", 200, 1,/{"BROCK", 200, 2,/' $D
plant brock-regular               's/{"BROCK", 200, 1,/{"BROCK", 200, 0,/' $D
plant red-plus                    's/{"RED", 351, 2,/{"RED", 351, 1,/' $D
plant misty-male-title            's/{"MISTY", 201, 1, "$t(trainerNames:misty)", "$t(titles:gymLeaderFemale)"}/{"MISTY", 201, 1, "$t(trainerNames:misty)", "$t(titles:gymLeader)"}/' $D
plant penny-name                  's/{"PENNY", 118, 1, "$t(trainerNames:cassiopeia)"/{"PENNY", 118, 1, "$t(trainerNames:penny)"/' $D
plant penny-type                  's/{"PENNY", 118,/{"PENNY", 119,/' $D
plant lance-champion-type         's/{"LANCE_CHAMPION", 352,/{"LANCE_CHAMPION", 303,/' $D
plant lance-elite-premium         's/{"LANCE", 303, 1,/{"LANCE", 303, 2,/' $D
plant giovanni-twice              's/{"GIOVANNI", 207,/{"GIOVANNI", 100,/' $D
plant type-out-of-range           's/{"KIERAN", 365,/{"KIERAN", 512,/' $D
plant type-not-a-boss             's/{"NEMONA", 364,/{"NEMONA", 12,/' $D
plant title-dropped               's/{"HAU", 360, 2, "$t(trainerNames:hau)", "$t(titles:champion)"}/{"HAU", 360, 2, "$t(trainerNames:hau)", ""}/' $D
plant name-not-a-key              's/{"IRIS", 357, 2, "$t(trainerNames:iris)"/{"IRIS", 357, 2, "Iris"/' $D
plant id-renamed                  's/{"GEETA", 363,/{"GEETA2", 363,/' $D
plant classic-ignores-flag        's/    if (v->trainer_type < 0) return sys->classic_voucher_unlocked;/    if (v->trainer_type < 0) return false;/' $L
plant classic-always              's/    if (v->trainer_type < 0) return sys->classic_voucher_unlocked;/    if (v->trainer_type < 0) return true;/' $L
plant classic-reads-trainers      's/    if (v->trainer_type < 0) return sys->classic_voucher_unlocked;/    if (v->trainer_type < 0) return gc_system_has_voucher_unlock(sys, 0);/' $L
plant trainer-offset              's/    return gc_system_has_voucher_unlock(sys, v->trainer_type);/    return gc_system_has_voucher_unlock(sys, v->trainer_type + 1);/' $L
plant trainer-always              's/    return gc_system_has_voucher_unlock(sys, v->trainer_type);/    return true;/' $L
plant null-sys-unlocked           's/    if (!sys || !v) return false;/    if (!v) return false;/' $L
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

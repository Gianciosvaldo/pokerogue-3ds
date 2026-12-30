#!/bin/sh
# Planted bugs in run_screen.c's egg flow (EggLapsePhase: one egg plays, two or more ask / go to the Egg Summary / play each): each one must make runtest fail
# under one of the three Egg Skip settings. Run by hand from game/tests (each plant is a rebuild of runtest, about 40 s).
set -u
cd "$(dirname "$0")"
SRC=../source/run_screen.c
DIR=build/eggflow
mkdir -p $DIR
planted=0
missed=0

build() { # $1 = the run_screen.c to use
  rm -f $DIR/runtest
  make -s RUNSCREEN="$1" RUNTEST_OUT=$DIR/runtest $DIR/runtest >$DIR/build.log 2>&1
}

passes() { # true when the harness passes under all three settings, with waves of two and three eggs, and under Ask with waves of one (4 eggs: 2, 1, 1)
  for run in "7 0" "7 1" "7 2" "4 1"; do
    set -- $run
    RUNTEST_SYS=1 RUNTEST_EGGS=$1 RUNTEST_EGG_SKIP=$2 timeout 300 $DIR/runtest 300 0 >$DIR/run.log 2>&1 || return 1
  done
}

plant() { # $1 = name, $2 = sed expression (must change exactly one line)
  planted=$((planted + 1))
  sed "$2" $SRC >$DIR/run_screen.c
  lines=$(diff $SRC $DIR/run_screen.c | grep -c '^>')
  if [ "$lines" != 1 ]; then
    echo "$1: the plant changed $lines lines"
    missed=$((missed + 1))
  elif ! build $DIR/run_screen.c; then
    echo "$1: did not build"
    missed=$((missed + 1))
  elif passes; then
    echo "$1: NOT CAUGHT"
    missed=$((missed + 1))
  else
    echo "$1: caught ($(grep -m1 -E 'first violation|DEADLOCK|NO PROGRESS|Egg Summary|Sanitizer' $DIR/run.log | cut -c1-110))"
  fi
}

build $SRC && passes || { echo "the unplanted harness does not pass"; exit 1; }

plant one-egg-asks          's/n < 2 || !G.run.sys/n < 1 || !G.run.sys/'
plant never-read-as-always  's/gset_egg_skip() == GSET_EGG_NEVER) {/gset_egg_skip() == GSET_EGG_ALWAYS) {/'
plant always-read-as-ask    's/if (gset_egg_skip() == GSET_EGG_ALWAYS) {/if (gset_egg_skip() == GSET_EGG_ASK) {/'
plant ask-blocks-2s         's/eh_summary(1000);/eh_summary(2000);/'
plant always-blocks-1s      's/eh_summary(2000);/eh_summary(1000);/'
plant yes-is-no             '/^static void eh_answered/,/^}/ s/yes == 1/yes != 1/'
plant batch-not-skipped     's/G\.skip\[EH\.first + k\] = true;.*/;/'
plant batch-cut-at-two      's/while (i + n < G.nq \&\& /while (n < 2 \&\& i + n < G.nq \&\& /'
plant every-hatch-the-first 's/esf_hatch_of(\&G\.q\[EH\.first + k\],/esf_hatch_of(\&G.q[EH.first],/'
plant no-asks-again         's|EH\.each_end = EH\.first + EH\.n;   /\* No and B \*/|EH.each_end = 0;|'
plant each-end-not-reset    's/^  EH\.each_end = 0;$/  ;/'
plant message-played-again  's/^  G\.ev_pos = G\.n_ev;$/  ;/'
plant summary-not-popped    's/^  ui_pop_then(pump, NULL);$/  pump(NULL);/'
plant not-over-the-battle   's/NULL, true};/NULL, false};/'
plant animations-kept       's/^  ba_release_graphics();$/  ;/'

echo "plants: $planted run, $missed not caught"
exit $((missed != 0))

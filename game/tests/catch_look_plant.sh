#!/bin/sh
# Planted bugs in the full-party question's Summary (run_screen.c: on_release_answer / looked; fusion_ops.c: "Look at it"): each one must make runtest, or
# fusion_ui_test for the Classic (Fusion) question, fail. The widget itself (ui_push_catch_room) is planted by confirm_stats_plant.sh.
# Run by hand from game/tests (each runtest plant is a rebuild of runtest).
set -u
cd "$(dirname "$0")"
DIR=build/catchlook
mkdir -p $DIR
planted=0
missed=0

copy() { # $1 = source file, $2 = sed expression; the planted copy goes to $DIR, and must differ by exactly one line
  sed "$2" $1 >$DIR/$(basename $1)
  [ "$(diff $1 $DIR/$(basename $1) | grep -c '^>')" = 1 ]
}
verdict() { # $1 = name, $2 = exit status of the planted test, $3 = its log
  if [ "$2" = 0 ]; then
    echo "$1: NOT CAUGHT"
    missed=$((missed + 1))
  else
    why=$(grep -m1 -E '^VIOLATION|^first violation|DEADLOCK|NO PROGRESS|^FAIL|Sanitizer' $3 | cut -c1-150)
    echo "$1: caught (${why:-exit $2})"
  fi
}
run_screen() { # $1 = name, $2 = sed expression over run_screen.c; 3000 runs: the floors of a full-party catch need 2000
  planted=$((planted + 1))
  rm -f $DIR/runtest
  if ! copy ../source/run_screen.c "$2"; then echo "$1: the plant did not change one line"; missed=$((missed + 1)); return; fi
  if ! make -s RUNSCREEN=$DIR/run_screen.c RUNTEST_OUT=$DIR/runtest $DIR/runtest >$DIR/build.log 2>&1; then echo "$1: did not build"; missed=$((missed + 1)); return; fi
  timeout 600 $DIR/runtest 3000 0 >$DIR/run.log 2>&1
  verdict "$1" $? $DIR/run.log
}
fusion() { # $1 = name, $2 = sed expression over fusion_ops.c
  planted=$((planted + 1))
  rm -f $DIR/fui
  if ! copy ../source/fusion_ops.c "$2"; then echo "$1: the plant did not change one line"; missed=$((missed + 1)); return; fi
  if ! make -s FUI_SRC="$DIR/fusion_ops.c ../source/pc_screen.c ../source/fusion_preview.c" FUI_OUT=$DIR/fui $DIR/fui >$DIR/build.log 2>&1; then
    echo "$1: did not build"; missed=$((missed + 1)); return
  fi
  timeout 300 $DIR/fui >$DIR/run.log 2>&1
  verdict "$1" $? $DIR/run.log
}

make -s build/runtest build/fusion_ui_test >$DIR/build.log 2>&1 && build/runtest 3000 0 >$DIR/run.log 2>&1 && build/fusion_ui_test >$DIR/fui.log 2>&1 ||
  { echo "the unplanted harness does not pass"; exit 1; }

run_screen summary-answer-ignored    's/if (answer == CATCH_ROOM_SUMMARY) {/if (answer == 99) {/'
run_screen summary-does-not-ask-back '/^static void looked/,/^}/ s/^  ask_release();$/  ;/'
run_screen summary-of-a-member       's/ps_open_summary(&G.run, &G.run.enemy\[caught\], looked, NULL);/ps_open_summary(\&G.run, \&G.run.party[0], looked, NULL);/'
run_screen summary-opens-the-list    's/if (answer == CATCH_ROOM_SUMMARY) {/if (answer == CATCH_ROOM_SUMMARY \&\& (ps_open(\&G.run.bt, PS_RELEASE, on_send_pick, NULL), 0)) {/'
run_screen yes-lets-it-go            's/if (answer == CATCH_ROOM_YES) {/if (answer == 99) {/'
# Classic (Fusion)'s question, which only a RUNTEST_FUSION run reaches
planted=$((planted + 1))
rm -f $DIR/runtest
if copy ../source/run_screen.c 's/fop_make_room(&G.run, name, m, on_catch_room, NULL);/fop_make_room(\&G.run, name, NULL, on_catch_room, NULL);/' &&
  make -s RUNSCREEN=$DIR/run_screen.c RUNTEST_OUT=$DIR/runtest $DIR/runtest >$DIR/build.log 2>&1; then
  RUNTEST_FUSION=1 timeout 600 $DIR/runtest 2000 0 >$DIR/run.log 2>&1
  verdict fusion-room-has-no-look $? $DIR/run.log
else
  echo "fusion-room-has-no-look: did not plant or build"; missed=$((missed + 1))
fi

fusion no-look-row          's/if (M.look) { M.way\[n\] = WAY_LOOK;/if (0) { M.way[n] = WAY_LOOK;/'
fusion look-releases-instead 's/if (M.way\[answer\] == WAY_LOOK) {   .*$/if (0) {/'
fusion look-does-not-ask-back '/^static void looked/,/^}/ s/^  room_ways();$/  ;/'
fusion look-at-a-member     's/ps_open_summary(M.run, M.look, looked, NULL);/ps_open_summary(M.run, \&M.run->party[0], looked, NULL);/'
fusion look-row-for-nobody  's/if (M.look) { M.way\[n\] = WAY_LOOK;/if (1) { M.way[n] = WAY_LOOK;/'

echo "plants: $planted run, $missed not caught"
exit $((missed != 0))

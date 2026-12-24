#!/bin/sh
# SELECT through the Yes / No box: show confirm_stats_test can fail. Each plant changes one line of a copy of source/ui_widgets.c, rebuilds the test
# over it and runs it; every copy must exit 1.
# Usage: tests/confirm_stats_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/confirm-stats-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/ui_widgets.c" "$WORK/ui_widgets.c"
  sed -i "$EXPR" "$WORK/ui_widgets.c"
  n=$(diff "$HERE/../source/ui_widgets.c" "$WORK/ui_widgets.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" CST_UIW="$WORK/ui_widgets.c" CST_OUT="$WORK/t" confirm_stats_test >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
plant never-passes            's/d->pass_stats \&\& b == BTN_STATS/false \&\& b == BTN_STATS/'
plant every-button-passes     's/d->pass_stats \&\& b == BTN_STATS/d->pass_stats \&\& b != BTN_ACTION/'
plant menu-instead-of-select  's/d->pass_stats \&\& b == BTN_STATS/d->pass_stats \&\& b == BTN_MENU/'
plant says-done-when-not      's/return ui_input_below(b);/{ ui_input_below(b); return true; }/'
plant says-nothing-done       's/return ui_input_below(b);/{ ui_input_below(b); return false; }/'
plant select-scroll-not-kept  's/int top = g_opt_last_scroll;/int top = 0;/'
plant select-below-view       's/if (index >= top + vis) top = index - vis + 1;/if (index >= top + vis) top = index - vis;/'
plant select-above-view       's/if (index < top) top = index;/if (index < top) top = 0;/'
plant select-any-index        's/if (index < 0 || index >= l->n) return;/if (index < 0) return;/'
plant select-short-list       's/if (top > l->n - vis) top = l->n - vis;/(void)0;/'
plant confirm-never-flagged   's/g_opt_data.pass_stats = true;/g_opt_data.pass_stats = false;/'
plant options-keep-the-flag   's/g_opt_data.pass_stats = false;/g_opt_data.pass_stats = true;/'
plant select-not-sent         's/return ui_input_below(b);/return ui_input_below(BTN_MENU);/'
plant repeat-answers          's/if (ui_input_repeating() \&\& b == BTN_ACTION) return true;/if (false) return true;/'
plant repeat-blocks-all       's/if (ui_input_repeating() \&\& b == BTN_ACTION) return true;/if (ui_input_repeating()) return true;/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

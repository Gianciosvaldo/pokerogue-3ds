#!/bin/sh
# The Game Stats screen: show gamestats_screen_test can fail. Each plant changes one line of a copy of source/gamestats_screen.c, rebuilds the test
# with it and runs it; every copy must exit 1.
# Usage: tests/gamestats_screen_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/gamestats-screen-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/gamestats_screen.c" "$WORK/gamestats_screen.c"
  sed -i "$EXPR" "$WORK/gamestats_screen.c"
  n=$(diff "$HERE/../source/gamestats_screen.c" "$WORK/gamestats_screen.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" GSS_SCREEN="$WORK/gamestats_screen.c" GSS_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
plant second-column-x-off          's/const float x0 = (float)(MARGIN + col \* (col_w + MARGIN));/const float x0 = (float)(MARGIN + col * (col_w + MARGIN + 2));/'
plant row-height-off               's/const float y = col_y + (float)(PAD + row \* ROW_H);/const float y = col_y + (float)(PAD + row * (ROW_H - 1));/'
plant value-x-off                  's/x0 + col_w - TEXT_X, y + TEXT_DY, r->value, &o);/x0 + col_w - TEXT_X - 1, y + TEXT_DY, r->value, \&o);/'
plant text-off-its-row             's/#define TEXT_DY 1 /#define TEXT_DY 3 /'
plant hidden-not-masked            's/if (gsm_label_hidden(r))/if (0)/'
plant top-starts-at-the-wrong-stat 's/draw_columns(0, (float)TOP_COL_Y, TOP_COL_W);/draw_columns(2, (float)TOP_COL_Y, TOP_COL_W);/'
plant bottom-starts-at-the-wrong-stat 's/draw_columns(PER_SCREEN, (float)BOT_COL_Y, BOT_COL_W);/draw_columns(PER_SCREEN - 2, (float)BOT_COL_Y, BOT_COL_W);/'
plant columns-stop-short           's/#define COL_WIN_H (ROWS \* ROW_H + 2 \* PAD)/#define COL_WIN_H (ROWS * ROW_H)/'
plant hint-bar-missing             's/^  ui_window(MARGIN, BOT_BAR_Y, 320 - 2 \* MARGIN, 240 - BOT_BAR_Y - MARGIN, WIN_NORMAL);/  (void)0;/'
plant stripes-on-the-even-rows     's/if (row & 1) rr_rect/if (!(row \& 1)) rr_rect/'
plant any-key-leaves               's/if (b != BTN_CANCEL) return false;/if (0) return false;/'
plant a-tap-on-the-rows-leaves     's/if (y < BOT_BAR_Y) return false;/if (0) return false;/'
plant play-time-ignores-the-clock  's/const uint32_t play = S.args.play_seconds ? S.args.play_seconds() : S.args.sys->gstats.play_time;/const uint32_t play = S.args.sys->gstats.play_time;/'
plant leaves-more-than-once        's/^  S.left = true;/  S.left = false;/'
plant header-without-name          's/i18n_t(S.header, sizeof S.header, "gameStatsUiHandler:stats", "username", guest, NULL);/i18n_t(S.header, sizeof S.header, "gameStatsUiHandler:stats", "username", "", NULL);/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

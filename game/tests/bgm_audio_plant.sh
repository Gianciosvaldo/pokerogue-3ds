#!/bin/sh
# Enable Audio and Uninterrupted Music in the music: show bgmtest can fail. Each plant changes one line of a copy of source/bgm_player.c or source/bgm.c, rebuilds
# bgmtest with it and runs it; every copy must fail (a non-zero exit).
# Usage: tests/bgm_audio_plant.sh   (from any folder; ONLY="name name" runs just those plants)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/bgm-audio-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  FILE=$1; VAR=$2; NAME=$3; EXPR=$4
  case " ${ONLY:-$NAME} " in *" $NAME "*) ;; *) return 0;; esac
  cp "$HERE/../source/$FILE" "$WORK/$FILE"
  sed -i "$EXPR" "$WORK/$FILE"
  n=$(diff "$HERE/../source/$FILE" "$WORK/$FILE" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" "$VAR=$WORK/$FILE" BGM_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-120)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
P=bgm_player.c; PV=BGM_PLAYER; B=bgm.c; BV=BGM_SCENES
plant $P $PV audio-play-ignored         's/  if (!gset_audio_enabled()) { \/\* upstream.s AudioManager.playBgm returns null.*/  if (false) {/'
plant $P $PV audio-off-keeps-playing    '/gset_audio_enabled()) { \/\* upstream/,+1s/    stop_player();/    ;/'
plant $P $PV want-not-kept              's/^  snprintf(P.want, sizeof P.want, "%s", name ? name : "");/  ;/'
plant $P $PV audio-change-ignored       's/^  if (audio != P.audio_was) {.*/  if (false) {/'
plant $P $PV audio-on-no-resume         's/^    } else if (P.want\[0\]) {/    } else if (false) {/'
plant $B $BV  lock-ignored              's/^static bool locked(void) { return W.in_run \&\& gset_uninterrupted_bgm(); }/static bool locked(void) { return false; }/'
plant $B $BV  lock-outside-runs         's/^static bool locked(void) { return W.in_run \&\& gset_uninterrupted_bgm(); }/static bool locked(void) { return gset_uninterrupted_bgm(); }/'
plant $B $BV  lock-always               's/^static bool locked(void) { return W.in_run \&\& gset_uninterrupted_bgm(); }/static bool locked(void) { return W.in_run; }/'
plant $B $BV  lock-keeps-battle-track   's/^  if (locked()) { \/\* playBgm: the biome.s track.*/  if (false) {/'
plant $B $BV  lock-mystery-plays        's/^  if (locked()) return; \/\* the encounter.s own track.*/  if (false) return;/'
plant $B $BV  lock-victory-plays        's/^  if (locked()) return; \/\* the victory music may not replace the biome.s \*\//  if (false) return;/'
plant $B $BV  lock-boss-fades           's/^  if (!locked()) bgm_fade_out(2000);/  bgm_fade_out(2000);/'
plant $B $BV  boss-never-fades          's/^  if (!locked()) bgm_fade_out(2000);/  if (false) bgm_fade_out(2000);/'
plant $B $BV  run-end-held-by-lock      's/^void bgm_on_run_end(bool clear) { bgm_fade_out(clear/void bgm_on_run_end(bool clear) { if (locked()) return; bgm_fade_out(clear/'
plant $B $BV  title-keeps-run           '/^void bgm_on_title/,+2s/  W.in_run = false;/  ;/'
plant $B $BV  starter-keeps-run         '/^void bgm_on_starter_select/,+2s/  W.in_run = false;/  ;/'
plant $B $BV  wave-not-in-run           's/^  W.in_run = true;$/  W.in_run = false;/'
plant $B $BV  settings-tick-never       's/^  if (now == W.lock_was) return;/  return;/'
plant $B $BV  settings-tick-always      's/^  if (now == W.lock_was) return;/  if (false) return;/'
plant $B $BV  settings-tick-no-fade     's/^  if (track \&\& \*track) bgm_play_faded(track, 500, 750);/  if (track \&\& *track) bgm_play(track);/'
plant $B $BV  settings-tick-outside-run 's/^  if (!W.in_run || !W.run) return;/  if (!W.run) return;/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

#!/bin/sh
# The music's volume follows the Settings: show bgmtest can fail. Each plant changes one line of a copy of source/bgm_player.c, rebuilds bgmtest with it and
# runs it; every copy must fail (a non-zero exit).
# Usage: tests/bgm_volume_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/bgm-volume-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/bgm_player.c" "$WORK/bgm_player.c"
  sed -i "$EXPR" "$WORK/bgm_player.c"
  n=$(diff "$HERE/../source/bgm_player.c" "$WORK/bgm_player.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" BGM_PLAYER="$WORK/bgm_player.c" BGM_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-120)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
plant gain-ignored               's/^static void set_volume(float fade) { snd_bgm_volume(fade \* gset_music_gain()); }/static void set_volume(float fade) { snd_bgm_volume(fade); }/'
plant gain-without-fade          's/^static void set_volume(float fade) { snd_bgm_volume(fade \* gset_music_gain()); }/static void set_volume(float fade) { (void)fade; snd_bgm_volume(gset_music_gain()); }/'
plant gain-is-sound-effects      's/^static void set_volume(float fade) { snd_bgm_volume(fade \* gset_music_gain()); }/static void set_volume(float fade) { snd_bgm_volume(fade * gset_sound_gain()); }/'
plant gain-added-to-fade         's/^static void set_volume(float fade) { snd_bgm_volume(fade \* gset_music_gain()); }/static void set_volume(float fade) { snd_bgm_volume(fade + gset_music_gain() - 1.0f); }/'
plant refresh-does-nothing       's/^void bgm_refresh_volume(void) { set_volume(.*/void bgm_refresh_volume(void) {}/'
plant refresh-ignores-fade       's/^void bgm_refresh_volume(void) { set_volume(.*/void bgm_refresh_volume(void) { set_volume(1.0f); }/'
plant refresh-fade-inverted      's/^void bgm_refresh_volume(void) { set_volume(.*/void bgm_refresh_volume(void) { set_volume(P.fading \&\& P.fade_ms > 0 ? P.fade_t \/ P.fade_ms : 1.0f); }/'
plant refresh-always-fading      's/^void bgm_refresh_volume(void) { set_volume(.*/void bgm_refresh_volume(void) { set_volume(1.0f - P.fade_t \/ (P.fade_ms > 0 ? P.fade_ms : 1.0f)); }/'
plant fade-tick-ignores-gain     's/^  set_volume(1.0f - P.fade_t \/ P.fade_ms);/  snd_bgm_volume(1.0f - P.fade_t \/ P.fade_ms);/'
plant stop-does-not-reset        '36s/^  set_volume(1.0f);/  ;/'
plant stop-resets-without-gain   '36s/^  set_volume(1.0f);/  snd_bgm_volume(1.0f);/'
plant asked-again-keeps-fade     '53s/^      set_volume(1.0f);/      ;/'
plant asked-again-without-gain   '53s/^      set_volume(1.0f);/      snd_bgm_volume(1.0f);/'
plant new-track-keeps-fade       '59s/^  set_volume(1.0f);/  ;/'
plant new-track-without-gain     '59s/^  set_volume(1.0f);/  snd_bgm_volume(1.0f);/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

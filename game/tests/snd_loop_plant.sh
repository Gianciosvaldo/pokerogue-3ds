#!/bin/sh
# The sound code's looping voices: show snd_loop_test can fail. Each plant changes one thing in a copy of assets-pipeline/app-src/source/snd.c, rebuilds
# snd_loop_test with it and runs it; every copy must fail (a non-zero exit, or an ASan/UBSan report).
# Usage: tests/snd_loop_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
SRC="$HERE/../../assets-pipeline/app-src/source/snd.c"
WORK=${WORK:-/tmp/snd-loop-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; OLD=$2; NEW=$3
  cp "$SRC" "$WORK/snd.c"
  python3 -I - "$WORK/snd.c" "$OLD" "$NEW" <<'PY' || { echo "$NAME: the change didn't apply exactly once"; exit 2; }
import sys
p, old, new = sys.argv[1:4]
s = open(p).read()
if s.count(old) != 1:
    sys.exit(1)
open(p, "w").write(s.replace(old, new))
PY
  make -s -C "$HERE" SND_LOOP_C="$WORK/snd.c" SND_LOOP_OUT="$WORK/t" "$WORK/t" >"$WORK/build.txt" 2>&1 || { echo "$NAME: the changed copy doesn't build"; tail -5 "$WORK/build.txt"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(grep -m1 'FAIL\|ERROR\|runtime error' "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
plant not-looping            'lv->wb[c].looping = true;' 'lv->wb[c].looping = false;'
plant not-pinned             'e->playing++; /* held: the cache must not evict a sound that is playing */' '/* not held */'
plant never-unpinned         '  lv->src->playing--;
  memset(lv, 0, sizeof *lv);' '  memset(lv, 0, sizeof *lv);'
plant loop-channels-overlap  '#define LOOP_CH0 (SFX_CH0 + SFX_VOICES)' '#define LOOP_CH0 (SFX_CH0 + SFX_VOICES - 2)'
plant loop-channels-shifted  '#define LOOP_CH0 (SFX_CH0 + SFX_VOICES)' '#define LOOP_CH0 (SFX_CH0 + SFX_VOICES + 2)'
plant mono-one-side          '      mix[0] = mix[1] = g_sfx_vol * lv->vol;
    else
      mix[c] = g_sfx_vol * lv->vol;
    ndspChnSetMix(LOOP_CH0' '      mix[0] = g_sfx_vol * lv->vol;
    else
      mix[c] = g_sfx_vol * lv->vol;
    ndspChnSetMix(LOOP_CH0'
plant mono-ignores-sfx-vol   '      mix[0] = mix[1] = g_sfx_vol * lv->vol;
    else
      mix[c] = g_sfx_vol * lv->vol;
    ndspChnSetMix(LOOP_CH0' '      mix[0] = mix[1] = lv->vol;
    else
      mix[c] = g_sfx_vol * lv->vol;
    ndspChnSetMix(LOOP_CH0'
plant stereo-ignores-sfx-vol '      mix[c] = g_sfx_vol * lv->vol;
    ndspChnSetMix(LOOP_CH0' '      mix[c] = lv->vol;
    ndspChnSetMix(LOOP_CH0'
plant stereo-same-side       '      mix[c] = g_sfx_vol * lv->vol;
    ndspChnSetMix(LOOP_CH0' '      mix[0] = g_sfx_vol * lv->vol;
    ndspChnSetMix(LOOP_CH0'
plant sfx-volume-no-remix    '  for (int h = 0; h < SND_LOOPS; h++) loop_mix(h);
}' '}'
plant volume-not-applied     '  g_loops[h].vol = volume < 0 ? 0 : volume;
  loop_mix(h);' '  g_loops[h].vol = volume < 0 ? 0 : volume;'
plant volume-not-clamped     '  g_loops[h].vol = volume < 0 ? 0 : volume;' '  g_loops[h].vol = volume;'
plant start-not-clamped      '  lv->vol = volume < 0 ? 0 : volume;' '  lv->vol = volume;'
plant start-without-mix      '  loop_mix(h);
  for (int c = 0; c < e->channels; c++) ndspChnWaveBufAdd(LOOP_CH0' '  for (int c = 0; c < e->channels; c++) ndspChnWaveBufAdd(LOOP_CH0'
plant stop-clears-nothing    '  for (int c = 0; c < lv->src->channels; c++) ndspChnWaveBufClear(LOOP_CH0 + 2 * h + c);' '  ;'
plant stop-clears-one-channel '  for (int c = 0; c < lv->src->channels; c++) ndspChnWaveBufClear(LOOP_CH0 + 2 * h + c);' '  ndspChnWaveBufClear(LOOP_CH0 + 2 * h);'
plant stop-twice-crashes     '  if (!g_ready || h < 0 || h >= SND_LOOPS || !g_loops[h].src) return;
  loop_voice* lv = &g_loops[h];
  for' '  if (!g_ready || h < 0 || h >= SND_LOOPS) return;
  loop_voice* lv = &g_loops[h];
  for'
plant stop-handle-unchecked  '  if (!g_ready || h < 0 || h >= SND_LOOPS || !g_loops[h].src) return;
  loop_voice* lv = &g_loops[h];
  for' '  if (!g_ready || !g_loops[h].src) return;
  loop_voice* lv = &g_loops[h];
  for'
plant exit-leaves-channels   '  for (int c = 0; c < 2 * SND_LOOPS; c++) ndspChnWaveBufClear(LOOP_CH0 + c);' '  ;'
plant exit-keeps-handles     '  memset(g_loops, 0, sizeof g_loops);' '  ;'
plant wrong-length           '    lv->wb[c].nsamples = e->samples;' '    lv->wb[c].nsamples = e->samples - 1;'
plant wrong-rate             '    ndspChnSetRate(ch, (float)e->rate);
    ndspChnSetFormat(ch, NDSP_FORMAT_MONO_ADPCM);
    ndspChnSetAdpcmCoefs(ch, (u16*)e->ch[c].coefs);
    lv->ctx' '    ndspChnSetRate(ch, (float)e->rate * 2);
    ndspChnSetFormat(ch, NDSP_FORMAT_MONO_ADPCM);
    ndspChnSetAdpcmCoefs(ch, (u16*)e->ch[c].coefs);
    lv->ctx'
plant start-index-missing    '    lv->ctx[c].index = e->mem[c * e->per_chan];' '    ;'
plant both-channels-same-data '    lv->wb[c].data_adpcm = e->mem + c * e->per_chan;' '    lv->wb[c].data_adpcm = e->mem;'
plant always-first-handle    '    if (!g_loops[i].src) {
      h = i;' '    if (1) {
      h = i;'
plant no-handle-limit        '  if (h < 0) return -1;
  sfx_entry* e = sfx_get(key);' '  if (h < 0) h = 0;
  sfx_entry* e = sfx_get(key);'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

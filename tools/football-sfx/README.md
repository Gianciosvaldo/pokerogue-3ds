# Football sounds from lorenzo's synth recipes

The football match and menu sounds are lorenzo's own: the synth recipes of his ALL-22 BOWL audio team (`recipes/audio-synth.js`, `recipes/audio-sfx.js`,
copied unchanged from the files he sent on 2026-12-10), rendered to short WAVs. The 3DS cannot run Web Audio, so they are rendered offline
and packed like his JoJo audio: `sd-builder/extra-audio/se/football/<name>.wav` becomes `audio/se/football/<name>` in `snd.pak`
(`build_sd.py --extra-audio`), and `football-core/src/football_sound.c` plays them (with the old upstream sounds as fallback).

```
node tools/football-sfx/render.mjs          # Playwright's Chromium + ffmpeg; rewrites the WAVs and rendered.json
python3 tools/football-sfx/check.py         # stdlib only; CI runs it with --guards
```

- `manifest.mjs` says which recipe, with which arguments, makes each file. A recipe is called with the arguments his own header names (hit power,
  flight time, kick kind); the choices that are not his are listed at the top of the file.
- `render.mjs` plays each recipe through his `Synth` (the same graph his game uses: master level, limiter, soft clip, the stadium echo) in
  Chromium's `OfflineAudioContext`, stereo at 48 kHz, resamples to 32 kHz (the pack's cap for effects), cuts the silence before and after, fades the
  end, and saves 16-bit WAV (mono when both channels are the same). **One uniform +6 dB (`MAKEUP_DB`)** is added to all of them: his mixer leaves
  even his loudest effect at -9 dBFS, and the 3DS plays them beside upstream's music and sounds without his mixer. The balance between his sounds
  is exactly his. If they turn out too loud or too quiet on a console, change that one number and render again.
- The render is reproducible to within 1 LSB (the browser's float arithmetic), not bit for bit, so CI does not re-render. `rendered.json` records a
  hash of the inputs and of every file; `check.py` fails if an input changed without a new render, a file was edited or is missing or is not
  listed, or a file is silent, clipping, too long or not 16-bit 32 kHz.
- Not rendered: every recipe that plays a sample from his sample bank (`hut`, `oof`, `hah`, `whistle`, `horn`, `swell`, the crowd's `babble`,
  `roar`, `claps`, `cheer`, `ooh`, `aww`, `chant`, the drum and timpani samples). The bank is built by another file of his that was not sent. His music
  (`audio-music.js`) and crowd model (`audio-crowd.js`) are not in the repo yet: they need that bank, and the crowd's loops need a looping effect
  voice in `snd.c`, which has none.

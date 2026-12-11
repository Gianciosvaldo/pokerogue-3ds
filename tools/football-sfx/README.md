# Football sounds from lorenzo's synth recipes

The football match and menu sounds are lorenzo's own: the synth recipes of his ALL-22 BOWL audio team (`recipes/audio-synth.js`, `recipes/audio-sfx.js`, and from 2026-12-11 `recipes/audio-bank.js`,
copied unchanged from the files he sent), rendered to short WAVs. The 3DS cannot run Web Audio, so they are rendered offline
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
- His sample bank (`recipes/audio-bank.js`, sent 2026-12-11: drums, voices, whistle, horn, the crowd) is rendered first by his own `renderBank`,
  as his game does at start-up, with the same seeds. The recipes that play bank samples (`whistle`, `horn`) get it through the Synth's `bank`
  and come out like any recipe (stereo 48 kHz through his graph, 32 kHz, +6 dB). `BANK_SOUNDS` in the manifest are bank samples written out
  as they are: his rate (22.05 kHz), mono, his normalization, no boost (the game plays the crowd at levels set in
  `football-core/src/football_sound.c`, see the comment there). `trim_db` in an entry lowers one sound after the uniform +6 dB (the whistle and
  the horns would clip otherwise: their loudest peaks would be -0.2 and 0 dBFS); a render matching a committed file to within 1 LSB keeps the
  committed file, so rendering again changes only what an edit changed.
- The crowd's three loops (`BANK_SOUNDS` with `loop: true`: `crowd_murmur`, `crowd_roar`, `crowd_claps`) are his `babble`, `roar` and `claps` as his "wide" layer: two copies half a loop
  apart, panned to -0.6 and +0.6 with equal power (0.951 and 0.309), written as one stereo 22.05 kHz file; the first and last 48 frames fade (sin^2) from and to exactly 0 so the loop wraps from silence to silence
  (the DSP's ADPCM decoder may or may not carry its history over the wrap, and with both ends at 0 it does not matter). `check.py` checks that a loop is stereo and that its last sample runs into
  its first without a jump. They are played by `snd_loop_*` in the game's sound code, driven by `football-core/src/football_crowd.c`, a C port of his `recipes/audio-crowd.js` (unchanged, as he sent it).
- `node tools/football-sfx/crowd-reference.mjs` runs his real `Crowd` class (its audio graph replaced by recorders) over five scripted scenarios and writes
  `football-core/tests/crowd_reference.txt`; `--check` (CI) fails when the committed file is not what his class makes. `football-core/tests/crowd_test.c` compares the C port with it tick by tick.
- Not rendered: the bank's drums and voices (`hut`, `set`, `oof`, `hah`: the players are Pokemon), the chant and `swell`, his pink-noise bed and brown-noise rumble layers (the crowd model leaves them out).
  His music (`audio-music.js`) is not in the repo: the original soundtrack stays.

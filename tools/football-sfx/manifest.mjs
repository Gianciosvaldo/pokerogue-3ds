// What gets rendered: one entry per WAV in sd-builder/extra-audio/se/football/ (the SD builder packs it as audio/se/football/<name>).
// Every entry is lorenzo's own recipe from recipes/audio-sfx.js (his ALL-22 BOWL audio team's files, copied unchanged), called with the
// arguments his header names: hit power, flight time, kick kind. Nothing here is a new sound; an entry only picks which recipe(s) and
// which argument. `len` is how many seconds to render (the echo tail included); the silence after the sound is cut afterwards.
//
// Two kinds of entry. SOUNDS are his recipes (recipes/audio-sfx.js) played through his Synth graph. BANK_SOUNDS are his sample bank entries
// (recipes/audio-bank.js, the file that builds the drums, the voices, the whistle and horn samples and the crowd) written out as they are: his bank
// sample at its own rate, mono, normalized exactly as his game normalizes it. The crowd is mixed at play time by the game, at levels in the C
// code (football-core/src/football_sound.c), so a crowd sample keeps his level here and is not boosted like the recipes are.
//
// Choices that are mine, not his (the C side, football-core/src/football_sound.c, says which event plays which file):
//  - hit power 60 is his default (hit() without a power); 100 is "big" (above his BIG = 95, so the helmet clacks and the crunch join).
//  - a throw's flight time is quantized to three renders (0.45 / 0.75 / 1.1 s) because a recording has one length. Measured on the engine
//    (40 simulated games, every pass play, 1,212 passes): 0.25..1.33 s, median 0.70, a third under 0.60 and a quarter over 0.90.
//  - a kick's hang time is the engine's own mean for its kind (the same games): field goal 1.5 s (extra point 1.48), punt 3.1 s, kickoff 3.8 s.
//  - bounce count: 2 for an incomplete pass, 4 (his default) for a loose ball.
//  - the end of the game is his whistle recipe with three blasts, the last one long (his `whistle` takes n and long; his header does not say how many
//    the end of a game gets). His stadium `horn` is the touchdown's, and his quarterHorn (his header: "the horn, lower and shorter") the end of a quarter.
import * as fx from "./recipes/audio-sfx.js";

// The bank samples the entries below need (audio-bank.js renders them once, as his game does at start-up).
export const BANK_NAMES = ["whistle", "whistleLong", "horn", "cheer", "ooh", "aww", "babble", "roar", "claps"];
export const RENDER_RATE = 48000; // rendered at a normal browser rate, then resampled to the game's 32 kHz
export const SOUNDS = [
  // ---- the match ----
  { name: "snap", len: 0.6, build: (s) => { fx.snapPop(s); fx.lineCrash(s); } }, // the center's pop + the line's pads at the snap
  { name: "throw_short", len: 1.0, build: (s) => fx.throwZip(s, { dur: 0.45 }) },
  { name: "throw_medium", len: 1.2, build: (s) => fx.throwZip(s, { dur: 0.75 }) },
  { name: "throw_long", len: 1.6, build: (s) => fx.throwZip(s, { dur: 1.1 }) },
  { name: "kick_field_goal", len: 3.2, build: (s) => { fx.kick(s, { kind: "fg" }); fx.ballFlight(s, { dur: 1.5 }); } }, // also the extra point
  { name: "kick_punt", len: 4.8, build: (s) => { fx.kick(s, { kind: "punt" }); fx.ballFlight(s, { dur: 3.1 }); } },
  { name: "kick_off", len: 5.6, build: (s) => { fx.kick(s, { kind: "kickoff" }); fx.ballFlight(s, { dur: 3.8 }); } },
  { name: "catch", len: 0.6, build: (s) => fx.catchThump(s) },
  { name: "interception", len: 0.6, build: (s) => fx.catchThump(s, { hard: true }) },
  { name: "incomplete", len: 1.2, build: (s) => fx.bounce(s, { n: 2 }) },
  { name: "loose_ball", len: 2.2, build: (s) => fx.bounce(s, { n: 4 }) }, // a fumble, a muff
  { name: "juke", len: 0.6, build: (s) => fx.juke(s) },
  { name: "dive", len: 0.6, build: (s) => fx.whoosh(s) },
  { name: "tackle", len: 1.0, build: (s) => fx.hit(s, { power: 60 }) },
  { name: "hit_big", len: 1.6, build: (s) => fx.hit(s, { power: 100 }) }, // a sack, a blocked kick
  { name: "first_down", len: 3.0, build: (s) => fx.chime(s) },
  { name: "score", len: 3.6, build: (s) => fx.goodDing(s) }, // a kick that is good
  { name: "no_good", len: 2.6, build: (s) => fx.noGood(s) },
  // ---- the stadium (his bank samples through his recipes) ----
  // trim_db: his whistle sample is among the loudest things in his mixer (his recipe plays it at 0.55 and the stadium echo adds to it): with the uniform
  // +6 dB it would peak at -0.2 dBFS, so it is lowered by 3 dB to sit with the others (their loudest peak is -3 dBFS).
  { name: "whistle_final", len: 3.0, trim_db: -3, build: (s) => fx.whistle(s, { n: 3, long: true }) }, // the end of the game
  // his horn is a driven power chord: with the +6 dB it would peak at 0 dBFS (his quarter horn at -1.4), so both are lowered by 4 dB
  { name: "horn", len: 3.4, trim_db: -4, build: (s) => fx.horn(s) }, // a touchdown
  { name: "horn_quarter", len: 2.4, trim_db: -4, build: (s) => fx.quarterHorn(s) }, // the end of a quarter (the same 4 dB, so the two horns keep his balance)
  // ---- football menus ----
  { name: "ui_move", len: 0.6, build: (s) => fx.blip(s) },
  { name: "ui_choose", len: 1.2, build: (s) => fx.select(s) },
  { name: "ui_back", len: 1.0, build: (s) => fx.back(s) },
  { name: "ui_error", len: 0.6, build: (s) => fx.error(s) },
  { name: "ui_lock", len: 1.4, build: (s) => fx.lock(s) }, // a draft pick locked in
  { name: "ui_pause", len: 0.8, build: (s) => fx.pauseIn(s) },
  { name: "ui_resume", len: 0.8, build: (s) => fx.pauseOut(s) },
];

// The crowd's samples, as his bank makes them (name = the WAV, bank = his sample). A `loop` entry is one of his three seamless crowd loops (murmur,
// roar, claps): his game plays each as two copies half a loop apart, panned left and right (a "wide" layer); a WAV has no two voices, so the two
// copies are mixed into one stereo file the same way (copy A at pan -0.6, copy B, half a loop later, at +0.6, equal-power), and the game plays it
// in a loop. Nothing is cut: the loop is his, sample for sample, and a stereo file is as long as the loop.
export const BANK_SOUNDS = [
  { name: "crowd_murmur", bank: "babble", loop: true },
  { name: "crowd_roar", bank: "roar", loop: true },
  { name: "crowd_claps", bank: "claps", loop: true },
  { name: "crowd_cheer", bank: "cheer" },
  { name: "crowd_ooh", bank: "ooh" },
  { name: "crowd_aww", bank: "aww" },
];

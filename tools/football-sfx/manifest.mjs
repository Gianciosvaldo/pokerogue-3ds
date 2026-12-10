// What gets rendered: one entry per WAV in sd-builder/extra-audio/se/football/ (the SD builder packs it as audio/se/football/<name>).
// Every entry is lorenzo's own recipe from recipes/audio-sfx.js (his ALL-22 BOWL audio team's files, copied unchanged), called with the
// arguments his header names: hit power, flight time, kick kind. Nothing here is a new sound; an entry only picks which recipe(s) and
// which argument. `len` is how many seconds to render (the echo tail included); the silence after the sound is cut afterwards.
//
// Choices that are mine, not his (the C side, football-core/src/football_sound.c, says which event plays which file):
//  - hit power 60 is his default (hit() without a power); 100 is "big" (above his BIG = 95, so the helmet clacks and the crunch join).
//  - a throw's flight time is quantized to three renders (0.45 / 0.75 / 1.1 s) because a recording has one length. Measured on the engine
//    (40 simulated games, every pass play, 1,212 passes): 0.25..1.33 s, median 0.70, a third under 0.60 and a quarter over 0.90.
//  - a kick's hang time is the engine's own mean for its kind (the same games): field goal 1.5 s (extra point 1.48), punt 3.1 s, kickoff 3.8 s.
//  - bounce count: 2 for an incomplete pass, 4 (his default) for a loose ball.
import * as fx from "./recipes/audio-sfx.js";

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
  // ---- football menus ----
  { name: "ui_move", len: 0.6, build: (s) => fx.blip(s) },
  { name: "ui_choose", len: 1.2, build: (s) => fx.select(s) },
  { name: "ui_back", len: 1.0, build: (s) => fx.back(s) },
  { name: "ui_error", len: 0.6, build: (s) => fx.error(s) },
  { name: "ui_lock", len: 1.4, build: (s) => fx.lock(s) }, // a draft pick locked in
  { name: "ui_pause", len: 0.8, build: (s) => fx.pauseIn(s) },
  { name: "ui_resume", len: 0.8, build: (s) => fx.pauseOut(s) },
];

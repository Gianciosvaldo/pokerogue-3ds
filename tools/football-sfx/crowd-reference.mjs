// What lorenzo's own crowd model does, number by number, so football-core's C port can be checked against it.
//
//   node tools/football-sfx/crowd-reference.mjs            writes football-core/tests/crowd_reference.txt
//   node tools/football-sfx/crowd-reference.mjs --check    fails when the committed file is not what his model makes now (CI runs this)
//
// It runs the real `Crowd` class from recipes/audio-crowd.js (unchanged, as he sent it) with its Web Audio graph replaced by recorders: update() is
// the whole model (the excitement `ex` rising at 0.12 s and falling at 0.7 s, the impulse `imp` and its decay, the three layer levels in 1 dB steps and
// how fast each follows its step). Each scenario is a list of timed calls to the same methods his game calls (base, drive, pump), ticked at 15 Hz as
// his game does. Per tick the file has: ex, imp, impTau, the three layer levels in dB steps (-99 = silent), and the three layers' smoothed gains as the
// audio parameter would have them (setTargetAtTime followed exactly). Not covered, because they are audio-graph or random in his game: the breathing
// LFOs, the roar's filter, the noise bed and rumble, the fan whistles and the chant, the muffled filter.
import { copyFileSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const OUT = join(HERE, "..", "..", "football-core", "tests", "crowd_reference.txt");
const DT = 1 / 15;

// The recipes are plain .js files with import/export: copy them as .mjs so any Node version reads them as modules.
const tmp = mkdtempSync(join(tmpdir(), "crowd-ref-"));
copyFileSync(join(HERE, "recipes", "audio-synth.js"), join(tmp, "audio-synth.mjs"));
writeFileSync(join(tmp, "audio-crowd.mjs"), readFileSync(join(HERE, "recipes", "audio-crowd.js"), "utf8").replace('"./audio-synth.js"', '"./audio-synth.mjs"'));
const { Crowd } = await import(pathToFileURL(join(tmp, "audio-crowd.mjs")).href);
rmSync(tmp, { recursive: true, force: true });

// An AudioParam that only records setTargetAtTime and follows it exactly: value(t) = target + (v0 - target) * exp(-(t - t0) / tau).
class Param {
  constructor(clock) { this.clock = clock; this.v0 = 0; this.t0 = 0; this.target = 0; this.tau = 1; }
  value(t = this.clock.t) { return this.tau > 0 ? this.target + (this.v0 - this.target) * Math.exp(-(t - this.t0) / this.tau) : this.target; }
  cancelScheduledValues() {}
  setTargetAtTime(v, t, tau) { this.v0 = this.value(t); this.t0 = t; this.target = v; this.tau = tau; }
}

// Scenarios: [time in seconds, method, ...args], plus how long to run. The numbers are not his game's (its caller was not sent): they exercise every
// branch of the model (rising, falling, the impulse cap, the long impulse decay, a second impulse on top of the first, the target cap, silence).
const SCENARIOS = {
  quiet: { seconds: 12, calls: [] },
  touchdown: { seconds: 20, calls: [[0, "set", "base", 0.25], [2, "pump", 1.4, 2.6], [9, "pump", 0.6, 1.4]] },
  drive: { seconds: 20, calls: [[0, "set", "base", 0.2], [1, "set", "drive", 0.12], [4, "set", "drive", 0.3], [7, "pump", 0.45, 1.4], [9, "set", "drive", 0], [12, "set", "base", 0.35], [16, "set", "base", 0.2]] },
  stacked: { seconds: 24, calls: [[0, "set", "base", 0.3], [1, "pump", 0.9, 1.8], [1.4, "pump", 0.9, 1.8], [1.8, "pump", 0.9, 2.6], [2.2, "pump", 0.9, 1.0], [10, "pump", 0.35, 1.3], [10.5, "pump", 0.35, 1.3], [11, "pump", 0.1, 1.0], [18, "set", "base", 0], [18, "set", "drive", 0]] },
  murmur: { seconds: 16, calls: [[0, "set", "base", 0.05], [3, "set", "base", 0.5], [6, "set", "base", 0.9], [9, "set", "base", 0.3], [12, "set", "base", 0.2]] },
};

function run(name, sc) {
  const clock = { t: 0 };
  const p = () => new Param(clock);
  const synth = { ctx: { currentTime: 0 }, rand: () => 0.999999, bank: { get: () => ({}) } }; // rand never below the fan whistle's chance
  const crowd = new Crowd(synth);
  const g = { murmur: p(), roar: p(), claps: p(), bed: p(), rumble: p() };
  crowd.layers = { murmur: { g: { gain: g.murmur } }, roar: { g: { gain: g.roar }, f: { frequency: p() } }, claps: { g: { gain: g.claps } }, bed: { g: { gain: g.bed }, f: { frequency: p() } }, rumble: { g: { gain: g.rumble } } };
  crowd.lastT = 0;
  const lines = [];
  const calls = sc.calls.map(([t, ...rest]) => ({ t, rest })).sort((a, b) => a.t - b.t);
  let next = 0;
  const ticks = Math.round(sc.seconds / DT);
  for (let n = 1; n <= ticks; n++) {
    const t = n * DT;
    clock.t = t;
    synth.ctx.currentTime = t;
    // the layers' smoothed gains at this instant, before this tick moves their targets
    const gains = [g.murmur.value(t), g.roar.value(t), g.claps.value(t)];
    while (next < calls.length && calls[next].t <= t + 1e-9) {
      const [kind, a, b] = calls[next++].rest;
      if (kind === "pump") crowd.pump(a, b); else crowd[a] = b;
    }
    crowd.update();
    const q = ["murmur", "roar", "claps"].map((k) => (crowd.last[k] === undefined ? -99 : crowd.last[k]));
    lines.push([name, n, t.toFixed(6), crowd.ex.toFixed(6), crowd.imp.toFixed(6), crowd.impTau.toFixed(3), ...q, ...gains.map((v) => v.toFixed(6))].join(" "));
  }
  return lines;
}

const out = ["# Made by tools/football-sfx/crowd-reference.mjs from recipes/audio-crowd.js (lorenzo's Crowd class); football-core/tests/crowd_test.c compares the C port with it.",
  "# scenario tick seconds ex imp impTau murmur_dB roar_dB claps_dB murmur_gain roar_gain claps_gain  (ticks at 15 Hz; the gains are before the tick's own update)",
  "# call <scenario> <seconds> base|drive <value>  or  pump <amount> <tau>: what is told to the model before the tick at that time"];
for (const [name, sc] of Object.entries(SCENARIOS)) {
  for (const [t, kind, a, b] of sc.calls) out.push(kind === "pump" ? `call ${name} ${t.toFixed(6)} pump ${a.toFixed(6)} ${b.toFixed(6)}` : `call ${name} ${t.toFixed(6)} ${a} ${b.toFixed(6)}`);
  out.push(`# scenario ${name} runs ${sc.seconds} s`);
}
for (const [name, sc] of Object.entries(SCENARIOS)) out.push(...run(name, sc));
const text = out.join("\n") + "\n";

if (process.argv.includes("--check")) {
  const have = readFileSync(OUT, "utf8");
  if (have !== text) {
    console.error("football-core/tests/crowd_reference.txt is not what his Crowd class makes now: run node tools/football-sfx/crowd-reference.mjs");
    process.exit(1);
  }
  console.log(`crowd reference: the committed file matches his Crowd class (${out.length} lines)`);
} else {
  writeFileSync(OUT, text);
  console.log(`wrote ${OUT}: ${out.length} lines`);
}

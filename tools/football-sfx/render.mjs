#!/usr/bin/env node
// Renders lorenzo's football sound recipes (recipes/, manifest.mjs) to sd-builder/extra-audio/se/football/*.wav and writes rendered.json.
//
//   node tools/football-sfx/render.mjs            (needs Playwright's Chromium, ffmpeg)
//
// The recipes are Web Audio code, so they are rendered by the real thing: Chromium's OfflineAudioContext, through the same Synth graph his game
// plays them through (master level, limiter, soft clip, the stadium echo). Each sound is rendered stereo at 48 kHz, resampled to 32 kHz (the
// pack's cap for effects), the silence after it is cut, and it is saved as 16-bit WAV (mono when both channels are the same, as the builder would
// make it). The result is deterministic for one Chromium: every Synth starts from his own default seed.
//
// His sample bank (recipes/audio-bank.js: whistle, horn, the crowd, ...) is rendered first, by his own renderBank, the way his game does at start-up;
// the recipes that play bank samples (whistle, horn) get it through the Synth's `bank`, and the manifest's BANK_SOUNDS are bank samples written out as
// they are (his rate, mono, his normalization; no boost: the C side mixes them).
import { createRequire } from "node:module";
import { createHash } from "node:crypto";
import { spawnSync } from "node:child_process";
import { createServer } from "node:http";
import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const OUT = join(HERE, "..", "..", "sd-builder", "extra-audio", "se", "football");
const OUT_RATE = 32000;
// His mixer (master 0.74, limiter, soft clip) leaves his loudest effect, the field goal "ding", at -9 dBFS and the rest well under it. Every
// sound gets the same boost, so the loudest peaks near -3 dBFS and the balance between his sounds is exactly his. One number to change if
// they turn out too loud or too quiet on the console (then render again).
const MAKEUP_DB = 6;
const SILENCE = 16; // a sample this close to 0 (-66 dBFS) is silence, as in assets-pipeline/audio.py
const FADE = 64; // samples of fade-out at the cut, so the cut can never click
const INPUTS = ["manifest.mjs", "recipes/audio-bank.js", "recipes/audio-sfx.js", "recipes/audio-synth.js", "render.mjs"];

export function inputsHash() {
  const h = createHash("sha256");
  for (const f of [...INPUTS].sort()) h.update(f + "\0").update(readFileSync(join(HERE, f)));
  return h.digest("hex");
}

const PAGE = `<!doctype html><meta charset=utf-8><script type=module>
const { Synth } = await import("/recipes/audio-synth.js");
const { renderBank } = await import("/recipes/audio-bank.js");
const { SOUNDS, BANK_SOUNDS, BANK_NAMES, RENDER_RATE } = await import("/manifest.mjs");
const b64 = (f) => { const u = new Uint8Array(f.buffer, f.byteOffset, f.byteLength); let s = ""; for (let i = 0; i < u.length; i += 0x8000) s += String.fromCharCode.apply(null, u.subarray(i, i + 0x8000)); return btoa(s); };
window.renderAll = async () => {
  const out = [], bank = new Map(), failed = [];
  await renderBank(new OfflineAudioContext(1, 1, 44100), bank, BANK_NAMES, (name, buf, e) => { if (!buf) failed.push(name + ": " + e); });
  if (failed.length || BANK_NAMES.some((n) => !bank.has(n))) throw new Error("the sample bank failed: " + failed.join("; "));
  for (const b of BANK_SOUNDS) {
    const buf = bank.get(b.bank);
    out.push({ name: b.name, raw: true, loop: !!b.loop, rate: buf.sampleRate, l: b64(buf.getChannelData(0)) });
  }
  for (const snd of SOUNDS) {
    const oc = new OfflineAudioContext(2, Math.ceil(snd.len * RENDER_RATE), RENDER_RATE);
    const s = new Synth(oc, { bank });
    snd.build(s);
    const buf = await oc.startRendering();
    out.push({ name: snd.name, trim_db: snd.trim_db || 0, rate: buf.sampleRate, l: b64(buf.getChannelData(0)), r: b64(buf.getChannelData(1)), dropped: s.dropped, voices: s.created });
  }
  return out;
};
window.ready = true;
</script>`;

function serve() {
  const types = { ".js": "text/javascript", ".mjs": "text/javascript", ".html": "text/html" };
  const server = createServer((req, res) => {
    const url = new URL(req.url, "http://x").pathname;
    if (url === "/") { res.setHeader("content-type", "text/html"); res.end(PAGE); return; }
    if (!/^\/(manifest\.mjs|recipes\/[\w-]+\.js)$/.test(url)) { res.statusCode = 404; res.end(); return; }
    res.setHeader("content-type", types[url.slice(url.lastIndexOf("."))]);
    res.end(readFileSync(join(HERE, url.slice(1))));
  });
  return new Promise((ok) => server.listen(0, "127.0.0.1", () => ok(server)));
}

function wav(pcm, channels, rate = OUT_RATE) {
  const data = Buffer.from(pcm.buffer, pcm.byteOffset, pcm.byteLength), h = Buffer.alloc(44);
  h.write("RIFF", 0); h.writeUInt32LE(36 + data.length, 4); h.write("WAVEfmt ", 8); h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20);
  h.writeUInt16LE(channels, 22); h.writeUInt32LE(rate, 24); h.writeUInt32LE(rate * channels * 2, 28); h.writeUInt16LE(channels * 2, 32);
  h.writeUInt16LE(16, 34); h.write("data", 36); h.writeUInt32LE(data.length, 40);
  return Buffer.concat([h, data]);
}

function toGame(l64, r64, rate, trim_db) {
  const l = new Float32Array(Buffer.from(l64, "base64").buffer.slice(0)), r = new Float32Array(Buffer.from(r64, "base64").buffer.slice(0));
  const inter = new Float32Array(l.length * 2), gain = 10 ** ((MAKEUP_DB + trim_db) / 20);
  for (let i = 0; i < l.length; i++) { inter[2 * i] = l[i] * gain; inter[2 * i + 1] = r[i] * gain; }
  const p = spawnSync("ffmpeg", ["-v", "error", "-nostdin", "-f", "f32le", "-ar", String(rate), "-ac", "2", "-i", "pipe:0",
    "-ar", String(OUT_RATE), "-ac", "2", "-f", "s16le", "pipe:1"], { input: Buffer.from(inter.buffer), maxBuffer: 1 << 28 });
  if (p.status !== 0) throw new Error("ffmpeg: " + p.stderr);
  return new Int16Array(p.stdout.buffer.slice(p.stdout.byteOffset, p.stdout.byteOffset + p.stdout.length));
}

// A bank sample as it is: his buffer (mono, his rate, his normalization) to 16-bit. A loop becomes his "wide" layer: two copies of it, the second half a
// loop later, panned to -0.6 and +0.6 (equal power: 0.951 to the near side, 0.309 to the far one), as one stereo file. The pair is as loud as one copy
// (0.951^2 + 0.309^2 = 1); if its peak would pass 0.95 of full scale it is lowered to that, whole, and the lowering is recorded.
// The first and last 48 frames (2.2 ms) fade through sin^2 from and to exactly 0, so the loop wraps from silence to silence: the 3DS DSP's ADPCM
// decoder may keep its history across the wrap or restart it from zero (not known), and with both ends at 0 the two are the same sound.
const LOOP_FADE = 48;
const WIDE_NEAR = Math.cos(0.2 * Math.PI / 2), WIDE_FAR = Math.sin(0.2 * Math.PI / 2);
function rawPcm(l64, loop) {
  const f = new Float32Array(Buffer.from(l64, "base64").buffer.slice(0)), n = f.length, channels = loop ? 2 : 1;
  const v = new Float32Array(n * channels);
  if (loop) {
    for (let i = 0; i < n; i++) {
      const a = f[i], b = f[(i + (n >> 1)) % n];
      v[2 * i] = WIDE_NEAR * a + WIDE_FAR * b;
      v[2 * i + 1] = WIDE_FAR * a + WIDE_NEAR * b;
    }
    for (let j = 0; j < LOOP_FADE; j++) {
      const w = Math.sin(Math.PI / 2 * j / LOOP_FADE) ** 2;
      for (const i of [j, n - 1 - j]) { v[2 * i] *= w; v[2 * i + 1] *= w; }
    }
  } else v.set(f);
  let top = 0;
  for (let i = 0; i < v.length; i++) top = Math.max(top, Math.abs(v[i]));
  const k = top > 0.95 ? 0.95 / top : 1, pcm = new Int16Array(v.length);
  let peak = 0, sum = 0;
  for (let i = 0; i < v.length; i++) {
    const s = Math.max(-32768, Math.min(32767, Math.round(v[i] * k * 32768)));
    pcm[i] = s; peak = Math.max(peak, Math.abs(s)); sum += s * s;
  }
  return { pcm, channels, frames: n, lowered_db: k < 1 ? +(20 * Math.log10(k)).toFixed(2) : 0, peak_db: +(20 * Math.log10(peak / 32768)).toFixed(1), rms_db: +(10 * Math.log10(sum / v.length) - 90.3).toFixed(1) };
}

function finish(full) {
  // The silence in front (Chromium's compressor looks 6 ms ahead, so everything starts 6 ms late) and behind is cut; a fade ends the sound.
  const loud = (i) => Math.abs(full[2 * i]) > SILENCE || Math.abs(full[2 * i + 1]) > SILENCE, total = full.length / 2;
  let first = 0, last = total - 1;
  while (first < total && !loud(first)) first++;
  while (last > first && !loud(last)) last--;
  const st = full.slice(first * 2, (last + 1) * 2), n = st.length / 2;
  const keep = n + FADE; // the fade is added after the sound, so it never eats the tail
  const out = new Int16Array(keep * 2);
  out.set(st);
  let diff = 0, peak = 0, sum = 0;
  for (let i = 0; i < keep; i++) {
    const fade = i >= keep - FADE ? (keep - 1 - i) / FADE : 1;
    for (let c = 0; c < 2; c++) out[2 * i + c] = Math.round(out[2 * i + c] * fade);
    diff = Math.max(diff, Math.abs(out[2 * i] - out[2 * i + 1]));
    for (let c = 0; c < 2; c++) { const a = Math.abs(out[2 * i + c]); peak = Math.max(peak, a); sum += a * a; }
  }
  const mono = diff <= 2;
  let pcm;
  if (mono) { pcm = new Int16Array(keep); for (let i = 0; i < keep; i++) pcm[i] = out[2 * i]; } else pcm = out;
  return { pcm, channels: mono ? 1 : 2, frames: keep, peak_db: +(20 * Math.log10(peak / 32768)).toFixed(1), rms_db: +(10 * Math.log10(sum / (keep * 2)) - 90.3).toFixed(1) };
}

async function main() {
  const { chromium } = createRequire(import.meta.url)("playwright");
  const server = await serve(), browser = await chromium.launch();
  let rendered;
  try {
    const page = await browser.newPage();
    page.on("pageerror", (e) => { throw e; });
    await page.goto(`http://127.0.0.1:${server.address().port}/`);
    await page.waitForFunction("window.ready === true", null, { timeout: 30000 });
    rendered = await page.evaluate("window.renderAll()");
  } finally {
    await browser.close();
    server.close();
  }
  mkdirSync(OUT, { recursive: true });
  const sounds = {};
  for (const r of rendered) {
    if (r.dropped) throw new Error(`${r.name}: the synth dropped ${r.dropped} voices (cap)`);
    const rate = r.raw ? r.rate : OUT_RATE;
    const f = r.raw ? rawPcm(r.l, r.loop) : finish(toGame(r.l, r.r, r.rate, r.trim_db));
    if (f.peak_db > (r.raw ? -1 : -2)) throw new Error(`${r.name}: peak ${f.peak_db} dBFS (would clip)`); // his bank samples are normalized to 0.7..0.9
    let file = wav(f.pcm, f.channels, rate);
    // The browser's float arithmetic differs between runs by one step in a few samples: a committed file that this render matches to within 1 LSB stays,
    // so rendering again changes only what an edit changed.
    const old = join(OUT, r.name + ".wav");
    if (existsSync(old)) {
      const was = readFileSync(old);
      if (was.length === file.length && was.subarray(0, 44).equals(file.subarray(0, 44))) {
        let worst = 0;
        for (let i = 44; i < was.length; i += 2) worst = Math.max(worst, Math.abs(was.readInt16LE(i) - file.readInt16LE(i)));
        if (worst <= 1) file = was;
      }
    }
    writeFileSync(old, file);
    sounds[r.name] = { sha256: createHash("sha256").update(file).digest("hex"), bytes: file.length, rate, seconds: +(f.frames / rate).toFixed(3),
      channels: f.channels, peak_db: f.peak_db, rms_db: f.rms_db, ...(r.raw ? { bank: true, ...(r.loop ? { loop: true, lowered_db: f.lowered_db } : {}) } : { voices: r.voices }) };
    console.log(r.name.padEnd(16), `${(f.frames / rate).toFixed(2)} s`, `${f.channels}ch`, `${rate} Hz`, `peak ${f.peak_db} dB`, `rms ${f.rms_db} dB`, `${file.length} B`);
  }
  writeFileSync(join(HERE, "rendered.json"), JSON.stringify({ inputs_sha256: inputsHash(), rate: OUT_RATE, makeup_db: MAKEUP_DB, sounds }, null, 1) + "\n");
  console.log(`${rendered.length} sounds, ${Object.values(sounds).reduce((a, s) => a + s.bytes, 0)} bytes`);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) await main();

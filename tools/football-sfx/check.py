#!/usr/bin/env python3
"""Checks that the football sounds in sd-builder/extra-audio/se/football/ are the ones the recipes make.

    python3 tools/football-sfx/check.py            the check
    python3 tools/football-sfx/check.py --guards   the check, then proof that it fails on a changed recipe, an edited sound, a missing sound,
                                                   a sound nobody listed and a clipping one

Standard library only (render.mjs, which makes the sounds, needs Chromium and ffmpeg and is not run here: its output is reproducible only to
within 1 LSB, so CI compares what is committed with what was recorded when it was rendered, not with a fresh render):
  - rendered.json records a hash of the inputs (manifest.mjs, the three recipe files, render.mjs): any edit to them without a new render fails;
  - the sounds listed in manifest.mjs, in rendered.json and on disk are the same set, and each file's hash is the recorded one;
  - each file is a 16-bit PCM WAV, mono or stereo, at 32 kHz (a recipe) or at its bank sample's own rate (the crowd, recorded in rendered.json),
    short, audible and not clipping;
  - a looped crowd bed (loop: true in rendered.json) is stereo and its last sample runs into its first without a click.
"""
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
INPUTS = ["manifest.mjs", "recipes/audio-bank.js", "recipes/audio-sfx.js", "recipes/audio-synth.js", "render.mjs"]
RATE = 32000
MAX_SECONDS = 6.0
MIN_PEAK, MAX_PEAK = 500, 29000  # of 32768: -36 dBFS (audible) .. -1 dBFS (no clipping)


def inputs_hash(root):
    h = hashlib.sha256()
    for f in sorted(INPUTS):
        h.update((f + "\0").encode())
        h.update(open(os.path.join(root, f), "rb").read())
    return h.hexdigest()


def wav_info(path, rate=RATE):
    b = open(path, "rb").read()
    if b[:4] != b"RIFF" or b[8:12] != b"WAVE" or b[12:16] != b"fmt " or b[36:40] != b"data":
        raise ValueError("not a plain 44-byte-header WAV")
    fmt, ch, got, _, _, bits = struct.unpack_from("<HHIIHH", b, 20)
    n = struct.unpack_from("<I", b, 40)[0]
    if fmt != 1 or bits != 16 or ch not in (1, 2) or got != rate:
        raise ValueError(f"format {fmt}, {bits} bit, {ch} ch, {got} Hz (want 16-bit PCM, 1 or 2 ch, {rate} Hz)")
    if n != len(b) - 44 or n % (2 * ch):
        raise ValueError("data size does not match the file")
    v = struct.unpack_from(f"<{n // 2}h", b, 44)
    peak = max((abs(x) for x in v), default=0)
    seam, steps = 0, 1
    for c in range(ch):  # the jump from the last sample back to the first (a loop plays that), against the file's own usual step
        x = v[c::ch]
        d = sorted(abs(x[i + 1] - x[i]) for i in range(len(x) - 1))
        seam = max(seam, abs(x[0] - x[-1]))
        steps = max(steps, d[int(len(d) * 0.99)] if d else 1)
    return {"seconds": n / (2 * ch) / got, "peak": peak, "sha256": hashlib.sha256(b).hexdigest(), "channels": ch, "seam": seam, "step99": steps}


def check(root, sounds_dir):
    """The list of problems (empty when all is well)."""
    bad = []
    rec = json.load(open(os.path.join(root, "rendered.json")))
    if rec["inputs_sha256"] != inputs_hash(root):
        bad.append("manifest.mjs, the recipes or render.mjs changed since the sounds were rendered: run node tools/football-sfx/render.mjs")
    listed = re.findall(r'\bname:\s*"([a-z0-9_]+)"', open(os.path.join(root, "manifest.mjs")).read())
    if len(set(listed)) != len(listed):
        bad.append("manifest.mjs names a sound twice")
    on_disk = sorted(f[:-4] for f in os.listdir(sounds_dir) if f.endswith(".wav")) if os.path.isdir(sounds_dir) else []
    other = [f for f in (os.listdir(sounds_dir) if os.path.isdir(sounds_dir) else []) if not f.endswith(".wav")]
    if other:
        bad.append(f"files in {sounds_dir} that are not rendered sounds: {other}")
    for name in sorted(set(listed) | set(rec["sounds"]) | set(on_disk)):
        where = [n for n, s in (("manifest.mjs", listed), ("rendered.json", rec["sounds"]), ("the folder", on_disk)) if name in s]
        if len(where) != 3:
            bad.append(f"{name}: only in {', '.join(where)}")
            continue
        try:
            info = wav_info(os.path.join(sounds_dir, name + ".wav"), rec["sounds"][name].get("rate", RATE))
        except (ValueError, struct.error) as e:
            bad.append(f"{name}.wav: {e}")
            continue
        if info["sha256"] != rec["sounds"][name]["sha256"]:
            bad.append(f"{name}.wav is not the file that was rendered (edited by hand? render again)")
        if info["seconds"] > MAX_SECONDS:
            bad.append(f"{name}.wav is {info['seconds']:.1f} s long (the cap is {MAX_SECONDS} s)")
        if not MIN_PEAK <= info["peak"] <= MAX_PEAK:
            bad.append(f"{name}.wav peaks at {info['peak']} of 32768 (want {MIN_PEAK}..{MAX_PEAK}: audible, not clipping)")
        if rec["sounds"][name].get("loop"):  # a looped bed: stereo, and no click where the end meets the start
            if info["channels"] != 2:
                bad.append(f"{name}.wav is a loop but not stereo")
            if info["seam"] > info["step99"]:
                bad.append(f"{name}.wav clicks at its loop point (jump {info['seam']}, its usual step {info['step99']})")
    return bad


def guards(root, sounds_dir):
    """Each planted fault must be reported; returns the faults that were NOT caught."""
    missed = []
    guards.planted = 0
    base = check(root, sounds_dir)
    if base:
        return [f"the real check already fails: {base[0]}"]

    def trial(label, plant):
        guards.planted += 1
        with tempfile.TemporaryDirectory() as t:
            r, s = os.path.join(t, "tool"), os.path.join(t, "sounds")
            shutil.copytree(root, r, ignore=shutil.ignore_patterns("__pycache__"))
            shutil.copytree(sounds_dir, s)
            plant(r, s)
            if not check(r, s):
                missed.append(label)

    def edit(path, old, new):
        s = open(path).read()
        assert old in s, (path, old)
        open(path, "w").write(s.replace(old, new, 1))

    trial("a recipe changed without a new render", lambda r, s: edit(os.path.join(r, "recipes/audio-sfx.js"), "vol: 0.17", "vol: 0.18"))
    trial("the manifest changed without a new render", lambda r, s: edit(os.path.join(r, "manifest.mjs"), "dur: 1.1", "dur: 1.2"))
    trial("render.mjs changed without a new render", lambda r, s: edit(os.path.join(r, "render.mjs"), "MAKEUP_DB = 6", "MAKEUP_DB = 7"))

    def flip(r, s):
        p = os.path.join(s, "tackle.wav")
        b = bytearray(open(p, "rb").read())
        b[200] ^= 0x40
        open(p, "wb").write(bytes(b))
    trial("a sound edited by hand", flip)
    trial("a sound missing", lambda r, s: os.remove(os.path.join(s, "tackle.wav")))
    trial("a sound nobody listed", lambda r, s: shutil.copy(os.path.join(s, "tackle.wav"), os.path.join(s, "extra.wav")))

    def clip(r, s):  # a clipping file, with its hash recorded so only the level check can catch it
        p = os.path.join(s, "tackle.wav")
        b = bytearray(open(p, "rb").read())
        struct.pack_into("<h", b, 44 + 2 * 100, 32767)
        open(p, "wb").write(bytes(b))
        rec = json.load(open(os.path.join(r, "rendered.json")))
        rec["sounds"]["tackle"]["sha256"] = hashlib.sha256(bytes(b)).hexdigest()
        json.dump(rec, open(os.path.join(r, "rendered.json"), "w"))
    trial("a clipping sound", clip)
    trial("a wrong sample rate", lambda r, s: _rate(os.path.join(s, "tackle.wav"), r))
    trial("the sample bank changed without a new render", lambda r, s: edit(os.path.join(r, "recipes/audio-bank.js"), "g.gain.value = 0.26", "g.gain.value = 0.27"))
    trial("a crowd sound edited by hand", lambda r, s: _flip(os.path.join(s, "crowd_cheer.wav")))
    trial("a crowd sound at the wrong rate", lambda r, s: _rate(os.path.join(s, "crowd_cheer.wav"), r, "crowd_cheer"))
    trial("a crowd loop with a click at its loop point", lambda r, s: _seam(os.path.join(s, "crowd_roar.wav"), r, "crowd_roar"))
    trial("a crowd loop turned mono", lambda r, s: _mono(os.path.join(s, "crowd_murmur.wav"), r, "crowd_murmur"))
    return missed


def _flip(path):
    b = bytearray(open(path, "rb").read())
    b[300] ^= 0x40
    open(path, "wb").write(bytes(b))


def _rate(path, root, name="tackle"):
    b = bytearray(open(path, "rb").read())
    struct.pack_into("<I", b, 24, 44100)
    open(path, "wb").write(bytes(b))
    rec = json.load(open(os.path.join(root, "rendered.json")))
    rec["sounds"][name]["sha256"] = hashlib.sha256(bytes(b)).hexdigest()
    json.dump(rec, open(os.path.join(root, "rendered.json"), "w"))


def _record(path, root, name, b):
    open(path, "wb").write(bytes(b))
    rec = json.load(open(os.path.join(root, "rendered.json")))
    rec["sounds"][name]["sha256"] = hashlib.sha256(bytes(b)).hexdigest()
    json.dump(rec, open(os.path.join(root, "rendered.json"), "w"))


def _seam(path, root, name):  # the last frame jumps far from the first
    b = bytearray(open(path, "rb").read())
    n = len(b) - 44
    first = struct.unpack_from("<h", b, 44)[0]
    struct.pack_into("<h", b, 44 + n - 4, max(-32000, min(32000, first + 20000)))
    _record(path, root, name, b)


def _mono(path, root, name):  # a stereo loop rewritten as two equal channels in a 1-channel header
    b = bytearray(open(path, "rb").read())
    struct.pack_into("<H", b, 22, 1)
    struct.pack_into("<I", b, 28, struct.unpack_from("<I", b, 24)[0] * 2)
    struct.pack_into("<H", b, 32, 2)
    _record(path, root, name, b)


def main():
    sounds = os.path.join(HERE, "..", "..", "sd-builder", "extra-audio", "se", "football")
    bad = check(HERE, sounds)
    for line in bad:
        print("FAIL:", line)
    if bad:
        return 1
    n = len(json.load(open(os.path.join(HERE, "rendered.json")))["sounds"])
    print(f"football sounds: {n} files match their recipes")
    if "--guards" in sys.argv:
        missed = guards(HERE, sounds)
        for m in missed:
            print("NOT CAUGHT:", m)
        if missed:
            return 1
        print(f"football sound check: all {guards.planted} planted faults caught")
    return 0


if __name__ == "__main__":
    sys.exit(main())

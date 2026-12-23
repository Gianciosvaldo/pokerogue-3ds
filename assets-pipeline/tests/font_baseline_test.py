#!/usr/bin/env python3
"""font.py puts the Emerald font's glyphs back on their baseline (lorenzo, 2026-12-23: "Active battle effects" in the Field view had letters one or two pixels
above the others).

Why: pokemon-emerald-pro.ttf is a pixel font on a 16 px grid, and FreeType's 1-bit hinting slides glyphs a row off the baseline at the sizes that are not a multiple
of 16: at 13, 14 and 15 px (and 9 and 11) every lowercase x-height letter (a c e m n o r s u v w x z) sits one row above or below the capitals. font.bake(...,
align_baseline=True) moves each glyph back to where its outline puts it (font.align_shift).

Two parts:
  1. made-up font (no art, offline): a fake rasteriser slides some glyphs the way the real hinting does; bake() must put them back, and only those the rule
     covers (see the cases below). Always runs.
  2. the real font (--font FILE, or --fetch-pin: fonts/pokemon-emerald-pro.ttf of the art commit sd-builder/pins.json pins): at every size from 8 px up all
     letters and digits end on the baseline row, 16 px is bit for bit what it was, and the CJK glyphs are not touched.

    python3 assets-pipeline/tests/font_baseline_test.py                 (needs numpy, Pillow, fonttools, lz4)
    python3 assets-pipeline/tests/font_baseline_test.py --fetch-pin
"""
import json
import math
import os
import struct
import sys
import tempfile
import time
import types
import urllib.request

import numpy as np
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
from PIL import Image, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
import font  # noqa: E402

UPEM = 1024
CJK = 0x4E00
DESCENDERS = "gjpqy"
LETTERS = "".join(c for c in "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789" if c not in DESCENDERS)  # all end on the baseline


def check(cond, msg):
    if not cond:
        print("FAIL", msg)
        sys.exit(1)


def glyph_table(pages):
    """{codepoint: (w, h, off_x, off_y)} from bake()'s glyph tables"""
    out = {}
    for _, table in pages:
        for i in range(0, len(table), 16):
            cp, _pg, _x, _y, w, h, ox, oy, _adv, _ = struct.unpack_from("<IHHHBBbbbB", table, i)
            out[cp] = (w, h, ox, oy)
    return out


# ---------------------------------------------------------------- part 1: a made-up font

# glyph -> (y_min, y_max) in font units, all on the 64-unit grid
MADE_UP = {"a": (0, 384), "A": (0, 576), "g": (-128, 384), ":": (128, 320), ".": (0, 64), "uni4E00": (0, 384)}
CHARS = {"a": 0x61, "A": 0x41, "g": 0x67, ":": 0x3A, ".": 0x2E, "uni4E00": CJK}


def make_ttf(path):
    names = [".notdef", "space"] + list(MADE_UP)
    fb = FontBuilder(UPEM, isTTF=True)
    fb.setupGlyphOrder(names)
    fb.setupCharacterMap({0x20: "space", **{cp: n for n, cp in CHARS.items()}})
    glyphs = {".notdef": TTGlyphPen(None).glyph(), "space": TTGlyphPen(None).glyph()}
    for n, (lo, hi) in MADE_UP.items():
        pen = TTGlyphPen(None)
        pen.moveTo((0, lo))
        pen.lineTo((0, hi))
        pen.lineTo((192, hi))
        pen.lineTo((192, lo))
        pen.closePath()
        glyphs[n] = pen.glyph()
    fb.setupGlyf(glyphs)
    fb.setupHorizontalMetrics({n: (256, 0) for n in names})
    fb.setupHorizontalHeader(ascent=768, descent=-128)
    fb.setupNameTable({"familyName": "Made Up", "styleName": "Regular"})
    fb.setupOS2()
    fb.setupPost()
    fb.save(path)


class FakeFace:
    """Rasterises each made-up glyph as an unhinted outline would be, then slides the glyphs in `slid` by one row up, as the real font's hinting does"""

    def __init__(self, size, slid):
        self.size, self.slid = size, slid
        self.ascent = math.ceil(768 * size / UPEM)

    def getmetrics(self):
        return self.ascent, 2

    def getlength(self, ch):
        return 4.0

    def getmask2(self, ch, mode="1"):
        cp = ord(ch)
        name = next((n for n, c in CHARS.items() if c == cp), None)
        if name is None:
            return Image.new("L", (0, 0)), (0, 0)
        lo, hi = MADE_UP[name]
        want = font.expected_rows(lo, hi, self.size, UPEM, self.ascent)
        assert want is not None, f"the made-up glyph {name} has an edge on a pixel centre at {self.size} px"
        top, bot = want[0] - (1 if ch in self.slid else 0), want[1] - (1 if ch in self.slid else 0)
        return Image.new("L", (3, bot - top + 1), 255), (0, top)


def bake_rows(ttf, size, slid, align):
    """(first row, last row) of every made-up glyph, as bake() stores it"""
    real = font.ImageFont
    font.ImageFont = types.SimpleNamespace(truetype=lambda path, sz, layout_engine=None: FakeFace(sz, slid), Layout=real.Layout)
    font.require_raqm = lambda: None
    try:
        _, pages, _ = font.bake(ttf, size, align)
    finally:
        font.ImageFont = real
    asc = FakeFace(size, slid).ascent
    return {chr(cp): (oy, oy + h - 1) for cp, (w, h, ox, oy) in glyph_table(pages).items() if h}, asc


def builder_flag_test(ttf):
    """the builder aligns the emerald font and no other"""
    import build_sd  # noqa: E402  (imports rpak, which needs lz4)
    real = font.ImageFont
    font.ImageFont = types.SimpleNamespace(truetype=lambda path, sz, layout_engine=None: FakeFace(sz, "ag:"), Layout=real.Layout)
    font.require_raqm = lambda: None
    try:
        moved = {name: build_sd._font_job((ttf, name, 14))[2][2]["moved"] for name in ("emerald", "pkmnems")}
    finally:
        font.ImageFont = real
    check(moved["emerald"] > 0 and moved["pkmnems"] == 0, f"build_sd aligns emerald only: moved {moved}")


def made_up_font_tests():
    with tempfile.TemporaryDirectory() as d:
        ttf = os.path.join(d, "madeup.ttf")
        make_ttf(ttf)

        # the rule's arithmetic: a 384-unit x-height at 14 px is 5.25 px, so rows asc-5 .. asc-1 are filled (centres 0.5 .. 4.5 px up), not asc-6
        asc = 11
        check(font.expected_rows(0, 384, 14, UPEM, asc) == (6, 10), f"x-height rows {font.expected_rows(0, 384, 14, UPEM, asc)}")
        check(font.expected_rows(0, 576, 14, UPEM, asc) == (3, 10), "cap rows")
        check(font.expected_rows(-128, 384, 14, UPEM, asc) == (6, 12), "descender rows")
        check(font.expected_rows(0, 576, 16, UPEM, 12) == (3, 11), "cap rows at 16 px")
        check(font.expected_rows(0, 192, 8, UPEM, 6) is None, "an edge on a pixel centre has no expected row")
        # align_shift
        check(font.align_shift(5, 9, (6, 10), 0, False) == 1, "a glyph on the baseline goes back onto it")
        check(font.align_shift(5, 10, (6, 10), 0, False) == 0, "right place: no move")
        check(font.align_shift(2, 9, (3, 10), 0, False) == 1, "block slide of a baseline glyph")
        check(font.align_shift(5, 9, (3, 10), 0, False) == 1, "a baseline glyph hinting also made shorter goes onto the baseline")
        check(font.align_shift(5, 9, (6, 10), 128, False) == 0, "a floating glyph is not moved at a size whose letters are right")
        check(font.align_shift(5, 9, (6, 10), 128, True) == 1, "a floating glyph slid with its letters goes back with them")
        check(font.align_shift(5, 9, (3, 10), 128, True) == 0, "a floating glyph hinting also resized is left")
        check(font.align_shift(5, 9, (6, 10), -128, True) == 1, "a descender slid with its letters goes back with them")
        check(font.align_shift(2, 6, (6, 10), 0, False) == 0, f"a move over {font.MAX_ALIGN} rows is not hinting sliding the glyph")
        check(font.align_shift(5, 9, None, 0, True) == 0, "no expected row: no move")

        # 14 px, the x-height group (a g :) slid one row up, as the real font does
        rows, asc = bake_rows(ttf, 14, "ag:", False)
        check(rows["a"][1] == asc - 2 and rows["A"][1] == asc - 1, f"made-up font is not slid as meant: {rows}")
        rows, asc = bake_rows(ttf, 14, "ag:", True)
        check(rows["a"] == (6, 10) and rows["A"] == (3, 10), f"a and A end on the baseline row {asc - 1}: {rows}")
        check(rows["g"] == (6, 12), f"g (descender) is back too: {rows['g']}")
        check(rows[":"] == font.expected_rows(128, 320, 14, UPEM, asc), f": moves with the letters: {rows[':']}")
        check(rows["."][1] == asc - 1, f". is on the baseline: {rows['.']}")
        # the CJK glyph of the same file is out of the rule's range: kept exactly as hinted, slid or not
        slid_cjk = chr(CJK)
        rows_slid, _ = bake_rows(ttf, 14, "ag:" + slid_cjk, True)
        rows_off, _ = bake_rows(ttf, 14, "ag:" + slid_cjk, False)
        check(rows_slid[slid_cjk] == rows_off[slid_cjk], "a CJK glyph is not moved")

        # 10 px: the letters are right, so a floating glyph hinted one row up stays; a glyph resting on the baseline that floats above it comes down
        rows, asc = bake_rows(ttf, 10, ":.", False)
        rows_a, _ = bake_rows(ttf, 10, ":.", True)
        check(rows_a[":"] == rows[":"], f"a floating glyph at a size whose letters are right stays: {rows[':']} -> {rows_a[':']}")
        check(rows["."][1] == asc - 2 and rows_a["."][1] == asc - 1, f"the full stop floating over the baseline comes down: {rows['.']} -> {rows_a['.']}")

        # 16 px (the design size): nothing moves, whatever the rasteriser did
        rows, _ = bake_rows(ttf, 16, "ag:.", False)
        rows_a, _ = bake_rows(ttf, 16, "ag:.", True)
        check(rows_a == rows, "at a multiple of 16 px nothing moves")

        builder_flag_test(ttf)
    print("made-up font: ok")


# ---------------------------------------------------------------- part 2: the real font

def fetch_pinned_font(dest):
    with open(os.path.join(HERE, "..", "..", "sd-builder", "pins.json"), encoding="utf-8") as f:
        pin = json.load(f)["assets"]
    url = f"https://raw.githubusercontent.com/{pin['repo']}/{pin['commit']}/fonts/pokemon-emerald-pro.ttf"
    for attempt in range(1, 4):
        try:
            with urllib.request.urlopen(url, timeout=60) as r, open(dest, "wb") as out:
                out.write(r.read())
            check(os.path.getsize(dest) > 1_000_000, f"{url} is too small to be the font")
            return
        except OSError as e:
            print(f"fetch try {attempt} of 3 failed: {e}")
            time.sleep(5 * attempt)
    check(False, f"cannot fetch {url}")


def real_font_tests(path):
    sizes = [s for s in font.SIZES if s >= 8]
    t0 = time.time()
    for size in sizes:
        rfnt, pages, stats = font.bake(path, size, True)
        asc = struct.unpack_from("<h", rfnt, 6)[0]
        glyphs = glyph_table(pages)
        for ch in LETTERS:
            w, h, ox, oy = glyphs[ord(ch)]
            check(oy + h - 1 == asc - 1, f"{size} px: '{ch}' ends on row {oy + h - 1}, the baseline row is {asc - 1}")
        # descenders hang below the baseline and start within a row of the x-height ('x' starts there; hinting makes some bodies a row taller; j has its dot above)
        xh = glyphs[ord("x")][3]
        for ch in DESCENDERS.replace("j", ""):
            w, h, ox, oy = glyphs[ord(ch)]
            check(abs(oy - xh) <= 1 and oy + h - 1 >= asc, f"{size} px: '{ch}' covers rows {oy}-{oy + h - 1}, x starts at {xh}, the baseline row is {asc - 1}")
        if size in (12, 14, 16):
            _, pages0, _ = font.bake(path, size, False)
            before = glyph_table(pages0)
            cjk = [cp for cp in glyphs if cp >= 0x2E80]
            check(len(cjk) > 10000, "the real font has the CJK glyphs")
            check(all(glyphs[cp] == before[cp] for cp in cjk), f"{size} px: a CJK glyph moved")
            if size == 16:
                check(glyphs == before, "16 px is not what it was")
                check(stats["moved"] == 0, "16 px moved glyphs")
    print(f"real font {os.path.basename(path)}: sizes {sizes[0]}-{sizes[-1]}: every letter and digit on the baseline, 16 px unchanged, CJK untouched ({time.time() - t0:.0f} s)")


def main(argv):
    made_up_font_tests()
    path = None
    if "--font" in argv:
        path = argv[argv.index("--font") + 1]
    elif "--fetch-pin" in argv:
        path = os.path.join(tempfile.mkdtemp(), "pokemon-emerald-pro.ttf")
        fetch_pinned_font(path)
    if path:
        font.require_raqm()
        real_font_tests(path)
    else:
        print("(the real font was not checked: give --font FILE or --fetch-pin)")
    print("OK")


if __name__ == "__main__":
    main(sys.argv[1:])

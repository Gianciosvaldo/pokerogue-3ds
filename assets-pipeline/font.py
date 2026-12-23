"""Fonts -> pre-rendered bitmap fonts (RFNT + RRT glyph pages).

Upstream draws text with TTF fonts at canvas sizes (96px = 16 logical px at
the 320x180 resolution the 3DS draws at 1:1). The 3DS app should not run
FreeType or keep the 5 MB CJK-capable font open, so every glyph is rendered
here once per size, 1-bit (crisp pixel-font look, as the skeleton's FreeType
path did), and packed into 256x256 pages grouped by codepoint order.

Entries per (font, size); the app only loads the pages a string touches:
  fonts/<font>@<size>             RFNT header + page index
  fonts/<font>@<size>/<n>         RRT texture of page n (indexed: 0 transparent, 1 white)
  fonts/<font>@<size>/<n>.glyphs  glyph records of page n

RFNT layout (little endian):
  "RFN1" u16 size, s16 ascent, s16 descent, s16 line_h, u32 glyphs, u16 pages, u16 0
  pages x {u32 first_codepoint, u32 last_codepoint}
Glyph record (16 bytes, sorted by codepoint; off_x/off_y from the pen position and the line top):
  u32 codepoint, u16 page, u16 x, u16 y, u8 w, u8 h, s8 off_x, s8 off_y, s8 advance, u8 0
"""
import math
import struct

import numpy as np
from fontTools.ttLib import TTFont
from PIL import ImageFont, features

import gfx

PAGE = 256
# logical sizes: round(canvas px / 6) over every size upstream's UI code sets (5..16, 21)
SIZES = [5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 21]
FONTS = {  # upstream fontFamily -> file in assets/fonts
    "emerald": "pokemon-emerald-pro.ttf",
    "pkmnems": "pkmnems.ttf",
    "devanagari": "8-bit-devanagari.ttf",
    "rogue-thai": "rogue-thai.ttf",
    "terrible-thaifix": "terrible-thaifix.ttf",
}


# Fonts whose glyph bitmaps are put back on the outline's own baseline after hinting (align_shift). pokemon-emerald-pro.ttf is a pixel font drawn on a 64-unit
# grid (16 px native). At the sizes that are not a multiple of that, its TrueType hinting in FreeType's 1-bit mode slides glyphs a row off their baseline: at 13, 14
# and 15 px (and 9 and 11) the whole lowercase x-height group (a c e m n o r s u v w x z) sits one row off the capitals and ascenders, so "Active battle effects" at
# 14 px has every c, e, s, v one row above the A, b, t, l; at 12 px the capitals with a diacritic (A-umlaut...) are one row high; at 8 to 21 px the '0', the full
# stop, '%' and '...' float above the baseline.
BASELINE_ALIGNED = ("emerald",)
NATIVE_PX = 16   # at a multiple of this the hinted bitmap IS the design: nothing is moved
MAX_ALIGN = 2    # rows; a larger move is not hinting sliding a glyph, leave it
# Only the scripts the game's text is written in outside CJK: Basic Latin to Cyrillic Supplement, and General Punctuation to Currency Symbols. The CJK glyphs of the
# same file are drawn on a 12 px grid, crisp as hinted at 12 px; moving them by the 16 px grid's rule would put 20,000 of them one row off.
ALIGN_RANGES = ((0x20, 0x52F), (0x2000, 0x20CF))
GATE_CHARS = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"


def expected_rows(y_min, y_max, size, upem, ascent):
    """(first, last) pixel row, counted from the line top, that an UNHINTED outline spanning y_min..y_max (font units) fills at `size` px with the line's
    baseline `ascent` rows below its top: row r is filled when its centre, ascent - r - 0.5 px above the baseline, is inside the outline. None when a centre falls
    exactly on an outline edge (it could go either way, so the hinted position is kept)."""
    k = size / upem
    first = ascent - 0.5 - y_max * k
    last = ascent - 0.5 - y_min * k
    for v in (first, last):
        if abs(v - round(v)) < 1e-6:
            return None
    return math.ceil(first), math.floor(last)


def align_shift(top, bot, want, y_min, letters_slid):
    """Rows to move a hinted bitmap (ink rows top..bot) so it sits where `want` (expected_rows) says.
    - A glyph that rests on the baseline (y_min 0) goes back onto the baseline, even when hinting also changed its height (its top then keeps the hinted shape).
    - Any other glyph (descenders, punctuation that floats) goes back where the outline puts it only when hinting merely slid it (both edges off by the same
      number of rows) and the size slides letters too (letters_slid): its neighbours are being moved, so it moves with them. At a size whose letters are right,
      such a glyph is left as hinted."""
    if want is None:
        return 0
    d_top, d_bot = top - want[0], bot - want[1]
    if y_min == 0 or (letters_slid and d_top == d_bot):
        shift = -d_bot
        return shift if abs(shift) <= MAX_ALIGN else 0
    return 0


def hinted_rows(face, ch):
    """(first, last) ink row of `ch` as FreeType's 1-bit hinted rendering puts it, counted from the line top; None for a blank glyph"""
    mask, (_, oy) = face.getmask2(ch, mode="1")
    w, h = mask.size
    if not w or not h:
        return None
    ys = np.nonzero(np.array(mask, dtype=np.uint8).reshape(h, w).any(1))[0]
    return (oy + int(ys[0]), oy + int(ys[-1])) if len(ys) else None


def letters_slid(face, tt, size, ascent):
    """True when this size puts any Latin letter off its outline's baseline row (the defect BASELINE_ALIGNED describes)"""
    cmap, glyf, upem = tt.getBestCmap(), tt["glyf"], tt["head"].unitsPerEm
    for ch in GATE_CHARS:
        if ord(ch) not in cmap:
            continue
        g, rows = glyf[cmap[ord(ch)]], hinted_rows(face, ch)
        want = expected_rows(g.yMin, g.yMax, size, upem, ascent) if g.numberOfContours else None
        if rows and want and rows[1] != want[1]:
            return True
    return False


def require_raqm():
    """Glyphs are placed with Raqm (HarfBuzz) layout, as browsers do. Pillow's basic layout uses hinted
    advances: about 5% of glyphs come out 1 px wider or narrower than the font's own widths, and some
    bitmaps shift. Pillow's Linux and macOS wheels include Raqm; on Windows it also needs fribidi-0.dll
    next to python.exe (sd-builder installs it)."""
    if not features.check("raqm"):
        raise RuntimeError("font.pak needs Pillow with Raqm text layout (on Windows, fribidi-0.dll next to "
                           "python.exe); without it glyph widths differ from upstream")


def bake(path, size, align_baseline=False):
    """Returns (rfnt_bytes, [(rrt page bytes, glyph table bytes)], stats). align_baseline: see BASELINE_ALIGNED."""
    require_raqm()
    tt = TTFont(path)
    cmap = tt.getBestCmap()
    cps = sorted(c for c in cmap if c >= 0x20)
    upem = tt["head"].unitsPerEm
    font = ImageFont.truetype(path, size, layout_engine=ImageFont.Layout.RAQM)
    ascent, descent = font.getmetrics()
    # TrueType outlines carry each glyph's own bounds; at a size that is a multiple of the design grid the hinted bitmaps are the design itself
    outlines = tt["glyf"] if align_baseline and "glyf" in tt and size % NATIVE_PX else None
    slid = outlines is not None and letters_slid(font, tt, size, ascent)
    moved = 0
    glyphs = []  # (cp, bitmap uint8 HxW, ox, oy, adv)
    for cp in cps:
        ch = chr(cp)
        try:
            mask, (ox, oy) = font.getmask2(ch, mode="1")
        except Exception:
            continue
        w, h = mask.size
        bm = np.array(mask, dtype=np.uint8).reshape(h, w) if w and h else np.zeros((0, 0), np.uint8)
        if bm.size and not bm.any():
            bm = np.zeros((0, 0), np.uint8)
        else:
            # trim blank rows/cols (getmask2 pads to the ink box already, but be safe)
            if bm.size:
                ys, xs = np.nonzero(bm.any(1))[0], np.nonzero(bm.any(0))[0]
                bm = bm[ys[0]:ys[-1] + 1, xs[0]:xs[-1] + 1]
                ox, oy = ox + xs[0], oy + ys[0]
                if outlines is not None and any(a <= cp <= b for a, b in ALIGN_RANGES):
                    g = outlines[cmap[cp]]
                    if g.numberOfContours != 0:
                        shift = align_shift(oy, oy + bm.shape[0] - 1, expected_rows(g.yMin, g.yMax, size, upem, ascent), g.yMin, slid)
                        oy += shift
                        moved += shift != 0
        adv = int(round(font.getlength(ch)))
        glyphs.append((cp, (bm > 0).astype(np.uint8), ox, oy, adv))

    # shelf-pack in codepoint order into 256x256 pages, 1 px gutter
    pages, place = [], []
    x = y = shelf = 0
    cur = np.zeros((PAGE, PAGE), np.uint8)
    for cp, bm, ox, oy, adv in glyphs:
        h, w = bm.shape if bm.size else (0, 0)
        if w == 0:
            place.append((len(pages), 0, 0))
            continue
        if x + w > PAGE:
            x, y, shelf = 0, y + shelf + 1, 0
        if y + h > PAGE:
            pages.append(cur)
            cur = np.zeros((PAGE, PAGE), np.uint8)
            x = y = shelf = 0
        cur[y:y + h, x:x + w] = bm
        place.append((len(pages), x, y))
        x += w + 1
        shelf = max(shelf, h)
    pages.append(cur)

    tables = [bytearray() for _ in pages]
    ranges = [[None, None] for _ in pages]
    for (cp, bm, ox, oy, adv), (p, x, y) in zip(glyphs, place):
        h, w = bm.shape if bm.size else (0, 0)
        tables[p] += struct.pack("<IHHHBBbbbB", cp, p, x, y, w, h, max(-128, min(127, ox)),
                                 max(-128, min(127, oy)), max(-128, min(127, adv)), 0)
        if ranges[p][0] is None:
            ranges[p][0] = cp
        ranges[p][1] = cp
    line_h = ascent + descent
    rfnt = struct.pack("<4sHhhhIHH", b"RFN1", size, ascent, descent, line_h, len(glyphs), len(pages), 0)
    rfnt += b"".join(struct.pack("<II", a or 0, b or 0) for a, b in ranges)

    page_blobs = []
    for pg in pages:
        # trim the last page's unused height to the next power of two
        used = np.nonzero(pg.any(1))[0]
        hh = gfx.pow2(int(used[-1]) + 1) if len(used) else 8
        page_blobs.append(gfx.encode_raw_page(pg[:hh], [0, 0xFFFFFFFF]))
    page_blobs = list(zip(page_blobs, [bytes(t) for t in tables]))
    return rfnt, page_blobs, {"glyphs": len(glyphs), "pages": len(pages), "moved": moved}

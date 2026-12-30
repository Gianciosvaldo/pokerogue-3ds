"""Shiny colour maps for experimental drawings that upstream ships none for.

Upstream's variant maps (images/pokemon/variant/<id>.json) list the exact colours of the normal sprite, and the app recolours by
exact match (rr.c apply_recolor). The experimental sheets (images/pokemon/exp/<id>.png) are other drawings with their own colours;
upstream ships variant/exp/<id>.json for most of them and for the rest the game falls back to the normal map, which then matches
none of the sheet's colours (Yveltal's front sheet: 0 of 13), so the shiny tier shows the plain colours. build_sd.py derives the
missing map here. It is not in gfx.py on purpose: the Infinite Fusion sprite pack is redone whenever gfx.py changes.

Each colour of the experimental sheet takes the replacement of the nearest colour of the normal drawing. The nearest colour is not
always the one that plays the same part (Flabebe's main leaf green is nearest to a tiny accent that the shiny maps turn pink), so
ROLES lists, for one experimental drawing (its path under images/pokemon/exp/ without .png), "this colour of the experimental sheet
plays the part of that colour of the normal drawing". The replacement still comes from upstream's map for each tier.
"""
import numpy as np

import gfx

# Leaves, gold, face and wings are the same on every Flabebe colour, front and back; the petals are each colour's own.
_FLABEBE = {
    "509950": "6bb347", "90bf60": "6bb347", "206040": "3d6629",
    "7f6f1f": "665a1f", "cfae4f": "ccb43d", "faef69": "ffe14c",
    "cfbfaf": "bfbfbf", "706050": "595959", "f8f7f9": "f8f8f8",
}
# petal shade, petal and petal highlight: (experimental, normal)
_BLUE = {"1e4b60": "266280", "2e7698": "3d9ccc", "42a7e1": "61c2f2"}
_ORANGE = {"8e6339": "805326", "d69654": "d98d41", "ffb868": "ffb266"}
_RED = {"703040": "802d2d", "df4f4f": "d94c4c", "ef6f6f": "ff7373"}
_WHITE = {"afafaf": "808080", "dbdbdb": "d9d9d9", "ffffff": "fefefe"}
_YELLOW = {"a59a5b": "807826", "d1c472": "d9cc41", "fffd97": "fff266"}

ROLES = {
    # the front drawings also have the accent on the stem under the flower
    "669-red": {**_FLABEBE, **_RED, "4b8e4b": "65a943", "1d563a": "3d6629"},
    "669-orange": {**_FLABEBE, **_ORANGE, "4b8e4b": "65a943", "1d563a": "3d6629", "df4f4f": "e15455", "ef6f6f": "e15455"},
    "back/669-blue": {**_FLABEBE, **_BLUE},
    "back/669-orange": {**_FLABEBE, **_ORANGE},
    "back/669-red": {**_FLABEBE, **_RED},
    "back/669-white": {**_FLABEBE, **_WHITE},
    "back/669-yellow": {**_FLABEBE, **_YELLOW},
    # Floette: the feet share one green with the side leaf, so that one is left to the nearest colour (the feet)
    "back/670-blue": {
        "296786": "266280", "5ebfef": "61c2f2", "2a8639": "6bb347", "0d4d25": "3d6629", "205030": "3d6629",
        "7f6f1f": "665a1f", "cfae4f": "ccb43d", "faef69": "ffe14c", "cfbfaf": "bfbfbf", "706050": "595959", "f8f7f9": "f8f8f8",
    },
    # Mareanie: the cap on top and the spikes around it
    "back/747": {
        "6ca7ac": "6098b7", "336d7f": "335780", "a0d8d4": "9fd9d6", "644068": "753e7b", "9a70aa": "ba8dbe", "c39cc6": "dcafd6",
        "dcc0de": "dcafd6", "daac23": "be7c34",
    },
    # Naclstack: the experimental drawing is darker than the normal one, so matched by part and not by brightness
    "933": {
        "ededed": "fcfcfc", "b6aea2": "e4d1c8", "c1b9b9": "bfb4ba", "ab714a": "c3927b", "8a5c3c": "96675a", "54331c": "64514d",
        "807b75": "8a7367", "4d4945": "64514d", "575757": "564d57", "49423c": "44332e", "332d28": "44332e", "24201c": "44332e",
        "e2ce77": "f6e21a",
    },
}


def sheet_colours(path):
    """{(r, g, b): number of visible pixels} of a PNG: the colours the app's exact-match recolouring can see."""
    rgba = gfx.load_rgba(path).reshape(-1, 4)
    rgb = rgba[rgba[:, 3] > 0][:, :3].astype(np.uint32)
    cols, counts = np.unique((rgb[:, 0] << 16) | (rgb[:, 1] << 8) | rgb[:, 2], return_counts=True)
    return {(int(c) >> 16, (int(c) >> 8) & 255, int(c) & 255): int(n) for c, n in zip(cols, counts)}


def _lab(c):
    """sRGB (0..255 each) -> CIELAB (D65)."""
    lin = [((v / 255 + 0.055) / 1.055) ** 2.4 if v / 255 > 0.04045 else v / 255 / 12.92 for v in c]
    x = (0.4124 * lin[0] + 0.3576 * lin[1] + 0.1805 * lin[2]) / 0.95047
    y = 0.2126 * lin[0] + 0.7152 * lin[1] + 0.0722 * lin[2]
    z = (0.0193 * lin[0] + 0.1192 * lin[1] + 0.9505 * lin[2]) / 1.08883
    f = [t ** (1 / 3) if t > 0.008856 else 7.787 * t + 16 / 116 for t in (x, y, z)]
    return 116 * f[1] - 16, 500 * (f[0] - f[1]), 200 * (f[1] - f[2])


def _colour_distance(a, b):
    """CIE76 distance, rounded so a last-digit difference in the maths library of another system can't change which colour is nearest."""
    la, lb = _lab(a), _lab(b)
    return round(sum((p - q) ** 2 for p, q in zip(la, lb)) ** 0.5, 6)


def derive(js, std_colours, exp_colours, roles=None):
    """A shiny colour map for the experimental drawing, from the map upstream ships for the normal one (the module says how).

    A normal colour the map leaves alone (outlines, eyes, whites) leaves the experimental colour alone. `roles` is one drawing's
    entry of ROLES; a normal colour that neither the normal sprite nor the map has is reported and ignored. Every colour a result
    uses is one upstream's own map gives. Pairs come most-used first, because the app applies only the first 32.
    js: {variant: {from hex: to hex}}. Returns the same shape, or None when the colours the map already names are all there is to
    recolour (nothing to add).
    """
    def rgb(h):
        v = int(h.lstrip("#")[:6], 16)
        return v >> 16, (v >> 8) & 255, v & 255

    order = sorted(exp_colours, key=lambda c: (-exp_colours[c], c))
    hand = {rgb(a): rgb(b) for a, b in (roles or {}).items()}
    named = set(std_colours).union(*({rgb(a) for a in m} for m in js.values()))
    for e, s in sorted(hand.items()):
        if s not in named:
            print("  gfx: hand-matched colour %02x%02x%02x is not in the normal sprite or its map: the nearest is taken instead" % s)
            del hand[e]
    out, added = {}, False
    for variant, m in js.items():
        src = {rgb(a): b for a, b in m.items()}
        candidates = sorted(set(std_colours) | set(src))
        pairs = {}
        for e in order:
            # the hand-matched colour, else the nearest (a colour the map names is its own nearest)
            near = hand[e] if e in hand else min(candidates, key=lambda s: (_colour_distance(e, s), s))
            to = src.get(near)
            if to is None:
                continue
            added = added or near != e
            if rgb(to) != e:
                pairs["%02x%02x%02x" % e] = to
        out[variant] = pairs
    return out if added else None

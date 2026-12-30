#!/usr/bin/env python3
"""Shiny colours on the experimental sprite set: build_sd.py derives a colour map where upstream ships none.

Upstream's shiny maps (images/pokemon/variant/<id>.json) name the exact colours of the normal drawing, and the app recolours by exact
match. An experimental sheet (images/pokemon/exp/<id>.png) is another drawing, so for a Pokemon with no variant/exp/<id>.json
(Yveltal's front: 0 of the sheet's 13 colours are in the map) a tier 2 or 3 shiny showed the plain colours. Uses tiny made-up pictures,
no upstream files. Needs numpy, pillow and lz4.

    python3 tests/exp_variant_map_test.py
"""
import json
import os
import struct
import sys
import tempfile

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
import build_sd  # noqa: E402
import exp_variant  # noqa: E402
import rpak  # noqa: E402

checks = 0


def check(cond, what):
    global checks
    checks += 1
    if not cond:
        print("FAIL:", what)
        sys.exit(1)


def hexc(c):
    return "%02x%02x%02x" % c


def sheet(path, colours):
    """A PNG with one row of 4 px bars per colour (colour, pixels): bigger counts are drawn as longer rows."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    pixels = []
    for c, n in colours:
        pixels += [c + (255,)] * n
    pixels += [(0, 0, 0, 0)] * (-len(pixels) % 8)
    Image.fromarray(np.array(pixels, np.uint8).reshape(-1, 8, 4)).save(path)


def read_map(blob):
    """RVM1 -> {variant: {(r, g, b): (r, g, b)}}"""
    assert blob[:4] == b"RVM1"
    out, off = {}, 5
    for _ in range(blob[4]):
        variant, _, n = struct.unpack_from("<BBH", blob, off)
        off += 4
        pairs = {}
        for _ in range(n):
            a, b = struct.unpack_from("<II", blob, off)
            off += 8
            pairs[(a >> 24, (a >> 16) & 255, (a >> 8) & 255)] = (b >> 24, (b >> 16) & 255, (b >> 8) & 255)
        out[variant] = pairs
    return out


def apply_like_the_app(palette, pairs):
    """rr.c apply_recolor: each visible colour takes the first pair that matches it; the app uses only the first 32 pairs."""
    out = []
    for c in palette:
        for a, b in list(pairs.items())[:32]:
            if a == c:
                c = b
                break
        out.append(c)
    return out


# The normal drawing: a red body in two shades, a black outline and white eyes. Upstream's map recolours the body and leaves the others.
STD = [((200, 40, 40), 50), ((150, 30, 30), 30), ((1, 1, 1), 20), ((240, 240, 240), 10)]
MAP = {"1": {"c82828": "2828c8", "961e1e": "1e1e96"}, "2": {"c82828": "28c828", "961e1e": "1e961e"}}
# The experimental drawing: the same creature redrawn with its own colours (none of them in the map)
EXP = [((250, 110, 100), 60), ((170, 60, 70), 30), ((0, 0, 0), 25), ((255, 255, 255), 8), ((252, 150, 130), 5)]


def write_assets(root, name, std, exp, js, back=False, with_exp_map=None):
    b = "back/" if back else ""
    sheet(os.path.join(root, "images", "pokemon", b + name + ".png"), std)
    if exp is not None:
        sheet(os.path.join(root, "images", "pokemon", "exp", b + name + ".png"), exp)
    var = os.path.join(root, "images", "pokemon", "variant")
    os.makedirs(os.path.join(var, os.path.dirname(b + name)), exist_ok=True)
    json.dump(js, open(os.path.join(var, b + name + ".json"), "w"))
    if with_exp_map is not None:
        os.makedirs(os.path.join(var, "exp", os.path.dirname(b + name)), exist_ok=True)
        json.dump(with_exp_map, open(os.path.join(var, "exp", b + name + ".json"), "w"))


def unit():
    std = {c: n for c, n in STD}
    exp = {c: n for c, n in EXP}
    js = exp_variant.derive(MAP, std, exp)
    check(js is not None, "a sheet whose colours the map doesn't name gets a derived map")
    for v, blue, dark in (("1", "2828c8", "1e1e96"), ("2", "28c828", "1e961e")):
        got = js[v]
        # the red shades take the nearest normal colour's replacement; the highlight too (its nearest colour is the lighter red)
        check(got.get(hexc((250, 110, 100))) == blue, f"variant {v}: the light red takes the body colour {got}")
        check(got.get(hexc((170, 60, 70))) == dark, f"variant {v}: the dark red takes the dark colour {got}")
        check(got.get(hexc((252, 150, 130))) == blue, f"variant {v}: the highlight takes its nearest colour's replacement {got}")
        # the outline and the eyes are near colours the map leaves alone: they stay
        check(hexc((0, 0, 0)) not in got and hexc((255, 255, 255)) not in got, f"variant {v}: outline and eyes are not recoloured {got}")
        # most used first: the app applies only 32
        check(list(got) == [hexc((250, 110, 100)), hexc((170, 60, 70)), hexc((252, 150, 130))], f"variant {v}: most used first {list(got)}")
    # a colour that is exactly a source of the map keeps the map's own pair, even when another colour is nearer
    exp2 = dict(exp)
    exp2[(200, 40, 40)] = 3
    js2 = exp_variant.derive(MAP, std, exp2)
    check(js2["1"]["c82828"] == "2828c8", "an exact colour keeps the map's pair")
    # every colour the sheet has is recoloured like the app would: applying the pairs leaves only colours from the map's replacements,
    # the outline and the eyes
    painted = set(apply_like_the_app([c for c, _ in EXP], {tuple(int(k[i:i + 2], 16) for i in (0, 2, 4)): tuple(int(v[i:i + 2], 16) for i in (0, 2, 4)) for k, v in js["1"].items()}))
    check(painted == {(40, 40, 200), (30, 30, 150), (0, 0, 0), (255, 255, 255)}, f"the recoloured sheet: {sorted(painted)}")
    # a sheet that already has the map's colours needs nothing derived
    check(exp_variant.derive(MAP, std, {(200, 40, 40): 5, (150, 30, 30): 4, (1, 1, 1): 3}) is None, "an exact sheet gets no derived map")
    # more than 32 colours: the most used 32 come first
    many = {(i * 5, 40, 40): 100 - i for i in range(40)}
    big = exp_variant.derive({"1": {"c82828": "2828c8"}}, {(200, 40, 40): 1}, many)
    check(list(big["1"]) == [hexc(c) for c in sorted(many, key=lambda c: (-many[c], c)) if hexc(c) in big["1"]], "pairs are ordered by use")
    # a hand-matched colour wins over the nearest one, in every tier, and the replacement is still the map's
    light = hexc((250, 110, 100))
    by_hand = exp_variant.derive(MAP, std, exp, {light: "961e1e"})
    check(by_hand["1"][light] == "1e1e96" and by_hand["2"][light] == "1e961e", f"hand-matched to the dark red {by_hand}")
    check(by_hand["1"][hexc((170, 60, 70))] == "1e1e96", "the other colours are still the nearest")
    # hand-matched to a colour the map leaves alone: it stays as drawn
    check(light not in exp_variant.derive(MAP, std, exp, {light: "010101"})["1"], "hand-matched to the outline, it stays")
    # a hand-matched colour that the normal sprite and its map don't have is ignored
    check(exp_variant.derive(MAP, std, exp, {light: "123456"}) == js, "an unknown normal colour falls back to the nearest")
    # the table itself: drawings by their path, colours as six hex digits
    for name, roles in exp_variant.ROLES.items():
        check(not name.endswith((".png", ".json")) and name.split("/")[-1][0].isdigit(), f"ROLES key {name}")
        check(all(len(c) == 6 and c == c.lower() and int(c, 16) >= 0 for pair in roles.items() for c in pair), f"ROLES colours of {name}")
    # a colour the map names but the normal sheet doesn't show (another frame or form uses it) still counts as a nearest colour
    far = {"1": {"c82828": "2828c8", "ff8000": "0080ff"}}
    got = exp_variant.derive(far, std, {(255, 140, 10): 5})
    check(got["1"] == {hexc((255, 140, 10)): "0080ff"}, f"a map colour absent from the sheet is a candidate {got}")
    # only visible pixels count as the sheet's colours
    with tempfile.TemporaryDirectory() as t:
        path = os.path.join(t, "s.png")
        pixels = [(10, 20, 30, 255)] * 3 + [(9, 9, 9, 0)] * 5
        Image.fromarray(np.array(pixels, np.uint8).reshape(1, 8, 4)).save(path)
        check(exp_variant.sheet_colours(path) == {(10, 20, 30): 3}, f"sheet colours {exp_variant.sheet_colours(path)}")
    # the distance is rounded, so the same colour is nearest on every system
    d = exp_variant._colour_distance((250, 110, 100), (200, 40, 40))
    check(d == round(d, 6) and d > 0 and exp_variant._colour_distance((9, 9, 9), (9, 9, 9)) == 0, "distances are rounded")


def pack(tmp, files):
    """Builds gfx.pak from made-up assets and returns ({key: bytes}, report)"""
    assets, out = os.path.join(tmp, "assets"), os.path.join(tmp, "out")
    os.makedirs(os.path.join(assets, "battle-anims"), exist_ok=True)
    os.makedirs(out, exist_ok=True)
    for name, args in files:
        write_assets(assets, name, *args[:3], **args[3])
    report = {}
    build_sd.build_gfx(assets, out, 1, report)
    r = rpak.Reader(os.path.join(out, "gfx.pak"))
    return r, report["gfx"]


def end_to_end():
    with tempfile.TemporaryDirectory() as t:
        none = {}
        r, st = pack(t, [
            ("900", (STD, EXP, MAP, none)),                                 # derived
            ("901", (STD, EXP, MAP, {"back": True})),                       # a back sprite: variant/exp/back/901.json
            ("902", (STD, EXP, MAP, {"with_exp_map": {"1": {"fa6e64": "000001"}}})),  # upstream ships its own: kept as it is
            ("903", (STD, None, MAP, none)),                                # no experimental sheet
            ("904", (STD, [((200, 40, 40), 5), ((150, 30, 30), 4)], MAP, none)),  # the sheet already has the map's colours
        ])
        keys = set(r.keys())
        check("images/pokemon/variant/exp/900.json" in keys, "the derived map is in the pack")
        check("images/pokemon/variant/exp/back/901.json" in keys, "a back sprite's map goes under exp/back")
        check("images/pokemon/variant/exp/902.json" in keys, "upstream's own experimental map stays")
        check("images/pokemon/variant/exp/903.json" not in keys, "no experimental sheet, no map")
        check("images/pokemon/variant/exp/904.json" not in keys, "nothing to add, no map")
        check(st["exp_maps"] == ["pokemon/variant/exp/900.json", "pokemon/variant/exp/back/901.json"], f"the report names them: {st['exp_maps']}")
        check(st["extra"] == 2, f"the derived maps are extra entries, not upstream's: {st['extra']}")
        # the builder hands each drawing its own entry of ROLES, by its path
        exp_variant.ROLES["back/901"] = {hexc((250, 110, 100)): "961e1e"}
        try:
            with tempfile.TemporaryDirectory() as t3:
                r3, _ = pack(t3, [("900", (STD, EXP, MAP, none)), ("901", (STD, EXP, MAP, {"back": True}))])
                check(read_map(r3.read("images/pokemon/variant/exp/back/901.json"))[1][(250, 110, 100)] == (30, 30, 150), "901's own roles are used")
                check(read_map(r3.read("images/pokemon/variant/exp/900.json"))[1][(250, 110, 100)] == (40, 40, 200), "and only for 901")
        finally:
            del exp_variant.ROLES["back/901"]
        got = read_map(r.read("images/pokemon/variant/exp/900.json"))
        check(got[1][(250, 110, 100)] == (40, 40, 200) and got[2][(250, 110, 100)] == (40, 200, 40), f"decoded pairs {got}")
        check(read_map(r.read("images/pokemon/variant/exp/902.json"))[1] == {(250, 110, 100): (0, 0, 1)}, "upstream's map is stored unchanged")
        # the normal map is untouched
        check(read_map(r.read("images/pokemon/variant/900.json"))[1] == {(200, 40, 40): (40, 40, 200), (150, 30, 30): (30, 30, 150)}, "the normal map is as before")
        # the same build twice gives the same bytes
        with tempfile.TemporaryDirectory() as t2:
            r2, _ = pack(t2, [("900", (STD, EXP, MAP, none)), ("901", (STD, EXP, MAP, {"back": True}))])
            check(r2.read("images/pokemon/variant/exp/900.json") == r.read("images/pokemon/variant/exp/900.json"), "deterministic")


def main():
    unit()
    end_to_end()
    print(f"exp_variant_map_test: OK ({checks} checks)")


if __name__ == "__main__":
    main()

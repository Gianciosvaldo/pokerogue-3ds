#!/usr/bin/env python3
"""Writes game/tests/fixtures/ifpak.txt for game/tests/ifpak_test.c: a tiny ifusion.pak made by assets-pipeline/if_pack.py (the real converter,
over a made-up Infinite Fusion folder with drawn rectangles and noise, no Infinite Fusion art) as hex, and the pixels of each stored sprite.
usage: python3 game/tools/make_ifpak_fixture.py   (needs numpy, Pillow and lz4, as the pipeline does)"""
import os
import random
import sys
import tempfile

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PIPE = os.path.join(HERE, "..", "..", "assets-pipeline")
sys.path.insert(0, PIPE)
sys.path.insert(0, os.path.join(PIPE, "infinite-fusion"))
sys.path.insert(0, os.path.join(PIPE, "tests"))
import if_pack  # noqa: E402
import if_pack_test as T  # noqa: E402


# made-up rules for dex numbers 1 and 2; 3 has none. The first and the last of 1 change nothing: they only count as such when both halves are shiny
SHINY = {1: [("ffffff", "ffffff"), ("ff0000", "00ff80"), ("0000ff", "f0a000"), ("101010", "101010")], 2: [("00ff00", "8000ff"), ("202020", "050505"), ("80ff40", "80ff40")]}


def shine(px, body, head, body_shiny, head_shiny):
    """Infinite Fusion's calculateCustomShinyHueOffset and hue_customcolor, as its Ruby reads"""
    rules, stay = [], []
    for num, on in ((body, body_shiny), (head, head_shiny)):
        for a, b in SHINY.get(num, []) if on else []:
            pair = tuple([max(10, v) for v in bytes.fromhex(c)] for c in (a, b))
            (stay if a == b and body_shiny and head_shiny else rules).append(pair)
    out = px.copy()
    for y, x in np.argwhere(px[..., 3] > 0):
        for part in filter(None, (rules, stay)):
            c = [max(10.0, float(v)) for v in out[y, x, :3]]
            frm, to = min(part, key=lambda r: sum((c[k] - r[0][k]) ** 2 for k in range(3)))
            out[y, x, :3] = [int(min(255.0, to[k] * (c[k] / frm[k]))) for k in range(3)]
    return out


def school(solo, schooled, other):
    """fixtures/ifpak_school.txt for game/tests/fusion_school_test.c, made from the user's own pictures as they are named: Bulbasaur and Wishiwashi
    has a Solo picture and a School one ("s"), Mr. Mime and Wishiwashi only the School one. Infinite Fusion has no Wishiwashi"""
    with tempfile.TemporaryDirectory() as t:
        d = os.path.join(t, "if")
        os.makedirs(os.path.join(d, "Data"))
        open(os.path.join(d, "Data", "species.dat"), "wb").write(T.dump_species([(1, "BULBASAUR"), (2, "MRMIME")]))
        enum = os.path.join(t, "species-id.ts")
        lines = ["export enum SpeciesId {", "  BULBASAUR = 1,", "  MR_MIME = 122,", "  WISHIWASHI = 746,"]
        lines += [f"  FILLER_{i} = {1000 + i}," for i in range(600)] + ["}"]
        open(enum, "w").write("\n".join(lines))
        sheet = np.zeros((96, 4 * 96, 4), np.uint8)
        sheet[:, 96:192] = other
        os.makedirs(os.path.join(d, if_pack.SHEETS, "1"))
        Image.fromarray(sheet).save(os.path.join(d, if_pack.SHEETS, "1", "1.png"))
        mine = os.path.join(d, "Graphics", "CustomBattlers", "Sprites to import")
        os.makedirs(mine)
        for name, px in (("1.wishiwashi", solo), ("1.wishiwashis", schooled), ("2.wishiwashis", schooled)):
            Image.fromarray(px).save(os.path.join(mine, name + ".png"))
        out = os.path.join(t, "ifusion.pak")
        if_pack.build(d, enum, out, jobs=1, log=lambda *_: None)
        pak = open(out, "rb").read()
    fx = os.path.join(HERE, "..", "tests", "fixtures", "ifpak_school.txt")
    with open(fx, "w") as f:
        f.write("# made by game/tools/make_ifpak_fixture.py: P <pak hex>\nP " + pak.hex() + "\n")
    print("wrote", os.path.relpath(fx), len(pak), "bytes of pak")


def main():
    random.seed(11)
    rows = [(1, "BULBASAUR"), (2, "MRMIME"), (3, "NIDORANfE")]   # Infinite Fusion's dex numbers 1, 2, 3 are PokeRogue's 1, 122, 29
    noise = np.zeros((96, 96, 4), np.uint8)
    for y in range(20, 80):
        for x in range(20, 80):
            k = random.randrange(250)
            noise[y, x] = (k, 255 - k, (k * 7) % 256, 255)   # 250 colours in no order: indexed, and it does not compress
    red = np.zeros((96, 96, 4), np.uint8)
    red[20:60, 10:40] = (255, 0, 0, 255)   # does
    green = np.zeros((96, 96, 4), np.uint8)
    green[50:96, 30:70] = (0, 255, 0, 255)
    blue = np.zeros((96, 96, 4), np.uint8)
    blue[8:40, 8:72] = (0, 0, 255, 255)
    dot = np.zeros((96, 96, 4), np.uint8)
    dot[90:92, 3:6] = (9, 8, 7, 255)
    with tempfile.TemporaryDirectory() as t:
        d = os.path.join(t, "if")
        os.makedirs(os.path.join(d, "Data"))
        open(os.path.join(d, "Data", "species.dat"), "wb").write(T.dump_species(rows))
        os.makedirs(os.path.join(d, "Data", "Scripts", "x"))
        with open(os.path.join(d, "Data", "Scripts", "x", "SHINY_COLOR_OFFSETS.rb"), "w") as f:
            f.write("SHINY_COLOR_OFFSETS = {\n")
            for num, rules in SHINY.items():
                f.write(f"  {num} => {{ " + ", ".join(f'c{k}: "#{a}.#{b}"' for k, (a, b) in enumerate(rules, 1)) + " },\n")
            f.write("}\n")
        enum = os.path.join(t, "species-id.ts")
        lines = ["export enum SpeciesId {", "  BULBASAUR = 1,", "  MR_MIME = 122,", "  NIDORAN_F = 29,"]
        lines += [f"  FILLER_{i} = {1000 + i}," for i in range(600)] + ["}"]
        open(enum, "w").write("\n".join(lines))
        base = os.path.join(d, if_pack.SHEETS)
        for head, cells in ((1, {1: red, 2: noise}), (2, {1: green})):   # cell number = body's dex number, four cells to a row
            sheet = np.zeros((96, 4 * 96, 4), np.uint8)
            for body, px in cells.items():
                sheet[:, body * 96 : (body + 1) * 96] = px
            os.makedirs(os.path.join(base, str(head)))
            Image.fromarray(sheet).save(os.path.join(base, str(head), f"{head}.png"))
        for alt, px in (("a", blue), ("c", dot)):   # two alternatives of pair 1/1; "b" does not exist
            sheet = np.zeros((96, 4 * 96, 4), np.uint8)
            sheet[:, 96:192] = px
            Image.fromarray(sheet).save(os.path.join(base, "1", f"1{alt}.png"))
        out = os.path.join(t, "ifusion.pak")
        if_pack.build(d, enum, out, jobs=1, log=lambda *_: None)
        pak = open(out, "rb").read()
    sprites = {(1, 1, 0, 0): red[20:60, 10:40], (1, 1, 1, ord("a")): blue[8:40, 8:72], (1, 1, 2, ord("c")): dot[90:92, 3:6],
               (1, 122, 0, 0): noise[20:80, 20:80], (122, 1, 0, 0): green[50:96, 30:70]}
    fx = os.path.join(HERE, "..", "tests", "fixtures", "ifpak.txt")
    with open(fx, "w") as f:
        f.write("# made by game/tools/make_ifpak_fixture.py: P <pak hex>, then E <head species> <body species> <design> <tag> <w> <h> <first frame's RGBA hex>\n")
        f.write("P " + pak.hex() + "\n")
        for (h, b, design, tag), px in sprites.items():
            e = px.copy()
            e[e[..., 3] == 0] = 0
            f.write(f"E {h} {b} {design} {tag} {px.shape[1]} {px.shape[0]} {e.tobytes().hex()}\n")
        # S <head> <body> <design> <head shiny> <body shiny> <first frame's RGBA hex>
        for (h, b, hd, bd, px) in ((1, 1, 1, 1, red[20:60, 10:40]), (1, 122, 1, 2, noise[20:80, 20:80]), (122, 1, 2, 1, green[50:96, 30:70])):
            for w in (1, 2, 3):
                f.write(f"S {h} {b} 0 {w & 1} {w >> 1} {shine(px, bd, hd, bool(w >> 1), bool(w & 1)).tobytes().hex()}\n")
    print("wrote", os.path.relpath(fx), len(pak), "bytes of pak")
    school(red, blue, green)


if __name__ == "__main__":
    main()

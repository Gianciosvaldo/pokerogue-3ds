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
    print("wrote", os.path.relpath(fx), len(pak), "bytes of pak")


if __name__ == "__main__":
    main()

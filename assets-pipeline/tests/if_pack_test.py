#!/usr/bin/env python3
"""if_pack.py over a made-up Infinite Fusion folder (tiny drawn sprites, a species.dat the test writes itself): species matching by name,
which pairs get a sprite, main art before alternatives, the pack's layout, and that each stored texture is the RRT of the cell.

    python3 tests/if_pack_test.py
"""
import os
import struct
import sys
import tempfile

import lz4.block
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "infinite-fusion"))
sys.path.insert(0, os.path.join(HERE, ".."))
import if_marshal  # noqa: E402
import if_pack  # noqa: E402


def dump_species(rows):
    """Marshal 4.8 bytes of {:ID => #<GameData::Species @id=:ID @id_number=n>}, xored like the game's file"""
    syms = {}

    def long(n):
        if n == 0:
            return b"\0"
        if 0 < n < 123:
            return bytes([n + 5])
        raw = n.to_bytes(4, "little")[: 1 if n < 256 else 2]
        return bytes([len(raw)]) + raw

    def sym(s):
        if s in syms:
            return b";" + long(syms[s])
        syms[s] = len(syms)
        b = s.encode()
        return b":" + long(len(b)) + b

    out = b"\x04\x08{" + long(len(rows))
    for num, ident in rows:
        out += sym(ident)
        out += b"o" + sym("GameData::Species") + long(2)
        out += sym("@id") + sym(ident)
        out += sym("@id_number") + b"i" + long(num)
    return bytes(b ^ if_pack.KEY[i % 16] for i, b in enumerate(out))


def sheet(path, sprites):
    """sprites: {body: (x, y, w, h, rgb)} in a 4 x 3 grid of 96 px cells"""
    img = np.zeros((3 * 96, 4 * 96, 4), np.uint8)
    for body, (x, y, w, h, rgb) in sprites.items():
        r, c = divmod(body, 4)
        img[r * 96 + y : r * 96 + y + h, c * 96 + x : c * 96 + x + w] = (*rgb, 255)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    Image.fromarray(img).save(path)


def read_pack(path):
    """(n, species table, {(head, body): [(tag, texture)]})"""
    d = open(path, "rb").read()
    magic, ver, n, npairs, map_off, bits_off, dir_off, art_off, shiny_off, zero = struct.unpack_from("<4sIIIIIIIII", d)
    assert magic == b"IFP1" and ver == 2 and zero == 0
    at = struct.unpack_from(f"<{n + 1}I", d, shiny_off)
    rules = shiny_off + 4 * (n + 1)
    shiny = {i: d[rules + 6 * at[i] : rules + 6 * at[i + 1]].hex() for i in range(n) if at[i + 1] > at[i]}
    assert bits_off == rules + 6 * at[n]
    pr_of_if = struct.unpack_from(f"<{n}H", d, map_off)
    first = struct.unpack_from(f"<{npairs + 1}I", d, dir_off)
    assert first[0] == 0 and art_off == dir_off + 4 * (npairs + 1)
    pairs = {}
    k = 0
    for i in range(n * n):
        if d[bits_off + (i >> 3)] >> (i & 7) & 1:
            arts = []
            for a in range(first[k], first[k + 1]):
                off, stored, size, tag = struct.unpack_from("<IIII", d, art_off + 16 * a)
                blob = d[off : off + stored]
                arts.append((tag, lz4.block.decompress(blob, uncompressed_size=size) if stored != size else blob))
            assert arts, "a pair with no design"
            pairs[(i // n, i % n)] = arts
            k += 1
    assert k == npairs
    return n, pr_of_if, pairs, shiny


def main():
    with tempfile.TemporaryDirectory() as t:
        if_dir, out = os.path.join(t, "if"), os.path.join(t, "ifusion.pak")
        os.makedirs(os.path.join(if_dir, "Data"))
        rows = [(1, "BULBASAUR"), (2, "MRMIME"), (3, "NIDORANfE"), (4, "ORICORIO_1"), (5, "ORICORIO_2"), (6, "ONLYINIF"), (7, "EEVEE"), (1000001, "TRIPLE_X")]
        open(os.path.join(if_dir, "Data", "species.dat"), "wb").write(dump_species(rows))
        enum = os.path.join(t, "species-id.ts")
        lines = ["export enum SpeciesId {"] + [f"  {n} = {i}," for n, i in
                 [("BULBASAUR", 1), ("MR_MIME", 122), ("NIDORAN_F", 29), ("ORICORIO", 741), ("EEVEE", 133), ("TRIPLE_X", 1100)]]
        lines += [f"  FILLER_{i} = {1000 + i}," for i in range(600)] + ["}"]
        open(enum, "w").write("\n".join(lines))

        base = os.path.join(if_dir, if_pack.SHEETS)
        sheet(os.path.join(base, "1", "1.png"), {1: (10, 20, 30, 40, (255, 0, 0)), 2: (0, 0, 96, 96, (0, 255, 0)), 5: (5, 5, 5, 5, (1, 2, 3))})
        sheet(os.path.join(base, "1", "1a.png"), {1: (0, 0, 8, 8, (0, 0, 255)), 3: (40, 40, 10, 12, (9, 9, 9))})
        sheet(os.path.join(base, "1", "1b.png"), {1: (0, 0, 9, 7, (0, 200, 255))})
        sheet(os.path.join(base, "2", "2.png"), {1: (2, 2, 20, 20, (7, 7, 7)), 6: (1, 1, 2, 2, (4, 4, 4))})
        sheet(os.path.join(base, "6", "6.png"), {1: (2, 2, 20, 20, (7, 7, 7))})  # a head only Infinite Fusion has

        # the shiny colours: in the file's order, a key given twice is its last value, what is not two colours is left out, and so is a species PokeRogue has not
        os.makedirs(os.path.join(if_dir, "Data", "Scripts", "052", "S"))
        open(os.path.join(if_dir, "Data", "Scripts", "052", "S", "SHINY_COLOR_OFFSETS.rb"), "w").write(
            'SHINY_COLOR_OFFSETS = {\n  1 => { c1: "#FFFFFF.#fffffe", c2: "#010203.#040506", c1: "#0A0B0C.#0D0E0F" },\n\n'
            '  3 => { c1: 120, c2: "#1.#2" },\n  6 => { c1: "#111111.#222222" },\n  7 => { c1: "#a0b0c0.#d0e0f0" }\n}\n')
        want_shiny = {1: "0a0b0c0d0e0f" "010203040506", 7: "a0b0c0d0e0f0"}

        for jobs in (1, 2):
            stats = if_pack.build(if_dir, enum, out, jobs=jobs, log=lambda *_: None)
            n, pr_of_if, pairs, shiny = read_pack(out)
            assert shiny == want_shiny and stats["shiny"] == len(want_shiny), shiny
            assert pr_of_if[:8] == (0, 1, 122, 29, 741, 0, 0, 133), pr_of_if[:8]  # the second Oricorio and the unknown one stay 0
            assert sorted(pairs) == [(1, 1), (1, 2), (1, 3), (2, 1)], sorted(pairs)  # bodies 5 and 6 are not in PokeRogue, head 6 neither
            assert stats["pairs"] == 4 and stats["species"] == 5 and stats["designs"] == 6
            # every design of a pair, the main art (tag 0) first, then the alternatives by their letters
            a, b = ord("a"), ord("b")
            assert {k: [t for t, _ in v] for k, v in pairs.items()} == {(1, 1): [0, a, b], (1, 2): [0], (1, 3): [a], (2, 1): [0]}
            assert if_pack.tag_of("ab") == a | b << 8
            # the main art comes first: pair 1.1's is the red 30x40 rectangle, at (10, 20) of a 96x96 cell
            rrt = pairs[(1, 1)][0][1]
            assert rrt[:4] == b"RRT1"
            _, kind, gpu, npages, nframes, npal, w, h, names = struct.unpack_from("<4sBBHHHHHI", rrt)
            assert (nframes, w, h) == (1, 96, 96) and npal == 2, (nframes, w, h, npal)
            off = 20 + 4 * npal + 4 * npages
            fr = struct.unpack_from("<HHHHHhhHHH", rrt, off)
            assert fr[3:9] == (30, 40, 10, 20, 96, 96), fr
            assert rrt[off + 20 : off + 20 + names].startswith(b"0001.png\0")
            # a pair only an alternative has still gets it
            assert pairs[(1, 3)][0][1][:4] == b"RRT1"
            assert pairs[(1, 1)][1][1] != rrt and pairs[(1, 1)][2][1] != pairs[(1, 1)][1][1]
        os.remove(os.path.join(if_dir, "Data", "Scripts", "052", "S", "SHINY_COLOR_OFFSETS.rb"))  # an install without the file: a pack without shiny colours
        assert if_pack.build(if_dir, enum, out, jobs=1, log=lambda *_: None)["shiny"] == 0 and read_pack(out)[3] == {}
        print("if_pack_test: OK")
        _ = if_marshal


if __name__ == "__main__":
    main()

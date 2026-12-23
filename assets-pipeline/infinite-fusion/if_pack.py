"""Infinite Fusion's custom fusion sprites -> ifusion.pak, the optional pack the 3DS app reads before it falls back to PokeRogue's recolour.

The art is somebody else's (the Infinite Fusion community's), so nothing of it is in Git: this runs on the user's PC, over their own
Infinite Fusion folder, and the pack goes to the SD card next to the other packs.

What it reads (Infinite Fusion 6.x, a git checkout or the downloaded game):
  Data/species.dat                                              the species list: dex number, internal id, name. The game xors it with a
                                                                fixed key (Scripts/001_Technical/000_Encryption.rb) and Marshal-dumps a hash.
  Graphics/CustomBattlers/spritesheets/spritesheets_custom/<head>/<head><alt>.png
                                                                one sheet per head Pokemon and alternative ("" = the main art, then "a", "b"
                                                                ...): a grid of 96x96 cells, cell number = body dex number (row * columns + column).
  Data/Scripts/**/SHINY_COLOR_OFFSETS.rb                        what a shiny half does to the colours: for each dex number a list of "#from.#to"
                                                                colours (optional: without it a shiny fusion keeps PokeRogue's recolour)
A cell with a visible pixel is the sprite of "head fused with body". PokeRogue's first species is the head (its fused name takes the head's
first half, as Infinite Fusion's does), so the pair is (first species, fusion species).

Dex numbers differ between the two games (Infinite Fusion's own order after the first generations), so species are matched by name:
the internal id with everything but letters and digits dropped, against the species enum's names (species-id.ts). Those with several
internal ids per name (Oricorio, Lycanroc, Castform's weathers, ...) keep the first form only; the app uses the pack for form 0 anyway.

ifusion.pak (little endian), see game/menus/ifpak.c for the reader:
  header  40 bytes: "IFP1", u32 version = 2, u32 N (dex numbers are 1..N-1), u32 npairs, u32 map_off, u32 bits_off, u32 dir_off, u32 art_off,
          u32 shiny_off, u32 0
  map     N x u16: the PokeRogue species id of each Infinite Fusion dex number, 0 = none
  shiny   (N + 1) x u32: the dex number's first colour rule, its rules end where the next one's begin; then the rules, 6 bytes each: the colour
          (r, g, b) and what it is on a shiny (game/menus/ifpak.c ifpak_shine applies them as Infinite Fusion does)
  bits    N*N bits, bit (head * N + body), least significant bit first within each byte: this pair has a sprite
  dir     (npairs + 1) x u32: the pair's first design in art, in the order of the set bits; its designs end where the next pair's begin
  art     per design {u32 offset, u32 stored size, u32 size, u32 tag}: a pair's main art first (tag 0), then its alternatives in Infinite
          Fusion's order, tag = the sheet's letters as ASCII, first letter in the low byte. The app remembers a chosen design by its tag
  data    one RRT texture per design (gfx.py), LZ4 block compressed (stored == size: not compressed), a single frame "0001.png"
          whose source size is the 96x96 cell, so the app draws it where it draws any other 96x96 Pokemon picture
"""
import glob
import os
import re
import struct
import sys

import lz4.block
import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))  # assets-pipeline/, for gfx.py
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gfx  # noqa: E402
from if_marshal import load as marshal_load  # noqa: E402

CELL = 96
MAX_DEX = 1000  # Infinite Fusion numbers its base species from 1; the triple fusions start at 1,000,000
SHEETS = os.path.join("Graphics", "CustomBattlers", "spritesheets", "spritesheets_custom")
KEY = bytes([0x4A, 0x8F, 0x2C, 0xE1, 0x73, 0xB5, 0x96, 0x0D, 0x5E, 0xA2, 0x3F, 0xC7, 0x81, 0x14, 0x6B, 0xD9])

# Infinite Fusion ids whose name is not the species enum's, or that have a form PokeRogue calls by the plain name
OVERRIDES = {
    "NIDORANFE": "NIDORAN_F",
    "NIDORANMA": "NIDORAN_M",
    "ORICORIO_1": "ORICORIO",
    "LYCANROC_D": "LYCANROC",
    "MELOETTA_A": "MELOETTA",
    "MINIOR_M": "MINIOR",
    "SHELLOS_W": "SHELLOS",
    "GASTRODON_W": "GASTRODON",
}


class PackError(Exception):
    pass


def norm(s):
    return re.sub(r"[^A-Z0-9]", "", s.upper())


def read_species(if_dir):
    """[(dex number, internal id)] of the base species, from Data/species.dat"""
    path = os.path.join(if_dir, "Data", "species.dat")
    if not os.path.isfile(path):
        raise PackError(f"{path} is missing: is this an Infinite Fusion folder?")
    raw = open(path, "rb").read()
    xored = bytes(b ^ KEY[i % len(KEY)] for i, b in enumerate(raw))
    data = None
    for blob in (xored, raw):  # the game tries the xored file, then the plain one
        try:
            data = marshal_load(blob)
            break
        except Exception:  # noqa: BLE001 - a wrong guess of the encoding fails in many ways
            continue
    if not isinstance(data, dict):
        raise PackError("Data/species.dat could not be read")
    out = {}
    for k, v in data.items():
        if isinstance(k, int) or not hasattr(v, "ivars"):
            continue
        num, ident = v.ivars.get("@id_number"), v.ivars.get("@id")
        if isinstance(num, int) and ident is not None:
            out[num] = str(ident)
    return sorted(out.items())


def read_enum(path):
    """{NAME: id} of the species enum (species-id.ts), base species only"""
    out = {}
    for line in open(path, encoding="utf-8"):
        m = re.match(r"\s*([A-Z0-9_]+)\s*=\s*(\d+)\s*,?", line)
        if m:
            out[m.group(1)] = int(m.group(2))
    if len(out) < 500:
        raise PackError(f"{path} does not look like the species enum")
    return out


def match_species(species, enum):
    """{Infinite Fusion dex number: PokeRogue species id} for the species both games have"""
    by_norm = {norm(k): v for k, v in enum.items()}
    out, taken = {}, set()
    for num, ident in species:
        if num >= MAX_DEX:
            continue  # the triple fusions and other specials past the base dex
        if ident.upper() in OVERRIDES:
            sid = enum.get(OVERRIDES[ident.upper()])
        else:
            sid = by_norm.get(norm(ident))
        if sid is None or sid in taken or sid >= 0x10000:
            continue  # the first Infinite Fusion entry of a species keeps it
        out[num] = sid
        taken.add(sid)
    return out


def read_shiny(if_dir):
    """{Infinite Fusion dex number: [(r, g, b, shiny r, g, b)]} in the file's order, {} when there is no such file"""
    found = sorted(glob.glob(os.path.join(glob.escape(if_dir), "Data", "Scripts", "**", "SHINY_COLOR_OFFSETS.rb"), recursive=True))
    if not found:
        return {}
    out = {}
    for m in re.finditer(r"^\s*(\d+)\s*=>\s*\{(.*?)\}", open(found[0], encoding="utf-8", errors="replace").read(), re.M):
        colours = dict(re.findall(r'(\w+):\s*"([^"]*)"', m.group(2)))  # a key given twice is its last value, as in Ruby
        rules = [bytes.fromhex(v[1:7] + v[9:15]) for v in colours.values() if re.fullmatch(r"#[0-9a-fA-F]{6}\.#[0-9a-fA-F]{6}", v)]
        if rules:
            out[int(m.group(1))] = [tuple(r) for r in rules]
    return out


def sheet_files(if_dir):
    """[(head, alt letters, path)] sorted by head, then main art first"""
    out = []
    for p in glob.glob(os.path.join(if_dir, SHEETS, "*", "*.png")):
        head = os.path.basename(os.path.dirname(p))
        m = re.fullmatch(r"(\d+)([a-z]{0,4})\.png", os.path.basename(p))
        if head.isdigit() and m and m.group(1) == head:
            out.append((int(head), m.group(2), p))
    return sorted(out, key=lambda t: (t[0], len(t[1]), t[1]))


def tag_of(alt):
    """The design's tag in the pack: 0 for the main art, else its letters as ASCII, the first in the low byte"""
    return int.from_bytes(alt.encode("ascii"), "little")


def cells(path):
    """[(body number, 96x96 RGBA cell)] of the cells that show something"""
    rgba = gfx.load_rgba(path)
    H, W = rgba.shape[:2]
    cols = W // CELL
    for r in range(H // CELL):
        for c in range(cols):
            cell = rgba[r * CELL : (r + 1) * CELL, c * CELL : (c + 1) * CELL]
            if (cell[..., 3] > 0).any():
                yield r * cols + c, cell


def encode_cell(cell):
    """One cell as an RRT texture with one trimmed frame named 0001.png, source size 96x96"""
    a = cell[..., 3] > 0
    ys, xs = np.nonzero(a.any(axis=1))[0], np.nonzero(a.any(axis=0))[0]
    y0, y1, x0, x1 = ys[0], ys[-1] + 1, xs[0], xs[-1] + 1
    frame = (x0, y0, x1 - x0, y1 - y0, x0, y0, CELL, CELL)
    data, _ = gfx.encode(np.ascontiguousarray(cell), [frame], ["0001.png"])
    return data


def _job(arg):
    """One sheet -> [(body, LZ4 of the RRT texture, size)] for the bodies Infinite Fusion and PokeRogue share"""
    path, bodies = arg
    out = []
    for body, cell in cells(path):
        if body in bodies:
            raw = encode_cell(cell)
            c = lz4.block.compress(raw, mode="high_compression", compression=12, store_size=False)
            out.append((body, c if len(c) < len(raw) else raw, len(raw)))
    return out


def build(if_dir, enum_path, out_path, jobs=1, log=print):
    species = read_species(if_dir)
    pr_of_if = match_species(species, read_enum(enum_path))
    sheets = [s for s in sheet_files(if_dir) if s[0] in pr_of_if]
    if not sheets:
        raise PackError(f"no sprite sheets for the shared species under {os.path.join(if_dir, SHEETS)}")
    n = max(pr_of_if) + 1
    shiny = read_shiny(if_dir)
    log(f"Infinite Fusion: {len(species)} species, {len(pr_of_if)} also in PokeRogue, {len(sheets)} sprite sheets")
    bodies = frozenset(pr_of_if)

    tmp = out_path + ".data"
    designs = {}  # (head, body) -> [(offset in tmp, stored, size, tag)], main art first because the sheets come main first
    nart = 0
    with open(tmp, "wb") as data:
        work = [(p, bodies) for _h, _alt, p in sheets]
        if jobs > 1:
            from multiprocessing import Pool

            pool = Pool(jobs)
            results = pool.imap(_job, work, chunksize=2)
        else:
            pool, results = None, map(_job, work)
        for k, ((head, alt, _p), sprites) in enumerate(zip(sheets, results), 1):
            for body, blob, size in sprites:
                designs.setdefault((head, body), []).append((data.tell(), len(blob), size, tag_of(alt)))
                data.write(blob)
                data.write(b"\0" * (-len(blob) & 3))
                nart += 1
            if k % 300 == 0:
                log(f"  {k}/{len(sheets)} sheets, {len(designs)} fusions, {nart} designs")
        if pool:
            pool.close()
            pool.join()

    pairs = sorted(designs)
    bits = bytearray((n * n + 7) // 8)
    for head, body in pairs:
        i = head * n + body
        bits[i >> 3] |= 1 << (i & 7)
    with open(out_path, "wb") as f:
        f.write(b"\0" * 40)
        map_off = f.tell()
        f.write(b"".join(struct.pack("<H", pr_of_if.get(i, 0)) for i in range(n)))
        f.write(b"\0" * (-f.tell() & 3))
        shiny_off = f.tell()
        rules = [shiny.get(i, []) if i in pr_of_if else [] for i in range(n)]
        first = 0
        for r in rules:
            f.write(struct.pack("<I", first))
            first += len(r)
        f.write(struct.pack("<I", first))
        f.write(b"".join(bytes(c) for r in rules for c in r))
        bits_off = f.tell()
        f.write(bytes(bits))
        f.write(b"\0" * (-f.tell() & 3))
        dir_off = f.tell()
        first = 0
        for key in pairs:
            f.write(struct.pack("<I", first))
            first += len(designs[key])
        f.write(struct.pack("<I", first))
        art_off = f.tell()
        data_off = art_off + 16 * nart
        for key in pairs:
            for off, stored, size, tag in designs[key]:
                f.write(struct.pack("<IIII", data_off + off, stored, size, tag))
        with open(tmp, "rb") as data:
            while True:
                chunk = data.read(1 << 20)
                if not chunk:
                    break
                f.write(chunk)
        f.seek(0)
        f.write(struct.pack("<4sIIIIIIIII", b"IFP1", 2, n, len(pairs), map_off, bits_off, dir_off, art_off, shiny_off, 0))
    os.remove(tmp)
    size = os.path.getsize(out_path)
    log(f"ifusion.pak: {len(pairs)} fusions, {nart} designs, shiny colours for {sum(map(bool, rules))} species, {size / 1e6:.0f} MB")
    return {"shiny": sum(map(bool, rules)), "pairs": len(pairs), "designs": nart, "bytes": size, "species": len(pr_of_if)}


def main():
    import argparse

    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--if-dir", required=True, help="the Infinite Fusion folder (the one with Data/ and Graphics/)")
    ap.add_argument("--species-enum", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "species-ids.txt"),
                    help="PokeRogue's species ids as NAME = id lines (upstream's src/enums/species-id.ts, or the species-ids.txt next to this file)")
    ap.add_argument("--out", required=True, help="where to write ifusion.pak")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    a = ap.parse_args()
    try:
        build(a.if_dir, a.species_enum, a.out, a.jobs)
    except PackError as e:
        print(f"error: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

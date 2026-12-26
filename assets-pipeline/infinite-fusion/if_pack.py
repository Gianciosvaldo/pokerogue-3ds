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
  Graphics/CustomBattlers/Sprites to import/<head>.<body><alt>.png and local_sprites/indexed/<head>/<head>.<body><alt>.png
                                                                single pictures, the user's own drawings: Infinite Fusion's own names and folders
                                                                (Scripts/999_Main sorts the first into the second when it starts). One with the
                                                                name of a sheet's design takes its place, as it does there. 96x96, or three times
                                                                that. Our addition: a Pokemon can be written by its name (150.sprigatito.png), the
                                                                only way for one that Infinite Fusion does not have
A cell with a visible pixel is the sprite of "head fused with body". PokeRogue's first species is the head (its fused name takes the head's
first half, as Infinite Fusion's does), so the pair is (first species, fusion species).

Pokemon that only single pictures name get numbers after Infinite Fusion's own in the pack.

Dex numbers differ between the two games (Infinite Fusion's own order after the first generations), so species are matched by name:
the internal id with everything but letters and digits dropped, against the species enum's names (species-id.ts). Those with several
internal ids per name (Oricorio, Lycanroc, Castform's weathers, ...) are forms: the first is the Pokemon's, and the sprites of the others (FORMS)
are further designs of the same pair, after its own, picked with Design like any other (lorenzo 2026-12-26). A pair whose only art is a
form's shows that one.

ifusion.pak (little endian), see game/menus/ifpak.c for the reader:
  header  40 bytes: "IFP1", u32 version = 2, u32 N (dex numbers are 1..N-1), u32 npairs, u32 map_off, u32 bits_off, u32 dir_off, u32 art_off,
          u32 shiny_off, u32 0
  map     N x u16: the PokeRogue species id of each Infinite Fusion dex number, 0 = none
  shiny   (N + 1) x u32: the dex number's first colour rule, its rules end where the next one's begin; then the rules, 6 bytes each: the colour
          (r, g, b) and what it is on a shiny (game/menus/ifpak.c ifpak_shine applies them as Infinite Fusion does)
  bits    N*N bits, bit (head * N + body), least significant bit first within each byte: this pair has a sprite
  dir     (npairs + 1) x u32: the pair's first design in art, in the order of the set bits; its designs end where the next pair's begin
  art     per design {u32 offset, u32 stored size, u32 size, u32 tag}: a pair's main art first (tag 0), then its alternatives in Infinite
          Fusion's order, tag = the sheet's letters as ASCII, first letter in the low byte; a design drawn for a form has the top bit set instead
          (form_tag). The app remembers a chosen design by its tag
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

# Infinite Fusion ids that are a further form of a Pokemon PokeRogue has: id -> (that Pokemon, the form's number in a design's tag, 1..14).
# The numbers are in the players' saved choices: never renumber them, only add.
FORMS = {
    "ORICORIO_2": ("ORICORIO", 1),
    "ORICORIO_3": ("ORICORIO", 2),
    "ORICORIO_4": ("ORICORIO", 3),
    "LYCANROC_N": ("LYCANROC", 4),
    "MELOETTA_P": ("MELOETTA", 5),
    "U_NECROZMA": ("NECROZMA", 6),
    "MINIOR_C": ("MINIOR", 7),
    "CASTFORM_SUNNY": ("CASTFORM", 8),
    "CASTFORM_RAINY": ("CASTFORM", 9),
    "CASTFORM_SNOWY": ("CASTFORM", 10),
    "SHELLOS_E": ("SHELLOS", 11),
    "GASTRODON_E": ("GASTRODON", 12),
}


TO_IMPORT = os.path.join("Graphics", "CustomBattlers", "Sprites to import")
LOCAL = os.path.join("Graphics", "CustomBattlers", "local_sprites", "indexed")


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


def match_forms(species, enum, pr_of_if):
    """{Infinite Fusion dex number: (the dex number that stands for its Pokemon, form number)} for the forms in FORMS"""
    if_of_pr = {v: k for k, v in pr_of_if.items()}
    out = {}
    for num, ident in species:
        name, code = FORMS.get(ident.upper(), (None, 0))
        base = if_of_pr.get(enum.get(name))
        if num < MAX_DEX and num not in pr_of_if and base is not None:
            out[num] = (base, code)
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


def single_files(if_dir):
    """The single pictures' paths, those waiting to be imported last: they are the newer ones, so they win over an imported one of the same name"""
    def pngs(*parts):
        found = glob.glob(os.path.join(glob.escape(if_dir), *parts, "*"))
        return sorted(p for p in found if p.lower().endswith(".png") and os.path.isfile(p))

    return pngs(LOCAL, "*") + pngs(TO_IMPORT)


def parse_single(name, pr_of_if, idents, enum, forms=None):
    """(PokeRogue head, PokeRogue body, the design's tag) of a file name like 150.4.png, 150.4a.png or 150.sprigatito.png; PackError says
    what is wrong. forms is match_forms(): a form's number stands for its Pokemon and makes a design of its own"""
    parts = name[:-4].split(".")
    if len(parts) != 2 or not all(parts):
        raise PackError("the name is not head.body.png, like 150.4.png")
    by_norm = {norm(k): v for k, v in enum.items()}
    forms, codes = forms or {}, []

    def species(s):
        s = s.strip()
        if s.isdigit():
            if int(s) in pr_of_if:
                codes.append(0)
                return pr_of_if[int(s)]
            if int(s) in forms:
                base, code = forms[int(s)]
                codes.append(code)
                return pr_of_if[base]
            known = idents.get(int(s))
            raise PackError(f"number {s} is {known}, a form PokeRogue has no separate Pokemon for" if known else f"Infinite Fusion has no Pokemon number {s}")
        found = by_norm.get(norm(s)) if norm(s) else None
        if found is not None:
            codes.append(0)
        return found

    head, body, alt = species(parts[0]), None, ""
    if head is None:
        raise PackError(f'"{parts[0]}" is not a Pokemon number or name')
    m = re.fullmatch(r"(\d+)([a-z]{0,4})", parts[1].strip().lower())
    if m:
        body, alt = species(m.group(1)), m.group(2)
    else:
        body = species(parts[1])  # the whole name first: Porygon-Z is not a design "z" of Porygon
        if body is None:
            body, alt = species(parts[1].strip()[:-1]), parts[1].strip()[-1:].lower()
    if body is None or (alt and not re.fullmatch("[a-z]+", alt)):
        raise PackError(f'"{parts[1]}" is not a Pokemon number or name')
    return head, body, form_tag(alt, codes[0], codes[1])


def read_single(path):
    """(96x96 RGBA picture, what to say about it or None); PackError when it can't be used"""
    try:
        rgba = gfx.load_rgba(path)
    except Exception as e:  # noqa: BLE001 - a file of any kind can carry the name
        raise PackError("it can't be opened as a picture") from e
    h, w = rgba.shape[:2]
    note = None
    if (w, h) == (3 * CELL, 3 * CELL):
        small = rgba[1::3, 1::3]
        if not np.array_equal(small.repeat(3, axis=0).repeat(3, axis=1), rgba):
            note = "it is not an exact 3x enlargement, so some pixels are lost"
        rgba = small
    elif (w, h) != (CELL, CELL):
        raise PackError(f"it is {w}x{h}, not 96x96 (or 288x288)")
    if not (rgba[..., 3] > 0).any():
        raise PackError("it is empty")
    if (rgba[..., 3] > 0).all():
        note = "it has no transparent background"
    return rgba, note


def read_singles(if_dir, species, pr_of_if, enum, log):
    """{(PokeRogue head, PokeRogue body, tag): 96x96 picture}. A picture that can't be used is said and left out"""
    idents = dict(species)
    forms = match_forms(species, enum, pr_of_if)
    names = {v: k for k, v in enum.items()}
    out = {}
    for path in single_files(if_dir):
        name = os.path.basename(path)
        try:
            key = parse_single(name, pr_of_if, idents, enum, forms)
            out[key], note = read_single(path)
        except PackError as e:
            log(f"NOTE: {name} is left out: {e}")
            continue
        log(f"  {name}: {names[key[0]]} + {names[key[1]]}{' design ' + tag_name(key[2]) if key[2] else ''}")
        if note:
            log(f"NOTE: {name} is used, but {note}")
    return out


def tag_of(alt):
    """The design's tag in the pack: 0 for the main art, else its letters as ASCII, the first in the low byte"""
    return int.from_bytes(alt.encode("ascii"), "little")


def form_tag(alt, head_form, body_form):
    """The tag of a design: tag_of(alt) when neither half is a form. Else the top bit, the head's and the body's form numbers (4 bits each)
    and the letters in base 27 (at most 4 of them: below 2**20), so that no letters-only tag and no other form's can be the same"""
    if not head_form and not body_form:
        return tag_of(alt)
    n = 0
    for ch in alt:
        n = n * 27 + ord(ch) - ord("a") + 1
    return 0x80000000 | head_form << 24 | body_form << 20 | n


def tag_name(tag):
    """For the log"""
    if tag < 0x80000000:
        return tag.to_bytes(4, "little").rstrip(b"\0").decode("ascii")
    letters, n = "", tag & 0xFFFFF
    while n:
        n, r = divmod(n - 1, 27)
        letters = chr(ord("a") + r) + letters
    return f"of a form {letters}".rstrip()


def order_of(tag):
    """Main art first, then the letters in Infinite Fusion's order; then the forms' designs, in the forms' order and by their letters"""
    if tag < 0x80000000:
        return (0, tag.bit_length() + 7 >> 3, tag.to_bytes(4, "little"))
    return (1, tag >> 20, (tag & 0xFFFFF).to_bytes(4, "big"))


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


def pack_cell(cell):
    """(LZ4 of the cell's RRT texture, or the texture when that is no smaller, the texture's size)"""
    raw = encode_cell(cell)
    c = lz4.block.compress(raw, mode="high_compression", compression=12, store_size=False)
    return (c if len(c) < len(raw) else raw), len(raw)


def _job(arg):
    """One sheet -> [(body, LZ4 of the RRT texture, size)] for the bodies Infinite Fusion and PokeRogue share"""
    path, bodies = arg
    out = []
    for body, cell in cells(path):
        if body in bodies:
            out.append((body, *pack_cell(cell)))
    return out


def build(if_dir, enum_path, out_path, jobs=1, log=print):
    species = read_species(if_dir)
    enum = read_enum(enum_path)
    pr_of_if = match_species(species, enum)
    forms = match_forms(species, enum, pr_of_if)
    # a dex number -> (the dex number of its Pokemon, form number)
    half = {**{k: (k, 0) for k in pr_of_if}, **forms}
    sheets = [s for s in sheet_files(if_dir) if s[0] in half]
    if not sheets:
        raise PackError(f"no sprite sheets for the shared species under {os.path.join(if_dir, SHEETS)}")
    bodies = frozenset(half)
    nbase = len(pr_of_if)
    singles = read_singles(if_dir, species, pr_of_if, enum, log)
    if_of_pr = {v: k for k, v in pr_of_if.items()}
    for sid in sorted({s for key in singles for s in key[:2]} - set(if_of_pr)):  # Pokemon Infinite Fusion does not have
        if_of_pr[sid] = max(pr_of_if) + 1
        pr_of_if[if_of_pr[sid]] = sid
    singles = {(if_of_pr[h], if_of_pr[b], tag): cell for (h, b, tag), cell in singles.items()}
    n = max(pr_of_if) + 1
    shiny = read_shiny(if_dir)
    log(f"Infinite Fusion: {len(species)} species, {nbase} also in PokeRogue, {len(forms)} further forms of those, {len(sheets)} sprite sheets")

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
            head, head_form = half[head]
            for body, blob, size in sprites:
                body, body_form = half[body]
                tag = form_tag(alt, head_form, body_form)
                if (head, body, tag) in singles:
                    continue  # the user's picture of that name takes its place
                designs.setdefault((head, body), []).append((data.tell(), len(blob), size, tag))
                data.write(blob)
                data.write(b"\0" * (-len(blob) & 3))
                nart += 1
            if k % 300 == 0:
                log(f"  {k}/{len(sheets)} sheets, {len(designs)} fusions, {nart} designs")
        if pool:
            pool.close()
            pool.join()

        for (head, body, tag), cell in singles.items():
            blob, size = pack_cell(cell)
            designs.setdefault((head, body), []).append((data.tell(), len(blob), size, tag))
            data.write(blob)
            data.write(b"\0" * (-len(blob) & 3))
            nart += 1
    for d in designs.values():
        d.sort(key=lambda a: order_of(a[3]))
    if singles:
        log(f"NOTE: {len(singles)} pictures of your own are in")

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
    return {"shiny": sum(map(bool, rules)), "pairs": len(pairs), "designs": nart, "bytes": size, "species": nbase, "own": len(singles)}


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

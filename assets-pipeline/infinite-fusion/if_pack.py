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

Patching: converting every sheet takes minutes, and a new batch of the user's own pictures changes none of them. So build() is given the
pack it made last time (previous) and, when nothing but the user's own pictures was added or changed since, copies that pack's art and
converts only those pictures (a few seconds). That is checked, not assumed: the earlier pack must be byte for byte the one this code wrote
(the state file next to it holds its size and SHA-256), the sheets, the species list, the shiny colours and these tools must be the same
(one signature of them), and no picture of the user's may have been taken away, because the sheet art it took the place of is not in the
pack any more. Anything else, or any doubt, makes the whole pack from the sheets as before.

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
import hashlib
import json
import os
import re
import shutil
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
    "TORNADUS_T": ("TORNADUS", 13),
    "THUNDURUS_T": ("THUNDURUS", 14),
    "LANDORUS_T": ("LANDORUS", 15),  # the last number: a tag has 4 bits for each half's
}

# Numbers Infinite Fusion's sprite list and Hoenn game use that the Kanto game's species.dat does not have yet
LATER = {577: "TORNADUS", 578: "TORNADUS_T", 579: "THUNDURUS", 580: "THUNDURUS_T", 581: "LANDORUS", 582: "LANDORUS_T"}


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


def with_later(species, enum):
    """species with the LATER numbers it lacks, those of Pokemon PokeRogue has; a number or Pokemon the game's own file names is left alone"""
    nums, idents = {n for n, _ in species}, {i for _, i in species}
    more = [(n, i) for n, i in LATER.items() if n not in nums and i not in idents and i.removesuffix("_T") in enum]
    return sorted(species + more)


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


STATE_VERSION = 1


def state_path(pak):
    """Next to a pack: what it was made from, so that the next run can add to it instead of making it again"""
    return pak + ".state.json"


def file_sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 22), b""):
            h.update(chunk)
    return h.hexdigest()


def code_signature(enum_path):
    """The tools that make a design's bytes: this converter, its reader of Infinite Fusion's file, the species list, the texture encoder"""
    here, pipe = os.path.dirname(os.path.abspath(__file__)), os.path.dirname(os.path.abspath(gfx.__file__))
    h = hashlib.sha256()
    for p in (os.path.join(here, "if_pack.py"), os.path.join(here, "if_marshal.py"), enum_path, os.path.join(pipe, "gfx.py"), os.path.join(pipe, "rpak.py")):
        h.update(os.path.basename(p).encode() + b"\0")
        try:
            h.update(open(p, "rb").read())
        except OSError:
            h.update(b"?")
    return h.hexdigest()


def sheets_signature(if_dir, enum_path):
    """Everything a pack is made from except the user's own pictures: the sheets (names, sizes, times), the species list, the shiny colours, the tools"""
    h = hashlib.sha256(code_signature(enum_path).encode())
    root = os.path.join(if_dir, SHEETS)
    for dirpath, dirs, files in os.walk(root):
        dirs.sort()
        for f in sorted(files):
            p = os.path.join(dirpath, f)
            st = os.stat(p)
            h.update(f"{os.path.relpath(p, root)} {st.st_size} {st.st_mtime_ns}\n".encode())
    h.update(open(os.path.join(if_dir, "Data", "species.dat"), "rb").read())
    for f in sorted(glob.glob(os.path.join(glob.escape(if_dir), "Data", "Scripts", "**", "SHINY_COLOR_OFFSETS.rb"), recursive=True)):
        h.update(b"\0" + open(f, "rb").read())
    return h.hexdigest()


def single_key(key):
    head, body, tag = key
    return f"{head}.{body}.{tag}"


def single_hashes(singles):
    """{"head.body.tag": SHA-256 of the 96x96 picture's pixels} of the user's own pictures, by PokeRogue's species ids"""
    return {single_key(k): hashlib.sha256(np.ascontiguousarray(c).tobytes()).hexdigest() for k, c in singles.items()}


def write_pak(out_path, n, pr_of_if, rules, designs, write_data):
    """Writes the pack: the tables, then write_data(file) for the art. designs: {(head, body): [(offset in the art, stored size, size, tag)]},
    main art first. Returns (pairs, designs written)"""
    for d in designs.values():
        d.sort(key=lambda a: order_of(a[3]))
    pairs = sorted(designs)
    nart = sum(len(designs[k]) for k in pairs)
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
        write_data(f)
        f.seek(0)
        f.write(struct.pack("<4sIIIIIIIII", b"IFP1", 2, n, len(pairs), map_off, bits_off, dir_off, art_off, shiny_off, 0))
    return len(pairs), nart


def read_previous(path):
    """What a pack this code made holds, to build on: n, the species map as a list, the shiny rules per dex number, the designs
    ({(head, body): [(offset in the art, stored size, size, tag)]}) and where the art is. PackError when it is not a whole pack"""
    size = os.path.getsize(path)
    with open(path, "rb") as f:
        head = f.read(40)
        if len(head) < 40:
            raise PackError("too short")
        magic, ver, n, npairs, map_off, bits_off, dir_off, art_off, shiny_off, zero = struct.unpack("<4sIIIIIIIII", head)
        if magic != b"IFP1" or ver != 2 or zero or not 40 <= map_off <= shiny_off <= bits_off <= dir_off <= art_off <= size:
            raise PackError("not an ifusion.pak of this version")
        f.seek(dir_off)
        first = struct.unpack(f"<{npairs + 1}I", f.read(4 * (npairs + 1)))
        nart = first[npairs]
        data_off = art_off + 16 * nart
        if first[0] != 0 or data_off > size or art_off != dir_off + 4 * (npairs + 1) or any(a > b for a, b in zip(first, first[1:])):
            raise PackError("its tables do not fit")
        f.seek(art_off)
        art = np.frombuffer(f.read(16 * nart), "<u4").reshape(nart, 4)
        f.seek(map_off)
        pr_of_if = list(struct.unpack(f"<{n}H", f.read(2 * n)))
        f.seek(shiny_off)
        at = struct.unpack(f"<{n + 1}I", f.read(4 * (n + 1)))
        raw = f.read(6 * at[n])
        f.seek(bits_off)
        bits = np.frombuffer(f.read((n * n + 7) // 8), np.uint8)
    if len(raw) != 6 * at[n] or at[0] != 0 or any(a > b for a, b in zip(at, at[1:])):
        raise PackError("its shiny colours do not fit")
    found = np.flatnonzero(np.unpackbits(bits, bitorder="little")[: n * n])
    if len(found) != npairs:
        raise PackError("its pairs do not add up")
    if nart and (int(art[:, 0].min()) < data_off or int((art[:, 0].astype(np.int64) + art[:, 1]).max()) > size):
        raise PackError("a design lies outside the art")
    designs = {}
    rows = art.tolist()
    for k, i in enumerate(found.tolist()):
        designs[divmod(i, n)] = [(off - data_off, stored, sz, tag) for off, stored, sz, tag in rows[first[k] : first[k + 1]]]
    rules = [[tuple(raw[6 * j : 6 * j + 6]) for j in range(at[i], at[i + 1])] for i in range(n)]
    return {"n": n, "pr_of_if": pr_of_if, "rules": rules, "designs": designs, "data_off": data_off, "data_len": size - data_off}


def patch(previous, out_path, singles, hashes, base, log):
    """Adds the user's new or changed pictures to the pack made last time, converting only those. Returns build()'s stats, or None when that
    pack can not be built on (the reason goes to the log): the caller then makes the whole pack"""
    try:
        st = json.load(open(state_path(previous), encoding="utf-8"))
        if st.get("version") != STATE_VERSION:
            raise PackError("it was made by another version")
        if st["base"] != base:
            raise PackError("the sheets, the species list, the shiny colours or the tools changed")
        if os.path.getsize(previous) != st["size"] or file_sha256(previous) != st["sha256"]:
            raise PackError("the pack is not the one the state file describes")
        gone = sorted(set(st["singles"]) - set(hashes))
        if gone:
            raise PackError(f"the picture of {gone[0]} was taken away or can't be used now, and the art under it is not in the pack")
        old = read_previous(previous)
    except (OSError, ValueError, KeyError, TypeError, struct.error, PackError) as e:
        log(f"  making the whole pack, not adding to the earlier one: {e}")
        return None

    changed = [k for k in singles if hashes[single_key(k)] != st["singles"].get(single_key(k))]
    pr_of_if = {dex: sid for dex, sid in enumerate(old["pr_of_if"]) if sid}
    if_of_pr = {sid: dex for dex, sid in pr_of_if.items()}
    n = old["n"]
    for sid in sorted({s for key in changed for s in key[:2]} - set(if_of_pr)):  # Pokemon Infinite Fusion does not have, new this time
        if_of_pr[sid] = n
        pr_of_if[n] = sid
        n += 1
    designs = {k: list(v) for k, v in old["designs"].items()}
    blobs, pos = [], old["data_len"]
    for head, body, tag in changed:
        blob, size = pack_cell(singles[(head, body, tag)])
        entry = (pos, len(blob), size, tag)
        mine = designs.setdefault((if_of_pr[head], if_of_pr[body]), [])
        mine[:] = [a for a in mine if a[3] != tag] + [entry]  # the user's picture takes the place of the art of that name
        blobs.append(blob + b"\0" * (-len(blob) & 3))
        pos += len(blobs[-1])
    rules = old["rules"] + [[] for _ in range(n - old["n"])]

    def write_data(f):
        with open(previous, "rb") as src:
            src.seek(old["data_off"])
            shutil.copyfileobj(src, f, 1 << 22)
        for b in blobs:
            f.write(b)

    npairs, nart = write_pak(out_path, n, pr_of_if, rules, designs, write_data)
    size = os.path.getsize(out_path)
    species = st["species"]
    write_state(out_path, base, hashes, species)
    log(f"NOTE: only your {len(changed)} new or changed pictures were converted; everything else was reused from the pack made last time")
    log(f"ifusion.pak: {npairs} fusions, {nart} designs, shiny colours for {sum(map(bool, rules))} species, {size / 1e6:.0f} MB")
    return {"shiny": sum(map(bool, rules)), "pairs": npairs, "designs": nart, "bytes": size, "species": species, "own": len(singles), "patched": len(changed)}


def write_state(out_path, base, hashes, species):
    json.dump({"version": STATE_VERSION, "base": base, "singles": hashes, "size": os.path.getsize(out_path), "sha256": file_sha256(out_path),
               "species": species}, open(state_path(out_path), "w", encoding="utf-8"))


def build(if_dir, enum_path, out_path, jobs=1, log=print, previous=None):
    """Writes the pack to out_path (and its state file). previous: the pack made last time, to add to when only the user's own pictures changed"""
    enum = read_enum(enum_path)
    species = with_later(read_species(if_dir), enum)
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
    base, hashes = sheets_signature(if_dir, enum_path), single_hashes(singles)
    if previous and os.path.isfile(previous) and not os.path.isfile(state_path(previous)):
        log("  making the whole pack, not adding to the earlier one: it has no state file (made by an older converter)")
    if previous and os.path.isfile(previous) and os.path.isfile(state_path(previous)):
        try:
            stats = patch(previous, out_path, singles, hashes, base, log)
        except Exception as e:  # noqa: BLE001 - the whole pack is the proven way: a failure here must not leave the player without sprites
            log(f"  adding to the earlier pack failed ({e!r}), so the whole pack is made")
            stats = None
        if stats:
            if singles:
                log(f"NOTE: {len(singles)} pictures of your own are in")
            return stats
    matched = frozenset(pr_of_if)  # the dex numbers Infinite Fusion itself has: only they can have shiny colours
    if_of_pr = {v: k for k, v in pr_of_if.items()}
    for sid in sorted({s for key in singles for s in key[:2]} - set(if_of_pr)):  # Pokemon Infinite Fusion does not have
        if_of_pr[sid] = max(*pr_of_if, *forms) + 1  # past the forms' numbers too
        pr_of_if[if_of_pr[sid]] = sid
    singles = {(if_of_pr[h], if_of_pr[b], tag): cell for (h, b, tag), cell in singles.items()}
    n = max(*pr_of_if, *forms) + 1  # over the forms' numbers: a later run adds new Pokemon at n (patch), which must not be one of those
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
    if singles:
        log(f"NOTE: {len(singles)} pictures of your own are in")

    rules = [shiny.get(i, []) if i in matched else [] for i in range(n)]

    def write_data(f):
        with open(tmp, "rb") as data:
            shutil.copyfileobj(data, f, 1 << 22)

    npairs, nart = write_pak(out_path, n, pr_of_if, rules, designs, write_data)
    os.remove(tmp)
    size = os.path.getsize(out_path)
    write_state(out_path, base, hashes, nbase)
    log(f"ifusion.pak: {npairs} fusions, {nart} designs, shiny colours for {sum(map(bool, rules))} species, {size / 1e6:.0f} MB")
    return {"shiny": sum(map(bool, rules)), "pairs": npairs, "designs": nart, "bytes": size, "species": nbase, "own": len(singles)}


def main():
    import argparse

    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--if-dir", required=True, help="the Infinite Fusion folder (the one with Data/ and Graphics/)")
    ap.add_argument("--species-enum", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "species-ids.txt"),
                    help="PokeRogue's species ids as NAME = id lines (upstream's src/enums/species-id.ts, or the species-ids.txt next to this file)")
    ap.add_argument("--out", required=True, help="where to write ifusion.pak")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    ap.add_argument("--previous", help="the ifusion.pak made last time (with its .state.json next to it): when only your own pictures changed, "
                    "they are added to it and nothing else is converted again")
    a = ap.parse_args()
    try:
        build(a.if_dir, a.species_enum, a.out, a.jobs, previous=a.previous)
    except PackError as e:
        print(f"error: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

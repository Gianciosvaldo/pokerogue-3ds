#!/usr/bin/env python3
"""if_ui.py over a made-up Infinite Fusion folder (flat coloured pictures of the right sizes, two beeps): which pictures end up in ifui.pak, at which size,
the backdrop's layout, the wallpapers without their arrows, sounds kept or skipped, and a refusal of a folder whose pictures are not the known ones.

    python3 assets-pipeline/tests/if_ui_test.py        (needs numpy, Pillow, lz4; ffmpeg and a C compiler for the sounds)
"""
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import wave

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "infinite-fusion"))
sys.path.insert(0, os.path.join(HERE, ".."))
sys.path.insert(0, HERE)
import if_pack_test as T  # noqa: E402
import if_ui  # noqa: E402
import rpak  # noqa: E402

SEA, PANEL, BUTTON, EDGE = (10, 20, 200), (200, 200, 200), (250, 250, 250), (30, 30, 30)


def save(d, rel, small):
    """`small` (h, w, 4) doubled, as Infinite Fusion's pictures are"""
    p = os.path.join(d, "Graphics", *rel)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    Image.fromarray(np.repeat(np.repeat(small, 2, 0), 2, 1)).save(p)


def flat(w, h, rgb):
    a = np.zeros((h, w, 4), np.uint8)
    a[:] = (*rgb, 255)
    return a


def make_ui(d):
    """Everything if_ui.py reads, drawn here: no Infinite Fusion art"""
    st = ("Pictures", "Storage")
    save(d, (*st, "bg.png"), flat(256, 192, SEA))
    main = np.zeros((192, 256, 4), np.uint8)
    main[:, :89] = (*PANEL, 255)
    main[:, 88] = (*EDGE, 255)
    for x0, x1 in ((93, 177), (193, 252)):
        main[160:183, x0:x1] = (*EDGE, 255)
        main[161:182, x0 + 1 : x1 - 1] = (*BUTTON, 255)
    save(d, (*st, "overlay_main.png"), main)
    for n in range(if_ui.WALLPAPERS):
        save(d, (*st, "Wallpapers", f"box_{n}.png"), flat(162, 148, (n * 10, 100, 50)))
    for k, f in enumerate(if_ui.HANDS.values()):
        save(d, (*st, f.replace(".png", ".PNG" if k % 2 else ".png")), flat(32, 32, (255, k * 40, 0)))  # both spellings, as installed
    save(d, ("Pictures", "DNAbg.png"), flat(256, 192, (0, 255, 0)))
    save(d, ("Items", "DNASPLICERS.png"), flat(24, 24, (90, 90, 90)))
    save(d, ("Pictures", "Confetti", "confetti_white.png"), flat(8, 8, (255, 255, 255)))
    for folder, f, sec in (("SE", "PC open.ogg", 0.2), ("SE", "PC close.ogg", 0.1), ("BGM", "fusion_short.mp3", 0.5)):
        p = os.path.join(d, "Audio", folder, f)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with wave.open(p, "wb") as w:  # a wav by another name: ffmpeg looks inside
            w.setnchannels(1), w.setsampwidth(2), w.setframerate(22050)
            t = np.arange(int(22050 * sec))
            w.writeframes((np.sin(t * 0.2) * 9000).astype("<i2").tobytes())


def frames(blob):
    """{name: (w, h)} of an RRT texture"""
    magic, kind, _gpu, npages, nframes, npal, _w, _h, _nb = struct.unpack_from("<4sBBHHHHHI", blob)
    assert magic == b"RRT1"
    off = 20 + 4 * npal + 4 * npages
    names = off + 20 * nframes
    out = {}
    for i in range(nframes):
        r = struct.unpack_from("<HHHHHhhHHH", blob, off + 20 * i)
        n = names + r[9]
        out[blob[n : blob.index(b"\0", n)].decode()] = (r[7], r[8])
    return out


def main():
    with tempfile.TemporaryDirectory() as t:
        d, out = os.path.join(t, "if"), os.path.join(t, "ifui.pak")
        make_ui(d)
        pc = if_ui.pc(d)
        top, strip = pc["top"], pc["strip"]
        assert top.shape == (240, 400, 4) and (top[..., 3] == 255).all()

        def is_(y, x, rgb):
            assert tuple(top[y, x, :3]) == rgb, (y, x, top[y, x])

        for y in (0, 100, 239):
            is_(y, 0, PANEL), is_(y, 193, PANEL), is_(y, 194, EDGE), is_(y, 195, SEA)  # the panel, 90 wide with its margin, widened to 196: its own edge is kept
        for y, h in ((36, 30), (76, 110)):  # the two plates, 184 wide at x 206
            is_(y, 206, EDGE), is_(y + h - 1, 389, EDGE), is_(y + 1, 207, BUTTON), is_(y + h - 2, 388, BUTTON)
            is_(y - 1, 300, SEA), is_(y + h, 300, SEA), is_(y + 5, 205, SEA), is_(y + 5, 390, SEA)
        assert strip.shape == (36, 320, 4) and tuple(strip[0, 0, :3]) == tuple(strip[35, 319, :3]) == EDGE and tuple(strip[1, 1, :3]) == tuple(strip[34, 318, :3]) == BUTTON
        wall = if_ui.wallpaper(d, 3)
        assert wall.shape == (148, 162, 4) and not wall[:25, :20, 3].any() and not wall[:25, 142:, 3].any()
        assert wall[:25, 20:142, 3].all() and wall[25:, :, 3].all()

        enc = os.path.join(t, "dspadpcm")
        subprocess.run(["cc", "-O2", "-o", enc, os.path.join(HERE, "..", "tools", "dspadpcm.c"), "-lm"], check=True)
        logs = []
        assert if_ui.build(d, out, enc, logs.append) == {"pictures": 20, "sounds": 3}, logs
        r = rpak.Reader(out)
        want = {"images/ifui/pc", "images/ifui/hand", "images/ifui/fusion"} | {f"images/ifui/wall_{n}" for n in range(17)} | set(if_ui.SOUNDS)
        assert set(r.keys()) == want, set(r.keys()) ^ want
        # the names sd-builder/tests/check_game_image_keys.py lets the game ask for because this pack has them: it does
        with open(os.path.join(HERE, "..", "..", "sd-builder", "tests", "image_keys_allow.txt"), encoding="utf-8") as f:
            allowed = {line.split("#", 1)[0].strip() for line in f if line.startswith("images/ifui/") and "%" not in line}
        assert allowed and allowed <= want, allowed - want
        assert frames(r.read("images/ifui/pc")) == {"top": (400, 240), "strip": (320, 36)}
        assert frames(r.read("images/ifui/wall_16")) == {"wall": (162, 148)}
        assert frames(r.read("images/ifui/hand")) == {k: (32, 32) for k in ("point_1", "point_2", "grab", "fist")}
        assert frames(r.read("images/ifui/fusion")) == {"bg": (256, 192), "splicer": (24, 24), "confetti": (16, 16)}
        assert all(r.read(k)[:4] == b"RSN1" for k in if_ui.SOUNDS)
        assert r.index["audio/bgm/ifui/fusion"][3] == rpak.CODEC_RAW, "a streamed track must be stored as it is"

        # the title screen's Pokemon: one trimmed picture per species with a base sheet, under PokeRogue's id; none without the species list
        assert if_ui.title_mons(d) == {}
        os.makedirs(os.path.join(d, "Data"), exist_ok=True)
        with open(os.path.join(d, "Data", "species.dat"), "wb") as f:
            f.write(T.dump_species([(1, "BULBASAUR"), (2, "IVYSAUR"), (3, "VENUSAUR")]))  # 1 has no base sheet here
        sheet = np.zeros((960, 960, 4), np.uint8)
        sheet[26:86, 20:70] = (200, 0, 0, 255)  # cell 0: the main art
        sheet[100:110, 100:110] = (0, 0, 200, 255)  # another cell: not used
        os.makedirs(os.path.join(d, if_ui.BASE_SHEETS), exist_ok=True)
        Image.fromarray(sheet).save(os.path.join(d, if_ui.BASE_SHEETS, "2.png"))
        Image.fromarray(np.zeros((960, 960, 4), np.uint8)).save(os.path.join(d, if_ui.BASE_SHEETS, "3.png"))  # an empty first cell
        mons = if_ui.title_mons(d)
        assert list(mons) == [2] and frames(mons[2]) == {"0001.png": (96, 96)}, mons.keys()
        if_ui.build(d, out, enc, logs.append)
        assert "images/ifui/title/2" in rpak.Reader(out).keys()  # what the allow list's images/ifui/title/%u stands for

        # no encoder, or a sound that is missing: the pictures all the same
        assert if_ui.build(d, out, None, logs.append) == {"pictures": 20, "sounds": 0}
        os.remove(os.path.join(d, "Audio", "SE", "PC open.ogg"))
        assert if_ui.build(d, out, enc, logs.append) == {"pictures": 20, "sounds": 2}
        # a missing picture, another size, or one that is not doubled: refused, and no file is made
        os.remove(out)
        for spoil in ("missing", "size", "not doubled"):
            bad = os.path.join(t, "bad")
            shutil.copytree(d, bad)
            p = os.path.join(bad, "Graphics", "Pictures", "Storage", "Wallpapers", "box_7.png")
            if spoil == "missing":
                os.remove(p)
            elif spoil == "size":
                Image.fromarray(flat(300, 296, (1, 2, 3))).save(p)
            else:
                a = flat(324, 296, (1, 2, 3))
                a[5, 5] = (9, 9, 9, 255)
                Image.fromarray(a).save(p)
            try:
                if_ui.build(bad, out, None, logs.append)
                raise AssertionError(f"{spoil}: accepted")
            except if_ui.UiError as e:
                assert "box_7" in str(e), e
            assert not os.path.exists(out)
            shutil.rmtree(bad)
    print("if_ui_test: OK")


if __name__ == "__main__":
    main()

"""Infinite Fusion's PC and fusion scene pictures and sounds -> ifui.pak, an optional RPAK (rpak.py) the 3DS app mounts after its own five packs.

lorenzo 2026-12-23: the PC of Classic (Fusion) should look like Infinite Fusion's, and "there is also more content in my folder of infinite fusion
regarding fusion animations". The art is somebody else's, so nothing of it is in Git: this runs on the user's PC over their own Infinite Fusion folder.
Without the pack the PC is drawn with PokeRogue's windows and there is no fusion scene.

Infinite Fusion draws its screens at twice their size, so every picture here is halved back (each 2x2 block is one colour; `halve` checks it).

  images/ifui/pc        frame "top", 400x240: the top screen's backdrop, the info panel (widened to INFO_W) and two plates for the counts and the moves;
                        frame "strip", 320x36: the plate the party stands on, on the bottom screen
  images/ifui/wall_<n>  162x148, box wallpapers 0..16 without their two arrows (there is one box)
  images/ifui/hand      32x32 frames "point_1", "point_2", "grab", "fist"
  images/ifui/fusion    "bg" 256x192, "splicer" 24x24, "confetti" 16x16
  images/ifui/title/<id> one Pokemon of PokeRogue species id, "0001.png" of 96x96: the title screen's fusion animation
  audio/se/ifui/<name>  pc_open, pc_close
  audio/bgm/ifui/fusion the fusion scene's tune
The sounds need the pipeline's encoder and ffmpeg; without them the pack has the pictures only. game/source/pc_screen.c and fusion_scene.c read it.
"""
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))  # assets-pipeline/
import gfx  # noqa: E402
import if_pack  # noqa: E402
import rpak  # noqa: E402

PICS = os.path.join("Graphics", "Pictures")
STORAGE = os.path.join(PICS, "Storage")
TOP_W, TOP_H = 400, 240
INFO_W = 196                                           # pc_screen.c places its texts by these numbers
PLATE_X, PLATE_W, PLATES = 206, 184, ((36, 30), (76, 110))  # x, width, (y, height) of the counts' and the moves' plate
STRIP_W, STRIP_H = 320, 36
WALLPAPERS = 17
BASE_SHEETS = os.path.join("Graphics", "CustomBattlers", "spritesheets", "spritesheets_base")
HANDS = {"point_1": "cursor_point_1.png", "point_2": "cursor_point_2.png", "grab": "cursor_grab.png", "fist": "cursor_fist.png"}
SOUNDS = {"audio/se/ifui/pc_open": ("SE", "PC open.ogg"), "audio/se/ifui/pc_close": ("SE", "PC close.ogg"),
          "audio/bgm/ifui/fusion": ("BGM", "fusion_short.mp3")}


class UiError(Exception):
    pass


def find(if_dir, *parts):
    """The file, whatever the case of its name (Infinite Fusion mixes .png and .PNG)"""
    folder, name = os.path.join(if_dir, *parts[:-1]), parts[-1].lower()
    try:
        for f in sorted(os.listdir(folder)):
            if f.lower() == name:
                return os.path.join(folder, f)
    except OSError:
        pass
    raise UiError(f"{os.path.join(*parts)} is missing")


def load(if_dir, *parts):
    with Image.open(find(if_dir, *parts)) as im:
        a = np.array(im.convert("RGBA"))
    a[a[..., 3] == 0] = 0
    return a


def halve(a, what):
    h, w = a.shape[:2]
    if h % 2 or w % 2:
        raise UiError(f"{what} is {w}x{h}, not a doubled picture")
    s = a[::2, ::2]
    if not (np.repeat(np.repeat(s, 2, 0), 2, 1) == a).all():
        raise UiError(f"{what} is not a doubled picture")
    return s.copy()


def sized(a, w, h, what):
    if a.shape[:2] != (h, w):
        raise UiError(f"{what} is {a.shape[1]}x{a.shape[0]} after halving, expected {w}x{h}")
    return a


def widen(a, w, axis=1):
    """`a` made w long along the axis by repeating its middle line"""
    n = a.shape[axis]
    mid = n // 2
    return np.concatenate([np.take(a, range(mid), axis), np.repeat(np.take(a, [mid], axis), w - n + 1, axis),
                           np.take(a, range(mid + 1, n), axis)], axis)


def over(dst, src, x, y):
    h, w = src.shape[:2]
    part = dst[y : y + h, x : x + w]
    on = src[..., 3] > 0
    part[on] = src[on]


def pc(if_dir):
    """The two pictures of images/ifui/pc"""
    bg = sized(halve(load(if_dir, STORAGE, "bg.png"), "bg.png"), 256, 192, "bg.png")
    main = sized(halve(load(if_dir, STORAGE, "overlay_main.png"), "overlay_main.png"), 256, 192, "overlay_main.png")
    top = np.empty((TOP_H, TOP_W, 4), np.uint8)
    top[:] = bg[96, 2]
    # the blue field with its stripes, x 96..250 of bg, behind the right half
    over(top, widen(widen(bg[:, 92:254], TOP_W - INFO_W), TOP_H, 0), INFO_W, 0)
    info = widen(main[:, :90], INFO_W)
    # the name's plate and the four lines as they are, the picture's frame between them taller
    over(top, np.concatenate([info[:22], widen(info[22:112], TOP_H - 192 + 90, 0), info[112:]]), 0, 0)
    # the "Party Pokemon" button, stretched, is every other plate
    below = main[158:, 90:184]
    ys, xs = np.nonzero(below[..., 3])
    if not len(ys):
        raise UiError("overlay_main.png has no party button where it is expected")
    button = below[ys.min() : ys.max() + 1, xs.min() : xs.max() + 1]
    for y, h in PLATES:
        over(top, widen(widen(button, PLATE_W), h, 0), PLATE_X, y)
    top[..., 3] = 255
    return {"top": top, "strip": widen(widen(button, STRIP_W), STRIP_H, 0)}


def wallpaper(if_dir, n):
    name = f"box_{n}.png"
    a = sized(halve(load(if_dir, STORAGE, "Wallpapers", name), name), 162, 148, name)
    a[:25, :20] = 0
    a[:25, 142:] = 0
    return a


def rrt(images):
    """{frame name: picture} -> RRT bytes"""
    h, w = max(a.shape[0] for a in images.values()), sum(a.shape[1] for a in images.values())
    sheet, frames, x = np.zeros((h, w, 4), np.uint8), [], 0
    for a in images.values():
        ih, iw = a.shape[:2]
        sheet[:ih, x : x + iw] = a
        frames.append((x, 0, iw, ih, 0, 0, iw, ih))
        x += iw
    return gfx.encode(sheet, frames, list(images))[0]


def pictures(if_dir):
    """{pack key: {frame name: picture}}"""
    out = {"images/ifui/pc": pc(if_dir)}
    for n in range(WALLPAPERS):
        out[f"images/ifui/wall_{n}"] = {"wall": wallpaper(if_dir, n)}
    out["images/ifui/hand"] = {k: sized(halve(load(if_dir, STORAGE, f), f), 32, 32, f) for k, f in HANDS.items()}
    out["images/ifui/fusion"] = {
        "bg": sized(halve(load(if_dir, PICS, "DNAbg.png"), "DNAbg.png"), 256, 192, "DNAbg.png"),
        "splicer": sized(halve(load(if_dir, "Graphics", "Items", "DNASPLICERS.png"), "DNASPLICERS.png"), 24, 24, "DNASPLICERS.png"),
        "confetti": sized(load(if_dir, PICS, "Confetti", "confetti_white.png"), 16, 16, "confetti_white.png"),
    }
    return out


def title_mons(if_dir, species_enum=None):
    """{PokeRogue species id: RRT bytes} of each Pokemon's own Infinite Fusion picture, the first cell of its base sheet: the two that slide together
    on the title screen (game/source/title_fusion.c). Empty, and the title has no animation, when the folder lacks the species list or the sheets"""
    species_enum = species_enum or os.path.join(os.path.dirname(os.path.abspath(__file__)), "species-ids.txt")
    try:
        enum = if_pack.read_enum(species_enum)
        ids = if_pack.match_species(if_pack.with_later(if_pack.read_species(if_dir), enum), enum)
    except (if_pack.PackError, OSError):
        return {}
    out = {}
    for num, sid in sorted(ids.items()):
        path = os.path.join(if_dir, BASE_SHEETS, f"{num}.png")
        if not os.path.isfile(path):
            continue
        with Image.open(path) as im:
            cell = np.array(im.convert("RGBA").crop((0, 0, if_pack.CELL, if_pack.CELL)))
        cell[cell[..., 3] == 0] = 0
        if cell[..., 3].any():
            out[sid] = if_pack.encode_cell(cell)
    return out


def build(if_dir, out_path, encoder=None, log=print):
    pics = pictures(if_dir)  # all of them, before a file is made
    mons = title_mons(if_dir)
    w = rpak.Writer(out_path)
    for key, images in pics.items():
        w.add(key, rrt(images), rpak.TYPE_TEX)
    for sid, blob in mons.items():
        w.add(f"images/ifui/title/{sid}", blob, rpak.TYPE_TEX)
    log(f"ifui.pak: {len(mons)} Pokemon for the title screen")
    sounds = 0
    if encoder:
        import audio

        for key, (folder, name) in SOUNDS.items():
            try:
                src = find(if_dir, "Audio", folder, name)
                bgm = key.startswith("audio/bgm/")
                blob, _snr = audio.convert_bgm(encoder, src, None) if bgm else audio.convert_sfx(encoder, src)
                w.add(key, blob, rpak.TYPE_SND, compress=False)
                sounds += 1
            except Exception as e:  # noqa: BLE001 - a sound that fails is only a silent moment
                log(f"  {name}: no sound ({type(e).__name__}: {e})")
    w.close()
    log(f"ifui.pak: {len(pics)} pictures, {sounds} sounds, {os.path.getsize(out_path) / 1e3:.0f} KB")
    return {"pictures": len(pics), "sounds": sounds}


def main():
    import argparse

    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--if-dir", required=True, help="the Infinite Fusion folder (the one with Graphics/ and Audio/)")
    ap.add_argument("--out", required=True, help="where to write ifui.pak")
    ap.add_argument("--encoder", help="the pipeline's dspadpcm program; without it the pack has no sounds")
    a = ap.parse_args()
    try:
        build(a.if_dir, a.out, a.encoder)
    except UiError as e:
        print(f"error: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

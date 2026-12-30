#!/usr/bin/env python3
"""Build the PokeRogue 3DS SD-card asset packs from upstream sources.

    python3 build_sd.py --assets PATH/pokerogue-assets --game PATH/pokerogue [--out sd-card] [--only gfx,snd,bgm,font,data]

--assets  checkout of github.com/pagefaultgames/pokerogue-assets
--game    checkout of github.com/pagefaultgames/pokerogue (for BGM loop points,
          locales submodule, and the font list); optional for gfx-only builds.
Output:   OUT/3ds/pokerogue/{gfx,snd,bgm,data}.pak + build-report.json
Copy the contents of OUT to the root of the SD card.

The packs contain Pokemon sprites, music and other art owned by others. They are
generated for personal use on your own console and must not be shared.
"""
import argparse
import json
import os
import sys
import time
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import audio  # noqa: E402
import exp_variant  # noqa: E402
import font  # noqa: E402
import gfx  # noqa: E402
import rpak  # noqa: E402

SKIP_IMAGE_EXT = {".mp4"}
# Root JSON files of the assets repo that are its own tooling, not game data (added upstream after 87426a7:
# package.json, and tsconfig.json, which has comments and is not valid JSON). The game data at the root is
# biome-bgm-loop-points.json, exp-sprites.json and starter-colors.json.
REPO_TOOLING_JSON = {"package.json", "tsconfig.json"}


def walk(root):
    """os.walk in sorted order, so a pack's bytes don't depend on the file system's directory order."""
    for d, dirs, files in os.walk(root):
        dirs.sort()
        yield d, dirs, sorted(files)


def _gfx_job(args):
    png, rel, bg_mode = args
    try:
        data, st = gfx.convert_png(png, rel, bg_mode)
        return rel, data, st, None
    except Exception as e:  # report and keep going
        return rel, None, None, f"{type(e).__name__}: {e}"


def extra_pngs(extra):
    """(path, rel) of every PNG under `extra`, laid out like assets/images (trainer/custom/kira.png), in sorted order."""
    out = []
    for d, _, files in walk(extra):
        for f in files:
            if f.endswith(".png"):
                p = os.path.join(d, f)
                out.append((p, os.path.relpath(p, extra).replace(os.sep, "/")))
    return out


def exp_variant_map(root, rel, js, have_map):
    """(rel of the new map, its content) for the experimental drawing of the Pokemon whose shiny colour map is `rel`, or None.

    Only where the pack has the experimental sheet (pokemon/exp/<same path>.png) and upstream ships no pokemon/variant/exp/<same path>.json
    for it: there the game falls back to the normal drawing's map, which names none of the experimental sheet's colours
    (exp_variant.py says what is derived)."""
    head = "pokemon/variant/"
    if not rel.startswith(head) or rel.startswith(head + "exp/") or rel.endswith("_masterlist.json"):
        return None
    tail = rel[len(head):]
    exp_rel = head + "exp/" + tail
    std_png = os.path.join(root, "pokemon", tail[:-5] + ".png")
    exp_png = os.path.join(root, "pokemon", "exp", tail[:-5] + ".png")
    if exp_rel in have_map or not os.path.exists(std_png) or not os.path.exists(exp_png):
        return None
    js2 = exp_variant.derive(js, exp_variant.sheet_colours(std_png), exp_variant.sheet_colours(exp_png),
                             exp_variant.ROLES.get(tail[:-5]))
    return (exp_rel, js2) if js2 else None


def build_gfx(assets, out_dir, jobs, report, extra_images=None):
    root = os.path.join(assets, "images")
    anim_bgs = gfx.anim_backgrounds(assets)
    todo, variant_maps, skipped = [], [], []
    for d, _, files in walk(root):
        for f in files:
            p = os.path.join(d, f)
            rel = os.path.relpath(p, root).replace(os.sep, "/")
            if f.endswith(".png"):
                todo.append((p, rel, gfx.anim_bg_mode(rel, anim_bgs)))
            elif f.endswith(".json"):
                if rel.startswith("pokemon/variant/") and not os.path.exists(p[:-5] + ".png"):
                    variant_maps.append((p, rel))
                elif not os.path.exists(p[:-5] + ".png"):
                    skipped.append(rel)
            elif os.path.splitext(f)[1] in SKIP_IMAGE_EXT:
                skipped.append(rel)
    own = 0
    if extra_images:  # the project's own pictures (the JoJo trainers): they replace an upstream file of the same name
        extra = extra_pngs(extra_images)
        names = {rel for _, rel in extra}
        own = len(names - {t[1] for t in todo})  # the ones that are not upstream's (the pinned count is of upstream's)
        todo = [t for t in todo if t[1] not in names] + [(p, rel, gfx.anim_bg_mode(rel, anim_bgs)) for p, rel in extra]
        print(f"  gfx: {len(extra)} extra images from {extra_images}", flush=True)
    w = rpak.Writer(os.path.join(out_dir, "gfx.pak"))
    stats = {"entries": 0, "stored": 0, "raw": 0, "tex_bytes": 0, "errors": [], "multipage": [], "direct": 0,
             "rgba8": 0, "exp_maps": []}
    per_entry = {}
    t0 = time.time()
    with ProcessPoolExecutor(jobs) as ex:
        for i, (rel, data, st, err) in enumerate(ex.map(_gfx_job, todo, chunksize=16)):
            if err:
                stats["errors"].append([rel, err])
                continue
            stats["stored"] += w.add("images/" + rel[:-4], data, rpak.TYPE_TEX)
            stats["raw"] += len(data)
            stats["entries"] += 1
            stats["tex_bytes"] += st["tex_bytes"]
            per_entry[rel] = [st["tex_bytes"], len(data), st["frames"], st["unique"]]
            stats["direct"] += st["kind"] == gfx.KIND_DIRECT
            stats["rgba8"] += st["gpu"] == gfx.GPU_RGBA8
            if len(st["pages"]) > 1:
                stats["multipage"].append([rel, st["pages"]])
            if (i + 1) % 2000 == 0:
                print(f"  gfx {i + 1}/{len(todo)} ({time.time() - t0:.0f} s)", flush=True)
    have_map = {rel for _, rel in variant_maps}
    for p, rel in variant_maps:
        js = json.load(open(p, encoding="utf-8"))
        if rel.endswith("_masterlist.json"):
            data = json.dumps(js, separators=(",", ":")).encode()
            stats["stored"] += w.add("images/" + rel, data, rpak.TYPE_JSON)
        else:
            data = gfx.convert_variant_map(js)
            stats["stored"] += w.add("images/" + rel, data, rpak.TYPE_VARIANT)
        stats["entries"] += 1
        derived = exp_variant_map(root, rel, js, have_map)
        if derived:  # a shiny colour map for an experimental drawing upstream ships none for (the build, not the game, derives it)
            stats["stored"] += w.add("images/" + derived[0], gfx.convert_variant_map(derived[1]), rpak.TYPE_VARIANT)
            stats["entries"] += 1
            stats["exp_maps"].append(derived[0])
    w.close()
    stats["skipped"] = skipped
    json.dump(per_entry, open(os.path.join(out_dir, "gfx-entries.json"), "w"), separators=(",", ":"))
    stats["extra"] = own + len(stats["exp_maps"])  # the project's own pictures and the colour maps derived here: not in the pinned count
    stats["seconds"] = round(time.time() - t0, 1)
    report["gfx"] = stats
    print(f"gfx.pak: {stats['entries']} entries, {stats['stored'] / 1e6:.1f} MB on SD, "
          f"{len(stats['errors'])} errors, {stats['seconds']} s")


def find_encoder(explicit):
    """The dspadpcm host tool: --encoder, next to this script, or built with cc."""
    here = os.path.dirname(os.path.abspath(__file__))
    for p in [explicit, os.path.join(here, "tools", "dspadpcm"), os.path.join(here, "tools", "dspadpcm.exe")]:
        if p and os.path.exists(p):
            return p
    out = os.path.join(here, "tools", "dspadpcm")
    import subprocess
    for cc in ("cc", "gcc", "clang"):
        try:
            subprocess.run([cc, "-O2", "-o", out, os.path.join(here, "tools", "dspadpcm.c"), "-lm"], check=True)
            return out
        except (OSError, subprocess.CalledProcessError):
            continue
    raise SystemExit("need a C compiler to build tools/dspadpcm.c (or pass --encoder)")


def _bgm_job(args):
    enc, src, loop, trim = args
    try:
        data, snr = audio.convert_bgm(enc, src, loop, trim)
        return src, data, snr, None
    except Exception as e:
        return src, None, None, f"{type(e).__name__}: {e}"


def _sfx_job(args):
    enc, src = args
    try:
        data, snr = audio.convert_sfx(enc, src)
        return src, data, snr, None
    except Exception as e:
        return src, None, None, f"{type(e).__name__}: {e}"


AUDIO_EXT = (".mp3", ".m4a", ".wav", ".ogg")


def extra_audio(extra):
    """(path, key, loop seconds or None) of every track under `extra`, laid out like assets/audio/bgm (custom/jotaro.mp3 is the track
    "custom/jotaro"). A "<name>.loop" text file next to it holds the loop point in seconds; without one the track repeats from its start.
    The se/ folder holds sound effects, not music (extra_sounds)."""
    out = []
    for d, ds, fs in os.walk(extra):
        if d == extra and "se" in ds:
            ds.remove("se")
        ds.sort()
        for f in sorted(fs):
            if not f.lower().endswith(AUDIO_EXT):
                continue
            p = os.path.join(d, f)
            key = os.path.splitext(os.path.relpath(p, extra).replace(os.sep, "/"))[0]
            side = os.path.splitext(p)[0] + ".loop"
            loop = float(open(side).read().strip()) if os.path.exists(side) else None
            out.append((p, key, loop))
    return out


def build_bgm(assets, game, out_dir, jobs, encoder, report, extra=None):
    root = os.path.join(assets, "audio", "bgm")
    loops = audio.bgm_loop_points(game, assets)
    files = sorted(os.path.relpath(os.path.join(d, f), root).replace(os.sep, "/")
                   for d, _, fs in os.walk(root) for f in fs if f.lower().endswith(AUDIO_EXT))
    # keys keep subfolders: upstream plays e.g. "bw/evolution_fanfare"
    jobs_in = [(os.path.join(root, f), os.path.splitext(f)[0], loops.get(os.path.splitext(f)[0])) for f in files]
    if extra:  # the project's own tracks (the JoJo themes): a track named like an upstream one replaces it
        own = extra_audio(extra)
        names = {k for _, k, _ in own}
        replaced = sum(t[1] in names for t in jobs_in)
        jobs_in = [t for t in jobs_in if t[1] not in names] + own
        print(f"  bgm: {len(own)} extra tracks from {extra}", flush=True)
    own_src = {p for p, _, _ in own} if extra else set()
    todo = [(encoder, src, loop, src in own_src) for src, _, loop in jobs_in]   # the project's own tracks lose a silent lead-in
    keys = [k for _, k, _ in jobs_in]
    w = rpak.Writer(os.path.join(out_dir, "bgm.pak"))
    st = {"entries": 0, "stored": 0, "errors": [], "snr_min": None, "with_loop": 0}
    t0 = time.time()
    with ProcessPoolExecutor(jobs) as ex:
        for i, (src, data, snr, err) in enumerate(ex.map(_bgm_job, todo)):
            if err:
                st["errors"].append([src, err])
                continue
            key = "audio/bgm/" + keys[i]
            st["stored"] += w.add(key, data, rpak.TYPE_SND, compress=False)  # streamed: must stay raw
            st["entries"] += 1
            st["with_loop"] += todo[i][2] is not None
            st["snr_min"] = snr if st["snr_min"] is None else min(st["snr_min"], snr)
            if (i + 1) % 20 == 0:
                print(f"  bgm {i + 1}/{len(todo)} ({time.time() - t0:.0f} s)", flush=True)
    w.close()
    st["seconds"] = round(time.time() - t0, 1)
    if extra:
        st["extra"] = len(own) - replaced  # the tracks that are not upstream's (the pinned count is of upstream's)
    report["bgm"] = st
    print(f"bgm.pak: {st['entries']} tracks, {st['stored'] / 1e6:.1f} MB, {len(st['errors'])} errors, {st['seconds']} s")


def extra_sounds(extra):
    """(path, key) of every sound under `extra`/se, laid out like assets/audio/se (se/the_world.mp3 is the sound "audio/se/the_world")."""
    root = os.path.join(extra, "se")
    out = []
    for d, ds, fs in os.walk(root):
        ds.sort()
        for f in sorted(fs):
            if f.lower().endswith(AUDIO_EXT):
                p = os.path.join(d, f)
                out.append((p, "audio/se/" + os.path.splitext(os.path.relpath(p, root).replace(os.sep, "/"))[0]))
    return out


def build_snd(assets, out_dir, jobs, encoder, report, extra=None):
    todo = []
    base = os.path.join(assets, "")
    for sub in ("se", "ui", "cry", "battle_anims"):
        root = os.path.join(assets, "audio", sub)
        for d, _, files in walk(root):
            for f in files:
                if f.lower().endswith(AUDIO_EXT):
                    todo.append((encoder, os.path.join(d, f)))
    keys = {src: os.path.splitext(os.path.relpath(src, base).replace(os.sep, "/"))[0] for _, src in todo}
    own = extra_sounds(extra) if extra else []
    if own:  # the project's own sounds (DIO's time stop): one named like an upstream sound replaces it
        names = {k for _, k in own}
        replaced = sum(keys[t[1]] in names for t in todo)
        todo = [t for t in todo if keys[t[1]] not in names] + [(encoder, p) for p, _ in own]
        keys.update({p: k for p, k in own})
        print(f"  snd: {len(own)} extra sounds from {extra}", flush=True)
    w = rpak.Writer(os.path.join(out_dir, "snd.pak"))
    st = {"entries": 0, "stored": 0, "errors": [], "snr_min": None, "dupes": []}
    t0 = time.time()
    with ProcessPoolExecutor(jobs) as ex:
        for src, data, snr, err in ex.map(_sfx_job, todo, chunksize=8):
            if err:
                st["errors"].append([src, err])
                continue
            key = keys[src]
            try:
                st["stored"] += w.add(key, data, rpak.TYPE_SND)
            except ValueError as e:  # same name, different extension (e.g. .wav and .WAV)
                st["dupes"].append(str(e))
                continue
            st["entries"] += 1
            st["snr_min"] = snr if st["snr_min"] is None else min(st["snr_min"], snr)
    w.close()
    st["seconds"] = round(time.time() - t0, 1)
    if own:
        st["extra"] = len(own) - replaced  # the sounds that are not upstream's (the pinned count is of upstream's)
    report["snd"] = st
    print(f"snd.pak: {st['entries']} sounds, {st['stored'] / 1e6:.1f} MB, {len(st['errors'])} errors, {st['seconds']} s")


def _font_job(args):
    path, name, size = args
    return name, size, font.bake(path, size, name in font.BASELINE_ALIGNED)


def build_font(assets, out_dir, jobs, report):
    font.require_raqm()
    todo = [(os.path.join(assets, "fonts", f), name, size) for name, f in font.FONTS.items()
            if os.path.exists(os.path.join(assets, "fonts", f)) for size in font.SIZES]
    w = rpak.Writer(os.path.join(out_dir, "font.pak"))
    st = {"fonts": 0, "stored": 0, "pages": 0}
    t0 = time.time()
    with ProcessPoolExecutor(jobs) as ex:
        for name, size, (rfnt, pages, s) in ex.map(_font_job, todo):
            key = f"fonts/{name}@{size}"
            st["stored"] += w.add(key, rfnt, rpak.TYPE_FONT)
            for i, (tex, table) in enumerate(pages):
                st["stored"] += w.add(f"{key}/{i}", tex, rpak.TYPE_TEX)
                st["stored"] += w.add(f"{key}/{i}.glyphs", table, rpak.TYPE_BIN)
            st["fonts"] += 1
            st["pages"] += len(pages)
    w.close()
    st["seconds"] = round(time.time() - t0, 1)
    report["font"] = st
    print(f"font.pak: {st['fonts']} font sizes, {st['pages']} pages, {st['stored'] / 1e6:.1f} MB, {st['seconds']} s")


def _minify(path):
    txt = open(path, encoding="utf-8-sig").read()
    if path.endswith(".jsonc"):
        import re
        txt = re.sub(r"^\s*//.*$", "", txt, flags=re.M)
    return json.dumps(json.loads(txt), separators=(",", ":"), ensure_ascii=False).encode("utf-8")


def build_data(assets, game, locales, out_dir, report):
    """JSON data the game logic reads: battle-anims, root asset JSONs, locales, merged BGM loop points.
    Stored minified (JSON) and LZ4-compressed; keys keep upstream paths."""
    w = rpak.Writer(os.path.join(out_dir, "data.pak"))
    st = {"entries": 0, "stored": 0, "raw": 0, "errors": []}

    def add(key, data, type_=rpak.TYPE_JSON):
        st["stored"] += w.add(key, data, type_)
        st["raw"] += len(data)
        st["entries"] += 1

    for d, _, files in walk(os.path.join(assets, "battle-anims")):
        for f in files:
            if f.endswith(".json"):
                p = os.path.join(d, f)
                try:
                    add(os.path.relpath(p, assets).replace(os.sep, "/"), _minify(p))
                except ValueError as e:
                    st["errors"].append([p, str(e)])
    for f in sorted(os.listdir(assets)):
        if f.endswith(".json") and f not in REPO_TOOLING_JSON:
            add(f, _minify(os.path.join(assets, f)))
    fonts = os.path.join(assets, "fonts")
    for f in sorted(os.listdir(fonts)) if os.path.isdir(fonts) else []:
        p = os.path.join(fonts, f)
        if f.endswith(".png"):
            data, _ = gfx.convert_png(p, "fonts/" + f)
            add("fonts/" + f[:-4], data, rpak.TYPE_TEX)
        elif f.endswith(".xml"):
            add("fonts/" + f, open(p, "rb").read(), rpak.TYPE_BIN)
    loops = audio.bgm_loop_points(game, assets)
    add("audio/bgm-loop-points.json", json.dumps(loops, separators=(",", ":")).encode())
    if locales and os.path.isdir(locales):
        for d, _, files in walk(locales):
            if ".git" in d or os.path.samefile(d, locales):
                continue  # root holds tooling configs (tsconfig, biome), not game text
            for f in sorted(files):
                if f.endswith((".json", ".jsonc")):
                    p = os.path.join(d, f)
                    try:
                        add("locales/" + os.path.relpath(p, locales).replace(os.sep, "/"), _minify(p))
                    except ValueError as e:
                        st["errors"].append([p, str(e)])
    w.close()
    report["data"] = st
    print(f"data.pak: {st['entries']} entries, {st['stored'] / 1e6:.1f} MB ({st['raw'] / 1e6:.1f} MB unpacked), "
          f"{len(st['errors'])} errors")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--assets", required=True)
    ap.add_argument("--game")
    ap.add_argument("--out", default="sd-card")
    ap.add_argument("--only", default="gfx,snd,bgm,font,data")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    ap.add_argument("--encoder", help="path to a built tools/dspadpcm")
    ap.add_argument("--extra-images", help="folder laid out like assets/images whose PNGs go into gfx.pak too (the JoJo trainers' images/trainer/custom/<id>.png)")
    ap.add_argument("--extra-audio", help="folder laid out like assets/audio/bgm whose tracks go into bgm.pak too (the JoJo themes, custom/<id>.mp3); its se/ folder holds sounds for snd.pak (se/the_world.mp3)")
    ap.add_argument("--locales", help="checkout of pokerogue-locales (default: GAME/locales)")
    a = ap.parse_args()
    only = set(a.only.split(","))
    out_dir = os.path.join(a.out, "3ds", "pokerogue")
    os.makedirs(out_dir, exist_ok=True)
    report_path = os.path.join(out_dir, "build-report.json")
    report = json.load(open(report_path)) if os.path.exists(report_path) else {}
    if "gfx" in only:
        build_gfx(a.assets, out_dir, a.jobs, report, a.extra_images)
    if "data" in only:
        loc = a.locales or (os.path.join(a.game, "locales") if a.game else None)
        build_data(a.assets, a.game, loc, out_dir, report)
    if "font" in only:
        build_font(a.assets, out_dir, a.jobs, report)
    if "snd" in only or "bgm" in only:
        enc = find_encoder(a.encoder)
        if "snd" in only:
            build_snd(a.assets, out_dir, a.jobs, enc, report, a.extra_audio)
        if "bgm" in only:
            build_bgm(a.assets, a.game, out_dir, a.jobs, enc, report, a.extra_audio)
    json.dump(report, open(report_path, "w"), indent=1)


if __name__ == "__main__":
    main()

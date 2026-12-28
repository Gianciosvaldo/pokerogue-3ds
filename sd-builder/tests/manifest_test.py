#!/usr/bin/env python3
"""A zip that was only partly extracted is caught in the first second, with what is missing named (lorenzo's PC, 2026-12-28: files\\pipeline,
extra-images, game and the football sounds were gone, and the run found out after 700 MB of downloads, with a traceback).

    python3 sd-builder/tests/manifest_test.py

Makes a tree shaped like the zip, writes its manifest with tools/write_manifest.py (what make-zip.sh runs), imports builder.py from it and checks
check_extracted() and the start of main(). Standard library only.
"""
import importlib
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SD = os.path.dirname(HERE)


def put(root, rel, data=b"x"):
    p = os.path.join(root, *rel.split("/"))
    os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, "wb").write(data)


def main():
    with tempfile.TemporaryDirectory() as t:
        root = os.path.join(t, "PokeRogue-SD-Builder")
        files = os.path.join(root, "files")
        os.makedirs(files)
        for f in ("builder.py", "bundle.py", "pins.json"):
            shutil.copy(os.path.join(SD, f), files)
        put(root, "BUILD-SD-CARD.bat")
        for rel in ("files/pipeline/build_sd.py", "files/pipeline/gfx.py", "files/pipeline/tools/dspadpcm.exe", "files/extra-images/achv/part1.png",
                    "files/extra-images/arenas/jobin_arena.png", "files/extra-audio/se/football/horn.wav", "files/extra-audio/se/football/snap.wav",
                    "files/extra-audio/custom/dio.mp3", "files/game/pokerogue.3dsx", "files/game/pokerogue.elf", "files/VERSION.txt"):
            put(root, rel, rel.encode())
        os.system(f'"{sys.executable}" "{os.path.join(SD, "tools", "write_manifest.py")}" "{root}"')
        rows = [line.split("\t") for line in open(os.path.join(files, "MANIFEST.txt"), encoding="utf-8").read().splitlines()]
        paths = [r[1] for r in rows]
        assert paths == sorted(paths) and "files/MANIFEST.txt" not in paths and "BUILD-SD-CARD.bat" not in paths, paths
        assert "files/pipeline/tools/dspadpcm.exe" in paths and len(paths) == 14, (len(paths), paths)
        assert dict((r[1], int(r[0])) for r in rows)["files/game/pokerogue.elf"] == len(b"files/game/pokerogue.elf")

        sys.path.insert(0, files)
        b = importlib.import_module("builder")
        said = []
        b.say = lambda *a, **k: said.append(" ".join(a))

        def stops(why):
            try:
                b.check_extracted()
            except b.Stop as e:
                return str(e)
            raise AssertionError(f"not stopped: {why}")

        b.check_extracted()  # a whole folder passes
        # the manifest is not needed (a zip from before this check, builder.py run from the repository)
        os.rename(os.path.join(files, "MANIFEST.txt"), os.path.join(t, "MANIFEST.keep"))
        b.check_extracted()
        os.rename(os.path.join(t, "MANIFEST.keep"), os.path.join(files, "MANIFEST.txt"))
        # what the user may do: replace a sound or a picture, add their own, leave the builder's own folders in place
        put(root, "files/extra-audio/custom/dio.mp3", b"my own track, a different size")
        put(root, "files/extra-audio/custom/mine.mp3")
        put(root, "files/runtime/python/python.exe")
        put(root, "files/work/assets/a.json")
        b.check_extracted()

        # a whole folder gone (what happened): every folder is named with its count, and the way out
        keep = os.path.join(t, "keep-pipeline")
        shutil.move(os.path.join(files, "pipeline"), keep)
        msg = stops("pipeline missing")
        assert "3 of the 14 files" in msg and f"files{os.sep}pipeline (3 files)" in msg and "Extract the zip again" in msg and "Replace" in msg, msg
        assert "what was downloaded already is kept" in msg
        shutil.move(keep, os.path.join(files, "pipeline"))
        b.check_extracted()
        # one file of a folder, and several folders at once
        os.remove(os.path.join(files, "extra-audio", "se", "football", "snap.wav"))
        msg = stops("one sound missing")
        assert "1 of the 14 files" in msg and f"files{os.sep}extra-audio (1 file)" in msg, msg
        shutil.rmtree(os.path.join(files, "game"))
        shutil.rmtree(os.path.join(files, "extra-images"))
        msg = stops("several folders")
        assert "5 of the 14 files" in msg and "extra-audio (1 file)" in msg and "extra-images (2 files)" in msg and "game (2 files)" in msg, msg
        # a file that is a folder, or empty, is not "there" only if it is missing: an empty file counts
        put(root, "files/game/pokerogue.3dsx", b"")
        put(root, "files/game/pokerogue.elf", b"")
        put(root, "files/extra-images/achv/part1.png", b"")
        put(root, "files/extra-images/arenas/jobin_arena.png", b"")
        put(root, "files/extra-audio/se/football/snap.wav", b"")
        b.check_extracted()

        # main() stops before anything is downloaded or made, and says so plainly
        shutil.rmtree(os.path.join(files, "pipeline"))
        sys.argv = ["builder.py", "--no-sd", "--yes", "--format", "folder", "--no-infinite-fusion"]
        said.clear()
        rc = b.main()
        text = "\n".join(said)
        assert rc == 1 and "STOPPED: This folder is incomplete" in text and f"files{os.sep}pipeline (3 files)" in text, (rc, text)
        assert not any(os.path.exists(os.path.join(files, d)) for d in ("downloads", "build")), "something was made before the check"
        log = open(os.path.join(root, "build-log.txt"), encoding="utf-8").read()
        assert "3 of 14 files of the zip are missing: files/pipeline/build_sd.py" in log, log[-600:]
    print("manifest_test: OK")


if __name__ == "__main__":
    main()

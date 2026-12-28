#!/usr/bin/env python3
"""Writes files/MANIFEST.txt for the zip: every file under <folder>/files as "size<TAB>path" (path from <folder>, with /), sorted, the manifest
itself left out. builder.py's check_extracted() stops at once, naming what is missing, when the zip was only partly extracted.

    python3 write_manifest.py PokeRogue-SD-Builder-folder

make-zip.sh calls it last, so the sizes are the final ones; sd-builder/tests/manifest_test.py runs it on a made-up tree.
"""
import os
import sys


def main():
    d = sys.argv[1]
    rows = []
    for root, _dirs, names in os.walk(os.path.join(d, "files")):
        for n in names:
            p = os.path.join(root, n)
            rel = os.path.relpath(p, d).replace(os.sep, "/")
            if rel != "files/MANIFEST.txt":
                rows.append((rel, os.path.getsize(p)))
    with open(os.path.join(d, "files", "MANIFEST.txt"), "w", encoding="utf-8", newline="\n") as f:
        for rel, size in sorted(rows):
            f.write(f"{size}\t{rel}\n")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Checks that the pictures the game asks for are in the art pack it is built from.

On 2026-12-13 the art pin moved to upstream's 1.12.3.0 art, which keeps the battle info boxes' type icons in images/ui/text_images/<lang>/battle_ui/
and no longer has images/ui/pbinfo_*_type*. The game still asked for the old paths, so every info box lost its icons, and nothing failed: the host tests
draw stand-in images. This reads the game's sources for the picture names they ask for and looks each up in the pack's file list (and the project's own
pictures in sd-builder/extra-images), so a pin that moves or removes a file the game uses fails the build instead of a console.

    check_game_image_keys.py REPO_ROOT (--tree FILE | --fetch-pins) [--allow FILE] [--min-names N] [--list]

REPO_ROOT     the checkout (game/, assets-pipeline/app-src and sd-builder/extra-images are read)
--tree FILE   the pack's file list, one path per line ("images/ui/cursor.png"), e.g. from `git ls-tree -r --name-only <commit>` in pokerogue-assets
--fetch-pins  take the list from GitHub: the tree of the commit sd-builder/pins.json pins for pokerogue-assets (GITHUB_TOKEN, if set, is sent)
--allow FILE  names the game asks for that the pack does not hold and nobody should be told about, one "key  # why" per line
              (default: sd-builder/tests/image_keys_allow.txt)
--min-names N fail when fewer names than N are found in the sources (default 50: the scan must not silently stop seeing the sources)
--list        print every name that was looked up, with how it was found

What is read: every string literal outside comments in game/source, game/menus, game/include (and the four files of assets-pipeline/app-src/source that
the game builds) that starts with
"images/", and the first argument of mui_image / mui_image_ex / mui_frame, which the menus layer puts "images/" in front of. A name without % has to be
a file of the pack (name.png, or name itself when it ends in .json); a name with %s / %d / %c (the game builds it with snprintf) has to match at least one
file of the pack. A name whose first % comes before the second "/" ("images/%s") says nothing and is skipped, as is a bare folder ("images/arenas/").
Not found: what the game builds from tables (a species' picture from its id) is not looked up one by one, only its shape, and a name held in a variable
the sources never spell out is not seen at all. Standard library only.
"""
import json
import os
import re
import sys
import time
import urllib.request

SOURCE_DIRS = ["game/source", "game/menus", "game/include"]
# the pipeline's app library: game/Makefile builds only these four of it (its main.c is the old skeleton, whose pictures are not the game's)
SOURCE_FILES = ["assets-pipeline/app-src/source/" + f for f in ("pak.c", "rr.c", "save.c", "snd.c")]
WRAPPERS = ("mui_image_ex", "mui_image", "mui_frame")


def strip_comments(src):
    """The source with its comments blanked and its string literals kept: [(literal, preceding text)] in order."""
    out = []  # (kind, text)
    i, n = 0, len(src)
    code = []
    while i < n:
        c = src[i]
        if c == "/" and i + 1 < n and src[i + 1] == "*":
            j = src.find("*/", i + 2)
            i = n if j < 0 else j + 2
            code.append(" ")
        elif c == "/" and i + 1 < n and src[i + 1] == "/":
            j = src.find("\n", i)
            i = n if j < 0 else j
        elif c == '"':
            j = i + 1
            while j < n and src[j] != '"':
                j += 2 if src[j] == "\\" else 1
            out.append("".join(code))
            out.append(('"', src[i + 1 : j]))
            code = []
            i = j + 1
        elif c == "'":
            j = i + 1
            while j < n and src[j] != "'":
                j += 2 if src[j] == "\\" else 1
            code.append("' '")
            i = j + 1
        else:
            code.append(c)
            i += 1
    out.append("".join(code))
    return out


def names_in(src):
    """The picture names one C source asks for: [(name, how)]."""
    parts = strip_comments(src)
    found = []
    prev_code = ""
    for p in parts:
        if isinstance(p, tuple):
            lit = p[1]
            if lit.startswith("images/"):
                found.append((lit, "literal"))
            else:
                m = re.search(r"\b(" + "|".join(WRAPPERS) + r")\s*\(\s*$", prev_code)
                if m and lit:
                    found.append(("images/" + lit, m.group(1)))
        else:
            prev_code = p
    return found


def to_regex(name):
    """The pattern of a name the game builds with snprintf: %s anything, %d digits, %c one character."""
    out, i = [], 0
    while i < len(name):
        if name[i] == "%":
            m = re.match(r"%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z)?([sdcu])", name[i:])
            if not m:
                return None
            out.append({"s": ".*", "d": "[0-9]+", "u": "[0-9]+", "c": "."}[m.group(1)])
            i += m.end()
        else:
            out.append(re.escape(name[i]))
            i += 1
    return re.compile("".join(out))


def judge(name, files, stems):
    """'file', 'pattern', 'skip' or None (not in the pack). files: paths; stems: paths without .png."""
    if name.endswith("/") or "<" in name or " " in name:
        return "skip"
    if "%" in name:
        if name.count("/", 0, name.index("%")) < 2:   # "images/%s": anything would match
            return "skip"
        rx = to_regex(name)
        if rx is None:
            return "skip"
        pool = files if name.endswith(".json") else stems
        return "pattern" if any(rx.fullmatch(s) for s in pool) else None
    if name.endswith((".json", ".png")):
        return "file" if name in files else None
    return "file" if name in stems else None


def read_allow(path):
    keys = set()
    if path and os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            for line in f:
                line = line.split("#", 1)[0].strip()
                if line:
                    keys.add(line)
    return keys


def pack_files(root, tree_lines):
    files = {l.strip() for l in tree_lines if l.strip()}
    extra = os.path.join(root, "sd-builder", "extra-images")
    for dirpath, _dirs, names in os.walk(extra):
        for f in names:
            rel = os.path.relpath(os.path.join(dirpath, f), extra).replace(os.sep, "/")
            files.add("images/" + rel)
    stems = {f[:-4] for f in files if f.endswith(".png")}
    return files, stems


def fetch_tree(root):
    with open(os.path.join(root, "sd-builder", "pins.json"), encoding="utf-8") as f:
        pins = json.load(f)["assets"]
    url = f"https://api.github.com/repos/{pins['repo']}/git/trees/{pins['commit']}?recursive=1"
    req = urllib.request.Request(url, headers={"Accept": "application/vnd.github+json", "User-Agent": "image-key-check"})
    if os.environ.get("GITHUB_TOKEN"):
        req.add_header("Authorization", "Bearer " + os.environ["GITHUB_TOKEN"])
    last = None
    for attempt in range(4):
        try:
            with urllib.request.urlopen(req, timeout=60) as r:
                data = json.load(r)
            break
        except Exception as e:  # network or rate limit: wait and try again
            last = e
            if attempt < 3:
                time.sleep(2 * 2**attempt)
    else:
        raise SystemExit(f"FAIL could not read the pack's file list from GitHub: {last}")
    if data.get("truncated"):
        raise SystemExit("FAIL GitHub gave a cut-off file list; the check cannot say what the pack holds")
    paths = [t["path"] for t in data["tree"] if t["type"] == "blob"]
    if len(paths) != pins["files"]:
        raise SystemExit(f"FAIL the pack at {pins['commit'][:7]} has {len(paths)} files, sd-builder/pins.json says {pins['files']}")
    return paths


def collect(root):
    paths = []
    for d in SOURCE_DIRS:
        for dirpath, _dirs, files in os.walk(os.path.join(root, d)):
            paths += [os.path.join(dirpath, f) for f in sorted(files) if f.endswith((".c", ".h"))]
    paths += [os.path.join(root, f) for f in SOURCE_FILES if os.path.exists(os.path.join(root, f))]
    names = {}
    for path in paths:
        rel = os.path.relpath(path, root).replace(os.sep, "/")
        with open(path, encoding="utf-8", errors="replace") as fh:
            for name, how in names_in(fh.read()):
                names.setdefault(name, []).append(f"{rel} ({how})")
    return names


def main():
    args = sys.argv[1:]
    if not args:
        raise SystemExit(__doc__)
    root = args[0]
    allow_path = os.path.join(root, "sd-builder", "tests", "image_keys_allow.txt")
    if "--allow" in args:
        allow_path = args[args.index("--allow") + 1]
    if "--tree" in args:
        with open(args[args.index("--tree") + 1], encoding="utf-8") as f:
            tree = f.read().splitlines()
    elif "--fetch-pins" in args:
        tree = fetch_tree(root)
    else:
        raise SystemExit("FAIL give --tree FILE or --fetch-pins")
    files, stems = pack_files(root, tree)
    allow = read_allow(allow_path)
    names = collect(root)
    least = int(args[args.index("--min-names") + 1]) if "--min-names" in args else 50
    if len(names) < least:
        raise SystemExit(f"FAIL only {len(names)} picture names found in the sources (expected {least} or more): the scan is broken")
    bad, counts = [], {"file": 0, "pattern": 0, "skip": 0, "allowed": 0}
    for name in sorted(names):
        r = judge(name, files, stems)
        if r is None and name in allow:
            r = "allowed"
        if "--list" in args:
            print(f"{r or 'MISSING':8} {name}   {names[name][0]}")
        if r is None:
            bad.append(name)
        else:
            counts[r] += 1
    unused = sorted(a for a in allow if a not in names)
    for a in unused:
        print(f"note: {a} is in the allow list but no source asks for it any more")
    for name in bad:
        print(f"FAIL {name}: not in the pack ({'; '.join(names[name][:3])})")
    if bad:
        raise SystemExit(f"{len(bad)} of {len(names)} picture names the game asks for are not in the pack")
    print(f"ok: {len(names)} picture names ({counts['file']} files, {counts['pattern']} patterns with a match, {counts['allowed']} allowed, {counts['skip']} skipped) are in the pack of {len(files)} files")


if __name__ == "__main__":
    main()

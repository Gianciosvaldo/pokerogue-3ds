#!/usr/bin/env python3
"""if_pack.py's patching: a new batch of the user's own pictures is added to the pack made last time, converting only those, and the result is
the pack a full conversion would have made. Any doubt (a sheet, the species list, the shiny colours or the tools changed, a picture was taken
away, the earlier pack is damaged or does not match its state file, patching itself fails) makes the whole pack instead.

    python3 tests/if_patch_test.py          (made-up Infinite Fusion folder, see if_pack_test.py)

The same-result check reads both packs back with if_pack_test.read_pack and compares them by PokeRogue species, since the dex numbers of Pokemon
Infinite Fusion does not have differ (the full build numbers them all at once, patching one batch after another): the pairs, every design's tag
and texture, the shiny colours. A plant (patching that loses a design) must fail that comparison.
"""
import json
import os
import shutil
import sys
import tempfile


HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "infinite-fusion"))
import if_pack  # noqa: E402
import if_pack_test as T  # noqa: E402


def meaning(path):
    """What a pack says, whatever its dex numbers: {(head species, body species): [(tag, texture)]} and {species: shiny colours}"""
    n, pr, pairs, shiny = T.read_pack(path)
    return ({(pr[h], pr[b]): v for (h, b), v in pairs.items()}, {pr[i]: v for i, v in shiny.items()})


def make_folder(t):
    if_dir = os.path.join(t, "if")
    os.makedirs(os.path.join(if_dir, "Data"))
    rows = [(1, "BULBASAUR"), (2, "MRMIME"), (3, "NIDORANfE"), (4, "ORICORIO_1"), (5, "ORICORIO_2"), (6, "ONLYINIF"), (7, "EEVEE")]
    open(os.path.join(if_dir, "Data", "species.dat"), "wb").write(T.dump_species(rows))
    enum = os.path.join(t, "species-id.ts")
    lines = ["export enum SpeciesId {"] + [f"  {n} = {i}," for n, i in [("BULBASAUR", 1), ("MR_MIME", 122), ("NIDORAN_F", 29), ("ORICORIO", 741), ("EEVEE", 133)]]
    lines += [f"  FILLER_{i} = {1000 + i}," for i in range(600)] + ["}"]
    open(enum, "w").write("\n".join(lines))
    base = os.path.join(if_dir, if_pack.SHEETS)
    T.sheet(os.path.join(base, "1", "1.png"), {1: (10, 20, 30, 40, (255, 0, 0)), 2: (0, 0, 96, 96, (0, 255, 0)), 5: (5, 5, 5, 5, (1, 2, 3))})
    T.sheet(os.path.join(base, "1", "1a.png"), {1: (0, 0, 8, 8, (0, 0, 255)), 3: (40, 40, 10, 12, (9, 9, 9))})
    T.sheet(os.path.join(base, "2", "2.png"), {1: (2, 2, 20, 20, (7, 7, 7)), 6: (1, 1, 2, 2, (4, 4, 4))})
    T.sheet(os.path.join(base, "7", "7.png"), {7: (2, 2, 21, 21, (7, 7, 7))})
    # Infinite Fusion's own number 8 is a Pokemon PokeRogue has not: the first Pokemon only the user's pictures name must not take its colours
    os.makedirs(os.path.join(if_dir, "Data", "Scripts", "S"))
    open(os.path.join(if_dir, "Data", "Scripts", "S", "SHINY_COLOR_OFFSETS.rb"), "w").write(
        'SHINY_COLOR_OFFSETS = {\n  1 => { c1: "#FFFFFF.#fffffe" },\n  7 => { c1: "#a0b0c0.#d0e0f0" },\n  8 => { c1: "#111111.#222222" }\n}\n')
    return if_dir, enum


def main():
    todo_rel = if_pack.TO_IMPORT
    with tempfile.TemporaryDirectory() as t:
        if_dir, enum = make_folder(t)
        todo = os.path.join(if_dir, todo_rel)

        def pic(name, box):
            T.picture(os.path.join(todo, name), 96, 96, box)

        counted = []
        real_pack_cell, real_job = if_pack.pack_cell, if_pack._job
        if_pack.pack_cell = lambda cell: counted.append(1) or real_pack_cell(cell)

        def no_sheets(_arg):
            raise AssertionError("a sheet was converted while patching")

        def build(out, previous=None, species=enum, patching=False):
            """(stats, what it said); patching: no sheet may be converted"""
            said = []
            if_pack._job = no_sheets if patching else real_job
            try:
                stats = if_pack.build(if_dir, species, out, jobs=1, log=said.append, previous=previous)
            finally:
                if_pack._job = real_job
            return stats, said

        def full(name):
            """what a conversion from scratch makes of the folder as it is now"""
            return build(os.path.join(t, name))[0] and meaning(os.path.join(t, name))

        # 1. the first pack, from scratch: its state file is written
        pic("2.2.png", (3, 4, 50, 60))
        pic("1.1a.png", (1, 2, 33, 44))
        pic("7.7.png", (1, 1, 13, 13))
        p0 = os.path.join(t, "p0.pak")
        stats, said = build(p0)
        assert "patched" not in stats and os.path.exists(if_pack.state_path(p0))
        st = json.load(open(if_pack.state_path(p0)))
        assert st["version"] == 1 and st["size"] == os.path.getsize(p0) and len(st["singles"]) == 3 and st["species"] == stats["species"], st
        assert meaning(p0)[1] == {1: "ffffff" "fffffe", 133: "a0b0c0d0e0f0"}, meaning(p0)[1]

        # 2. a batch: a Pokemon only the user names, a new pair, a changed picture, a picture over a sheet's art, a new alternative
        pic("1.filler_5.png", (1, 1, 14, 14))
        pic("filler_5.mr_mime.png", (1, 1, 16, 16))
        pic("2.2.png", (3, 4, 51, 60))
        pic("1.2.png", (1, 1, 11, 11))
        pic("1.1c.png", (2, 2, 5, 5))
        want = full("p1-full.pak")
        counted.clear()
        p1 = os.path.join(t, "p1.pak")
        stats, said = build(p1, previous=p0, patching=True)
        assert stats["patched"] == 5 and len(counted) == 5, (stats, len(counted))
        assert any(s.startswith("NOTE: only your 5 new or changed pictures were converted") for s in said), said
        assert meaning(p1) == want, "patching made another pack than converting everything"
        assert os.path.getsize(p1) < os.path.getsize(os.path.join(t, "p1-full.pak")) + 4 * 1024 + 2 * 100000  # the old 2.2 stays as unused art
        assert if_pack.read_enum(enum)["FILLER_5"] not in meaning(p1)[1], "the first Pokemon only the user names took Infinite Fusion's number 8's colours"

        # 3. a second batch on the patched pack (its own state file), then a run with nothing new
        pic("7.1.png", (0, 0, 96, 96))
        pic("2.filler_9a.png", (1, 1, 17, 17))
        want = full("p2-full.pak")
        counted.clear()
        p2 = os.path.join(t, "p2.pak")
        stats, said = build(p2, previous=p1, patching=True)
        assert stats["patched"] == 2 and len(counted) == 2 and meaning(p2) == want
        counted.clear()
        p3 = os.path.join(t, "p3.pak")
        stats, said = build(p3, previous=p2, patching=True)
        assert stats["patched"] == 0 and not counted and meaning(p3) == want
        # the pack read by the game's own reader of the tables is a whole pack: the sizes in the header match the file
        assert os.path.getsize(p3) == json.load(open(if_pack.state_path(p3)))["size"]

        # 4. every doubt makes the whole pack
        def whole(label, previous, why):
            counted.clear()
            out = os.path.join(t, label + ".pak")
            stats, said = build(out, previous=previous)
            assert "patched" not in stats, f"{label}: patched although {why}"
            assert meaning(out) == full(label + "-full.pak"), label
            assert counted, f"{label}: no whole pack was made"
            assert any(x.startswith("  making the whole pack, not adding to the earlier one: ") or "adding to the earlier pack failed" in x for x in said), (label, said)
            return said

        # a picture taken away (its sheet art underneath is not in the pack)
        os.remove(os.path.join(todo, "1.2.png"))
        said = whole("taken-away", p3, "a picture was taken away")
        assert any("taken away" in s for s in said), said
        pic("1.2.png", (1, 1, 11, 11))
        # a picture that is not usable now counts as taken away
        T.picture(os.path.join(todo, "1.2.png"), 90, 96, (1, 1, 11, 11))
        whole("unusable", p3, "a picture became unusable")
        pic("1.2.png", (1, 1, 11, 11))
        # a sheet changed (size or time)
        sheet1 = os.path.join(if_dir, if_pack.SHEETS, "2", "2.png")
        old_times = os.stat(sheet1)
        os.utime(sheet1, ns=(old_times.st_atime_ns, old_times.st_mtime_ns + 10**9))
        whole("sheet-time", p3, "a sheet's time changed")
        os.utime(sheet1, ns=(old_times.st_atime_ns, old_times.st_mtime_ns))
        # the species list and the shiny colours
        dat = os.path.join(if_dir, "Data", "species.dat")
        keep = open(dat, "rb").read()
        open(dat, "wb").write(T.dump_species([(1, "BULBASAUR"), (2, "MRMIME"), (3, "NIDORANfE"), (4, "ORICORIO_1"), (5, "ORICORIO_2"), (6, "ONLYINIF"), (7, "EEVEE"), (9, "ZZ")]))
        whole("species", p3, "the species list changed")
        open(dat, "wb").write(keep)
        rb = os.path.join(if_dir, "Data", "Scripts", "S", "SHINY_COLOR_OFFSETS.rb")
        keep = open(rb).read()
        open(rb, "w").write(keep.replace("fffffe", "ffffff"))
        whole("shiny", p3, "the shiny colours changed")
        open(rb, "w").write(keep)
        # the tools (here: the species list the converter was given)
        os.makedirs(os.path.join(t, "other"))
        other = os.path.join(t, "other", os.path.basename(enum))  # the same name: only what is in the file differs
        open(other, "w").write(open(enum).read() + "\n")
        counted.clear()
        out = os.path.join(t, "tools.pak")
        stats, said = build(out, previous=p3, species=other)
        assert "patched" not in stats and counted and any("tools changed" in x for x in said), "patched although the tools changed"
        # an earlier pack that is not the one the state file describes: one changed byte, a short file, a pack of another version, no state
        for label, damage in (("flipped", lambda b: b[: len(b) // 2] + bytes([b[len(b) // 2] ^ 1]) + b[len(b) // 2 + 1 :]), ("short", lambda b: b[:-100]), ("empty", lambda b: b"")):
            bad = os.path.join(t, label + "-earlier.pak")
            shutil.copy(p3, bad)
            shutil.copy(if_pack.state_path(p3), if_pack.state_path(bad))
            open(bad, "wb").write(damage(open(p3, "rb").read()))
            whole(label, bad, "the earlier pack is damaged")
        bad = os.path.join(t, "version-earlier.pak")
        shutil.copy(p3, bad)
        state = json.load(open(if_pack.state_path(p3)))
        state["version"] = 99
        json.dump(state, open(if_pack.state_path(bad), "w"))
        whole("version", bad, "the state file is of another version")
        nostate = os.path.join(t, "nostate-earlier.pak")
        shutil.copy(p3, nostate)
        whole("nostate", nostate, "there is no state file")
        junk = os.path.join(t, "junk-earlier.pak")
        shutil.copy(p3, junk)
        open(if_pack.state_path(junk), "w").write("{not json")
        whole("junk-state", junk, "the state file is not json")

        # 5. patching itself failing is not the end of the sprites: the whole pack is made
        real_patch = if_pack.patch

        def broken(*a, **k):
            raise RuntimeError("boom")

        if_pack.patch = broken
        said = whole("patch-failed", p3, "patching failed")
        if_pack.patch = real_patch
        assert any("failed" in s and "boom" in s for s in said), said

        # 6. plant: a patch that loses a design must not pass the comparison above
        real_write = if_pack.write_pak
        pic("1.3b.png", (1, 1, 4, 4))
        want = full("plant-full.pak")

        def lossy(out_path, n, pr_of_if, rules, designs, write_data):
            designs.pop(sorted(designs)[0])
            return real_write(out_path, n, pr_of_if, rules, designs, write_data)

        if_pack.write_pak = lossy
        out = os.path.join(t, "plant.pak")
        stats, said = build(out, previous=p3, patching=True)
        if_pack.write_pak = real_write
        assert "patched" in stats and meaning(out) != want, "the plant (a patch that loses a design) was not caught"
        out = os.path.join(t, "after-plant.pak")
        stats, said = build(out, previous=p3, patching=True)
        assert stats["patched"] == 1 and meaning(out) == want
    print("if_patch_test: OK")


if __name__ == "__main__":
    main()

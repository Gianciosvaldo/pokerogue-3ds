#!/usr/bin/env python3
"""The builder's optional Infinite Fusion step: it finds the folder (named, or one level inside Downloads), asks before using one it found
itself, makes ifusion.pak with assets-pipeline/infinite-fusion/if_pack.py, keeps it while nothing changed, redoes it when a sprite sheet or
the species list changes, goes on without it when the converter fails, and never touches the five packs' recipe.

    python3 sd-builder/tests/if_step_test.py        (needs numpy, Pillow and lz4, as the pipeline does)

Copies the builder, the pipeline scripts and the converter into a temporary folder shaped like the zip's files/ folder; the Infinite
Fusion folder is made up (see assets-pipeline/tests/if_pack_test.py), there is no Infinite Fusion art here.
"""
import argparse
import importlib
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SD = os.path.dirname(HERE)
REPO = os.path.dirname(SD)
PIPE = os.path.join(REPO, "assets-pipeline")
sys.path.insert(0, os.path.join(PIPE, "tests"))
sys.path.insert(0, os.path.join(PIPE, "infinite-fusion"))
import if_pack  # noqa: E402
import if_pack_test as T  # noqa: E402
import if_ui_test as U  # noqa: E402


def make_if_folder(d, sprite_rgb=(255, 0, 0)):
    os.makedirs(os.path.join(d, "Data"))
    open(os.path.join(d, "Data", "species.dat"), "wb").write(T.dump_species([(1, "BULBASAUR"), (2, "EEVEE")]))
    T.sheet(os.path.join(d, if_pack.SHEETS, "1", "1.png"), {1: (4, 4, 30, 30, sprite_rgb), 2: (4, 4, 20, 20, (0, 0, 255))})
    U.make_ui(d)


def main():
    with tempfile.TemporaryDirectory() as t:
        root = os.path.join(t, "PokeRogue-SD-Builder")
        files = os.path.join(root, "files")
        os.makedirs(os.path.join(files, "pipeline", "tools"))
        for f in ("builder.py", "bundle.py", "pins.json"):
            shutil.copy(os.path.join(SD, f), files)
        for f in ("build_sd.py", "gfx.py", "audio.py", "font.py", "rpak.py"):
            shutil.copy(os.path.join(PIPE, f), os.path.join(files, "pipeline"))
        shutil.copy(os.path.join(PIPE, "tools", "dspadpcm.c"), os.path.join(files, "pipeline", "tools"))
        shutil.copytree(os.path.join(PIPE, "infinite-fusion"), os.path.join(files, "pipeline", "infinite-fusion"))
        sys.path.insert(0, files)
        b = importlib.import_module("builder")
        home = os.path.join(t, "home")
        import site
        os.environ.setdefault("PYTHONUSERBASE", site.getuserbase())  # pip --user libraries stay found when HOME moves
        os.environ["HOME"] = os.environ["USERPROFILE"] = home
        os.makedirs(os.path.join(home, "Downloads"))
        b.say = lambda *a, **k: print("say:", *a)
        asked = []
        b.ask = lambda q, default_yes=True: asked.append(q) or ANSWER[0]
        ANSWER = [True]
        # the step's own species ids: the tool's real file has every species, the made-up folder only needs two
        stock_recipe = b.recipe()

        def args(**kw):
            b._args = argparse.Namespace(infinite_fusion=None, no_infinite_fusion=False, jobs=1, yes=False, **kw)

        args()
        assert b.infinite_fusion_items() == [] and not asked, "no folder: nothing, and no question"
        # one in Downloads, named like Infinite Fusion: found, asked about, made
        d = os.path.join(home, "Downloads", "InfiniteFusion")
        make_if_folder(d)
        # the test's species file needs EEVEE and BULBASAUR: the real species-ids.txt has them
        items = b.infinite_fusion_items()
        assert len(asked) == 1 and "Infinite Fusion" in asked[0], asked
        assert [i[1] for i in items] == [os.path.join("3ds", "pokerogue", n) for n in ("ifusion.pak", "ifui.pak")], items
        pak = items[0][0]
        assert os.path.getsize(pak) > 100 and open(pak, "rb").read(4) == b"IFP1"
        assert not os.path.exists(pak + ".part") and not os.path.exists(pak + ".part.data") and not os.path.exists(pak + ".part.state.json")
        assert os.path.exists(pak + ".state.json"), "the state that lets the next run add to this pack was not kept"
        ui = items[1][0]
        assert open(ui, "rb").read(4) == b"RPK1" and not os.path.exists(ui + ".part")
        m1, u1 = os.stat(pak).st_mtime_ns, os.stat(ui).st_mtime_ns
        # nothing changed: kept, not made again
        assert b.infinite_fusion_items() == items and (os.stat(pak).st_mtime_ns, os.stat(ui).st_mtime_ns) == (m1, u1), "made again with nothing changed"
        # a sprite sheet changed: made again
        T.sheet(os.path.join(d, if_pack.SHEETS, "1", "1.png"), {1: (4, 4, 31, 30, (255, 0, 0)), 2: (4, 4, 20, 20, (0, 0, 255))})
        os.utime(os.path.join(d, if_pack.SHEETS, "1", "1.png"), (1, 2))
        b.infinite_fusion_items()
        assert os.stat(pak).st_mtime_ns != m1, "not made again after a sheet changed"
        assert os.stat(ui).st_mtime_ns == u1, "the PC's pictures don't depend on the sprite sheets"
        # the shiny colours changed: made again
        m1 = os.stat(pak).st_mtime_ns
        os.makedirs(os.path.join(d, "Data", "Scripts", "S"), exist_ok=True)
        open(os.path.join(d, "Data", "Scripts", "S", "SHINY_COLOR_OFFSETS.rb"), "w").write('X = {\n  1 => { c1: "#FFFFFF.#000000" },\n}\n')
        b.infinite_fusion_items()
        assert os.stat(pak).st_mtime_ns != m1 and os.stat(ui).st_mtime_ns == u1, "not made again after the shiny colours changed"
        # a drawing of the user's own: made again, what is wrong with one is said; taken away: made again
        said = []
        b.say = lambda *a, **k: said.append(" ".join(a))
        own = os.path.join(d, if_pack.TO_IMPORT)
        T.picture(os.path.join(own, "2.2.png"), 96, 96, (3, 3, 9, 9))
        T.picture(os.path.join(own, "2.sprigatito.png"), 96, 96, (3, 3, 9, 9))
        T.picture(os.path.join(own, "2.1.png"), 90, 96, (3, 3, 9, 9))
        m1 = os.stat(pak).st_mtime_ns
        said.clear()
        b.infinite_fusion_items()
        assert os.stat(pak).st_mtime_ns != m1 and os.stat(ui).st_mtime_ns == u1, "not made again after a drawing was added"
        assert any("2.1.png is left out: it is 90x96" in s for s in said) and any("2 pictures of your own are in" in s for s in said), said
        assert sorted(T.read_pack(pak)[2]) == [(1, 1), (1, 2), (2, 2), (2, 583)]  # Sprigatito is numbered after 582 (if_pack.LATER)
        # only the sheets and shiny colours of the run before were converted: the new drawings are added to that pack, nothing else is converted
        assert any("only your 2 new or changed pictures were converted" in s for s in said), said
        T.picture(os.path.join(d, if_pack.LOCAL, "2", "2.1.png"), 96, 96, (3, 3, 9, 9))
        said.clear()
        b.infinite_fusion_items()
        assert (2, 1) in T.read_pack(pak)[2], "not made again after a drawing was imported"
        assert any("only your 1 new or changed pictures were converted" in s for s in said), said
        # a drawing taken away: the sheet art it covered is not in the pack, so the whole pack is made again
        shutil.rmtree(own)
        said.clear()
        b.infinite_fusion_items()
        assert sorted(T.read_pack(pak)[2]) == [(1, 1), (1, 2), (2, 1)]
        assert not any("only your" in s for s in said), said
        b.say = lambda *a, **k: print("say:", *a)
        # a picture of the PC changed: only the PC's pack is made again
        m1 = os.stat(pak).st_mtime_ns
        U.save(d, ("Pictures", "Storage", "bg.png"), U.flat(256, 192, (1, 1, 1)))
        b.infinite_fusion_items()
        assert os.stat(ui).st_mtime_ns != u1 and os.stat(pak).st_mtime_ns == m1
        # the answer no: nothing, and what was made stays
        ANSWER[0] = False
        assert b.infinite_fusion_items() == []
        ANSWER[0] = True
        # named by the user: no question
        asked.clear()
        args()
        b._args.infinite_fusion = d
        assert len(b.infinite_fusion_items()) == 2 and not asked
        # --no-infinite-fusion
        args()
        b._args.no_infinite_fusion = True
        assert b.infinite_fusion_items() == []
        # a named folder that isn't one stops with a plain message
        args()
        b._args.infinite_fusion = os.path.join(t, "nope")
        try:
            b.infinite_fusion_items()
            raise AssertionError("a wrong folder was accepted")
        except b.Stop as e:
            assert "isn't an Infinite Fusion folder" in str(e)
        # the converter failing does not stop the build
        args()
        os.remove(os.path.join(d, "Data", "species.dat"))
        open(os.path.join(d, "Data", "species.dat"), "wb").write(b"junk")
        shutil.rmtree(os.path.join(root, "files", "build"))
        assert [i[0] for i in b.infinite_fusion_items()] == [ui] and not os.path.exists(os.path.join(b.PACK_DIR, "ifusion.pak")), "a failed conversion left a pack"
        assert not [f for f in os.listdir(b.PACK_DIR) if "ifusion" in f], "a failed conversion left files: " + str(os.listdir(b.PACK_DIR))
        # the PC's pictures failing too: nothing, and still no stop
        os.remove(os.path.join(d, "Graphics", "Pictures", "DNAbg.png"))
        assert b.infinite_fusion_items() == [] and not os.path.exists(ui + ".part")
        # and the five packs' recipe never saw any of it
        assert b.recipe() == stock_recipe, "the Infinite Fusion tools changed the packs' recipe"
    print("if_step_test: OK")


if __name__ == "__main__":
    main()

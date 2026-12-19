#!/usr/bin/env python3
"""Tests for check_game_image_keys.py: a made-up checkout and pack, and what the check says of each way a picture can be asked for or missing.

    python3 -I sd-builder/tests/check_game_image_keys_test.py
"""
import importlib.util
import io
import json
import os
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.environ.get("CHECK_SCRIPT", os.path.join(HERE, "check_game_image_keys.py"))   # the plants run the tests over a changed copy
spec = importlib.util.spec_from_file_location("check_game_image_keys", SCRIPT)
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)


class Checkout:
    """A temporary checkout: C sources in places, a pack's file list, extra pictures, an allow list."""

    def __init__(self):
        self.dir = tempfile.TemporaryDirectory()
        self.root = self.dir.name
        self.tree = os.path.join(self.root, "tree.txt")
        self.allow = os.path.join(self.root, "allow.txt")
        self.put_tree([])
        open(self.allow, "w").close()

    def source(self, rel, text):
        path = os.path.join(self.root, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w") as f:
            f.write(text)

    def put_tree(self, files):
        with open(self.tree, "w") as f:
            f.write("\n".join(files) + "\n")

    def extra(self, rel):
        path = os.path.join(self.root, "sd-builder", "extra-images", rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        open(path, "wb").close()

    def run(self, *more):
        r = subprocess.run([sys.executable, "-I", SCRIPT, self.root, "--tree", self.tree, "--allow", self.allow, "--min-names", "1", *more],
                           capture_output=True, text=True)
        return r.returncode, r.stdout + r.stderr


class Scan(unittest.TestCase):
    def names(self, src):
        return {n: how for n, how in mod.names_in(src)}

    def test_literals_and_wrappers(self):
        got = self.names('img_draw("images/ui/cursor", 0); mui_image("ui/prompt", f, 1, 2, 0, 0); mui_image_ex("egg/egg", 0, 0, 0, o); mui_frame("types", f);')
        self.assertEqual(got, {"images/ui/cursor": "literal", "images/ui/prompt": "mui_image", "images/egg/egg": "mui_image_ex", "images/types": "mui_frame"})

    def test_comments_are_not_asked(self):
        got = self.names('/* "images/ui/old" and mui_image("ui/old2" */ // img_draw("images/ui/old3")\nimg_draw("images/ui/new", 0);')
        self.assertEqual(list(got), ["images/ui/new"])

    def test_a_quote_inside_a_string_does_not_end_it(self):
        got = self.names('const char* a = "\\"images/ui/inner"; img_draw("images/ui/after", 0);')
        self.assertIn("images/ui/after", got)
        self.assertNotIn("images/ui/inner", got)

    def test_a_quote_as_a_char_does_not_start_a_string(self):
        got = self.names("char q = '\"'; img_draw(\"images/ui/after\", 0);")
        self.assertIn("images/ui/after", got)

    def test_other_literals_are_not_pictures(self):
        got = self.names('printf("images"); puts("ui/cursor"); snd_play("audio/se/select"); mui_text("ui/prompt");')
        self.assertEqual(got, {})

    def test_wrapper_needs_its_literal_first(self):
        got = self.names('mui_image(key, "ui/x", 0); mui_image ( "ui/spaced" , f);')
        self.assertEqual(list(got), ["images/ui/spaced"])


class Judge(unittest.TestCase):
    FILES = {"images/ui/cursor.png", "images/ui/cursor.json", "images/pokemon/12.png", "images/pokemon/variant/_masterlist.json",
             "images/ui/text_images/en/battle_ui/pbinfo_player_type.png", "images/effects/shiny_2.png"}
    STEMS = {f[:-4] for f in FILES if f.endswith(".png")}

    def j(self, name):
        return mod.judge(name, self.FILES, self.STEMS)

    def test_files(self):
        self.assertEqual(self.j("images/ui/cursor"), "file")
        self.assertIsNone(self.j("images/ui/cursr"))
        self.assertEqual(self.j("images/pokemon/variant/_masterlist.json"), "file")
        self.assertIsNone(self.j("images/pokemon/variant/_other.json"))
        self.assertEqual(self.j("images/ui/cursor.png"), "file")
        self.assertIsNone(self.j("images/ui/other.png"))

    def test_patterns(self):
        self.assertEqual(self.j("images/pokemon/%d"), "pattern")
        self.assertEqual(self.j("images/effects/shiny_%d"), "pattern")
        self.assertEqual(self.j("images/ui/text_images/%s/battle_ui/pbinfo_%s_type%s"), "pattern")
        self.assertIsNone(self.j("images/ui/pbinfo_%s_type%s"))   # the 2026-12-13 bug: the pack moved them
        self.assertIsNone(self.j("images/pokemon/back/%d"))
        self.assertIsNone(self.j("images/effects/shiny_%d_x"))

    def test_digits_only_for_d(self):
        files = {"images/pokemon/abc.png"}
        self.assertIsNone(mod.judge("images/pokemon/%d", files, {"images/pokemon/abc"}))
        self.assertEqual(mod.judge("images/pokemon/%s", files, {"images/pokemon/abc"}), "pattern")

    def test_json_pattern_matches_files_not_stems(self):
        self.assertEqual(self.j("images/pokemon/variant/%s.json"), "pattern")
        self.assertIsNone(self.j("images/pokemon/%d.json"))   # a .png of that name is not a .json

    def test_a_pattern_matches_the_whole_name(self):
        files = {"images/effects/shiny_2_extra.png", "images/xeffects/shiny_2.png"}
        stems = {f[:-4] for f in files}
        self.assertIsNone(mod.judge("images/effects/shiny_%d", files, stems))   # the end is not free
        self.assertIsNone(mod.judge("images/effects/shiny_%d", {"images/old/images/effects/shiny_2.png"}, {"images/old/images/effects/shiny_2"}))   # nor the start

    def test_s_may_hold_a_folder(self):
        files = {"images/pokemon/back/257.png"}
        self.assertEqual(mod.judge("images/pokemon/%s", files, {"images/pokemon/back/257"}), "pattern")

    def test_says_nothing(self):
        for name in ("images/%s", "images/", "images/arenas/", "images/arenas/<biome>_bg", "images/arenas/a b", "images/%s/x"):
            self.assertEqual(self.j(name), "skip", name)

    def test_odd_format_is_skipped(self):
        self.assertEqual(self.j("images/pokemon/%q"), "skip")


class Cli(unittest.TestCase):
    def setUp(self):
        self.c = Checkout()
        self.addCleanup(self.c.dir.cleanup)

    def test_all_found(self):
        self.c.source("game/source/a.c", 'void f(void){ img_draw("images/ui/cursor", 0); mui_image("ui/prompt", 0, 0, 0, 0, 0); }')
        self.c.put_tree(["images/ui/cursor.png", "images/ui/prompt.png"])
        code, out = self.c.run()
        self.assertEqual(code, 0, out)
        self.assertIn("ok: 2 picture names", out)

    def test_missing_names_the_file_and_the_name(self):
        self.c.source("game/source/a.c", 'void f(void){ img_draw("images/ui/gone", 0); }')
        self.c.put_tree(["images/ui/cursor.png"])
        code, out = self.c.run()
        self.assertEqual(code, 1)
        self.assertIn("FAIL images/ui/gone", out)
        self.assertIn("game/source/a.c", out)

    def test_the_pack_that_moved_a_family(self):
        self.c.source("game/source/battle_view.c", 'void f(void){ snprintf(k, 9, "images/ui/pbinfo_%s_type%s", w, v); }')
        self.c.put_tree(["images/ui/text_images/en/battle_ui/pbinfo_player_type.png"])
        code, out = self.c.run()
        self.assertEqual(code, 1)
        self.assertIn("FAIL images/ui/pbinfo_%s_type%s", out)
        self.c.source("game/source/battle_view.c", 'void f(void){ snprintf(k, 9, "images/ui/text_images/%s/battle_ui/pbinfo_%s_type%s", l, w, v); }')
        self.assertEqual(self.c.run()[0], 0)

    def test_wrapper_names_are_looked_up_under_images(self):
        self.c.source("game/menus/m.c", 'void f(void){ mui_frame("types", 0); }')
        self.c.put_tree(["types.png"])   # not under images/
        self.assertEqual(self.c.run()[0], 1)
        self.c.put_tree(["images/types.png"])
        self.assertEqual(self.c.run()[0], 0)

    def test_only_a_png_is_a_picture(self):
        self.c.source("game/source/a.c", 'void f(void){ img_draw("images/ui/pic", 0); }')
        self.c.put_tree(["images/ui/pic.jpg", "images/ui/pic.ogg", "images/ui/pic.json"])
        self.assertEqual(self.c.run()[0], 1)
        self.c.put_tree(["images/ui/pic.png"])
        self.assertEqual(self.c.run()[0], 0)

    def test_extra_pictures_count(self):
        self.c.source("game/source/a.c", 'void f(void){ img_draw("images/trainer/custom/kira", 0); }')
        self.assertEqual(self.c.run()[0], 1)
        self.c.extra("trainer/custom/kira.png")
        self.assertEqual(self.c.run()[0], 0)

    def test_allow_list(self):
        self.c.source("game/source/a.c", 'void f(void){ img_draw("images/trainer/custom/jobin_screen", 0); }')
        code, out = self.c.run()
        self.assertEqual(code, 1)
        with open(self.c.allow, "w") as f:
            f.write("images/trainer/custom/jobin_screen   # fallback in me_flow.c\n# a comment\n")
        code, out = self.c.run()
        self.assertEqual(code, 0, out)
        self.assertIn("1 allowed", out)
        # an entry nobody asks for any more is said
        with open(self.c.allow, "a") as f:
            f.write("images/gone/x\n")
        code, out = self.c.run()
        self.assertEqual(code, 0)
        self.assertIn("note: images/gone/x is in the allow list", out)

    def test_allow_does_not_hide_a_name_that_is_in_the_pack(self):
        self.c.source("game/source/a.c", 'void f(void){ img_draw("images/ui/cursor", 0); }')
        self.c.put_tree(["images/ui/cursor.png"])
        with open(self.c.allow, "w") as f:
            f.write("images/ui/cursor\n")
        code, out = self.c.run("--list")
        self.assertEqual(code, 0)
        self.assertIn("file     images/ui/cursor", out)
        self.assertNotIn("allowed ", out.split("ok:")[0])

    def test_sources_outside_the_game_are_not_read(self):
        self.c.source("game/source/a.c", 'void f(void){ img_draw("images/ui/cursor", 0); }')
        self.c.source("assets-pipeline/app-src/source/main.c", 'void f(void){ img_draw("images/ui/skeleton.png", 0); }')
        self.c.source("assets-pipeline/app-src/source/rr.c", 'void f(void){ img_draw("images/ui/fromrr", 0); }')
        self.c.source("battle-core/src/x.c", 'void f(void){ img_draw("images/ui/battlecore", 0); }')
        self.c.put_tree(["images/ui/cursor.png"])
        code, out = self.c.run()
        self.assertEqual(code, 1)
        self.assertIn("FAIL images/ui/fromrr", out)   # the app library the game builds is read
        self.assertNotIn("skeleton", out)
        self.assertNotIn("battlecore", out)

    def test_headers_and_menus_are_read(self):
        self.c.source("game/include/h.h", '#define K "images/ui/inheader"\n')
        self.c.source("game/menus/m.c", 'void f(void){ mui_image("ui/inmenus", 0, 0, 0, 0, 0); }')
        code, out = self.c.run()
        self.assertEqual(code, 1)
        self.assertIn("FAIL images/ui/inheader", out)
        self.assertIn("FAIL images/ui/inmenus", out)

    def test_a_scan_that_sees_nothing_fails(self):
        r = subprocess.run([sys.executable, "-I", SCRIPT, self.c.root, "--tree", self.c.tree, "--allow", self.c.allow], capture_output=True, text=True)
        self.assertEqual(r.returncode, 1)
        self.assertIn("the scan is broken", r.stdout + r.stderr)

    def test_needs_a_pack_list(self):
        r = subprocess.run([sys.executable, "-I", SCRIPT, self.c.root], capture_output=True, text=True)
        self.assertNotEqual(r.returncode, 0)


class Fetch(unittest.TestCase):
    def setUp(self):
        self.c = Checkout()
        self.addCleanup(self.c.dir.cleanup)
        os.makedirs(os.path.join(self.c.root, "sd-builder"))
        with open(os.path.join(self.c.root, "sd-builder", "pins.json"), "w") as f:
            json.dump({"assets": {"repo": "o/r", "commit": "abc1234", "files": 2}}, f)

    def reply(self, tree, truncated=False):
        body = json.dumps({"tree": tree, "truncated": truncated}).encode()
        resp = mock.MagicMock()
        resp.__enter__.return_value = io.BytesIO(body)
        return resp

    def test_paths_of_the_pinned_commit(self):
        tree = [{"path": "images/a.png", "type": "blob"}, {"path": "images", "type": "tree"}, {"path": "images/b.png", "type": "blob"}]
        with mock.patch.object(mod.urllib.request, "urlopen", return_value=self.reply(tree)) as m:
            self.assertEqual(mod.fetch_tree(self.c.root), ["images/a.png", "images/b.png"])
        self.assertIn("/repos/o/r/git/trees/abc1234?recursive=1", m.call_args[0][0].full_url)

    def test_cut_off_list_fails(self):
        with mock.patch.object(mod.urllib.request, "urlopen", return_value=self.reply([], truncated=True)):
            with self.assertRaises(SystemExit) as e:
                mod.fetch_tree(self.c.root)
        self.assertIn("cut-off", str(e.exception))

    def test_a_pack_that_is_not_the_pinned_size_fails(self):
        tree = [{"path": "images/a.png", "type": "blob"}]
        with mock.patch.object(mod.urllib.request, "urlopen", return_value=self.reply(tree)):
            with self.assertRaises(SystemExit) as e:
                mod.fetch_tree(self.c.root)
        self.assertIn("pins.json says 2", str(e.exception))

    def test_network_errors_are_tried_again_then_fail(self):
        with mock.patch.object(mod.urllib.request, "urlopen", side_effect=OSError("down")) as m, mock.patch.object(mod.time, "sleep") as sl:
            with self.assertRaises(SystemExit) as e:
                mod.fetch_tree(self.c.root)
        self.assertEqual(m.call_count, 4)
        self.assertEqual([c[0][0] for c in sl.call_args_list], [2, 4, 8])   # it waits between tries, not after the last
        self.assertIn("could not read", str(e.exception))

    def test_a_second_try_can_succeed(self):
        tree = [{"path": "images/a.png", "type": "blob"}, {"path": "images/b.png", "type": "blob"}]
        with mock.patch.object(mod.urllib.request, "urlopen", side_effect=[OSError("busy"), self.reply(tree)]), mock.patch.object(mod.time, "sleep"):
            self.assertEqual(mod.fetch_tree(self.c.root), ["images/a.png", "images/b.png"])

    def test_a_token_is_sent_when_there_is_one(self):
        tree = [{"path": "images/a.png", "type": "blob"}, {"path": "images/b.png", "type": "blob"}]
        with mock.patch.dict(os.environ, {"GITHUB_TOKEN": "tok"}), mock.patch.object(mod.urllib.request, "urlopen", return_value=self.reply(tree)) as m:
            mod.fetch_tree(self.c.root)
        self.assertEqual(m.call_args[0][0].get_header("Authorization"), "Bearer tok")


class RealRepo(unittest.TestCase):
    """The repository's own sources, against the one place the pack's list is not needed: the scan itself finds the pictures it should."""

    def test_the_scan_sees_the_sources(self):
        root = os.path.dirname(os.path.dirname(HERE))
        names = mod.collect(root)
        self.assertGreaterEqual(len(names), 100)
        self.assertIn("images/ui/text_images/%s/battle_ui/pbinfo_%s_type%s", names)   # the type icons (game/source/battle_view.c)
        self.assertIn("images/types", names)   # a menus-layer name: pxa_type's mui_image("types", ...)


if __name__ == "__main__":
    unittest.main(verbosity=1)

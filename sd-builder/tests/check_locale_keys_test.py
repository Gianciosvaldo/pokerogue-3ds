#!/usr/bin/env python3
"""Tests for check_locale_keys.py: a made-up checkout and locale pack, and what the check says of each way a text can be asked for or missing.

    python3 -I sd-builder/tests/check_locale_keys_test.py
"""
import importlib.util
import io
import json
import os
import subprocess
import sys
import tempfile
import unittest
import zipfile
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.environ.get("CHECK_SCRIPT", os.path.join(HERE, "check_locale_keys.py"))   # the plants run the tests over a changed copy
spec = importlib.util.spec_from_file_location("check_locale_keys", SCRIPT)
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)

BATTLE = {
    "singleWildAppeared": "A wild {{pokemonName}} appeared!",
    "eggSkipPrompt_one": "{{eggsToHatch}} Egg is ready to hatch.\nSkip to Egg summary?",
    "eggSkipPrompt_other": "{{eggsToHatch}} Eggs are ready to hatch.\nSkip to Egg summary?",
    "stats": "Stats",
}
PACK = {
    "battle": BATTLE,
    "move-trigger": {"fly": {"chargeAnim": "flew up high"}},
    "battler-tags": {"wrapOnAdd": "{{pokemonNameWithAffix}} was wrapped"},
    "pokemon": {"bulbasaur": "Bulbasaur"},
    "move": {"pound": {"name": "Pound", "effect": "x"}},
    "ability": {"stench": {"name": "Stench", "description": "d"}},
    "nature": {"hardy": "Hardy"},
    "biomes": {"town": "Town"},
    "mystery-encounters/lost-at-sea-dialogue": {"intro": "i", "option": {"1": {"label": "l"}}},
    "achv": {"Achievements": {"x": "y"}, "MoneyAchv": {"name": "n"}},
    "modifier-type": {"ModifierType": {"X": {"name": "n"}}},
    "party-ui-handler": {"gender_male": "he", "gender_female": "she"},
}


class Checkout:
    """A temporary checkout: C sources in places, a pack, an allow list."""

    def __init__(self, pack=None):
        self.dir = tempfile.TemporaryDirectory()
        self.root = self.dir.name
        self.pack = os.path.join(self.root, "pack")
        self.allow = os.path.join(self.root, "allow.txt")
        for name, data in (pack or PACK).items():
            path = os.path.join(self.pack, "en", name + ".json")
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w") as f:
                json.dump(data, f)
        open(self.allow, "w").close()

    def source(self, rel, text):
        path = os.path.join(self.root, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w") as f:
            f.write(text)

    def run(self, *more):
        r = subprocess.run([sys.executable, "-I", SCRIPT, self.root, "--locales", self.pack, "--allow", self.allow, "--min-keys", "1", "--min-names", "0", *more],
                           capture_output=True, text=True)
        return r.returncode, r.stdout + r.stderr


class Scan(unittest.TestCase):
    def keys(self, src):
        return [lit for lit, _end, _code in mod.literals(src) if mod.KEY_RE.fullmatch(lit)]

    def test_literals_outside_comments(self):
        self.assertEqual(self.keys('i18n_t(b, n, "battle:a", NULL); /* "battle:b" */ // "battle:c"\n i18n_t(b, n, "battle:d", NULL);'), ["battle:a", "battle:d"])

    def test_a_quote_inside_a_string_does_not_end_it(self):
        self.assertEqual(self.keys('x = "say \\"//\\" there"; y = "battle:after";'), ["battle:after"])

    def test_a_character_literal_with_a_quote_does_not_start_a_string(self):
        self.assertEqual(self.keys("c = '\"'; i18n_t(b, n, \"battle:a\", NULL);"), ["battle:a"])

    def test_not_a_key(self):
        self.assertEqual(self.keys('"hello world" "a:b c" "http://x" "12:30" "battle:" "x"'), [])

    def test_kebab_case_as_the_games_i18n_makes_it(self):
        self.assertEqual(mod.kebab("fooBAR"), "foo-bar")
        self.assertEqual(mod.kebab("Foo"), "foo")
        self.assertEqual(mod.kebab("a1B"), "a1-b")

    def test_file_names(self):
        self.assertEqual(mod.ns_file("moveTriggers"), "move-trigger")
        self.assertEqual(mod.ns_file("battle"), "battle")
        self.assertEqual(mod.ns_file("partyUiHandler"), "party-ui-handler")
        self.assertEqual(mod.ns_file("mysteryEncounters/lostAtSea"), "mystery-encounters/lost-at-sea-dialogue")
        self.assertEqual(mod.ns_file("biome"), "biomes")


class Judge(unittest.TestCase):
    def setUp(self):
        self.c = Checkout()
        self.c.source("game/source/base.c", 'a("battle:singleWildAppeared");')   # a key the scan always finds, so the "scan is broken" guard stays quiet
        self.c.source("game/source/a.c", "")

    def check(self, src, *more, path="game/source/a.c"):
        self.c.source(path, src)
        return self.c.run(*more)

    def test_a_key_in_the_pack_passes(self):
        code, out = self.check('i18n_t(t, n, "battle:singleWildAppeared", "pokemonName", p, NULL);')
        self.assertEqual(code, 0, out)

    def test_a_missing_key_fails_and_names_where(self):
        code, out = self.check('i18n_t(t, n, "battle:doubleWildAppeared", NULL);')
        self.assertEqual(code, 1)
        self.assertIn("FAIL battle:doubleWildAppeared: not in the pack (game/source/a.c)", out)

    def test_the_stats_key_of_the_title(self):
        code, out = self.check('i18n_t(t, n, "menu:stats", NULL);')
        self.assertEqual(code, 1)
        self.assertIn("FAIL menu:stats", out)
        self.assertIn("no file menu.json", out)

    def test_a_namespace_file_the_pack_lacks(self):
        code, out = self.check('i18n_t(t, n, "noSuchFile:x", NULL);')
        self.assertEqual(code, 1)
        self.assertIn("no file no-such-file.json", out)

    def test_nested_paths_and_mapped_namespaces(self):
        code, out = self.check('a("moveTriggers:fly.chargeAnim"); b("move:pound.effect"); c("mysteryEncounters/lostAtSea:option.1.label");')
        self.assertEqual(code, 0, out)
        code, out = self.check('a("moveTriggers:fly.nope");')
        self.assertEqual(code, 1)

    def test_a_group_is_not_a_text(self):
        code, out = self.check('a("moveTriggers:fly");')
        self.assertEqual(code, 1)
        self.assertIn("a group of texts", out)

    def test_plural_forms_need_a_count(self):
        code, out = self.check('i18n_t(t, n, "battle:eggSkipPrompt", "eggsToHatch", num, NULL);')
        self.assertEqual(code, 1)
        self.assertIn('only as battle:eggSkipPrompt_one', out)

    def test_plural_forms_with_a_count_pass(self):
        code, out = self.check('i18n_t(t, n, "battle:eggSkipPrompt", "eggsToHatch", num, "count", num, NULL);')
        self.assertEqual(code, 0, out)

    def test_a_count_far_away_is_not_this_calls(self):
        code, out = self.check('i18n_t(t, n, "battle:eggSkipPrompt", "eggsToHatch", num, NULL);\n' + "/* x */" + " " * 900 + 'other("count");')
        self.assertEqual(code, 1)

    def test_a_count_in_a_comment_is_not_asked(self):
        code, out = self.check('i18n_t(t, n, "battle:eggSkipPrompt", "eggsToHatch", num, NULL); /* "count" */')
        self.assertEqual(code, 1)

    def test_a_count_asked_for_a_pr_msg(self):
        code, out = self.check('const char *key = "battle:eggSkipPrompt";\nx = pr_msg2(key, a, pr_arg_int("count", 3));')
        self.assertEqual(code, 0, out)

    def test_context_forms_need_a_context(self):
        code, out = self.check('i18n_t(t, n, "partyUiHandler:gender", NULL);')
        self.assertEqual(code, 1)
        self.assertIn('"context"', out)
        code, out = self.check('i18n_t(t, n, "partyUiHandler:gender", "context", g, NULL);')
        self.assertEqual(code, 0, out)

    def test_an_identity_is_not_a_text(self):
        code, out = self.check('a("battle:stats"); key = "ability:12"; k2 = "move:3";')
        self.assertEqual(code, 0, out)

    def test_a_key_the_cores_alias_passes_when_the_new_key_is_there(self):
        self.c.source("battle-core/src/text.c", 'static const key_alias key_aliases[] = {\n    {"battlerTags:wrapOnTrap", "battlerTags:wrapOnAdd", {0}, {0}},\n};\n')
        code, out = self.check('pr_msg1("battlerTags:wrapOnTrap", n);')
        self.assertEqual(code, 0, out)
        self.assertIn("ok:", out)

    def test_a_key_aliased_to_a_missing_key_fails(self):
        self.c.source("battle-core/src/text.c", 'static const key_alias key_aliases[] = {\n    {"battlerTags:bindOnTrap", "battlerTags:bindOnAdd", {0}, {0}},\n};\n')
        code, out = self.check('pr_msg1("battlerTags:bindOnTrap", n);')
        self.assertEqual(code, 1)
        self.assertIn("which the pack lacks too", out)

    def test_a_key_without_an_alias_row_fails(self):
        self.c.source("battle-core/src/text.c", 'static const key_alias key_aliases[] = {\n    {"battlerTags:wrapOnTrap", "battlerTags:wrapOnAdd", {0}, {0}},\n};\n')
        code, out = self.check('pr_msg1("battlerTags:clampOnTrap", n);')
        self.assertEqual(code, 1)

    def test_own_texts_pass(self):
        self.c.source("game/include/own_texts.h", 'if (!strcmp(key, "settings:typeIcons")) return "Type Icons";\n')
        code, out = self.check('i18n_t(t, n, "settings:typeIcons", NULL);')
        self.assertEqual(code, 0, out)

    def test_custom_dialogue_passes_and_missing_lines_fail(self):
        self.c.source("game/source/custom_texts.h", '''#define CUSTOM_X_JSON \\
  "{\\"intro\\":\\"hello\\"," \\
  "\\"result\\":{\\"win\\":\\"You won, {{name}}\\"}}"
static inline const char* custom_text_file(const char* file, size_t* len) {
  static const struct { const char* file; const char* json; } FILES[] = {
      {"mystery-encounters/x-dialogue", CUSTOM_X_JSON},
  };
}
''')
        code, out = self.check('a("mysteryEncounters/x:intro"); b("mysteryEncounters/x:result.win");')
        self.assertEqual(code, 0, out)
        code, out = self.check('a("mysteryEncounters/x:result.lose");')
        self.assertEqual(code, 1)
        self.assertIn("custom dialogue", out)

    def test_built_keys_are_looked_up_by_shape(self):
        code, out = self.check('a("battle:stats"); snprintf(k, n, "achv:%sAchv.name", s); snprintf(k, n, "modifierType:ModifierType.%s.name", s); a("achv:Achievements.");')
        self.assertEqual(code, 0, out)
        code, out = self.check('a("battle:stats"); snprintf(k, n, "achv:%s.name", s); snprintf(k, n, "achv:%s.name.%d", s, i);')
        self.assertEqual(code, 0, out)

    def test_a_built_key_whose_group_is_gone_fails(self):
        code, out = self.check('a("battle:stats"); snprintf(k, n, "modifierType:Gone.%s.name", s);')
        self.assertEqual(code, 1)
        self.assertIn("no group modifierType:Gone", out)
        code, out = self.check('a("battle:stats"); snprintf(k, n, "nowhere:%s", s);')
        self.assertEqual(code, 1)

    def test_a_group_prefix_must_exist(self):
        code, out = self.check('a("battle:stats"); a("modifierType:Gone.");')
        self.assertEqual(code, 1)

    def test_the_allow_list(self):
        self.check('i18n_t(t, n, "battle:doubleWildAppeared", NULL);')
        with open(self.c.allow, "w") as f:
            f.write("# why\nbattle:doubleWildAppeared   # a marker\nbattle:gone   # nobody asks\n")
        code, out = self.c.run()
        self.assertEqual(code, 0, out)
        self.assertIn("1 allowed", out)
        self.assertIn("note: battle:gone is in the allow list but no source asks for it any more", out)

    def test_too_few_keys_means_the_scan_is_broken(self):
        self.c.source("game/source/a.c", 'a("battle:singleWildAppeared");')
        r = subprocess.run([sys.executable, "-I", SCRIPT, self.c.root, "--locales", self.c.pack, "--allow", self.c.allow, "--min-keys", "50", "--min-names", "0"], capture_output=True, text=True)
        self.assertEqual(r.returncode, 1)
        self.assertIn("scan is broken", r.stdout + r.stderr)

    def test_tests_and_tools_are_not_read(self):
        self.c.source("custom-core/tests/a_test.c", 'a("battle:nope");')
        self.c.source("football-core/tools/x.c", 'a("battle:nope");')
        self.c.source("custom-core/build/y.c", 'a("battle:nope");')
        self.c.source("custom-core/work/z.c", 'a("battle:nope");')
        self.c.source("football-core/test/w.c", 'a("battle:nope");')
        code, out = self.check('a("battle:singleWildAppeared");')
        self.assertEqual(code, 0, out)

    def test_headers_are_read(self):
        code, out = self.check('#define K "battle:nope"\n', path="game/include/x.h")
        self.assertEqual(code, 1)

    def test_the_cores_are_read(self):
        for d in ("game-core/src", "battle-core/src", "battle-core/gen/out"):
            code, out = self.check('a("battle:nope");', path=d + "/z.c")
            self.assertEqual(code, 1, d)
            self.check("", path=d + "/z.c")

    def test_list_shows_how_each_was_found(self):
        code, out = self.check('a("battle:singleWildAppeared"); b("battle:nope");', "--list")
        self.assertIn("pack", out.splitlines()[0] if "singleWild" in out.splitlines()[0] else out)
        self.assertIn("MISSING", out)


class Tables(unittest.TestCase):
    def setUp(self):
        self.c = Checkout()
        self.c.source("game/source/a.c", "")

    def gen(self, species=("bulbasaur",), moves=("none", "pound"), abilities=("none", "stench")):
        sp = "".join('    "%s",\n' % s for s in species)
        mv = "".join('    {"%s", ""},\n' % m for m in moves)
        ab = "".join('    {%d, "%s", 3, 0, 0, 993, 0, {0}},\n' % (i, a) for i, a in enumerate(abilities))
        self.c.source("battle-core/gen/out/pr_data.c", (
            "const pr_move_text_info pr_move_text[PR_MOVE_COUNT] = {\n" + mv + "};\n"
            "const char *const pr_species_i18n[PR_SPECIES_COUNT] = {\n" + sp + "};\n"
            "const pr_ability pr_abilities[PR_ABILITY_COUNT] = {\n" + ab + "};\n"))

    def run_(self):
        r = subprocess.run([sys.executable, "-I", SCRIPT, self.c.root, "--locales", self.c.pack, "--allow", self.c.allow, "--min-keys", "0", "--min-names", "0"], capture_output=True, text=True)
        return r.returncode, r.stdout + r.stderr

    def test_names_in_the_tables_are_looked_up(self):
        self.gen()
        code, out = self.run_()
        self.assertEqual(code, 0, out)

    def test_a_species_the_pack_lacks(self):
        self.gen(species=("bulbasaur", "missingno"))
        code, out = self.run_()
        self.assertEqual(code, 1)
        self.assertIn("FAIL pokemon:missingno", out)

    def test_a_move_the_pack_lacks(self):
        self.gen(moves=("none", "pound", "splash"))
        code, out = self.run_()
        self.assertEqual(code, 1)
        self.assertIn("FAIL move:splash.name", out)

    def test_an_ability_the_pack_lacks_has_its_name_and_description_asked(self):
        self.gen(abilities=("none", "stench", "overgrow"))
        code, out = self.run_()
        self.assertEqual(code, 1)
        self.assertIn("FAIL ability:overgrow.name", out)
        self.assertIn("FAIL ability:overgrow.description", out)

    def test_ids_the_pin_has_no_ability_for_are_skipped(self):
        self.gen(abilities=("none", "stench", "ability314"))
        code, out = self.run_()
        self.assertEqual(code, 0, out)

    def test_natures_and_biomes(self):
        self.gen()
        self.c.source("game/menus/menus_names.c", 'const char* const menu_biome_keys[2] = {\n  "town", "nowhere",\n};\nconst char* const menu_nature_keys[2] = {\n  "hardy", "bold",\n};\n')
        code, out = self.run_()
        self.assertEqual(code, 1)
        self.assertIn("FAIL biome:nowhere", out)
        self.assertIn("FAIL nature:bold", out)
        self.assertNotIn("FAIL biome:town", out)

    def test_too_few_names_means_the_scan_is_broken(self):
        self.gen()
        r = subprocess.run([sys.executable, "-I", SCRIPT, self.c.root, "--locales", self.c.pack, "--allow", self.c.allow, "--min-keys", "0"], capture_output=True, text=True)
        self.assertEqual(r.returncode, 1)
        self.assertIn("scan is broken", r.stdout + r.stderr)


class Fetch(unittest.TestCase):
    def zip_bytes(self, files):
        buf = io.BytesIO()
        with zipfile.ZipFile(buf, "w") as z:
            for name, data in files.items():
                z.writestr(name, data)
        return buf.getvalue()

    def checkout(self, count):
        d = tempfile.TemporaryDirectory()
        os.makedirs(os.path.join(d.name, "sd-builder"))
        with open(os.path.join(d.name, "sd-builder", "pins.json"), "w") as f:
            json.dump({"locales": {"repo": "x/y", "commit": "abcdef1234", "url": "https://example.invalid/zip", "files": count}}, f)
        return d

    def test_the_pack_is_read_from_the_zip(self):
        data = self.zip_bytes({"y-abc/en/battle.json": json.dumps(BATTLE), "y-abc/en/mystery-encounters/lost-at-sea-dialogue.json": "{}", "y-abc/it/battle.json": "{}", "y-abc/README.md": "x"})
        d = self.checkout(4)
        resp = mock.MagicMock()
        resp.__enter__.return_value.read.return_value = data
        with mock.patch.object(mod.urllib.request, "urlopen", return_value=resp):
            pack = mod.fetch_pack(d.name)
        self.assertEqual(sorted(pack.files), ["battle", "mystery-encounters/lost-at-sea-dialogue"])
        self.assertEqual(pack.files["battle"], BATTLE)   # not the Italian file of the same name

    def test_a_pack_with_the_wrong_file_count_is_refused(self):
        data = self.zip_bytes({"y-abc/en/battle.json": "{}"})
        d = self.checkout(2)
        resp = mock.MagicMock()
        resp.__enter__.return_value.read.return_value = data
        with mock.patch.object(mod.urllib.request, "urlopen", return_value=resp):
            with self.assertRaises(SystemExit) as e:
                mod.fetch_pack(d.name)
        self.assertIn("pins.json says 2", str(e.exception))

    def test_a_download_that_keeps_failing_says_so(self):
        d = self.checkout(1)
        with mock.patch.object(mod.urllib.request, "urlopen", side_effect=OSError("down")), mock.patch.object(mod.time, "sleep"):
            with self.assertRaises(SystemExit) as e:
                mod.fetch_pack(d.name)
        self.assertIn("could not download", str(e.exception))


if __name__ == "__main__":
    unittest.main()

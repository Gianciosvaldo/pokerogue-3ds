"""Planted faults for game-core's Mega Heatran / Mega Tatsugiri ability test: each one is a small change to a generated table, a battle-core source
file or the app's text hook, built and linked ahead of the libraries, and tests/mega_abilities_host_test.c (or, for the compiled-in texts,
game/tests/own_texts_test.c) must fail on every one (any non-zero exit: a failed check or a crash), while the unchanged code passes.
The generated-table anchors are looked up in battle-core/gen/out/pr_data.c (the list and attribute numbers move whenever the generator is run
again); only the ability id (320, Special Order) and the form rows are fixed text.
Usage: python3 game-core/tools/mega-abilities-guards.py [OUT_DIR]   (from the repository root, after `make -C game-core build/libgc.a`)."""
from pathlib import Path
import re
import subprocess
import sys

root = Path(__file__).resolve().parent.parent          # game-core/
repo = root.parent
out = Path(sys.argv[1] if len(sys.argv) > 1 else root / "build" / "mega-abilities-guards").resolve()
out.mkdir(parents=True, exist_ok=True)
libs = [root / "build/libgc.a", root / "build/reward-core/libreward.a", root / "build/ai-core/libai.a", root / "build/run-core/librun.a",
        root / "build/run-core/battle-core/libprcore.a"]
flags = ["-I" + str(root / p) for p in ("include", "../run-core/include", "../ai-core/include", "../reward-core/include", "../reward-core/gen/out",
                                      "../battle-core/include", "../battle-core/gen/out")]
flags += ["-O2", "-g", "-std=c99", "-Wall", "-Wextra", "-Wno-unused-parameter", "-ffp-contract=off"]

DATA = "battle-core/gen/out/pr_data.c"
PK = "battle-core/src/pokemon.c"
TEXTS = "game/include/own_texts.h"
data = (repo / DATA).read_text()

# Special Order's attribute: pr_effect_info row {320, "specialOrder", ..., <attr index>, 1, ...} -> "A<index> = {... .changes = {L<n>, 1} ...}" -> "L<n>[] = {{stat, stages}}"
row = re.search(r'\{320, "specialOrder", \d+, \d+, \d+, (\d+), 1, \{0\}\}', data)
if not row:
    sys.exit("Special Order's row is not in pr_effect_info")
attr = re.search(r"^(static const pr_attr_PostSummonStatStageChangeAbAttr A%s = \{[^\n]*\.changes = \{(L\d+), 1\}[^\n]*\};)$" % row.group(1), data, re.M)
if not attr:
    sys.exit("Special Order's attribute is not a one-change PostSummonStatStageChangeAbAttr")
attr_line, list_name = attr.group(1), attr.group(2)
list_line = "static const pr_statchange %s[] = {{3, 1}};" % list_name
if data.count(list_line) != 1:
    sys.exit("Special Order's change list is not {{Sp. Atk, +1}}")

HEATRAN_ROW = '{485, 1, "mega", "Mega", 9, 8, 195, 195, 195,'
TATSU = '{978, %d, "mega-%s", "Mega %s", 15, 10, 320, 320, 320,'

# (name, file from the repository root, original, replacement, test); each original must occur exactly once
faults = [
    ("heatran-keeps-flash-fire", DATA, HEATRAN_ROW, HEATRAN_ROW.replace("195, 195, 195", "18, 18, 18"), "host"),
    ("heatran-one-slot-forgotten", DATA, HEATRAN_ROW, HEATRAN_ROW.replace("195, 195, 195", "195, 195, 18"), "host"),
    ("curly-keeps-storm-drain", DATA, TATSU % (3, "curly", "Curly"), (TATSU % (3, "curly", "Curly")).replace("320, 320, 320", "114, 114, 114"), "host"),
    ("droopy-keeps-storm-drain", DATA, TATSU % (4, "droopy", "Droopy"), (TATSU % (4, "droopy", "Droopy")).replace("320, 320, 320", "114, 114, 114"), "host"),
    ("stretchy-keeps-storm-drain", DATA, TATSU % (5, "stretchy", "Stretchy"), (TATSU % (5, "stretchy", "Stretchy")).replace("320, 320, 320", "114, 114, 114"), "host"),
    ("plain-form-gets-it-too", DATA, '"Curly Form", 15, 10, 279, 279, 114,', '"Curly Form", 15, 10, 320, 320, 320,', "host"),
    ("raises-attack", DATA, list_line, list_line.replace("{{3, 1}}", "{{1, 1}}"), "host"),
    ("raises-two-stages", DATA, list_line, list_line.replace("{{3, 1}}", "{{3, 2}}"), "host"),
    ("lowers-instead", DATA, list_line, list_line.replace("{{3, 1}}", "{{3, -1}}"), "host"),
    ("raises-the-foe", DATA, attr_line, attr_line.replace(".selfTarget = true", ".selfTarget = false"), "host"),
    ("not-on-mega-evolving", DATA, attr_line, attr_line.replace(".activateOnGain = true", ".activateOnGain = false"), "host"),
    ("mega-step-skips-the-summon-effects", PK, "    pr_apply_ab_attrs(bt, PR_AC_PostSummonAbAttr, &gain);\n}\n\nvoid pr_dynamax",
     "}\n\nvoid pr_dynamax", "host"),
    ("name-wrong", TEXTS, 'return "Special Order";', 'return "Premium Grade";', "texts"),
    ("description-missing", TEXTS, 'if (!strcmp(key, "ability:specialOrder.description"))', 'if (!strcmp(key, "ability:specialOrder.descriptio"))', "texts"),
    ("description-old-wording", TEXTS, 'return "When the Pokémon enters a battle, its Sp. Atk stat is boosted by 1 stage.";',
     'return "Boosts the Pokémon’s Sp. Atk stat when the Pokémon enters a battle.";', "texts"),
    ("name-key-misspelled", TEXTS, 'if (!strcmp(key, "ability:specialOrder.name"))', 'if (!strcmp(key, "ability:specialorder.name"))', "texts"),
]

test_host = root / "tests/mega_abilities_host_test.c"
exe = out / "baseline"
subprocess.run(["cc", *flags, str(test_host), *map(str, libs), "-lm", "-o", str(exe)], check=True)
base = subprocess.run([str(exe)], capture_output=True, text=True, errors="replace")
if base.returncode != 0:
    sys.exit("the unchanged code fails its own test:\n" + base.stderr)
print("baseline:", base.stdout.strip())

test_texts = repo / "game/tests/own_texts_test.c"
text_flags = ["-I" + str(repo / "game/include"), "-O2", "-std=c99", "-Wall", "-Wextra"]
subprocess.run(["cc", *text_flags, str(test_texts), "-o", str(out / "baseline-texts")], check=True)
base = subprocess.run([str(out / "baseline-texts")], capture_output=True, text=True, errors="replace")
if base.returncode != 0:
    sys.exit("the unchanged texts fail their own test:\n" + base.stderr)
print("baseline:", base.stdout.strip())

# the app's two text lookups must ask the compiled-in texts before the locale pack
for file, anchor in (("game/source/i18n.c", "static const char* lookup(const char* key) {\n  const char* own = own_text(key);\n  if (own) return own;"),
                     ("game/menus/mui.c", "const char* mui_t(const char* key) {\n  const char* own = own_text(key);\n  if (own) return own;")):
    if (repo / file).read_text().count(anchor) != 1:
        sys.exit(f"{file}: the lookup does not ask own_text() first")

missed = []
for name, file, a, b, kind in faults:
    source = (repo / file).read_text()
    if source.count(a) != 1:
        sys.exit(f"{name}: the original text is not in {file} exactly once")
    mutant = out / f"mutant-{name}{Path(file).suffix}"
    mutant.write_text(source.replace(a, b, 1))
    exe = out / f"mutant-{name}"
    if kind == "texts":
        # the test includes the header by name: put the mutant first on the include path
        mdir = out / f"inc-{name}"
        mdir.mkdir(exist_ok=True)
        (mdir / "own_texts.h").write_text(mutant.read_text())
        subprocess.run(["cc", "-I" + str(mdir), *text_flags, str(test_texts), "-o", str(exe)], check=True)
    else:
        obj = out / f"mutant-{name}.o"
        # the mutant keeps its own directory's local headers reachable; its object is linked ahead of the libraries, so their copy of the file is not pulled in
        subprocess.run(["cc", *flags, "-w", "-I" + str(repo / Path(file).parent), "-I" + str(root / "src"), "-c", str(mutant), "-o", str(obj)], check=True)
        subprocess.run(["cc", *flags, str(test_host), str(obj), *map(str, libs), "-lm", "-o", str(exe)], check=True)
    r = subprocess.run([str(exe)], capture_output=True, text=True, errors="replace")
    caught = r.returncode != 0
    print(("caught " if caught else "MISSED ") + name + (f"  (exit {r.returncode})" if caught else ""))
    if not caught:
        missed.append(name)
if missed:
    sys.exit("planted faults not caught: " + ", ".join(missed))
print(f"all {len(faults)} planted faults caught")

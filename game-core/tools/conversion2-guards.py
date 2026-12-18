"""Planted faults for game-core's Conversion 2 test: each one is a small change to a battle-core or game-core source file, built and
linked ahead of the libraries, and tests/conversion2_host_test.c must fail on every one (any non-zero exit: a failed check or a
crash), while the unchanged code passes it.
Usage: python3 game-core/tools/conversion2-guards.py [OUT_DIR]   (from the repository root, after `make -C game-core build/libgc.a`)."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent.parent          # game-core/
repo = root.parent
out = Path(sys.argv[1] if len(sys.argv) > 1 else root / "build" / "conversion2-guards").resolve()
out.mkdir(parents=True, exist_ok=True)
libs = [root / "build/libgc.a", root / "build/reward-core/libreward.a", root / "build/ai-core/libai.a", root / "build/run-core/librun.a",
        root / "build/run-core/battle-core/libprcore.a"]
flags = ["-I" + str(root / p) for p in ("include", "../run-core/include", "../ai-core/include", "../reward-core/include", "../reward-core/gen/out",
                                      "../battle-core/include", "../battle-core/gen/out")]
flags += ["-O2", "-g", "-std=c99", "-Wall", "-Wextra", "-Wno-unused-parameter", "-ffp-contract=off"]

EN = "battle-core/src/engine.c"
ME = "battle-core/src/move_effects.c"
TX = "battle-core/src/text.c"
GB = "game-core/src/gc_battle.c"

# (name, file from the repository root, original, replacement); each original must occur exactly once
faults = [
    ("recorded-without-the-flag", EN, "if ((bt->deviations & PR_DEV_CONVERSION_2) && tm.move > 0 && tm.move < PR_MOVE_COUNT)", "if (tm.move > 0 && tm.move < PR_MOVE_COUNT)"),
    ("never-recorded", EN, "if ((bt->deviations & PR_DEV_CONVERSION_2) && tm.move > 0 && tm.move < PR_MOVE_COUNT)", "if (0 && tm.move > 0 && tm.move < PR_MOVE_COUNT)"),
    ("recorded-type-off-by-one", EN, "tm.type_used = (uint8_t)(pr_get_move_type(bt, p, tm.move) + 1);", "tm.type_used = (uint8_t)(pr_get_move_type(bt, p, tm.move) + 2);"),
    ("recorded-the-moves-own-type", EN, "tm.type_used = (uint8_t)(pr_get_move_type(bt, p, tm.move) + 1);", "tm.type_used = (uint8_t)(pr_moves[tm.move].type + 1);"),
    ("reader-ignores-the-record", ME, "int attack_type = last->type_used ? last->type_used - 1 : pr_moves[last->move].type;", "int attack_type = pr_moves[last->move].type;"),
    ("reader-off-by-one", ME, "int attack_type = last->type_used ? last->type_used - 1 : pr_moves[last->move].type;", "int attack_type = last->type_used ? last->type_used : pr_moves[last->move].type;"),
    ("reader-always-the-record", ME, "int attack_type = last->type_used ? last->type_used - 1 : pr_moves[last->move].type;", "int attack_type = last->type_used - 1;"),
    ("label-kept", TX, "case MOVE_ID_CONVERSION_2: return (pr_text_deviations & PR_DEV_CONVERSION_2) != 0;", "case MOVE_ID_CONVERSION_2: return false;"),
    ("label-always-dropped", TX, "case MOVE_ID_CONVERSION_2: return (pr_text_deviations & PR_DEV_CONVERSION_2) != 0;", "case MOVE_ID_CONVERSION_2: return true;"),
    ("label-on-another-bit", TX, "case MOVE_ID_CONVERSION_2: return (pr_text_deviations & PR_DEV_CONVERSION_2) != 0;",
     "case MOVE_ID_CONVERSION_2: return (pr_text_deviations & (PR_DEV_CONVERSION_2 | PR_DEV_TERA_MOVE_CATEGORY)) != 0;"),
    ("real-runs-without-the-flag", GB, "| PR_DEV_CONVERSION_2", ""),
    ("text-not-told-of-the-flag", GB, "    pr_text_deviations = bt->deviations;\n", ""),
]

test = root / "tests/conversion2_host_test.c"
exe = out / "baseline"
subprocess.run(["cc", *flags, str(test), *map(str, libs), "-lm", "-o", str(exe)], check=True)
base = subprocess.run([str(exe)], capture_output=True, text=True, errors="replace")
if base.returncode != 0:
    sys.exit("the unchanged code fails its own test:\n" + base.stderr)
print("baseline:", base.stdout.strip())

missed = []
for name, file, a, b in faults:
    source = (repo / file).read_text()
    if source.count(a) != 1:
        sys.exit(f"{name}: the original text is not in {file} exactly once")
    mutant = out / f"mutant-{name}.c"
    mutant.write_text(source.replace(a, b, 1))
    obj = out / f"mutant-{name}.o"
    # the mutant keeps its own directory's local headers reachable; its object is linked ahead of the libraries, so their copy of the file is not pulled in
    subprocess.run(["cc", *flags, "-w", "-I" + str(repo / Path(file).parent), "-I" + str(root / "src"), "-c", str(mutant), "-o", str(obj)], check=True)
    exe = out / f"mutant-{name}"
    subprocess.run(["cc", *flags, str(test), str(obj), *map(str, libs), "-lm", "-o", str(exe)], check=True)
    r = subprocess.run([str(exe)], capture_output=True, text=True, errors="replace")
    caught = r.returncode != 0
    print(("caught " if caught else "MISSED ") + name + (f"  (exit {r.returncode})" if caught else ""))
    if not caught:
        missed.append(name)
if missed:
    sys.exit("planted faults not caught: " + ", ".join(missed))
print(f"all {len(faults)} planted faults caught")

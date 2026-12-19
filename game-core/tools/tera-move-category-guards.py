"""Planted faults for game-core's Tera move category test: each one is a small change to a battle-core or game-core source file, built and
linked ahead of the libraries, and tests/tera_move_category_host_test.c must fail on every one (any non-zero exit: a failed check or a
crash), while the unchanged code passes it.
Usage: python3 game-core/tools/tera-move-category-guards.py [OUT_DIR]   (from the repository root, after `make -C game-core build/libgc.a`)."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent.parent          # game-core/
repo = root.parent
out = Path(sys.argv[1] if len(sys.argv) > 1 else root / "build" / "tera-move-category-guards").resolve()
out.mkdir(parents=True, exist_ok=True)
libs = [root / "build/libgc.a", root / "build/reward-core/libreward.a", root / "build/ai-core/libai.a", root / "build/run-core/librun.a",
        root / "build/run-core/battle-core/libprcore.a"]
flags = ["-I" + str(root / p) for p in ("include", "../run-core/include", "../ai-core/include", "../reward-core/include", "../reward-core/gen/out",
                                      "../battle-core/include", "../battle-core/gen/out")]
flags += ["-O2", "-g", "-std=c99", "-Wall", "-Wextra", "-Wno-unused-parameter", "-ffp-contract=off"]

MA = "battle-core/src/move_attrs.c"
PK = "battle-core/src/pokemon.c"
TX = "battle-core/src/text.c"
GB = "game-core/src/gc_battle.c"

# (name, file from the repository root, original, replacement); each original must occur exactly once
faults = [
    ("flag-never-read", MA, ".unmodified = (bt->deviations & PR_DEV_TERA_MOVE_CATEGORY) != 0};", ".unmodified = false};"),
    ("flag-ignored", MA, ".unmodified = (bt->deviations & PR_DEV_TERA_MOVE_CATEGORY) != 0};", ".unmodified = true};"),
    ("ruin-still-read", PK, "for (int i = 0; i < 4 && !field_applied && !sp->unmodified; i++) {", "for (int i = 0; i < 4 && !field_applied; i++) {"),
    ("slow-start-still-read", PK, "if (!sp->unmodified && pr_has_battler_tag(bt, p, BATTLER_TAG_TYPE_SLOW_START)) ret = (double)(effective_stat_int32(ret) >> 1);\n        break;\n    case STAT_DEF:",
     "if (pr_has_battler_tag(bt, p, BATTLER_TAG_TYPE_SLOW_START)) ret = (double)(effective_stat_int32(ret) >> 1);\n        break;\n    case STAT_DEF:"),
    ("abilities-counted", MA, "pr_stat_params sp = {.opponent = target, .move = move, .ignore_ability = true, .ignore_opp_ability = true,\n                                 .ignore_ally_ability = true, .ignore_held_items = true, .simulated = true,",
     "pr_stat_params sp = {.opponent = target, .move = move, .ignore_ability = false, .ignore_opp_ability = true,\n                                 .ignore_ally_ability = true, .ignore_held_items = true, .simulated = true,"),
    ("not-terastallized-counts", MA, "if (user->terastallized\n                && pr_get_effective_stat_p(bt, user, STAT_ATK, &sp)", "if (pr_get_effective_stat_p(bt, user, STAT_ATK, &sp)"),
    ("comparison-reversed", MA, "&& pr_get_effective_stat_p(bt, user, STAT_ATK, &sp) > pr_get_effective_stat_p(bt, user, STAT_SPATK, &sp))\n                category = MOVE_CATEGORY_PHYSICAL;\n            break;\n        }\n        case PR_AC_ShellSideArmCategoryAttr",
     "&& pr_get_effective_stat_p(bt, user, STAT_ATK, &sp) < pr_get_effective_stat_p(bt, user, STAT_SPATK, &sp))\n                category = MOVE_CATEGORY_PHYSICAL;\n            break;\n        }\n        case PR_AC_ShellSideArmCategoryAttr"),
    ("label-kept", TX, "case MOVE_ID_TERA_STARSTORM: return (pr_text_deviations & PR_DEV_TERA_MOVE_CATEGORY) != 0;", "case MOVE_ID_TERA_STARSTORM: return false;"),
    ("label-always-dropped", TX, "case MOVE_ID_TERA_STARSTORM: return (pr_text_deviations & PR_DEV_TERA_MOVE_CATEGORY) != 0;", "case MOVE_ID_TERA_STARSTORM: return true;"),
    ("label-on-another-bit", TX, "case MOVE_ID_TERA_STARSTORM: return (pr_text_deviations & PR_DEV_TERA_MOVE_CATEGORY) != 0;",
     "case MOVE_ID_TERA_STARSTORM: return (pr_text_deviations & (PR_DEV_TERA_MOVE_CATEGORY | PR_DEV_SHELL_SIDE_ARM_CONTACT)) != 0;"),
    ("label-for-the-wrong-move", TX, "case MOVE_ID_SHELL_SIDE_ARM: return (pr_text_deviations & PR_DEV_SHELL_SIDE_ARM_CONTACT) != 0;",
     "case MOVE_ID_SHELL_SIDE_ARM: return (pr_text_deviations & PR_DEV_TERA_MOVE_CATEGORY) != 0;"),
    ("real-runs-without-the-flag", GB, "| PR_DEV_SHELL_SIDE_ARM_CONTACT\n                     | PR_DEV_TERA_MOVE_CATEGORY;", "| PR_DEV_SHELL_SIDE_ARM_CONTACT;"),
    ("text-not-told-of-the-flag", GB, "    pr_text_deviations = bt->deviations;\n", ""),
]

test = root / "tests/tera_move_category_host_test.c"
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

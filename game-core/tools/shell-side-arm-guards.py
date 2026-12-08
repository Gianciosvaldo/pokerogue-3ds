"""Planted faults for game-core's Shell Side Arm contact test: each one is a small change to a battle-core or game-core source file, built and
linked ahead of the libraries, and tests/shell_side_arm_contact_host_test.c must fail on every one (any non-zero exit: a failed check or a
crash), while the unchanged code passes it.
Usage: python3 game-core/tools/shell-side-arm-guards.py [OUT_DIR]   (from the repository root, after `make -C game-core build/libgc.a`)."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent.parent          # game-core/
repo = root.parent
out = Path(sys.argv[1] if len(sys.argv) > 1 else root / "build" / "shell-side-arm-guards").resolve()
out.mkdir(parents=True, exist_ok=True)
libs = [root / "build/libgc.a", root / "build/reward-core/libreward.a", root / "build/ai-core/libai.a", root / "build/run-core/librun.a",
        root / "build/run-core/battle-core/libprcore.a"]
flags = ["-I" + str(root / p) for p in ("include", "../run-core/include", "../ai-core/include", "../reward-core/include", "../reward-core/gen/out",
                                      "../battle-core/include", "../battle-core/gen/out")]
flags += ["-O2", "-g", "-std=c99", "-Wall", "-Wextra", "-Wno-unused-parameter", "-ffp-contract=off"]

AB = "battle-core/src/ab_attrs.c"
MA = "battle-core/src/move_attrs.c"
CA = "battle-core/src/closures_abilities.c"
GB = "game-core/src/gc_battle.c"

# (name, file from the repository root, original, replacement); each original must occur exactly once
faults = [
    ("always-contact", AB, "if (ssa_contact_rule(bt, move)) return shell_side_arm_physical(bt, user, vs);\n        break;",
     "if (ssa_contact_rule(bt, move)) return true;\n        break;"),
    ("never-contact", AB, "if (phys != spec) return phys > spec;", "if (phys != spec) return false;"),
    ("contact-when-special", AB, "if (phys != spec) return phys > spec;", "if (phys != spec) return phys < spec;"),
    ("long-reach-ignored", AB, "if (pr_has_ability_with_attr(bt, user, PR_AC_IgnoreContactAbAttr) || pr_move_hits_substitute(bt, move, user, target))\n            return false;",
     "if (pr_move_hits_substitute(bt, move, user, target))\n            return false;"),
    ("tie-forgets-the-flip", AB, "return bt->ssa_user == user && bt->ssa_target == vs && bt->ssa_physical;", "return false;"),
    ("tie-ignores-who", AB, "return bt->ssa_user == user && bt->ssa_target == vs && bt->ssa_physical;", "return bt->ssa_physical;"),
    ("flip-not-recorded", MA, "bt->ssa_user = user; bt->ssa_target = target; bt->ssa_physical = flip;", ""),
    ("flip-recorded-upside-down", MA, "bt->ssa_physical = flip;", "bt->ssa_physical = !flip;"),
    ("flag-ignored", AB, "return move == MOVE_ID_SHELL_SIDE_ARM && (bt->deviations & PR_DEV_SHELL_SIDE_ARM_CONTACT);",
     "return move == MOVE_ID_SHELL_SIDE_ARM;"),
    ("closure-reads-the-pin", AB, "if (ssa_contact_rule(bt, move)) return shell_side_arm_physical(bt, user, vs);\n    return (pr_moves[move].flags & MOVE_FLAGS_MAKES_CONTACT) != 0;",
     "return (pr_moves[move].flags & MOVE_FLAGS_MAKES_CONTACT) != 0;"),
    ("forecast-guard-missing", AB, "if (!user || !vs || bt->ssa_forecasting) return false;", "if (!user || !vs) return false;"),
    ("forecast-guard-never-set", MA, "    bt->ssa_forecasting = true;\n", ""),
    ("tough-claws-reads-the-flag", CA, "static double flag_contact(ARGS) { UNUSED; return pr_move_has_contact_flag(bt, m, a, b); }",
     "static double flag_contact(ARGS) { UNUSED; return (pr_moves[m].flags & MOVE_FLAGS_MAKES_CONTACT) != 0; }"),
    ("gooey-arguments-swapped", CA, "return pr_move_has_contact_flag(bt, m, b, a); }", "return pr_move_has_contact_flag(bt, m, a, b); }"),
    ("unseen-fist-without-target", AB, "flag_effect_applies(bt, move, MOVE_FLAGS_MAKES_CONTACT, user, NULL, vs, false))\n            return true;",
     "flag_effect_applies(bt, move, MOVE_FLAGS_MAKES_CONTACT, user, NULL, NULL, false))\n            return true;"),
    ("real-runs-without-the-flag", GB, "PR_DEV_FUSION_ABILITIES | PR_DEV_SHELL_SIDE_ARM_CONTACT;", "PR_DEV_FUSION_ABILITIES;"),
]

test = root / "tests/shell_side_arm_contact_host_test.c"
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

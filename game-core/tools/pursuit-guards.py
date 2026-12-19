"""Planted faults for game-core's Pursuit test: each one is a small change to a battle-core or game-core source file, built and
linked ahead of the libraries, and tests/pursuit_host_test.c must fail on every one (any non-zero exit: a failed check or a
crash), while the unchanged code passes it.
Usage: python3 game-core/tools/pursuit-guards.py [OUT_DIR]   (from the repository root, after `make -C game-core build/libgc.a`)."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent.parent          # game-core/
repo = root.parent
out = Path(sys.argv[1] if len(sys.argv) > 1 else root / "build" / "pursuit-guards").resolve()
out.mkdir(parents=True, exist_ok=True)
libs = [root / "build/libgc.a", root / "build/reward-core/libreward.a", root / "build/ai-core/libai.a", root / "build/run-core/librun.a",
        root / "build/run-core/battle-core/libprcore.a"]
flags = ["-I" + str(root / p) for p in ("include", "../run-core/include", "../ai-core/include", "../reward-core/include", "../reward-core/gen/out",
                                      "../battle-core/include", "../battle-core/gen/out")]
flags += ["-O2", "-g", "-std=c99", "-Wall", "-Wextra", "-Wno-unused-parameter", "-ffp-contract=off"]

PH = "battle-core/src/phases.c"
DM = "battle-core/src/damage.c"
SW = "battle-core/src/switching.c"
TX = "battle-core/src/text.c"
GB = "game-core/src/gc_battle.c"

CALL = "if (bt->deviations & PR_DEV_PURSUIT) pursuit_ambush(bt, e, mon);"
ORDER = "            " + CALL + "\n            pr_phase_unshift(bt, e, q);"
SIDE = "leaving->is_player ? ARENA_TAG_SIDE_ENEMY : ARENA_TAG_SIDE_PLAYER"
DOUBLE = "if ((bt->deviations & PR_DEV_PURSUIT) && move == MOVE_ID_PURSUIT && def && def->ambushed) power *= 2;"
SURE = "if ((bt->deviations & PR_DEV_PURSUIT) && move == MOVE_ID_PURSUIT && target->ambushed) acc = -1;"
CANCEL = "if ((bt->deviations & PR_DEV_PURSUIT) && do_return && last->hp <= 0) return;"
LABEL = "case MOVE_ID_PURSUIT: return (pr_text_deviations & PR_DEV_PURSUIT) != 0;"

# (name, file from the repository root, original, replacement); each original must occur exactly once
faults = [
    ("ambush-never", PH, CALL, "(void)0;"),
    ("ambush-without-the-flag", PH, CALL, "pursuit_ambush(bt, e, mon);"),
    ("ambush-after-the-switch", PH, ORDER, "            pr_phase_unshift(bt, e, q);\n            " + CALL),
    ("hunters-from-the-leavers-own-side", PH, SIDE, "leaving->is_player ? ARENA_TAG_SIDE_PLAYER : ARENA_TAG_SIDE_ENEMY"),
    ("hunter-keeps-its-own-turn", PH, "        yc->skip = true;\n        hunters[nh] = y;", "        hunters[nh] = y;"),
    ("aimed-at-the-wrong-slot", PH, "const int8_t aim[1] = {(int8_t)leaving_b};", "const int8_t aim[1] = {(int8_t)(leaving_b ^ 2)};"),
    ("leaver-not-marked", PH, "    leaving->ambushed = true;\n", ""),
    ("hunter-any-move-it-knows", PH, "yc->move != MOVE_ID_PURSUIT ||", ""),
    ("hunter-pp-slot-wrong", PH, "slot = k;\n                break;", "slot = 0;\n                break;"),
    ("power-never-doubled", DM, DOUBLE, ""),
    ("power-tripled", DM, DOUBLE, DOUBLE.replace("power *= 2", "power *= 3")),
    ("power-from-the-user", DM, DOUBLE, DOUBLE.replace("def->ambushed", "src->ambushed")),
    ("misses-allowed", PH, SURE, ""),
    ("accuracy-from-the-user", PH, SURE, SURE.replace("target->ambushed", "user->ambushed")),
    ("switch-after-the-knock-out", SW, CANCEL, ""),
    ("every-switch-cancelled", SW, CANCEL, CANCEL.replace("&& last->hp <= 0", "")),
    ("faint-replacement-cancelled", SW, CANCEL, CANCEL.replace("do_return && ", "")),
    ("no-cancel-at-zero", SW, CANCEL, CANCEL.replace("last->hp <= 0", "last->hp < 0")),
    ("label-kept", TX, LABEL, "case MOVE_ID_PURSUIT: return false;"),
    ("label-always-dropped", TX, LABEL, "case MOVE_ID_PURSUIT: return true;"),
    ("label-on-another-bit", TX, LABEL, "case MOVE_ID_PURSUIT: return (pr_text_deviations & (PR_DEV_PURSUIT | PR_DEV_UPROAR)) != 0;"),
    ("real-runs-without-the-flag", GB, "| PR_DEV_PURSUIT", ""),
    ("text-not-told-of-the-flag", GB, "    pr_text_deviations = bt->deviations;\n", ""),
]

test = root / "tests/pursuit_host_test.c"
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

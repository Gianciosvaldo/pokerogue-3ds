"""Planted faults for game-core's Dragon Darts test: each one is a small change to a battle-core or game-core source file, built and
linked ahead of the libraries, and tests/dragon_darts_host_test.c must fail on every one (any non-zero exit: a failed check or a
crash), while the unchanged code passes it.
Usage: python3 game-core/tools/dragon-darts-guards.py [OUT_DIR]   (from the repository root, after `make -C game-core build/libgc.a`)."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent.parent          # game-core/
repo = root.parent
out = Path(sys.argv[1] if len(sys.argv) > 1 else root / "build" / "dragon-darts-guards").resolve()
out.mkdir(parents=True, exist_ok=True)
libs = [root / "build/libgc.a", root / "build/reward-core/libreward.a", root / "build/ai-core/libai.a", root / "build/run-core/librun.a",
        root / "build/run-core/battle-core/libprcore.a"]
flags = ["-I" + str(root / p) for p in ("include", "../run-core/include", "../ai-core/include", "../reward-core/include", "../reward-core/gen/out",
                                      "../battle-core/include", "../battle-core/gen/out")]
flags += ["-O2", "-g", "-std=c99", "-Wall", "-Wextra", "-Wno-unused-parameter", "-ffp-contract=off"]

PH = "battle-core/src/phases.c"
TX = "battle-core/src/text.c"
GB = "game-core/src/gc_battle.c"

FIRST = "if (user->hit_count == user->hits_left && move == MOVE_ID_DRAGON_DARTS && (bt->deviations & PR_DEV_DRAGON_DARTS)) {"
MATE = "pr_pokemon *mate = slot(bt, (b & 2) | ((b & 1) ^ 1));"
KEEP = "if (fx->hit_check[i] == HIT_CHECK_RESULT_HIT) keep[nk++] = (int8_t)pr_battler_index(bt, targets[i]);"
CANCEL = "if (fx->smart_target && user->hit_count == user->hits_left) {"
WANT = "tlist(e, fx->targets)->v[(user->hit_count - user->hits_left) & 1]"
LABEL = "case MOVE_ID_DRAGON_DARTS: return (pr_text_deviations & PR_DEV_DRAGON_DARTS) != 0;"

# (name, file from the repository root, original, replacement); each original must occur exactly once
faults = [
    ("widen-without-the-flag", PH, FIRST, FIRST.replace(" && (bt->deviations & PR_DEV_DRAGON_DARTS)", "")),
    ("widen-never", PH, "if (nt == 1 && dragon_darts_widen(", "if (0 && dragon_darts_widen("),
    ("widen-any-move", PH, FIRST, FIRST.replace("move == MOVE_ID_DRAGON_DARTS && ", "")),
    ("widen-on-later-hits", PH, FIRST, FIRST.replace("user->hit_count == user->hits_left && ", "")),
    ("widen-the-users-partner", PH, "if (!mate || mate == user || !is_active_on_field(bt, mate)) return false;", "if (!mate || !is_active_on_field(bt, mate)) return false;"),
    ("widen-a-gone-partner", PH, "if (!mate || mate == user || !is_active_on_field(bt, mate)) return false;", "if (!mate || mate == user) return false;"),
    ("partner-is-the-other-side", PH, MATE, "pr_pokemon *mate = slot(bt, (b ^ 2) & 3);"),
    ("partner-is-the-same-slot", PH, MATE, "pr_pokemon *mate = slot(bt, b);"),
    ("partner-first", PH, "int8_t both[2] = {(int8_t)b, (int8_t)pr_battler_index(bt, mate)};", "int8_t both[2] = {(int8_t)pr_battler_index(bt, mate), (int8_t)b};"),
    ("no-aiming-flag", PH, "    PH(ph)->smart_target = 1;\n", ""),
    ("failed-target-never-ends-the-aiming", PH, CANCEL, "if (0 && fx->smart_target && user->hit_count == user->hits_left) {"),
    ("only-a-miss-ends-the-aiming", PH, KEEP, KEEP.replace("== HIT_CHECK_RESULT_HIT", "!= HIT_CHECK_RESULT_MISS")),
    ("only-protect-ends-the-aiming", PH, KEEP, KEEP.replace("== HIT_CHECK_RESULT_HIT", "!= HIT_CHECK_RESULT_PROTECTED")),
    ("aiming-never-ends-in-the-list", PH, "if (nl >= 0) { fx = PH(ph); fx->targets = nl; fx->smart_target = 0; }", "if (nl >= 0) { fx = PH(ph); fx->smart_target = 0; }"),
    ("next-hit-forgets-the-aiming", PH, "        PH(nx)->smart_target = fx->smart_target;                 /* PR_DEV_DRAGON_DARTS */\n", ""),
    ("every-hit-at-the-first", PH, WANT, "tlist(e, fx->targets)->v[0]"),
    ("every-hit-at-the-second", PH, WANT, "tlist(e, fx->targets)->v[1]"),
    ("hits-in-the-wrong-order", PH, WANT, "tlist(e, fx->targets)->v[1 - ((user->hit_count - user->hits_left) & 1)]"),
    ("every-hit-at-both", PH, "        if (smart_want >= 0 && pr_battler_index(bt, targets[i]) != smart_want) continue;   /* PR_DEV_DRAGON_DARTS: the other one's hit */\n", ""),
    ("animation-at-both", PH, "|| (smart_want >= 0 && b != smart_want)) continue;", ") continue;"),
    ("label-kept", TX, LABEL, "case MOVE_ID_DRAGON_DARTS: return false;"),
    ("label-always-dropped", TX, LABEL, "case MOVE_ID_DRAGON_DARTS: return true;"),
    ("label-on-another-bit", TX, LABEL, "case MOVE_ID_DRAGON_DARTS: return (pr_text_deviations & (PR_DEV_DRAGON_DARTS | PR_DEV_UPROAR)) != 0;"),
    ("real-runs-without-the-flag", GB, "| PR_DEV_DRAGON_DARTS", ""),
    ("text-not-told-of-the-flag", GB, "    pr_text_deviations = bt->deviations;\n", ""),
]

test = root / "tests/dragon_darts_host_test.c"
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

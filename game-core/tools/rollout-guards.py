"""Planted faults for game-core's Rollout and Ice Ball test: each one is a small change to a battle-core or game-core source file, built and
linked ahead of the libraries, and tests/rollout_host_test.c must fail on every one (any non-zero exit: a failed check or a
crash), while the unchanged code passes it.
Usage: python3 game-core/tools/rollout-guards.py [OUT_DIR]   (from the repository root, after `make -C game-core build/libgc.a`)."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent.parent          # game-core/
repo = root.parent
out = Path(sys.argv[1] if len(sys.argv) > 1 else root / "build" / "rollout-guards").resolve()
out.mkdir(parents=True, exist_ok=True)
libs = [root / "build/libgc.a", root / "build/reward-core/libreward.a", root / "build/ai-core/libai.a", root / "build/run-core/librun.a",
        root / "build/run-core/battle-core/libprcore.a"]
flags = ["-I" + str(root / p) for p in ("include", "../run-core/include", "../ai-core/include", "../reward-core/include", "../reward-core/gen/out",
                                      "../battle-core/include", "../battle-core/gen/out")]
flags += ["-O2", "-g", "-std=c99", "-Wall", "-Wextra", "-Wno-unused-parameter", "-ffp-contract=off"]

ME = "battle-core/src/move_effects.c"
PH = "battle-core/src/phases.c"
BT = "battle-core/src/battler_tags.c"
CM = "battle-core/src/closures_moves.c"
TX = "battle-core/src/text.c"
GB = "game-core/src/gc_battle.c"

# (name, file from the repository root, original, replacement); each original must occur exactly once
faults = [
    ("lock-never-applied", PH, "    pr_apply_move_lock(bt, e, user, move);                               /* Rollout, Ice Ball (PR_DEV_ROLLOUT) */\n", ""),
    ("lock-without-the-flag", ME, "if ((bt->deviations & PR_DEV_ROLLOUT) && (move == MOVE_ID_ROLLOUT || move == MOVE_ID_ICE_BALL)) turns = 5;",
     "if (move == MOVE_ID_ROLLOUT || move == MOVE_ID_ICE_BALL) turns = 5;"),
    ("lock-of-four", ME, "&& (move == MOVE_ID_ROLLOUT || move == MOVE_ID_ICE_BALL)) turns = 5;", "&& (move == MOVE_ID_ROLLOUT || move == MOVE_ID_ICE_BALL)) turns = 4;"),
    ("lock-of-six", ME, "&& (move == MOVE_ID_ROLLOUT || move == MOVE_ID_ICE_BALL)) turns = 5;", "&& (move == MOVE_ID_ROLLOUT || move == MOVE_ID_ICE_BALL)) turns = 6;"),
    ("lock-only-rollout", ME, "(move == MOVE_ID_ROLLOUT || move == MOVE_ID_ICE_BALL)) turns = 5;", "(move == MOVE_ID_ROLLOUT)) turns = 5;"),
    ("lock-while-asleep", ME, "|| user->status == STATUS_EFFECT_SLEEP) return;", ") return;"),
    ("lock-wrong-source", ME, "pr_add_tag(bt, e, user, BATTLER_TAG_TYPE_FRENZY, turns, move, (int64_t)user->id);", "pr_add_tag(bt, e, user, BATTLER_TAG_TYPE_FRENZY, turns, MOVE_ID_TACKLE, (int64_t)user->id);"),
    ("rollout-confuses", BT, "t->source_move != MOVE_ID_ROLLOUT && ", ""),
    ("ice-ball-confuses", BT, "t->source_move != MOVE_ID_ICE_BALL && ", ""),
    ("nothing-confuses", BT, "if (t->turn_count <= 0 && t->source_move != MOVE_ID_ROLLOUT", "if (t->turn_count <= 0 && 0 && t->source_move != MOVE_ID_ROLLOUT"),
    ("curl-still-a-step", CM, "    if (rolling) n_combo = 0;\n", ""),
    ("rolling-without-the-flag", CM, "const bool rolling = (bt->deviations & PR_DEV_ROLLOUT) && (m == MOVE_ID_ROLLOUT || m == MOVE_ID_ICE_BALL);",
     "const bool rolling = (m == MOVE_ID_ROLLOUT || m == MOVE_ID_ICE_BALL);"),
    ("rolling-only-rollout", CM, "(m == MOVE_ID_ROLLOUT || m == MOVE_ID_ICE_BALL);", "(m == MOVE_ID_ROLLOUT);"),
    ("curl-not-doubled", CM, "return js_pow(2, count) * (rolling && pr_history_used_move(u, MOVE_ID_DEFENSE_CURL) ? 2 : 1);", "return js_pow(2, count);"),
    ("curl-quadrupled", CM, "(rolling && pr_history_used_move(u, MOVE_ID_DEFENSE_CURL) ? 2 : 1);", "(rolling && pr_history_used_move(u, MOVE_ID_DEFENSE_CURL) ? 4 : 1);"),
    ("curl-is-another-move", CM, "pr_history_used_move(u, MOVE_ID_DEFENSE_CURL)", "pr_history_used_move(u, MOVE_ID_HARDEN)"),
    ("curl-doubles-without-the-flag", CM, "(rolling && pr_history_used_move(u, MOVE_ID_DEFENSE_CURL) ? 2 : 1);", "(pr_history_used_move(u, MOVE_ID_DEFENSE_CURL) ? 2 : 1);"),
    ("label-kept", TX, "case MOVE_ID_ROLLOUT: case MOVE_ID_ICE_BALL: return (pr_text_deviations & PR_DEV_ROLLOUT) != 0;", "case MOVE_ID_ROLLOUT: case MOVE_ID_ICE_BALL: return false;"),
    ("label-always-dropped", TX, "case MOVE_ID_ROLLOUT: case MOVE_ID_ICE_BALL: return (pr_text_deviations & PR_DEV_ROLLOUT) != 0;", "case MOVE_ID_ROLLOUT: case MOVE_ID_ICE_BALL: return true;"),
    ("label-only-rollout", TX, "case MOVE_ID_ROLLOUT: case MOVE_ID_ICE_BALL: return (pr_text_deviations & PR_DEV_ROLLOUT) != 0;", "case MOVE_ID_ROLLOUT: return (pr_text_deviations & PR_DEV_ROLLOUT) != 0;"),
    ("label-on-another-bit", TX, "case MOVE_ID_ROLLOUT: case MOVE_ID_ICE_BALL: return (pr_text_deviations & PR_DEV_ROLLOUT) != 0;",
     "case MOVE_ID_ROLLOUT: case MOVE_ID_ICE_BALL: return (pr_text_deviations & (PR_DEV_ROLLOUT | PR_DEV_CONVERSION_2)) != 0;"),
    ("real-runs-without-the-flag", GB, "| PR_DEV_ROLLOUT", ""),
    ("text-not-told-of-the-flag", GB, "    pr_text_deviations = bt->deviations;\n", ""),
]

test = root / "tests/rollout_host_test.c"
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

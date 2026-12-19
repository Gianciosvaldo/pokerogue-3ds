"""Planted faults for game-core's Uproar test: each one is a small change to a battle-core or game-core source file, built and
linked ahead of the libraries, and tests/uproar_host_test.c must fail on every one (any non-zero exit: a failed check or a
crash), while the unchanged code passes it.
Usage: python3 game-core/tools/uproar-guards.py [OUT_DIR]   (from the repository root, after `make -C game-core build/libgc.a`)."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent.parent          # game-core/
repo = root.parent
out = Path(sys.argv[1] if len(sys.argv) > 1 else root / "build" / "uproar-guards").resolve()
out.mkdir(parents=True, exist_ok=True)
libs = [root / "build/libgc.a", root / "build/reward-core/libreward.a", root / "build/ai-core/libai.a", root / "build/run-core/librun.a",
        root / "build/run-core/battle-core/libprcore.a"]
flags = ["-I" + str(root / p) for p in ("include", "../run-core/include", "../ai-core/include", "../reward-core/include", "../reward-core/gen/out",
                                      "../battle-core/include", "../battle-core/gen/out")]
flags += ["-O2", "-g", "-std=c99", "-Wall", "-Wextra", "-Wno-unused-parameter", "-ffp-contract=off"]

ME = "battle-core/src/move_effects.c"
PH = "battle-core/src/phases.c"
BT = "battle-core/src/battler_tags.c"
TX = "battle-core/src/text.c"
GB = "game-core/src/gc_battle.c"

LOCK = "if ((bt->deviations & PR_DEV_UPROAR) && move == MOVE_ID_UPROAR) turns = 3;"
TAIL = "if (p->acted && last && last->move == MOVE_ID_UPROAR && last->result == MOVE_RESULT_SUCCESS) return true;"
WAKE_LOOP = "for (int b = 0; b < 4; b++) {\n        pr_pokemon *p = bt->field[b];\n        if (p && p->hp > 0 && p->status == STATUS_EFFECT_SLEEP)"
LABEL = "case MOVE_ID_UPROAR: return (pr_text_deviations & PR_DEV_UPROAR) != 0;"

# (name, file from the repository root, original, replacement); each original must occur exactly once
faults = [
    ("lock-without-the-flag", ME, LOCK, "if (move == MOVE_ID_UPROAR) turns = 3;"),
    ("lock-never", ME, LOCK, ""),
    ("lock-of-two", ME, LOCK, LOCK.replace("turns = 3", "turns = 2")),
    ("lock-of-four", ME, LOCK, LOCK.replace("turns = 3", "turns = 4")),
    ("lock-of-another-move", ME, "&& move == MOVE_ID_UPROAR) turns = 3;", "&& move == MOVE_ID_OUTRAGE) turns = 3;"),
    ("uproar-confuses", BT, " && t->source_move != MOVE_ID_UPROAR) {", ") {"),
    ("wake-never-called", PH, "pr_uproar_wake(bt, e);   /* onTryHit, before the hit checks */", "(void)0;"),
    ("wake-without-the-flag", PH, "if (nt > 0 && move == MOVE_ID_UPROAR && (bt->deviations & PR_DEV_UPROAR))", "if (nt > 0 && move == MOVE_ID_UPROAR)"),
    ("wake-on-any-move", PH, "if (nt > 0 && move == MOVE_ID_UPROAR && (bt->deviations & PR_DEV_UPROAR))", "if (nt > 0 && (bt->deviations & PR_DEV_UPROAR))"),
    ("wake-skips-the-foes", PH, WAKE_LOOP, WAKE_LOOP.replace("b < 4; b++", "b < 2; b++")),
    ("wake-skips-the-user-side", PH, WAKE_LOOP, WAKE_LOOP.replace("int b = 0; b < 4; b++", "int b = 2; b < 4; b++")),
    ("wake-skips-the-second-slots", PH, WAKE_LOOP, WAKE_LOOP.replace("b < 4; b++", "b < 4; b += 2")),
    ("wake-the-fainted", PH, "if (p && p->hp > 0 && p->status == STATUS_EFFECT_SLEEP) cure_status", "if (p && p->status == STATUS_EFFECT_SLEEP) cure_status"),
    ("wake-any-status", PH, "if (p && p->hp > 0 && p->status == STATUS_EFFECT_SLEEP) cure_status(bt, e, p, STATUS_EFFECT_SLEEP, NULL);",
     "if (p && p->hp > 0 && p->status != STATUS_EFFECT_NONE) cure_status(bt, e, p, p->status, NULL);"),
    ("sleep-never-blocked", PH, "if (effect == STATUS_EFFECT_SLEEP && pr_uproar_active(bt)) return false;", ""),
    ("every-status-blocked", PH, "if (effect == STATUS_EFFECT_SLEEP && pr_uproar_active(bt)) return false;", "if (pr_uproar_active(bt)) return false;"),
    ("uproar-without-the-flag", ME, "if (!(bt->deviations & PR_DEV_UPROAR)) return false;\n    for (int b = 0; b < 4; b++) {", "for (int b = 0; b < 4; b++) {"),
    ("any-lock-is-an-uproar", ME, "if (t && t->source_move == MOVE_ID_UPROAR) return true;", "if (t) return true;"),
    ("only-the-first-slot-counts", ME, "for (int b = 0; b < 4; b++) {\n        pr_pokemon *p = bt->field[b];\n        if (!p || p->hp <= 0) continue;\n        const pr_battler_tag *t",
     "for (int b = 0; b < 1; b++) {\n        pr_pokemon *p = bt->field[b];\n        if (!p || p->hp <= 0) continue;\n        const pr_battler_tag *t"),
    ("fainted-user-still-counts", ME, "if (!p || p->hp <= 0) continue;\n        const pr_battler_tag *t = pr_get_battler_tag(p, BATTLER_TAG_TYPE_FRENZY);\n        if (t && t->source_move == MOVE_ID_UPROAR)",
     "if (!p) continue;\n        const pr_battler_tag *t = pr_get_battler_tag(p, BATTLER_TAG_TYPE_FRENZY);\n        if (t && t->source_move == MOVE_ID_UPROAR)"),
    ("no-tail-after-the-third-use", ME, TAIL, ""),
    ("tail-from-last-turn", ME, TAIL, TAIL.replace("p->acted && ", "")),
    ("tail-after-a-miss", ME, TAIL, TAIL.replace(" && last->result == MOVE_RESULT_SUCCESS", "")),
    ("tail-of-any-move", ME, TAIL, TAIL.replace("last->move == MOVE_ID_UPROAR", "last->move != MOVE_ID_NONE")),
    ("label-kept", TX, LABEL, "case MOVE_ID_UPROAR: return false;"),
    ("label-always-dropped", TX, LABEL, "case MOVE_ID_UPROAR: return true;"),
    ("label-on-another-bit", TX, LABEL, "case MOVE_ID_UPROAR: return (pr_text_deviations & (PR_DEV_UPROAR | PR_DEV_ROLLOUT)) != 0;"),
    ("real-runs-without-the-flag", GB, "| PR_DEV_UPROAR", ""),
    ("text-not-told-of-the-flag", GB, "    pr_text_deviations = bt->deviations;\n", ""),
]

test = root / "tests/uproar_host_test.c"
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

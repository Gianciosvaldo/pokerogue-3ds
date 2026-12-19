"""Planted faults for game-core's Sky Drop test: each one is a small change to a battle-core or game-core source file, built and
linked ahead of the libraries, and tests/sky-drop_host_test.c must fail on every one (any non-zero exit: a failed check or a
crash), while the unchanged code passes it.
Usage: python3 game-core/tools/sky-drop-guards.py [OUT_DIR]   (from the repository root, after `make -C game-core build/libgc.a`)."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent.parent          # game-core/
repo = root.parent
out = Path(sys.argv[1] if len(sys.argv) > 1 else root / "build" / "sky-drop-guards").resolve()
out.mkdir(parents=True, exist_ok=True)
libs = [root / "build/libgc.a", root / "build/reward-core/libreward.a", root / "build/ai-core/libai.a", root / "build/run-core/librun.a",
        root / "build/run-core/battle-core/libprcore.a"]
flags = ["-I" + str(root / p) for p in ("include", "../run-core/include", "../ai-core/include", "../reward-core/include", "../reward-core/gen/out",
                                      "../battle-core/include", "../battle-core/gen/out")]
flags += ["-O2", "-g", "-std=c99", "-Wall", "-Wextra", "-Wno-unused-parameter", "-ffp-contract=off"]

PH = "battle-core/src/phases.c"
CM = "battle-core/src/commands.c"
AI = "ai-core/src/ai.c"
EV = "battle-core/src/events.c"
TX = "battle-core/src/text.c"
GB = "game-core/src/gc_battle.c"

LIFT = "if (charging && (bt->deviations & PR_DEV_SKY_DROP) && m->move.id == MOVE_ID_SKY_DROP && nt && !sky_drop_can_lift(bt, user, targets[0])) {"
WINDOW = "&& bt->turn <= c->sky_drop_turn + 1) return c;"
SEMI = "int semi_type = semi ? semi->type : carrier && carrier != user ? BATTLER_TAG_TYPE_FLYING : -1;"
IMMUNE = "if (move == MOVE_ID_SKY_DROP && carrier == user && pr_is_of_type(target, POKEMON_TYPE_FLYING)) return HIT_CHECK_RESULT_NO_EFFECT;"
TAKEOFF = "if ((bt->deviations & PR_DEV_SKY_DROP) && move == MOVE_ID_SKY_DROP) {            /* the target is taken into the sky with the user */"
CLEAR = "if (p && p->sky_drop && !pr_get_battler_tag(p, BATTLER_TAG_TYPE_CHARGING)) p->sky_drop = false;"
LABEL = "case MOVE_ID_SKY_DROP: return (pr_text_deviations & PR_DEV_SKY_DROP) != 0;"
TRAP = "|| pr_sky_drop_carrier(bt, p) != NULL;"
VIS = " && !pr_sky_drop_carrier(bt, p);   /* (PR_DEV_SKY_DROP: held in the air) */"

# (name, file from the repository root, original, replacement); each original must occur exactly once
faults = [
    ("lift-never-checked", PH, LIFT, LIFT.replace("&& nt && !sky_drop_can_lift(bt, user, targets[0])", "&& 0")),
    ("lift-check-without-the-flag", PH, LIFT, LIFT.replace("(bt->deviations & PR_DEV_SKY_DROP) && ", "")),
    ("lift-check-on-any-move", PH, LIFT, LIFT.replace("m->move.id == MOVE_ID_SKY_DROP && ", "")),
    ("lift-check-on-the-drop-turn", PH, LIFT, LIFT.replace("if (charging && ", "if (")),
    ("lift-an-ally", PH, "if (target->is_player == user->is_player) return false;", ""),
    ("lift-the-heavy", PH, "if (pr_get_weight(bt, target) >= 200.0) return false;", ""),
    ("weight-limit-100-kg", PH, "pr_get_weight(bt, target) >= 200.0", "pr_get_weight(bt, target) >= 100.0"),
    ("weight-limit-300-kg", PH, "pr_get_weight(bt, target) >= 200.0", "pr_get_weight(bt, target) >= 300.0"),
    ("lift-a-protected-foe", PH, " || pr_find_battler_tag_class(target, PR_TAGCLASS_PROTECTED)) return false;", ") return false;"),
    ("takeoff-never", PH, "        user->sky_drop = true;\n", ""),
    ("takeoff-without-the-flag", PH, TAKEOFF, TAKEOFF.replace("(bt->deviations & PR_DEV_SKY_DROP) && ", "")),
    ("takeoff-of-nobody", PH, "user->sky_drop_target = target->id;", "user->sky_drop_target = user->id;"),
    ("takeoff-turn-forgotten", PH, "user->sky_drop_turn = bt->turn;", "user->sky_drop_turn = 0;"),
    ("held-for-the-lift-turn-only", PH, WINDOW, WINDOW.replace("sky_drop_turn + 1", "sky_drop_turn")),
    ("held-foe-keeps-its-move", PH, "    if (pr_sky_drop_carrier(bt, user)) { move_cancel(m); return true; }\n", ""),
    ("every-move-cancelled", PH, "    if (pr_sky_drop_carrier(bt, user)) { move_cancel(m); return true; }", "    if (user->is_player || !user->is_player) { move_cancel(m); return true; }"),
    ("held-foe-hit-by-anyone", PH, SEMI, "int semi_type = semi ? semi->type : -1;"),
    ("held-for-everyone-but-nobody", PH, "&& carrier != user ?", "&& carrier == user ?"),
    ("carrier-cannot-hit-its-own", PH, SEMI, SEMI.replace("carrier != user", "1")),
    ("held-foe-is-underground", PH, SEMI, SEMI.replace("? BATTLER_TAG_TYPE_FLYING :", "? BATTLER_TAG_TYPE_UNDERGROUND :")),
    ("flying-types-hit", PH, IMMUNE, ""),
    ("flying-immunity-without-the-lift", PH, IMMUNE, IMMUNE.replace("carrier == user && ", "")),
    ("flying-immunity-for-the-wrong-type", PH, IMMUNE, IMMUNE.replace("POKEMON_TYPE_FLYING", "POKEMON_TYPE_BUG")),
    ("drop-never-ends-the-carry", PH, CLEAR, ""),
    ("every-move-end-ends-the-carry", PH, CLEAR, CLEAR.replace(" && !pr_get_battler_tag(p, BATTLER_TAG_TYPE_CHARGING)", "")),
    ("stopped-carrier-keeps-holding", PH, "    m->pokemon->sky_drop = false;                              /* PR_DEV_SKY_DROP: a carrier that cannot move lets go */\n", ""),
    ("held-foe-can-switch", CM, TRAP, ";"),
    ("held-foe-is-not-trapped-for-the-ai", AI, TRAP, ";"),
    ("held-foe-stays-in-sight", EV, VIS, ";"),
    ("label-kept", TX, LABEL, "case MOVE_ID_SKY_DROP: return false;"),
    ("label-always-dropped", TX, LABEL, "case MOVE_ID_SKY_DROP: return true;"),
    ("label-on-another-bit", TX, LABEL, "case MOVE_ID_SKY_DROP: return (pr_text_deviations & (PR_DEV_SKY_DROP | PR_DEV_PURSUIT)) != 0;"),
    ("real-runs-without-the-flag", GB, "| PR_DEV_SKY_DROP", ""),
    ("text-not-told-of-the-flag", GB, "    pr_text_deviations = bt->deviations;\n", ""),
]

test = root / "tests/sky_drop_host_test.c"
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

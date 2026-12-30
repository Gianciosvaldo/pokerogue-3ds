"""Planted faults for game-core's fused-Pokemon summon sparkle test (tests/fusion_sparkle_host_test.c): each one is a small change to a battle-core
or game-core source file, built and linked ahead of the libraries, and the test must fail on every one (any non-zero exit: a failed check or a
crash), while the unchanged code passes. The faults are the ways the sparkle can go missing (or appear where it should not) again: the helper
counting only the base flag, the fusion flag counted without a fusion half, the base flag dropped, each of the three queue sites reading the base
flag alone, and each side's mirror of the fusion half's shine left out or taken from the wrong flag.
Usage: python3 game-core/tools/fusion-sparkle-guards.py [OUT_DIR]   (from the repository root, after `make -C game-core build/libgc.a`)."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent.parent          # game-core/
repo = root.parent
out = Path(sys.argv[1] if len(sys.argv) > 1 else root / "build" / "fusion-sparkle-guards").resolve()
out.mkdir(parents=True, exist_ok=True)
libs = [root / "build/libgc.a", root / "build/reward-core/libreward.a", root / "build/ai-core/libai.a", root / "build/run-core/librun.a",
        root / "build/run-core/battle-core/libprcore.a"]
flags = ["-I" + str(root / p) for p in ("include", "../run-core/include", "../ai-core/include", "../reward-core/include", "../reward-core/gen/out",
                                      "../battle-core/include", "../battle-core/gen/out")]
flags += ["-O2", "-g", "-std=c99", "-Wall", "-Wextra", "-Wno-unused-parameter", "-ffp-contract=off"]

PK = "battle-core/src/pokemon.c"
EN = "battle-core/src/engine.c"
SW = "battle-core/src/switching.c"
GB = "game-core/src/gc_battle.c"
HELPER = "return p->shiny || (p->fusion_species && p->fusion_shiny_seen);"

# (name, file from the repository root, original, replacement); each original must occur exactly once
faults = [
    ("helper-counts-the-base-only", PK, HELPER, "return p->shiny;"),
    ("helper-counts-the-fusion-flag-without-a-fusion", PK, HELPER, "return p->shiny || p->fusion_shiny_seen;"),
    ("helper-drops-the-base", PK, HELPER, "return p->fusion_species && p->fusion_shiny_seen;"),
    ("helper-needs-both-halves", PK, HELPER, "return p->shiny && (!p->fusion_species || p->fusion_shiny_seen);"),
    ("enemy-start-reads-the-base-only", EN, "if(pr_is_shiny(bt->party[1][k]))pr_unshift_new", "if(bt->party[1][k]->shiny)pr_unshift_new"),
    ("switch-in-reads-the-base-only", SW, "if (pr_is_shiny(in)) pr_unshift_new(bt, e, PH_SHINY_SPARKLE, b);",
     "if (in->shiny) pr_unshift_new(bt, e, PH_SHINY_SPARKLE, b);"),
    ("player-start-reads-the-base-only", SW, "if (pr_is_shiny(p)) pr_unshift_new(bt, e, PH_SHINY_SPARKLE, b);",
     "if (p->shiny) pr_unshift_new(bt, e, PH_SHINY_SPARKLE, b);"),
    ("player-mirror-left-out", GB, "        m->b.fusion_shiny_seen = m->fusion_shiny;", "        (void)m;"),
    ("player-mirror-from-the-base-flag", GB, "m->b.fusion_shiny_seen = m->fusion_shiny;", "m->b.fusion_shiny_seen = m->b.shiny;"),
    ("enemy-mirror-left-out", GB, "        run->enemy[i].b.fusion_shiny_seen = run->enemy[i].fusion_shiny;", "        (void)i;"),
    ("enemy-mirror-from-the-base-flag", GB, "run->enemy[i].b.fusion_shiny_seen = run->enemy[i].fusion_shiny;",
     "run->enemy[i].b.fusion_shiny_seen = run->enemy[i].b.shiny;"),
]

test = root / "tests/fusion_sparkle_host_test.c"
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
    mutant = out / f"mutant-{name}{Path(file).suffix}"
    mutant.write_text(source.replace(a, b, 1))
    exe = out / f"mutant-{name}"
    obj = out / f"mutant-{name}.o"
    # the mutant keeps its own directory's local headers reachable; its object is linked ahead of the libraries, so their copy of the file is not pulled in
    subprocess.run(["cc", *flags, "-w", "-I" + str(repo / Path(file).parent), "-I" + str(root / "src"), "-c", str(mutant), "-o", str(obj)], check=True)
    subprocess.run(["cc", *flags, str(test), str(obj), *map(str, libs), "-lm", "-o", str(exe)], check=True)
    r = subprocess.run([str(exe)], capture_output=True, text=True, errors="replace")
    caught = r.returncode != 0
    print(("caught " if caught else "MISSED ") + name + (f"  (exit {r.returncode})" if caught else ""))
    if not caught:
        missed.append(name)
if missed:
    sys.exit("planted faults not caught: " + ", ".join(missed))
print(f"all {len(faults)} planted faults caught")

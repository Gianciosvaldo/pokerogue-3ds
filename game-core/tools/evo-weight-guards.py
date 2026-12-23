"""Planted faults for the evolution item weights (upstream 1.12.3.0: EVOLUTION_ITEM clamp(ceil(wave / 10 - 1) * 2, 0, 10), maxWeight 10;
RARE_EVOLUTION_ITEM clamp(ceil(wave / 10 - 1) * 4, 0, 40), maxWeight 40) in reward-core/src/pools.c and reward-core/gen/out/reward_data.c: each one is a
one-line change, built and linked ahead of the library; tests/evo_weight_host_test.c must fail on every one, while the unchanged code passes it.
Usage: python3 game-core/tools/evo-weight-guards.py [OUT_DIR]   (from the repository root, after `make -C game-core build/libgc.a`)."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent.parent
out = Path(sys.argv[1] if len(sys.argv) > 1 else root / "build" / "evo-weight-guards").resolve()
out.mkdir(parents=True, exist_ok=True)
libs = [root / "build/libgc.a", root / "build/reward-core/libreward.a", root / "build/ai-core/libai.a", root / "build/run-core/librun.a",
        root / "build/run-core/battle-core/libprcore.a"]
flags = ["-I" + str(root / p) for p in ("include", "../run-core/include", "../ai-core/include", "../reward-core/include", "../reward-core/gen/out",
                                      "../battle-core/include", "../battle-core/gen/out")]
flags += ["-O2", "-g", "-std=c99", "-Wall", "-Wextra", "-Wno-unused-parameter", "-ffp-contract=off"]
test = root / "tests/evo_weight_host_test.c"
pools = root.parent / "reward-core/src/pools.c"
data = root.parent / "reward-core/gen/out/reward_data.c"

# (name, file, original, replacement)
faults = [
    ("pin-evolution-formula", pools, "case PR_ITEM_EVOLUTION_ITEM: return evo_weight(wave, 2, 10);",
     "case PR_ITEM_EVOLUTION_ITEM: return imin(ceil_div(wave, 15), 8);"),
    ("pin-rare-evolution-formula", pools, "case PR_ITEM_RARE_EVOLUTION_ITEM: return evo_weight(wave, 4, 40);",
     "case PR_ITEM_RARE_EVOLUTION_ITEM: return imin(ceil_div(wave, 15) * 4, 32);"),
    ("evolution-cap-8", pools, "return evo_weight(wave, 2, 10);", "return evo_weight(wave, 2, 8);"),
    ("rare-evolution-cap-32", pools, "return evo_weight(wave, 4, 40);", "return evo_weight(wave, 4, 32);"),
    ("rare-evolution-times-2", pools, "return evo_weight(wave, 4, 40);", "return evo_weight(wave, 2, 40);"),
    ("no-offset-of-10", pools, "ceil_div(imax(wave - 10, 0), 10)", "ceil_div(wave, 10)"),
    ("offset-of-11", pools, "ceil_div(imax(wave - 10, 0), 10)", "ceil_div(imax(wave - 11, 0), 10)"),
    ("step-of-15", pools, "ceil_div(imax(wave - 10, 0), 10)", "ceil_div(imax(wave - 10, 0), 15)"),
    ("data-evolution-max-weight-8", data, "{7, -1, 10}", "{7, -1, 8}"),
    ("data-rare-evolution-max-weight-32", data, "{8, -1, 40}", "{8, -1, 32}"),
]

exe = out / "baseline-evo_weight_host_test"
subprocess.run(["cc", *flags, str(test), *map(str, libs), "-lm", "-o", str(exe)], check=True)
base = subprocess.run([str(exe)], capture_output=True, text=True, errors="replace")
if base.returncode != 0:
    sys.exit("the unchanged code fails its own test:\n" + base.stderr)
print("baseline:", base.stdout.strip().splitlines()[-1])

missed = []
for name, path, a, b in faults:
    source = path.read_text()
    if source.count(a) != 1:
        sys.exit(f"{name}: the original text is not in {path.name} exactly once")
    mutant = out / f"mutant-{name}.c"
    mutant.write_text(source.replace(a, b, 1))
    obj = out / f"mutant-{name}.o"
    subprocess.run(["cc", *flags, "-w", "-I" + str(path.parent), "-c", str(mutant), "-o", str(obj)], check=True)
    exe = out / f"mutant-{name}"
    subprocess.run(["cc", *flags, str(test), str(obj), *map(str, libs), "-lm", "-o", str(exe)], check=True)
    try:
        r = subprocess.run([str(exe)], capture_output=True, text=True, errors="replace", timeout=120)
        caught = r.returncode != 0
    except subprocess.TimeoutExpired:
        caught = True
    print(("caught " if caught else "MISSED ") + name)
    if not caught:
        missed.append(name)
if missed:
    sys.exit("planted faults not caught: " + ", ".join(missed))
print(f"all {len(faults)} planted faults caught")

"""Planted faults for the money items' (Nugget, Big Nugget, Relic Gold) party check in reward-core/src/money_item.c: each one is a one-line change,
built and linked ahead of the library; tests/money_host_test.c (every species row, as species and as fusion partner, and ids no row has) must fail on
every one, while the unchanged code passes it.
Usage: python3 game-core/tools/money-species-guards.py [OUT_DIR]   (from the repository root, after `make -C game-core build/libgc.a`)."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent.parent
out = Path(sys.argv[1] if len(sys.argv) > 1 else root / "build" / "money-species-guards").resolve()
out.mkdir(parents=True, exist_ok=True)
libs = [root / "build/libgc.a", root / "build/reward-core/libreward.a", root / "build/ai-core/libai.a", root / "build/run-core/librun.a",
        root / "build/run-core/battle-core/libprcore.a"]
flags = ["-I" + str(root / p) for p in ("include", "../run-core/include", "../ai-core/include", "../reward-core/include", "../reward-core/gen/out",
                                      "../battle-core/include", "../battle-core/gen/out")]
flags += ["-O2", "-g", "-std=c99", "-Wall", "-Wextra", "-Wno-unused-parameter", "-ffp-contract=off"]
test = root / "tests/money_host_test.c"
source_path = root.parent / "reward-core/src/money_item.c"

# (name, original, replacement)
faults = [
    ("species-by-table-index",
     "if (!species_row(p->species) || !species_row(p->species)->nforms",
     "if (!p->species || p->species >= PR_SPECIES_COUNT || !pr_species_table[p->species].nforms"),
    ("fusion-by-table-index",
     "(p->fusion_species > 0 && (!species_row(p->fusion_species) || !species_row(p->fusion_species)->nforms))",
     "(p->fusion_species >= PR_SPECIES_COUNT || (p->fusion_species > 0 && !pr_species_table[p->fusion_species].nforms))"),
    ("any-species-id-admitted", "if (!species_row(p->species) || !species_row(p->species)->nforms", "if (0 && !species_row(p->species)"),
    ("any-fusion-id-admitted",
     "(p->fusion_species > 0 && (!species_row(p->fusion_species) || !species_row(p->fusion_species)->nforms))", "0"),
]

exe = out / "baseline-money_host_test"
subprocess.run(["cc", *flags, str(test), *map(str, libs), "-lm", "-o", str(exe)], check=True)
base = subprocess.run([str(exe)], capture_output=True, text=True, errors="replace")
if base.returncode != 0:
    sys.exit("the unchanged code fails its own test:\n" + base.stderr)
print("baseline:", base.stdout.strip().splitlines()[-1])

missed = []
source = source_path.read_text()
for name, a, b in faults:
    if source.count(a) != 1:
        sys.exit(f"{name}: the original text is not in reward-core/src/money_item.c exactly once")
    mutant = out / f"mutant-{name}.c"
    mutant.write_text(source.replace(a, b, 1))
    obj = out / f"mutant-{name}.o"
    subprocess.run(["cc", *flags, "-w", "-I" + str(source_path.parent), "-c", str(mutant), "-o", str(obj)], check=True)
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

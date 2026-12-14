"""Planted faults for game-core's move edit test: each one is a one-line change to a source file, built and linked ahead of the library, and
tests/move_edit_host_test.c must fail on every one (exit 1 with a 'move edit FAIL' line), while the unchanged code passes it.
Usage: python3 game-core/tools/move-edit-guards.py [OUT_DIR]   (from the repository root, after `make -C game-core build/libgc.a`)."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent.parent
out = Path(sys.argv[1] if len(sys.argv) > 1 else root / "build" / "move-edit-guards").resolve()
out.mkdir(parents=True, exist_ok=True)
libs = [root / "build/libgc.a", root / "build/reward-core/libreward.a", root / "build/ai-core/libai.a", root / "build/run-core/librun.a",
        root / "build/run-core/battle-core/libprcore.a"]
flags = ["-I" + str(root / p) for p in ("include", "../run-core/include", "../ai-core/include", "../reward-core/include", "../reward-core/gen/out",
                                      "../battle-core/include", "../battle-core/gen/out")]
flags += ["-O2", "-g", "-std=c99", "-Wall", "-Wextra", "-Wno-unused-parameter", "-ffp-contract=off"]

# (name, file, original, replacement)
faults = [
    ("swap-bad-party-slot", "gc_mon.c", "if (!run || idx < 0 || idx >= run->n_party || idx >= 6) return false;\n    pr_pokemon *p = &run->party[idx].b;\n    if (a < 0", "if (!run || idx < 0 || idx >= 6) return false;\n    pr_pokemon *p = &run->party[idx].b;\n    if (a < 0"),
    ("swap-moves-only", "gc_mon.c", "const uint8_t used = p->pp_used[a]; p->pp_used[a] = p->pp_used[b]; p->pp_used[b] = used;", ""),
    ("swap-keeps-pp-ups", "gc_mon.c", "const int8_t up = p->pp_up[a]; p->pp_up[a] = p->pp_up[b]; p->pp_up[b] = up;", ""),
    ("swap-keeps-pp-caps", "gc_mon.c", "const int16_t mx = p->max_pp_override[a]; p->max_pp_override[a] = p->max_pp_override[b]; p->max_pp_override[b] = mx;", ""),
    ("swap-takes-same-slot", "gc_mon.c", "a >= p->n_moves || b >= p->n_moves || a == b) return false;", "a >= p->n_moves || b >= p->n_moves) return false;"),
    ("swap-takes-empty-slot", "gc_mon.c", "a >= p->n_moves || b >= p->n_moves || a == b) return false;", "a >= 4 || b >= 4 || a == b) return false;"),
    ("swap-takes-negative", "gc_mon.c", "if (a < 0 || b < 0 || a >= p->n_moves", "if (a >= p->n_moves"),
    ("forget-last-move-allowed", "gc_mon.c", "if (p->n_moves <= 1 || move < 0", "if (p->n_moves <= 0 || move < 0"),
    ("forget-bad-party-slot", "gc_mon.c", "if (!run || idx < 0 || idx >= run->n_party || idx >= 6) return false;\n    pr_pokemon *p = &run->party[idx].b;\n    if (p->n_moves <= 1", "if (!run || idx < 0 || idx >= 6) return false;\n    pr_pokemon *p = &run->party[idx].b;\n    if (p->n_moves <= 1"),
    ("forget-negative-move", "gc_mon.c", "if (p->n_moves <= 1 || move < 0 || move >= p->n_moves) return false;", "if (p->n_moves <= 1 || move >= p->n_moves) return false;"),
    ("forget-past-the-end", "gc_mon.c", "if (p->n_moves <= 1 || move < 0 || move >= p->n_moves) return false;", "if (p->n_moves <= 1 || move < 0 || move > p->n_moves) return false;"),
    ("forget-no-shift", "gc_mon.c", "p->moves[i] = p->moves[i + 1];", ""),
    ("forget-pp-used-stays", "gc_mon.c", "p->pp_used[i] = p->pp_used[i + 1];", ""),
    ("forget-pp-up-stays", "gc_mon.c", "p->pp_up[i] = p->pp_up[i + 1];", ""),
    ("forget-pp-cap-stays", "gc_mon.c", "p->max_pp_override[i] = p->max_pp_override[i + 1];", ""),
    ("forget-last-move-stays", "gc_mon.c", "p->moves[last] = 0;", ""),
    ("forget-last-pp-used-stays", "gc_mon.c", "p->pp_used[last] = 0;", ""),
    ("forget-last-pp-up-stays", "gc_mon.c", "p->pp_up[last] = 0;", ""),
    ("forget-last-cap-zero", "gc_mon.c", "p->max_pp_override[last] = -1;", "p->max_pp_override[last] = 0;"),
    ("forget-count-stays", "gc_mon.c", "    p->n_moves--;\n    return true;", "    return true;"),
    ("forget-shifts-too-far", "gc_mon.c", "for (int i = move; i + 1 < p->n_moves; i++) {", "for (int i = move; i + 2 < p->n_moves; i++) {"),
    ("forget-shifts-from-the-start", "gc_mon.c", "for (int i = move; i + 1 < p->n_moves; i++) {", "for (int i = 0; i + 1 < p->n_moves; i++) {"),
]

test = root / "tests/move_edit_host_test.c"
exe = out / "baseline"
cc = ["cc", *flags, str(test), *map(str, libs), "-lm", "-o", str(exe)]
subprocess.run(cc, check=True)
base = subprocess.run([str(exe)], capture_output=True, text=True, errors="replace")
if base.returncode != 0:
    sys.exit("the unchanged code fails its own test:\n" + base.stderr)
print("baseline:", base.stdout.strip())

missed = []
for name, file, a, b in faults:
    source = (root / "src" / file).read_text()
    if source.count(a) != 1:
        sys.exit(f"{name}: the original text is not in src/{file} exactly once")
    mutant = out / f"mutant-{name}.c"
    mutant.write_text(source.replace(a, b, 1))
    obj = out / f"mutant-{name}.o"
    # `#include "internal.h"` and the other local headers are found through -Isrc; the mutant's object is linked ahead of the library, so the
    # library's copy of the same file is not pulled in
    subprocess.run(["cc", *flags, "-w", "-I" + str(root / "src"), "-c", str(mutant), "-o", str(obj)], check=True)
    exe = out / f"mutant-{name}"
    subprocess.run(["cc", *flags, str(test), str(obj), *map(str, libs), "-lm", "-o", str(exe)], check=True)
    r = subprocess.run([str(exe)], capture_output=True, text=True, errors="replace")
    caught = r.returncode != 0 and "move edit FAIL" in r.stderr
    print(("caught " if caught else "MISSED ") + name + ("" if caught else f"  (exit {r.returncode})"))
    if not caught:
        missed.append(name)
if missed:
    sys.exit("planted faults not caught: " + ", ".join(missed))
print(f"all {len(faults)} planted faults caught")

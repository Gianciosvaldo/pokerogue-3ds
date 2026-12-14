"""Planted faults for game-core's party swap test: each one is a one-line change to a source file, built and linked ahead of the library, and
tests/party_swap_host_test.c must fail on every one (exit 1 with a 'party swap FAIL' line), while the unchanged code passes it.
Usage: python3 game-core/tools/party-swap-guards.py [OUT_DIR]   (from the repository root, after `make -C game-core build/libgc.a`)."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent.parent
out = Path(sys.argv[1] if len(sys.argv) > 1 else root / "build" / "party-swap-guards").resolve()
out.mkdir(parents=True, exist_ok=True)
libs = [root / "build/libgc.a", root / "build/reward-core/libreward.a", root / "build/ai-core/libai.a", root / "build/run-core/librun.a",
        root / "build/run-core/battle-core/libprcore.a"]
flags = ["-I" + str(root / p) for p in ("include", "../run-core/include", "../ai-core/include", "../reward-core/include", "../reward-core/gen/out",
                                      "../battle-core/include", "../battle-core/gen/out")]
flags += ["-O2", "-g", "-std=c99", "-Wall", "-Wextra", "-Wno-unused-parameter", "-ffp-contract=off"]

# (name, file, original, replacement)
faults = [
    ("swappable-always", "gc_mon.c", "return !p->on_field || pr_can_switch(&run->bt, p, false, NULL);", "return true;"),
    ("swappable-trap-ignored-on-field", "gc_mon.c", "return !p->on_field || pr_can_switch(&run->bt, p, false, NULL);", "return !p->on_field || true;"),
    ("swappable-back-row-checked", "gc_mon.c", "return !p->on_field || pr_can_switch(&run->bt, p, false, NULL);", "return pr_can_switch(&run->bt, p, false, NULL);"),
    ("swappable-never-on-field", "gc_mon.c", "return !p->on_field || pr_can_switch(&run->bt, p, false, NULL);", "return !p->on_field;"),
    ("swappable-negative-slot", "gc_mon.c", "if (!run || slot < 0 || slot >= run->n_party || slot >= 6) return false;\n    pr_pokemon *p", "if (!run || slot >= run->n_party || slot >= 6) return false;\n    pr_pokemon *p"),
    ("swappable-past-the-party", "gc_mon.c", "if (!run || slot < 0 || slot >= run->n_party || slot >= 6) return false;\n    pr_pokemon *p", "if (!run || slot < 0 || slot >= 6) return false;\n    pr_pokemon *p"),
    ("swap-same-slot", "gc_mon.c", "if (!run || a == b || !gc_party_swappable(run, a)", "if (!run || !gc_party_swappable(run, a)"),
    ("swap-trapped-a-allowed", "gc_mon.c", "|| !gc_party_swappable(run, a) || !gc_party_swappable(run, b)) return false;", "|| !gc_party_swappable(run, b)) return false;"),
    ("swap-trapped-b-allowed", "gc_mon.c", "|| !gc_party_swappable(run, a) || !gc_party_swappable(run, b)) return false;", "|| !gc_party_swappable(run, a)) return false;"),
    ("swap-order-not-changed", "gc_mon.c", "run->party_order[a] = run->party_order[b];", ""),
    ("swap-order-one-way", "gc_mon.c", "run->party_order[b] = t;", ""),
    ("swap-battle-list-stale", "gc_mon.c", "for (int k = 0; k < run->n_party; k++) bt->party[0][k] = &run->party[run->party_order[k]].b;", ""),
    ("swap-battle-list-needs-same-count", "gc_mon.c", "if (bt->n_party[0] == run->n_party)\n        for", "if (bt->n_party[0] != run->n_party)\n        for"),
    ("field-never-recalled", "gc_mon.c", "const bool field_changes = run->party[run->party_order[a]].b.on_field || run->party[run->party_order[b]].b.on_field;", "const bool field_changes = false;"),
    ("field-recalled-always", "gc_mon.c", "const bool field_changes = run->party[run->party_order[a]].b.on_field || run->party[run->party_order[b]].b.on_field;", "const bool field_changes = true;"),
    ("field-first-member-ignored", "gc_mon.c", "const bool field_changes = run->party[run->party_order[a]].b.on_field || run->party[run->party_order[b]].b.on_field;", "const bool field_changes = run->party[run->party_order[b]].b.on_field;"),
    ("field-second-member-ignored", "gc_mon.c", "const bool field_changes = run->party[run->party_order[a]].b.on_field || run->party[run->party_order[b]].b.on_field;", "const bool field_changes = run->party[run->party_order[a]].b.on_field;"),
    ("recall-of-the-back-row", "gc_mon.c", "            if (!p->on_field) continue;\n", ""),
    ("recall-not-reported", "gc_mon.c", "            gc_event *ev = gc_ev_new(run, GC_EV_RECALL);\n", "            gc_event *ev = NULL;\n"),
    ("recall-wrong-pokemon", "gc_mon.c", "ev->b = run->party_order[k];", "ev->b = k;"),
    ("recall-wrong-slot", "gc_mon.c", "ev->c = bt->field[1] == p ? 1 : 0;", "ev->c = 0;"),
    ("recall-foes-side", "gc_mon.c", "ev->a = 0; ev->b = run->party_order[k];", "ev->a = 1; ev->b = run->party_order[k];"),
    ("recalled-stays-on-field", "gc_mon.c", "            p->on_field = false;\n", ""),
    ("field-pointers-stay", "gc_mon.c", "if (bt->field[f] && bt->field[f]->is_player) bt->field[f] = NULL;", ";"),
    ("foes-field-cleared", "gc_mon.c", "if (bt->field[f] && bt->field[f]->is_player) bt->field[f] = NULL;", "if (bt->field[f]) bt->field[f] = NULL;"),
]

test = root / "tests/party_swap_host_test.c"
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
    caught = r.returncode != 0 and "party swap FAIL" in r.stderr
    print(("caught " if caught else "MISSED ") + name + ("" if caught else f"  (exit {r.returncode})"))
    if not caught:
        missed.append(name)
if missed:
    sys.exit("planted faults not caught: " + ", ".join(missed))
print(f"all {len(faults)} planted faults caught")

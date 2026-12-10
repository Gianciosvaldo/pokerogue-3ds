#!/usr/bin/env python3
"""Mutation check of an encounter fight that turns the scene into a double (Fiery Fallout's two Volcarona): the view's bv_make_double and the
app's call of it. The same method as bottom_view_mutations.py.

Each mutation is one textual change to a file under game/, applied in place, built into the test that should notice it, run, and always
restored. KILLED: it builds and the test fails. SURVIVED: it builds and the test still passes. INVALID: the pattern did not match exactly
once, or the build failed (nothing was shown either way). Exit 1 on any SURVIVED or INVALID.

  python3 game/tests/me_double_mutations.py            # every mutation
  python3 game/tests/me_double_mutations.py 3 7        # only these numbers
"""
import os
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
TESTS = os.path.join(ROOT, "game", "tests")

BV = "game/source/battle_view.c"
RSC = "game/source/run_screen.c"
DL = (TESTS, "doubles_layout_test", ["build/doubles_layout_test"])
# the encounter cycle of run_host_tests.sh, every upstream encounter forced once per 31 runs (Fiery Fallout included), saved and resumed
RT = (TESTS, "build/runtest", ["sh", "-c", "RUNTEST_ME=cycle RUNTEST_SYS=1 RUNTEST_SAVE=resume build/runtest 120 0 >/dev/null 2>&1"])

# (file under the repo, old text, new text, (cwd, make target, command), what the mutation is)
M = [
    # ---- the view
    (BV, "  if (B.begun && !bv_doubles()) {\n    B.setup.doubles = true;", "  if (!bv_doubles()) {\n    B.setup.doubles = true;", DL, "a screen never begun is made a double"),
    (BV, "  if (B.begun && !bv_doubles()) {", "  if (B.begun) {", DL, "a screen that is a double already is made one again"),
    (BV, "    B.setup.doubles = true;                  /* both sides", "    ;                  /* both sides", DL, "the foes stay on one mark"),
    (BV, "    B.setup.player_centred = player_centred;\n", "", DL, "the setup does not say the player is centred"),
    (BV, "    B.centred = player_centred;              /* (only a double has a column to leave) */", "    B.centred = false;", DL, "the lone Pokemon is not centred"),
    (BV, "    B.centre = player_centred ? 1.0f : 0.0f;\n  }", "    B.centre = 0.0f;\n  }", DL, "the lone Pokemon's centring is not at its end"),
    (BV, "bool bv_doubles(void) { return B.begun && (B.setup.doubles || B.late_double); }", "bool bv_doubles(void) { return B.begun && B.setup.doubles; }", DL, "the final boss' late double is not a double"),
    # (bv_doubles' own B.begun is not mutated: bv_make_double checks it too, so a screen never begun is left alone either way)
    # ---- the app
    (RSC, "  if (!G.run.me_battle || !G.run.double_battle || bv_doubles()) return;", "  if (1) return;", RT, "the encounter's double fight begins in the single scene"),
    (RSC, "  if (!G.run.me_battle || !G.run.double_battle || bv_doubles()) return;", "  if (!G.run.double_battle || bv_doubles()) return;", RT, "the final boss' second phase is made a double by the encounter's call"),
    (RSC, "  if (!G.run.me_battle || !G.run.double_battle || bv_doubles()) return;", "  if (!G.run.me_battle || bv_doubles()) return;", RT, "every encounter fight is made a double"),
    (RSC, "  bv_make_double(able < 2);", "  bv_make_double(false);", RT, "a lone Pokemon's double has two columns"),
    (RSC, "  bv_make_double(able < 2);", "  bv_make_double(able < 3);", RT, "two able Pokemon are one"),
    (RSC, "    if (G.run.party[k].b.hp > 0) able++;\n  bv_make_double", "    able++;\n  bv_make_double", RT, "a fainted Pokemon counts as able"),
    (RSC, "    case GC_EV_RECALL: {\n      me_fight_double();\n", "    case GC_EV_RECALL: {\n", RT, "the foes are summoned before the scene is a double"),
]


def run(cmd, cwd, timeout=1800):
    p = subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, timeout=timeout)
    return p.returncode, p.stdout


def main():
    want = set(int(a) for a in sys.argv[1:])
    results = []
    for i, (rel, old, new, (cwd, target, cmd), what) in enumerate(M, 1):
        if want and i not in want:
            continue
        path = os.path.join(ROOT, rel)
        with open(path) as f:
            src = f.read()
        if src.count(old) != 1:
            results.append((i, "INVALID", what))
            print("%2d %-8s %s (pattern matches %d times)" % (i, "INVALID", what, src.count(old)), flush=True)
            continue
        try:
            with open(path, "w") as f:
                f.write(src.replace(old, new))
            rc, out = run(["make", target], cwd)
            if rc == 0:
                rc, out = run(cmd, cwd)
                status = "KILLED" if rc != 0 else "SURVIVED"
            else:
                status = "INVALID"
                print(out[-600:])
        finally:
            with open(path, "w") as f:
                f.write(src)
            os.utime(path, None)  # newer than the mutant's build, so the next make rebuilds from the real source
        results.append((i, status, what))
        print("%2d %-8s %s" % (i, status, what), flush=True)
    bad = [r for r in results if r[1] != "KILLED"]
    print("\n%d mutations: %d killed, %d not killed" % (len(results), len(results) - len(bad), len(bad)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())

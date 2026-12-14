"""Planted faults for game-core's same-species egg pity: each one is a one-line change to a source file, built and linked ahead of the library; the
fixture test (tests/species_egg_test.c against upstream's own 4576 eggs) or tests/egg_pity_host_test.c must fail on every one, while the unchanged
code passes both.
Usage: python3 game-core/tools/egg-pity-guards.py [OUT_DIR]   (from the repository root, after `make -C game-core build/libgc.a`)."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent.parent
out = Path(sys.argv[1] if len(sys.argv) > 1 else root / "build" / "egg-pity-guards").resolve()
out.mkdir(parents=True, exist_ok=True)
libs = [root / "build/libgc.a", root / "build/reward-core/libreward.a", root / "build/ai-core/libai.a", root / "build/run-core/librun.a",
        root / "build/run-core/battle-core/libprcore.a"]
flags = ["-I" + str(root / p) for p in ("include", "../run-core/include", "../ai-core/include", "../reward-core/include", "../reward-core/gen/out",
                                      "../battle-core/include", "../battle-core/gen/out")]
flags += ["-O2", "-g", "-std=c99", "-Wall", "-Wextra", "-Wno-unused-parameter", "-ffp-contract=off"]
fixture = root / "tests/fixtures/species-eggs.native.txt"
tests = [(root / "tests/species_egg_test.c", [str(fixture)]), (root / "tests/egg_pity_host_test.c", [])]

# (name, file, original, replacement)
G = "gc_gacha.c"
S = "gc_save.c"
faults = [
    ("price-of-the-last-cost", G, "static const uint8_t prices[10]={20,20,15,12,10,8,7,6,6,5};", "static const uint8_t prices[10]={20,20,15,12,10,8,7,6,6,6};"),
    ("price-of-the-first-cost", G, "static const uint8_t prices[10]={20,20,15,12,10,8,7,6,6,5};", "static const uint8_t prices[10]={21,20,15,12,10,8,7,6,6,5};"),
    ("price-by-the-wrong-cost", G, "return prices[cost-1];", "return prices[cost>1?cost-2:0];"),
    ("variant-missing-without-variants", G, "if(!variants)return false;", ""),
    ("variant-bits-swapped", G, "(tier==1?32u:64u)", "(tier==1?64u:32u)"),
    ("egg-of-another-species-counts", G, "if(s->eggs[i].species==species&&s->eggs[i].variant_tier==tier)return false;", "if(s->eggs[i].variant_tier==tier)return false;"),
    ("egg-of-another-variant-counts", G, "if(s->eggs[i].species==species&&s->eggs[i].variant_tier==tier)return false;", "if(s->eggs[i].species==species)return false;"),
    ("shiny-rate-base", G, "const double base=1.0/12;", "const double base=1.0/13;"),
    ("shiny-rate-starts-late", G, "if(count<=15)return base;", "if(count<=16)return base;"),
    ("shiny-rate-slope", G, "(double)(21-15)", "(double)(21-16)"),
    ("shiny-counter-no-reset", G, "  pity[0]=0;\n", ""),
    ("shiny-counter-wraps", G, "if(pity[0]<255)pity[0]++;", "pity[0]++;"),
    ("variant-counter-wraps", G, "if(pity[1]<255)pity[1]++;", "pity[1]++;"),
    ("variant-guarantee-late", G, "if(pity[1]>=11){", "if(pity[1]>=12){"),
    ("variant-guarantee-early", G, "if(pity[1]>=11){", "if(pity[1]>=10){"),
    ("variant-counts-without-missing", G, "if(rare_missing||epic_missing){", "if(1){"),
    ("variant-guarantee-wrong-pair", G, "e.variant_tier=rare_missing&&epic_missing?(pr_rng_seed_int(&r,4,0)?1:2):epic_missing?2:1;", "e.variant_tier=rare_missing&&epic_missing?(pr_rng_seed_int(&r,4,0)?2:1):epic_missing?2:1;"),
    ("variant-guarantee-wrong-single", G, "epic_missing?2:1;", "epic_missing?1:2;"),
    ("variant-guarantee-no-reset", G, "pity[1]=0;by_pity=true;", "by_pity=true;"),
    ("variant-guarantee-then-rolls", G, "pity[1]=0;by_pity=true;", "pity[1]=0;"),
    ("variant-roll-no-reset", G, "if((e.variant_tier==1&&rare_missing)||(e.variant_tier==2&&epic_missing))pity[1]=0;", ""),
    ("variant-roll-resets-any", G, "if((e.variant_tier==1&&rare_missing)||(e.variant_tier==2&&epic_missing))pity[1]=0;", "if(e.variant_tier)pity[1]=0;"),
    ("variant-roll-resets-wrong-pair", G, "if((e.variant_tier==1&&rare_missing)||(e.variant_tier==2&&epic_missing))pity[1]=0;", "if((e.variant_tier==1&&epic_missing)||(e.variant_tier==2&&rare_missing))pity[1]=0;"),
    ("same-species-rare-move-rate", G, "rare[]={12,8,6,4};", "rare[]={12,8,6,3};"),
    ("machine-common-rate", G, "normal[]={36,24,12,6},boosted[]={12,8,6,4};", "normal[]={48,24,12,6},boosted[]={12,8,6,4};"),
    ("machine-boosted-common-rate", G, "normal[]={36,24,12,6},boosted[]={12,8,6,4};", "normal[]={36,24,12,6},boosted[]={16,8,6,4};"),
    ("machine-boosted-rare-rate", G, "normal[]={36,24,12,6},boosted[]={12,8,6,4};", "normal[]={36,24,12,6},boosted[]={12,12,6,4};"),
    ("machine-boosted-legendary-rate", G, "normal[]={36,24,12,6},boosted[]={12,8,6,4};", "normal[]={36,24,12,6},boosted[]={12,8,6,3};"),
    ("pity-slot-search-goes-low", G, "if(gc_starter_costs[mid].id<species)lo=mid+1;else hi=mid-1;", "if(gc_starter_costs[mid].id<species)hi=mid-1;else lo=mid+1;"),
    ("pity-slot-of-the-wrong-species", G, "if(gc_starter_costs[mid].id==species)return sys->starter_pity[mid];", "if(gc_starter_costs[mid].id==species)return sys->starter_pity[mid>0?mid-1:0];"),
    ("pity-slot-last-starter-missed", G, "int lo=0,hi=gc_starter_cost_count-1;", "int lo=0,hi=gc_starter_cost_count-2;"),
    ("pity-slot-for-null-profile", G, " if(!sys)return NULL;\n", ""),
    ("migration-slot-of-the-wrong-starter", G, "sys->starter_pity[k][1]=(uint8_t)(3*reached);", "sys->starter_pity[(k+1)%gc_starter_cost_count][1]=(uint8_t)(3*reached);"),
    ("migration-cost-of-the-wrong-starter", G, "cost=gc_starter_costs[k].cost;", "cost=gc_starter_costs[(k+1)%gc_starter_cost_count].cost;"),
    ("save-record-of-the-wrong-species", S, "pity[n].species = gc_starter_costs[k].id;", "pity[n].species = gc_starter_costs[(k + 1) % gc_starter_cost_count].id;"),
    ("load-record-for-a-stranger", S, "            if (slot) memcpy(slot, pity[i].pity, sizeof pity[i].pity);", "            memcpy(slot, pity[i].pity, sizeof pity[i].pity);"),
    ("load-record-for-the-wrong-species", S, "uint8_t *slot = gc_system_starter_pity(sys, pity[i].species);", "uint8_t *slot = gc_system_starter_pity(sys, (uint16_t)(pity[i].species + 1));"),
    ("migration-thresholds", G, "{{20,40,80},{20,40,80},{20,40,80},{15,30,60},{15,30,60},{15,30,60},{10,20,40},{10,20,40},{10,20,40},{8,16,32}};\n if(!sys)return;", "{{20,40,80},{20,40,80},{20,40,80},{15,30,60},{15,30,60},{15,30,60},{10,20,40},{10,20,40},{10,20,40},{8,16,33}};\n if(!sys)return;"),
    ("migration-three-per-discount", G, "(uint8_t)(3*reached)", "(uint8_t)(2*reached)"),
    ("migration-strict-threshold", G, ">=thresholds[cost-1][t])reached++;", ">thresholds[cost-1][t])reached++;"),
    ("migration-even-with-both-variants", G, "if((sys->dex[id].caught_attr&96u)==96u)continue;", ""),
    ("migration-with-one-variant", G, "if((sys->dex[id].caught_attr&96u)==96u)continue;", "if(sys->dex[id].caught_attr&96u)continue;"),
    ("migration-null-profile", G, "if(!sys)return;\n for(int k=0", "for(int k=0"),
    ("save-without-pity", S, "if (sys->starter_pity[k][0] || sys->starter_pity[k][1])", "if (0)"),
    ("save-only-the-first-counter", S, "if (sys->starter_pity[k][0] || sys->starter_pity[k][1])", "if (sys->starter_pity[k][0])"),
    ("save-only-the-second-counter", S, "if (sys->starter_pity[k][0] || sys->starter_pity[k][1])", "if (sys->starter_pity[k][1])"),
    ("save-section-never-written", S, "s = section_start(&w, \"starter_pity\");", "s = section_start(&w, \"starter_pity_off\");"),
    ("load-never-migrates", S, "        gc_system_migrate_starter_pity(sys);\n", ""),
    ("load-ignores-the-section", S, "    if (!r.bad) {\n        sv_starter_pity pity[GC_STARTER_PITY_SLOTS];\n        memset", "    if (0) {\n        sv_starter_pity pity[GC_STARTER_PITY_SLOTS];\n        memset"),
]

for test, _ in tests:
    exe = out / ("baseline-" + test.stem)
    subprocess.run(["cc", *flags, str(test), *map(str, libs), "-lm", "-o", str(exe)], check=True)
    base = subprocess.run([str(exe), *_], capture_output=True, text=True, errors="replace")
    if base.returncode != 0:
        sys.exit("the unchanged code fails its own test:\n" + base.stderr)
    print("baseline:", base.stdout.strip().splitlines()[-1])

missed = []
for name, file, a, b in faults:
    source = (root / "src" / file).read_text()
    if source.count(a) != 1:
        sys.exit(f"{name}: the original text is not in src/{file} exactly once")
    mutant = out / f"mutant-{name}.c"
    mutant.write_text(source.replace(a, b, 1))
    obj = out / f"mutant-{name}.o"
    subprocess.run(["cc", *flags, "-w", "-I" + str(root / "src"), "-c", str(mutant), "-o", str(obj)], check=True)
    caught = False
    for test, args in tests:
        exe = out / f"mutant-{name}-{test.stem}"
        subprocess.run(["cc", *flags, str(test), str(obj), *map(str, libs), "-lm", "-o", str(exe)], check=True)
        try:
            r = subprocess.run([str(exe), *args], capture_output=True, text=True, errors="replace", timeout=120)
            caught = caught or r.returncode != 0
        except subprocess.TimeoutExpired:
            caught = True
    print(("caught " if caught else "MISSED ") + name)
    if not caught:
        missed.append(name)
if missed:
    sys.exit("planted faults not caught: " + ", ".join(missed))
print(f"all {len(faults)} planted faults caught")

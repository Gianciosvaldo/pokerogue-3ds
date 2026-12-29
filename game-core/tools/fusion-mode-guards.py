"""Planted faults for game-core's Classic (Fusion) test: each one is a one-line change to a source file, built and linked ahead of the library, and
tests/fusion_mode_host_test.c must fail on every one (exit 1 with a 'fusion mode' line, or a crash), while the unchanged code passes it.
Usage: python3 game-core/tools/fusion-mode-guards.py [OUT_DIR]   (from the repository root, after `make -C game-core build/libgc.a`)."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import subprocess
import sys

root = Path(__file__).resolve().parent.parent
out = Path(sys.argv[1] if len(sys.argv) > 1 else root / "build" / "fusion-mode-guards").resolve()
out.mkdir(parents=True, exist_ok=True)
libs = [root / "build/libgc.a", root / "build/reward-core/libreward.a", root / "build/ai-core/libai.a", root / "build/run-core/librun.a",
        root / "build/run-core/battle-core/libprcore.a"]
flags = ["-I" + str(root / p) for p in ("include", "../run-core/include", "../ai-core/include", "../reward-core/include", "../reward-core/gen/out",
                                      "../battle-core/include", "../battle-core/gen/out")]
flags += ["-O2", "-g", "-std=c99", "-Wall", "-Wextra", "-Wno-unused-parameter", "-ffp-contract=off"]

# (name, file, original, replacement)
F = "gc_fusion_mode.c"
faults = [
    ("half-not-kept", F, "    to_stored(donor, h);\n", ""),
    ("half-level-not-kept", F, "    h->host = host->b.id;\n    h->host_level = host->b.level;\n", "    h->host = host->b.id;\n"),
    ("split-preview-moves-the-generator", F, "    gc_int(run)->stub_rng = rng;\n    split(run,", "    split(run,"),
    ("reverse-keeps-the-form", F, "    SWAP(uint8_t, p->form, p->fusion_form);\n", ""),
    ("reverse-keeps-the-ability", F, "    p->fusion_ability_index = (int8_t)own;\n", ""),
    ("reverse-keeps-the-shine", F, "    SWAP(bool, p->shiny, m->fusion_shiny);\n", ""),
    ("reverse-heals", F, "    set_ability(m);\n    gc_mon_recalc(run, m);\n    set_hp_share(m, share);\n", "    set_ability(m);\n    gc_mon_recalc(run, m);\n    set_hp_share(m, 1);\n"),
    ("split-ignores-a-reverse", F, "    if (h->reversed) swap_halves(run, first, &other_passive);\n", ""),
    ("split-second-keeps-its-old-level", F, "        s.level = h->level + gained < top ? h->level + gained : top;\n", ""),
    ("split-second-level-uncapped", F, "s.level = h->level + gained < top ? h->level + gained : top;", "s.level = h->level + gained;"),
    ("split-first-stays-fused", F, "    p->fusion_species = 0;\n", ""),
    ("split-heals-the-second", F, "    set_hp_share(second, share);\n", ""),
    ("split-cures-the-second", F, "    second->b.status = p->status;\n", ""),
    ("split-outside-the-mode", F, "if (!run->fm.on || member < 0 ||", "if (member < 0 ||"),
    ("split-into-a-full-party", F, "    if (b == GC_SPLIT_NOBODY && run->n_party >= 6) REFUSE(\"the party is full\");\n", ""),
    ("split-into-a-full-box", F, "(slot < 0 || (b >= 0 && !box_takes_items(run, run->party[b].b.id)))", "false"),
    ("split-leaves-its-half", F, "    drop_half(run, run->party[a].b.id);\n", ""),
    ("split-release-leaves-its-items", F, "            gc_items_drop_held_of(run, gone.b.id);\n", ""),
    ("split-refusal-moves-the-generator", F, "do { gc_int(run)->stub_rng = rng; *why = text;", "do { *why = text;"),
    ("split-offers-no-moves", F, "    *moves = n > 0;\n", "    *moves = false;\n"),
    ("reverse-not-remembered", F, "    h.reversed = !h.reversed;\n", ""),
    ("fuse-outside-the-mode", F, "    if (!run->fm.on) { *why = \"not in this mode\"; return true; }\n", ""),
    ("deposit-the-last-able", F, "if (!able(run, c->a) || (", "if (("),
    ("deposit-over-another", F, "slot >= GC_BOX_SLOTS || box[slot].species)", "slot >= GC_BOX_SLOTS)"),
    ("deposit-stays-in-the-party", F, "        remove_member(run, c->a);\n", ""),
    ("deposit-leaves-the-items", F, "    items_to_box(run, m->b.id);\n", ""),
    ("deposit-keeps-the-pp-used", F, "    memset(s->pp_used, 0, sizeof s->pp_used);\n", ""),
    ("withdraw-into-a-full-party", F, "        if (run->n_party >= 6) { *why = \"the party is full\"; return false; }\n", ""),
    ("withdraw-leaves-a-copy", F, "        memset(&box[c->a], 0, sizeof box[0]);\n        box_items_out(run, in.b.id, true);\n", "        box_items_out(run, in.b.id, true);\n"),
    ("withdraw-loses-the-items", F, "        box_items_out(run, in.b.id, true);\n        put_in_party(run, &in, -1);\n", "        box_items_out(run, in.b.id, false);\n        put_in_party(run, &in, -1);\n"),
    ("swap-loses-the-items", F, "        box_items_out(run, in.b.id, true);\n        put_in_party(run, &in, c->a);\n", "        box_items_out(run, in.b.id, false);\n        put_in_party(run, &in, c->a);\n"),
    ("move-loses-the-other", F, "        box[c->b] = t;\n", ""),
    ("release-keeps-the-items", F, "        box_items_out(run, out.b.id, false);\n", ""),
    ("release-keeps-its-half", F, "        box_items_out(run, out.b.id, false);\n        drop_half(run, out.b.id);\n", "        box_items_out(run, out.b.id, false);\n"),
    ("mode-on-any-run", F, "    if (run->run.mode != GAME_MODES_CLASSIC) { *why = \"not a Classic run\"; return false; }\n", ""),
    ("split-keeps-the-other-moves", F, "    own_moves(first, h);\n", ""),
    ("first-moves-not-kept", F, "    h->host_n_moves = host->b.n_moves;\n", ""),
    ("first-pp-not-given-back", F, "            used[i] = h->host_pp_used[from];\n", ""),
    ("no-record-leaves-the-place-empty", F, "        } else if (!h->host_n_moves) {", "        } else if (false) {"),
    ("partner-tms-stay-used", F, "    m->n_used_tms = (uint16_t)w;\n", ""),
    ("first-moves-not-saved", "gc_save.c", "if(!h->species||!h->host_n_moves)continue;", "continue;"),
    ("split-second-takes-nothing-of-the-fusion", F, "        out[n++] = (uint16_t)mv;\n", ""),
    ("split-second-takes-the-firsts-moves", F, "        if (h->host_n_moves ? in_moves(h->host_moves, h->host_n_moves, mv) : learns(&of_first, mv)) continue;\n", ""),
    ("boxed-second-takes-nothing-of-the-fusion", F, "            if (b == GC_SPLIT_SECOND) box_takes_moves(&gone, fused, n_fused, carried, n_carried);\n", ""),
    ("carried-tm-not-kept", F, "            second->used_tms[second->n_used_tms++] = carried[i];\n", "            ;\n"),
    ("caught-half-ignores-what-shows", F, "    for (int i = 0; i < p->n_moves; i++) if (learns(&l, p->moves[i])) moves[k++] = p->moves[i];\n", ""),
    ("enemies-never-fused", "gc_encounter.c", "    ec->enemy_fusion_chance = wild && gc_fm_mod(run, GC_FM_FUSE_ALL) ? 1.0 : GC_FM_ENEMY_FUSION_CHANCE;", "    ;"),
    # the Fusion Modifiers
    ("fuse-everything-ignored", "gc_encounter.c", "wild && gc_fm_mod(run, GC_FM_FUSE_ALL)", "false"),
    ("wild-art-ignored", "gc_encounter.c", "    gc_fm_fix_fusion(run, &run->run, &wc.enemy, w.species, &w.mon);\n", ""),
    ("trainer-art-ignored", "gc_encounter.c", "    gc_fm_fix_fusion(state->run, r, ec, ec->species, g);\n", ""),
    ("hard-levels-ignored", F, "return gc_fm_mod(run, GC_FM_HARD) ? (level * 11 + 9) / 10 : level;", "return level;"),
    ("revives-in-the-shop", "gc_phases.c", "            if (gc_fm_mod(run, GC_FM_NO_REVIVING)\n", "            if (false\n"),
    ("revives-in-the-rewards", "gc_reward.c", "    if (gc_fm_mod(run, GC_FM_NO_REVIVING)) c->challenges |= 1u << CHALLENGES_HARDCORE;", "    ;"),
    ("heal-revives", "gc_phases.c", " || gc_fm_mod(run, GC_FM_NO_REVIVING);", ";"),
    ("fainted-fuse", "gc_fusion.c", "return !(gc_run_no_revive(run) && p->hp <= 0);", "return true;"),
    ("fainted-to-the-pc", F, "if (!able(run, c->a) || (gc_run_no_revive(run) && run->party[c->a].b.hp <= 0)) {", "if (!able(run, c->a)) {"),
    ("modifiers-not-saved", "gc_save.c", "s=section_start(&w,\"fusion_mods\");put_block(&w,fusion_mods_fields,NF(fusion_mods_fields),&run->fm,sizeof run->fm,1);section_end(&w,s);", ";"),
    ("wild-never-randomized", "gc_encounter.c", "    if (gc_fm_mod(run, GC_FM_RANDOM_WILD) && !pr_run_is_wave_final(", "    if (false && !pr_run_is_wave_final("),
    ("wild-loses-its-boss", "gc_encounter.c", "        ec.boss = w.boss;\n        ec.shiny_lock = w.shiny_lock;\n        static pr_enemy_gen g;", "        ec.boss = false;\n        ec.shiny_lock = w.shiny_lock;\n        static pr_enemy_gen g;"),
    ("legendaries-from-anything", F, "    if (legendary ? !legendary_class(c) : !any && legendary_class(c)) return -1;", "    if (legendary && !legendary_class(c)) return -1;"),
    ("legendaries-into-anything", F, "    if (legendary ? !legendary_class(c) : !any && legendary_class(c)) return -1;", "    if (!legendary && !any && legendary_class(c)) return -1;"),
    ("degree-ignored", F, "const int range = nearest + 1 > degree ? nearest + 1 : degree,", "const int range = nearest + 1 > degree ? nearest + 1 : 2000,"),
    ("wild-range-includes-its-edge", F, "limit = range - 1;", "limit = range;"),
    ("every-seed-the-same-pick", F, "h = (h ^ (uint32_t)run->run.seed.u[i]) * 16777619u;", "h = h * 16777619u;"),
    ("randomizer-without-a-degree", F, "    if (mods[GC_FM_RANDOM_WILD] && !mods[GC_FM_WILD_DEGREE]) {", "    if (false) {"),
    ("off-randomizer-keeps-its-degree", F, "    if (!mods[GC_FM_RANDOM_WILD]) run->fm.mods[GC_FM_WILD_DEGREE] = run->fm.mods[GC_FM_WILD_LEGENDS] = 0;\n", ""),
    ("retired-modifier-can-be-set", F, "mod == GC_FM_RETIRED_1 || mod == GC_FM_RETIRED_2 ? 0 : 1;", "1;"),
    ("saved-retired-modifier-kept", "gc_save.c", "        run->fm.mods[GC_FM_RETIRED_1]=run->fm.mods[GC_FM_RETIRED_2]=0;", "        ;"),
    ("old-save-reports-a-loss", "gc_save.c", " && !optional_random) (*dropped)++;", ") (*dropped)++;"),
    ("saved-degree-not-checked", "gc_save.c", "        if(run->fm.mods[GC_FM_RANDOM_WILD]&&!run->fm.mods[GC_FM_WILD_DEGREE])return false;", "        ;"),
    ("shared-modifiers-need-the-fusions", F, "bool gc_fm_mod(const gc_run *run, int mod) { return run->fm.mods[mod] != 0; }", "bool gc_fm_mod(const gc_run *run, int mod) { return run->fm.on && run->fm.mods[mod] != 0; }"),
    ("no-modifiers-without-the-fusions", F, "    if (!run->fm.on && run->run.mode != GAME_MODES_CLASSIC) {", "    if (!run->fm.on) {"),
    ("fusion-modifier-without-the-fusions", F, "        if (!run->fm.on && mods[i] && !gc_fm_mod_shared(i)) {", "        if (false) {"),
    ("fusing-counted-as-shared", F, "return mod == GC_FM_NO_REVIVING || mod == GC_FM_HARD", "return mod == GC_FM_FUSE_ALL || mod == GC_FM_NO_REVIVING || mod == GC_FM_HARD"),
    ("saved-fusion-modifier-without-the-fusions", "gc_save.c", "||(r.bad&&run->fm.mods[i]&&!gc_fm_mod_shared(i)))return false;", ")return false;"),
    ("modifiers-lost-without-the-fusions", "gc_save.c", "    if(r.bad)return true;\n    static sv_stored one;", "    if(r.bad){memset(&run->fm,0,sizeof run->fm);return true;}\n    static sv_stored one;"),
    ("enemies-half-of-them-fused", "gc_encounter.c", "    ec->enemy_fusion_chance = wild && gc_fm_mod(run, GC_FM_FUSE_ALL) ? 1.0 : GC_FM_ENEMY_FUSION_CHANCE;", "    ec->enemy_fusion_chance = 0.5;"),
    ("hardcore-keeps-revival-blessing", "gc_battle.c", "    if (!pr_challenge_move_allowed(&run->bt, PR_MOVES(p)[slot])) {", "    if (false) {"),
    ("no-pc-still-takes-a-pokemon", F, "    if (!gc_run_has_pc(run)) return -1;", "    if (!run) return -1;"),
    ("no-pc-still-opens-after-a-biome", "gc_phases.c", "        if (gc_run_has_pc(run)) gc_rq_unshift", "        if (run->fm.on) gc_rq_unshift"),
    ("no-cost-limit-ignored", "gc_run.c", "    if (!gc_run_no_cost_limit(run) && cost >", "    if (cost >"),
    ("hard-without-a-cost-limit", F, "gc_fm_mod(run, GC_FM_NO_COST_LIMIT) && !gc_fm_mod(run, GC_FM_HARD); }", "gc_fm_mod(run, GC_FM_NO_COST_LIMIT); }"),
    ("hard-keeps-the-no-cost-limit-row", F, "    if (mods[GC_FM_HARD]) run->fm.mods[GC_FM_NO_COST_LIMIT] = 0;\n", ""),
    ("save-loses-the-new-modifiers", "gc_save.c", "(uint32_t)(offsetof(gc_fusion_mode,mods)+GC_FM_NO_PC),GC_FM_MOD_COUNT-GC_FM_NO_PC}};", "(uint32_t)(offsetof(gc_fusion_mode,mods)+GC_FM_RETIRED_1),GC_FM_MOD_COUNT-GC_FM_NO_PC}};"),
    ("earlier-save-counted-as-dropped", "gc_save.c", "f == fusion_mods_fields && i >= 1;", "f == fusion_mods_fields && i == 1;"),
]

test = root / "tests/fusion_mode_host_test.c"
exe = out / "baseline"
cc = ["cc", *flags, str(test), *map(str, libs), "-lm", "-o", str(exe)]
subprocess.run(cc, check=True)
base = subprocess.run([str(exe)], capture_output=True, text=True, errors="replace")
if base.returncode != 0:
    sys.exit("the unchanged code fails its own test:\n" + base.stderr)
print("baseline:", base.stdout.strip())

def plant(fault):
    name, file, a, b = fault
    source = (root / "src" / file).read_text()
    if source.count(a) != 1:
        sys.exit(f"{name}: the original text is not in src/{file} exactly once")
    mutant = out / f"mutant-{name}.c"
    mutant.write_text(source.replace(a, b, 1))
    obj = out / f"mutant-{name}.o"
    # the mutant's object is linked ahead of the library, so the library's copy of the same file is not pulled in
    subprocess.run(["cc", *flags, "-w", "-I" + str(root / "src"), "-c", str(mutant), "-o", str(obj)], check=True)
    exe = out / f"mutant-{name}"
    subprocess.run(["cc", *flags, str(test), str(obj), *map(str, libs), "-lm", "-o", str(exe)], check=True)
    try:
        r = subprocess.run([str(exe)], capture_output=True, text=True, errors="replace", timeout=120)
        code, caught = r.returncode, r.returncode < 0 or (r.returncode == 1 and "fusion mode" in r.stderr)
        why = r.stderr.strip().split("\n")[-1][:110] or "crash"
    except subprocess.TimeoutExpired:
        code, caught, why = "timeout", False, ""
    print(("caught " if caught else "MISSED ") + name + (": " + why if caught else f"  (exit {code}) {why}"), flush=True)
    return None if caught else name


with ThreadPoolExecutor(os.cpu_count() or 2) as pool:
    missed = [n for n in pool.map(plant, faults) if n]
if missed:
    sys.exit("planted faults not caught: " + ", ".join(missed))
print(f"all {len(faults)} planted faults caught")

/*
 * Dumps what Trainer.genNewPartyMemberSpecies reads, for run-core, as C:
 * - for every species (by SpeciesId, in getAllSpecies() order, which is ascending id): isCatchable(),
 *   the root of its prevolution chain (getRootSpeciesId()) and its type1/type2 (isOfType, the balanced
 *   party check);
 * - for every trainer type: config.speciesPools by TrainerPoolTier (an entry that is an array of species
 *   instead of a species is -1: upstream rerolls it), config.speciesFilter captured by calling it on every
 *   species (as a bitset over the species order, together with isCatchable: what randomSpecies keeps;
 *   identical bitsets are shared), and the roots of signatureSpecies[TrainerType[type]]
 *   (checkDuplicateSpecies);
 * - what genPartyMember reads: hasStaticParty, useSameSeedForAllMembers, getDerivedType(), trainerTypeDouble,
 *   doubleOnly, the indexes with a partyMemberFunc, and signatureSpecies as groups (the double trainers' pools).
 * The filters are plain functions of the species (type, legendary...), so calling them once captures them.
 * Five filters (Baker, Doctor/Nurse, Firebreather, Musician, Parasol Lady) also read species.getLevelMoves(), which the Moveset Randomizer changes: for those the dump
 * also writes the filter as it would be with no level moves (N), with every move learned at level 1 (P) and the moves that tell the two apart (T), found by calling
 * the real filter, and checks (here, at dump time) that `plain(s) = N(s) || (P(s) && levelMoves(s) has a move of T)` holds on the real learnsets and on random ones;
 * the species-ctx callback of run-core's random_species evaluates that formula with the randomized learnset.
 * Run with tools/redump.sh <upstream dir>; writes gen/out/run_trainerspecies.c. Don't edit the output.
 */
import { speciesDataRegistry } from "#app/globals/global-species-data-registry";
import { allMoves } from "#data/data-lists";
import { PokemonSpecies } from "#data/pokemon-species";
import { signatureSpecies } from "#balance/signature-species";
import { TrainerPoolTier } from "#enums/trainer-pool-tier";
import { TrainerType } from "#enums/trainer-type";
import { GameManager } from "#test/framework/game-manager";
import { trainerConfigs } from "#trainers/trainer-config";
import * as fs from "node:fs";
import Phaser from "phaser";
import { expect, it } from "vitest";

it("dump trainer species data", () => {
  new GameManager(new Phaser.Game({ type: Phaser.HEADLESS }));
  const out = process.env.DUMP_OUT ?? "/tmp/run_trainerspecies.c";
  expect([TrainerPoolTier.COMMON, TrainerPoolTier.ULTRA_RARE]).toEqual([0, 4]);
  const all = speciesDataRegistry.getAllSpecies();
  const ids = all.map(s => s.speciesId);
  // The C side indexes species by their place in pr_species_gens (ascending id): the same order
  expect(ids).toEqual([...ids].sort((a, b) => a - b));
  const root = (id: number) => {
    let r = id;
    while (speciesDataRegistry.hasPrevolution(r)) {
      r = speciesDataRegistry.getPrevolution(r)!;
    }
    return r;
  };
  const rows = all.map(
    s => `    {${s.isCatchable() ? 1 : 0}, ${root(s.speciesId)}, {${s.type1}, ${s.type2 ?? -2}}, ${speciesDataRegistry.getPrevolution(s.speciesId) ?? 0}},`,
  );

  const moveIds = allMoves.filter(m => m && m.id > 0).map(m => m.id);
  const allMoveRows = moveIds.map(m => [1, m]);
  const rowOf = (key: string) => {
    if (!filterIndex.has(key)) {
      filterIndex.set(key, filters.length);
      filters.push(`    ${key},`);
    }
    return filterIndex.get(key)!;
  };
  const mfilters: { n: string; p: string; start: number; count: number }[] = [];
  const mfilterMoves: number[] = [];
  const types = Object.values(TrainerType).filter(v => typeof v === "number") as number[];
  const bytes = Math.ceil(all.length / 8);
  const filters: string[] = [];
  const filterIndex = new Map<string, number>();
  const pools: number[] = [];
  const sigs: number[] = [];
  const sigGroups: string[] = [];
  const sigSpecies: number[] = [];
  const trows: string[] = [];
  for (const t of types) {
    const cfg: any = (trainerConfigs as any)[t];
    if (!cfg) {
      continue;
    }
    const tiers: string[] = [];
    for (let tier = 0; tier <= 4; tier++) {
      if (cfg.speciesPools && Object.hasOwn(cfg.speciesPools, tier)) {
        const p = cfg.speciesPools[tier] as any[];
        tiers.push(`{${pools.length}, ${p.length}}`);
        for (const e of p) {
          pools.push(typeof e === "number" ? e : -1);
        }
      } else {
        tiers.push("{0, -1}");
      }
    }
    let filter = -1;
    let mfilter = -1;
    if (cfg.speciesFilter) {
      const bitsWith = (rowsOf?: (s: any) => any[]) => {
        const bits = new Array(bytes).fill(0);
        const original = (PokemonSpecies.prototype as any).getLevelMoves;
        if (rowsOf) {
          (PokemonSpecies.prototype as any).getLevelMoves = function (this: any) {
            return rowsOf(this);
          };
        }
        try {
          all.forEach((s, i) => {
            if (s.isCatchable() && cfg.speciesFilter(s)) {
              bits[i >> 3] |= 1 << (i & 7);
            }
          });
        } finally {
          (PokemonSpecies.prototype as any).getLevelMoves = original;
        }
        return bits;
      };
      const bits = bitsWith();
      filter = rowOf(bits.join(","));
      const nBits = bitsWith(() => []);
      const pBits = bitsWith(() => allMoveRows);
      if (nBits.join(",") !== pBits.join(",")) {
        // a filter that reads the level moves: the moves that matter, and the formula the species-ctx callback evaluates
        const bit = (b: number[], i: number) => (b[i >> 3] >> (i & 7)) & 1;
        const T: number[] = [];
        for (const m of moveIds) {
          const one = bitsWith(() => [[1, m]]);
          if (one.join(",") !== nBits.join(",")) {
            // the species it adds are exactly the ones P adds
            all.forEach((_s, i) => expect(bit(one, i) | bit(nBits, i)).toBe(bit(pBits, i)));
            T.push(m);
          }
        }
        expect(T.length).toBeGreaterThan(0);
        const Tset = new Set(T);
        const formula = (rows: any[], i: number) => bit(nBits, i) || (bit(pBits, i) && rows.some(r => Tset.has(r[1])) ? 1 : 0);
        // the real learnsets, then random ones (each with some of T mixed in)
        all.forEach((s, i) => {
          expect(formula((s as any).getLevelMoves(), i)).toBe(bit(bits, i));
        });
        let seedv = 12345 + t;
        const rnd = (n: number) => {
          seedv = (Math.imul(seedv, 1103515245) + 12345) >>> 0;
          return (seedv >>> 8) % n;
        };
        for (let round = 0; round < 6; round++) {
          const rowsFor = new Map<number, any[]>();
          all.forEach(s => {
            const rows: any[] = [];
            const n = rnd(40);
            for (let k = 0; k < n; k++) {
              rows.push([1 + rnd(60), rnd(4) === 0 ? T[rnd(T.length)] : moveIds[rnd(moveIds.length)]]);
            }
            rowsFor.set(s.speciesId, rows);
          });
          const got = bitsWith(s => rowsFor.get(s.speciesId)!);
          all.forEach((s, i) => expect(formula(rowsFor.get(s.speciesId)!, i)).toBe(bit(got, i)));
        }
        // the N and P rows are registered after every trainer's own row (the generated rows of the other filters keep their places)
        mfilter = mfilters.length;
        mfilters.push({ n: nBits.join(","), p: pBits.join(","), start: mfilterMoves.length, count: T.length });
        mfilterMoves.push(...T);
      }
    }
    // genPartyMember: which indexes have a partyMemberFunc (a closure: not ported), the seed offset's
    // inputs, the double partner, and signatureSpecies as groups (an entry that is a list is one group)
    let funcs = 0;
    for (const k of Object.keys(cfg.partyMemberFuncs)) {
      const i = Number(k);
      // keys run negative too: genPartyMember also asks for index - template.size (-1 is the last member)
      if (!(i >= -8 && i < 8)) {
        throw new Error(`partyMemberFuncs key ${k}: widen member_funcs`);
      }
      funcs |= 1 << (i + 8);
    }
    const groups = ((signatureSpecies as any)[TrainerType[t]] ?? []).map((g: any) => (Array.isArray(g) ? g : [g]));
    const groupStart = sigGroups.length;
    for (const g of groups) {
      sigGroups.push(`{${sigSpecies.length}, ${g.length}}`);
      sigSpecies.push(...g);
    }
    const sig = ((signatureSpecies as any)[TrainerType[t]] ?? []).flat(1).map(root);
    const sigStart = sigs.length;
    sigs.push(...sig);
    trows.push(
      `    {${t}, ${cfg.speciesPools ? 1 : 0}, {${tiers.join(", ")}}, ${filter}, ${sigStart}, ${sig.length}, `
        + `${cfg.hasStaticParty ? 1 : 0}, ${cfg.useSameSeedForAllMembers ? 1 : 0}, ${cfg.getDerivedType()}, `
        + `${cfg.trainerTypeDouble ?? 0}, ${cfg.doubleOnly ? 1 : 0}, ${funcs}, ${groupStart}, ${groups.length}, ${mfilter}},`,
    );
  }
  const mfilterRows = mfilters.map(f => `{${rowOf(f.n)}, ${rowOf(f.p)}, ${f.start}, ${f.count}}`);
  const c = [
    "/* Generated by gen/dump-trainerspecies.test.ts from upstream's species registry, trainer configs and",
    " * signature species. Do not edit. */",
    '#include "pr/run.h"',
    "",
    `const pr_species_trainer_info pr_species_trainer[${all.length}] = {`,
    ...rows,
    "};",
    `const int pr_trainer_species_count = ${trows.length};`,
    `const pr_trainer_species pr_trainer_species_data[${trows.length}] = {`,
    ...trows,
    "};",
    `const int16_t pr_trainer_pool_entries[${Math.max(pools.length, 1)}] = {${pools.join(", ") || "0"}};`,
    `const uint16_t pr_trainer_signature_roots[${Math.max(sigs.length, 1)}] = {${sigs.join(", ") || "0"}};`,
    `const pr_signature_group pr_trainer_signature_groups[${Math.max(sigGroups.length, 1)}] = {${sigGroups.join(", ") || "{0, 0}"}};`,
    `const uint16_t pr_trainer_signature_species[${Math.max(sigSpecies.length, 1)}] = {${sigSpecies.join(", ") || "0"}};`,
    `const int pr_trainer_move_filter_count = ${mfilterRows.length};`,
    `const pr_trainer_move_filter pr_trainer_move_filters[${Math.max(mfilterRows.length, 1)}] = {${mfilterRows.join(", ") || "{0, 0, 0, 0}"}};`,
    `const uint16_t pr_trainer_move_filter_moves[${Math.max(mfilterMoves.length, 1)}] = {${mfilterMoves.join(", ") || "0"}};`,
    `const int pr_trainer_move_filter_move_count = ${mfilterMoves.length};`,
    `const int pr_trainer_filter_bytes = ${bytes};`,
    `const uint8_t pr_trainer_species_filters[${filters.length * bytes}] = {`,
    ...filters,
    "};",
    "",
  ];
  fs.writeFileSync(out, c.join("\n"));
  console.log("trainers", trows.length, "move-reading filters", mfilters.length, "pool entries", pools.length, "filters", filters.length, "signature", sigs.length);
});

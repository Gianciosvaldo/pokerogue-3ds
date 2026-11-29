/* The Moveset Randomizer's learnsets and starters, against upstream at 8555c08, through the real functions: Species.getLevelMoves (applyChallenges
 * LEVEL_UP_MOVESET), Pokemon.getLevelMoves (the level-up, relearn and prevolution lists the level-up, evolution and reward screens read) and
 * SelectStarterPhase.initBattle (STARTER_MODIFY: the randomizer's moveset and its STAB fallback, and Fresh Start first when both are on), in a real
 * Challenge Mode game mode on a random run seed.
 * Trace lines (whitespace separated):
 *   V 1 SEED N
 *   K n id...                        validMoveIds: the moves a roll can pick, in order
 *   C i seed value fresh             one case: the run seed, the Moveset Randomizer's value (0 off) and Fresh Start's
 *   Q species form n lvl:move...     species.getLevelMoves(form) of a random species and form
 *   B n before(c s0 s1 s2) | after   a party of n starters and the Phaser RNG around SelectStarterPhase.initBattle
 *   D root bits                      the root's unlocked egg moves (starterData.eggMoves), before the S lines
 *   S species form shiny variant female ability nature passive tera iv0..iv5 m0 m1 m2 m3   the starter handed over
 *   M id species form level nature abilityIndex ability passive gender luck tera hp stat0..5 iv0..5 m0..m3   the Pokemon initBattle made
 *   G k combo level n lvl:move:source...   member k at that level, getLevelMoves(combo): 0 {1, LEVEL_UP}, 1 {}, 2 {1, evo, prevo, relearn}, 3 {level, evo, relearn}
 *   Z                                end
 * GC_MSR_N=200 GC_MSR_SEED=777 GC_MSR_OUT=/abs/trace.txt, Node 22. */
import { BattleScene } from "#app/battle-scene";
import { getGameMode } from "#app/game-mode";
import { speciesEggMoves } from "#balance/egg-moves";
import { audioManager } from "#app/global-audio-manager";
import { speciesDataRegistry } from "#app/global-species-data-registry";
import { activeOverrides } from "#app/overrides";
import { Challenges } from "#enums/challenges";
import { allMoves } from "#data/data-lists";
import { MoveId } from "#enums/move-id";
import { GameModes } from "#enums/game-modes";
import { SpeciesId } from "#enums/species-id";
import { Pokemon } from "#field/pokemon";
import { SelectStarterPhase } from "#phases/select-starter-phase";
import { GameManager } from "#test/framework/game-manager";
import * as fs from "node:fs";
import Phaser from "phaser";
import { expect, it, vi } from "vitest";
import { getEnumValues } from "#utils/enums";
import { LearnMoveSituation } from "#enums/learn-move-situation";

const N = Number(process.env.GC_MSR_N ?? 200);
const SEED = Number(process.env.GC_MSR_SEED ?? 777);
const OUT = process.env.GC_MSR_OUT ?? "/tmp/moveset-randomizer.txt";
let seed = SEED;
const rnd = (n: number) => {
  seed = (Math.imul(seed, 1103515245) + 12345) >>> 0;
  return (seed >>> 8) % n;
};
const state = (r: any) => r.state().replace(/^!rnd,/, "").split(",").join(" ");
const ALNUM = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

it("native Moveset Randomizer learnsets and starters", async () => {
  expect(Number(process.versions.node.split(".")[0])).toBe(22);
  const native = BattleScene.prototype.randBattleSeedInt;
  const game = new GameManager(new Phaser.Game({ type: Phaser.HEADLESS }));
  game.override.battleStyle("single").startingWave(5);
  await game.classicMode.startBattle(SpeciesId.MEW);
  BattleScene.prototype.randBattleSeedInt = native;
  const scene: any = game.scene;
  const ids: number[] = speciesDataRegistry.getAllStarters().sort((a: number, b: number) => a - b);
  const all: number[] = speciesDataRegistry.getAllSpecies().map((s: any) => s.speciesId);
  for (const key of ["SHINY_OVERRIDE", "VARIANT_OVERRIDE", "NATURE_OVERRIDE", "IVS_OVERRIDE", "GENDER_OVERRIDE", "STARTER_SPECIES_OVERRIDE", "STARTER_FUSION_OVERRIDE", "STARTER_FUSION_SPECIES_OVERRIDE"])
    vi.spyOn(activeOverrides as any, key as any, "get").mockReturnValue(key === "STARTER_FUSION_OVERRIDE" ? false : (null as any));
  vi.spyOn(scene, "newBattle").mockImplementation((() => {}) as any);
  vi.spyOn(scene.arena, "init").mockImplementation((() => {}) as any);
  vi.spyOn(audioManager, "playBgm").mockImplementation((() => {}) as any);
  vi.spyOn(Pokemon.prototype, "loadAssets").mockResolvedValue(undefined as any);
  vi.spyOn(Pokemon.prototype, "updateInfo").mockResolvedValue(undefined as any);

  const valid = getEnumValues(MoveId).filter((m: number) => ![MoveId.NONE, MoveId.SPLASH, MoveId.HOLD_HANDS, MoveId.STRUGGLE].includes(m) && !allMoves[m].isUnimplemented);
  const lines: string[] = [`V 1 ${SEED} ${N}`, `K ${valid.length} ${valid.join(" ")}`];
  const cover = { fallback: 0, random: 0, freshAndRandom: 0, attackless: 0, smeargle: 0, forms: 0, partyChecked: 0 };
  const FORM_SPECIES = [SpeciesId.PIKACHU, SpeciesId.EEVEE, SpeciesId.ROTOM, SpeciesId.MELOETTA, SpeciesId.CHARIZARD, SpeciesId.ARCEUS, SpeciesId.OGERPON, SpeciesId.NECROZMA];

  for (let i = 0; i < N; i++) {
    const value = i % 6 === 0 ? 0 : 1 + rnd(2);
    const fresh = rnd(3) === 0 ? 1 + rnd(2) : 0;
    let runSeed = "";
    for (let c = 0; c < 24; c++) runSeed += ALNUM[rnd(ALNUM.length)];
    scene.seed = runSeed;
    scene.gameMode = getGameMode(GameModes.CHALLENGE);
    scene.gameMode.setChallengeValue(Challenges.MOVESET_RANDOMIZER, value);
    scene.gameMode.setChallengeValue(Challenges.FRESH_START, fresh);
    if (value) cover.random++;
    if (value && fresh) cover.freshAndRandom++;
    lines.push(`C ${i} ${runSeed} ${value} ${fresh}`);

    // species.getLevelMoves(form): any species, any form, Smeargle (the level in its offset) in most cases
    for (let q = 0; q < 12; q++) {
      const id = q === 0 && i % 2 === 0 ? SpeciesId.SMEARGLE : q === 1 ? FORM_SPECIES[rnd(FORM_SPECIES.length)] : all[rnd(all.length)];
      const species = speciesDataRegistry.getSpecies(id);
      const form = species.forms.length ? rnd(species.forms.length) : 0;
      const moves: [number, number][] = species.getLevelMoves(form);
      if (value && id === SpeciesId.SMEARGLE) cover.smeargle++;
      if (value && species.forms.length > 1) cover.forms++;
      lines.push(`Q ${id} ${form} ${moves.length} ${moves.map(([l, m]) => `${l}:${m}`).join(" ")}`);
    }

    // a party through SelectStarterPhase.initBattle (STARTER_MODIFY), the moves each member ends with
    const n = 1 + rnd(6);
    const starters: any[] = [];
    const eggs: string[] = [];
    const used = new Set<number>();
    while (starters.length < n) {
      const id = rnd(4) === 0 ? FORM_SPECIES[rnd(FORM_SPECIES.length)] : ids[rnd(ids.length)];
      if (used.has(id)) continue;
      used.add(id);
      const species = speciesDataRegistry.getSpecies(id);
      const formIndex = species.forms.length ? (rnd(2) ? rnd(species.forms.length) : 0) : 0;
      scene.gameData.dexData[id].caughtAttr = 1n | 16n | (128n << BigInt(formIndex));
      // a handed-over moveset: in two cases out of three the species' real level 1-5 moves (what the starter select offers; the randomizer makes
      // them invalid), else moves its randomized learnset (or an unlocked egg move) holds, which tryPopulateMoveset accepts
      const root = species.getRootSpeciesId();
      const eggBits = Object.hasOwn(speciesEggMoves, root) ? rnd(16) : 0;
      scene.gameData.starterData[root].eggMoves = eggBits;
      eggs.push(`D ${root} ${eggBits}`);
      const real = rnd(3) !== 0;
      const pool: number[] = (real ? speciesDataRegistry.getLevelMoves(id, formIndex) : species.getLevelMoves(formIndex))
        .filter(([l]: [number, number]) => l >= 1 && l <= 5).map(([, m]: [number, number]) => m);
      if (!real && eggBits) for (let e = 0; e < 4; e++) if (eggBits & (1 << e)) pool.push((speciesEggMoves as any)[root][e]);
      const moveset: number[] = [];
      const want = 1 + rnd(4);
      for (let t = 0; t < 12 && moveset.length < want && pool.length; t++) {
        const m = pool[rnd(pool.length)];
        if (!moveset.includes(m)) moveset.push(m);
      }
      starters.push({
        speciesId: id, shiny: false, variant: 0, formIndex, female: species.malePercent !== null && rnd(2) === 1,
        abilityIndex: species.abilityHidden && rnd(2) === 0 ? 2 : species.ability2 === species.ability1 ? 0 : rnd(2),
        passive: false, nature: rnd(25), pokerus: false, ivs: [0, 0, 0, 0, 0, 0].map(() => rnd(32)), moveset,
        teraType: rnd(3) === 0 ? null : species.type1,
      });
    }
    scene.modifiers = [];
    scene.party = [];
    scene.currentBattle = null;
    Phaser.Math.RND.sow([`moveset-randomizer-${SEED}-${i}`]);
    const before = state(Phaser.Math.RND);
    const given = starters.map(s => ({ ivs: [...s.ivs] }));
    new SelectStarterPhase().initBattle(starters);
    await new Promise(r => setTimeout(r, 0));
    const after = state(Phaser.Math.RND);
    await scene.updatePartyForModifiers(scene.getPlayerParty(), true);
    const party = scene.getPlayerParty();
    expect(party).toHaveLength(n);
    lines.push(`B ${n} ${before} | ${after}`);
    lines.push(...eggs);
    const glines: string[] = [];
    for (let k = 0; k < n; k++) {
      const s = starters[k];
      const p = party[k];
      lines.push(`S ${s.speciesId} ${s.formIndex} 0 0 ${+s.female} ${s.abilityIndex} ${s.nature} 0 ${s.teraType ?? -1} ${given[k].ivs.join(" ")} ${[0, 1, 2, 3].map(j => s.moveset[j] ?? 0).join(" ")}`);
      const pm = [0, 1, 2, 3].map(j => p.getMoveset()[j]?.moveId ?? 0);
      lines.push(`M ${p.id} ${p.species.speciesId} ${p.formIndex} ${p.level} ${p.nature} ${p.abilityIndex} ${p.getAbility(true).id} ${+!!p.passive} ${p.gender} ${p.luck} ${p.teraType} ${p.hp} ${p.stats.join(" ")} ${p.ivs.join(" ")} ${pm.join(" ")}`);
      if (value && !fresh && !p.getLevelMoves({ startingLevel: 1, learnSituation: LearnMoveSituation.LEVEL_UP }).slice(0, 3).some(([, m]: [number, number]) => allMoves[m].is("AttackMove"))) cover.fallback++;
      if (value && !fresh && !p.moveset.some((pmv: any) => pmv.getMove().is("AttackMove"))) cover.attackless++;
      cover.partyChecked++;
      // the lists the level-up, evolution and reward screens read, at a random level
      p.level = 1 + rnd(70);
      const combos: any[] = [
        { startingLevel: 1, learnSituation: LearnMoveSituation.LEVEL_UP },
        {},
        { startingLevel: 1, includeEvolutionMoves: true, includePrevolutionMoves: true, includeRelearnerMoves: true },
        { startingLevel: p.level, includeEvolutionMoves: true, includeRelearnerMoves: true },
      ];
      combos.forEach((combo, c) => {
        const rows: [number, number, number][] = p.getLevelMoves(combo);
        glines.push(`G ${k} ${c} ${p.level} ${rows.length} ${rows.map(([l, m, src]) => `${l}:${m}:${src}`).join(" ")}`);
      });
    }
    lines.push(...glines);
  }
  lines.push("Z");
  fs.writeFileSync(OUT, `${lines.join("\n")}\n`);
  console.log(JSON.stringify(cover));
  expect(cover.random).toBeGreaterThan(0);
  if (N >= 200) expect(cover.fallback).toBeGreaterThan(0);
});

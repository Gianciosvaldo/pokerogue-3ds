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
 *   T species form fspecies fform n tm...   getCompatibleTms() of a Pokemon of that species and form (fspecies 0: no fusion), its Set in order
 *   H species form n tm...           what an enemy species' getTms(formKey) is once ENEMY_TM_COMPATIBILITY is applied
 *   W tier n lvl0..lvlN c s0 s1 s2 | move c s0 s1 s2   the TM generator (TM_COMMON/GREAT/ULTRA = tier 0/1/2) for the case's party at those levels: the Phaser RNG
 *                                    state before, the TM it picked (0 for null) and the state after
 *   E id species form level gender nature friendship fspecies fform fgender n m0..mN | target fusion   getEvolution() of a Pokemon (target 0: none)
 *   X id TYPE n m0 m1 m2 m3          the moveset ME_MOVESET_MODIFY leaves on an enemy Pokemon of that id in the encounter of that type (its enum name), from [1 2 3 4]
 *   Z                                end
 * GC_MSR_N=200 GC_MSR_SEED=777 GC_MSR_OUT=/abs/trace.txt, Node 22. */
import { BattleScene } from "#app/battle-scene";
import { getGameMode } from "#app/game-mode";
import { speciesEggMoves } from "#balance/egg-moves";
import { audioManager } from "#app/global-audio-manager";
import { speciesDataRegistry } from "#app/global-species-data-registry";
import { activeOverrides } from "#app/overrides";
import { Challenges } from "#enums/challenges";
import { ChallengeType } from "#enums/challenge-type";
import { applyChallenges } from "#utils/challenge-utils";
import { modifierTypes } from "#data/data-lists";
import { MysteryEncounterType } from "#enums/mystery-encounter-type";
import { FusionSpeciesFormEvolution } from "#balance/pokemon-evolutions";
import { EvoCondKey } from "#balance/pokemon-evolutions";
import { allMoves } from "#data/data-lists";
import { MoveId } from "#enums/move-id";
import { PokemonMove } from "#moves/pokemon-move";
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
  const cover = { tms: 0, tmDraws: 0, evolutions: 0, me: 0, fallback: 0, random: 0, freshAndRandom: 0, attackless: 0, smeargle: 0, forms: 0, partyChecked: 0 };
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

    // PLAYER_TM_COMPATIBILITY: getCompatibleTms() of a Pokemon of any species and form, with a fusion in two cases out of five
    const keep = (p: any) => ({ species: p.species, formIndex: p.formIndex, fusionSpecies: p.fusionSpecies, fusionFormIndex: p.fusionFormIndex });
    const host: any = party[0];
    const saved = keep(host);
    for (let q = 0; q < 10; q++) {
      const id = q < 2 ? FORM_SPECIES[rnd(FORM_SPECIES.length)] : all[rnd(all.length)];
      const species = speciesDataRegistry.getSpecies(id);
      const form = species.forms.length ? rnd(species.forms.length) : 0;
      let fid = 0, fform = 0;
      host.species = species;
      host.formIndex = form;
      host.fusionSpecies = null;
      if (rnd(5) < 2) {
        fid = all[rnd(all.length)];
        const fs = speciesDataRegistry.getSpecies(fid);
        fform = fs.forms.length ? rnd(fs.forms.length) : 0;
        host.fusionSpecies = fs;
        host.fusionFormIndex = fform;
      }
      const tms: number[] = host.getCompatibleTms(false, false, false);
      if (value && tms.length) cover.tms++;
      lines.push(`T ${id} ${form} ${fid} ${fform} ${tms.length} ${tms.join(" ")}`);
    }
    host.species = saved.species;
    host.formIndex = saved.formIndex;
    host.fusionSpecies = saved.fusionSpecies;
    host.fusionFormIndex = saved.fusionFormIndex;

    // ENEMY_TM_COMPATIBILITY: species.getTms(formKey), the way getTmPoolForSpecies reads it
    for (let q = 0; q < 8; q++) {
      const id = all[rnd(all.length)];
      const species = speciesDataRegistry.getSpecies(id);
      const form = species.forms.length ? rnd(species.forms.length) : 0;
      const tms: number[] = species.getTms(species.forms[form]?.formKey ?? "");
      applyChallenges(ChallengeType.ENEMY_TM_COMPATIBILITY, species, tms);
      lines.push(`H ${id} ${form} ${tms.length} ${tms.join(" ")}`);
    }

    // the TM generators for the party (getCompatibleTms(true, true, true) of each member, then randSeedInt)
    for (let t = 0; t < 4; t++) {
      const tier = t % 3;
      const levels = party.map(() => 1 + rnd(100));
      party.forEach((p: any, k: number) => { p.level = levels[k]; });
      Phaser.Math.RND.sow([`tm-${SEED}-${i}-${t}`]);
      const rb = state(Phaser.Math.RND);
      const gen: any = [modifierTypes.TM_COMMON, modifierTypes.TM_GREAT, modifierTypes.TM_ULTRA][tier]();
      const type = gen.generateType(party);
      const ra = state(Phaser.Math.RND);
      if (value && type) cover.tmDraws++;
      lines.push(`W ${tier} ${n} ${levels.join(" ")} ${rb} | ${type ? type.moveId : 0} ${ra}`);
    }

    // MODIFY_EVOLUTIONS: getEvolution() of Pokemon whose evolutions ask for nothing but a move, a Tyrogue move, friendship, a gender, a nature or a move type
    const okKeys = new Set<number>([EvoCondKey.MOVE, EvoCondKey.TYROGUE, EvoCondKey.FRIENDSHIP, EvoCondKey.GENDER, EvoCondKey.NATURE, EvoCondKey.MOVE_TYPE]);
    const evoSpecies = all.filter((id: number) => speciesDataRegistry.hasEvolutions(id)
      && speciesDataRegistry.getEvolutions(id).every((e: any) => (e.condition?.data ?? []).every((c: any) => okKeys.has(c.key))));
    const moveEvo = evoSpecies.filter((id: number) => speciesDataRegistry.getEvolutions(id).some((e: any) => (e.condition?.data ?? []).some((c: any) => c.key === EvoCondKey.MOVE)));
    const anyMoves = getEnumValues(MoveId).filter((m: number) => m > 0);
    // Dipplin (the one level 1 evolution that asks for a move) at both sides of 50, with and without Dragon Cheer
    const DIPPLIN_AT = [49, 50, 51, 50];
    // the fusion's own evolutions (FusionSpeciesFormEvolution): a Pokemon with no evolution of its own, fused with one whose evolution asks for a move, and with Dipplin (q 18..23)
    const noEvo = all.filter((id: number) => !speciesDataRegistry.hasEvolutions(id));
    for (let q = 0; q < 24; q++) {
      const fusionCase = q >= 18;
      const fusionId = fusionCase ? (q >= 20 ? SpeciesId.DIPPLIN : moveEvo[rnd(moveEvo.length)]) : 0;
      const id = fusionCase ? noEvo[rnd(noEvo.length)] : q >= 14 ? SpeciesId.DIPPLIN : q < 3 ? SpeciesId.TYROGUE : q < 9 ? moveEvo[rnd(moveEvo.length)] : evoSpecies[rnd(evoSpecies.length)];
      const species = speciesDataRegistry.getSpecies(id);
      const evos: any[] = speciesDataRegistry.getEvolutions(fusionCase ? fusionId : id);
      const form = species.forms.length ? rnd(species.forms.length) : 0;
      // around the level an evolution asks for half of the time, so both sides of it are seen
      const asked = evos[rnd(evos.length)].level;
      const dq = fusionCase ? q - 20 : q - 14;   // Dipplin's case number (0..3)
      const dipplin = fusionCase ? q >= 20 : q >= 14;
      const level = dipplin ? DIPPLIN_AT[dq] : rnd(2) ? Math.max(1, asked + rnd(7) - 3) : (q % 5 === 0 ? 50 + rnd(3) - 1 : 1 + rnd(100));
      const moves: number[] = [];
      for (const e of evos) for (const c of e.condition?.data ?? []) {
        if ((c.key === EvoCondKey.MOVE || c.key === EvoCondKey.TYROGUE) && rnd(3) === 0) moves.push(c.move);
      }
      if (dipplin && dq !== 3 && !moves.includes(MoveId.DRAGON_CHEER)) moves.push(MoveId.DRAGON_CHEER);
      if (dipplin && dq === 3) moves.length = 0;
      if (id === SpeciesId.TYROGUE && rnd(3) === 0) moves.push([MoveId.LOW_SWEEP, MoveId.MACH_PUNCH, MoveId.RAPID_SPIN, MoveId.TACKLE][rnd(4)]);
      for (let k = rnd(3); k > 0; k--) moves.push(anyMoves[rnd(anyMoves.length)]);
      const known = [...new Set(moves)].slice(0, 4);
      const gender = rnd(2);
      const nature = rnd(25);
      const friendship = rnd(2) ? 255 : rnd(255);
      let fid = 0, fform = 0, fgender = 0;
      host.species = species;
      host.formIndex = form;
      host.fusionSpecies = null;
      if (fusionCase || rnd(4) === 0) {
        fid = fusionCase ? fusionId : evoSpecies[rnd(evoSpecies.length)];
        const fs = speciesDataRegistry.getSpecies(fid);
        fform = fs.forms.length ? rnd(fs.forms.length) : 0;
        fgender = rnd(2);
        host.fusionSpecies = fs;
        host.fusionFormIndex = fform;
        host.fusionGender = fgender;
      }
      const pid = rnd(2) ? rnd(2147483647) : 2147483648 + rnd(2147483647);
      host.id = pid;
      host.level = level;
      host.gender = gender;
      host.nature = nature;
      host.friendship = friendship;
      host.moveset = known.map(m => new PokemonMove(m));
      const evo = host.getEvolution();
      if (value && evo) cover.evolutions++;
      lines.push(`E ${pid} ${id} ${form} ${level} ${gender} ${nature} ${friendship} ${fid} ${fform} ${fgender} ${known.length} ${known.join(" ")} | ${evo ? evo.speciesId : 0} ${evo instanceof FusionSpeciesFormEvolution ? 1 : 0}`);
    }
    host.species = saved.species;
    host.formIndex = saved.formIndex;
    host.fusionSpecies = saved.fusionSpecies;
    host.fusionFormIndex = saved.fusionFormIndex;

    // ME_MOVESET_MODIFY: the seven encounters that apply it, and two that do not
    const encounters = [MysteryEncounterType.ABSOLUTE_AVARICE, MysteryEncounterType.CLOWNING_AROUND, MysteryEncounterType.MYSTERIOUS_CHEST,
      MysteryEncounterType.THE_EXPERT_POKEMON_BREEDER, MysteryEncounterType.THE_STRONG_STUFF, MysteryEncounterType.THE_WINSTRATE_CHALLENGE,
      MysteryEncounterType.TRASH_TO_TREASURE, MysteryEncounterType.FIGHT_OR_FLIGHT, MysteryEncounterType.SAFARI_ZONE];
    for (let q = 0; q < 12; q++) {
      const type = encounters[q % encounters.length];
      const pid = rnd(2) ? rnd(2147483647) : 2147483648 + rnd(2147483647);
      const fake: any = { id: pid, moveset: [1, 2, 3, 4].map(m => new PokemonMove(m)), summonData: {} };
      scene.currentBattle = { mysteryEncounter: { encounterType: type } };
      applyChallenges(ChallengeType.ME_MOVESET_MODIFY, fake);
      const moves = fake.moveset.map((m: any) => m.moveId);
      if (value && type !== MysteryEncounterType.FIGHT_OR_FLIGHT && type !== MysteryEncounterType.SAFARI_ZONE) cover.me++;
      lines.push(`X ${pid} ${MysteryEncounterType[type]} ${moves.length} ${moves.join(" ")}`);
    }
    scene.currentBattle = null;
  }
  lines.push("Z");
  fs.writeFileSync(OUT, `${lines.join("\n")}\n`);
  console.log(JSON.stringify(cover));
  expect(cover.random).toBeGreaterThan(0);
  if (N >= 100) for (const k of ["tms", "tmDraws", "evolutions", "me"] as const) expect(cover[k]).toBeGreaterThan(0);
  if (N >= 200) expect(cover.fallback).toBeGreaterThan(0);
});

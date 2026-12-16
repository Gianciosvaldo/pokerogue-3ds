/* The Ability Randomizer, against upstream (8555c08 + battle-core/tools/ability-randomizer-overlay-1.12.3.0.patch), through the real functions:
 * PokemonSpeciesForm.getAbility and PokemonSpecies.getPassiveAbility (applyChallenges SPECIES_ABILITY_MODIFY / PASSIVE_ABILITY_MODIFY),
 * Pokemon.getAbility / getPassiveAbility (fusions, the NONE fallback), GameData.getSpeciesStarterValue (STARTER_COST) and
 * SelectStarterPhase.initBattle followed by updatePartyForModifiers, in a real Challenge Mode game mode on a random run seed.
 * Trace lines (whitespace separated):
 *   V 1 SEED N
 *   K n id...                        the abilities a roll can pick, in order
 *   C i seed value fresh             one case: the run seed, the Ability Randomizer's value (0 off) and Fresh Start's
 *   A species form idx ability       species.forms[form].getAbility(idx)  (the species' own at form 0 without forms)
 *   P species form passive           species.getPassiveAbility(form)
 *   H species form aidx fspecies fform faidx ability base passive   Pokemon.getAbility(), getAbility(true), getPassiveAbility() of a Pokemon
 *                                    set to that species, form and ability index and (fspecies 0: none) that fusion
 *   Q species reduction cost         gameData.getSpeciesStarterValue(species, reduction)
 *   B n before(c s0 s1 s2) | after   a party of n starters and the Phaser RNG around SelectStarterPhase.initBattle
 *   S species form shiny variant female abilityIndex nature passive tera iv0..iv5 m0 m1 m2 m3   a starter handed over (the IVs the party ended with)
 *   M id species form level nature abilityIndex ability passive hp stat0..5   the Pokemon initBattle made (ability: getAbility(true))
 *   Z                                end
 * GC_ABR_N=100 GC_ABR_SEED=777 GC_ABR_OUT=/abs/trace.txt, Node 22. */
import { BattleScene } from "#app/battle-scene";
import { getGameMode } from "#app/game-mode";
import { audioManager } from "#app/global-audio-manager";
import { speciesDataRegistry } from "#app/global-species-data-registry";
import { activeOverrides } from "#app/overrides";
import { Challenges } from "#enums/challenges";
import { GameModes } from "#enums/game-modes";
import { SpeciesId } from "#enums/species-id";
import { AbilityId } from "#enums/ability-id";
import { allAbilities } from "#data/data-lists";
import { Pokemon } from "#field/pokemon";
import { SelectStarterPhase } from "#phases/select-starter-phase";
import { GameManager } from "#test/framework/game-manager";
import { getEnumValues } from "#utils/enums";
import * as fs from "node:fs";
import Phaser from "phaser";
import { expect, it, vi } from "vitest";

const N = Number(process.env.GC_ABR_N ?? 100);
const SEED = Number(process.env.GC_ABR_SEED ?? 777);
const OUT = process.env.GC_ABR_OUT ?? "/tmp/ability-randomizer.txt";
let seed = SEED;
const rnd = (n: number) => {
  seed = (Math.imul(seed, 1103515245) + 12345) >>> 0;
  return (seed >>> 8) % n;
};
const state = (r: any) => r.state().replace(/^!rnd,/, "").split(",").join(" ");
const ALNUM = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

it("native Ability Randomizer", async () => {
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

  // the list the challenge builds: every AbilityId but NONE, Commander, the form-change and the negative abilities, and the unimplemented
  const exclude = [AbilityId.NONE, AbilityId.COMMANDER, AbilityId.DISGUISE, AbilityId.FORECAST, AbilityId.GULP_MISSILE, AbilityId.HUNGER_SWITCH,
    AbilityId.ICE_FACE, AbilityId.MULTITYPE, AbilityId.POWER_CONSTRUCT, AbilityId.RKS_SYSTEM, AbilityId.SCHOOLING, AbilityId.SHIELDS_DOWN,
    AbilityId.STANCE_CHANGE, AbilityId.TERA_SHIFT, AbilityId.ZEN_MODE, AbilityId.ZERO_TO_HERO, AbilityId.DEFEATIST, AbilityId.KLUTZ,
    AbilityId.NORMALIZE, AbilityId.SLOW_START, AbilityId.STALL, AbilityId.TRUANT, AbilityId.WIMP_OUT];
  const valid = getEnumValues(AbilityId).filter((a: number) => !exclude.includes(a) && !(allAbilities[a] as any).unimplemented);
  const lines: string[] = [`V 1 ${SEED} ${N}`, `K ${valid.length} ${valid.join(" ")}`];
  const cover = { random: 0, lite: 0, passives: 0, exceptions: 0, fusions: 0, costs: 0, party: 0, wonderGuard: 0 };
  // the abilities value 3 keeps (upstream 1.12.3.0: Shields Down too, 13f1139f0)
  const KEPT = [AbilityId.SCHOOLING, AbilityId.POWER_CONSTRUCT, AbilityId.BATTLE_BOND, AbilityId.DISGUISE, AbilityId.ICE_FACE, AbilityId.SHIELDS_DOWN,
    AbilityId.ZERO_TO_HERO, AbilityId.TERA_SHIFT, AbilityId.TERA_SHELL, AbilityId.TERAFORM_ZERO];
  // every (species, form, slot) whose own ability is one of them, in a fixed order: value 3 cases walk through this list so none is left to chance
  const keepers: [number, number, number][] = [];
  for (const id of all) {
    const sp = speciesDataRegistry.getSpecies(id);
    const n = sp.forms.length || 1;
    for (let f = 0; f < n; f++) {
      const t: any = sp.forms.length ? sp.forms[f] : sp;
      [t.ability1, t.ability2, t.abilityHidden].forEach((ab: number, slot: number) => { if (KEPT.includes(ab)) keepers.push([id, f, slot]); });
    }
  }
  let keeperAt = 0;
  const FORM_SPECIES = [SpeciesId.PIKACHU, SpeciesId.EEVEE, SpeciesId.ROTOM, SpeciesId.MELOETTA, SpeciesId.CHARIZARD, SpeciesId.ARCEUS, SpeciesId.OGERPON,
    SpeciesId.NECROZMA, SpeciesId.PALAFIN, SpeciesId.GRENINJA, SpeciesId.TERAPAGOS, SpeciesId.ZYGARDE, SpeciesId.MINIOR, SpeciesId.WISHIWASHI];
  const COSTED = [SpeciesId.NINCADA, SpeciesId.MEDITITE, SpeciesId.AZURILL, SpeciesId.DEWPIDER, SpeciesId.ARCHEN, SpeciesId.SLAKOTH, SpeciesId.REGIGIGAS];
  const phaseManager: any = scene.phaseManager;

  for (let i = 0; i < N; i++) {
    const value = i % 5 === 0 ? 0 : 1 + rnd(3);
    let runSeed = "";
    for (let c = 0; c < 24; c++) runSeed += ALNUM[rnd(ALNUM.length)];
    scene.seed = runSeed;
    scene.gameMode = getGameMode(GameModes.CHALLENGE);
    scene.gameMode.setChallengeValue(Challenges.ABILITY_RANDOMIZER, value);
    // Fresh Start adds the stored value reduction to the cost (1e55f5b74), so the randomizer's cost change is applied with it on too
    const fresh = rnd(4) === 0 ? 1 + rnd(2) : 0;
    scene.gameMode.setChallengeValue(Challenges.FRESH_START, fresh);
    if (value) cover.random++;
    if (value === 3) cover.lite++;
    if (value >= 2) cover.passives++;
    lines.push(`C ${i} ${runSeed} ${value} ${fresh}`);

    // the species-level functions: any species and form, any ability slot (an empty one included)
    for (let q = 0; q < 40; q++) {
      const id = q < 6 ? FORM_SPECIES[rnd(FORM_SPECIES.length)] : all[rnd(all.length)];
      const species = speciesDataRegistry.getSpecies(id);
      const form = species.forms.length ? rnd(species.forms.length) : 0;
      const target: any = species.forms.length ? species.forms[form] : species;
      const idx = rnd(3);
      const a = target.getAbility(idx);
      lines.push(`A ${id} ${form} ${idx} ${a}`);
      if (value === 3 && KEPT.includes(a)) cover.exceptions++;
      const pid = species.getPassiveAbility(form);
      lines.push(`P ${id} ${form} ${pid}`);
    }

    if (value === 3) {
      for (let q = 0; q < 6; q++) {
        const [id, form, idx] = keepers[keeperAt++ % keepers.length];
        const species = speciesDataRegistry.getSpecies(id);
        const target: any = species.forms.length ? species.forms[form] : species;
        lines.push(`A ${id} ${form} ${idx} ${target.getAbility(idx)}`);
        lines.push(`P ${id} ${form} ${species.getPassiveAbility(form)}`);
        cover.exceptions++;
      }
    }

    // STARTER_COST: the seven species the challenge re-prices and others, with a candy reduction of 0 to 2
    for (let q = 0; q < 10; q++) {
      const id = q < 7 ? COSTED[q] : ids[rnd(ids.length)];
      const reduction = rnd(3);
      scene.gameData.starterData[id].valueReduction = reduction;   // Fresh Start adds the stored reduction back, getSpeciesStarterValue takes it as its default
      const cost = scene.gameData.getSpeciesStarterValue(id, reduction);
      cover.costs++;
      lines.push(`Q ${id} ${reduction} ${cost}`);
    }

    // a party through SelectStarterPhase.initBattle (the current phase is that one while it runs), then the modifiers' update
    const n = 1 + rnd(6);
    const starters: any[] = [];
    const used = new Set<number>();
    while (starters.length < n) {
      const id = rnd(4) === 0 ? FORM_SPECIES[rnd(FORM_SPECIES.length)] : ids[rnd(ids.length)];
      if (used.has(id)) continue;
      used.add(id);
      const species = speciesDataRegistry.getSpecies(id);
      const formIndex = species.forms.length ? (rnd(2) ? rnd(species.forms.length) : 0) : 0;
      scene.gameData.dexData[id].caughtAttr = 1n | 16n | (128n << BigInt(formIndex));
      starters.push({
        speciesId: id, shiny: false, variant: 0, formIndex, female: species.malePercent !== null && rnd(2) === 1,
        abilityIndex: species.abilityHidden && rnd(2) === 0 ? 2 : species.ability2 === species.ability1 ? 0 : rnd(2),
        passive: rnd(2) === 0, nature: rnd(25), pokerus: false, ivs: [0, 0, 0, 0, 0, 0].map(() => rnd(32)), moveset: [] as number[],
        teraType: rnd(3) === 0 ? null : species.type1,
      });
      // a handed-over moveset: the species' real level 1-5 moves, as the starter select offers them
      const pool: number[] = speciesDataRegistry.getLevelMoves(id, formIndex).filter(([l]: [number, number]) => l >= 1 && l <= 5).map(([, m]: [number, number]) => m);
      const want = 1 + rnd(4);
      for (let t = 0; t < 12 && starters[starters.length - 1].moveset.length < want && pool.length; t++) {
        const m = pool[rnd(pool.length)];
        if (!starters[starters.length - 1].moveset.includes(m)) starters[starters.length - 1].moveset.push(m);
      }
    }
    scene.modifiers = [];
    scene.party = [];
    scene.currentBattle = null;
    Phaser.Math.RND.sow([`ability-randomizer-${SEED}-${i}`]);
    const before = state(Phaser.Math.RND);
    const given = starters.map(st => ({ ivs: [...st.ivs] }));
    const inPhase = vi.spyOn(phaseManager, "getCurrentPhase").mockReturnValue({ is: (name: string) => name === "SelectStarterPhase" } as any);
    new SelectStarterPhase().initBattle(starters);
    await new Promise(r => setTimeout(r, 0));
    inPhase.mockRestore();
    const after = state(Phaser.Math.RND);
    await scene.updatePartyForModifiers(scene.getPlayerParty(), true);
    const party = scene.getPlayerParty();
    expect(party).toHaveLength(n);
    lines.push(`B ${n} ${before} | ${after}`);
    for (let k = 0; k < n; k++) {
      const st = starters[k];
      lines.push(`S ${st.speciesId} ${st.formIndex} 0 0 ${+st.female} ${st.abilityIndex} ${st.nature} ${+st.passive} ${st.teraType ?? -1} ${given[k].ivs.join(" ")} ${[0, 1, 2, 3].map(j => st.moveset[j] ?? 0).join(" ")}`);
    }
    for (const p of party) {
      lines.push(`M ${p.id} ${p.species.speciesId} ${p.formIndex} ${p.level} ${p.nature} ${p.abilityIndex} ${p.getAbility(true).id} ${p.getPassiveAbility().id} ${p.hp} ${p.stats.join(" ")}`);
      cover.party++;
      if (p.getAbility(true).id === AbilityId.WONDER_GUARD) cover.wonderGuard++;
    }

    // Pokemon.getAbility / getPassiveAbility on a Pokemon set to any species, form, ability index and fusion
    const host: any = party[0];
    const keep = { species: host.species, formIndex: host.formIndex, abilityIndex: host.abilityIndex, fusionSpecies: host.fusionSpecies,
      fusionFormIndex: host.fusionFormIndex, fusionAbilityIndex: host.fusionAbilityIndex };
    for (let q = 0; q < 16; q++) {
      const id = q < 3 ? FORM_SPECIES[rnd(FORM_SPECIES.length)] : all[rnd(all.length)];
      const species = speciesDataRegistry.getSpecies(id);
      const form = species.forms.length ? rnd(species.forms.length) : 0;
      const aidx = rnd(3);
      host.species = species;
      host.formIndex = form;
      host.abilityIndex = aidx;
      host.fusionSpecies = null;
      host.fusionFormIndex = 0;
      host.fusionAbilityIndex = 0;
      let fid = 0, fform = 0, faidx = 0;
      if (rnd(3) === 0) {
        fid = all[rnd(all.length)];
        const fsp = speciesDataRegistry.getSpecies(fid);
        fform = fsp.forms.length ? rnd(fsp.forms.length) : 0;
        faidx = rnd(3);
        host.fusionSpecies = fsp;
        host.fusionFormIndex = fform;
        host.fusionAbilityIndex = faidx;
        cover.fusions++;
      }
      lines.push(`H ${id} ${form} ${aidx} ${fid} ${fform} ${faidx} ${host.getAbility().id} ${host.getAbility(true).id} ${host.getPassiveAbility().id}`);
    }
    Object.assign(host, keep);
  }
  lines.push("Z");
  console.log("coverage", JSON.stringify(cover));
  fs.writeFileSync(OUT, `${lines.join("\n")}\n`);
});

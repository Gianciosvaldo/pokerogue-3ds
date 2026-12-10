/* The start of a Daily Run, against upstream at 8555c08: the real TitlePhase.initDailyRun, run on a headless scene for each seed.
 *   scene.setSeed / resetSeed, the starting money, getDailyRunStarters() (its starters are built, and thrown away, on the offset-0 RNG:
 *   each one's constructor makes its moveset there, because a Daily Run's Pokemon do), one addPlayerPokemon per starter on the wave-0 RNG,
 *   regenerateModifierPoolThresholds(party, DAILY_STARTER), getDailyRunStarterModifiers(party), the fixed starting items, updateModifiers,
 *   then getStartingBiome() (its roll comes after all of that), newArena(biome) and newBattle().
 * The harness stubs what is only presentation or a file: assets, the music, the save slot window (it answers slot 0), newBattle, arena.init and
 * the TitlePhase's own end(). Nothing else is replaced: the Pokemon, the item pools and the generators are upstream's.
 *
 * Trace lines (whitespace separated):
 *   V 1 SEED N
 *   D i seed trainerId secretId                   one case: the seed string initDailyRun was given and the save's two ids
 *   B biome money c s0 s1 s2                      the biome newArena was asked for, the money, and the Phaser RNG at that moment
 *   P k species form level abilityIndex ability nature gender shiny variant luck tera id hp stat0..5 iv0..5 m0..m3 pp0..pp3
 *                                                 party member k after updateModifiers (the stats upstream calculates at the first battle)
 *   I owner key arg stack tier                         each modifier in the order scene.modifiers holds them: owner = the party index of the Pokemon
 *                                                 that holds it (-1: the player's own item), arg = the item's one argument (BerryType, Stat, PokemonType; -1: none)
 *   S sessions                                    gameStats.dailyRunSessionsPlayed after the start
 * GC_DAILY_N=200 GC_DAILY_SEED=777 GC_DAILY_OUT=/abs/trace.txt, Node 22 (GC_DAILY_SEEDS=a,b,c: these seeds in turn instead, to look at one). */
import { pokerogueApi } from "#api/api";
import { audioManager } from "#app/global-audio-manager";
import { activeOverrides } from "#app/overrides";
import { MoveId } from "#enums/move-id";
import { SpeciesId } from "#enums/species-id";
import { Pokemon } from "#field/pokemon";
import { TitlePhase } from "#phases/title-phase";
import { GameManager } from "#test/framework/game-manager";
import * as fs from "node:fs";
import Phaser from "phaser";
import { expect, it, vi } from "vitest";

const N = Number(process.env.GC_DAILY_N ?? 200);
const SEED = Number(process.env.GC_DAILY_SEED ?? 777);
const OUT = process.env.GC_DAILY_OUT ?? "/tmp/daily-start.txt";
let seed = SEED;
const rnd = (n: number) => {
  seed = (Math.imul(seed, 1103515245) + 12345) >>> 0;
  return (seed >>> 8) % n;
};
const state = () => Phaser.Math.RND.state().split(",").slice(1).join(" ");

it("native Daily Run start", async () => {
  expect(Number(process.versions.node.split(".")[0])).toBe(22);
  const game = new GameManager(new Phaser.Game({ type: Phaser.HEADLESS }));
  game.override.battleStyle("single").startingWave(1).enemySpecies(SpeciesId.MAGIKARP).enemyMoveset(MoveId.SPLASH);
  await game.classicMode.startBattle(SpeciesId.BULBASAUR);
  const scene: any = game.scene;
  // every override goes back to its declared default (a fresh DefaultOverrides): a Daily Run is made from its seed alone. Not null for all of them: ABILITY_OVERRIDE
  // and PASSIVE_ABILITY_OVERRIDE default to AbilityId.NONE and the code compares with !== NONE, the lists default to [], the money and the level to 0.
  const fresh: any = new (activeOverrides as any).constructor();
  for (const key of Object.getOwnPropertyNames(fresh)) vi.spyOn(activeOverrides as any, key as any, "get").mockReturnValue(fresh[key]);
  vi.spyOn(Pokemon.prototype, "loadAssets").mockResolvedValue(undefined as any);
  vi.spyOn(audioManager, "playBgm").mockImplementation((() => {}) as any);
  vi.spyOn(scene, "loadBiomeAssets").mockResolvedValue(undefined as any);
  vi.spyOn(scene, "newBattle").mockImplementation((() => {}) as any);
  vi.spyOn(scene.arena, "init").mockImplementation((() => {}) as any);
  vi.spyOn(scene.ui, "setMode").mockImplementation(((_mode: any, _ui: any, cb: any) => {
    if (typeof cb === "function") cb(0);
    return Promise.resolve();
  }) as any);
  let wanted = "";
  vi.spyOn(pokerogueApi.daily, "getSeed").mockImplementation((async () => wanted) as any);
  let arena: { biome: number; rng: string } | null = null;
  vi.spyOn(scene, "newArena").mockImplementation(((biome: number) => {
    arena = { biome, rng: state() };
  }) as any);
  let ended: (() => void) | null = null;
  vi.spyOn(Object.getPrototypeOf(TitlePhase.prototype), "end").mockImplementation((() => {
    ended?.();
  }) as any);

  const lines: string[] = [`V 1 ${SEED} ${N}`];
  const cover = { dates: 0, random: 0, shiny: 0, genderless: 0, twoTypes: 0, stacked: 0, lost: 0, boosters: 0, attackBoosters: 0, berries: 0 };
  const date0 = Date.UTC(2024, 0, 1);
  for (let i = 0; i < N; i++) {
    // an offline run's seed is btoa of the UTC date; a server's is any string
    if (process.env.GC_DAILY_SEEDS) {
      // a fixed list of seeds (for finding why one case fails), cycled
      const list = process.env.GC_DAILY_SEEDS.split(",");
      wanted = list[i % list.length];
    } else if (i % 3 !== 2) {
      wanted = btoa(new Date(date0 + (rnd(3000)) * 86400000).toISOString().slice(0, 10));
      cover.dates++;
    } else {
      let s = "";
      for (let k = 0; k < 24; k++) s += String.fromCharCode(97 + rnd(26));
      wanted = s;
      cover.random++;
    }
    // a title screen holds no battle, no party, no items
    scene.getPlayerParty().splice(0);
    scene.modifiers = [];
    scene.enemyModifiers = [];
    scene.currentBattle = null;
    // BattleScene.reset(): five Poke Balls, none of the rest (Luxury Balls are not kept)
    scene.pokeballCounts = { 0: 5, 1: 0, 2: 0, 3: 0, 4: 0 };
    // the player's ids decide which rolls are shiny (trySetShiny: trainerId ^ secretId ^ the Pokemon id's halves)
    scene.gameData.trainerId = rnd(65536);
    scene.gameData.secretId = rnd(65536);
    arena = null;
    const sessions0 = scene.gameData.gameStats.dailyRunSessionsPlayed;
    const finished = new Promise<void>(r => (ended = r));
    const phase: any = new TitlePhase();
    phase.initDailyRun();
    await finished;
    expect(arena).not.toBeNull();
    lines.push(`D ${i} ${wanted} ${scene.gameData.trainerId} ${scene.gameData.secretId}`);
    lines.push(`B ${arena!.biome} ${scene.money} ${arena!.rng}`);
    const party: any[] = scene.getPlayerParty();
    party.forEach((p: any, k: number) => {
      const mv: number[] = [0, 0, 0, 0], pp: number[] = [0, 0, 0, 0];
      p.moveset.forEach((m: any, j: number) => { mv[j] = m.moveId; pp[j] = m.getMovePp(); });
      lines.push(
        `P ${k} ${p.species.speciesId} ${p.formIndex} ${p.level} ${p.abilityIndex} ${p.getAbility().id} ${p.nature} ${p.gender} ${+p.shiny} ${p.variant} ${p.luck} ${p.teraType} ${p.id} ${p.hp} ${p.stats.join(" ")} ${p.ivs.join(" ")} ${mv.join(" ")} ${pp.join(" ")}`,
      );
      if (p.shiny) cover.shiny++;
      if (p.gender === -1) cover.genderless++;
      if (p.getTypes({ includeTeraType: false, bypassSummonData: true, ignoreThirdType: true }).length > 1) cover.twoTypes++;
    });
    for (const m of scene.modifiers as any[]) {
      const held = typeof m.pokemonId === "number";
      const owner = held ? party.findIndex((p: any) => p.id === m.pokemonId) : -1;
      // the argument that picks which item it is (a stat, a berry, a type): the other items' arguments are their numbers (Grip Claw's chance)
      const keyed = ["BASE_STAT_BOOSTER", "BERRY", "ATTACK_TYPE_BOOSTER"].includes(m.type.id);
      const args: any[] = held && keyed ? (m.getArgs?.() ?? []).slice(1) : [];
      const arg = args.length ? Number(args[0]) : -1;
      lines.push(`I ${owner} ${m.type.id} ${arg} ${m.stackCount} ${m.type.tier ?? -1}`);
      if (held && m.stackCount > 1) cover.stacked++;
      if (m.type.id === "BASE_STAT_BOOSTER") cover.boosters++;
      if (m.type.id === "ATTACK_TYPE_BOOSTER") cover.attackBoosters++;
      if (m.type.id === "BERRY") cover.berries++;
    }
    lines.push(`K ${[0, 1, 2, 3, 4].map(t => scene.pokeballCounts[t] ?? 0).join(" ")}`);
    // each starter is given 3 items: the ones a full stack or a 0-IV stat booster refuse are not on the list
    const held = (scene.modifiers as any[]).filter(m => typeof m.pokemonId === "number").reduce((a, m) => a + m.stackCount, 0);
    cover.lost += 9 - held;
    lines.push(`S ${scene.gameData.gameStats.dailyRunSessionsPlayed - sessions0}`);
  }
  console.log("coverage", JSON.stringify(cover));
  fs.writeFileSync(OUT, lines.join("\n") + "\n");
}, 3_600_000);

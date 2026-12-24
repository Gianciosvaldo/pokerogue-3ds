/*
 * Upstream differential producer for the evil teams' fixed battles in the run (game-core, tools/evildiff.sh). It
 * is run-core's gym/E4 producer (tests/gym_e4.producer.test.ts, left as it is) with the fixed waves swapped for
 * DIFF_WAVES (a comma list; default the Town Youngster at 5 and the grunt fights at 35, 62, 64 and 112): the real
 * fixed config's trainer under its seed offset, then the party template, the levels, the party species and the
 * first EnemyPokemon constructor snapshot (before the moveset and the post-process callbacks, "M"), and what the post-process callbacks
 * left ("P": ability slot, gender, form, boss segments, friendship, the four moves). The moveset is upstream's real generator (the member's moves
 * and RNG draws are compared).
 *
 * getRandomTrainerFunc rolls an evil team's gender and a grunt's double variant with randInt, which is
 * Math.random upstream: not seeded. The producer feeds it two known values and writes them in an "R" line before
 * the case ("R <gender roll 0..1> <double roll 0..2>"), so that the C side can be given the same rolls.
 *
 * DIFF_SINGLE_GEN=1: Challenge Mode with Single Generation (SingleGenerationChallenge.applyFixedBattle). Two cases in three are a Challenge
 * game with a random Single Generation value (1..9, or 0 in one of ten of them: Challenge Mode without the hook), the third stays Classic; a
 * "G <mode> <value>" line before the case says which. A fixed case also writes "S <draw>" after its trainer: one integerInRange(0, 999999999)
 * of the scene's RNG at that point (state saved and restored), so that the draws getFixedBattle made on it (the Elite Four and Champion
 * lists' randSeedItem calls) are compared, and isFixedBattle(wave) runs first as newBattle runs it.
 *
 * DIFF_RANDOMIZER=1: the same Challenge cases also carry a Moveset Randomizer value (0, 1 or 2: the "G" line's third number), and the trainers' movesets
 * (the "P" lines' four moves) are made with the randomized learnsets, the shuffled enemy TM lists, the emptied egg pool and the emptied superceded map.
 * Alone it is Classic and Challenge cases without a Single Generation value (0); with DIFF_SINGLE_GEN=1 both are drawn.
 *
 * DIFF_RULES=1: the Challenge cases also carry Inverse Battle, Flip Stat and Passives (the "G" line's fourth to sixth numbers, after the randomizer's value, which is 0
 * without DIFF_RANDOMIZER=1): the trainers' stats, passives and type chart are the challenge's.
 */
import { activeOverrides } from "#app/overrides";
import { allBiomes } from "#data/data-lists";
import { getGameMode } from "#app/game-mode";
import { Challenges } from "#enums/challenges";
import { GameModes } from "#enums/game-modes";
import { MoveId } from "#enums/move-id";
import { SpeciesId } from "#enums/species-id";
import { EnemyPokemon } from "#field/pokemon";
import { GameManager } from "#test/framework/game-manager";
import * as fs from "node:fs";
import Phaser from "phaser";
import { it, vi } from "vitest";

// 1.12.3.0 EncounterPhase: the members a partyMemberFunc fixes are generated first (with the function's key as the index), then the others in order; two
// named trainers' double generates every slot in order. Returns [slot, genPartyMember index, usingPartyMemberFunc, isDoubleTrainer] in generation order.
function genSteps(trainer: any, levels: number[]): [number, number, boolean, boolean][] {
  const config = trainer.config;
  const template = trainer.getPartyTemplate();
  const isDoubleTrainer = !!config.trainerTypeDouble && trainer.isDouble() && !config.doubleOnly;
  const steps: [number, number, boolean, boolean][] = [];
  const leftover: number[] = [];
  levels.forEach((_l, i) => {
    if (isDoubleTrainer) steps.push([i, i, false, true]);
    else if (Object.hasOwn(config.partyMemberFuncs, i)) steps.push([i, i, true, false]);
    else if (Object.hasOwn(config.partyMemberFuncs, i - template.size)) steps.push([i, i - template.size, true, false]);
    else leftover.push(i);
  });
  for (const i of leftover) steps.push([i, i, false, isDoubleTrainer]);
  return steps;
}

it("evil team producer", async () => {
  const N = Number(process.env.DIFF_N ?? 500);
  const OUT = process.env.DIFF_OUT ?? "/tmp/pr-evil-cases.txt";
  const WAVES = (process.env.DIFF_WAVES ?? "5,35,62,64,112").split(",").map(Number);
  // DIFF_MODE=gym: run-core's selection instead (the Elite Four / Champion fixed fights and the gym leaders from the biome's boss pool, at the
  // gym waves of either offset)
  const GYM = process.env.DIFF_MODE === "gym";
  const SINGLE_GEN = process.env.DIFF_SINGLE_GEN === "1";
  const RANDOMIZER = process.env.DIFF_RANDOMIZER === "1";
  const RULES = process.env.DIFF_RULES === "1";
  // DIFF_AR=1 (with DIFF_RULES=1): the Challenge cases also carry an Ability Randomizer value, the "G" line's last number
  const AR = process.env.DIFF_AR === "1";
  // DIFF_MODE=daily: a Daily Run's random trainers, at the floors Daily gives a trainer
  const DAILY = process.env.DIFF_MODE === "daily";
  const dailyWaves = [5, 15, 20, 25, 30, 35, 40, 45];
  const gymNormal = [20, 50, 80, 110, 140, 170];
  const gymOffset = [30, 60, 90, 120, 150, 180];
  const e4Waves = [182, 184, 186, 188, 190];
  const game = new GameManager(new Phaser.Game({ type: Phaser.HEADLESS }));
  game.override.battleStyle("single").startingWave(5).enemySpecies(SpeciesId.MAGIKARP).enemyMoveset(MoveId.SPLASH);
  await game.classicMode.startBattle(SpeciesId.BULBASAUR);
  const scene = game.scene as any;
  const battle = scene.currentBattle as any;
  const classicMode = scene.gameMode;
  const challengeMode: any = getGameMode(GameModes.CHALLENGE);
  const dailyMode: any = DAILY ? getGameMode(GameModes.DAILY) : null;

  for (const [k, v] of [
    ["ENEMY_LEVEL_OVERRIDE", 0], ["ENEMY_SPECIES_OVERRIDE", null], ["ENEMY_FUSION_OVERRIDE", false],
    ["ENEMY_IVS_OVERRIDE", null], ["ENEMY_NATURE_OVERRIDE", null], ["ENEMY_STATUS_OVERRIDE", 0],
    ["ENEMY_GENDER_OVERRIDE", null], ["ENEMY_FORM_OVERRIDES", {}], ["ENEMY_SHINY_OVERRIDE", null],
    ["ENEMY_VARIANT_OVERRIDE", null],
  ] as [string, any][]) {
    vi.spyOn(activeOverrides as any, k, "get").mockReturnValue(v);
  }

  let seed = Number(process.env.DIFF_SEED ?? 12345) >>> 0;
  const rnd = (n: number) => {
    seed = (Math.imul(seed, 1103515245) + 12345) >>> 0;
    return (seed >>> 8) % n;
  };
  const chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
  const seedStr = () => Array.from({ length: 24 }, () => chars[rnd(chars.length)]).join("");
  const biomeIds = Array.from({ length: 32 }, (_, i) => i).concat([40, 41, 50]);

  const realMoveset = (EnemyPokemon.prototype as any).generateAndPopulateMoveset;
  (EnemyPokemon.prototype as any).generateAndPopulateMoveset = function (this: any, ...args: any[]) {
    if (this.__task49Snapshot === undefined) {
      this.__task49Snapshot = [
        this.abilityIndex, this.id, this.gender, this.formIndex, this.nature, this.teraType,
        this.fusionSpecies?.speciesId ?? -1, this.fusionAbilityIndex ?? 0,
        this.fusionGender ?? 0, this.fusionFormIndex ?? 0,
      ].join(" ");
    }
    realMoveset.apply(this, args);
    // the constructor's own moveset (the first generation), which a postProcess's regeneration replaces
    this.__ctorMoves ??= [0, 1, 2, 3].map(k => this.moveset[k]?.moveId ?? 0).join(" ");
  };

  // init() follows the postProcess in addEnemyPokemon: the Tera type then is the one the constructor and the postProcess left (Trainer.genAI picks later)
  const realInit = (EnemyPokemon.prototype as any).init;
  (EnemyPokemon.prototype as any).init = function (this: any, ...args: any[]) {
    this.__postTera = this.teraType;
    return realInit.apply(this, args);
  };

  const tplLine = (t: any) => {
    const member = Array.from(
      { length: 8 },
      (_, i) => (t.isSameSpecies(i) ? 1 : 0) | (t.isBalanced(i) ? 2 : 0) | ((t.getEvoThresholdKind(i) ?? 1) << 2),
    );
    const offsets = Array.from({ length: 8 }, (_, i) => {
      let off = 0;
      for (const inner of t.templates ?? []) {
        if (off + inner.size > i) break;
        off += inner.size;
      }
      return off;
    });
    return [t.size, t.evoLevelThresholdKind ?? 1, ...member, ...offsets].join(" ");
  };

  const lines: string[] = [];
  for (let i = 0; i < N; i++) {
    const textureCount = scene.textures.list.length;
    scene.seed = seedStr();
    scene.waveCycleOffset = rnd(8) * 5;
    scene.gameData.trainerId = rnd(65536);
    scene.gameData.secretId = rnd(65536);
    scene.modifiers.length = 0;
    scene.enemyModifiers.length = 0;

    const fixed = DAILY ? false : GYM ? rnd(2) !== 0 : true;
    const offsetGym = rnd(2) !== 0;
    scene.offsetGym = offsetGym;
    const wave = DAILY ? dailyWaves[rnd(dailyWaves.length)] : GYM ? (fixed ? e4Waves[rnd(e4Waves.length)] : (offsetGym ? gymOffset : gymNormal)[rnd(6)]) : WAVES[rnd(WAVES.length)];
    const biome = biomeIds[rnd(biomeIds.length)];
    scene.arena.biomeId = biome;
    // The Arena constructor copies its biome's trainer pool; setting biomeId alone kept the starting
    // biome's pool (no boss tier), so upstream drew a Youngster on every gym wave. Consumes no RNG.
    scene.arena.trainerPool = allBiomes.get(biome).trainerPool;
    battle.waveIndex = wave - 1;
    battle.enemyParty = [];

    if (DAILY) {
      scene.gameMode = dailyMode;
      lines.push(`G ${GameModes.DAILY} 0`);
    }
    if (SINGLE_GEN || RANDOMIZER || RULES) {
      const challenge = rnd(3) !== 0;
      let gen = SINGLE_GEN && challenge && rnd(10) !== 0 ? 1 + rnd(9) : 0;
      // the admin fights of Generation 3 pick a member of a Hoenn pair: half of the cases at those waves are made that
      if (challenge && gen && [66, 114, 164].includes(wave) && rnd(2) === 0) gen = 3;
      challengeMode.setChallengeValue(Challenges.SINGLE_GENERATION, gen);
      // a Challenge case has the randomizer at 1 or 2 in four of five (0: Challenge Mode without it)
      const rv = RANDOMIZER && challenge && rnd(5) !== 0 ? 1 + rnd(2) : 0;
      challengeMode.setChallengeValue(Challenges.MOVESET_RANDOMIZER, rv);
      // DIFF_RULES: a third each of Inverse Battle, Flip Stat and Passives (0, 1 for trainers' Pokemon only, 2 for everyone) in a Challenge case
      const inv = RULES && challenge && rnd(3) === 0 ? 1 : 0, flip = RULES && challenge && rnd(3) === 0 ? 1 : 0, pas = RULES && challenge && rnd(3) === 0 ? 1 + rnd(2) : 0;
      challengeMode.setChallengeValue(Challenges.INVERSE_BATTLE, inv);
      challengeMode.setChallengeValue(Challenges.FLIP_STAT, flip);
      challengeMode.setChallengeValue(Challenges.PASSIVES, pas);
      const ab = AR && challenge && rnd(5) !== 0 ? 1 + rnd(3) : 0;
      challengeMode.setChallengeValue(Challenges.ABILITY_RANDOMIZER, ab);
      scene.gameMode = challenge ? challengeMode : classicMode;
      lines.push(`G ${challenge ? GameModes.CHALLENGE : GameModes.CLASSIC} ${gen}${RANDOMIZER || RULES ? ` ${rv}` : ""}${RULES ? ` ${inv} ${flip} ${pas}` : ""}${AR ? ` ${ab}` : ""}`);
    }

    scene.resetSeed(wave);
    let trainer: any;
    // randInt is Math.random: hand getRandomTrainerFunc two known values (gender, then the grunts' double roll)
    const u1 = rnd(1000) / 1000, u2 = rnd(1000) / 1000;
    const real = Math.random;
    let calls = 0;
    Math.random = () => (calls++ === 0 ? u1 : calls === 2 ? u2 : real());
    try {
      if (fixed) {
        if (!scene.gameMode.isFixedBattle(wave)) throw new Error("not a fixed wave: " + wave);
        const cfg: any = scene.gameMode.getFixedBattle(wave);
        if (!cfg) throw new Error("missing fixed config for " + wave);
        scene.executeWithSeedOffset(() => { trainer = cfg.getTrainer(); }, (cfg.seedOffsetWaveIndex || wave) << 8);
      } else {
        trainer = scene.generateNewBattleTrainer(wave);
      }
    } finally {
      Math.random = real;
    }
    lines.push(`R ${Math.floor(u1 * 2)} ${Math.floor(u2 * 3)}`);
    if ((SINGLE_GEN || RANDOMIZER) && fixed) {
      const state = Phaser.Math.RND.state();
      lines.push(`S ${Phaser.Math.RND.integerInRange(0, 999999999)}`);
      Phaser.Math.RND.state(state);
    }

    const template = trainer.getPartyTemplate();
    trainer.getPartyTemplate = () => template;
    const levels: number[] = trainer.getPartyLevels(wave);
    battle.waveIndex = wave;
    battle.trainer = trainer;
    battle.enemyLevels = levels;
    battle.enemyParty = [];
    battle.double = trainer.isDouble();   // filterMovePool: the doubles-only moves are for doubles

    const members: string[] = [];
    for (const [e, key, usingFunc, isDoubleTrainer] of genSteps(trainer, levels)) {
      battle.enemyParty[e] = trainer.genPartyMember(key, levels[e], isDoubleTrainer, usingFunc);
    }
    for (let e = 0; e < levels.length; e++) {
      const p: any = battle.enemyParty[e];
      members.push(`M ${p.species.speciesId} ${p.__task49Snapshot ? `${p.__task49Snapshot} ${p.__ctorMoves}` : "none"}`);
      members.push(`P ${p.abilityIndex} ${p.gender} ${p.formIndex} ${p.bossSegments ?? 0} ${p.friendship} ${[0, 1, 2, 3].map(k => p.moveset[k]?.moveId ?? 0).join(" ")} ${p.__postTera ?? p.teraType} ${p.level} ${p.ivs.join(" ")}`);
    }

    lines.push([
      "C", fixed ? 1 : 0, scene.seed, wave, biome, offsetGym ? 1 : 0, scene.waveCycleOffset,
      scene.gameData.trainerId, scene.gameData.secretId,
      trainer.config.trainerType, trainer.variant, trainer.isDouble() ? 1 : 0,
      tplLine(template), levels.length, ...levels,
    ].join(" "));
    lines.push(`T ${trainer.nameKey ?? "-"} ${trainer.partnerNameKey ?? "-"}`);
    lines.push(...members);
    // Trainer.genModifiers (a config's genModifiersFunc: Red, Steven, Wallace, Kieran, Guzma's second form, Rivals 5 and 6) on the finished party: which member
    // gets which item, in the order the closure builds them; it draws no RNG
    const closureMods: any[] = trainer.genModifiers(battle.enemyParty) ?? [];
    lines.push(
      [
        "K", closureMods.length,
        ...closureMods.flatMap(m => [battle.enemyParty.findIndex((q: any) => q.id === m.pokemonId), m.type.id, m.type.key ?? "-"]),
      ].join(" "),
    );

    // Release this configuration's display objects as Phaser would (see the rival producer): the
    // mock containers neither destroy their children nor leave their parents, and the field, the
    // Tera sparkle handler and the mock factory keep references, so memory grew with N.
    // All scalar observations above are complete; none of this draws RNG.
    const owned: any[] = [];
    const subtree = (o: any) => { for (const child of o?.list ?? []) { owned.push(child); subtree(child); } };
    for (const p of battle.enemyParty) { subtree(p); subtree(p.battleInfo); }
    subtree(trainer);
    for (const p of battle.enemyParty) {
      scene.fieldUI.remove(p.battleInfo);
      scene.field.remove(p);
      p.destroy();
    }
    battle.enemyParty = [];
    trainer.destroy();
    for (const o of owned) o.destroy?.();
    scene.spriteTeraSparkleHandler.remove(...owned);
    scene.textures.list.length = textureCount;
    vi.clearAllMocks(); // release destroyed receivers; do not change mock implementations
  }

  fs.writeFileSync(OUT, lines.join("\n") + "\n");
}, 1_800_000);

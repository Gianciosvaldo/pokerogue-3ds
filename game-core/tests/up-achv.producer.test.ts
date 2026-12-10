/*
 * Upstream's own achievements against game-core (gc_up_achv): what src/system/achv.ts's validate() answers, written for gc_up_achv_diff_test to replay.
 *   C v0 .. v9 n i1 .. in       a Challenge run whose ten challenges (allChallenges order, `value`) are v0..v9: the achievements GameOverPhase's
 *                               `challenges.forEach(c => validateAchvs(ChallengeAchv, c))` finds met (their table indexes). EVERY combination of the ten challenges'
 *                               values is written (10 * 19 * 3 * 2 * 2 * 2 * 4 * 2 * 3 * 3 = 328,320 lines), so the whole state space is compared, not a sample.
 *   A kind value n i1 .. in     MoneyAchv (kind M, globalScene.money), DamageAchv (D), HealAchv (H), LevelAchv (L), RibbonAchv (R, gameStats.ribbonsOwned): the
 *                               achievements of that class whose validate() holds at `value`, for every amount and the values one below, at and one above it
 *   T idx tier                  Achv.getTier() of each achievement
 * The scene is the minimum validate() reads (gameMode.challenges, money, gameData.gameStats.ribbonsOwned); nothing else of the game runs.
 * GC_UACHV_OUT=/abs/trace.txt, Node 22. */
import { initGlobalScene } from "#app/global-scene";
import {
  FlipStatChallenge,
  FreshStartChallenge,
  HardcoreChallenge,
  InverseBattleChallenge,
  LimitedCatchChallenge,
  LimitedSupportChallenge,
  MovesetRandomizerChallenge,
  PassivesChallenge,
  SingleGenerationChallenge,
  SingleTypeChallenge,
} from "#data/challenge";
import { Challenges } from "#enums/challenges";
import { Achv, ChallengeAchv, DamageAchv, HealAchv, initAchievements, LevelAchv, MoneyAchv, RibbonAchv, achvs } from "#system/achv";
import * as fs from "node:fs";
import { expect, it } from "vitest";

const OUT = process.env.GC_UACHV_OUT ?? "/tmp/up-achv.txt";

it("native upstream achievements", () => {
  expect(Number(process.versions.node.split(".")[0])).toBe(22);
  initAchievements();
  const all = Object.values(achvs) as Achv[];
  const index = (a: Achv) => all.indexOf(a);
  const challenges: any[] = [
    new SingleGenerationChallenge(),
    new SingleTypeChallenge(),
    new FreshStartChallenge(),
    new InverseBattleChallenge(),
    new FlipStatChallenge(),
    new LimitedCatchChallenge(),
    new LimitedSupportChallenge(),
    new HardcoreChallenge(),
    new PassivesChallenge(),
    new MovesetRandomizerChallenge(),
  ];
  // the numbering the C side reads them by is battle-core's CHALLENGES_*: ours are written in the order below
  const ids = [Challenges.SINGLE_GENERATION, Challenges.SINGLE_TYPE, Challenges.FRESH_START, Challenges.INVERSE_BATTLE, Challenges.FLIP_STAT, Challenges.LIMITED_CATCH, Challenges.LIMITED_SUPPORT, Challenges.HARDCORE, Challenges.PASSIVES, Challenges.MOVESET_RANDOMIZER];
  challenges.forEach((c, i) => expect(c.id, `challenge ${i}`).toBe(ids[i]));
  const max: number[] = challenges.map(c => c.maxValue);
  const scene: any = { money: 0, gameMode: { challenges }, gameData: { gameStats: { ribbonsOwned: 0 } } };
  initGlobalScene(scene);

  const lines: string[] = ["V 1"];
  const challengeAchvs = all.filter(a => a instanceof ChallengeAchv);
  expect(challengeAchvs.length).toBe(33);
  const odometer = challenges.map(() => 0);
  let cases = 0;
  for (;;) {
    challenges.forEach((c, i) => {
      c.value = odometer[i];
    });
    const met = new Set<number>();
    for (const c of challenges) for (const a of challengeAchvs) if (a.validate([c])) met.add(index(a));
    lines.push(`C ${odometer.join(" ")} ${met.size}${[...met].sort((a, b) => a - b).map(i => ` ${i}`).join("")}`);
    cases++;
    let k = 0;
    while (k < odometer.length && ++odometer[k] > max[k]) odometer[k++] = 0;
    if (k === odometer.length) break;
  }
  expect(cases).toBe(328320);
  challenges.forEach(c => {
    c.value = 0;
  });

  const classes: [string, Function][] = [["M", MoneyAchv], ["D", DamageAchv], ["H", HealAchv], ["L", LevelAchv], ["R", RibbonAchv]];
  for (const [kind, cls] of classes) {
    const members = all.filter(a => a instanceof cls);
    const amounts = new Set<number>([0, 1]);
    for (const a of members as any[]) {
      const amount = a.moneyAmount ?? a.damageAmount ?? a.healAmount ?? a.level ?? a.ribbonAmount;
      expect(Number.isInteger(amount)).toBe(true);
      for (const v of [amount - 1, amount, amount + 1]) amounts.add(v);
    }
    amounts.add(1e9);
    for (const value of [...amounts].sort((a, b) => a - b)) {
      scene.money = value;
      scene.gameData.gameStats.ribbonsOwned = value;
      const met = members.filter(a => a.validate(kind === "M" || kind === "R" ? undefined : [value])).map(index);
      lines.push(`A ${kind} ${value} ${met.length}${met.map(i => ` ${i}`).join("")}`);
    }
  }
  all.forEach((a, i) => lines.push(`T ${i} ${a.getTier()}`));
  fs.writeFileSync(OUT, `${lines.join("\n")}\n`);
  console.log(`up-achv: ${cases} challenge cases, ${lines.length} lines`);
});

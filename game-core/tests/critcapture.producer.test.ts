/*
 * Upstream differential producer for the critical capture chance (game-core, tools/critcapturediff.sh): upstream's own getCriticalCaptureChance over random
 * modified catch rates, numbers of species caught, Catching Charm stacks and game modes (Challenge Mode with and without Fresh Start).
 * Each line: "C mode freshStart caught charm rate expected".
 */
import { getGameMode } from "#app/game-mode";
import { modifierTypes } from "#data/data-lists";
import { getCriticalCaptureChance } from "#data/pokeball";
import { Challenges } from "#enums/challenges";
import { GameModes } from "#enums/game-modes";
import { SpeciesId } from "#enums/species-id";
import { generateModifierType } from "#mystery-encounters/encounter-phase-utils";
import { GameManager } from "#test/framework/game-manager";
import * as fs from "node:fs";
import Phaser from "phaser";
import { it } from "vitest";

it("critical capture producer", async () => {
  const N = Number(process.env.DIFF_N ?? 5000);
  const OUT = process.env.DIFF_OUT ?? "/tmp/pr-crit-cases.txt";
  let seed = Number(process.env.DIFF_SEED ?? 12345) >>> 0;
  const rnd = (n: number) => {
    seed = (Math.imul(seed, 1103515245) + 12345) >>> 0;
    return (seed >>> 8) % n;
  };
  const game = new GameManager(new Phaser.Game({ type: Phaser.HEADLESS }));
  await game.classicMode.startBattle(SpeciesId.BULBASAUR);
  const scene = game.scene as any;
  const dex = scene.gameData.dexData;
  const keys = Object.keys(dex);
  const modes = [GameModes.CLASSIC, GameModes.ENDLESS, GameModes.SPLICED_ENDLESS, GameModes.DAILY, GameModes.CHALLENGE];
  const edges = [0, 100, 101, 200, 201, 400, 401, 600, 601, 800, 801, keys.length];

  const lines: string[] = [];
  for (let i = 0; i < N; i++) {
    const mode = modes[rnd(modes.length)];
    const gm: any = getGameMode(mode);
    const fresh = mode === GameModes.CHALLENGE ? rnd(3) : 0;
    if (mode === GameModes.CHALLENGE) {
      gm.setChallengeValue(Challenges.FRESH_START, fresh);
    }
    scene.gameMode = gm;
    const caught = rnd(3) === 0 ? edges[rnd(edges.length)] : rnd(keys.length + 1);
    keys.forEach((k, j) => {
      dex[k].caughtAttr = j < caught ? 1n : 0n;
    });
    const charm = rnd(4);
    scene.modifiers.length = 0;
    if (charm) {
      const m: any = generateModifierType((modifierTypes as any).CATCHING_CHARM).newModifier();
      m.stackCount = charm;
      scene.modifiers.push(m);
    }
    const rate = rnd(4) === 0 ? 250 + rnd(12) : rnd(600);
    lines.push(`C ${mode} ${fresh ? 1 : 0} ${caught} ${charm} ${rate} ${getCriticalCaptureChance(rate)}`);
  }
  fs.writeFileSync(OUT, lines.join("\n") + "\n");
}, 600_000);

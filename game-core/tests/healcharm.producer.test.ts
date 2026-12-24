/*
 * Upstream differential producer for in-battle healing with the Healing Charm (game-core, tools/healdiff.sh): upstream's own PokemonHealPhase.getHealAmount
 * for random heals (Liquid Ooze's negative ones too), maximum HPs, preventFullHeal, charm stacks and both sides.
 * Each line: "H player stacks hp preventFullHeal maxHp expected".
 */
import { modifierTypes } from "#data/data-lists";
import { BattlerIndex } from "#enums/battler-index";
import { SpeciesId } from "#enums/species-id";
import { generateModifierType } from "#mystery-encounters/encounter-phase-utils";
import { PokemonHealPhase } from "#phases/pokemon-heal-phase";
import { GameManager } from "#test/framework/game-manager";
import * as fs from "node:fs";
import Phaser from "phaser";
import { it } from "vitest";

it("healing charm producer", async () => {
  const N = Number(process.env.DIFF_N ?? 5000);
  const OUT = process.env.DIFF_OUT ?? "/tmp/pr-heal-cases.txt";
  let seed = Number(process.env.DIFF_SEED ?? 12345) >>> 0;
  const rnd = (n: number) => {
    seed = (Math.imul(seed, 1103515245) + 12345) >>> 0;
    return (seed >>> 8) % n;
  };
  const game = new GameManager(new Phaser.Game({ type: Phaser.HEADLESS }));
  await game.classicMode.startBattle(SpeciesId.BULBASAUR);
  const scene = game.scene as any;

  const lines: string[] = [];
  for (let i = 0; i < N; i++) {
    const player = rnd(4) !== 0;
    const pokemon = player ? scene.getPlayerPokemon() : scene.getEnemyPokemon();
    const stacks = rnd(6);
    scene.modifiers.length = 0;
    if (stacks) {
      const m: any = generateModifierType((modifierTypes as any).HEALING_CHARM).newModifier();
      m.stackCount = stacks;
      scene.modifiers.push(m);
    }
    const maxHp = 1 + rnd(rnd(3) === 0 ? 30 : 800);
    pokemon.stats[0] = maxHp;
    let hp = 1 + rnd(rnd(3) === 0 ? 30 : maxHp + 50);
    if (rnd(8) === 0) {
      hp = -hp;
    } else if (rnd(8) === 0) {
      hp += 0.5;
    }
    const preventFullHeal = rnd(5) === 0;
    const phase: any = new PokemonHealPhase(player ? BattlerIndex.PLAYER : BattlerIndex.ENEMY, hp, { preventFullHeal });
    lines.push(`H ${player ? 1 : 0} ${stacks} ${hp} ${preventFullHeal ? 1 : 0} ${maxHp} ${phase.getHealAmount()}`);
  }
  fs.writeFileSync(OUT, lines.join("\n") + "\n");
}, 600_000);

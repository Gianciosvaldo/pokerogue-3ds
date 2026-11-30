/* PokemonMove objects that fill more than one moveset slot: EnemyPokemon.moveset = new Array(4).fill(new PokemonMove(MoveId.METRONOME)) (the Moveset Randomizer's wave 200
 * Eternatus, MovesetRandomizerChallenge.applyMovesetModify). One object has one ppUsed and one ppUp, so every write through one slot shows in the others.
 *
 * Real upstream state and real upstream code: a moveset of PokemonMove objects with some slots holding the same object (and, in some cases, a summonData.moveset that holds some
 * of the same objects, as Mimic's does, or none, as Transform's), then one operation on the real classes: PokemonMove.usePp (what MovePhase does), Pokemon.setMove, a replaced
 * slot (learning), ReducePpMoveAttr.apply (Spite), GrudgeTag.lapse, getBerryEffectFunc(LEPPA) and PokemonHealPhase's restore. After each the state of every slot is written, and
 * which slots hold the same object. build/shared-pp-test replays them through battle-core.
 *   SHARED 1 N SEED
 *   C c kind slot amount last_slot permanent    (one line per case; permanent: usePp on the permanent moveset's object)
 *   I <state>   O <state>            the state before and after
 *   H move use_mode result            the target's last move (kinds 3 and 4)
 *   A <condition> <applied>           Spite: its condition and whether it applied
 *   E
 * A state is 41 numbers: species, form, transformed, summon moves active, alias mask (summonData.moveset[i] is moveset[i]), shared mask (moveset[i] is another slot's object),
 * n moves, 4 moves, 4 ppUsed, 4 ppUp, 4 max PP override, then the effective (getMoveset()) count, 4 moves, 4 ppUsed, 4 ppUp, 4 max PP override, hp.
 */
import { GameManager } from "#test/framework/game-manager";
import { BerryType } from "#enums/berry-type";
import { BattlerTagLapseType } from "#enums/battler-tag-lapse-type";
import { GrudgeTag } from "#data/battler-tags";
import { getBerryEffectFunc } from "#data/berry";
import { allMoves } from "#data/data-lists";
import { PokemonMove } from "#moves/pokemon-move";
import { AbilityId } from "#enums/ability-id";
import { SpeciesId } from "#enums/species-id";
import { MoveId } from "#enums/move-id";
import { MoveResult } from "#enums/move-result";
import { MoveUseMode } from "#enums/move-use-mode";
import Phaser from "phaser";
import * as fs from "node:fs";
import { it } from "vitest";

const N = Number(process.env.SHARED_PP_N ?? 4000);
const SEED = Number(process.env.SHARED_PP_SEED ?? 777);
let state = SEED;
const rnd = (n: number) => {
  state = (Math.imul(state, 1103515245) + 12345) >>> 0;
  return (state >>> 8) % n;
};
const SHARED_SETS = [0b1111, 0b0011, 0b1010, 0b1101, 0b1100];
const KINDS = ["usePp", "setMove", "learn", "spite", "grudge", "leppa", "heal"];

function snap(p: any) {
  const temp = p.summonData.moveset;
  const eff = p.getMoveset();
  let aliases = 0;
  let shared = 0;
  for (let i = 0; i < p.moveset.length; i++) {
    if (temp?.[i] && temp[i] === p.moveset[i]) {
      aliases |= 1 << i;
    }
    if (p.moveset.some((m: any, j: number) => j !== i && m === p.moveset[i])) {
      shared |= 1 << i;
    }
  }
  const moves = (ms: any[]) => [
    ms.length,
    ...Array.from({ length: 4 }, (_, i) => ms[i]?.moveId ?? 0),
    ...Array.from({ length: 4 }, (_, i) => ms[i]?.ppUsed ?? 0),
    ...Array.from({ length: 4 }, (_, i) => ms[i]?.ppUp ?? 0),
    ...Array.from({ length: 4 }, (_, i) => ms[i]?.maxPpOverride ?? -1),
  ];
  return [
    p.species.speciesId,
    p.formIndex,
    +p.isTransformed(),
    +!!temp,
    aliases,
    shared,
    ...moves(p.moveset),
    ...moves(eff),
    p.hp,
  ];
}

it("shared PokemonMove objects", async () => {
  if (!process.versions.node.startsWith("22.") || !Number.isSafeInteger(N) || N < 280) {
    throw Error("Node22 and complete states required");
  }
  const game = new GameManager(new Phaser.Game({ type: Phaser.HEADLESS }));
  game.override
    .ability(AbilityId.BALL_FETCH)
    .enemyAbility(AbilityId.BALL_FETCH)
    .enemySpecies(SpeciesId.MAGIKARP)
    .moveset(MoveId.SPLASH)
    .enemyMoveset(MoveId.SPLASH);
  await game.classicMode.startBattle(SpeciesId.ETERNATUS);
  game.override.moveset([]).enemyMoveset([]);
  const scene: any = game.scene;
  const pm: any = scene.phaseManager;
  const p: any = game.field.getPlayerPokemon();
  const t: any = game.field.getEnemyPokemon();
  const rows = [`SHARED 1 ${N} ${SEED}`];
  const reached = Array(KINDS.length).fill(0);
  const others = [MoveId.TACKLE, MoveId.SPLASH, MoveId.REST, MoveId.LEER];
  for (let c = 0; c < N; c++) {
    const set = SHARED_SETS[c % SHARED_SETS.length];
    const summon = Math.floor(c / SHARED_SETS.length) % 4;
    const kind = Math.floor(c / (SHARED_SETS.length * 4)) % KINDS.length;
    p.resetSummonData();
    t.resetSummonData();
    p.hp = p.getMaxHp();
    t.hp = t.getMaxHp();
    // one object for the slots of the set, one of their own for the others
    const one = new PokemonMove(rnd(2) ? MoveId.METRONOME : MoveId.SPITE);
    p.moveset = [0, 1, 2, 3].map(i => (set & (1 << i) ? one : new PokemonMove(others[i])));
    for (const m of new Set<any>(p.moveset)) {
      m.ppUp = rnd(4);
      m.ppUsed = rnd(m.getMovePp() + 1);
    }
    // summonData.moveset: none, Mimic's (shares the objects, one slot replaced), Transform's (fresh objects), or a plain copy
    if (summon === 1) {
      p.summonData.moveset = p.moveset.slice();
      p.summonData.moveset[rnd(4)] = new PokemonMove(MoveId.GROWL);
    } else if (summon === 2) {
      p.summonData.speciesForm = null;
      p.summonData.moveset = p.moveset.map((m: any) => new PokemonMove(m.moveId, rnd(3), 0, 5));
    } else if (summon === 3) {
      p.summonData.moveset = p.moveset.slice();
    }
    const eff = p.getMoveset();
    const slot = rnd(4);
    const lastSlot = rnd(4);
    const amount = 1 + rnd(8);
    // the target's last move is the effective move of lastSlot (kinds 3 and 4); Struggle once in a while
    const last = c % 17 === 5 ? MoveId.STRUGGLE : eff[lastSlot].moveId;
    p.summonData.moveHistory = [
      { move: last, targets: [0], useMode: MoveUseMode.NORMAL, result: MoveResult.SUCCESS },
    ];
    // usePp through the effective moveset (what a move selected now does) or, with summon moves, through the permanent object a queued phase still holds
    const permanent = kind === 0 && summon !== 0 && c % 2 === 1 ? 1 : 0;
    rows.push(`C ${c} ${kind} ${slot} ${amount} ${lastSlot} ${permanent}`, `I ${snap(p).join(" ")}`);
    rows.push(`H ${last} ${MoveUseMode.NORMAL} ${MoveResult.SUCCESS}`);
    let condition = 1;
    let applied = 1;
    if (kind === 0) {
      const mv = permanent ? p.moveset[slot] : eff[slot];
      if (mv.getMovePp() !== -1) {
        mv.usePp(amount);
      }
    } else if (kind === 1) {
      p.setMove(slot, MoveId.TAIL_WHIP);
    } else if (kind === 2) {
      p.moveset[slot] = new PokemonMove(MoveId.LEER);
    } else if (kind === 3) {
      // Spite is used on the holder: its condition (the last move has PP left), then the effect
      condition = +allMoves[MoveId.SPITE].applyConditions(t, p);
      applied = 0;
      if (condition) {
        applied = +allMoves[MoveId.SPITE].getAttrs("ReducePpMoveAttr")[0].apply(t, p, allMoves[MoveId.SPITE], []);
      }
    } else if (kind === 4) {
      // the holder knocked out whoever has the tag: its last move loses all its PP
      const tag = new GrudgeTag();
      applied = +tag.lapse(t, BattlerTagLapseType.CUSTOM, p);
    } else if (kind === 5) {
      getBerryEffectFunc(BerryType.LEPPA)(p);
    } else {
      // PokemonHealPhase with fullRestorePP
      for (const move of p.getMoveset()) {
        move.ppUsed = 0;
      }
    }
    reached[kind]++;
    pm.clearAllPhases();
    rows.push(`A ${condition} ${applied}`, `O ${snap(p).join(" ")}`, "E");
  }
  console.log(`SHARED_PP ${KINDS.map((k, i) => `${k} ${reached[i]}`).join(", ")}`);
  rows.push(`SHARED_PP_COMPLETE ${N}`);
  fs.writeFileSync(process.env.SHARED_PP_OUT ?? "/tmp/shared-pp.txt", rows.join("\n") + "\n");
}, 600000);

/*
 * Upstream half of the species page differential, lane G (buying with candies): the real PokedexPageUiHandler, headless, over random candy data. Per case: a
 * species, the player's data, the page opened as the list opens it (now and then on a form the species has), the STATS button, the options of the menu it
 * opens and their colours, and one of them chosen: whether it was taken and what it left of the starter's data and the eggs.
 * The pin's egg price has discounts for hatched eggs; the port has 1.12.3.0's one price, so the egg-price overlay is applied and the egg rows are compared too.
 * Run from the checkout's root on the pin with battle-core/tools/balance-overlay-1.12.3.0.patch and egg-price-overlay-1.12.3.0.patch applied, with GC_PK_OUT=... GC_PK_N=800 GC_PK_SEED=...
 *
 * Copy into an upstream checkout as test/tests/zz-dump/gc-pokedex-candy.producer.test.ts.
 */
import { globalScene } from "#app/global-scene";
import { speciesDataRegistry } from "#app/globals/global-species-data-registry";
import { Button } from "#enums/buttons";
import { SpeciesId } from "#enums/species-id";
import { TextStyle } from "#enums/text-style";
import { UiMode } from "#enums/ui-mode";
import { variantData } from "#sprites/variant";
import { GameManager } from "#test/framework/game-manager";
import * as fs from "node:fs";
import i18next from "i18next";
import Phaser from "phaser";
import { it } from "vitest";

it("dump pokedex candy menu", async () => {
  new GameManager(new Phaser.Game({ type: Phaser.HEADLESS }));
  const outFile = process.env.GC_PK_OUT ?? "/tmp/gc_pokedex_candy.txt";
  const cases = Number(process.env.GC_PK_N ?? 800);
  const master = JSON.parse(fs.readFileSync("assets/images/pokemon/variant/_masterlist.json", "utf8"));
  for (const k of Object.keys(master)) {
    variantData[k] = master[k];
  }
  const rnd = new Phaser.Math.RandomDataGenerator(["pokedexcandy", process.env.GC_PK_SEED ?? "4242"]);
  const gameData = globalScene.gameData;
  const handler: any = globalScene.ui.handlers[UiMode.POKEDEX_PAGE];
  const all = speciesDataRegistry.getAllSpecies();
  const out: string[] = [];
  const pick = <T>(xs: T[]): T => xs[rnd.integerInRange(0, xs.length - 1)];
  const esc = (s: string) => String(s).replace(/\\/g, "\\\\").replace(/\t/g, " ").replace(/\n/g, "\\n");

  for (const key of [
    "pokedexUiHandler:unlockPassive",
    "starterSelectUiHandler:reduceCost",
    "pokedexUiHandler:sameSpeciesEgg",
    "menu:cancel",
    "egg:tooManyEggs",
  ]) {
    const [ns, path] = key.split(":");
    const bundle = i18next.getResourceBundle(i18next.resolvedLanguage ?? i18next.language, ns);
    const value = path.split(".").reduce((o: any, k) => o?.[k], bundle);
    if (typeof value !== "string") throw new Error(`no string ${key}`);
    out.push(`T\t${key}\t${esc(value)}`);
  }

  const ui = handler.getUi();
  let config: any = null;
  let line: string | null = null;
  let sounds = "";
  ui.setMode = () => Promise.resolve();
  ui.setModeWithoutClear = (_mode: UiMode, c: any) => ((config = c ?? config), Promise.resolve());
  ui.showText = (t: string) => ((line = t), undefined);
  handler.showText = (t: string) => ((line = t), undefined);
  handler.moveInfoOverlay.show = () => true;
  handler.moveInfoOverlay.clear = () => undefined;
  ui.playSelect = () => (sounds += "S");
  ui.playError = () => (sounds += "E");
  handler.infoOverlay.show = () => {};
  handler.infoOverlay.clear = () => {};
  gameData.saveSystem = () => Promise.resolve(true);
  const loaded = new Set<any>();
  const patchSpecies = (sp: any) => {
    if (!loaded.has(sp)) {
      loaded.add(sp);
      sp.loadAssets = () => Promise.resolve();
    }
  };
  const tick = () => new Promise(r => setTimeout(r, 0));

  const special = [
    SpeciesId.PIKACHU, SpeciesId.PICHU, SpeciesId.RAICHU, SpeciesId.ALOLA_RAICHU, SpeciesId.EEVEE, SpeciesId.MEW, SpeciesId.ARCEUS, SpeciesId.ROTOM,
    SpeciesId.CHARIZARD, SpeciesId.PHIONE, SpeciesId.MANAPHY, SpeciesId.UNOWN, SpeciesId.MEWTWO, SpeciesId.GALAR_MEOWTH,
  ].filter(id => id !== undefined);
  const caughtOf = (full: bigint) => {
    let v = 0n;
    for (let b = 0n; b < 24n; b++) {
      if ((full >> b) & 1n && rnd.integerInRange(0, 2) > 0) {
        v |= 1n << b;
      }
    }
    return v;
  };

  for (let c = 0; c < cases; c++) {
    const sp: any = rnd.integerInRange(0, 3) === 0 ? speciesDataRegistry.getSpecies(pick(special)) : pick(all);
    const id = sp.speciesId;
    const starter = speciesDataRegistry.getStarter(id);
    patchSpecies(sp);
    patchSpecies(speciesDataRegistry.getSpecies(starter));
    const ids = new Set<number>(id === SpeciesId.PIKACHU ? [id, starter, SpeciesId.PICHU] : [id, starter]);
    const own = speciesDataRegistry.getSpeciesData(id).starter;
    if (own) ids.add(own);
    const mode = rnd.integerInRange(0, 5);
    for (const s of ids) {
      const e = gameData.dexData[s];
      const full = speciesDataRegistry.getSpecies(s).getFullUnlocksData();
      e.caughtAttr = mode === 0 ? 0n : mode === 1 ? caughtOf(full) : full;
      e.seenAttr = 1n;
      e.caughtCount = 1;
      e.hatchedCount = rnd.integerInRange(0, 3) === 0 ? rnd.integerInRange(1, 100) : 0;
    }
    for (const s of ids) {
      const sd = gameData.starterData[s];
      if (sd) {
        sd.eggMoves = 0;
        sd.friendship = 0;
        sd.classicWinCount = 0;
        sd.candyCount = rnd.integerInRange(0, 3) === 0 ? rnd.integerInRange(0, 12) : rnd.integerInRange(0, 90);
        sd.passiveAttr = rnd.integerInRange(0, 2) === 0 ? rnd.integerInRange(1, 3) : 0;
        sd.valueReduction = rnd.integerInRange(0, 2);
      }
    }
    const nEggs = rnd.integerInRange(0, 7) === 0 ? 99 : rnd.integerInRange(0, 3);
    gameData.eggs.length = 0;
    for (let i = 0; i < nEggs; i++) gameData.eggs.push({ id: i } as any);
    const given = rnd.integerInRange(0, 1) === 0 && sp.forms.length > 1 ? { formIndex: rnd.integerInRange(0, sp.forms.length - 1) } : undefined;

    out.push(`CASE\t${c}\t${id}\t${given ? given.formIndex : -1}`);
    for (const s of ids) {
      const e = gameData.dexData[s];
      out.push(`DEX\t${s}\t${e.seenAttr}\t${e.caughtAttr}\t${e.hatchedCount}`);
      const sd = gameData.starterData[s];
      if (sd) out.push(`SD\t${s}\t${sd.candyCount}\t${sd.passiveAttr}\t${sd.valueReduction}`);
    }
    out.push(`EGGS\t${nEggs}`);
    handler.clear();
    handler.speciesStarterDexEntry = null;
    handler.unlockedVariants = [false, false, false];
    handler.blockInput = false;
    handler.blockInputOverlay = false;
    try {
      handler.show([sp, given, null, undefined, undefined]);
    } catch (err) {
      out.push(`CRASH\tshow\t${esc(String(err))}`);
      continue;
    }
    handler.canUseCandies = true;
    config = null;
    sounds = "";
    try {
      handler.processInput(Button.STATS);
    } catch (err) {
      out.push(`STATS\tCRASH\t${esc(String(err))}`);
      continue;
    }
    await tick();
    if (!config) {
      out.push(`STATS\t-1\t${sounds || "-"}`);
      continue;
    }
    const options = config.options;
    out.push(`STATS\t${options.length}\t${sounds || "-"}`);
    for (const o of options) {
      out.push(`OPT\t${esc(o.label)}\t${o.color ?? TextStyle.WINDOW}`);
    }
    const i = rnd.integerInRange(0, options.length - 1);
    line = null;
    const taken = options[i].handler();
    // what the page spends from (this.starterId), which is not always the line's starter (Pikachu)
    const sd = gameData.starterData[handler.starterId];
    out.push(`FROM\t${handler.starterId}`);
    out.push(`PICK\t${i}\t${taken ? 1 : 0}\t${sd.candyCount}\t${sd.passiveAttr}\t${sd.valueReduction}\t${gameData.eggs.length}\t${line === null ? "-" : esc(line)}`);
  }
  fs.writeFileSync(outFile, `${out.join("\n")}\n`);
}, 600_000);

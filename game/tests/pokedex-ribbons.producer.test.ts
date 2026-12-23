/*
 * Upstream half of the species page differential, lane F (ribbons): the real PokedexPageUiHandler and its RibbonTray, headless, over random ribbon data.
 * Per case: a species, what its starter was caught with, the species' ribbons and classic win count, the page opened as the list opens it, whether the
 * menu's Ribbons entry is dimmed, ACTION on it, and then directions in the tray: the ribbons it shows with their icons, the cursor after each press and
 * the description it says. First, the locale's "ribbons" namespace, so the comparator looks the port's keys up in the same strings.
 * Run from the checkout's root on the pin with battle-core/tools/balance-overlay-1.12.3.0.patch applied, with GC_PR_OUT=... GC_PR_N=... GC_PR_SEED=...
 *
 * Copy into an upstream checkout as test/tests/zz-dump/gc-pokedex-ribbons.producer.test.ts.
 */
import { globalScene } from "#app/global-scene";
import { speciesDataRegistry } from "#app/globals/global-species-data-registry";
import { Button } from "#enums/buttons";
import { SpeciesId } from "#enums/species-id";
import { TextStyle } from "#enums/text-style";
import { UiMode } from "#enums/ui-mode";
import { variantData } from "#sprites/variant";
import { RibbonData } from "#system/ribbon-data";
import { GameManager } from "#test/framework/game-manager";
import { getTextColor } from "#ui/text";
import * as fs from "node:fs";
import i18next from "i18next";
import Phaser from "phaser";
import { it } from "vitest";

it("dump pokedex ribbons", async () => {
  new GameManager(new Phaser.Game({ type: Phaser.HEADLESS }));
  const outFile = process.env.GC_PR_OUT ?? "/tmp/gc_pokedex_ribbons.txt";
  const cases = Number(process.env.GC_PR_N ?? 600);
  const master = JSON.parse(fs.readFileSync("assets/images/pokemon/variant/_masterlist.json", "utf8"));
  for (const k of Object.keys(master)) {
    variantData[k] = master[k];
  }
  const rnd = new Phaser.Math.RandomDataGenerator(["pokedexribbons", process.env.GC_PR_SEED ?? "4242"]);
  const gameData = globalScene.gameData;
  const handler: any = globalScene.ui.handlers[UiMode.POKEDEX_PAGE];
  const all = speciesDataRegistry.getAllSpecies();
  const out: string[] = [];
  const pick = <T>(xs: T[]): T => xs[rnd.integerInRange(0, xs.length - 1)];
  const esc = (s: string) => String(s).replace(/\\/g, "\\\\").replace(/\t/g, " ").replace(/\n/g, "\\n");

  const bundle = i18next.getResourceBundle(i18next.resolvedLanguage ?? i18next.language, "ribbons");
  if (!bundle) throw new Error("no locale namespace ribbons");
  // The tray asks for "ribbons:<key>", and the pin's locale keeps the descriptions under "achieved": upstream says the bare key. The comparator checks
  // that, and checks the port against the "achieved" string.
  for (const [group, entries] of Object.entries(bundle)) {
    if (typeof entries === "object") {
      for (const [k, v] of Object.entries(entries as object)) {
        out.push(`T\tribbons:${group}.${k}\t${esc(v as string)}`);
      }
    }
  }
  out.push(`T\tpokedexUiHandler:noRibbons\t${esc(i18next.t("pokedexUiHandler:noRibbons"))}`);

  const ui = handler.getUi();
  let line: string | null = null;
  let sounds = "";
  ui.setMode = () => Promise.resolve();
  ui.setModeWithoutClear = () => Promise.resolve();
  ui.showText = (t: string) => ((line = t), undefined);
  handler.showText = (t: string) => ((line = t), undefined);
  handler.moveInfoOverlay.show = () => true;
  handler.moveInfoOverlay.clear = () => undefined;
  ui.playSelect = () => (sounds += "S");
  ui.playError = () => (sounds += "E");
  handler.infoOverlay.show = () => {};
  handler.infoOverlay.clear = () => {};
  const loaded = new Set<any>();
  const patchSpecies = (sp: any) => {
    if (!loaded.has(sp)) {
      loaded.add(sp);
      sp.loadAssets = () => Promise.resolve();
    }
  };
  // the icons the tray makes, in the order it makes them
  let icons: string[] = [];
  const image = globalScene.add.image.bind(globalScene.add);
  (globalScene.add as any).image = (x: number, y: number, key: string, frame?: string) => {
    if (key === "items" && frame) {
      icons.push(frame);
    }
    const made: any = image(x, y, key, frame);
    made.setDisplaySize ??= () => made; // the headless image has none

    return made;
  };

  // nor can it be a child of a real container: the tray keeps its icons in its own list anyway
  handler.ribbonContainer.add = () => handler.ribbonContainer;
  handler.ribbonContainer.remove = () => handler.ribbonContainer;

  const special = [
    SpeciesId.PIKACHU, SpeciesId.PICHU, SpeciesId.RAICHU, SpeciesId.ALOLA_RAICHU, SpeciesId.EEVEE, SpeciesId.SYLVEON, SpeciesId.MEW, SpeciesId.ARCEUS,
    SpeciesId.ROTOM, SpeciesId.CASTFORM, SpeciesId.CHARMANDER, SpeciesId.CHARIZARD, SpeciesId.TYROGUE, SpeciesId.NECROZMA, SpeciesId.OGERPON,
    SpeciesId.MAGIKARP, SpeciesId.MEOWTH, SpeciesId.GALAR_MEOWTH, SpeciesId.HISUI_SNEASEL, SpeciesId.PALDEA_WOOPER, SpeciesId.NINCADA,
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
  const ribbonBits = () => {
    const kind = rnd.integerInRange(0, 7);
    if (kind === 0) return 0n;
    let v = 0n;
    for (let b = 0n; b < 39n; b++) {
      // from a few to nearly all
      if (kind === 1 ? rnd.integerInRange(0, 19) === 0 : kind < 6 ? rnd.integerInRange(0, 1) === 0 : rnd.integerInRange(0, 9) > 0) {
        v |= 1n << b;
      }
    }
    return v;
  };

  const directions = [Button.UP, Button.DOWN, Button.LEFT, Button.RIGHT];
  for (let c = 0; c < cases; c++) {
    const sp: any = rnd.integerInRange(0, 2) === 0 ? speciesDataRegistry.getSpecies(pick(special)) : pick(all);
    const id = sp.speciesId;
    const starter = speciesDataRegistry.getStarter(id);
    const own = speciesDataRegistry.getSpeciesData(id).starter;
    patchSpecies(sp);
    const ids = new Set<number>(id === SpeciesId.PIKACHU ? [id, starter, own, SpeciesId.PICHU] : [id, starter, own]);
    const caughtStarter = rnd.integerInRange(0, 6) > 0;
    for (const s of ids) {
      const e = gameData.dexData[s];
      const full = speciesDataRegistry.getSpecies(s).getFullUnlocksData();
      e.caughtAttr = caughtStarter ? caughtOf(full) : 0n;
      e.seenAttr = 1n;
      e.caughtCount = 1;
      e.hatchedCount = 0;
      e.ribbons = new RibbonData(0n);
    }
    const bits = ribbonBits();
    gameData.dexData[id].ribbons = new RibbonData(bits);
    for (const s of ids) {
      const sd = gameData.starterData[s];
      if (sd) {
        sd.eggMoves = 0;
        sd.candyCount = 0;
        sd.friendship = 0;
        sd.classicWinCount = 0;
      }
    }
    const wins = rnd.integerInRange(0, 3) === 0 ? rnd.integerInRange(1, 3) : 0;
    const winner = gameData.starterData[id] ? wins : 0;
    if (gameData.starterData[id]) {
      gameData.starterData[id].classicWinCount = winner;
    }

    out.push(`CASE\t${c}\t${id}\t${bits}\t${winner}`);
    for (const s of ids) {
      const e = gameData.dexData[s];
      out.push(`DEX\t${s}\t${e.seenAttr}\t${e.caughtAttr}`);
    }
    handler.clear();
    handler.speciesStarterDexEntry = null;
    handler.unlockedVariants = [false, false, false];
    handler.blockInput = false;
    handler.blockInputOverlay = false;
    handler.isRibbonTrayOpen = false;
    try {
      handler.show([sp, undefined, null, undefined, undefined]);
    } catch (err) {
      out.push(`CRASH\tshow\t${esc(String(err))}`);
      continue;
    }
    // the menu's eighth line (MenuOptions.RIBBONS = 7)
    const menu = (handler.getMenuText() as string).split("\n");
    out.push(`DIM\t${menu[7].includes(`color=${getTextColor(TextStyle.SHADOW_TEXT, false)}]`) ? 1 : 0}`);
    handler.setCursor(7);
    line = null;
    sounds = "";
    icons = [];
    try {
      handler.processInput(Button.ACTION);
    } catch (err) {
      out.push(`OPEN\tCRASH\t${esc(String(err))}`);
      handler.isRibbonTrayOpen = false;
      handler.ribbonContainer.close();
      continue;
    }
    const tray = handler.ribbonContainer;
    if (!handler.isRibbonTrayOpen) {
      out.push(`OPEN\t-1\t${line === null ? "-" : esc(line)}\t${sounds || "-"}`);
      continue;
    }
    const shown = tray.ribbons as bigint[];
    out.push(`OPEN\t${shown.length}\t${line === null ? "-" : esc(line)}\t${sounds || "-"}`);
    out.push(`R${shown.map((f, i) => `\t${f.toString(2).length - 1}:${icons[i] ?? "-"}`).join("")}`);
    let presses = "P";
    for (let k = 0; k < 30 && shown.length > 0; k++) {
      const b = pick(directions);
      line = null;
      sounds = "";
      handler.processInput(b);
      presses += `\t${Button[b]}:${tray.trayCursor}:${line === null ? "-" : esc(line)}:${sounds || "-"}`;
    }
    out.push(presses);
    sounds = "";
    handler.processInput(Button.CANCEL);
    out.push(`CLOSE\t${handler.isRibbonTrayOpen ? 1 : 0}\t${handler.cursor}\t${sounds || "-"}`);
  }
  fs.writeFileSync(outFile, `${out.join("\n")}\n`);
}, 600_000);

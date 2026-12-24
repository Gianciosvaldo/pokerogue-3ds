/*
 * Upstream half of the species page differential, lane C (level moves, egg moves): the real PokedexPageUiHandler, headless, over random dex and starter
 * data. Per case: a species, the player's data, the page opened as the list opens it (now and then on a stored form), a few presses, then ACTION on each
 * of the two menu entries: the options the list is built from, what resting on each shows (the move's box and the line of text), and the list's cursor.
 * Run from the checkout's root on the pin with battle-core/tools/ balance-overlay, egg-price-overlay and balance-code-overlay (1.12.3.0, in that order: the last
 * one holds the move accuracies) applied, with GC_PC_OUT=... GC_PC_N=800 GC_PC_SEED=...
 *
 * Copy into an upstream checkout as test/tests/zz-dump/gc-pokedex-moves.producer.test.ts.
 */
import { globalScene } from "#app/global-scene";
import { speciesDataRegistry } from "#app/globals/global-species-data-registry";
import { allMoves } from "#data/data-lists";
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

it("dump pokedex moves", async () => {
  new GameManager(new Phaser.Game({ type: Phaser.HEADLESS }));
  const outFile = process.env.GC_PC_OUT ?? "/tmp/gc_pokedex_moves.txt";
  const cases = Number(process.env.GC_PC_N ?? 600);
  const master = JSON.parse(fs.readFileSync("assets/images/pokemon/variant/_masterlist.json", "utf8"));
  for (const k of Object.keys(master)) {
    variantData[k] = master[k];
  }
  const rnd = new Phaser.Math.RandomDataGenerator(["pokedexmoves", process.env.GC_PC_SEED ?? "4242"]);
  const gameData = globalScene.gameData;
  const handler: any = globalScene.ui.handlers[UiMode.POKEDEX_PAGE];
  const list: any = globalScene.ui.handlers[UiMode.OPTION_SELECT];
  const all = speciesDataRegistry.getAllSpecies();
  const out: string[] = [];
  const pick = <T>(xs: T[]): T => xs[rnd.integerInRange(0, xs.length - 1)];

  // the page's doors to other modes: kept instead of opened
  const ui = handler.getUi();
  let config: any = null;
  let shown = -2;
  let line: string | null = null;
  ui.setMode = () => Promise.resolve();
  ui.setModeWithoutClear = (_mode: UiMode, c: any) => ((config = c ?? config), Promise.resolve());
  ui.showText = (t: string) => ((line = t), undefined);
  handler.showText = (t: string) => ((line = t), undefined);
  handler.moveInfoOverlay.show = (m: any) => ((shown = m.id), true);
  handler.moveInfoOverlay.clear = () => ((shown = -1), undefined);
  ui.playSelect = () => {};
  ui.playError = () => {};
  handler.infoOverlay.show = () => {};
  handler.infoOverlay.clear = () => {};
  const loaded = new Set<any>();
  const patchSpecies = (sp: any) => {
    if (!loaded.has(sp)) {
      loaded.add(sp);
      sp.loadAssets = () => Promise.resolve();
    }
  };
  const tick = () => new Promise(r => setTimeout(r, 0));

  const oneLine = (s: string) => String(s).replace(/[\t\n]/g, " ");
  out.push(`HDR\tcommon\t${i18next.t("pokedexUiHandler:common")}`);
  out.push(`HDR\trare\t${i18next.t("pokedexUiHandler:rare")}`);
  out.push(`HDR\tcancel\t${i18next.t("menu:cancel")}`);
  out.push(`STYLE\t${TextStyle.SETTINGS_VALUE}\t${TextStyle.SHADOW_TEXT}\t${TextStyle.MONEY_WINDOW}`);
  for (const k of ["onlyEvolutionMove", "onlyRecallMove", "onStarterSelectMove", "byLevelUpMove", "showLevelMoves", "noEggMoves"]) {
    out.push(`NOTE\t${k}\t${oneLine(i18next.t(`pokedexUiHandler:${k}`))}`);
  }
  out.push(`NOTE\tprevoRelearnMove\t${oneLine(i18next.t("pokedexUiHandler:prevoRelearnMove", { level: "%L%" }))}`);
  const named = new Set<number>();
  const moveName = (id: number) => {
    if (!named.has(id)) {
      named.add(id);
      const m = allMoves[id];
      out.push(`MOVE\t${id}\t${m.power}\t${m.accuracy}\t${m.pp}\t${m.type}\t${m.category}\t${oneLine(m.name)}`);
    }
  };

  const special = [
    SpeciesId.PIKACHU, SpeciesId.PIKACHU, SpeciesId.PIKACHU, SpeciesId.PICHU, SpeciesId.RAICHU, SpeciesId.ROTOM, SpeciesId.KYUREM, SpeciesId.NECROZMA,
    SpeciesId.URSHIFU, SpeciesId.ZACIAN, SpeciesId.CALYREX, SpeciesId.MEOWSTIC, SpeciesId.INDEEDEE, SpeciesId.LYCANROC, SpeciesId.TOXTRICITY,
    SpeciesId.SMEARGLE, SpeciesId.CHARIZARD, SpeciesId.GARDEVOIR, SpeciesId.GALLADE, SpeciesId.URSALUNA, SpeciesId.DEOXYS, SpeciesId.SHAYMIN,
    SpeciesId.ALOLA_RAICHU, SpeciesId.GALAR_SLOWKING, SpeciesId.HISUI_ZOROARK, SpeciesId.PALDEA_TAUROS, SpeciesId.ETERNAL_FLOETTE,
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
    const sp: any = rnd.integerInRange(0, 2) === 0 ? speciesDataRegistry.getSpecies(pick(special)) : pick(all);
    const id = sp.speciesId;
    const starter = speciesDataRegistry.getStarter(id);
    const own = speciesDataRegistry.getSpeciesData(id).starter;
    patchSpecies(sp);
    const full = sp.getFullUnlocksData();
    // upstream's starterId is Pichu for Pikachu's plain forms, Pikachu itself for the rest
    const ids = new Set<number>(id === SpeciesId.PIKACHU ? [id, starter, own, SpeciesId.PICHU] : [id, starter, own]);
    const mode = rnd.integerInRange(0, 4);
    for (const s of ids) {
      const e = gameData.dexData[s];
      const sfull = speciesDataRegistry.getSpecies(s).getFullUnlocksData();
      const caught = mode === 0 ? false : mode === 1 ? rnd.integerInRange(0, 1) === 0 : true;
      e.caughtAttr = caught ? (mode === 4 ? sfull : caughtOf(sfull) | (rnd.integerInRange(0, 3) === 0 ? caughtOf(full) : 0n)) : 0n;
      e.seenAttr = rnd.integerInRange(0, 1) === 0 ? 1n : 0n;
      e.caughtCount = 1;
      e.hatchedCount = 0;
    }
    for (const s of ids) {
      const sd = gameData.starterData[s];
      if (sd) {
        sd.eggMoves = rnd.integerInRange(0, 15);
        sd.candyCount = 0;
        sd.friendship = 0;
        sd.classicWinCount = 0;
      }
    }
    const given = rnd.integerInRange(0, 1) === 0 && sp.forms.length > 1 ? { formIndex: rnd.integerInRange(0, sp.forms.length - 1) } : undefined;

    out.push(`CASE\t${c}\t${id}\t${given ? given.formIndex : -1}`);
    for (const s of ids) {
      const e = gameData.dexData[s];
      out.push(`DEX\t${s}\t${e.seenAttr}\t${e.caughtAttr}`);
    }
    for (const s of ids) {
      const sd = gameData.starterData[s];
      if (sd) {
        out.push(`STARTER\t${s}\t${sd.eggMoves}`);
      }
    }
    handler.clear();
    handler.speciesStarterDexEntry = null;
    handler.unlockedVariants = [false, false, false];
    handler.blockInput = false;
    handler.blockInputOverlay = false;
    try {
      handler.show([sp, given, null, undefined, undefined]);
    } catch (err) {
      out.push(`CRASH\tshow\t${oneLine(String(err))}`);
      continue;
    }
    for (let k = rnd.integerInRange(0, 3); k > 0; k--) {
      const b = pick([Button.CYCLE_SHINY, Button.CYCLE_FORM, Button.CYCLE_GENDER, Button.CYCLE_FORM]);
      handler.processInput(b);
      await tick();
      out.push(`PRESS\t${Button[b]}`);
    }
    // the two entries of this lane (MenuOptions: 2 level moves, 3 egg moves)
    for (const option of [2, 3]) {
      config = null;
      line = null;
      shown = -2;
      handler.blockInput = false;
      handler.blockInputOverlay = false;
      handler.setCursor(option);
      const tag = option === 2 ? "LEVEL" : "EGG";
      try {
        handler.processInput(Button.ACTION);
      } catch (err) {
        out.push(`${tag}\tCRASH\t${oneLine(String(err))}`);
        continue;
      }
      await tick();
      if (!config) {
        out.push(`${tag}\t-1\t${line ? oneLine(line) : ""}`);
        continue;
      }
      moveName(shown);
      out.push(`${tag}\t${config.options.length}\t${shown}`);
      for (const o of config.options) {
        shown = -2;
        line = null;
        o.onHover?.();
        if (shown > 0) {
          moveName(shown);
        }
        const icon = o.iconsConfig?.[0]?.frame ?? "-";
        out.push(`E\t${oneLine(o.label)}\t${o.color ?? "-"}\t${o.selectable === false ? 0 : 1}\t${shown}\t${line === null ? "-" : oneLine(line)}\t${icon}`);
      }
      // the list itself: upstream's option handler over the same options, its cursor after each Up / Down
      list.clear();
      // without the icons: the mock has no atlas to measure, and they do not move the cursor
      list.show([{ ...config, options: config.options.map((o: any) => ({ ...o, iconsConfig: undefined })) }]);
      let moves = `CUR\t${list.cursor + list.scrollCursor}:${list.scrollCursor}`;
      let b = Button.DOWN;
      for (let k = 0, run = 0; k < 40; k++, run--) {
        // in runs, so the window is walked from end to end
        if (run <= 0) {
          b = rnd.integerInRange(0, 1) === 0 ? Button.UP : Button.DOWN;
          run = rnd.integerInRange(1, 16);
        }
        list.processInput(b);
        moves += `\t${b === Button.UP ? "U" : "D"}${list.cursor + list.scrollCursor}:${list.scrollCursor}`;
      }
      out.push(moves);
    }
  }
  fs.writeFileSync(outFile, `${out.join("\n")}\n`);
}, 600_000);

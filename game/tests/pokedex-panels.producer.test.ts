/*
 * Upstream half of the species page differential, lane B (base stats, abilities, natures): the real PokedexPageUiHandler, headless, over random dex and
 * starter data. Per case: a species, the player's data, the page opened as the list opens it (now and then on a stored form), a few presses, then ACTION on
 * each of the three menu entries: what the stats overlay is given and the options the list is built from.
 * Run from the checkout's root on the pin with battle-core/tools/balance-overlay-1.12.3.0.patch applied, with GC_PB_OUT=... GC_PB_N=... GC_PB_SEED=...
 *
 * Copy into an upstream checkout as test/tests/zz-dump/gc-pokedex-panels.producer.test.ts.
 */
import { globalScene } from "#app/global-scene";
import { speciesDataRegistry } from "#app/globals/global-species-data-registry";
import { allAbilities } from "#data/data-lists";
import { getNatureName } from "#data/nature";
import { Button } from "#enums/buttons";
import { SpeciesId } from "#enums/species-id";
import { getShortenedStatKey, Stat } from "#enums/stat";
import { TextStyle } from "#enums/text-style";
import { UiMode } from "#enums/ui-mode";
import { variantData } from "#sprites/variant";
import { GameManager } from "#test/framework/game-manager";
import * as fs from "node:fs";
import i18next from "i18next";
import Phaser from "phaser";
import { it } from "vitest";

it("dump pokedex panels", async () => {
  new GameManager(new Phaser.Game({ type: Phaser.HEADLESS }));
  const outFile = process.env.GC_PB_OUT ?? "/tmp/gc_pokedex_panels.txt";
  const cases = Number(process.env.GC_PB_N ?? 600);
  const master = JSON.parse(fs.readFileSync("assets/images/pokemon/variant/_masterlist.json", "utf8"));
  for (const k of Object.keys(master)) {
    variantData[k] = master[k];
  }
  const rnd = new Phaser.Math.RandomDataGenerator(["pokedexpanels", process.env.GC_PB_SEED ?? "4242"]);
  const gameData = globalScene.gameData;
  const handler: any = globalScene.ui.handlers[UiMode.POKEDEX_PAGE];
  const list: any = globalScene.ui.handlers[UiMode.OPTION_SELECT];
  const all = speciesDataRegistry.getAllSpecies();
  const out: string[] = [];
  const pick = <T>(xs: T[]): T => xs[rnd.integerInRange(0, xs.length - 1)];

  // the page's doors to other modes: kept instead of opened
  const ui = handler.getUi();
  let config: any = null;
  let stats: any = null;
  ui.setMode = () => Promise.resolve();
  ui.setModeWithoutClear = (_mode: UiMode, c: any) => ((config = c ?? config), Promise.resolve());
  ui.showText = () => {};
  ui.playSelect = () => {};
  ui.playError = () => {};
  handler.infoOverlay.show = () => {};
  handler.infoOverlay.clear = () => {};
  handler.baseStatsOverlay.show = (values: number[], total: number) => ((stats = [...values, total]), true);
  const loaded = new Set<any>();
  const patchSpecies = (sp: any) => {
    if (!loaded.has(sp)) {
      loaded.add(sp);
      sp.loadAssets = () => Promise.resolve();
    }
  };
  const tick = () => new Promise(r => setTimeout(r, 0));

  const oneLine = (s: string) => String(s).replace(/[\t\n]/g, " ");
  out.push(`HDR\thidden\t${i18next.t("pokedexUiHandler:hidden")}`);
  out.push(`HDR\tpassive\t${i18next.t("pokedexUiHandler:passive")}`);
  out.push(`HDR\tcancel\t${i18next.t("menu:cancel")}`);
  out.push(`STYLE\t${TextStyle.SETTINGS_VALUE}\t${TextStyle.SHADOW_TEXT}\t${TextStyle.MONEY_WINDOW}`);
  for (let n = 0; n < 25; n++) {
    out.push(`NATNAME\t${n}\t${oneLine(getNatureName(n))}\t${oneLine(getNatureName(n, true, true, true))}`);
  }
  [Stat.ATK, Stat.DEF, Stat.SPATK, Stat.SPDEF, Stat.SPD].forEach((s: any, i: number) => out.push(`STATNAME\t${i}\t${i18next.t(getShortenedStatKey(s))}`));
  const named = new Set<number>();
  const abName = (id: number | undefined) => {
    if (id && !named.has(id)) {
      named.add(id);
      out.push(`ABNAME\t${id}\t${oneLine(allAbilities[id].name)}`);
    }
  };

  const special = [
    SpeciesId.PIKACHU, SpeciesId.PICHU, SpeciesId.RAICHU, SpeciesId.HOOPA, SpeciesId.CALYREX, SpeciesId.PALAFIN, SpeciesId.MEOWSTIC, SpeciesId.INDEEDEE,
    SpeciesId.ROTOM, SpeciesId.DEOXYS, SpeciesId.ZYGARDE, SpeciesId.ARCEUS, SpeciesId.OGERPON, SpeciesId.URSALUNA, SpeciesId.BLOODMOON_URSALUNA,
    SpeciesId.GIMMIGHOUL, SpeciesId.GHOLDENGO, SpeciesId.MAGIKARP, SpeciesId.UNOWN,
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
    const ids = new Set<number>([id, starter, own]);
    const mode = rnd.integerInRange(0, 4);
    for (const s of ids) {
      const e = gameData.dexData[s];
      const sfull = speciesDataRegistry.getSpecies(s).getFullUnlocksData();
      const caught = mode === 0 ? false : mode === 1 ? rnd.integerInRange(0, 1) === 0 : true;
      e.caughtAttr = caught ? (mode === 4 ? sfull : caughtOf(sfull) | (rnd.integerInRange(0, 3) === 0 ? caughtOf(full) : 0n)) : 0n;
      e.seenAttr = rnd.integerInRange(0, 2) === 0 ? 1n : 0n;
      e.caughtCount = 1;
      e.hatchedCount = 0;
      // bit n+1 is nature n: sparse, full or none
      const nm = rnd.integerInRange(0, 3);
      e.natureAttr = nm === 0 ? 0 : nm === 1 ? (1 << 26) - 2 : rnd.integerInRange(0, (1 << 26) - 1) & (nm === 2 ? rnd.integerInRange(0, (1 << 26) - 1) : -1);
    }
    for (const s of new Set<number>([starter, own])) {
      const sd = gameData.starterData[s];
      if (sd) {
        sd.abilityAttr = rnd.integerInRange(0, 7);
        sd.passiveAttr = pick([0, 0, 1, 3]);
        sd.candyCount = 0;
        sd.friendship = 0;
        sd.classicWinCount = 0;
      }
    }
    const prefs: any = {};
    const given = rnd.integerInRange(0, 2) === 0 && sp.forms.length > 1 ? { formIndex: rnd.integerInRange(0, sp.forms.length - 1) } : undefined;
    Object.assign(prefs, given ?? {});

    out.push(`CASE\t${c}\t${id}\t${given ? given.formIndex : -1}`);
    for (const s of ids) {
      const e = gameData.dexData[s];
      out.push(`DEX\t${s}\t${e.seenAttr}\t${e.caughtAttr}\t${e.natureAttr}`);
    }
    for (const s of new Set<number>([starter, own])) {
      const sd = gameData.starterData[s];
      if (sd) {
        out.push(`STARTER\t${s}\t${sd.abilityAttr}\t${sd.passiveAttr}`);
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
      out.push(`CRASH show ${err}`);
      continue;
    }
    for (let k = rnd.integerInRange(0, 4); k > 0; k--) {
      const b = pick([Button.CYCLE_SHINY, Button.CYCLE_FORM, Button.CYCLE_GENDER, Button.CYCLE_FORM]);
      handler.processInput(b);
      await tick();
      out.push(`PRESS\t${Button[b]}`);
    }
    // the three entries of this lane (MenuOptions: 0 base stats, 1 abilities, 6 natures)
    for (const option of [0, 1, 6]) {
      config = null;
      stats = null;
      handler.blockInput = false;
      handler.blockInputOverlay = false;
      handler.setCursor(option);
      try {
        handler.processInput(Button.ACTION);
      } catch (err) {
        out.push(`CRASH action ${option} ${err}`);
        continue;
      }
      await tick();
      if (option === 0) {
        out.push(stats ? `STATS\t1\t${stats.join("\t")}` : "STATS\t0");
      } else {
        if (option === 1) {
          abName(handler.ability1);
          abName(handler.ability2);
          abName(handler.abilityHidden);
          abName(handler.passive);
        }
        const tag = option === 1 ? "ABIL" : "NATS";
        if (!config) {
          out.push(`${tag}\t-1`);
        } else {
          out.push(`${tag}\t${config.options.length}`);
          for (const o of config.options) {
            out.push(`E\t${oneLine(o.label)}\t${o.color ?? "-"}\t${o.selectable === false ? 0 : 1}`);
          }
          // the list itself: upstream's option handler over the same options, its cursor after each Up / Down
          list.clear();
          list.show([config]);
          let moves = `CUR\t${list.cursor + list.scrollCursor}:${list.scrollCursor}`;
          let b = Button.DOWN;
          for (let k = 0, run = 0; k < 40; k++, run--) {
            // in runs, so the window is walked from end to end
            if (run <= 0) {
              b = rnd.integerInRange(0, 1) === 0 ? Button.UP : Button.DOWN;
              run = rnd.integerInRange(1, 12);
            }
            list.processInput(b);
            moves += `\t${b === Button.UP ? "U" : "D"}${list.cursor + list.scrollCursor}:${list.scrollCursor}`;
          }
          out.push(moves);
          list.clear();
        }
      }
    }
  }
  fs.writeFileSync(outFile, out.join("\n") + "\n");
});

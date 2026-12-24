/*
 * Upstream half of the species page differential, the buttons that move between pages and toggle the view: LEFT / RIGHT (the species before or after, in the
 * list's order or in the order of all species), B (back to the page the first LEFT / RIGHT left, or leaving the stats view), X (the IV chart in place of the sprite),
 * ZR (back sprite), and the cry that setSpeciesDetails plays. The real PokedexPageUiHandler, headless, over random dex and starter data; the page's doors to
 * other modes (setModeWithoutClear, setModeForceTransition, revertMode) are kept and the page is shown again the way the UI's mode switch does, without clearing it.
 * Per case: a start species, the list it was opened from (a filtered list, none, or one of species that share a form key), the player's data of every species a
 * walk can reach, the preferences the list passes; then the page after show() and after each press. Each press: upstream's return and its sounds, the page it is on
 * (species, form, the previous-pages stack, the list), the stats and back-sprite state, the chart's IVs, the sprite asked for (with `back`), the cries played, and
 * the view of lane A.
 * Run from the checkout's root on the pin with the balance, balance-code and egg-price overlays, with GC_PN_OUT=... GC_PN_N=... GC_PN_STEPS=... GC_PN_SEED=...
 *
 * Copy into an upstream checkout as test/tests/zz-dump/gc-pokedex-nav.producer.test.ts.
 */
import { globalScene } from "#app/global-scene";
import { speciesDataRegistry } from "#app/globals/global-species-data-registry";
import { Button } from "#enums/buttons";
import { GrowthRate } from "#data/exp";
import { SpeciesId } from "#enums/species-id";
import { TextStyle } from "#enums/text-style";
import { UiMode } from "#enums/ui-mode";
import { variantData } from "#sprites/variant";
import { GameManager } from "#test/framework/game-manager";
import { getTextColor } from "#ui/text";
import { toCamelCase, toTitleCase } from "#utils/strings";
import * as fs from "node:fs";
import i18next from "i18next";
import Phaser from "phaser";
import { it } from "vitest";

it("dump pokedex nav", async () => {
  new GameManager(new Phaser.Game({ type: Phaser.HEADLESS }));
  const outFile = process.env.GC_PN_OUT ?? "/tmp/gc_pokedex_nav.txt";
  const cases = Number(process.env.GC_PN_N ?? 600);
  const steps = Number(process.env.GC_PN_STEPS ?? 12);
  const master = JSON.parse(fs.readFileSync("assets/images/pokemon/variant/_masterlist.json", "utf8"));
  for (const k of Object.keys(master)) {
    variantData[k] = master[k];
  }
  const rnd = new Phaser.Math.RandomDataGenerator(["pokedexnav", process.env.GC_PN_SEED ?? "4242"]);
  const gameData = globalScene.gameData;
  const handler: any = globalScene.ui.handlers[UiMode.POKEDEX_PAGE];
  const all = speciesDataRegistry.getAllSpecies();
  const allIds: number[] = all.map((s: any) => s.speciesId);
  const out: string[] = [];
  const pick = <T>(xs: T[]): T => xs[rnd.integerInRange(0, xs.length - 1)];
  const tick = () => new Promise(r => setTimeout(r, 0));

  // the objects the headless harness does not record: visibility, colour, tint, frame and y
  const rec = (o: any) => {
    o.__vis = true;
    o.__tint = -1;
    o.__color = "";
    o.__frame = "";
    o.__y = o.y ?? 0;
    o.setVisible = (v: boolean) => ((o.__vis = v), (o.visible = v), o);
    o.setTint = (v: number) => ((o.__tint = v), o);
    o.clearTint = () => ((o.__tint = -1), o);
    o.setColor = (c: string) => ((o.__color = c), o);
    o.setShadowColor = () => o;
    o.setFrame = (f: any) => ((o.__frame = String(f)), o);
    o.setY = (y: number) => ((o.__y = y), o);
    return o;
  };
  const texts = [
    "pokemonNumberText", "pokemonNameText", "pokemonCategoryText", "pokemonGrowthRateText", "pokemonGrowthRateLabelText", "pokemonLuckText",
    "pokemonLuckLabelText", "pokemonGenderText", "pokemonFormText", "pokemonUncaughtText", "pokemonCaughtCountText", "pokemonHatchedCountText",
    "pokemonCandyCountText",
  ];
  const others = ["shinyOverlay", "type1Icon", "type2Icon", "pokemonCaughtHatchedContainer", "pokemonCandyContainer", "pokemonHatchedIcon", "pokemonSprite", "pokemonCandyDarknessOverlay", "statsContainer"];
  for (const n of [...texts, ...others]) {
    rec(handler[n]);
  }
  for (const i of handler.pokemonShinyIcons) {
    rec(i);
  }
  handler.statsContainer.__vis = false; // the page hides the chart when it is built; rec() above only set up the recording
  let crop = -1;
  handler.pokemonCandyDarknessOverlay.setCrop = (_a: number, _b: number, _c: number, h: number) => ((crop = h), handler.pokemonCandyDarknessOverlay);
  let chartIvs = "-";
  handler.statsContainer.updateIvs = (ivs: number[] | null) => {
    chartIvs = ivs ? ivs.join(",") : "-";
  };

  // the page's doors to other modes, and its sounds
  const ui = handler.getUi();
  let exited = false;
  let sel = 0;
  let err = 0;
  let config: any = null;
  // the species whose data a case wrote: a page for any other one ends the case (that press is not recorded)
  let known = new Set<number>();
  let outOfSet = false;
  const reachable = (species: any) => {
    if (species && !known.has(species.speciesId)) {
      outOfSet = true;
      return false;
    }
    return true;
  };
  ui.setMode = (mode: UiMode, ...args: any[]) => {
    // an evolution list's entry opens the other species' page: shown again, as the UI's mode switch does (a "refresh" is the page staying up)
    if (mode === UiMode.POKEDEX_PAGE && typeof args[0] === "object" && args[0] !== null && reachable(args[0])) {
      crop = -1;
      handler.show(args);
    }
    return Promise.resolve();
  };
  ui.setModeWithoutClear = (_mode: UiMode, c?: any) => {
    config = c ?? config;
    return Promise.resolve();
  };
  ui.setModeForceTransition = (mode: UiMode, ...args: any[]) => {
    if (mode === UiMode.POKEDEX_PAGE && reachable(args[0])) {
      // upstream never resets the candy icon's darkening, so a species with a prevolution (which never sets it) would show the last page's: not followed, the port draws none
      crop = -1;
      handler.show(args);
    }
    return Promise.resolve();
  };
  ui.revertMode = () => {
    exited = true;
    return Promise.resolve(true);
  };
  ui.playSelect = () => {
    sel++;
  };
  ui.playError = () => {
    err++;
  };
  ui.showText = () => undefined;
  handler.showText = () => undefined;
  handler.moveInfoOverlay.show = () => true;
  handler.moveInfoOverlay.clear = () => undefined;
  handler.infoOverlay.show = () => {};
  handler.infoOverlay.clear = () => {};

  // every species: the sprite it is asked for (with `back`) and the cries it plays
  let asked = "";
  let cries: string[] = [];
  const cryOf = function (this: any) {
    cries.push(`${this.speciesId}:${this.formIndex}=${this.getCryKey(this.formIndex)}`);
  };
  for (const sp of all as any[]) {
    sp.loadAssets = (female: boolean, formIndex: number, shiny: boolean, variant: number, _start?: boolean, back?: boolean) => {
      // the sprite's own call passes `back`; the one before the cry (same arguments) does not
      if (back !== undefined) {
        asked = `${female ? 1 : 0},${formIndex},${shiny ? 1 : 0},${variant ?? 0},${back ? 1 : 0}`;
      }
      return Promise.resolve();
    };
    sp.cry = cryOf;
    for (const f of sp.forms) {
      f.cry = cryOf;
    }
  }

  const shadow = getTextColor(TextStyle.SHADOW_TEXT, false);
  const darkMask = () => {
    const lines = String(handler.optionSelectText.text).split("\n");
    return lines.map((l: string) => (l.includes(`[color=${shadow}]`) ? "1" : "0")).join("");
  };
  const V = (o: any) => (o.__vis ? 1 : 0);
  const view = () => {
    const h = handler;
    const icons = h.pokemonShinyIcons.map((i: any) => (i.__vis ? String(i.__tint) : "-")).join(",");
    const f = [
      h.pokemonNumberText.text,
      h.pokemonNumberText.__color === getTextColor(TextStyle.SUMMARY_DEX_NUM_GOLD, false) ? "gold" : "plain",
      h.pokemonNameText.text,
      h.pokemonCategoryText.text,
      V(h.pokemonGrowthRateLabelText),
      h.pokemonGrowthRateText.text,
      V(h.shinyOverlay),
      h.pokemonGenderText.text,
      h.pokemonLuckText.__vis ? `${h.pokemonLuckText.text}/${h.pokemonLuckText.__tint}` : "-",
      h.type1Icon.__vis ? h.type1Icon.__frame : "-",
      h.type2Icon.__vis ? h.type2Icon.__frame : "-",
      h.pokemonFormText.__vis ? `${h.pokemonFormText.text}@${h.pokemonFormText.__y}` : "-",
      V(h.pokemonUncaughtText),
      h.pokemonCaughtHatchedContainer.__vis ? `${h.pokemonCaughtCountText.text}` : "-",
      h.pokemonCaughtHatchedContainer.__vis && h.pokemonHatchedIcon.__vis ? `${h.pokemonHatchedIcon.__frame}:${h.pokemonHatchedCountText.text}` : "-",
      h.pokemonCandyContainer.__vis ? `${h.pokemonCandyCountText.text}/${crop}` : "-",
      icons,
      h.pokemonSprite.__tint,
      asked,
      darkMask(),
      h.cursor,
      `${h.canCycleShiny ? 1 : 0}${h.canCycleForm ? 1 : 0}${h.canCycleGender ? 1 : 0}`,
    ];
    return f.join("\t");
  };
  const n = (v: any) => (v === undefined ? -1 : v === true ? 1 : v === false ? 0 : v);
  const prefsOf = (p: any) => (p ? `${n(p.shiny)},${n(p.formIndex)},${n(p.female)},${n(p.variant)}` : "-");
  // where the page is: species, form, the pages B returns to, the list, both preference sets, the stats view and the back sprite
  const where = () =>
    [
      handler.species.speciesId,
      handler.formIndex,
      handler.previousSpecies.length,
      handler.previousSpecies.map((s: any) => s.speciesId).join(","),
      handler.filteredIndices ? handler.filteredIndices.length : -1,
      prefsOf(handler.savedStarterPreferences),
      prefsOf(handler.starterPreferences),
      handler.statsMode ? 1 : 0,
      V(handler.statsContainer),
      chartIvs,
      V(handler.pokemonSprite),
      handler.showBackSprite ? 1 : 0,
      handler.speciesStarterDexEntry?.seenAttr ? 1 : 0,
      handler.unlockedVariants.map((u: boolean) => (u ? 1 : 0)).join(""),
    ].join("\t");

  // species whose forms matter, and the form keys several species share
  const special = [
    SpeciesId.PIKACHU, SpeciesId.PICHU, SpeciesId.RAICHU, SpeciesId.MANAPHY, SpeciesId.PHIONE, SpeciesId.MEOWSTIC, SpeciesId.INDEEDEE,
    SpeciesId.BASCULEGION, SpeciesId.HOOPA, SpeciesId.CALYREX, SpeciesId.PALAFIN, SpeciesId.GIMMIGHOUL, SpeciesId.GHOLDENGO, SpeciesId.FERALIGATR,
    SpeciesId.DARKRAI, SpeciesId.DRAMPA, SpeciesId.UNOWN, SpeciesId.CHARIZARD, SpeciesId.VENUSAUR, SpeciesId.ARCEUS, SpeciesId.BURMY, SpeciesId.SHELLOS,
    SpeciesId.MAGIKARP, SpeciesId.FRILLISH, SpeciesId.ETERNATUS, SpeciesId.DEOXYS, SpeciesId.ROTOM, SpeciesId.OGERPON, SpeciesId.URSALUNA,
    SpeciesId.BLOODMOON_URSALUNA, SpeciesId.ALOLA_RAICHU, SpeciesId.GALAR_DARMANITAN, SpeciesId.PALDEA_TAUROS, SpeciesId.SILVALLY, SpeciesId.ZYGARDE,
  ].filter(id => id !== undefined);
  const byKey = new Map<string, number[]>();
  for (const s of all as any[]) {
    for (const f of s.forms) {
      const k = f.formKey as string;
      if (!byKey.has(k)) {
        byKey.set(k, []);
      }
      if (!byKey.get(k)!.includes(s.speciesId)) {
        byKey.get(k)!.push(s.speciesId);
      }
    }
  }
  const sharedKeys = [...byKey.entries()].filter(([, v]) => v.length >= 3);
  const caughtOf = (full: bigint) => {
    let v = 0n;
    for (let b = 0n; b < 24n; b++) {
      if ((full >> b) & 1n && rnd.integerInRange(0, 2) > 0) {
        v |= 1n << b;
      }
    }
    return v;
  };

  // the growth rates' names and the special categories, as in lane A
  for (const g of [0, 1, 2, 3, 4, 5]) {
    const readable = toTitleCase(GrowthRate[g]);
    const key = `growth:${toCamelCase(readable)}`;
    out.push(`GROWTH\t${g}\t${i18next.exists(key) ? i18next.t(key as any) : readable}`);
  }
  for (const k of [
    "megaFeraligatrCategory", "megaDarkraiCategory", "megaMeowsticCategory", "megaDrampaCategory", "hoopaUnboundCategory", "calyrexRiderCategory",
    "palafinHeroCategory", "gimmighoulRoamingCategory",
  ]) {
    out.push(`CATKEY\t${k}\t${i18next.t(`pokemonCategory:${k}` as any)}`);
  }
  for (const s of all as any[]) {
    const forms = s.forms.length > 0 ? s.forms : [{ formKey: "" }];
    forms.forEach((f: any, i: number) => {
      if (s.getTms(f.formKey).length === 0) {
        out.push(`NOTM\t${s.speciesId}\t${i}`);
      }
    });
  }
  // the order of all species, which LEFT / RIGHT walk when no list was passed
  out.push(`ALL\t${allIds.join(",")}`);

  const emitDex = (id: number) => {
    const e = gameData.dexData[id];
    out.push(`DEX\t${id}\t${e.seenAttr}\t${e.caughtAttr}\t${e.caughtCount}\t${e.hatchedCount}\t${e.ivs.join(",")}`);
  };
  // the data of one species (and the starters its page reads), random but the same way for every species of a case
  const randomise = (id: number, rich: boolean, done: Set<number>) => {
    const sp: any = speciesDataRegistry.getSpecies(id);
    const starter = speciesDataRegistry.getStarter(id);
    const own = speciesDataRegistry.getSpeciesData(id).starter;
    const ids = new Set<number>([id, starter, own]);
    if (id === SpeciesId.PIKACHU) {
      ids.add(SpeciesId.PICHU);
    }
    const full = sp.getFullUnlocksData();
    const mode = rich ? pick([3, 4]) : rnd.integerInRange(0, 4);
    for (const s of ids) {
      if (done.has(s)) {
        continue;
      }
      done.add(s);
      const e = gameData.dexData[s];
      const sfull = speciesDataRegistry.getSpecies(s).getFullUnlocksData();
      const caught = mode === 0 ? false : mode === 1 ? rnd.integerInRange(0, 1) === 0 : true;
      e.caughtAttr = caught ? (mode === 4 ? sfull : caughtOf(sfull) | (rnd.integerInRange(0, 3) === 0 ? caughtOf(full) : 0n)) : 0n;
      if (rnd.integerInRange(0, 3) === 0) {
        e.caughtAttr &= ~pick([4n, 8n]);
      }
      if (caught && rnd.integerInRange(0, 3) === 0) {
        e.caughtAttr |= BigInt(rnd.integerInRange(0, (1 << 24) - 1));
      }
      e.seenAttr = rnd.integerInRange(0, 2) === 0 ? 1n : 0n;
      e.caughtCount = pick([0, 1, 2, 5, 40, 1234]);
      e.hatchedCount = pick([0, 1, 7, 30]);
      e.natureAttr = rnd.integerInRange(0, 1 << 26);
      e.ivs = [0, 1, 2, 3, 4, 5].map(() => pick([0, 15, 31, rnd.integerInRange(0, 31)]));
      const sd = gameData.starterData[s];
      if (sd) {
        sd.candyCount = pick([0, 3, 50, 999, 9999]);
        sd.friendship = pick([0, 5, 30, 200]);
        sd.abilityAttr = rnd.integerInRange(0, 7);
        sd.passiveAttr = pick([0, 1, 3]);
        sd.classicWinCount = pick([0, 0, 2]);
        sd.eggMoves = rnd.integerInRange(0, 15);
        sd.valueReduction = pick([0, 1, 2]);
      }
    }
    return ids;
  };

  // "EVO": the menu on its Evolutions entry, A, then a random entry of the list it opens (a prevolution, an evolution or a form: not a header or Cancel)
  const PRESSES: (Button | "EVO")[] = [
    Button.LEFT, Button.LEFT, Button.RIGHT, Button.RIGHT, Button.RIGHT, Button.CANCEL, Button.CYCLE_TERA, Button.CYCLE_TERA, Button.CYCLE_ABILITY,
    Button.UP, Button.DOWN, Button.CYCLE_SHINY, Button.CYCLE_FORM, Button.CYCLE_GENDER, "EVO", "EVO",
  ];
  for (let c = 0; c < cases; c++) {
    // the list the page was opened from, and the species it opens on
    const kind = rnd.integerInRange(0, 6);
    let list: number[] | null = null;
    let start: number;
    let givenForm: number | undefined;
    if (kind <= 1) {
      // a filtered list of up to nine species
      const size = pick([1, 2, 2, 3, 5, 9]);
      list = [];
      while (list.length < size) {
        const id = rnd.integerInRange(0, 3) === 0 ? pick(special) : pick(allIds);
        if (!list.includes(id)) {
          list.push(id);
        }
      }
      start = rnd.integerInRange(0, 7) === 0 ? pick(allIds) : pick(list);
    } else if (kind === 2) {
      list = null;
      start = rnd.integerInRange(0, 3) === 0 ? pick(special) : pick(allIds);
    } else if (kind === 3) {
      // the first or last of all species, where the order wraps
      list = rnd.integerInRange(0, 1) === 0 ? null : [allIds[allIds.length - 1], allIds[0], allIds[1]];
      start = pick([allIds[0], allIds[allIds.length - 1], allIds[1]]);
    } else {
      // species that share a form key: the key is followed from page to page
      const [key, ids] = pick(sharedKeys);
      const size = Math.min(ids.length, pick([3, 4, 6, 8]));
      list = [];
      while (list.length < size) {
        const id = pick(ids);
        if (!list.includes(id)) {
          list.push(id);
        }
      }
      start = pick(list);
      const sp: any = speciesDataRegistry.getSpecies(start);
      const idx = sp.forms.findIndex((f: any) => f.formKey === key);
      givenForm = idx >= 0 ? idx : undefined;
    }
    // the data of every species a walk can reach: the list, and the all-species order around the start (B returns to the start with no list)
    const startIdx = allIds.indexOf(start);
    const reach = new Set<number>(list ?? []);
    reach.add(start);
    for (let d = -(steps + 1); d <= steps + 1; d++) {
      reach.add(allIds[(startIdx + d + allIds.length * 4) % allIds.length]);
    }
    // the evolution family of each of them, and a few neighbours of those: an Evolutions entry opens one
    for (const id of [...reach]) {
      for (const rel of [...speciesDataRegistry.getPrevolutionChain(id), ...speciesDataRegistry.getEvolutionChain(id)]) {
        const at = allIds.indexOf(rel);
        if (at < 0) {
          continue;
        }
        for (let d = -2; d <= 2; d++) {
          reach.add(allIds[(at + d + allIds.length * 4) % allIds.length]);
        }
      }
    }
    known = new Set(reach);
    outOfSet = false;
    const rich = rnd.integerInRange(0, 3) === 0;
    const done = new Set<number>();
    const need = new Set<number>();
    for (const id of reach) {
      for (const s of randomise(id, rich && id === start, done)) {
        need.add(s);
      }
    }
    const sp: any = speciesDataRegistry.getSpecies(start);
    let given: any;
    if (rnd.integerInRange(0, 2) > 0) {
      const maybe = (xs: any[]) => (rnd.integerInRange(0, 2) === 0 ? undefined : pick(xs));
      const p: any = {};
      p.shiny = maybe([true, false]);
      p.variant = maybe([0, 1, 2]);
      p.female = maybe([true, false]);
      p.formIndex = givenForm ?? (sp.forms.length > 0 ? maybe([...new Array(sp.forms.length).keys()]) : undefined);
      for (const k of Object.keys(p)) {
        if (p[k] === undefined) {
          delete p[k];
        }
      }
      given = p;
    } else if (givenForm !== undefined) {
      given = { shiny: false, female: true, variant: 0, formIndex: givenForm };
    }

    out.push(`CASE\t${c}\t${start}\t${list ? list.join(",") : "-"}\t${sp.name}`);
    for (const id of need) {
      emitDex(id);
      const sd = gameData.starterData[id];
      if (sd) {
        out.push(`STARTER\t${id}\t${sd.candyCount}\t${sd.friendship}\t${sd.abilityAttr}\t${sd.passiveAttr}\t${sd.classicWinCount}\t${sd.eggMoves}`);
      }
    }
    // the species' names and categories, the form names: the views read them
    for (const id of reach) {
      const r: any = speciesDataRegistry.getSpecies(id);
      out.push(`NAME\t${id}\t${r.name}\t${r.category}`);
      for (let f = 0; f < Math.max(1, r.forms.length); f++) {
        out.push(`FT\t${id}\t${f}\t${r.getFormNameToDisplay(f)}`);
      }
    }
    const P = given ?? { shiny: false, female: true, variant: 0 };
    out.push(`PREF\t${given ? 1 : 0}\t${n(P.shiny)}\t${n(P.formIndex)}\t${n(P.female)}\t${n(P.variant)}`);
    // a first open: upstream keeps the last page's dex entry and unlocked variants around
    handler.clear();
    handler.previousSpecies = [];
    handler.previousStarterPreferences = [];
    handler.speciesStarterDexEntry = null;
    handler.unlockedVariants = [false, false, false];
    exited = false;
    asked = "";
    cries = [];
    crop = -1;
    chartIvs = "-";
    try {
      handler.show([sp, given, list, undefined, undefined]);
    } catch (e) {
      out.push(`CRASH show ${e}`);
      continue;
    }
    await tick();
    out.push(`CRY\t${cries.join("|")}`);
    out.push(`WHERE\t${where()}`);
    out.push(`VIEW\t${view()}`);
    for (let k = 0; k < steps && !exited; k++) {
      const b = pick(PRESSES);
      let ok: boolean;
      sel = err = 0;
      cries = [];
      let name: string;
      try {
        if (b === "EVO") {
          for (let guard = 0; handler.cursor !== 8 && guard < 12; guard++) {
            handler.processInput(Button.DOWN);
          }
          config = null;
          sel = err = 0;
          cries = [];
          handler.processInput(Button.ACTION);
          await tick();
          const cand: any[] = (config?.options ?? []).slice(0, -1).filter((o: any) => o.selectable !== false);
          const k = cand.length > 0 ? rnd.integerInRange(0, cand.length - 1) : -1;
          if (k >= 0) {
            cand[k].handler();
          }
          name = `EVO:${k}`;
          ok = true;
        } else {
          name = Button[b];
          ok = handler.processInput(b);
        }
      } catch (e) {
        out.push(`CRASH input ${String(b)} ${e}`);
        break;
      }
      await tick();
      if (outOfSet) {
        break;
      }
      out.push(`PRESS\t${name}\t${ok ? 1 : 0}\t${sel}\t${err}\t${exited ? 1 : 0}`);
      if (exited) {
        break;
      }
      out.push(`CRY\t${cries.join("|")}`);
      out.push(`WHERE\t${where()}`);
      out.push(`VIEW\t${view()}`);
    }
  }
  fs.writeFileSync(outFile, out.join("\n") + "\n");
});

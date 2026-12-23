/*
 * Upstream half of the species page differential, lane A (the main view): the real PokedexPageUiHandler, headless, over random dex and starter data.
 * Per case: a species, the player's data it reads (its dex entry, its starter's, the starter data), the preferences the list passes; then the page as
 * show() leaves it and after a run of UP / DOWN / cycle shiny / form / gender presses. Each view: the texts, what is visible, the icons' frames and
 * tints, the sprite it asks for, the darkened menu entries, the menu cursor.
 * Run from the checkout's root (it reads assets/images/pokemon/variant/_masterlist.json, which the harness does not load) on the pin with
 * battle-core/tools/balance-overlay-1.12.3.0.patch applied, with GC_PP_OUT=... GC_PP_N=... GC_PP_SEED=...
 *
 * Copy into an upstream checkout as test/tests/zz-dump/gc-pokedex-page.producer.test.ts.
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

it("dump pokedex page", async () => {
  new GameManager(new Phaser.Game({ type: Phaser.HEADLESS }));
  const outFile = process.env.GC_PP_OUT ?? "/tmp/gc_pokedex_page.txt";
  const cases = Number(process.env.GC_PP_N ?? 600);
  const steps = Number(process.env.GC_PP_STEPS ?? 10);
  const master = JSON.parse(fs.readFileSync("assets/images/pokemon/variant/_masterlist.json", "utf8"));
  for (const k of Object.keys(master)) {
    variantData[k] = master[k];
  }
  const rnd = new Phaser.Math.RandomDataGenerator(["pokedexpage", process.env.GC_PP_SEED ?? "4242"]);
  const gameData = globalScene.gameData;
  const handler: any = globalScene.ui.handlers[UiMode.POKEDEX_PAGE];
  const all = speciesDataRegistry.getAllSpecies();
  const out: string[] = [];
  const pick = <T>(xs: T[]): T => xs[rnd.integerInRange(0, xs.length - 1)];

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
  const others = ["shinyOverlay", "type1Icon", "type2Icon", "pokemonCaughtHatchedContainer", "pokemonCandyContainer", "pokemonHatchedIcon", "pokemonSprite", "pokemonCandyDarknessOverlay"];
  for (const n of [...texts, ...others]) {
    rec(handler[n]);
  }
  for (const i of handler.pokemonShinyIcons) {
    rec(i);
  }
  let crop = -1;
  handler.pokemonCandyDarknessOverlay.setCrop = (_a: number, _b: number, _c: number, h: number) => ((crop = h), handler.pokemonCandyDarknessOverlay);
  let asked = "";
  const loaded = new Set<any>();
  const patchSpecies = (sp: any) => {
    if (loaded.has(sp)) {
      return;
    }
    loaded.add(sp);
    sp.loadAssets = (female: boolean, formIndex: number, shiny: boolean, variant: number) => {
      asked = `${female ? 1 : 0},${formIndex},${shiny ? 1 : 0},${variant ?? 0}`;
      return Promise.resolve();
    };
  };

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

  // species worth showing often: forms, gender forms, regional forms, the special-cased ones
  const special = [
    SpeciesId.PIKACHU, SpeciesId.PICHU, SpeciesId.RAICHU, SpeciesId.MANAPHY, SpeciesId.PHIONE, SpeciesId.MEOWSTIC, SpeciesId.INDEEDEE,
    SpeciesId.BASCULEGION, SpeciesId.HOOPA, SpeciesId.CALYREX, SpeciesId.PALAFIN, SpeciesId.GIMMIGHOUL, SpeciesId.GHOLDENGO, SpeciesId.FERALIGATR,
    SpeciesId.DARKRAI, SpeciesId.DRAMPA, SpeciesId.UNOWN, SpeciesId.CHARIZARD, SpeciesId.VENUSAUR, SpeciesId.ARCEUS, SpeciesId.BURMY, SpeciesId.SHELLOS,
    SpeciesId.MAGIKARP, SpeciesId.FRILLISH, SpeciesId.ETERNATUS, SpeciesId.DEOXYS, SpeciesId.ROTOM, SpeciesId.OGERPON, SpeciesId.URSALUNA,
    SpeciesId.BLOODMOON_URSALUNA, SpeciesId.ALOLA_RAICHU, SpeciesId.GALAR_DARMANITAN, SpeciesId.PALDEA_TAUROS, SpeciesId.SILVALLY, SpeciesId.ZYGARDE,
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

  const emitDex = (id: number) => {
    const e = gameData.dexData[id];
    out.push(`DEX\t${id}\t${e.seenAttr}\t${e.caughtAttr}\t${e.caughtCount}\t${e.hatchedCount}`);
  };

  // the growth rates' names as the page writes them
  for (const g of [0, 1, 2, 3, 4, 5]) {
    const readable = toTitleCase(GrowthRate[g]);
    const key = `growth:${toCamelCase(readable)}`;
    out.push(`GROWTH\t${g}\t${i18next.exists(key) ? i18next.t(key as any) : readable}`);
  }
  // the special categories' texts (setSpeciesDetails)
  for (const k of [
    "megaFeraligatrCategory", "megaDarkraiCategory", "megaMeowsticCategory", "megaDrampaCategory", "hoopaUnboundCategory", "calyrexRiderCategory",
    "palafinHeroCategory", "gimmighoulRoamingCategory",
  ]) {
    out.push(`CATKEY\t${k}\t${i18next.t(`pokemonCategory:${k}` as any)}`);
  }
  // the species (and forms) with no TM move at all: the TM Moves entry is dim for them (the port has no TM table yet)
  for (const s of all) {
    const forms = s.forms.length > 0 ? s.forms : [{ formKey: "" }];
    forms.forEach((f: any, i: number) => {
      if (s.getTms(f.formKey).length === 0) {
        out.push(`NOTM\t${s.speciesId}\t${i}`);
      }
    });
  }
  // the species whose category line changes with the form, Pikachu (whose plain forms count as Pichu's) and a few with shiny variants
  const byForm = [
    SpeciesId.PIKACHU, SpeciesId.PIKACHU, SpeciesId.PIKACHU, SpeciesId.HOOPA, SpeciesId.CALYREX, SpeciesId.PALAFIN, SpeciesId.GIMMIGHOUL, SpeciesId.FERALIGATR, SpeciesId.DARKRAI,
    SpeciesId.MEOWSTIC, SpeciesId.DRAMPA, SpeciesId.VENUSAUR, SpeciesId.CHARIZARD, SpeciesId.GENGAR,
  ];
  for (let c = 0; c < cases; c++) {
    // one case in ten: one of those, caught, opened on any of its forms with a shiny variant asked for
    const rich = rnd.integerInRange(0, 9) === 0;
    const sp: any = rich
      ? speciesDataRegistry.getSpecies(pick(byForm))
      : rnd.integerInRange(0, 3) === 0 ? speciesDataRegistry.getSpecies(pick(special)) : pick(all);
    const id = sp.speciesId;
    // two notions of "starter": the registry's getStarter (the dex/caught masks) and the species data's own `starter` (the page's starterId: candies,
    // abilities and passives; Pikachu's is Pichu for its plain forms)
    const starter = speciesDataRegistry.getStarter(id);
    const own = speciesDataRegistry.getSpeciesData(id).starter;
    patchSpecies(sp);
    const full = sp.getFullUnlocksData();
    const ids = new Set<number>([id, starter, own]);
    const mode = rich ? pick([3, 4]) : rnd.integerInRange(0, 4);
    for (const s of ids) {
      const e = gameData.dexData[s];
      const sfull = speciesDataRegistry.getSpecies(s).getFullUnlocksData();
      const caught = mode === 0 ? false : mode === 1 ? rnd.integerInRange(0, 1) === 0 : true;
      e.caughtAttr = caught ? (mode === 4 ? sfull : caughtOf(sfull) | (rnd.integerInRange(0, 3) === 0 ? caughtOf(full) : 0n)) : 0n;
      // one gender only, more often than the draw above gives it
      if (rnd.integerInRange(0, 3) === 0) {
        e.caughtAttr &= ~pick([4n, 8n]);
      }
      // bits the species can't unlock (the page masks them away)
      if (caught && rnd.integerInRange(0, 3) === 0) {
        e.caughtAttr |= BigInt(rnd.integerInRange(0, (1 << 24) - 1));
      }
      e.seenAttr = rnd.integerInRange(0, 2) === 0 ? 1n : 0n;
      e.caughtCount = pick([0, 1, 2, 5, 40, 1234]);
      e.hatchedCount = pick([0, 1, 7, 30]);
      e.natureAttr = rnd.integerInRange(0, 1 << 26);
      e.ivs = [0, 1, 2, 3, 4, 5].map(() => pick([0, 15, 31]));
    }
    const starterKeys = new Set<number>([starter, own]);
    for (const s of starterKeys) {
      const sd = gameData.starterData[s];
      if (!sd) {
        continue;
      }
      sd.candyCount = pick([0, 3, 50, 999, 9999]);
      sd.friendship = pick([0, 5, 30, 200]);
      sd.abilityAttr = rnd.integerInRange(0, 7);
      sd.passiveAttr = pick([0, 1, 3]);
      sd.classicWinCount = pick([0, 0, 2]);
      sd.eggMoves = rnd.integerInRange(0, 15);
      sd.valueReduction = pick([0, 1, 2]);
    }
    const prefs: any = {};
    if (rnd.integerInRange(0, 2) > 0) {
      const maybe = (xs: any[]) => (rnd.integerInRange(0, 2) === 0 ? undefined : pick(xs));
      prefs.shiny = maybe([true, false]);
      prefs.variant = maybe([0, 1, 2]);
      prefs.female = maybe([true, false]);
      prefs.formIndex = sp.forms.length > 0 ? maybe([...new Array(sp.forms.length).keys()]) : undefined;
      for (const k of Object.keys(prefs)) {
        if (prefs[k] === undefined) {
          delete prefs[k];
        }
      }
    }
    let given = rnd.integerInRange(0, 2) === 0 ? undefined : { ...prefs };
    if (rich) {
      given = { formIndex: rnd.integerInRange(0, Math.max(0, sp.forms.length - 1)), shiny: pick([true, true, false]), variant: pick([0, 1, 2]) };
      const female = pick([true, false, undefined]);
      if (female !== undefined) {
        (given as any).female = female;
      }
      // Pikachu's forms share Pichu's dex for some and not for others: Pichu caught as female only, Pikachu as both
      if (id === SpeciesId.PIKACHU && rnd.integerInRange(0, 1) === 0) {
        gameData.dexData[SpeciesId.PICHU].caughtAttr = (gameData.dexData[SpeciesId.PICHU].caughtAttr | 1n | 8n) & ~4n;
        gameData.dexData[SpeciesId.PIKACHU].caughtAttr |= 1n | 4n | 8n;
      }
    }

    out.push(`CASE\t${c}\t${id}\t${starter}\t${own}\t${sp.name}\t${sp.category}`);
    for (let f = 0; f < Math.max(1, sp.forms.length); f++) {
      out.push(`FT\t${f}\t${sp.getFormNameToDisplay(f)}`);
    }
    for (const s of ids) {
      emitDex(s);
    }
    for (const s of starterKeys) {
      const sd = gameData.starterData[s];
      if (sd) {
        out.push(`STARTER\t${s}\t${sd.candyCount}\t${sd.friendship}\t${sd.abilityAttr}\t${sd.passiveAttr}\t${sd.classicWinCount}\t${sd.eggMoves}`);
      }
    }
    const P = given ?? { shiny: false, female: true, variant: 0 };
    const n = (v: any) => (v === undefined ? -1 : v === true ? 1 : v === false ? 0 : v);
    out.push(`PREF\t${given ? 1 : 0}\t${n(P.shiny)}\t${n(P.formIndex)}\t${n(P.female)}\t${n(P.variant)}`);
    handler.clear();
    // a first open: upstream keeps the last page's dex entry (read before it is replaced) and unlocked variants around
    handler.speciesStarterDexEntry = null;
    handler.unlockedVariants = [false, false, false];
    asked = "";
    crop = -1;
    try {
      handler.show([sp, given, null, undefined, undefined]);
    } catch (err) {
      out.push(`CRASH show ${err}`);
      continue;
    }
    out.push(`VIEW\t${view()}`);
    for (let k = 0; k < steps; k++) {
      const b = pick([Button.UP, Button.DOWN, Button.CYCLE_SHINY, Button.CYCLE_FORM, Button.CYCLE_GENDER, Button.CYCLE_SHINY, Button.CYCLE_FORM]);
      let ok: boolean;
      try {
        ok = handler.processInput(b);
      } catch (err) {
        out.push(`CRASH input ${Button[b]} ${err}`);
        break;
      }
      await Promise.resolve();
      out.push(`PRESS\t${Button[b]}\t${ok ? 1 : 0}`);
      out.push(`VIEW\t${view()}`);
    }
  }
  fs.writeFileSync(outFile, out.join("\n") + "\n");
});

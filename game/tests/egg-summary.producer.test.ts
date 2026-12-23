/*
 * Upstream half of the Egg Summary differential (game/tests/egsummary_model_test.c): the real EggSummaryUiHandler and PokemonHatchInfoContainer, headless,
 * over random batches of hatched eggs.
 *
 * Per case: a random profile (each hatched species' dex entry, starter entry and candy are set to random values first), then the batch hatched the way
 * EggLapsePhase.hatchEggSilently + EggSummaryPhase.start do it (the Pokemon from Egg.generatePlayerPokemon under the egg's seed, then, one after the
 * other, setDex() and updatePokemon(), so every hatch sees what the earlier ones left); then handler.show():
 *   HATCH   what the model is given for each egg, in hatch order (the Pokemon, the profile just before its hatch, what the profile holds afterwards,
 *           the species' egg tier, root abilities and egg moves)
 *   ORDER   the order show() leaves them in (indexes into the HATCH lines): tier, then species number, ties in hatch order
 *   INFO    for every hatch, what PokemonHatchInfoContainer.showHatchInfo leaves on its texts: the name, the number, the candy, the gender and its (+),
 *           the form, the ability and the colour of its label, the nature, the shiny star and its (+), the six IVs with their differences, the four egg
 *           moves, the egg's tier frame (the Phaser text objects of the headless scene keep no colour or visibility: they are wrapped to record what the
 *           handler sets on them)
 *   ICON    after show(): each container of the grid: visible, the shiny star, the hidden ability capsule, the owned ball, the egg move marker, the icon's
 *           animation mode (the helper is replaced by a recorder)
 *   NAV     300 UP / DOWN / LEFT / RIGHT presses through the handler's ScrollableGridHelper: whether it moved, the cursor, the scroll position, the hatch
 *           shown in the info container, and every container's state
 * plus the names (species, forms, abilities, natures, moves) and the short stat names the texts use. Run with TZ=UTC.
 *
 * Copy into an upstream checkout as test/tests/zz-dump/gc-egg-summary.producer.test.ts. GC_ES_N cases (default 14), GC_ES_SEED, GC_ES_OUT.
 * The checkout is the pin with battle-core/tools/balance-overlay-1.12.3.0.patch applied (the port's data are 1.12.3.0's: abilities, egg moves, forms; see
 * battle-core/tools/BALANCE-OVERLAY.md). On the plain pin 38 species have other egg moves than the port's table.
 */
import { globalScene } from "#app/global-scene";
import { speciesDataRegistry } from "#app/globals/global-species-data-registry";
import { speciesEggMoves } from "#balance/egg-moves";
import { allMoves } from "#data/data-lists";
import { Egg, EGG_SEED } from "#data/egg";
import { EggHatchData } from "#data/egg-hatch-data";
import { getNatureName } from "#data/nature";
import { Button } from "#enums/buttons";
import { PokemonType } from "#enums/pokemon-type";
import { getShortenedStatKey } from "#enums/stat";
import { TextStyle } from "#enums/text-style";
import { UiMode } from "#enums/ui-mode";
import { GameManager } from "#test/framework/game-manager";
import { getTextColor } from "#ui/text";
import { toPascalCase } from "#utils/strings";
import * as fs from "node:fs";
import i18next from "i18next";
import Phaser from "phaser";
import { it } from "vitest";

it("dump egg summary", async () => {
  new GameManager(new Phaser.Game({ type: Phaser.HEADLESS }));
  const outFile = process.env.GC_ES_OUT ?? "/tmp/gc_egg_summary.txt";
  const cases = Number(process.env.GC_ES_N ?? 14);
  const seed = process.env.GC_ES_SEED ?? "4242";
  const rnd = new Phaser.Math.RandomDataGenerator(["eggsummary", seed]);
  const gameData = globalScene.gameData;
  const handler: any = globalScene.ui.handlers[UiMode.EGG_HATCH_SUMMARY];
  const info: any = handler.infoContainer;

  const BLUE = getTextColor(TextStyle.SUMMARY_BLUE, false);
  const WINDOW = getTextColor(TextStyle.WINDOW, false);
  const MONEY = getTextColor(TextStyle.MONEY, false);
  const GOLD = getTextColor(TextStyle.SUMMARY_GOLD, false);
  const colour = (c: string | undefined) => (c === BLUE ? "blue" : c === WINDOW ? "window" : c === MONEY ? "money" : c === GOLD ? "gold" : c === undefined ? "none" : `other:${c}`);

  // the headless text and image objects keep no colour, visibility, tint or frame: record what the handler sets
  const rec = (o: any) => {
    if (!o || o._rec) return o;
    o._rec = true;
    for (const [m, key] of [
      ["setVisible", "_v"],
      ["setColor", "_color"],
      ["setShadowColor", "_shadow"],
      ["setFrame", "_frame"],
    ] as const) {
      const orig = o[m]?.bind(o);
      o[m] = (...a: any[]) => {
        o[key] = a[0];
        return orig ? orig(...a) : o;
      };
    }
    const origTint = o.setTint?.bind(o);
    o.setTint = (...a: any[]) => {
      o._tint = a;
      return origTint ? origTint(...a) : o;
    };
    const origClear = o.clearTint?.bind(o);
    o.clearTint = () => {
      o._tint = null;
      return origClear ? origClear() : o;
    };
    return o;
  };
  const watched = [
    "pokemonNumberText", "pokemonNameText", "pokemonCandyCountText", "pokemonGenderText", "pokemonGenderNewText", "pokemonFormLabelText", "pokemonFormText",
    "pokemonAbilityLabelText", "pokemonAbilityText", "pokemonNatureLabelText", "pokemonNatureText", "pokemonShinyIcon", "pokemonShinyNewIcon", "pokemonHatchedIcon",
  ];
  for (const k of watched) rec(info[k]);
  for (const o of [...info.pokemonEggMoveBgs, ...info.pokemonEggMoveLabels]) rec(o);
  const resetRec = () => {
    for (const o of [...watched.map(k => info[k]), ...info.pokemonEggMoveBgs, ...info.pokemonEggMoveLabels]) {
      o._v = o._color = o._shadow = o._frame = undefined;
      o._tint = undefined;
    }
  };
  // the grid's containers are made by show(): their icons' animation mode is what the helper was last told
  handler.iconAnimHandler = {
    addOrUpdate: (icon: any, mode: number) => {
      icon._mode = mode;
    },
    removeAll: () => {},
  };

  const out: string[] = [];
  const names = {
    species: new Map<number, string>(),
    forms: new Map<string, string>(),
    abilities: new Map<number, string>(),
    natures: new Map<number, string>(),
    moves: new Map<number, [number, string]>(),
  };
  for (let s = 0; s < 6; s++) out.push(`STAT ${s} ${i18next.t(getShortenedStatKey(s as any))}`);
  out.push(`TEXT blue ${BLUE} window ${WINDOW} money ${MONEY} gold ${GOLD}`);

  const bit = (n: bigint, b: bigint) => ((n & b) === b ? 1 : 0);
  const starters: number[] = [];
  for (const t of [0, 1, 2, 3]) for (const s of speciesDataRegistry.getSpeciesForEggTier(t)) starters.push(s.speciesId);
  // (the regional species hatch too, at half the weight: their form line reads "Alolan Form" and so on)
  // Phione and Manaphy (their own tier frame), species with a form name longer than 16 characters (Basculin, Scatterbug, Minior, Zacian, Zamazenta, Zygarde)
  // and Pikachu are hatched more often than chance would
  const special = [25, 489, 490, 550, 664, 718, 774, 888, 889];
  const strip = (s: string) => s.replace(/\[\/?(shadow|color)[^\]]*\]/g, "");
  // EggSummaryUiHandler.clear() (without the animation and audio caches): the handler's cursor is 0 when the helper resets, then -1
  const reset = () => {
    handler.cursor = 0;
    handler.scrollGridHandler.reset();
    handler.cursor = -1;
    handler.pokemonIconsContainer.removeAll(true);
    handler.pokemonContainers = [];
  };

  for (let c = 0; c < cases; c++) {
    // a few species in some cases so the hatches chain through the same dex entries; one hatch, 99 and 100 and more for the scroll
    // (case 1 hatches each of the special species three times, so every seed has them)
    const total = c === 0 ? 1 : c === 1 ? special.length * 3 : rnd.pick([1, 2, 3, 10, 11, 12, 22, 40, 98, 99, 100, 101, 130]);
    const pool: number[] = [];
    const poolSize = rnd.pick([2, 3, 6, 40]);
    for (let i = 0; i < poolSize; i++) pool.push(rnd.integerInRange(0, 4) === 0 ? rnd.pick(special) : rnd.pick(starters));
    if (c === 1) pool.splice(0, pool.length, ...special);
    // a random profile for every species the batch can hatch
    for (const sp of new Set(pool)) {
      const species = speciesDataRegistry.getSpecies(sp);
      const dex: any = gameData.dexData[sp];
      let caught = 0n;
      if (rnd.integerInRange(0, 4) > 0) {
        for (const b of [1n, 2n, 4n, 8n, 16n, 32n, 64n]) if (rnd.integerInRange(0, 1)) caught |= b;
        for (let f = 0; f < 4; f++) if (f === 0 ? rnd.integerInRange(0, 3) : rnd.integerInRange(0, 2) === 0) caught |= 128n << BigInt(f);
        if (caught === 0n) caught = 1n | 4n | 128n;
      }
      dex.caughtAttr = caught;
      let natures = 0;
      for (let n = 0; n < 25; n++) if (rnd.integerInRange(0, 3) === 0) natures |= 1 << (n + 1);
      dex.natureAttr = natures;
      dex.ivs = [0, 0, 0, 0, 0, 0].map(() => rnd.integerInRange(0, 31));
      const st: any = gameData.starterData[species.getRootSpeciesId()];
      st.abilityAttr = rnd.integerInRange(0, 7);
      st.eggMoves = rnd.integerInRange(0, 15);
      st.candyCount = rnd.pick([0, 2, 17, 500, 9998, 9999, 12000]);
    }
    // hatch the batch silently, as EggLapsePhase.hatchEggSilently does
    const datas: EggHatchData[] = [];
    const seeds = new Map<EggHatchData, number>();
    for (let i = 0; i < total; i++) {
      const species = c === 1 ? special[i % special.length] : rnd.pick(pool);
      const egg = new Egg({
        id: rnd.integerInRange(1, 4000000000),
        sourceType: rnd.integerInRange(0, 4),
        species,
        isShiny: rnd.integerInRange(0, 3) === 0,
        variantTier: rnd.integerInRange(0, 2),
        eggMoveIndex: rnd.integerInRange(0, 3),
        overrideHiddenAbility: rnd.integerInRange(0, 3) === 0,
      });
      let data: EggHatchData | undefined;
      globalScene.executeWithSeedOffset(
        () => {
          const p = egg.generatePlayerPokemon();
          data = new EggHatchData(p, egg.eggMoveIndex);
          data.setDex();
        },
        egg.id,
        EGG_SEED.toString(),
      );
      datas.push(data!);
    }
    // EggSummaryPhase.start: one after the other
    for (const d of datas) {
      d.setDex();
      await d.updatePokemon();
    }
    const inputOrder = [...datas];
    const indexOf = (d: EggHatchData) => inputOrder.indexOf(d);
    out.push(`CASE ${c} ${total}`);
    for (let i = 0; i < total; i++) {
      const d = inputOrder[i];
      const p = d.pokemon;
      const sp = p.species;
      const root = sp.getRootSpeciesId();
      const dexB: any = d.getDex();
      const stB: any = d.getStarterEntry();
      const now: any = gameData.starterData[sp.speciesId];
      const ab = p.getAbility(true);
      names.species.set(sp.speciesId, sp.name);
      names.forms.set(`${sp.speciesId} ${p.formIndex}`, sp.getFormNameToDisplay(p.formIndex));
      names.abilities.set(ab.id, ab.name);
      names.natures.set(p.nature, getNatureName(p.getNature()));
      const rootSp = speciesDataRegistry.getSpecies(root);
      const em: number[] = Object.hasOwn(speciesEggMoves, sp.speciesId) ? [0, 1, 2, 3].map(k => speciesEggMoves[sp.speciesId][k]) : [-1, -1, -1, -1];
      for (const m of em) if (m >= 0) names.moves.set(m, [allMoves[m].type, allMoves[m].name]);
      out.push(
        [
          "HATCH", i, sp.speciesId, p.formIndex, p.gender, p.shiny ? 1 : 0, p.variant, p.abilityIndex, ab.id, p.nature, p.ivs.join(" "),
          dexB.caughtAttr.toString(), dexB.natureAttr, dexB.ivs.join(" "), stB.abilityAttr, stB.eggMoves, d.eggMoveUnlocked ? 1 : 0,
          speciesDataRegistry.getEggTier(sp.speciesId), rootSp.getAbility(0), rootSp.getAbility(1), rootSp.getAbility(2), em.join(" "),
          now.candyCount, now.eggMoves,
        ].join(" "),
      );
    }
    reset();
    handler.show([datas]);
    out.push(`ORDER ${handler.eggHatchData.map((d: EggHatchData) => indexOf(d)).join(" ")}`);

    // the info container for every hatch
    for (let i = 0; i < total; i++) {
      const d = inputOrder[i];
      resetRec();
      info.showHatchInfo(d);
      const ivs = info.statsContainer.ivStatValueTexts.map((t: any) => {
        const text = strip(t.text);
        const m = /^(\d+)(?: \((\+\d+|-)\))?$/.exec(text);
        if (!m) throw new Error(`unexpected IV text ${t.text}`);
        return `${m[1]}:${t.text.includes(`color=${GOLD}`) ? 1 : 0}:${m[2] ?? ""}`;
      });
      // the bar's frame is the type's lower case name: UNKNOWN (-1) when the species has no egg move there
      const typeOf = (frame: string) => {
        for (let t = -1; t <= 17; t++) if (PokemonType[t].toString().toLowerCase() === frame) return t;
        throw new Error(`unknown type frame ${frame}`);
      };
      const em = [0, 1, 2, 3].map(k => `${info.pokemonEggMoveLabels[k].text}~${typeOf(info.pokemonEggMoveBgs[k]._frame)}`);
      const fields: Record<string, any> = {
        num: info.pokemonNumberText.text,
        name: info.pokemonNameText.text,
        candy: info.pokemonCandyCountText.text,
        rainbow: info.pokemonCandyCountText._tint ? 1 : 0,
        gvis: info.pokemonGenderText._v ? 1 : 0,
        gtext: info.pokemonGenderText._v ? info.pokemonGenderText.text : "",
        gnew: info.pokemonGenderNewText._v ? 1 : 0,
        fvis: info.pokemonFormLabelText._v ? 1 : 0,
        ftext: info.pokemonFormLabelText._v ? info.pokemonFormText.text : "",
        flabel: info.pokemonFormLabelText._v ? colour(info.pokemonFormLabelText._color) : "none",
        ability: info.pokemonAbilityText.text,
        acolour: colour(info.pokemonAbilityText._color),
        alabel: colour(info.pokemonAbilityLabelText._color),
        nature: strip(info.pokemonNatureText.text).replace(/\n/g, "\\n"),
        nlabel: colour(info.pokemonNatureLabelText._color),
        shiny: info.pokemonShinyIcon._v ? 1 : 0,
        snew: info.pokemonShinyNewIcon._v ? 1 : 0,
        ivs: ivs.join(","),
        em: em.join(","),
        tier: info.pokemonHatchedIcon._frame,
      };
      out.push(`INFO ${i}\t${Object.entries(fields).map(([k, v]) => `${k}=${v}`).join("\t")}`);
    }

    // the grid's containers
    const sig = (): string =>
      handler.pokemonContainers
        .map((pc: any) => {
          if (!pc.visible) return "--";
          const flags = (pc.shinyIcon.visible ? 1 : 0) | (pc.hiddenAbilityIcon.visible ? 2 : 0) | (pc.pokeballIcon.visible ? 4 : 0) | (pc.eggMoveIcon.visible ? 8 : 0);
          return `${flags.toString(16)}${pc.icon._mode ?? "?"}`;
        })
        .join("");
    let detail = -1;
    const showHatchInfo = info.showHatchInfo.bind(info);
    info.showHatchInfo = (d: EggHatchData) => {
      detail = indexOf(d);
      return showHatchInfo(d);
    };
    // a screen is opened fresh for the navigation
    const datas2 = [...inputOrder];
    reset();
    detail = -1;
    handler.show([datas2]);
    out.push(`ICON ${handler.pokemonContainers.length} ${sig()}`);
    out.push(`NAV0 ${handler.cursor} ${handler.scrollGridHandler.scrollCursor} ${detail} ${sig()}`);
    const buttons = [Button.UP, Button.DOWN, Button.LEFT, Button.RIGHT];
    for (let s = 0; s < 300; s++) {
      const b = s < 100 ? rnd.pick(buttons) : rnd.pick(s < 200 ? [...buttons, Button.DOWN, Button.DOWN] : [...buttons, Button.UP, Button.UP]);
      const ok = handler.scrollGridHandler.processInput(b);
      out.push(`NAV ${b} ${ok ? 1 : 0} ${handler.cursor} ${handler.scrollGridHandler.scrollCursor} ${detail} ${sig()}`);
    }
    info.showHatchInfo = showHatchInfo;
  }

  // the locale strings behind PokemonSpecies.getFormNameToDisplay: pokemonForm:* (and the type names Arceus shows), for the port's own lookup to be run on
  const lang = i18next.language;
  const flatten = (ns: string, prefix: string, o: Record<string, unknown>) => {
    for (const [k, v] of Object.entries(o)) {
      if (typeof v === "string") out.push(`LOCALE ${ns}:${prefix}${k}\t${v}`);
      else if (v && typeof v === "object") flatten(ns, `${prefix}${k}.`, v as Record<string, unknown>);
    }
  };
  flatten("pokemonForm", "", i18next.getResourceBundle(lang, "pokemonForm") as Record<string, unknown>);
  for (const [k, v] of Object.entries((i18next.getResourceBundle(lang, "pokemonInfo") as any).type as Record<string, unknown>)) {
    if (typeof v === "string") out.push(`LOCALE pokemonInfo:type.${k}\t${v}`);
  }
  // every form text of every species and toPascalCase over the form keys and some awkward words, for the port's own copy of both
  const pascal = new Set<string>(["", "a", "hero-of-many-battles", "Hero-of-Many_Battles", "XYZFoo", "fooBar", "a1B2", "foo--bar", " lead", "trail ", "AB", "ABc", "x2y", "_"]);
  for (const idStr of Object.keys(speciesDataRegistry.data)) {
    const sp = speciesDataRegistry.getSpecies(Number(idStr));
    for (let f = 0; f < Math.max(sp.forms.length, 1); f++) {
      out.push(`FORMALL ${sp.speciesId} ${f} ${sp.getFormNameToDisplay(f)}`);
      pascal.add(sp.forms[f]?.formKey ?? "");
    }
  }
  for (const w of pascal) out.push(`PASCAL ${w}\t${toPascalCase(w)}`);
  for (const [id, n] of names.species) out.push(`SPN ${id} ${n}`);
  for (const [k, n] of names.forms) out.push(`FORM ${k} ${n}`);
  for (const [id, n] of names.abilities) out.push(`ABIL ${id} ${n}`);
  for (const [id, n] of names.natures) out.push(`NAT ${id} ${n.replace(/\n/g, "\\n")}`);
  for (const [id, [type, n]] of names.moves) out.push(`MOVE ${id} ${type} ${n}`);
  fs.writeFileSync(outFile, `${out.join("\n")}\n`);
  void bit;
});

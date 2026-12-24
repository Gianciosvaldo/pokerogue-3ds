/*
 * Upstream half of the species page differential, lane E (biomes and evolutions): the real PokedexPageUiHandler, headless, over random dex data. Per case:
 * a species, the player's data, the page opened as the list opens it (now and then on a stored form), a few presses, then ACTION on the Biomes and the
 * Evolutions entries: the options of each list, the text that resting on an option shows, the page an option opens and the list's cursor. First, the
 * locale's namespaces the labels and texts are built from, so the comparator builds the port's from the same strings.
 * Run from the checkout's root on the pin with battle-core/tools/balance-overlay-1.12.3.0.patch applied, with GC_PB_OUT=... GC_PB_N=600 GC_PB_SEED=... (N=600 gives
 * the fixture's 660 cases; main's two later overlays change nothing in it)
 *
 * Copy into an upstream checkout as test/tests/zz-dump/gc-pokedex-biomes.producer.test.ts.
 */
import { globalScene } from "#app/global-scene";
import { speciesDataRegistry } from "#app/globals/global-species-data-registry";
import { Button } from "#enums/buttons";
import { SpeciesId } from "#enums/species-id";
import { UiMode } from "#enums/ui-mode";
import { variantData } from "#sprites/variant";
import { GameManager } from "#test/framework/game-manager";
import * as fs from "node:fs";
import i18next from "i18next";
import Phaser from "phaser";
import { it } from "vitest";

it("dump pokedex biomes and evolutions", async () => {
  new GameManager(new Phaser.Game({ type: Phaser.HEADLESS }));
  const outFile = process.env.GC_PB_OUT ?? "/tmp/gc_pokedex_biomes.txt";
  const cases = Number(process.env.GC_PB_N ?? 300);
  const master = JSON.parse(fs.readFileSync("assets/images/pokemon/variant/_masterlist.json", "utf8"));
  for (const k of Object.keys(master)) {
    variantData[k] = master[k];
  }
  const rnd = new Phaser.Math.RandomDataGenerator(["pokedexbiomes", process.env.GC_PB_SEED ?? "4242"]);
  const gameData = globalScene.gameData;
  const handler: any = globalScene.ui.handlers[UiMode.POKEDEX_PAGE];
  const list: any = globalScene.ui.handlers[UiMode.OPTION_SELECT];
  const all = speciesDataRegistry.getAllSpecies();
  const out: string[] = [];
  const pick = <T>(xs: T[]): T => xs[rnd.integerInRange(0, xs.length - 1)];
  const esc = (s: string) => String(s).replace(/\\/g, "\\\\").replace(/\t/g, " ").replace(/\n/g, "\\n");

  const table = (ns: string, keep: (key: string) => boolean = () => true) => {
    const walk = (o: any, path: string) => {
      for (const [k, v] of Object.entries(o)) {
        const key = path ? `${path}.${k}` : k;
        if (typeof v === "string") {
          if (keep(key)) out.push(`T\t${ns}:${key}\t${esc(v)}`);
        } else {
          walk(v, key);
        }
      }
    };
    const bundle = i18next.getResourceBundle(i18next.resolvedLanguage ?? i18next.language, ns);
    if (!bundle) throw new Error(`no locale namespace ${ns}`);
    walk(bundle, "");
  };
  table("pokemon");
  table("pokemonForm");
  table("battlePokemonForm");
  table("pokemonEvolutions");
  table("pokemonInfo", k => k.startsWith("type."));
  table("biome");
  table("move", k => k.endsWith(".name"));
  table("modifierType", k => k.startsWith("EvolutionItem.") || k.startsWith("FormChangeItem."));
  table("pokedexUiHandler", k => ["noBiomes", "noEvolutions", "prevolutions", "evolutions", "forms"].includes(k));
  table("menu", k => k === "cancel");

  // the page's doors to other modes: kept instead of opened
  const ui = handler.getUi();
  let config: any = null;
  let opened: string | null = null;
  let line: string | null = null;
  ui.setMode = (mode: UiMode, ...args: any[]) => {
    if (mode === UiMode.POKEDEX_PAGE && typeof args[0] === "object") {
      opened = `${args[0].speciesId}:${args[1]?.formIndex ?? -1}`;
    }
    return Promise.resolve();
  };
  ui.setModeWithoutClear = (_mode: UiMode, c: any) => ((config = c ?? config), Promise.resolve());
  ui.showText = (t: string) => ((line = t), undefined);
  handler.showText = (t: string) => ((line = t), undefined);
  handler.moveInfoOverlay.show = () => true;
  handler.moveInfoOverlay.clear = () => undefined;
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

  // species whose lists have a rule of their own
  const special = [
    SpeciesId.BURMY, SpeciesId.WORMADAM, SpeciesId.MOTHIM, SpeciesId.ROTOM, SpeciesId.LYCANROC, SpeciesId.ROCKRUFF, SpeciesId.EEVEE, SpeciesId.SYLVEON,
    SpeciesId.PIKACHU, SpeciesId.PICHU, SpeciesId.RAICHU, SpeciesId.ALOLA_RAICHU, SpeciesId.GIMMIGHOUL, SpeciesId.GHOLDENGO, SpeciesId.SHELLOS,
    SpeciesId.GASTRODON, SpeciesId.CASTFORM, SpeciesId.DARMANITAN, SpeciesId.GALAR_DARMANITAN, SpeciesId.PALDEA_TAUROS, SpeciesId.MEOWSTIC,
    SpeciesId.ESPURR, SpeciesId.ARCEUS, SpeciesId.CHARIZARD, SpeciesId.MEWTWO, SpeciesId.TYROGUE, SpeciesId.URSALUNA, SpeciesId.BLOODMOON_URSALUNA,
    SpeciesId.HISUI_BASCULIN, SpeciesId.BASCULIN, SpeciesId.GALAR_SLOWPOKE, SpeciesId.PALDEA_WOOPER, SpeciesId.MELOETTA, SpeciesId.OGERPON,
    SpeciesId.TOXEL, SpeciesId.DUNSPARCE, SpeciesId.TANDEMAUS, SpeciesId.APPLIN, SpeciesId.KUBFU, SpeciesId.MAGEARNA, SpeciesId.ZYGARDE,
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
  // No English condition is long enough to be broken into lines. The last tenth of the cases run with long strings, on species whose evolutions have two parts
  // or more, so that upstream's line breaks are compared too.
  const twoParts = all.filter(s =>
    speciesDataRegistry.getEvolutions(s.speciesId).some(e => (e.level > 1 ? 1 : 0) + (e.item ? 1 : 0) + (e.condition ? 1 : 0) > 1),
  );
  const lengthen = () => {
    const lng = i18next.resolvedLanguage ?? i18next.language;
    for (const [key, value] of [
      ["atLevel", "At Level {{lv}}, after a long and patient wait"],
      ["levelUp", "Level up with a great deal of ceremony"],
      ["friendship", "when the two of you are the closest of friends"],
      ["connector", ", and also"],
    ]) {
      i18next.addResource(lng, "pokemonEvolutions", key, value);
      out.push(`T\tpokemonEvolutions:${key}\t${value}`);
    }
    for (const s of all) {
      for (const e of speciesDataRegistry.getEvolutions(s.speciesId) as any[]) {
        e.desc = "";
        if (e.condition) {
          e.condition.desc = undefined;
        }
      }
    }
  };
  const extra = Math.ceil(cases / 10);
  for (let c = 0; c < cases + extra; c++) {
    if (c === cases) {
      lengthen();
    }
    const sp: any =
      c >= cases ? pick(twoParts) : rnd.integerInRange(0, 2) === 0 ? speciesDataRegistry.getSpecies(pick(special)) : pick(all);
    const id = sp.speciesId;
    const starter = speciesDataRegistry.getStarter(id);
    const own = speciesDataRegistry.getSpeciesData(id).starter;
    patchSpecies(sp);
    const full = sp.getFullUnlocksData();
    const ids = new Set<number>(id === SpeciesId.PIKACHU ? [id, starter, own, SpeciesId.PICHU] : [id, starter, own]);
    // what the evolution list reads the dex of
    const prevo = speciesDataRegistry.getPrevolution(id);
    if (prevo) {
      ids.add(prevo);
    }
    for (const e of speciesDataRegistry.getEvolutions(id)) {
      ids.add(e.speciesId);
      patchSpecies(speciesDataRegistry.getSpecies(e.speciesId));
    }
    const mode = c >= cases ? 4 : rnd.integerInRange(0, 4);
    for (const s of ids) {
      const e = gameData.dexData[s];
      const sfull = speciesDataRegistry.getSpecies(s).getFullUnlocksData();
      const caught = mode === 0 ? false : mode === 1 ? rnd.integerInRange(0, 1) === 0 : true;
      e.caughtAttr = caught ? (mode === 4 ? sfull : caughtOf(sfull) | (rnd.integerInRange(0, 3) === 0 ? caughtOf(full) : 0n)) : 0n;
      e.seenAttr = c >= cases || rnd.integerInRange(0, 1) === 0 ? 1n : 0n;
      e.caughtCount = 1;
      e.hatchedCount = 0;
    }
    for (const s of ids) {
      const sd = gameData.starterData[s];
      if (sd) {
        sd.eggMoves = 0;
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
    for (let k = rnd.integerInRange(0, 3); k > 0; k--) {
      const b = pick([Button.CYCLE_SHINY, Button.CYCLE_FORM, Button.CYCLE_GENDER, Button.CYCLE_FORM]);
      handler.processInput(b);
      await tick();
      out.push(`PRESS\t${Button[b]}`);
    }
    // the entries of this lane (MenuOptions: 5 biomes, 8 evolutions)
    for (const option of [5, 8]) {
      config = null;
      line = null;
      handler.blockInput = false;
      handler.blockInputOverlay = false;
      handler.setCursor(option);
      const tag = option === 5 ? "BIOMES" : "EVOS";
      line = null; // resting on the entry shows its description; only what ACTION says is kept
      try {
        handler.processInput(Button.ACTION);
      } catch (err) {
        out.push(`${tag}\tCRASH\t${esc(String(err))}`);
        continue;
      }
      await tick();
      if (!config) {
        out.push(`${tag}\t-1\t${line ? esc(line) : ""}`);
        continue;
      }
      out.push(`${tag}\t${config.options.length}`);
      const options = config.options;
      // the list itself first (its choices change the page's preferences): upstream's option handler over the same options, its cursor after each Up / Down
      list.clear();
      list.show([{ ...config, options: options.map((o: any) => ({ ...o })) }]);
      // Upstream passes over headers only once every row of a list has been measured (lists of more than 15 start unmeasured, and their headers can be
      // rested on until each has been scrolled into view). The port always passes over them: measure them all.
      list.updateSizeForOptions(list.options);
      let cur = `CUR\t${list.cursor + list.scrollCursor}:${list.scrollCursor}`;
      let b = Button.DOWN;
      for (let k = 0, run = 0; k < 24; k++, run--) {
        if (run <= 0) {
          b = rnd.integerInRange(0, 1) === 0 ? Button.UP : Button.DOWN;
          run = rnd.integerInRange(1, 10);
        }
        try {
          list.processInput(b);
        } catch (err) {
          // a list of more than 8 rows with nothing but Cancel to choose: upstream recurses without end on Up
          cur += `\t${b === Button.UP ? "U" : "D"}CRASH:${(err as Error).name}`;
          list.repeatInput = false;
          break;
        }
        cur += `\t${b === Button.UP ? "U" : "D"}${list.cursor + list.scrollCursor}:${list.scrollCursor}`;
      }
      for (const [i, o] of options.entries()) {
        line = null;
        opened = null;
        o.onHover?.();
        const hover = line;
        const chooses = o.selectable !== false && i < options.length - 1;
        if (chooses) {
          o.handler();
        }
        out.push(`E\t${esc(o.label)}\t${o.color ?? "-"}\t${o.selectable === false ? 0 : 1}\t${hover === null ? "-" : esc(hover)}\t${opened ?? "-"}`);
      }
      out.push(cur);
    }
  }
  fs.writeFileSync(outFile, `${out.join("\n")}\n`);
}, 600_000);

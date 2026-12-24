/*
 * Dumps the form changes the Pokedex species page lists, for game/ (gen/gm_pokedex_forms.c, see include/gm_pokedex_forms.h): for every species,
 * speciesDataRegistry.getFormChanges in order, with the parts of each trigger's description. Each row's parts are rendered back through i18next and compared
 * with the trigger's own description, so a trigger this script does not know fails the run.
 * Run with game/tools/redump-pokedex-forms.sh <upstream dir>. The output is generated: don't edit it.
 */
import { speciesDataRegistry } from "#app/globals/global-species-data-registry";
import { EvolutionItem } from "#balance/pokemon-evolutions";
import {
  SpeciesDefaultFormMatchTrigger,
  SpeciesFormChangeAbilityTrigger,
  SpeciesFormChangeActiveTrigger,
  SpeciesFormChangeCompoundTrigger,
  SpeciesFormChangeItemTrigger,
  SpeciesFormChangeLapseTeraTrigger,
  SpeciesFormChangeManualTrigger,
  SpeciesFormChangeMoveLearnedTrigger,
  SpeciesFormChangePostMoveTrigger,
  SpeciesFormChangePreMoveTrigger,
  SpeciesFormChangeRevertWeatherFormTrigger,
  SpeciesFormChangeStatusEffectTrigger,
  SpeciesFormChangeTeraTrigger,
  SpeciesFormChangeTimeOfDayTrigger,
  SpeciesFormChangeWeatherTrigger,
} from "#data/form-change-triggers";
import { FormChangeItem } from "#enums/form-change-item";
import { MoveId } from "#enums/move-id";
import { GameManager } from "#test/framework/game-manager";
import { toCamelCase } from "#utils/strings";
import i18next from "i18next";
import * as fs from "node:fs";
import Phaser from "phaser";
import { expect, it } from "vitest";

const KINDS = [
  "ability", "item", "deactivateItem", "timeOfDay", "enter", "leave", "moveLearned", "moveForgotten", "preMove", "postMove", "weather", "weatherRevert",
] as const;
type Part = { kind: number; param: number };

it("dump pokedex forms", () => {
  new GameManager(new Phaser.Game({ type: Phaser.HEADLESS }));
  const out = process.env.DUMP_OUT ?? "/tmp/gm_pokedex_forms.c";
  const items: string[] = [];
  const itemIndex = (item: number) => {
    const name = FormChangeItem[item];
    let i = items.indexOf(name);
    if (i < 0) {
      i = items.push(name) - 1;
    }
    return i;
  };
  const part = (kind: (typeof KINDS)[number], param = 0): Part => ({ kind: KINDS.indexOf(kind), param });
  const partsOf = (t: any): Part[] => {
    if (t instanceof SpeciesFormChangeCompoundTrigger) return t.triggers.flatMap(partsOf);
    if (t instanceof SpeciesFormChangeAbilityTrigger) return [part("ability")];
    if (t instanceof SpeciesFormChangeItemTrigger) return [part(t.active ? "item" : "deactivateItem", itemIndex(t.item))];
    if (t instanceof SpeciesFormChangeTimeOfDayTrigger) return [part("timeOfDay")];
    if (t instanceof SpeciesFormChangeActiveTrigger) return [part(t.active ? "enter" : "leave")];
    if (t instanceof SpeciesFormChangeMoveLearnedTrigger) return [part(t.known ? "moveLearned" : "moveForgotten", t.move)];
    if (t instanceof SpeciesFormChangePreMoveTrigger) return [part("preMove")];
    if (t instanceof SpeciesFormChangePostMoveTrigger) return [part("postMove")];
    if (t instanceof SpeciesFormChangeWeatherTrigger) return [part("weather")];
    if (t instanceof SpeciesFormChangeRevertWeatherFormTrigger) return [part("weatherRevert")];
    if (
      t instanceof SpeciesFormChangeManualTrigger || t instanceof SpeciesFormChangeStatusEffectTrigger || t instanceof SpeciesDefaultFormMatchTrigger
      || t instanceof SpeciesFormChangeTeraTrigger || t instanceof SpeciesFormChangeLapseTeraTrigger
    ) {
      return [];
    }
    throw new Error(`unknown trigger ${t?.constructor?.name}`);
  };
  const text = (p: Part) => {
    const key = `pokemonEvolutions:forms.${KINDS[p.kind]}`;
    if (p.kind === 1 || p.kind === 2) return i18next.t(key, { item: i18next.t(`modifierType:FormChangeItem.${items[p.param]}`) });
    if (p.kind === 6 || p.kind === 7) return i18next.t(key, { move: i18next.t(`move:${toCamelCase(MoveId[p.param])}.name`) });
    return i18next.t(key);
  };
  const ids = Object.keys(speciesDataRegistry.data).map(Number).sort((a, b) => a - b);
  const parts: string[] = [];
  const rows: string[] = [];
  let shown = 0;
  for (const id of ids) {
    const forms = speciesDataRegistry.getSpecies(id).forms;
    for (const change of speciesDataRegistry.getFormChanges(id)) {
      const ps = change.trigger ? partsOf(change.trigger) : [];
      expect(ps.map(text).join(", ")).toBe(change.trigger ? change.trigger.description : "");
      const pre = forms.findIndex(f => f.formKey === change.preFormKey);
      const form = Math.max(forms.findIndex(f => f.formKey === change.formKey), 0);
      rows.push(`  {${id}, ${pre}, ${form}, ${ps.length}, ${parts.length}},`);
      parts.push(...ps.map(p => `{${p.kind}, ${p.param}}`));
      shown += ps.length > 0 ? 1 : 0;
    }
  }
  const lines = (xs: string[], n: number) => {
    const r: string[] = [];
    for (let i = 0; i < xs.length; i += n) {
      r.push("  " + xs.slice(i, i + n).join(", ") + ",");
    }
    return r.join("\n");
  };
  // by value: the enum starts at NONE = 0 and has gaps, which get an empty name
  const values = Object.values(EvolutionItem).filter(v => typeof v === "number") as number[];
  const evoItems = Array.from({ length: Math.max(...values) + 1 }, (_, i) => EvolutionItem[i] ?? "");
  fs.writeFileSync(
    out,
    `/* Generated by game/tools/dump-pokedex-forms.test.ts from upstream's species registry and form-change triggers: don't edit. */\n#include "gm_pokedex_forms.h"\n\n`
      + `const char* const gm_pdf_items[] = {\n${lines(items.map(s => `"${s}"`), 6)}\n};\n`
      + `const char* const gm_pdf_evo_items[] = {\n${lines(evoItems.map(x => `"${x.toUpperCase()}"`), 6)}\n};\n`
      + `const int gm_pdf_evo_item_count = ${evoItems.length};\n`
      + `const gm_pdf_part gm_pdf_parts[] = {\n${lines(parts, 12)}\n};\n`
      + `const gm_pdf_change gm_pdf_changes[] = {\n${rows.join("\n")}\n};\n`
      + `const int gm_pdf_change_count = ${rows.length};\n`,
  );
  console.log("changes", rows.length, "shown", shown, "parts", parts.length, "items", items.length);
});

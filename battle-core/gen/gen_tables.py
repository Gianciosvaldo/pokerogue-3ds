#!/usr/bin/env python3
"""Turn the upstream JSON dump (gen/upstream/*.json, written by dump-upstream.test.ts)
into C tables for the battle core (gen/out/).

Generated:
  pr_enums.h    every upstream enum as a C enum (string enums get numbers here)
  pr_attrs.h    one C struct per move/ability attribute class, class ids, is-a table
  pr_data.h/.c  type chart, natures, species + forms, moves, abilities, attr instances
  closures.txt  manifest of every upstream closure (id, owner, sha1 of its source)

Nothing here is hand-edited: rerun after dumping a new upstream commit and diff.
"""
import copy
import json
import os
import re
import sys
from closure_identity import closure_hash

HERE = os.path.dirname(os.path.abspath(__file__))
IN = os.environ.get('PR_BATTLE_DUMP_DIR', os.path.join(HERE, "upstream"))
OUT = os.environ.get('PR_BATTLE_GENERATED_DIR', os.path.join(HERE, "out"))


def load(name):
    with open(os.path.join(IN, name)) as f:
        return json.load(f)


def snake(name):
    s = re.sub(r"(?<=[a-z0-9])(?=[A-Z])", "_", name)
    return re.sub(r"[^A-Za-z0-9]+", "_", s).upper().strip("_")


def split_words(v):
    """upstream utils/strings.ts splitWords (enum keys are ASCII)"""
    r = v.strip()
    r = re.sub(r"([a-z\d])([A-Z])", "\\1\0\\2", r)
    r = re.sub(r"([A-Z])([A-Z][a-z])", "\\1\0\\2", r)
    r = re.sub(r"[-_ ]+", "\0", r)
    return r.strip("\0").split("\0")


def camel(v):
    """upstream toCamelCase, which turns enum keys into locale keys (MoveId.DOUBLE_EDGE -> doubleEdge)"""
    return "".join(w.lower() if i == 0 else w[:1].upper() + w[1:].lower() for i, w in enumerate(split_words(v)))


def c_str(s):
    if s is None:
        return "NULL"
    return json.dumps(s, ensure_ascii=False)


enums = load("enums.json")
str_enums = load("string-enums.json")
classes = load("classes.json")
closures = load("closures.json")
moves = load("moves.json")
abilities = load("abilities.json")
species = load("species.json")
typechart = load("typechart.json")
natures = load("natures.json")
move_sets = load("move-sets.json")
battler_tags = load("battler-tags.json")
form_changes = load("form-changes.json")
# Form change trigger classes, numbered for the per-species bitmask (pr_species.form_change_triggers)
fct_names = sorted({n for v in form_changes.values() for n in v})
assert len(fct_names) <= 32, "form change trigger classes no longer fit a uint32 mask"

# ---------------------------------------------------------------- enums
# Local transformation command inputs already consumed by phases.c. Keep their
# existing values reproducible on redump; they are not upstream enum members.
for key, number in {"MEGA": 5, "DYNAMAX": 6, "GIGANTAMAX": 7}.items():
    assert key not in enums["Command"] and number not in enums["Command"].values()
    enums["Command"][key] = number
# ---------------------------------------------------------------- lorenzo's departures from the pin's data (2026-12-08)
# The pin guessed the abilities of the new Megas: Mega Heatran has Flash Fire and the three Mega Tatsugiri Storm Drain (every ability slot of
# the form holds the one guess). The real ones came out later: Mega Heatran has Water Compaction, Mega Tatsugiri has Special Order, which
# raises its Special Attack by one stage whenever it enters battle (and on Mega Evolving), as Intrepid Sword does for Attack. Special Order is not
# a pin ability (upstream 1.12.3.0 added it with the same id and attribute), so it is added after the last one (id 320, locale key specialOrder) as Intrepid Sword's PostSummonStatStageChangeAbAttr
# with Sp. Atk in place of Atk and nothing else; its name and description are compiled into the app (i18n.c). See DEVIATIONS.md.
assert len(abilities) == 320 and "SPECIAL_ORDER" not in enums["AbilityId"] and max(enums["AbilityId"].values()) == 319
SPECIAL_ORDER = len(abilities)
enums["AbilityId"]["SPECIAL_ORDER"] = SPECIAL_ORDER
_sword = abilities[enums["AbilityId"]["INTREPID_SWORD"]]
_sword_attr = copy.deepcopy(_sword["attrs"][0])
assert _sword_attr["$class"] == "PostSummonStatStageChangeAbAttr" and _sword_attr["changes"] == [{"stat": enums["Stat"]["ATK"], "stages": 1}]
_sword_attr["changes"] = [{"stat": enums["Stat"]["SPATK"], "stages": 1}]
abilities.append({"$class": "Ability", "id": SPECIAL_ORDER, "i18nKey": "specialOrder", "attrs": [_sword_attr], "conditions": [],
                  "generation": 9, "postSummonPriority": 0, "flags": 0})


def set_form_ability(species_name, form_key, was, now):
    forms = species[str(enums["SpeciesId"][species_name])]["species"]["forms"]
    hits = [f for f in forms if f["formKey"] == form_key]
    assert len(hits) == 1, (species_name, form_key)
    f = hits[0]
    # The balance data of upstream 1.12.3.0 holds these same abilities (Water Compaction, and 320 for Special Order), so a dump that has it
    # already shows `now`; a dump of the pin alone still shows the pin's guess.
    assert f["ability1"] == f["ability2"] == f["abilityHidden"] in (enums["AbilityId"][was], now), (species_name, form_key, "neither the pin's guess nor the real ability")
    f["ability1"] = f["ability2"] = f["abilityHidden"] = now


set_form_ability("HEATRAN", "mega", "FLASH_FIRE", enums["AbilityId"]["WATER_COMPACTION"])
for _key in ("mega-curly", "mega-droopy", "mega-stretchy"):
    set_form_ability("TATSUGIRI", _key, "STORM_DRAIN", SPECIAL_ORDER)

# String enums get 0-based numbers in declaration order.
str_enum_num = {name: {v: i for i, v in enumerate(vals.values())} for name, vals in str_enums.items()}

out = []
out.append("/* Generated by gen/gen_tables.py from upstream enums. Do not edit. */")
out.append("#ifndef PR_ENUMS_H\n#define PR_ENUMS_H\n")
for name in sorted(enums):
    pre = snake(name)
    out.append(f"enum pr_{pre.lower()} {{")
    for k, v in enums[name].items():
        out.append(f"    {pre}_{snake(k) if not k.isupper() else k} = {v},")
    out.append("};\n")
for name in sorted(str_enums):
    pre = snake(name)
    out.append(f"/* string enum in upstream */\nenum pr_{pre.lower()} {{")
    for i, (k, v) in enumerate(str_enums[name].items()):
        out.append(f"    {pre}_{snake(k) if not k.isupper() else k} = {i}, /* \"{v}\" */")
    out.append(f"    {pre}_COUNT_ = {len(str_enums[name])}")
    out.append("};")
    # The upstream strings in the same order, for tools that read upstream's values
    out.append(f"#define {pre}_VALUES " + ", ".join(c_str(v) for v in str_enums[name].values()) + "\n")
out.append("#endif")
os.makedirs(OUT, exist_ok=True)
with open(os.path.join(OUT, "pr_enums.h"), "w") as f:
    f.write("\n".join(out) + "\n")

# ---------------------------------------------------------------- attr classes
all_attr_owners = [m for m in moves if m] + [a for a in abilities if a]
inst_by_class = {}
for owner in all_attr_owners:
    for a in owner["attrs"] + (owner.get("chargeAttrs") or []):
        inst_by_class.setdefault(a["$class"], []).append(a)

# Every attr class plus every ancestor, so dispatch can ask "is this a StatMultiplierAbAttr?"
# The port also asks for a few classes that no move or ability carries at this commit
# (ability.hasAttr("PreSummonAbAttr") in canApplyAbility), so they get an id regardless.
REFERENCED_CLASSES = ["PreSummonAbAttr"]
attr_classes = set(inst_by_class) | set(REFERENCED_CLASSES)
for c in list(attr_classes):
    attr_classes.update(classes.get(c, []))
attr_classes = sorted(attr_classes)
class_id = {c: i for i, c in enumerate(attr_classes)}


def field_enum(cls, field, values):
    """Which string enum a string field draws from, or None for free text."""
    cands = [n for n, m in str_enum_num.items() if values and all(v in m for v in values)]
    if not cands:
        return None
    if len(cands) > 1:
        pref = "ArenaTagType" if "Arena" in cls else "BattlerTagType"
        if pref in cands:
            return pref
    return cands[0]


def flatten(obj, prefix=""):
    for k, v in obj.items():
        if k == "$class":
            continue
        yield prefix + k, v


# Work out a C type per (class, field) from every instance seen.
class_fields = {}
for cls, insts in inst_by_class.items():
    fields = {}
    for a in insts:
        for k, v in flatten(a):
            fields.setdefault(k, []).append(v)
    spec = {}
    for k, vals in fields.items():
        nn = [v for v in vals if v is not None]
        if not nn:
            spec[k] = ("null", None)
        elif cls == "PostVictoryStatStageChangeAbAttr" and k == "changes" and all(
            (isinstance(v, dict) and set(v) == {"$fn"}) or
            (isinstance(v, list) and all(isinstance(x, dict) and set(x) == {"stat", "stages"} for x in v))
            for v in nn
        ):
            spec[k] = ("statchanges_source", None)
        elif all(isinstance(v, dict) and "$fn" in v for v in nn):
            spec[k] = ("fn", None)
        elif all(isinstance(v, bool) for v in nn):
            spec[k] = ("bool", None)
        elif all(isinstance(v, (int, float)) and not isinstance(v, bool) for v in nn):
            spec[k] = ("double" if any(isinstance(v, float) for v in nn) else "int", None)
        elif all(isinstance(v, str) for v in nn):
            e = field_enum(cls, k, nn)
            spec[k] = ("enum", e) if e else ("str", None)
        elif all(isinstance(v, list) for v in nn):
            items = [x for v in nn for x in v]
            if all(isinstance(x, int) and not isinstance(x, bool) for x in items):
                spec[k] = ("intlist", None)
            elif all(isinstance(x, str) for x in items):
                e = field_enum(cls, k, items)
                spec[k] = ("enumlist", e) if e else ("strlist", None)
            elif all(isinstance(x, dict) and set(x) <= {"stat", "stages"} for x in items):
                spec[k] = ("statchanges", None)
            else:
                spec[k] = ("json", None)
        elif all(isinstance(v, dict) and ("$move" in v or "$ability" in v) for v in nn):
            spec[k] = ("int", None)  # reference by id
        else:
            spec[k] = ("json", None)
        # nullable: null/undefined in some instance, or missing from it (a `declare`d field left unset)
        spec[k] = spec[k] + (len(nn) != len(insts),)
    class_fields[cls] = spec


def cname(field):
    return re.sub(r"\W", "_", field)


h = ["/* Generated by gen/gen_tables.py. Do not edit. */",
     "#ifndef PR_ATTRS_H\n#define PR_ATTRS_H\n#include <stdint.h>\n#include <stdbool.h>\n",
     "/* A closure id into pr_closures (see closures.txt); PR_NO_FN when absent. */",
     "typedef uint16_t pr_fn_id;\n#define PR_NO_FN 0xFFFFu\n",
     "typedef struct { const int32_t *v; uint8_t n; } pr_intlist;",
     "typedef struct { const char *const *v; uint8_t n; } pr_strlist;",
     "typedef struct { int8_t stat, stages; } pr_statchange;",
     "typedef struct { const pr_statchange *v; uint8_t n; } pr_statchanges;\n",
     "typedef struct { pr_statchanges fixed; pr_fn_id fn; } pr_stat_change_source;\n",
     "enum pr_attr_class {"]
for c in attr_classes:
    h.append(f"    PR_AC_{c} = {class_id[c]},")
h.append(f"    PR_AC_COUNT_ = {len(attr_classes)}\n}};\n")
TYPE = {"bool": "bool", "int": "int32_t", "double": "double", "str": "const char *", "enum": "int16_t",
        "fn": "pr_fn_id", "intlist": "pr_intlist", "enumlist": "pr_intlist", "strlist": "pr_strlist",
        "statchanges": "pr_statchanges", "statchanges_source": "pr_stat_change_source", "json": "const char * /* raw JSON */", "null": "uint8_t /* always null */"}
for cls in sorted(class_fields):
    spec = class_fields[cls]
    h.append(f"/* {cls} ({len(inst_by_class[cls])} uses) : {' > '.join(classes.get(cls, []))} */")
    h.append(f"typedef struct pr_attr_{cls} {{")
    nullable = [k for k, s in spec.items() if s[2]]
    if nullable:
        h.append("    uint32_t nulls; /* bit i set = field i below was null/undefined upstream */")
    for k, s in spec.items():
        note = f" /* {s[1]} */" if s[1] else ""
        h.append(f"    {TYPE[s[0]]} {cname(k)};{note}")
    if not spec:
        h.append("    uint8_t unused_;")
    h.append(f"}} pr_attr_{cls};\n")
h.append("/* One attribute of a move or ability: class id, its AbAttr extraCondition closure")
h.append(" * (PR_NO_FN if none), and a pointer to its pr_attr_<Class> params. */")
h.append("typedef struct { uint16_t cls; pr_fn_id cond; const void *p; } pr_attr;\n")
h.append("/* pr_attr_isa[cls] = bitmap over classes: cls is (or derives from) that class. */")
nwords = (len(attr_classes) + 31) // 32
h.append(f"#define PR_AC_WORDS {nwords}")
h.append("extern const uint32_t pr_attr_isa[PR_AC_COUNT_][PR_AC_WORDS];")
h.append("static inline bool pr_attr_is(uint16_t cls, uint16_t base)\n{ return (pr_attr_isa[cls][base >> 5] >> (base & 31)) & 1u; }\n")
h.append("extern const char *const pr_attr_class_name[PR_AC_COUNT_];")
h.append("#endif")
with open(os.path.join(OUT, "pr_attrs.h"), "w") as f:
    f.write("\n".join(h) + "\n")

# ---------------------------------------------------------------- data C file
c = ["/* Generated by gen/gen_tables.py from upstream data. Do not edit. */",
     '#include "pr_data.h"', "#include <stddef.h>\n"]

# is-a bitmaps
c.append("const uint32_t pr_attr_isa[PR_AC_COUNT_][PR_AC_WORDS] = {")
for cls in attr_classes:
    words = [0] * nwords
    for base in [cls] + classes.get(cls, []):
        if base in class_id:
            i = class_id[base]
            words[i >> 5] |= 1 << (i & 31)
    c.append("    {" + ", ".join(f"0x{w:08x}u" for w in words) + "},")
c.append("};\n")
c.append("const char *const pr_attr_class_name[PR_AC_COUNT_] = {")
c += [f'    "{cls}",' for cls in attr_classes]
c.append("};\n")

# type chart and natures
c.append(f"const uint8_t pr_type_chart_x2[{len(typechart)}][{len(typechart)}] = {{ /* multiplier x2, [attack][defend] */")
for row in typechart:
    c.append("    {" + ", ".join(str(int(v * 2)) for v in row) + "},")
c.append("};\n")
c.append(f"const double pr_nature_mult[{len(natures)}][6] = {{")
for row in natures:
    c.append("    {" + ", ".join(repr(float(v)) for v in row) + "},")
c.append("};\n")

# attr instances
blob = []  # extra arrays for lists
counter = [0]
stat_change_sources = []


def emit_list(ctype, items):
    counter[0] += 1
    name = f"L{counter[0]}"
    blob.append(f"static const {ctype} {name}[] = {{{', '.join(items)}}};")
    return name


def value(cls, k, s, v):
    kind, enum = s[0], s[1]
    if v is None:
        return {"str": "NULL", "json": "NULL", "fn": "PR_NO_FN", "intlist": "{0}", "enumlist": "{0}",
                "strlist": "{0}", "statchanges": "{0}", "statchanges_source": "{{0}, PR_NO_FN}"}.get(kind, "0")
    if kind == "bool":
        return "true" if v else "false"
    if kind in ("int", "double"):
        if isinstance(v, dict):
            v = v.get("$move", v.get("$ability"))
        return repr(v) if kind == "double" else str(int(v))
    if kind == "str":
        return c_str(v)
    if kind == "enum":
        return str(str_enum_num[enum][v])
    if kind == "fn":
        return str(v["$fn"])
    if kind == "intlist":
        return "{%s, %d}" % (emit_list("int32_t", [str(x) for x in v]), len(v)) if v else "{0}"
    if kind == "enumlist":
        return "{%s, %d}" % (emit_list("int32_t", [str(str_enum_num[enum][x]) for x in v]), len(v)) if v else "{0}"
    if kind == "strlist":
        return "{%s, %d}" % (emit_list("char *const", [c_str(x) for x in v]), len(v)) if v else "{0}"
    if kind == "statchanges":
        return "{%s, %d}" % (emit_list("pr_statchange", ["{%d, %d}" % (x["stat"], x["stages"]) for x in v]), len(v)) if v else "{0}"
    if kind == "statchanges_source":
        if isinstance(v, dict):
            return "{{0}, %d}" % v["$fn"]
        # An independent name series keeps existing generated lists stable.
        name = f"VSC{len(stat_change_sources)}"
        fixed = "{0}"
        if v:
            stat_change_sources.append(name)
            items = ", ".join("{%d, %d}" % (x["stat"], x["stages"]) for x in v)
            blob.append(f"static const pr_statchange {name}[] = {{{items}}};")
            fixed = "{%s, %d}" % (name, len(v))
        return "{%s, PR_NO_FN}" % fixed
    if kind == "json":
        return c_str(json.dumps(v))
    return "0"


inst_lines = []
attr_rows = []  # flat pr_attr table
effect_rows = []  # pr_attr_effects, parallel to attr_rows


def emit_attrs(attrs):
    start = len(attr_rows)
    for a in attrs:
        cls = a["$class"]
        spec = class_fields[cls]
        name = f"A{len(attr_rows)}"
        inits = []
        nulls = 0
        for i, (k, s) in enumerate(spec.items()):
            v = a.get(k)
            if v is None and s[2]:
                nulls |= 1 << i
            inits.append(f".{cname(k)} = {value(cls, k, s, v)}")
        if any(s[2] for s in spec.values()):
            inits.insert(0, f".nulls = 0x{nulls:x}u")
        inst_lines.append(f"static const pr_attr_{cls} {name} = {{{', '.join(inits) or '0'}}};")
        ec = a.get("extraCondition")
        cond = ec["$fn"] if isinstance(ec, dict) and "$fn" in ec else "PR_NO_FN"
        attr_rows.append(f"{{PR_AC_{cls}, {cond}, &{name}}}")
        effect_rows.append(effect_info(a))
    return start, len(attrs)


def effect_info(a):
    """MoveEffectAttr's option getters (trigger, firstHitOnly...) for one attr; zeros otherwise."""
    if "MoveEffectAttr" not in classes.get(a["$class"], []):
        return "{0}"
    o = a.get("options") if isinstance(a.get("options"), dict) else {}
    cond = o.get("condition")
    eco = o.get("effectChanceOverride")
    return "{%d, %s, %s, %s, %s, %d, %s}" % (
        o.get("trigger", 1), "true" if a.get("selfTarget") else "false",
        "true" if o.get("firstHitOnly") else "false", "true" if o.get("lastHitOnly") else "false",
        "true" if o.get("firstTargetOnly") else "false", -1 if eco is None else int(eco),
        cond["$fn"] if isinstance(cond, dict) and "$fn" in cond else "PR_NO_FN")


def fn_list(fns):
    """A list of closures: bare {"$fn"} (abilities), or MoveCondition objects whose apply() is
    this.func(...) (moves). Anything else stops the build rather than being dropped."""
    ids = []
    for x in fns:
        if isinstance(x, dict) and "$fn" in x:
            ids.append(str(x["$fn"]))
        elif isinstance(x, dict) and isinstance(x.get("func"), dict) and "$fn" in x["func"] \
                and set(x) == {"$class", "func"}:
            ids.append(str(x["func"]["$fn"]))
        else:
            raise SystemExit(f"condition of unknown shape: {x!r}")
    if not ids:
        return "{0}"
    return "{%s, %d}" % (emit_list("pr_fn_id", ids), len(ids))


# moves
move_rows = []
for m in moves:
    if m is None:
        continue
    a0, an = emit_attrs(m["attrs"])
    c0, cn = emit_attrs(m.get("chargeAttrs") or [])
    move_rows.append(
        "{%d, %s, %s, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %s, %s, %s, %s}" % (
            m["id"], c_str(m["name"]), c_str(m["$class"]), m["_type"], m["_category"], m["moveTarget"],
            m["power"], m["accuracy"], m["pp"], m["chance"], m["priority"], m["generation"], m["flags"],
            a0, an, c0, cn, "true" if m["isUnimplemented"] else "false",
            fn_list(m["conditions"]), fn_list(m["conditionsSeq2"]) , fn_list(m["conditionsSeq3"])))
ability_rows = []
for ab in abilities:
    if ab is None:
        continue
    a0, an = emit_attrs(ab["attrs"])
    ability_rows.append("{%d, %s, %d, %d, %d, %d, %d, %s}" % (
        ab["id"], c_str(ab["i18nKey"]), ab["generation"], ab["postSummonPriority"], ab["flags"], a0, an,
        fn_list(ab["conditions"])))

# species + forms
form_rows = []
species_rows = []


def passive_of(passives, idx):
    """speciesDataRegistry.getPassive(species, formIndex): per-form table, form 0 when the form has no entry"""
    if isinstance(passives, dict):
        return passives.get(str(idx), passives["0"])
    return passives


# SpeciesFormKeys for which PokemonSpeciesForm.getBaseExp() gives 1.5x baseExp
EXP_BOOST_KEYS = {"mega", "mega-x", "mega-y", "mega-z", "mega-original", "mega-curly", "mega-droopy",
                  "mega-stretchy", "primal", "gigantamax", "eternamax"}


def form_row(f, sid, idx, key, name, passive, sprite_key):
    bs = ", ".join(str(x) for x in f["baseStats"])
    return "{%d, %d, %s, %s, %d, %d, %d, %d, %d, {%s}, %d, %d, %d, %d, %d, %s, %d, %s}" % (
        sid, idx, c_str(key), c_str(name), f["type1"], -1 if f["type2"] is None else f["type2"],
        f["ability1"], f["ability2"], f["abilityHidden"], bs, f["baseTotal"],
        round(f["weight"] * 10), round(f["height"] * 10), f["catchRate"], f["baseExp"],
        "true" if f.get("isUnobtainable") else "false", passive,
        "true" if sprite_key in EXP_BOOST_KEYS else "false")


for sid in sorted(species, key=int):
    d = species[sid]
    s = d["species"]
    forms = s.get("forms") or []
    f0 = len(form_rows)
    if forms:
        for i, f in enumerate(forms):
            # getFormSpriteKey(): formSpriteKey ?? formKey
            sk = f["formSpriteKey"] if f.get("formSpriteKey") is not None else f["formKey"]
            form_rows.append(form_row(f, s["speciesId"], i, f["formKey"], f["formName"], passive_of(d["passives"], i), sk))
    else:
        form_rows.append(form_row(s, s["speciesId"], 0, "", "", passive_of(d["passives"], 0), ""))
    lm = d.get("levelMoves") or []
    lm_ref = "{0}"
    if lm and isinstance(lm, list) and all(isinstance(x, list) and len(x) == 2 for x in lm):
        lm_ref = "{%s, %d}" % (emit_list("pr_level_move", ["{%d, %d}" % (lv, mid) for lv, mid in lm]), len(lm))
    fct_mask = sum(1 << fct_names.index(n) for n in form_changes.get(sid, []))
    species_rows.append(
        "{%d, %s, %d, %d, %d, %d, %d, %s, %d, %d, %d, %d, %s, %s, 0x%xu}" % (
            s["speciesId"], c_str(s["name"]), s["_generation"], s["growthRate"],
            -1 if s["malePercent"] is None else round(s["malePercent"] * 10),
            (1 if s["subLegendary"] else 0) | (2 if s["legendary"] else 0) | (4 if s["mythical"] else 0),
            s["baseFriendship"], "true" if s["canChangeForm"] else "false", f0, len(form_rows) - f0,
            d.get("prevolution") if d.get("prevolution") is not None else -1,
            d.get("starter") if isinstance(d.get("starter"), int) else -1, lm_ref,
            "true" if d.get("evolutions") else "false", fct_mask))

for name, ids in sorted(move_sets.items()):
    c.append(f"const uint16_t pr_set_{snake(name).lower()}[] = {{{', '.join(str(i) for i in sorted(ids)) or '0'}}};")
    c.append(f"const uint16_t pr_set_{snake(name).lower()}_n = {len(ids)};")
c += blob
c += inst_lines
for cl in closures:
    if "vals" in cl:
        c.append(f"static const int16_t pr_closure_vals_{cl['id']}[] = {{{', '.join(str(v) for v in cl['vals'])}}};")
c.append(f"\nconst pr_closure_info pr_closures_meta[{max(len(closures), 1)}] = {{")
for cl in closures:
    mask = sum(1 << (v + 1) for v in cl.get("cap", []))
    vals = f", pr_closure_vals_{cl['id']}, {len(cl['vals'])}" if "vals" in cl else ", NULL, 0"
    c.append(f'    {{"{cl["owner"]}", "{closure_hash(cl)}", 0x{mask:x}u{vals}}},')
c.append("};")
c.append(f"\nconst pr_attr pr_attrs[{max(len(attr_rows), 1)}] = {{")
c += [f"    {r}," for r in attr_rows]
c.append("};")
c.append(f"\nconst pr_effect_info pr_attr_effects[{max(len(effect_rows), 1)}] = {{")
c += [f"    {r}," for r in effect_rows]
c.append("};")
bt_num = str_enum_num["BattlerTagType"]
bt_rows = ["{0, false, NULL, NULL}"] * len(bt_num)
for t, info in battler_tags.items():
    mask = sum(1 << l for l in info["lapseTypes"])
    baton = "true" if info["baton"] else "false"
    bt_rows[bt_num[t]] = "{0x%x, %s, %s, %s}" % (mask, baton, c_str(info["chain"][0]), c_str(t))
c.append("const pr_battler_tag_info pr_battler_tags_info[BATTLER_TAG_TYPE_COUNT_] = {")
c += [f"    {r}," for r in bt_rows]
c.append("};")
c.append(f"const pr_move pr_moves[PR_MOVE_COUNT] = {{")
c += [f"    {r}," for r in move_rows]
c.append("};")
c.append(f"const pr_ability pr_abilities[PR_ABILITY_COUNT] = {{")
c += [f"    {r}," for r in ability_rows]
c.append("};")
c.append(f"const pr_form pr_forms[PR_FORM_COUNT] = {{")
c += [f"    {r}," for r in form_rows]
c.append("};")
c.append(f"const pr_species pr_species_table[PR_SPECIES_COUNT] = {{")
c += [f"    {r}," for r in species_rows]
c.append("};")
# ---------------------------------------------------------------- locale keys
# The keys upstream builds names from: toCamelCase(<Enum>[value]) (move:<key>.name, pokemon:<key>,
# pokemonInfo:type.<key>...). The texts themselves stay in upstream's locale files.
move_keys = {v: camel(k) for k, v in enums["MoveId"].items()}
c.append("const pr_move_text_info pr_move_text[PR_MOVE_COUNT] = {")
for m in moves:
    c.append("    {%s, %s}," % (c_str(move_keys[m["id"]]), c_str(m.get("nameAppend") or "")))
c.append("};")
species_keys = {v: camel(k) for k, v in enums["SpeciesId"].items()}
c.append("const char *const pr_species_i18n[PR_SPECIES_COUNT] = {")
for sid in sorted(species, key=int):
    c.append("    %s," % c_str(species_keys[int(sid)]))
c.append("};")
TEXT_ENUMS = ["PokemonType", "Stat", "StatusEffect", "WeatherType", "BerryType"]
for en in TEXT_ENUMS:
    vals = enums[en]
    lo, hi = min(vals.values()), max(vals.values())
    rows = ["NULL"] * (hi - lo + 1)
    for k, v in vals.items():
        rows[v - lo] = c_str(camel(k))
    c.append(f"const char *const pr_i18n_{snake(en).lower()}[{hi - lo + 1}] = {{{', '.join(rows)}}};   /* value {lo}.. */")
with open(os.path.join(OUT, "pr_data.c"), "w") as f:
    f.write("\n".join(c) + "\n")

dh = f"""/* Generated by gen/gen_tables.py. Do not edit. */
#ifndef PR_DATA_H
#define PR_DATA_H
#include <stdint.h>
#include <stdbool.h>
#include "pr_enums.h"
#include "pr_attrs.h"

#define PR_TYPE_COUNT {len(typechart)}
#define PR_NATURE_COUNT {len(natures)}
#define PR_MOVE_COUNT {len(move_rows)}
#define PR_ABILITY_COUNT {len(ability_rows)}
#define PR_FORM_COUNT {len(form_rows)}
#define PR_SPECIES_COUNT {len(species_rows)}
#define PR_CLOSURE_COUNT {len(closures)}

typedef struct {{ const pr_fn_id *v; uint8_t n; }} pr_fnlist;
/* Upstream closure identity: owner ("move:263") + sha1 prefix of its JS source. */
typedef struct {{
    const char *owner, *hash;
    uint32_t cap;              /* probed captured values: bit (v + 1) set for each value v */
    const int16_t *vals;       /* probed captured values as a list (see dump-upstream.test.ts), or NULL */
    uint8_t n_vals;
}} pr_closure_info;
extern const pr_closure_info pr_closures_meta[];
typedef struct {{ int8_t level; uint16_t move; }} pr_level_move;
typedef struct {{ const pr_level_move *v; uint16_t n; }} pr_level_moves;

typedef struct {{
    uint16_t id;
    const char *name;
    const char *kind;          /* upstream class: AttackMove, StatusMove, SelfStatusMove */
    int8_t type, category, target;
    int16_t power, accuracy, pp, chance;
    int8_t priority, generation;
    uint32_t flags;            /* MoveFlags bits */
    uint16_t attr0, nattr;     /* slice of pr_attrs */
    uint16_t cattr0, ncattr;   /* chargeAttrs (ChargingAttackMove / ChargingSelfStatusMove): slice of pr_attrs */
    bool unimplemented;
    pr_fnlist conditions, conditions_seq2, conditions_seq3;
}} pr_move;

typedef struct {{
    uint16_t id;
    const char *key;           /* i18n key */
    int8_t generation, post_summon_priority;
    uint32_t flags;
    uint16_t attr0, nattr;
    pr_fnlist conditions;
}} pr_ability;

typedef struct {{
    uint16_t species;
    uint8_t form_index;
    const char *form_key, *form_name;
    int8_t type1, type2;       /* type2 = -1 when single-typed */
    uint16_t ability1, ability2, ability_hidden;
    uint8_t base_stats[6];
    uint16_t base_total;
    uint16_t weight_x10, height_x10;
    uint8_t catch_rate;
    uint16_t base_exp;
    bool unobtainable;
    uint16_t passive;          /* speciesDataRegistry.getPassive(species, formIndex) */
    bool exp_boost;            /* getBaseExp() is 1.5x baseExp (mega, primal, gigantamax, eternamax forms) */
}} pr_form;

typedef struct {{
    uint16_t id;
    const char *name;
    uint8_t generation, growth_rate;
    int16_t male_permille;     /* -1 = genderless */
    uint8_t rarity;            /* 1 sub-legendary, 2 legendary, 4 mythical */
    uint8_t base_friendship;
    bool can_change_form;
    uint16_t form0, nforms;    /* slice of pr_forms; form 0 is the species itself */
    int32_t prevolution;       /* species id or -1 */
    int32_t starter;           /* the root species of its evolution line (Ivysaur: Bulbasaur), or -1 as the dump has it (Bulbasaur -1, yet Mewtwo 150); not the starter cost */
    pr_level_moves level_moves;
    bool has_evolutions;       /* speciesDataRegistry.hasEvolutions() */
    /* Bit PR_FCT_<Class> set: some form change of this species answers to that trigger class
     * (SpeciesFormChangeTrigger.hasTriggerType), so triggerPokemonFormChange may act */
    uint32_t form_change_triggers;
}} pr_species;
{{fct_enum}}

extern const uint8_t pr_type_chart_x2[PR_TYPE_COUNT][PR_TYPE_COUNT];
extern const double pr_nature_mult[PR_NATURE_COUNT][6];
extern const pr_attr pr_attrs[];
/* MoveEffectAttr options per pr_attrs entry (zeros for other classes): trigger (MoveEffectTrigger),
 * selfTarget, firstHitOnly, lastHitOnly, firstTargetOnly, effectChanceOverride (-1 = none) and the
 * options.condition closure (StatStageChangeAttr and co., PR_NO_FN = none) */
typedef struct {{
    int8_t trigger;
    bool self_target, first_hit_only, last_hit_only, first_target_only;
    int16_t chance_override;
    pr_fn_id condition;
}} pr_effect_info;
extern const pr_effect_info pr_attr_effects[];
/* getBattlerTag(type): the lapse types it is built with (bit per BattlerTagLapseType), its class
 * and the BattlerTagType's own name */
typedef struct {{ uint16_t lapse_mask; bool baton; const char *cls, *name; }} pr_battler_tag_info;   /* baton: isBatonPassable (see the dump) */
extern const pr_battler_tag_info pr_battler_tags_info[];
extern const pr_move pr_moves[PR_MOVE_COUNT];
extern const pr_ability pr_abilities[PR_ABILITY_COUNT];
extern const pr_form pr_forms[PR_FORM_COUNT];
extern const pr_species pr_species_table[PR_SPECIES_COUNT];
/* Locale keys (upstream toCamelCase of the enum key): move:<key>.name, plus the " (N)" / " (P)"
 * upstream appends to unimplemented and partial moves; pokemon:<key> per pr_species_table row;
 * and for a few enums the key by value (index = value - the enum's lowest value) */
typedef struct {{ const char *key, *name_append; }} pr_move_text_info;
extern const pr_move_text_info pr_move_text[PR_MOVE_COUNT];
extern const char *const pr_species_i18n[PR_SPECIES_COUNT];
{{text_enum_decls}}
{{set_decls}}

#endif
"""
set_decls = "\n".join(f"extern const uint16_t pr_set_{snake(n).lower()}[]; extern const uint16_t pr_set_{snake(n).lower()}_n;"
                      for n in sorted(move_sets))
with open(os.path.join(OUT, "pr_data.h"), "w") as f:
    fct_enum = "enum {\n" + "".join(f"    PR_FCT_{n} = {i},\n" for i, n in enumerate(fct_names)) + "};"
    text_enum_decls = "\n".join(
        f"extern const char *const pr_i18n_{snake(en).lower()}[{max(enums[en].values()) - min(enums[en].values()) + 1}];"
        f"   /* {en}, from {min(enums[en].values())} */" for en in TEXT_ENUMS)
    f.write(dh.replace("{set_decls}", set_decls).replace("{fct_enum}", fct_enum).replace("{text_enum_decls}", text_enum_decls))

# closure manifest
with open(os.path.join(OUT, "closures.txt"), "w") as f:
    f.write("# id owner sha1(source)  -- generated; the C port implements each id in src/closures/*.c\n")
    for cl in closures:
        f.write(f"{cl['id']} {cl['owner']} {closure_hash(cl)}\n")

print(f"enums {len(enums)}+{len(str_enums)}, attr classes {len(attr_classes)}, attr instances {len(attr_rows)}, "
      f"moves {len(move_rows)}, abilities {len(ability_rows)}, species {len(species_rows)}, forms {len(form_rows)}, "
      f"closures {len(closures)}")

#!/usr/bin/env python3
"""Checks that the texts the game asks for are in the locale pack it is built from.

On 2026-12-29 an egg hatching showed "eggSkipPrompt" instead of its question: the pack (upstream 1.12.3.0's locales, pinned in sd-builder/pins.json) holds that text only
as plural forms (eggSkipPrompt_one / _other), the game asked for the bare key without a "count", and i18next, like the game, shows a missing key as its tail. The same
week the title's "Stats" entry asked for a key the pack never had, a wild double battle asked for "doubleWildAppeared" (the pack has "multiWildAppeared") and every trapping
move asked for "wrapOnTrap" and its kin (the pack renamed them "...OnAdd"). Nothing failed: the host tests read stand-in texts. This reads the game's sources for the text keys
they ask for and looks each up in the pack's English files (every language falls back to English), so a key the pack lacks, or a pin that renames one, fails the build.

    check_locale_keys.py REPO_ROOT (--locales DIR | --fetch-pins) [--allow FILE] [--min-keys N] [--min-names N] [--list]

REPO_ROOT     the checkout (game/, game-core/, battle-core/ ... are read)
--locales DIR a checkout of pokerogue-locales: DIR/en/battle.json ...
--fetch-pins  download the pack sd-builder/pins.json pins (the commit's zip from codeload.github.com, a few MB; GITHUB_TOKEN, if set, is sent) and read its en/ files
--allow FILE  keys the game asks for that the pack does not hold and nobody should be told about, one "key  # why" per line (default: sd-builder/tests/locale_keys_allow.txt)
--min-keys N  fail when fewer keys than N are found in the sources (default 400: the scan must not silently stop seeing the sources)
--min-names N the same for the names read from the generated tables (default 1500)
--list        print every key that was looked up, with how it was found

What is read: every string literal outside comments, in the C sources of the game and its cores (not their tests or tools), that is a whole key: "namespace:path.to.key"
(a namespace is the locale file's name in camelCase, as game/source/i18n.c and battle-core/src/text.c map it; "mysteryEncounters/x" is the file mystery-encounters/x-dialogue.json).
A key is found when the pack holds it as a string. A key the pack holds only as plural forms (_one, _other ...) or context forms (_male ...) counts only where the call says
"count" or "context" within the 800 characters after the literal, which is what i18next needs. Also found: the keys battle-core/src/text.c's key_aliases answer for (the old key
is fine when its new key is in the pack), the compiled-in texts (game/include/own_texts.h), the three custom encounters' dialogue (game/source/custom_texts.h) and the names the
generated tables spell out: every species (pokemon:), move (move:..name), ability (ability:..name / .description), nature and biome the game can show.
Looked up by shape only: a key the game builds with snprintf ("achv:%s.name") or by appending to a group ("pokemonInfo:type."): its namespace must be a file of the pack and the
object in front of the first % (or the group) must be in it.
Not seen at all: a key held in a variable the sources never spell out, or built from a table this does not read. English only: a language lacking a key falls back to English.
Standard library only.
"""
import io
import json
import os
import re
import sys
import time
import urllib.request
import zipfile

SOURCE_DIRS = ["game/source", "game/menus", "game/include", "game-core/src", "game-core/include", "battle-core/src", "battle-core/include", "battle-core/gen/out",
               "reward-core/src", "reward-core/include", "run-core/src", "run-core/include", "ai-core/src", "ai-core/include", "custom-core", "football-core"]
SKIP_DIRS = {"tests", "test", "tools", "build", "work"}
# upstream src/i18n-namespace-map.ts, as game/source/i18n.c has it
NS_MAP = {"titles": "trainer-titles", "moveTriggers": "move-trigger", "abilityTriggers": "ability-trigger", "battlePokemonForm": "pokemon-form-battle",
          "miscDialogue": "dialogue-misc", "battleSpecDialogue": "dialogue-final-boss", "doubleBattleDialogue": "dialogue-double-battle",
          "splashMessages": "splash-texts", "mysteryEncounterMessages": "mystery-encounter-texts", "biome": "biomes"}
PLURAL = ("_one", "_other", "_zero", "_two", "_few", "_many")
CONTEXT = ("_male", "_female")
KEY_RE = re.compile(r"[A-Za-z][A-Za-z0-9]*(?:/[A-Za-z][A-Za-z0-9]*)?:[A-Za-z0-9_][A-Za-z0-9_.]*")
FMT_RE = re.compile(r"[A-Za-z][A-Za-z0-9]*(?:/[A-Za-z][A-Za-z0-9]*)?:[A-Za-z0-9_.]*%[A-Za-z0-9_.%]*")
WINDOW = 800


def kebab(s):
    out = ""
    for i, c in enumerate(s):
        if c.isupper() and i > 0 and (s[i - 1].islower() or s[i - 1].isdigit()):
            out += "-"
        out += c.lower()
    return out


def ns_file(ns):
    if ns in NS_MAP:
        return NS_MAP[ns]
    if ns.startswith("mysteryEncounters/"):
        return "mystery-encounters/" + kebab(ns[18:]) + "-dialogue"
    return kebab(ns)


def blank_comments(src):
    """The source with its comments turned into spaces (offsets kept) and its string and character literals left as they are."""
    out, i, n = [], 0, len(src)
    while i < n:
        c = src[i]
        if c == "/" and i + 1 < n and src[i + 1] == "*":
            j = src.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append("".join(ch if ch == "\n" else " " for ch in src[i:j]))
            i = j
        elif c == "/" and i + 1 < n and src[i + 1] == "/":
            j = src.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i))
            i = j
        elif c in "\"'":
            j = i + 1
            while j < n and src[j] != c and src[j] != "\n":
                j += 2 if src[j] == "\\" else 1
            out.append(src[i : j + 1] if c == '"' else " " * (j + 1 - i))   # a character literal ('"') must not start a string for the scan that follows
            i = j + 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


def literals(src):
    """[(text, offset, code)]: the string literals outside comments, in order; code is the comment-free source."""
    code = blank_comments(src)
    return [(m.group(1), m.end(), code) for m in re.finditer(r'"((?:[^"\\\n]|\\.)*)"', code)]


class Pack:
    """The English files of a locale pack: {file name without .json: parsed}."""

    def __init__(self, files):
        self.files = files

    def node(self, key):
        ns, _, path = key.partition(":")
        data = self.files.get(ns_file(ns))
        for part in path.split("."):
            if isinstance(data, dict) and part in data:
                data = data[part]
            else:
                return None
        return data

    def has_file(self, ns):
        return ns_file(ns) in self.files

    def forms(self, key):
        """('exact', None), ('plural', suffix), ('context', suffix) or None."""
        if isinstance(self.node(key), str):
            return ("exact", None)
        for suf in PLURAL:
            if isinstance(self.node(key + suf), str):
                return ("plural", suf)
        for suf in CONTEXT:
            if isinstance(self.node(key + suf), str):
                return ("context", suf)
        return None


def read_pack_dir(path):
    files = {}
    base = os.path.join(path, "en")
    for dirpath, _dirs, names in os.walk(base):
        for f in names:
            if f.endswith(".json"):
                rel = os.path.relpath(os.path.join(dirpath, f), base).replace(os.sep, "/")[:-5]
                with open(os.path.join(dirpath, f), encoding="utf-8") as fh:
                    files[rel] = json.load(fh)
    if not files:
        raise SystemExit(f"FAIL no en/*.json files under {path}")
    return Pack(files)


def fetch_pack(root):
    with open(os.path.join(root, "sd-builder", "pins.json"), encoding="utf-8") as f:
        pin = json.load(f)["locales"]
    req = urllib.request.Request(pin["url"], headers={"User-Agent": "locale-key-check"})
    if os.environ.get("GITHUB_TOKEN") and "api.github.com" in pin["url"]:
        req.add_header("Authorization", "Bearer " + os.environ["GITHUB_TOKEN"])
    last = None
    for attempt in range(4):
        try:
            with urllib.request.urlopen(req, timeout=120) as r:
                data = r.read()
            break
        except Exception as e:  # network: wait and try again
            last = e
            if attempt < 3:
                time.sleep(2 * 2**attempt)
    else:
        raise SystemExit(f"FAIL could not download the locale pack from GitHub: {last}")
    z = zipfile.ZipFile(io.BytesIO(data))
    infos = [i for i in z.infolist() if not i.is_dir()]
    if len(infos) != pin["files"]:
        raise SystemExit(f"FAIL the pack at {pin['commit'][:7]} has {len(infos)} files, sd-builder/pins.json says {pin['files']}")
    files = {}
    for i in infos:
        parts = i.filename.split("/", 2)   # <repo>-<commit>/en/battle.json
        if len(parts) == 3 and parts[1] == "en" and parts[2].endswith(".json"):
            files[parts[2][:-5]] = json.loads(z.read(i).decode("utf-8"))
    return Pack(files)


def c_unescape(s):
    out, i = [], 0
    while i < len(s):
        if s[i] == "\\" and i + 1 < len(s):
            c = s[i + 1]
            out.append({"n": "\n", "t": "\t", "r": "\r", "0": "\0"}.get(c, c))
            i += 2
        else:
            out.append(s[i])
            i += 1
    return "".join(out)


def custom_pack(root):
    """{file: parsed}: the custom encounters' dialogue game/source/custom_texts.h compiles in (the #define'd JSON strings and the table that names their files)."""
    path = os.path.join(root, "game", "source", "custom_texts.h")
    if not os.path.exists(path):
        return {}
    with open(path, encoding="utf-8") as f:
        src = f.read()
    code = blank_comments(src)
    macros = {}
    for m in re.finditer(r"#define\s+(CUSTOM_\w+_JSON)((?:[^\n]*\\\n)*[^\n]*)", code):
        body = "".join(re.findall(r'"((?:[^"\\\n]|\\.)*)"', m.group(2)))
        try:
            macros[m.group(1)] = json.loads(c_unescape(body))
        except ValueError as e:
            raise SystemExit(f"FAIL {m.group(1)} in custom_texts.h is not JSON: {e}")
    files = {}
    for m in re.finditer(r'\{"([^"]+)",\s*(CUSTOM_\w+_JSON)\}', code):
        if m.group(2) in macros:
            files[m.group(1)] = macros[m.group(2)]
    return files


def own_keys(root):
    path = os.path.join(root, "game", "include", "own_texts.h")
    if not os.path.exists(path):
        return set()
    with open(path, encoding="utf-8") as f:
        return set(re.findall(r'!strcmp\(key,\s*"([^"]+)"\)', blank_comments(f.read())))


def aliases(root):
    """{old key: new key} from battle-core/src/text.c's key_aliases."""
    path = os.path.join(root, "battle-core", "src", "text.c")
    if not os.path.exists(path):
        return {}
    with open(path, encoding="utf-8") as f:
        code = blank_comments(f.read())
    m = re.search(r"key_aliases\[\]\s*=\s*\{(.*?)\n\};", code, re.S)
    if not m:
        return {}
    return dict(re.findall(r'\{"([^"]+:[^"]+)",\s*"([^"]+:[^"]+)"', m.group(1)))


def table_names(root):
    """[(key, how)]: the species, moves, abilities, natures and biomes the generated tables name."""
    found = []

    def block(path, start):
        if not os.path.exists(path):
            return None
        with open(path, encoding="utf-8", errors="replace") as f:
            src = f.read()
        i = src.find(start)
        if i < 0:
            return None
        return src[i : src.index("\n};", i)]

    gen = os.path.join(root, "battle-core", "gen", "out", "pr_data.c")
    b = block(gen, "const char *const pr_species_i18n[PR_SPECIES_COUNT]")
    found += [("pokemon:" + k, "species table") for k in re.findall(r'^\s*"([^"]+)",?\s*$', b or "", re.M)]
    b = block(gen, "const pr_move_text_info pr_move_text[PR_MOVE_COUNT]")
    found += [("move:%s.name" % k, "move table") for k in re.findall(r'^\s*\{"([^"]+)", "[^"]*"\}', b or "", re.M) if k != "none"]
    b = block(gen, "const pr_ability pr_abilities[PR_ABILITY_COUNT]")
    for k in re.findall(r'^\s*\{\d+, "([^"]+)"', b or "", re.M):
        if k != "none" and not re.fullmatch(r"ability\d+", k):   # the ids the pin has no ability for
            found += [("ability:%s.name" % k, "ability table"), ("ability:%s.description" % k, "ability table")]
    names = os.path.join(root, "game", "menus", "menus_names.c")
    for start, fmt, how in (("menu_nature_keys[", "nature:%s", "nature table"), ("menu_biome_keys[", "biome:%s", "biome table")):
        b = block(names, start)
        found += [(fmt % k, how) for k in re.findall(r'"([^"]+)"', b or "") if k]
    return found


def collect(root):
    """{key: [where]} for whole keys, {format: [where]} for snprintf'd ones, {key: bool} counting whether a call says count/context."""
    keys, fmts, says = {}, {}, {}
    for d in SOURCE_DIRS:
        for dirpath, dirs, files in os.walk(os.path.join(root, d)):
            dirs[:] = sorted(x for x in dirs if x not in SKIP_DIRS)
            for f in sorted(files):
                if not f.endswith((".c", ".h")):
                    continue
                rel = os.path.relpath(os.path.join(dirpath, f), root).replace(os.sep, "/")
                with open(os.path.join(dirpath, f), encoding="utf-8", errors="replace") as fh:
                    for lit, end, code in literals(fh.read()):
                        if KEY_RE.fullmatch(lit) and lit.endswith("."):   # "pokemonInfo:type.": the group a key is made in, by appending
                            fmts.setdefault(lit, []).append(rel)
                        elif KEY_RE.fullmatch(lit):
                            if re.fullmatch(r"[^:]*:\d+", lit):   # "ability:12": an identity, not a text
                                continue
                            keys.setdefault(lit, []).append(rel)
                            w = code[end : end + WINDOW]
                            says[lit] = says.get(lit, False) or ('"count"' in w or '"context"' in w)
                        elif FMT_RE.fullmatch(lit):
                            fmts.setdefault(lit, []).append(rel)
    return keys, fmts, says


def judge(key, pack, own, alias, custom, says):
    """(how, None) when the pack answers, else (None, why)."""
    if key in own:
        return "own text", None
    ns, _, path = key.partition(":")
    c = custom.get(ns_file(ns))
    if c is not None:
        node = c
        for part in path.split("."):
            node = node.get(part) if isinstance(node, dict) else None
        return ("custom text", None) if isinstance(node, str) else (None, "not in the compiled-in custom dialogue (game/source/custom_texts.h)")
    f = pack.forms(key)
    if f and f[0] == "exact":
        return "pack", None
    if f:
        if says:
            return "pack (" + f[0] + " form)", None
        want = "count" if f[0] == "plural" else "context"
        return None, f"the pack holds it only as {key}{f[1]} (and kin): the call must pass \"{want}\" or i18next finds nothing"
    if key in alias:
        if pack.forms(alias[key]):
            return "alias of " + alias[key], None
        return None, f"battle-core/src/text.c answers it with {alias[key]}, which the pack lacks too"
    if isinstance(pack.node(key), dict):
        return None, "it is a group of texts, not a text"
    if not pack.has_file(ns):
        return None, f"the pack has no file {ns_file(ns)}.json"
    return None, "not in the pack"


def judge_format(fmt, pack):
    """'shape' or a reason it fails: the namespace's file is in the pack and the group in front of the first % is too."""
    ns, _, path = fmt.partition(":")
    if not pack.has_file(ns):
        return None, f"the pack has no file {ns_file(ns)}.json"
    head = path[: path.index("%")] if "%" in path else path
    group = head.rsplit(".", 1)[0] if "." in head else ""
    if group and not isinstance(pack.node(ns + ":" + group), dict):
        return None, f"the pack has no group {ns}:{group}"
    return "shape", None


def read_allow(path):
    keys = set()
    if path and os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            for line in f:
                line = line.split("#", 1)[0].strip()
                if line:
                    keys.add(line)
    return keys


def main():
    args = sys.argv[1:]
    if not args:
        raise SystemExit(__doc__)
    root = args[0]
    allow_path = os.path.join(root, "sd-builder", "tests", "locale_keys_allow.txt")
    if "--allow" in args:
        allow_path = args[args.index("--allow") + 1]
    if "--locales" in args:
        pack = read_pack_dir(args[args.index("--locales") + 1])
    elif "--fetch-pins" in args:
        pack = fetch_pack(root)
    else:
        raise SystemExit("FAIL give --locales DIR or --fetch-pins")
    allow = read_allow(allow_path)
    own, alias, custom = own_keys(root), aliases(root), custom_pack(root)
    keys, fmts, says = collect(root)
    tables = table_names(root)
    least = int(args[args.index("--min-keys") + 1]) if "--min-keys" in args else 400
    least_names = int(args[args.index("--min-names") + 1]) if "--min-names" in args else 1500
    if len(keys) < least:
        raise SystemExit(f"FAIL only {len(keys)} text keys found in the sources (expected {least} or more): the scan is broken")
    if len(tables) < least_names:
        raise SystemExit(f"FAIL only {len(tables)} names found in the generated tables (expected {least_names} or more): the scan is broken")
    bad, counts = [], {}
    asked = set(keys) | {k for k, _ in tables} | set(fmts)

    def record(what, how, why, where):
        shown = how or "MISSING"
        if "--list" in args:
            print(f"{shown:28} {what}   {where}")
        if how:
            counts[how.split(" (")[0].split(" of ")[0]] = counts.get(how.split(" (")[0].split(" of ")[0], 0) + 1
        elif what in allow:
            counts["allowed"] = counts.get("allowed", 0) + 1
        else:
            bad.append(f"FAIL {what}: {why} ({where})")

    for key in sorted(keys):
        how, why = judge(key, pack, own, alias, custom, says[key])
        record(key, how, why, "; ".join(sorted(set(keys[key]))[:3]))
    seen = set()
    for key, how in tables:
        if key in seen:
            continue
        seen.add(key)
        if key in keys:
            continue
        h, why = judge(key, pack, own, alias, custom, False)
        record(key, h, why, how)
    for fmt in sorted(fmts):
        how, why = judge_format(fmt, pack)
        record(fmt, how, why, "; ".join(sorted(set(fmts[fmt]))[:3]))
    for a in sorted(allow - asked):
        print(f"note: {a} is in the allow list but no source asks for it any more")
    for b in bad:
        print(b)
    if bad:
        raise SystemExit(f"{len(bad)} of {len(asked)} texts the game asks for are not in the pack")
    summary = ", ".join(f"{n} {k}" for k, n in sorted(counts.items()))
    print(f"ok: {len(asked)} texts ({summary}) are in the pack of {len(pack.files)} English files")


if __name__ == "__main__":
    main()

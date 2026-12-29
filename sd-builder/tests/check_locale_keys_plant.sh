#!/bin/sh
# The check of the game's text keys against the locale pack: show check_locale_keys_test.py can fail. Each plant changes one line of a copy of check_locale_keys.py
# (the text OLD becomes NEW, once) and runs the tests over it (CHECK_SCRIPT); every copy must fail them.
# Usage: sd-builder/tests/check_locale_keys_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
WORK=${WORK:-/tmp/locale-keys-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; OLD=$2; NEW=$3
  cp "$HERE/check_locale_keys.py" "$WORK/check_locale_keys.py"
  n=$(OLD="$OLD" NEW="$NEW" python3 -I - "$WORK/check_locale_keys.py" <<'PY'
import os, sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
old, new = os.environ["OLD"], os.environ["NEW"]
n = s.count(old)
if n >= 1:
    open(p, "w", encoding="utf-8").write(s.replace(old, new, 1))
print(n)
PY
)
  if [ "$n" -lt 1 ]; then echo "$NAME: the text to change isn't in the script"; exit 2; fi
  python3 -c "import ast,sys; ast.parse(open('$WORK/check_locale_keys.py').read())" || { echo "$NAME: the changed copy doesn't parse"; exit 2; }
  st=0; CHECK_SCRIPT="$WORK/check_locale_keys.py" python3 -I "$HERE/check_locale_keys_test.py" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
}
# what is read
plant comments-not-skipped        'if c == "/" and i + 1 < n and src[i + 1] == "*":' 'if False:'
plant line-comments-not-skipped   'elif c == "/" and i + 1 < n and src[i + 1] == "/":' 'elif False:'
plant string-escape-ignored       'j += 2 if src[j] == "\\" else 1' 'j += 1'
plant char-literal-kept           'out.append(src[i : j + 1] if c == '"'"'"'"'"' else " " * (j + 1 - i))' 'out.append(src[i : j + 1])'
plant literals-read-with-comments 'code = blank_comments(src)
    return [(m.group(1)' 'code = src
    return [(m.group(1)'
plant tests-and-tools-read        'SKIP_DIRS = {"tests", "test", "tools", "build", "work"}' 'SKIP_DIRS = set()'
plant headers-not-read            'if not f.endswith((".c", ".h")):' 'if not f.endswith(".c"):'
plant game-core-not-read          '"game-core/src", ' ''
plant battle-core-gen-not-read    '"battle-core/gen/out",' ''
plant identity-keys-asked         'if re.fullmatch(r"[^:]*:\d+", lit):' 'if False:'
plant group-prefixes-asked-as-keys 'and lit.endswith(".")' 'and False'
# how a key is judged
plant plural-needs-no-count       'if says:' 'if True:'
plant count-looked-for-anywhere   'w = code[end : end + WINDOW]' 'w = code[end:]'
plant context-not-asked-for       "('\"count\"' in w or '\"context\"' in w)" "('\"count\"' in w)"
plant plural-forms-unknown        'PLURAL = ("_one", "_other", "_zero", "_two", "_few", "_many")' 'PLURAL = ()'
plant context-forms-unknown       'CONTEXT = ("_male", "_female")' 'CONTEXT = ()'
plant alias-ignored               'if key in alias:' 'if False:'
plant alias-target-unchecked      'if pack.forms(alias[key]):' 'if True:'
plant own-texts-ignored           'if key in own:' 'if False:'
plant custom-dialogue-ignored     'if c is not None:' 'if False:'
plant custom-dialogue-any-line    'isinstance(node, str)' 'True'
plant group-taken-for-a-text      'if isinstance(pack.node(key), dict):' 'if False:'
plant missing-file-not-said       'if not pack.has_file(ns):' 'if False:'
plant built-group-unchecked       'if group and not isinstance(pack.node(ns + ":" + group), dict):' 'if False:'
plant ns-map-dropped              'if ns in NS_MAP:' 'if False:'
plant mystery-files-unmapped      'if ns.startswith("mysteryEncounters/"):' 'if False:'
plant kebab-wrong                 'if c.isupper() and i > 0 and (s[i - 1].islower() or s[i - 1].isdigit()):' 'if c.isupper() and i > 0:'
# the tables
plant species-not-asked           '("pokemon:" + k, "species table")' '("battle:stats", "species table")'
plant move-effect-for-name        '("move:%s.name" % k, "move table")' '("move:%s.effect" % k, "move table")'
plant ability-description-not-asked '("ability:%s.description" % k, "ability table")' '("ability:%s.name" % k, "ability table")'
plant ability-ids-asked           'if k != "none" and not re.fullmatch(r"ability\d+", k):' 'if k != "none":'
plant nature-prefix-wrong         '("menu_nature_keys[", "nature:%s", "nature table")' '("menu_nature_keys[", "biome:%s", "nature table")'
plant biome-prefix-wrong          '("menu_biome_keys[", "biome:%s", "biome table")' '("menu_biome_keys[", "nature:%s", "biome table")'
# the verdict
plant allow-list-ignored          'elif what in allow:' 'elif False:'
plant unused-allow-not-noted      'for a in sorted(allow - asked):' 'for a in sorted(set()):'
plant fewer-keys-accepted         'if len(keys) < least:' 'if False:'
plant fewer-names-accepted        'if len(tables) < least_names:' 'if False:'
plant failures-do-not-fail        'if bad:
        raise SystemExit' 'if False:
        raise SystemExit'
# the pack
plant pack-size-unchecked         'if len(infos) != pin["files"]:' 'if False:'
plant other-languages-read        'parts[1] == "en"' 'parts[1] != ""'
echo "$total plants, $fails not caught"
[ "$fails" = 0 ]

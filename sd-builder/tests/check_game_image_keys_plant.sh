#!/bin/sh
# The check of the game's picture names against the art pack: show check_game_image_keys_test.py can fail. Each plant changes one line of a copy of
# check_game_image_keys.py and runs the tests over it (CHECK_SCRIPT); every copy must fail them.
# Usage: sd-builder/tests/check_game_image_keys_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/image-keys-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/check_game_image_keys.py" "$WORK/check_game_image_keys.py"
  sed -i "$EXPR" "$WORK/check_game_image_keys.py"
  n=$(diff "$HERE/check_game_image_keys.py" "$WORK/check_game_image_keys.py" | grep -c '^>' || true)
  if [ "$n" != 1 ]; then echo "$NAME: the change didn't apply ($n lines)"; [ -n "$DRY" ] && return 0; exit 2; fi
  [ -z "$DRY" ] || return 0
  python3 -c "import ast,sys; ast.parse(open('$WORK/check_game_image_keys.py').read())" || { echo "$NAME: the changed copy doesn't parse"; exit 2; }
  st=0; CHECK_SCRIPT="$WORK/check_game_image_keys.py" python3 -I "$HERE/check_game_image_keys_test.py" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
}
# what is read
plant comments-not-skipped        's/if c == "\/" and i + 1 < n and src\[i + 1\] == "\*":/if False:/'
plant line-comments-not-skipped   's/elif c == "\/" and i + 1 < n and src\[i + 1\] == "\/":/elif False:/'
plant string-escape-ignored       '0,/j += 2 if src\[j\] == "\\\\" else 1/s//j += 1/'
plant char-literal-not-skipped    's/elif c == "'"'"'":/elif False:/'
plant not-only-images-literals    's/if lit.startswith("images\/"):/if lit.startswith("images"):/'
plant wrapper-prefix-dropped      's/found.append(("images\/" + lit, m.group(1)))/found.append((lit, m.group(1)))/'
plant mui_frame-not-read          's/WRAPPERS = ("mui_image_ex", "mui_image", "mui_frame")/WRAPPERS = ("mui_image_ex", "mui_image")/'
plant mui_image-not-read          's/WRAPPERS = ("mui_image_ex", "mui_image", "mui_frame")/WRAPPERS = ("mui_image_ex", "mui_frame")/'
plant wrapper-any-argument        's/\\b(" + "|".join(WRAPPERS) + r")\\s\*\\(\\s\*\$"/\\b(" + "|".join(WRAPPERS) + r")\\s*\\(.*$"/'
plant menus-not-read              's/SOURCE_DIRS = \["game\/source", "game\/menus", "game\/include"\]/SOURCE_DIRS = ["game\/source", "game\/include"]/'
plant includes-not-read           's/SOURCE_DIRS = \["game\/source", "game\/menus", "game\/include"\]/SOURCE_DIRS = ["game\/source", "game\/menus"]/'
plant headers-not-read            's/if f.endswith((".c", ".h"))\]/if f.endswith(".c")]/'
plant rr-not-read                 's/for f in ("pak.c", "rr.c", "save.c", "snd.c")\]/for f in ("pak.c", "save.c", "snd.c")]/'
plant skeleton-main-read          's/for f in ("pak.c", "rr.c", "save.c", "snd.c")\]/for f in ("pak.c", "rr.c", "save.c", "snd.c", "main.c")]/'
plant battle-core-read            's/SOURCE_DIRS = \["game\/source", "game\/menus", "game\/include"\]/SOURCE_DIRS = ["game\/source", "game\/menus", "game\/include", "battle-core\/src"]/'
# how a name is judged
plant folder-names-judged         's/if name.endswith("\/") or "<" in name or " " in name:/if "<" in name or " " in name:/'
plant doc-names-judged            's/if name.endswith("\/") or "<" in name or " " in name:/if name.endswith("\/") or " " in name:/'
plant spaced-names-judged         's/if name.endswith("\/") or "<" in name or " " in name:/if name.endswith("\/") or "<" in name:/'
plant anything-pattern-judged     's/if name.count("\/", 0, name.index("%")) < 2:/if name.count("\/", 0, name.index("%")) < 1:/'
plant real-pattern-skipped        's/if name.count("\/", 0, name.index("%")) < 2:/if name.count("\/", 0, name.index("%")) < 3:/'
plant odd-format-judged           's/if rx is None:/if False:/'
plant d-matches-anything          's/"d": "\[0-9\]+"/"d": ".*"/'
plant s-stays-in-its-folder       's/"s": ".\*"/"s": "[^\/]*"/'
plant pattern-matches-a-prefix    's/return "pattern" if any(rx.fullmatch(s) for s in pool) else None/return "pattern" if any(rx.match(s) for s in pool) else None/'
plant pattern-matches-inside      's/return "pattern" if any(rx.fullmatch(s) for s in pool) else None/return "pattern" if any(rx.search(s) for s in pool) else None/'
plant pattern-always-found        's/return "pattern" if any(rx.fullmatch(s) for s in pool) else None/return "pattern"/'
plant json-pattern-over-stems     's/pool = files if name.endswith(".json") else stems/pool = stems/'
plant pattern-over-files          's/pool = files if name.endswith(".json") else stems/pool = files/'
plant png-name-not-exact          's/if name.endswith((".json", ".png")):/if name.endswith(".json"):/'
plant json-name-over-stems        's/if name.endswith((".json", ".png")):/if False:/'
plant file-over-all-files         's/return "file" if name in stems else None/return "file" if name in files else None/'
plant file-always-found           's/return "file" if name in stems else None/return "file"/'
# the pack
plant extra-without-images-prefix 's/files.add("images\/" + rel)/files.add(rel)/'
plant extra-ignored               's/files.add("images\/" + rel)/pass/'
plant stem-cuts-too-little        's/stems = {f\[:-4\] for f in files if f.endswith(".png")}/stems = {f[:-3] for f in files if f.endswith(".png")}/'
plant stems-of-everything         's/stems = {f\[:-4\] for f in files if f.endswith(".png")}/stems = {f[:-4] for f in files}/'
# the allow list and the verdict
plant allow-hides-found           's/if r is None and name in allow:/if name in allow:/'
plant allow-ignored               's/if r is None and name in allow:/if False:/'
plant unused-note-inverted        's/unused = sorted(a for a in allow if a not in names)/unused = sorted(a for a in allow if a in names)/'
plant allow-comments-kept         's/line = line.split("#", 1)\[0\].strip()/line = line.strip()/'
plant missing-not-failed          's/        raise SystemExit(f"{len(bad)} of {len(names)} picture names the game asks for are not in the pack")/        print("not in the pack")/'
plant missing-not-counted         's/if r is None:/if False:/'
plant scan-limit-off              's/else 50$/else 0/'
plant scan-limit-ignored          's/if len(names) < least:/if False:/'
# GitHub
plant truncated-accepted          's/if data.get("truncated"):/if False:/'
plant size-not-compared           's/if len(paths) != pins\["files"\]:/if False:/'
plant trees-listed-as-files       's/paths = \[t\["path"\] for t in data\["tree"\] if t\["type"\] == "blob"\]/paths = [t["path"] for t in data["tree"]]/'
plant one-try-only                's/for attempt in range(4):/for attempt in range(1):/'
plant three-tries-only            's/for attempt in range(4):/for attempt in range(3):/'
plant no-wait-between-tries       's/                time.sleep(2 \* 2\*\*attempt)/                pass/'
plant waits-after-the-last        's/            if attempt < 3:/            if True:/'
plant waits-a-flat-two            's/time.sleep(2 \* 2\*\*attempt)/time.sleep(2)/'
plant first-error-final           's/            last = e$/            last = e; break/'
plant token-not-sent              's/req.add_header("Authorization", "Bearer " + os.environ\["GITHUB_TOKEN"\])/pass/'
plant wrong-commit                's/git\/trees\/{pins\['"'"'commit'"'"'\]}?recursive=1/git\/trees\/main?recursive=1/'
plant not-recursive               's/?recursive=1/?x=1/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

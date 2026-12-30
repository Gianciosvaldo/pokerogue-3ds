#!/bin/sh
# Plants a fault in gfx.py / build_sd.py, one at a time, and checks that exp_variant_map_test.py fails on it.
# Needs the test's own dependencies (numpy, Pillow, fonttools, lz4).
#
#   assets-pipeline/tests/exp_variant_map_plant.sh
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=$(dirname "$HERE")
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail=0
n=0

plant() {   # file, what, sed expression
  n=$((n + 1))
  rm -rf "$T/p"
  mkdir -p "$T/p/tests"
  cp "$SRC"/*.py "$T/p/"
  cp "$HERE/exp_variant_map_test.py" "$T/p/tests/"
  sed -i "$3" "$T/p/$1"
  if cmp -s "$SRC/$1" "$T/p/$1"; then
    echo "PLANT $n ($2): the sed changed nothing"
    fail=1
    return
  fi
  if python3 -I "$T/p/tests/exp_variant_map_test.py" > "$T/out" 2>&1; then
    echo "PLANT $n SURVIVED: $2"
    fail=1
  else
    echo "plant $n caught: $2 ($(grep -m1 -E 'FAIL|Error' "$T/out" | cut -c1-110))"
  fi
}

plant gfx.py "nothing is ever derived" 's/    return out if added else None/    return None/'
plant gfx.py "a derived map is made even when the colours are all named" 's/    return out if added else None/    return out/'
plant gfx.py "the farthest colour is taken, not the nearest" 's/near = min(candidates, key=lambda s: (_colour_distance/near = max(candidates, key=lambda s: (_colour_distance/'
plant gfx.py "outlines and eyes (nearest colour not in the map) are recoloured too" 's/            if to is None:/            if to is None and False:/'
plant gfx.py "the pairs are not ordered by use" 's/order = sorted(exp_colours, key=lambda c: (-exp_colours\[c\], c))/order = sorted(exp_colours)/'
plant gfx.py "only the normal sprite counts as a candidate, not the map's own colours" 's/candidates = sorted(set(std_colours) | set(src))/candidates = sorted(set(std_colours))/'
plant gfx.py "the distance is not rounded" 's/    return round(sum((p - q) \*\* 2 for p, q in zip(la, lb)) \*\* 0.5, 6)/    return sum((p - q) ** 2 for p, q in zip(la, lb)) ** 0.5/'
plant gfx.py "transparent pixels count as colours" 's/rgba\[:, 3\] > 0\]/rgba[:, 3] >= 0]/'
plant gfx.py "the second variant is not derived" 's/    for variant, m in js.items():/    for variant, m in list(js.items())[:1]:/'
plant build_sd.py "upstream's own experimental map is derived over" 's/    if exp_rel in have_map or not os.path.exists(std_png)/    if not os.path.exists(std_png)/'
plant build_sd.py "a back sprite's map goes under the front's name" 's/    exp_rel = head + "exp\/" + tail/    exp_rel = head + "exp\/" + os.path.basename(tail)/'
plant build_sd.py "a map is derived without an experimental sheet" 's/ or not os.path.exists(exp_png):/ or False:/'
plant build_sd.py "the report doesn't name the derived maps" 's/            stats\["exp_maps"\].append(derived\[0\])/            pass/'
plant build_sd.py "the derived maps count as upstream's" 's/    stats\["extra"\] = own + len(stats\["exp_maps"\])/    stats["extra"] = own/'
plant build_sd.py "the map is stored as a plain JSON" 's/gfx.convert_variant_map(derived\[1\]), rpak.TYPE_VARIANT)/json.dumps(derived[1]).encode(), rpak.TYPE_VARIANT)/'

echo "$n planted, $([ "$fail" = 0 ] && echo "all caught" || echo "SOME NOT CAUGHT")"
exit $fail

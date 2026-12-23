#!/bin/sh
# Plants a fault in font.py / build_sd.py, one at a time, and checks that font_baseline_test.py's offline part (the made-up font) fails on it.
# The real font is not needed. Needs the test's own dependencies (numpy, Pillow, fonttools, lz4).
#
#   assets-pipeline/tests/font_baseline_plant.sh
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
  cp "$HERE/font_baseline_test.py" "$T/p/tests/"
  sed -i "$3" "$T/p/$1"
  if cmp -s "$SRC/$1" "$T/p/$1"; then
    echo "PLANT $n ($2): the sed changed nothing"
    fail=1
    return
  fi
  if python3 -I "$T/p/tests/font_baseline_test.py" > "$T/out" 2>&1; then
    echo "PLANT $n SURVIVED: $2"
    fail=1
  else
    echo "plant $n caught: $2 ($(grep -m1 FAIL "$T/out" | cut -c1-110))"
  fi
}

plant font.py "the shift has the wrong sign" 's/        shift = -d_bot/        shift = d_bot/'
plant font.py "the shift is not bounded" 's/MAX_ALIGN = 2 /MAX_ALIGN = 99 /'
plant font.py "a glyph resting on the baseline is not anchored" 's/if y_min == 0 or (letters_slid/if False or (letters_slid/'
plant font.py "a glyph hinting resized is moved like one it slid" 's/and d_top == d_bot):/and True):/'
plant font.py "an edge on a pixel centre is guessed" 's/if abs(v - round(v)) < 1e-6:/if False:/'
plant font.py "the letters never count as slid" '/^def letters_slid/,/^def bake/ s/            return True/            return False/'
plant font.py "the letters always count as slid" '/^def letters_slid/,/^def bake/ s/^    return False/    return True/'
plant font.py "the design size is moved too" 's/ and size % NATIVE_PX else None/ else None/'
plant font.py "CJK glyphs are moved too" 's/any(a <= cp <= b for a, b in ALIGN_RANGES)/True/'
plant build_sd.py "the builder does not align the emerald font" 's/name in font.BASELINE_ALIGNED)/False)/'
plant build_sd.py "the builder aligns every font" 's/name in font.BASELINE_ALIGNED)/True)/'
echo "$n plants, $([ $fail = 0 ] && echo all caught || echo SOME NOT CAUGHT)"
exit $fail

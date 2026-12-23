#!/bin/sh
# The species page's ribbon tray: show pokedexpage_ribbons_test can fail. Each plant changes one line of a copy of source/pokedexpage_model.c or
# source/pokedexpage_text.c, rebuilds the test with it and runs it on the fixture; every copy must exit 1.
# Usage: tests/pokedexpage_ribbons_plant.sh [fixture]   (from any folder; it defaults to fixtures/pokedex-ribbons.native.txt.gz)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
FIX=${1:-$HERE/fixtures/pokedex-ribbons.native.txt.gz}
WORK=${WORK:-/tmp/pokedexpage-ribbons-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
# plant <name> <model|text> <sed expression>
plant() {
  NAME=$1; FILE=$2; EXPR=$3
  SRC="$HERE/../source/pokedexpage_$FILE.c"
  cp "$SRC" "$WORK/pokedexpage_$FILE.c"
  sed -i "$EXPR" "$WORK/pokedexpage_$FILE.c"
  n=$(diff "$SRC" "$WORK/pokedexpage_$FILE.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  rm -f "$WORK/t"
  VAR=PPR_MODEL; [ "$FILE" = text ] && VAR=PPR_TEXT
  make -s -C "$HERE" "$VAR=$WORK/pokedexpage_$FILE.c" PPR_EXE="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; timeout 120 "$WORK/t" "$FIX" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
plant tray-of-the-uncaught        model '/^int pdp_ribbons/,/^}/s/if (!caught_of(s, s->starter)) return -1;/;/'
plant none-is-an-empty-tray       model 's/if (!has_ribbons(s)) return PDP_NO_RIBBONS;/;/'
plant a-classic-win-is-no-ribbon  model 's/static bool has_ribbons(const pdp_state\* s) { return s->sys->dex\[s->species\].ribbon_flags || s->sys->starters\[s->species\].classic_win_count; }/static bool has_ribbons(const pdp_state* s) { return s->sys->dex[s->species].ribbon_flags; }/'
plant wins-show-no-classic        model 's/if (s->sys->starters\[s->species\].classic_win_count) has |= GC_RIBBON_CLASSIC;/;/'
plant no-support-shows-alone      model 's/if (has \& GC_RIBBON_NO_SUPPORT) has |= GC_RIBBON_NO_HEAL | GC_RIBBON_NO_SHOP;/;/'
plant ribbons-of-other-lines      model 's/has \&= ribbons_available(s->species);/;/'
plant types-of-the-evolutions     model '/^static uint64_t ribbons_available/,/^}/s/chain_add(line, \&n, (uint16_t)species);/;/'
plant first-form-only             model '/^static uint64_t ribbons_available/,/^}/s/for (int f = 0; f < d->nforms; f++) {/for (int f = 0; f < 1; f++) {/'
plant second-type-lost            model 's/if (form->type2 >= 0 \&\& form->type2 < 18) mask |= GC_RIBBON_MONO_NORMAL << form->type2;/;/'
plant generation-off-by-one       model 's/mask |= GC_RIBBON_MONO_GEN_1 << (d->generation - 1);/mask |= GC_RIBBON_MONO_GEN_1 << d->generation;/'
plant friendship-after-fresh      model 's/RIBBON_ORDER\[PDP_RIBBONS\] = {27, 29, 32,/RIBBON_ORDER[PDP_RIBBONS] = {27, 32, 29,/'
plant up-at-the-top-stays         model 's/else if (n % cols > cursor) to = n - n % cols + cursor;.*$/else if (n % cols > cursor) to = cursor;/'
plant up-short-row-not-lifted     model 's/else to = n - n % cols + cursor - cols;.*$/else to = n - n % cols + cursor;/'
plant down-past-the-end           model 's/case PDP_TRAY_DOWN: to = row < rows - 1 \&\& cursor + cols < n ? cursor + cols : cursor % cols; break;/case PDP_TRAY_DOWN: to = row < rows - 1 ? cursor + cols : cursor % cols; break;/'
plant left-stops-at-first         model 's/case PDP_TRAY_LEFT: to = cursor == 0 ? n - 1 : cursor - 1; break;/case PDP_TRAY_LEFT: to = cursor == 0 ? 0 : cursor - 1; break;/'
plant right-stops-at-last         model 's/case PDP_TRAY_RIGHT: to = cursor == n - 1 ? 0 : cursor + 1; break;/case PDP_TRAY_RIGHT: to = cursor == n - 1 ? cursor : cursor + 1; break;/'
plant entry-lit-by-wins-only      model 's/(i == 7 \&\& !has_ribbons(s));/(i == 7 \&\& !sys->starters[species].classic_win_count);/'
plant gen-icon-shifted            text  's/return RIBBON_GEN_ICONS\[bit - 18\];/return RIBBON_GEN_ICONS[(bit - 17) % 9];/'
plant classic-icon-typeless       text  's/if (bit == 27) return "classic_ribbon_default";/;/'
plant friendship-icon-typeless    text  's/if (bit == 29) return "ribbon_friendship";/;/'
plant keys-of-two-swapped         text  's/"nuzlocke", \( *\)"friendship",/"friendship", \1"nuzlocke",/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

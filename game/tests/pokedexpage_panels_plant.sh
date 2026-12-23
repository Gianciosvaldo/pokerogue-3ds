#!/bin/sh
# The species page's panels: show pokedexpage_panels_test can fail. Each plant changes one line of a copy of source/pokedexpage_model.c, rebuilds the test
# with it and runs it on the fixture; every copy must exit 1.
# Usage: tests/pokedexpage_panels_plant.sh [fixture]   (from any folder; the fixture defaults to fixtures/pokedex-panels.native.txt.gz)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
FIX=${1:-$HERE/fixtures/pokedex-panels.native.txt.gz}
WORK=${WORK:-/tmp/pokedexpage-panels-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
# plant <name> <sed expression>
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/pokedexpage_model.c" "$WORK/pokedexpage_model.c"
  sed -i "$EXPR" "$WORK/pokedexpage_model.c"
  n=$(diff "$HERE/../source/pokedexpage_model.c" "$WORK/pokedexpage_model.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  rm -f "$WORK/t"
  make -s -C "$HERE" PPP_MODEL="$WORK/pokedexpage_model.c" PPP_EXE="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; timeout 60 "$WORK/t" "$FIX" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
plant stats-of-form-zero        '/^bool pdp_base_stats/,/^}/s/form_at(s->species, s->form_index)/form_at(s->species, 0)/'
plant stats-of-the-unseen       '/^bool pdp_base_stats/,/^}/s/if (!seen(s) || !f) return false;/if (!f) return false;/'
plant stats-shifted             's/out\[i\] = f->base_stats\[i\];/out[i] = f->base_stats[(i + 1) % 6];/'
plant stats-total-short         's/\*total = f->base_total;/*total = f->base_total - 1;/'
plant abilities-of-form-zero    '/^int pdp_abilities/,/^}/s/form_at(s->species, s->form_index)/form_at(s->species, 0)/'
plant abilities-of-the-unseen   's/if (!seen(s) || !f) return -1;/if (!f) return -1;/'
plant species-starter-data      '/^int pdp_abilities/,/^}/s/s->sys->starters\[s->starter_id\]/s->sys->starters[s->species]/'
plant second-ability-repeated   's/if (f->ability2 \&\& f->ability2 != f->ability1)/if (f->ability2)/'
plant second-ability-lit-wrong  's/st->ability_attr \& 2\([,}]\)/st->ability_attr \& 1\1/'
plant hidden-repeated           's/if (f->ability_hidden \&\& f->ability_hidden != f->ability1) {/if (f->ability_hidden) {/'
plant hidden-lit-wrong          's/st->ability_attr \& 4\([,}]\)/st->ability_attr \& 2\1/'
plant hidden-header-missing     's/out\[n++\] = (pdp_entry){PDE_HIDDEN_HEADER, [^}]*};/;/'
plant passive-always-lit        's/st->passive_attr > 0\([,}]\)/true\1/'
plant passive-missing           's/if (f->passive) {/if (0) {/'
plant natures-without-catch     '/^int pdp_natures/,/^}/s/if (!caught_of(s, s->starter)) return -1;/;/'
plant natures-of-the-species    's/s->sys->dex\[page_starter(s)\].nature_attr/s->sys->dex[s->species].nature_attr/'
plant nature-bit-off            's/attr \& (1u << (i + 1))/attr \& (1u << i)/'
plant nature-one-short          's/for (int i = 0; i < 25; i++)$/for (int i = 0; i < 24; i++)/'
plant effect-order              's/static const int STAT\[5\] = {0, 1, 4, 2, 3};/static const int STAT[5] = {0, 1, 2, 3, 4};/'
plant effect-swapped            's/\*up = STAT\[nature \/ 5\];/*up = STAT[nature % 5];/'
plant neutral-has-effect        's/ || nature \/ 5 == nature % 5) return;/) return;/'
plant list-shows-fewer          's/#define PDP_VISIBLE 8/#define PDP_VISIBLE 7/;s/l->rows = n < PDP_VISIBLE ? n : PDP_VISIBLE;/l->rows = n < 7 ? n : 7;/'
plant list-down-no-wrap         's/else l->cursor = l->scroll = 0;/else (void)0;/'
plant list-up-wraps-to-top      's/else l->cursor = l->rows - 1, l->scroll = l->n - l->rows;/else l->cursor = l->scroll = 0;/'
plant list-up-scrolls-late      's/else if (l->scroll > 0) l->scroll--;/else if (l->scroll > 1) l->scroll--;/'
plant list-stops-on-headers     's/e\[i\].kind == PDE_HIDDEN_HEADER || e\[i\].kind == PDE_PASSIVE_HEADER/e[i].kind == PDE_HIDDEN_HEADER \&\& e[i].kind == PDE_PASSIVE_HEADER/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

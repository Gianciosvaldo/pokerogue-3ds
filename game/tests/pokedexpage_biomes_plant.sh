#!/bin/sh
# The species page's biomes and evolutions: show pokedexpage_biomes_test can fail. Each plant changes one line of a copy of source/pokedexpage_model.c or
# source/pokedexpage_text.c, rebuilds the test with it and runs it on the fixture; every copy must exit 1.
# Usage: tests/pokedexpage_biomes_plant.sh [fixture]   (from any folder; it defaults to fixtures/pokedex-biomes.native.txt.gz)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
FIX=${1:-$HERE/fixtures/pokedex-biomes.native.txt.gz}
WORK=${WORK:-/tmp/pokedexpage-biomes-plant}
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
  VAR=PPB_MODEL; [ "$FILE" = text ] && VAR=PPB_TEXT
  make -s -C "$HERE" "$VAR=$WORK/pokedexpage_$FILE.c" PPB_EXE="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; timeout 120 "$WORK/t" "$FIX" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
plant biomes-of-the-unseen        model '/^int pdp_biomes/,/^}/s/if (!seen(s)) return -1;/;/'
plant biomes-without-prevolutions model 's/for (int p = gc_species_prevolution(s->species); p > 0; p = gc_species_prevolution((uint16_t)p)) line_add(line, \&lines, (uint16_t)p);/;/'
plant biomes-without-evolutions   model '/^int pdp_biomes/,/^}/s/chain_add(line, \&lines, s->species);/;/'
plant chain-one-step              model 's/    chain_add(line, n, to);/    ;/'
plant biomes-all-day-first        model 's/TOD_SLOT\[5\] = {1, 2, 3, 4, 0}/TOD_SLOT[5] = {0, 1, 2, 3, 4}/'
plant burmy-slum-and-beach        model 's/form = biome == BIOME_ID_BEACH ? 1 : biome == BIOME_ID_SLUM ? 2 : 0;/form = biome == BIOME_ID_BEACH ? 2 : biome == BIOME_ID_SLUM ? 1 : 0;/'
plant rotom-in-any-form           model 's/} else if (s->species == SP_ROTOM) {/} else if (s->species == 0) {/'
plant lycanroc-night-is-dusk      model 's/first == PDP_TOD_NIGHT ? 1 : 0;/first == PDP_TOD_NIGHT ? 2 : 0;/'
plant formless-species-have-one   model 's/return d->nforms == 1 \&\& (!first || !\*first) ? 0 : d->nforms;/return d->nforms;/'
plant biomes-cancel-missing       model '/^int pdp_biomes/,/^}/s/out\[n++\] = (pdp_entry){PDE_CANCEL, 0, true, 0, 0, 0};/;/'
plant evolutions-of-the-unseen    model '/^int pdp_evolutions/,/^}/s/if (!seen(s)) return -1;/;/'
plant prevolution-any-target      model 's/if (e->species != s->species || !pre_evolution_of(s, e, pre)) continue;/if (!pre_evolution_of(s, e, pre)) continue;/'
plant prevolution-any-form        model '/^static bool pre_evolution_of/,/^}/s/return evo \&\& cur \&\& !strcmp(evo, cur);/return evo != NULL;/'
plant prevolution-header-missing  model 's/if (!found++) out\[n++\] = (pdp_entry){PDE_PREVO_HEADER, 0, true, 0, 0, 0};/found++;/'
plant prevolution-opens-form-zero model 's/(uint8_t)form_of_key(pre, opens), (uint16_t)(se->start + i)};/0, (uint16_t)(se->start + i)};/'
plant evolutions-of-every-form    model 's/if (cur \&\& from \&\& strcmp(from, cur)) continue;.*/;/'
plant evolution-opens-form-zero   model 's/const int form = form_of_key(e->species, key \&\& \*key ? key : cur ? cur : "");/const int form = 0;/'
plant evolution-lit-if-caught     model 's/const bool lit = caught_of(s, e->species) \&\& other_form_caught(s, e->species, form);/const bool lit = caught_of(s, e->species) != 0;/'
plant forms-of-any-form           model 's/if (!from || strcmp(from, cur)) continue;/if (!from) continue;/'
plant forms-header-only-if-shown  model '/^int pdp_evolutions/,/^}/s/found++;\n    if (!c->n_parts) continue;/X/; s/    if (!c->n_parts) continue;/    if (!c->n_parts) { }/'
plant form-always-lit             model 's/out\[n++\] = (pdp_entry){PDE_FORM, s->species, other_form_caught(s, s->species, c->form), 0, c->form, (uint16_t)i};/out[n++] = (pdp_entry){PDE_FORM, s->species, true, 0, c->form, (uint16_t)i};/'
plant list-stops-on-biomes        model 's/        || e\[i\].kind == PDE_BIOME || e\[i\].kind == PDE_PREVO_HEADER/        || e[i].kind == PDE_PREVO_HEADER/'
plant long-biome-list-stuck       model 's/l->scrolls = headers == n - 1 \&\& n > l->rows;/l->scrolls = false \&\& headers;/'
plant scrolling-list-no-wrap      model 's/l->scroll = down ? (l->scroll < l->n - l->rows ? l->scroll + 1 : 0)/l->scroll = down ? (l->scroll < l->n - l->rows ? l->scroll + 1 : l->scroll)/'
plant biome-times-always          text  's/if (e->source == PDP_TOD_ALL) snprintf/if (e->source == 0) snprintf/'
plant biome-tier-lost             text  's/GM_E_BIOME_POOL_TIER, e->level,/GM_E_BIOME_POOL_TIER, 0,/'
plant level-text-from-eleven      text  's/if (e->level > 1) {/if (e->level > 10) {/'
plant item-rarity-off             text  's/e->item > 50 ? "pokemonEvolutions:ultra"/e->item > 5 ? "pokemonEvolutions:ultra"/'
plant level-up-always             text  's/if (!parts) tr(i18n, "pokemonEvolutions:levelUp"/tr(i18n, "pokemonEvolutions:levelUp"/'
plant time-takes-the-first        text  's/GM_E_TIME_OF_DAY, c->v\[c->n - 1\]/GM_E_TIME_OF_DAY, c->v[0]/'
plant genders-swapped             text  's/c->v\[0\] == 0 ? "♂" : c->v\[0\] == 1 ? "♀" : ""/c->v[0] == 0 ? "♀" : c->v[0] == 1 ? "♂" : ""/'
plant later-parts-not-lowered     text  's/      lower_first(s);/      ;/'
plant never-wraps                 text  's/enum { PART = 160, PARTS = 8, WRAP = 60 };/enum { PART = 160, PARTS = 8, WRAP = 600 };/'
plant connector-lost              text  's/(int)(brk - joined), joined, a, brk + 2);/(int)(brk - joined), joined, "", brk + 2);/'
plant item-on-and-off-alike       text  's/static const char\* const KEY\[\] = {"ability", "item", "deactivateItem",/static const char* const KEY[] = {"ability", "item", "item",/'
plant expanded-name-plain         text  's/if (species < 2000) {/if (species < 20000) {/'
plant appended-name-is-form-only  text  's/tr(i18n, "pokemonForm:appendForm.generic", "pokemonName", name, "formName", ret, out, n);/snprintf(out, (size_t)n, "%s", ret);/'
echo "$((total - fails))/$total plants caught"
[ "$fails" = 0 ]

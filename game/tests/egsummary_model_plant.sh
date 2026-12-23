#!/bin/sh
# The Egg Summary's model: show egsummary_model_test can fail. Each plant changes one line of a copy of source/egsummary_model.c or source/scroll_grid.c,
# rebuilds the test with it and runs it on the fixture; every copy must exit 1.
# Usage: tests/egsummary_model_plant.sh [fixture]   (from any folder; the fixture defaults to fixtures/egg-summary.native.txt.gz)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
FIX=${1:-$HERE/fixtures/egg-summary.native.txt.gz}
WORK=${WORK:-/tmp/egsummary-model-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
# plant <name> <model|grid> <sed expression>
plant() {
  NAME=$1; WHICH=$2; EXPR=$3
  cp "$HERE/../source/egsummary_model.c" "$WORK/egsummary_model.c"
  cp "$HERE/../source/scroll_grid.c" "$WORK/scroll_grid.c"
  if [ "$WHICH" = model ]; then F=egsummary_model.c; else F=scroll_grid.c; fi
  sed -i "$EXPR" "$WORK/$F"
  n=$(diff "$HERE/../source/$F" "$WORK/$F" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" ESM_MODEL="$WORK/egsummary_model.c" ESM_GRID="$WORK/scroll_grid.c" ESM_EXE="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" "$FIX" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
# the order
plant order-tier-reversed        model 's/prev->tier > c->tier ||/prev->tier < c->tier ||/'
plant order-species-reversed     model 's/prev->species > c->species)/prev->species < c->species)/'
plant order-ties-swapped         model 's/prev->species > c->species)/prev->species >= c->species)/'
# the info panel
plant candy-rainbow-edge         model 's/h->candy >= MAX_STARTER_CANDY_COUNT/h->candy > MAX_STARTER_CANDY_COUNT/'
plant gender-new-wrong-bit       model 's/(1u << h->gender) \* DEX_MALE/(1u << h->gender) * DEX_SHINY/'
plant gender-shown-when-genderless model 's/if (h->gender > -1) {/if (h->gender >= -1) {/'
plant form-shown-when-empty      model 's/if (form \&\& form\[0\]) {/if (form) {/'
plant form-bit-not-shifted-128   model 's/(uint64_t)DEX_DEFAULT_FORM << form/(uint64_t)1 << form/'
plant form-cut-at-16-chars       model 's/js_length(form) > FORM_CUTOFF/js_length(form) >= FORM_CUTOFF/'
plant form-cut-keeps-one-more    model 's/FORM_CUTOFF - 3)/FORM_CUTOFF - 2)/'
plant ability-money-from-slot-1  model 's/o->ability_money = h->ability_index == 2;/o->ability_money = h->ability_index >= 1;/'
plant ability-owned-slot-bit     model 's/(a \& 2) \&\& root_has_ability(h, 1)/(a \& 2) \&\& root_has_ability(h, 0)/'
plant ability-owned-by-slot      model 's/h->root_ability\[attr_bit_index\] == h->root_ability\[h->ability_index\]/attr_bit_index == h->ability_index/'
plant nature-label-bit           model 's/1u << (h->nature + 1)/1u << h->nature/'
plant nature-stats-swapped       model 's/if (m > 1) inc = s;/if (m < 1) inc = s;/'
plant nature-neutral-text        model 's/"%s\\n(-)"/"%s (-)"/'
plant shiny-bit-swapped          model 's/1u << (h->shiny ? 1 : 0)/1u << (h->shiny ? 0 : 1)/'
plant variant-bit-shift          model 's/#define DEX_DEFAULT_VARIANT_SHIFT 4/#define DEX_DEFAULT_VARIANT_SHIFT 3/'
plant shiny-new-only-shiny-rule  model 's/ \&\& (caught \& DEX_SHINY) == DEX_SHINY//'
plant iv-diff-when-uncaught      model 's/if (caught == 0) o->iv\[i\].diff = ESM_NO_DIFF;/if (caught == 1) o->iv[i].diff = ESM_NO_DIFF;/'
plant iv-equal-is-plus           model 's/h->ivs_before\[i\] < h->ivs\[i\]/h->ivs_before[i] <= h->ivs[i]/'
plant iv-perfect-at-30           model 's/o->iv\[i\].perfect = h->ivs\[i\] == 31;/o->iv[i].perfect = h->ivs[i] >= 30;/'
plant egg-move-unlocked-before   model 's/(h->egg_moves_now \& (1u << em)) != 0/(h->egg_moves_before \& (1u << em)) != 0/'
plant egg-move-plus-inverted     model 's/was ? "" : "(+) "/was ? "(+) " : ""/'
plant egg-move-type-hidden-locked model 's/o->egg_move\[em\].type = has ?/o->egg_move[em].type = unlocked ?/'
plant egg-move-locked-text       model 's/"???"/"--"/'
plant tier-frame-manaphy-only    model 's/h->species == SP_MANAPHY || h->species == SP_PHIONE/h->species == SP_MANAPHY/'
plant tier-frame-off-by-one      model 's/o->tier = h->tier;/o->tier = h->tier + 1;/'
# the icon
plant icon-owned-ignores-form    model 's/o->owned = h->caught_before == 0 || new_form(h);/o->owned = h->caught_before == 0;/'
plant icon-bounce-ignores-shiny  model 's/ || new_shiny_or_variant(h) || new_form(h);/ || new_form(h);/'
plant icon-bounce-ignores-form   model 's/new_shiny_or_variant(h) || new_form(h);/new_shiny_or_variant(h);/'
plant icon-hidden-ability-slot   model 's/o->hidden_ability = h->ability_index == 2;/o->hidden_ability = h->ability_index >= 1;/'
# the state
plant cursor-icon-passive        model 's/s->mode\[cursor\] = ESS_ANIM_ACTIVE;/s->mode[cursor] = ESS_ANIM_PASSIVE;/'
plant old-cursor-keeps-mode      model 's/if (last > -1) s->mode\[last\] = ESS_ANIM_NONE;//'
plant scroll-keeps-cursor-active model 's/s->mode\[i\] = i < to_show/s->mode[i] = i == s->cursor ? ESS_ANIM_ACTIVE : i < to_show/'
plant panel-ignores-scroll       model 's/s->detail = cursor + sg_item_offset(&s->grid);/s->detail = cursor;/'
plant detail-hook-ignored        model 's/{ ((ess_state\*)ud)->detail = index; }/{ (void)ud; (void)index; }/'
plant cell-ignores-scroll        model 's/? cell + sg_item_offset(\&s->grid) : -1; }/? cell : -1; }/'
plant grid-one-cell-short        model 's/s->n < ESS_ICONS ? s->n : ESS_ICONS;/s->n < ESS_ICONS ? s->n : ESS_ICONS - 1;/'
# the shared scroll helper
plant ceil-becomes-floor         grid  's/return a <= 0 ? 0 : (a + b - 1) \/ b;/return a <= 0 ? 0 : a \/ b;/'
plant max-scroll-one-more        grid  's/const int max_scroll = imax(0, total_rows - on_screen_rows);/const int max_scroll = imax(0, total_rows - on_screen_rows + 1);/'
plant right-stops-at-end         grid  's/g->cursor + item_offset < g->total - 1) {/g->cursor + item_offset < g->total - 2) {/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

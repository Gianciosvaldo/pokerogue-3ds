#!/bin/sh
# The species page's model: show pokedexpage_model_test can fail. Each plant changes one line of a copy of source/pokedexpage_model.c, rebuilds the test with it
# and runs it on the fixture; every copy must exit 1.
# Lines no input can tell apart are not planted: the variant taken when no preference names one (a shiny catch always sets the preference first), and the
# candy cap's species (the candy bar shows only on an unevolved species, whose starter is itself).
# Usage: tests/pokedexpage_model_plant.sh [fixture]   (from any folder; the fixture defaults to fixtures/pokedex-page.native.txt.gz)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
FIX=${1:-$HERE/fixtures/pokedex-page.native.txt.gz}
WORK=${WORK:-/tmp/pokedexpage-model-plant}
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
  make -s -C "$HERE" PPM_MODEL="$WORK/pokedexpage_model.c" PPM_EXE="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" "$FIX" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
plant normal-form-one-missing   's/static const uint16_t NORMAL_FORM\[\] = {25, 26, /static const uint16_t NORMAL_FORM[] = {25, /'
plant no-tms-one-missing        's/static const uint16_t NO_TMS\[\] = {132, 235, 789};/static const uint16_t NO_TMS[] = {132, 235};/'
plant pikachu-always-own        's/if (s->species == SP_PIKACHU) return/if (s->species == 0) return/'
plant caught-ignores-unlocks    's/return s->sys->dex\[species\].caught_attr \& full_unlocks(species); }/return s->sys->dex[species].caught_attr; }/'
plant form-caught-one-form-only 's/if (a \&\& d \&\& d->nforms <= 1) return true;/if (a \&\& d \&\& d->nforms < 1) return true;/'
plant seen-ignores-own-seen     's/return s->sys->dex\[s->species\].seen_attr || caught_of/return caught_of/'
plant prefs-first-open-own-seen 's/if (!caught_of(s, s->starter)) {/if (!seen(s)) {/'
plant prefs-shiny-unset-plain   's/if (!has_shiny || (s->prefs.shiny == PDP_UNSET \&\& has_plain)) {/if (!has_shiny) {/'
plant variant-fallback-zero     's/if (s->unlocked_variants\[i\]) high = i;/if (s->unlocked_variants[i] \&\& high < 0) high = i;/'
plant female-not-flipped        's/s->prefs.female = !s->prefs.female;/(void)0;/'
plant gender-form-not-swapped   's/s->form_index = (s->form_index + 1) % 2;/s->form_index = s->form_index;/'
plant props-female-only-pref    's/s->prefs.female == 1 || ((a \& A_FEMALE) \&\& !(a \& A_MALE)) ?/s->prefs.female == 1 ?/'
plant props-shiny-ignores-no    's/(a \& A_SHINY) \&\& s->prefs.shiny != 0)/(a \& A_SHINY))/'
plant female-forms-not-tied     's/if (o.female != PDP_UNSET)$/if (o.female == PDP_UNSET)/'
plant uncaught-keeps-asked      's/if (!a) o = s->prefs; .*/;/'
plant sprite-shiny-from-prefs   's/v->sprite_shiny = o.shiny == 1;/v->sprite_shiny = s->prefs.shiny == 1;/'
plant shiny-cycle-needs-both    's/v->can_shiny = (plain \&\& shiny) || (shiny \&\& variants > 1);/v->can_shiny = plain \&\& shiny;/'
plant gender-cycle-either       's/v->can_gender = (a \& A_MALE) \&\& (a \& A_FEMALE);/v->can_gender = (a \& A_MALE) || (a \& A_FEMALE);/'
plant form-cycle-one            's/v->can_form = offered > 1;/v->can_form = offered > 0;/'
plant gender-shown-uncaught     's/v->gender = a \&\& info \&\& info->male_percent >= 0/v->gender = info \&\& info->male_percent >= 0/'
plant category-special-none     's/if (sp == 720 \&\& s->form_index == 1) v->category_special = 2;/;/'
plant tint-seen-black           's/v->sprite_tint = fc ? PDP_SPRITE_CLEAR : fs ? PDP_SPRITE_GREY : PDP_SPRITE_BLACK;/v->sprite_tint = fc ? PDP_SPRITE_CLEAR : PDP_SPRITE_BLACK;/'
plant luck-variant-off          's/v->luck = fc \&\& (a \& A_SHINY) ? (a \& A_VARIANT_3 ? 3 : a \& A_VARIANT_2 ? 2 : 1) : 0;/v->luck = fc \&\& (a \& A_SHINY) ? (a \& A_VARIANT_3 ? 3 : 1) : 0;/'
plant growth-uncaught           's/v->growth = fc \&\& d ? d->growth_rate : -1;/v->growth = d ? d->growth_rate : -1;/'
plant manaphy-icon-tier         's/s->species == SP_MANAPHY || s->species == SP_PHIONE ? 4 :/s->species == SP_MANAPHY ? 4 :/'
plant icon-locked-grey          's/!s->unlocked_variants\[i\] ? PDP_ICON_BLACK/!s->unlocked_variants[i] ? PDP_ICON_GREY/'
plant pikachu-candy-shown       's/v->candy = s->species == SP_PIKACHU ? 0 : st->candy_count;/v->candy = st->candy_count;/'
plant evolved-keeps-hatched     's/v->hatched_icon = -1;\n      v->form_y = 36;/x/;s/v->form_y = 36;/v->form_y = 42;/'
plant types-of-form-zero        's/const pr_form\* form = form_at(s->species, f);/const pr_form* form = form_at(s->species, 0);/'
plant seen-form-line-y          's/if (!fc) v->form_y = 18;/if (!fc) v->form_y = 42;/'
plant dark-natures-not          's/(!starter_caught \&\& (i == 6 || i == 7))/(!starter_caught \&\& i == 7)/'
plant dark-ribbons-never        's/(i == 7 \&\& !sys->starters\[species\].classic_win_count)/(i == 9)/'
plant cursor-up-stops           's/(s->cursor ? s->cursor - 1 : PDP_MENU - 1)/(s->cursor ? s->cursor - 1 : 0)/'
plant shiny-next-variant-two    's/nv = (nv + 1) % 3;/nv = (nv + 2) % 3;/'
plant shiny-back-to-plain       's/\&\& nv <= props.variant) {/\&\& nv < props.variant) {/'
plant form-cycle-sound          's/success = false; \/\* setCursor.*/success = true;/'
plant form-cycle-gender-kept    's/const int female = gendered ? !props.female : props.female;/const int female = props.female;/'
plant gender-cycle-form-kept    's/if (is_form_gender(s)) nf = s->form_index == 0 ? 1 : 0;/;/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

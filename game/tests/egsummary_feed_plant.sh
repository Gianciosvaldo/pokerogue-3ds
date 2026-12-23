#!/bin/sh
# The Egg Summary's data feed: show egsummary_feed_test can fail. Each plant changes one line of a copy of source/egsummary_feed.c, rebuilds the test with it and
# runs it on the fixture; every copy must exit 1.
# Usage: tests/egsummary_feed_plant.sh [fixture]   (from any folder; the fixture defaults to fixtures/egg-summary.native.txt.gz)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
FIX=${1:-$HERE/fixtures/egg-summary.native.txt.gz}
WORK=${WORK:-/tmp/egsummary-feed-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
# plant <name> <sed expression>
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/egsummary_feed.c" "$WORK/egsummary_feed.c"
  sed -i "$EXPR" "$WORK/egsummary_feed.c"
  n=$(diff "$HERE/../source/egsummary_feed.c" "$WORK/egsummary_feed.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" ESF_FEED="$WORK/egsummary_feed.c" ESF_EXE="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" "$FIX" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
# the egg tier
plant tier-from-wrong-field        's/return gc_egg_pool\[i\].tier;/return gc_egg_pool[i].variants;/'
plant tier-unlisted-is-one         's/^  return 0;$/  return 1;/'
# the three abilities
plant ability-slot-2-hidden-falls-back 's/  return f->ability_hidden;/  return f->ability_hidden ? f->ability_hidden : f->ability1;/'
plant ability-slot-0-is-slot-1     's/if (index == 0) return f->ability1;/if (index == 0) return f->ability2;/'
plant root-ability-uses-own-form   's/const pr_form\* f = form_of(root, 0);/const pr_form* f = form_of(species, 0);/'
plant root-ability-ignores-root    's/const int root = sp \&\& sp->starter >= 0 ? sp->starter : species;/const int root = species;/'
plant ability-id-no-fallback       's/return id || !f ? id : f->ability1;/return id;/'
plant ability-id-ignores-form      '/^int esf_ability/,/^}/ s/form_of(species, form)/form_of(species, 0)/'
# the egg moves
plant egg-moves-empty-row-kept     's/if (!m->egg_moves\[0\]) return;/if (0) return;/'
plant egg-moves-wrong-species      's/if (m->species != species) continue;/if (m->species != species + 1) continue;/'
plant egg-moves-fourth-dropped     's/for (int i = 0; i < 4; i++) out\[i\] = m->egg_moves\[i\];/for (int i = 0; i < 3; i++) out[i] = m->egg_moves[i];/'
# the form text
plant form-pascal-keeps-case       's/else out\[o++\] = (c >= .A. \&\& c <= .Z.) ? (char)(c + 32) : c;/else out[o++] = c;/'
plant form-pascal-no-digit-split   's/const bool lower_upper = ((p >= .a. \&\& p <= .z.) || (p >= .0. \&\& p <= .9.)) \&\&/const bool lower_upper = (p >= '"'"'a'"'"' \&\& p <= '"'"'z'"'"') \&\&/'
plant form-pascal-no-upper-split   's/if (lower_upper || upper_upper) start = true;/if (lower_upper) start = true;/'
plant form-pascal-joins-dash       's/if (c == .-. || c == ._. || c == . .) {/if (c == '"'"'_'"'"' || c == '"'"' '"'"') {/'
plant form-camel-first-word-upper  's/const bool capital = start \&\& !(camel \&\& word == 0);/const bool capital = start;/'
plant form-species-key-skipped     's/gm_enum_camel(GM_E_SPECIES_ID, species, name, sizeof name), form_text);/gm_enum_camel(GM_E_SPECIES_ID, species + 1, name, sizeof name), form_text);/'
plant form-root-key-skipped        's/i18n->exists(i18n->ud, key) ? i18n->text(i18n->ud, key) : form_text);/form_text);/'
plant form-root-is-species         's/const int root = sp->starter >= 0 ? sp->starter : species;/const int root = species;/'
plant form-arceus-not-type         's/if (species == SPECIES_ARCEUS) {/if (species == SPECIES_ARCEUS + 1) {/'
plant form-arceus-key-pascal       's/to_words(form_text, camel, sizeof camel, true);/to_words(form_text, camel, sizeof camel, false);/'
plant form-fallback-empty          's/i18n->exists(i18n->ud, key) ? i18n->text(i18n->ud, key) : form_text);/i18n->exists(i18n->ud, key) ? i18n->text(i18n->ud, key) : "");/'
plant form-battle-forms-skipped    's/} else if (one_of(form_key, BATTLE, (int)(sizeof BATTLE \/ sizeof \*BATTLE))) {/} else if (0) {/'
plant form-battle-key-pascal       's/to_words(form_key, camel, sizeof camel, true);/to_words(form_key, camel, sizeof camel, false);/'
plant form-gmax-single-missing     's/"gigantamax-rapid", "gigantamax-single", "eternamax"}/"gigantamax-rapid", "eternamax"}/'
plant form-mega-alike-skipped      's/} else if (one_of(form_key, MEGA_ALIKE, (int)(sizeof MEGA_ALIKE \/ sizeof \*MEGA_ALIKE))) {/} else if (0) {/'
plant form-mega-alike-droopy-missing 's/"mega-curly", "mega-droopy", "mega-stretchy"}/"mega-curly", "mega-stretchy"}/'
plant form-region-zero-skipped     's/} else if (region == 0 || (species == SPECIES_ID_GALAR_DARMANITAN/} else if (region == 99 || (species == SPECIES_ID_GALAR_DARMANITAN/'
plant form-galar-darmanitan-zero   's/SPECIES_ID_GALAR_DARMANITAN \&\& form > 0)/SPECIES_ID_GALAR_DARMANITAN \&\& form >= 0)/'
plant form-galar-darmanitan-dropped 's/(species == SPECIES_ID_GALAR_DARMANITAN \&\& form > 0) || //'
plant form-paldea-tauros-dropped   's/ || species == SPECIES_ID_PALDEA_TAUROS) {/) {/'
plant form-region-divisor          's/FORM_REGION_SIZE = 2000/FORM_REGION_SIZE = 2500/'
plant form-region-names-swapped    's/"normal", "alola", "galar", "hisui", "paldea"/"normal", "alola", "hisui", "galar", "paldea"/'
plant form-custom-bloodmoon        's/pokemonForm:ursalunaBloodmoon/pokemonForm:ursalunaBloodmoons/'
plant form-custom-floette          's/pokemonForm:floetteEternalFlower/pokemonForm:floetteEternal/'
plant form-custom-greninja         's/pokemonForm:battleBondGreninja/pokemonForm:battleBond/'
plant form-custom-basculin         's/pokemonForm:basculinWhiteStriped/pokemonForm:basculinWhite/'
plant form-out-of-range-is-form-0  's/const pr_form\* f = form >= 0 \&\& form < sp->nforms ? \&pr_forms\[sp->form0 + form\] : NULL;/const pr_form* f = \&pr_forms[sp->form0 + (form >= 0 \&\& form < sp->nforms ? form : 0)];/'
# the hatch the model takes
plant hatch-gender-from-b          's/h->gender = (int)e->c;/h->gender = (int)e->b;/'
plant hatch-ability-index-zero     's/h->ability_index = e->egg_ability_index;/h->ability_index = 0;/'
plant hatch-egg-move-flag-inverted 's/h->egg_move_unlocked = e->egg_move != 0;/h->egg_move_unlocked = e->egg_move == 0;/'
plant hatch-caught-before-now      's/h->caught_before = e->egg_caught_before;/h->caught_before = sys ? sys->dex[h->species].caught_attr : 0;/'
plant hatch-nature-before-now      's/h->nature_before = e->egg_nature_before;/h->nature_before = e->egg_nature;/'
plant hatch-ivs-before-swapped     's/h->ivs_before\[i\] = e->egg_previous_ivs\[i\];/h->ivs_before[i] = e->egg_ivs[i];/'
plant hatch-candy-from-neighbour   's/h->candy = sys->starters\[h->species\].candy_count;/h->candy = sys->starters[h->species + 1].candy_count;/'
plant hatch-egg-moves-now-before   's/h->egg_moves_now = sys->starters\[h->species\].egg_moves;/h->egg_moves_now = e->egg_moves_before;/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

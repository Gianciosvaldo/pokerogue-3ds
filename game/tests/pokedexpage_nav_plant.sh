#!/bin/sh
# The species page's moves between pages and view toggles: show pokedexpage_nav_test can fail. Each plant changes one line of a copy of source/pokedexpage_model.c,
# rebuilds the test with it and runs it on the fixture; every copy must exit 1.
# Usage: tests/pokedexpage_nav_plant.sh [fixture]   (from any folder; the fixture defaults to fixtures/pokedex-nav.native.txt.gz)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
FIX=${1:-$HERE/fixtures/pokedex-nav.native.txt.gz}
WORK=${WORK:-/tmp/pokedexpage-nav-plant}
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
  make -s -C "$HERE" PPN_MODEL="$WORK/pokedexpage_model.c" PPN_EXE="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" "$FIX" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
# LEFT and RIGHT
plant list-of-one-moves          's/if (nav->order \&\& nav->n_order <= 1) {/if (nav->order \&\& nav->n_order < 1) {/'
plant list-of-one-no-error       's/    s->error = true;\n    return PDP_NAV_ERROR;/XX/;s/return PDP_NAV_ERROR;/return PDP_NAV_NOTHING;/'
plant first-page-not-kept        's/if (nav->n_back == 0) nav_remember(nav, s);/if (nav->n_back < 0) nav_remember(nav, s);/'
plant every-page-kept            's/if (nav->n_back == 0) nav_remember(nav, s);/nav_remember(nav, s);/'
plant right-no-wrap              's/const int to = right ? (at >= len - 1 ? 0 : at + 1)/const int to = right ? (at >= len - 1 ? len - 1 : at + 1)/'
plant right-wrap-early           's/const int to = right ? (at >= len - 1 ? 0 : at + 1)/const int to = right ? (at >= len - 2 ? 0 : at + 1)/'
plant left-no-wrap               's/: (at <= 0 ? len - 1 : at - 1);/: (at <= 0 ? 0 : at - 1);/'
plant left-wrap-late             's/: (at <= 0 ? len - 1 : at - 1);/: (at < 0 ? len - 1 : at - 1);/'
plant not-in-list-starts-at-zero 's/int at = -1; \/\* indexOf/int at = 0; \/\* indexOf/'
plant all-species-skip-first     's/const int len = nav->order ? nav->n_order : PR_SPECIES_COUNT;/const int len = nav->order ? nav->n_order : PR_SPECIES_COUNT - 1;/'
plant form-index-kept            's/const int form = key ? form_of_key(species, key) : 0;/const int form = s->form_index;/'
plant form-without-key-is-one    's/const int form = key ? form_of_key(species, key) : 0;/const int form = key ? form_of_key(species, key) : 1;/'
plant form-key-of-first-form     's/const char\* key = form_key_of(s->species, s->form_index);/const char* key = form_key_of(s->species, 0);/'
plant step-form-not-passed       's/prefs.form = form; \/\* the matching form \*\//prefs.form = s->saved.form;/'
plant step-forgets-preferences   '/^pdp_nav_result pdp_nav_step/,/^}/ s/  pdp_prefs prefs = s->saved;/  pdp_prefs prefs = {0, 0, 0, 0};/'
plant enter-forgets-preferences  '/^void pdp_nav_enter/,/^}/ s/  pdp_prefs prefs = s->saved;/  pdp_prefs prefs = {0, 0, 0, 0};/'
# B
plant pop-never                  's/  if (nav->n_back > 0) {/  if (nav->n_back > 1) {/'
plant pop-keeps-list             's/    nav->order = NULL; \/\* the pop passes no list \*\//    ;/'
plant pop-selects                's/return PDP_NAV_NOTHING; \/\* the pop is silent \*\//return PDP_NAV_SELECT;/'
plant stats-view-not-left-by-b   's/  if (s->stats_mode) { \/\* B leaves the stats view first \*\//  if (0) {/'
plant exit-is-silent             's/  return PDP_NAV_EXIT;/  return PDP_NAV_NOTHING;/'
# the evolution list's entries
plant enter-keeps-list           's/  if (!keep_order) {/  if (0) {/'
plant enter-drops-list           's/  if (!keep_order) {/  if (1) {/'
plant enter-form-not-passed      's/prefs.form = form; \/\* the entry.s form \*\//prefs.form = s->saved.form;/'
plant enter-not-remembered       's/  nav_remember(nav, s); \/\* always \*\//  ;/'
# what the handler keeps from page to page
plant carry-stats-lost           's/    s->stats_mode = carry->stats_mode;/    ;/'
plant carry-back-lost            's/    s->back_sprite = carry->back_sprite;/    ;/'
plant carry-seen-lost            's/  c->prev_seen = s->sys->dex\[s->species\].seen_attr != 0;/  c->prev_seen = false;/'
plant carry-seen-of-new-page     's/    s->prev_seen = carry->prev_seen;/    s->prev_seen = true;/'
plant carry-variants-lost        's/    memcpy(s->unlocked_variants, carry->unlocked_variants, sizeof s->unlocked_variants);/    ;/'
plant prefs-seen-ignores-prev    's/  if (!s->prev_seen \&\& !caught_of(s, s->starter)) {/  if (!caught_of(s, s->starter)) {/'
# the stats view
plant stats-needs-nothing        's/      if (!pdp_can_stats(s)) { \/\* isStarterCaught \*\//      if (0) {/'
plant stats-needs-the-species    's/^bool pdp_can_stats(const pdp_state\* s) { return caught_of(s, s->starter) != 0; }/bool pdp_can_stats(const pdp_state* s) { return caught_of(s, s->species) != 0; }/'
plant stats-never                's/^bool pdp_can_stats(const pdp_state\* s) { return caught_of(s, s->starter) != 0; }/bool pdp_can_stats(const pdp_state* s) { (void)s; return false; }/'
plant stats-refused-silently     's/        s->error = true;\(.*\)$/        s->error = false;\1/;t;b'
plant stats-ivs-of-species       's/memcpy(s->v.chart_ivs, s->sys->dex\[page_starter(s)\].ivs,/memcpy(s->v.chart_ivs, s->sys->dex[s->species].ivs,/'
plant stats-ivs-of-own-starter   's/memcpy(s->v.chart_ivs, s->sys->dex\[page_starter(s)\].ivs,/memcpy(s->v.chart_ivs, s->sys->dex[s->starter].ivs,/'
plant stats-uncaught-shown       's/    if (caught_of(s, s->species)) { \/\* isCaught() \*\//    if (1) {/'
plant stats-off-keeps-chart      's/  s->v.chart_shown = false;$/  ;/'
plant stats-off-keeps-ivs        's/  s->v.chart_set = false;$/  ;/'
plant stats-on-keeps-sprite      's/    s->v.sprite_shown = false;/    ;/'
plant sprite-hidden-never        's/  s->v.sprite_shown = !s->stats_mode;/  s->v.sprite_shown = true;/'
plant stats-not-toggled          's/      toggle_stats(s, !s->stats_mode);/      toggle_stats(s, s->stats_mode);/'
# the back sprite
plant back-not-toggled           's/      s->back_sprite = !s->back_sprite;/      ;/'
plant back-no-cry                's/      set_details(s, (pdp_prefs){PDP_UNSET, PDP_UNSET, PDP_UNSET, PDP_UNSET}); \/\* setSpeciesDetails(species, {}, true) \*\//      ;/'
# the cry
plant cry-uncaught-form          's/  if (fc \&\& s->n_cries < 4) {/  if (fs \&\& s->n_cries < 4) {/'
plant cry-never-formless         's/  if (fc \&\& s->n_cries < 4) {/  if (fc \&\& s->n_cries < 0) {/'
plant cry-form-zero              's/      s->cries\[s->n_cries\].form = nf == 0 ? 0 : o.form;/      s->cries[s->n_cries].form = 0;/'
plant cry-form-of-page           's/      s->cries\[s->n_cries\].form = nf == 0 ? 0 : o.form;/      s->cries[s->n_cries].form = nf == 0 ? 0 : s->form_index;/'
plant cry-species-of-starter     's/      s->cries\[s->n_cries\].species = s->species;/      s->cries[s->n_cries].species = s->starter;/'
plant cries-not-counted          's/      s->n_cries++;/      ;/'
plant cries-kept-between-presses '/^bool pdp_input(/,/^}/s/^  s->n_cries = 0;$/  ;/'
plant step-keeps-cries           '/^pdp_nav_result pdp_nav_step(/,/^}/s/^  s->n_cries = 0;$/  ;/'
plant cancel-keeps-cries         '/^pdp_nav_result pdp_nav_cancel(/,/^}/s/^  s->n_cries = 0;$/  ;/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

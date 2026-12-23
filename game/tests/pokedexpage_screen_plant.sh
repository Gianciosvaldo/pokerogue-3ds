#!/bin/sh
# The species page screen: show pokedexpage_screen_test can fail. Each plant changes one line of a copy of source/pokedexpage_screen.c, rebuilds the test
# with it and runs it; every copy must exit non-zero.
# Usage: tests/pokedexpage_screen_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/pokedexpage-screen-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
# plant <name> <sed expression>
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/pokedexpage_screen.c" "$WORK/pokedexpage_screen.c"
  sed -i "$EXPR" "$WORK/pokedexpage_screen.c"
  n=$(diff "$HERE/../source/pokedexpage_screen.c" "$WORK/pokedexpage_screen.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  rm -f "$WORK/t"
  make -s -C "$HERE" PPS_SCREEN="$WORK/pokedexpage_screen.c" PPS_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; (cd "$HERE" && timeout 60 "$WORK/t" >"$WORK/out.txt" 2>&1) || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
}
# the words
plant number-never-gold          's/v->number_gold ? TS_SUMMARY_DEX_NUM_GOLD : TS_SUMMARY_DEX_NUM/TS_SUMMARY_DEX_NUM/'
plant number-unpadded            's/snprintf(dex, sizeof dex, "%04d", v->dex_number);/snprintf(dex, sizeof dex, "%d", v->dex_number);/'
plant name-of-the-unseen         's/const char\* name = v->name_shown ? i18n_species_name(S.P.species) : "???";/const char* name = i18n_species_name(S.P.species);/'
plant category-of-the-uncaught   's/if (v->category_shown) {/if (1) {/'
plant category-special-ignored   's/category_text(v->category_special)/category_text(0)/'
plant mega-category-mixed-up     's/sp == 160 ? "Feraligatr"/sp == 161 ? "Feraligatr"/'
plant hoopa-category             's/pokemonCategory:hoopaUnboundCategory/pokemonCategory:hoopaCategory/'
plant calyrex-category           's/case 3: /case 33: /'
plant palafin-category           's/pokemonCategory:palafinHeroCategory/pokemonCategory:palafinCategory/'
plant gimmighoul-category        's/case 5: /case 55: /'
plant gender-swapped             's/v->gender == 1 ? "\\xE2\\x99\\x80" : "\\xE2\\x99\\x82"/v->gender == 1 ? "\\xE2\\x99\\x82" : "\\xE2\\x99\\x80"/'
plant gender-colour              's/g.color = v->gender == 1 ? RR_RGBA(0xf8, 0x98, 0x90, 255) : RR_RGBA(0x40, 0xc8, 0xf8, 255);/g.color = RR_RGBA(0x40, 0xc8, 0xf8, 255);/'
plant genderless-shown           's/if (v->gender >= 0) {/if (v->gender >= -1) {/'
plant second-type-dropped        's/if (two) pxa_type(v->type2/if (0) pxa_type(v->type2/'
plant one-type-not-centred       's/SPR_X - (two ? 36 : 16)/SPR_X - 36/'
plant form-blank-written         's/if (v->form_shown \&\& !v->form_blank) {/if (v->form_shown) {/'
plant form-of-form-zero          's/esf_form_text(S.P.species, v->form_text_of, /esf_form_text(S.P.species, 0, /'
plant growth-off-by-one          's/raw_or(GROWTH_KEYS\[v->growth\], "")/raw_or(GROWTH_KEYS[(v->growth + 1) % 6], "")/'
plant growth-always              's/if (v->growth >= 0 \&\& v->growth < 6) {/if (v->growth < 6) {/'
plant luck-zero-shown            's/if (v->luck > 0) {/if (v->luck >= 0) {/'
plant luck-tint                  's/o.color = rgb(VARIANT_TINT\[v->luck - 1\]);/o.color = rgb(VARIANT_TINT[0]);/'
plant uncaught-never-said        's/if (v->uncaught) text_draw(/if (0) text_draw(/'
plant caught-count-hatched       's/snprintf(t, sizeof t, "%d", v->caught_count);/snprintf(t, sizeof t, "%d", v->hatched_count);/'
plant hatched-count-caught       's/snprintf(t, sizeof t, "%d", v->hatched_count);/snprintf(t, sizeof t, "%d", v->caught_count);/'
plant egg-icon-always            's/if (v->hatched_icon >= 0) {/if (v->hatched_icon >= -1) {/'
plant egg-icon-manaphy           's/if (v->hatched_icon == 4)/if (v->hatched_icon == 5)/'
# candy
plant candy-colour-of-species    's/starter_colors(S.P.starter_id, \&candy, \&overlay);/starter_colors(S.P.species, \&candy, \&overlay);/'
plant candy-overlay-colour       's/o.tint = rgb(overlay);/o.tint = rgb(candy);/'
plant candy-not-darkened         's/if (f \&\& v->candy_crop > 0) {/if (0) {/'
plant candy-crop-inverted        's/(int)(v->candy_crop \* (float)f->src_h \/ 16.0f)/(int)((16.0f - v->candy_crop) * (float)f->src_h \/ 16.0f)/'
plant candy-hidden-zero          's/if (v->candy >= 0) draw_candy(/if (v->candy > 0) draw_candy(/'
# the stars
plant hidden-star-drawn          's/if (v->icons\[i\] == PDP_ICON_HIDDEN) continue;/;/'
plant black-star-grey            's/if (v->icons\[i\] == PDP_ICON_BLACK) o.tint = RR_RGBA(0, 0, 0, 255);/if (v->icons[i] == PDP_ICON_BLACK) o.tint = RR_RGBA(0x80, 0x80, 0x80, 255);/'
plant star-colour-first          's/else o.tint = rgb(VARIANT_TINT\[i\]);/else o.tint = rgb(VARIANT_TINT[0]);/'
# the sprite
plant sprite-at-once             's/if (S.spr_wait < SPR_DELAY_MS) return;/;/'
plant sprite-every-frame         's/^  if (S.spr_tried) return;/;/'
plant sprite-form-ignored        's/form != S.spr_form || female != S.spr_female/female != S.spr_female/'
plant sprite-shiny-ignored       's/|| shiny != S.spr_shiny ||/||/'
plant sprite-never-shiny         's/S.spr_ok = ppa_sprite_load(S.P.species, form, female, shiny, variant);/S.spr_ok = ppa_sprite_load(S.P.species, form, female, false, variant);/'
plant sprite-tint-lost           's/ppa_sprite_draw(SPR_X, SPR_Y, (uint32_t)(ui_now() - S.spr_t0), SPR_MAX_H, tint)/ppa_sprite_draw(SPR_X, SPR_Y, (uint32_t)(ui_now() - S.spr_t0), SPR_MAX_H, RR_RGBA(255, 255, 255, 255))/'
plant grey-is-black              's/v->sprite_tint == PDP_SPRITE_GREY ? RR_RGBA(0x80, 0x80, 0x80, 255)/v->sprite_tint == PDP_SPRITE_GREY ? RR_RGBA(0, 0, 0, 255)/'
plant sprite-not-freed           's/^  ppa_sprite_free();$/  ;/'
plant no-icon-stand-in           's/pxa_icon(S.P.species, SPR_X - 32, SPR_Y - 32, 2.0f, tint);/;/'
# the menu
plant menu-never-dim             's/S.P.v.menu_dark\[i\] ? TS_SHADOW_TEXT : TS_WINDOW/TS_WINDOW/'
plant menu-one-short             's/for (int i = 0; i < PDP_MENU; i++)$/for (int i = 0; i < PDP_MENU - 1; i++)/'
plant cursor-stuck               's/ui_cursor(MENU_X + 14, (float)ROW_Y(S.P.v.menu_cursor) + ROW_H \/ 2);/ui_cursor(MENU_X + 14, (float)ROW_Y(0) + ROW_H \/ 2);/'
plant up-goes-down               '/^static bool pp_input/,/case BTN_CYCLE_SHINY/s/press(b == BTN_UP ? PDP_UP : PDP_DOWN);/press(PDP_DOWN);/'
plant shiny-button-dead          's/case BTN_CYCLE_SHINY: press(PDP_CYCLE_SHINY); return true;/case BTN_CYCLE_SHINY: return true;/'
plant form-button-gender         's/case BTN_CYCLE_FORM: press(PDP_CYCLE_FORM); return true;/case BTN_CYCLE_FORM: press(PDP_CYCLE_GENDER); return true;/'
plant gender-button-dead         's/case BTN_CYCLE_GENDER: press(PDP_CYCLE_GENDER); return true;/case BTN_CYCLE_GENDER: return true;/'
plant sound-always               's/if (pdp_input(\&S.P, b)) ui_play_select();/pdp_input(\&S.P, b), ui_play_select();/'
plant a-silent                   's/^  if (S.panel == PANEL_NONE) ui_play_error();$/  if (S.panel == PANEL_NONE) (void)0;/'
plant a-line-on-dim-too          's/} else if (!S.P.v.menu_dark\[at\]) {/} else {/'
plant a-line-stays-on-move       '/case BTN_DOWN:/{n;s/S.note = NOTE_NONE;/;/}'
# the panels
plant stats-panel-never          's/if (pdp_base_stats(\&S.P, S.stats, \&S.total)) S.panel = PANEL_STATS;/(void)pdp_base_stats(\&S.P, S.stats, \&S.total);/'
plant abilities-are-natures      's/const int n = at == OPT_ABILITIES     ? pdp_abilities(\&S.P, S.entries)/const int n = at == OPT_ABILITIES     ? pdp_natures(\&S.P, S.entries)/'
plant natures-entry-off          's/#define OPT_NATURES 6/#define OPT_NATURES 7/'
plant panel-buttons-reach-card   's/if (S.panel != PANEL_NONE) return panel_input(s, b);/if (S.panel != PANEL_NONE \&\& b != BTN_CYCLE_SHINY) return panel_input(s, b);/'
plant stats-up-does-not-move     '/S.panel = PANEL_NONE; \/\* Up \/ Down close/{n;s/press(b == BTN_UP ? PDP_UP : PDP_DOWN);/;/}'
plant stats-b-sounds             's/return true; \/\* upstream makes no sound here \*\//ui_play_select(); return true;/'
plant list-up-goes-down          's/pdp_list_move(\&S.list, b == BTN_DOWN);/pdp_list_move(\&S.list, true);/'
plant list-a-always-closes       's/} else if (e->kind == PDE_CANCEL || S.list.scrolls) \/\*.*\*\//} else if (1)/'
plant list-b-dead                's/case BTN_CANCEL: close_panel(); return true;/case BTN_CANCEL: return true;/'
plant close-silent               '/^static void close_panel/,/^}/s/ui_play_select();/;/'
plant stat-name-shifted          's/snprintf(t, sizeof t, "%s: %d", raw_or(STAT_KEYS\[i\], ""), S.stats\[i\]);/snprintf(t, sizeof t, "%s: %d", raw_or(STAT_KEYS[(i + 1) % 6], ""), S.stats[i]);/'
plant bar-width                  's/rr_rect(BAR_X, y + 7, (float)S.stats\[i\] \* BAR_PX, 5,/rr_rect(BAR_X, y + 7, (float)S.stats[i], 5,/'
plant total-missing              's/text_draw(TS_MONEY_WINDOW, MENU_X + 14, (float)LIST_ROW_Y(6) + 6, t, NULL);/;/'
plant unlit-ability-lit          '/case PDE_ABILITY:/,/break;/s/st = e->lit ? TS_SETTINGS_VALUE : TS_SHADOW_TEXT;/st = TS_SETTINGS_VALUE;/'
plant hidden-header-text         's/raw_or("pokedexUiHandler:hidden", "Hidden:")/raw_or("pokedexUiHandler:passive", "Hidden:")/'
plant passive-header-style       '/case PDE_PASSIVE_HEADER:/,/break;/s/st = TS_MONEY_WINDOW;/st = TS_WINDOW;/'
plant nature-raised-lowered      's/snprintf(raised, sizeof raised, "%s", raw_or(STAT_KEYS\[up + 1\], ""));/snprintf(raised, sizeof raised, "%s", raw_or(STAT_KEYS[down + 1], ""));/'
plant neutral-nature-bare        's/if (up < 0) snprintf(out, n, "%s (-)", raw_or(key, name));/if (up < 0) snprintf(out, n, "%s", raw_or(key, name));/'
plant list-scroll-not-drawn      's/const pdp_entry\* e = \&S.entries\[S.list.scroll + row\];/const pdp_entry* e = \&S.entries[row];/'
plant description-missing        's/text_draw(TS_TOOLTIP_CONTENT, 8, DESC_Y, raw_or(key, ""), \&o);/;/'
plant description-of-row-one     's/if (row == S.list.cursor \&\& e->kind == PDE_ABILITY) {/if (row == 0 \&\& e->kind == PDE_ABILITY) {/'
plant list-cursor-stuck          's/ui_cursor(left + 14, (float)LIST_ROW_Y(S.list.cursor) + ROW_H \/ 2);/ui_cursor(left + 14, (float)LIST_ROW_Y(0) + ROW_H \/ 2);/'
plant header-tap-taken           's/if (S.list.header\[S.list.scroll + row\]) return false;/;/'
plant second-tap-not-a           's/if (row == S.list.cursor) return panel_input(s, BTN_ACTION);/if (row == S.list.cursor) return false;/'
plant card-hints-in-panel        's/const bool card = S.panel == PANEL_NONE; \/\* a panel has only B \*\//const bool card = true;/'
# the move lists
plant level-list-is-egg-list     's/: at == OPT_LEVEL_MOVES ? pdp_level_moves(\&S.P, S.entries)/: at == OPT_LEVEL_MOVES ? pdp_egg_moves(\&S.P, S.entries)/'
plant egg-entry-not-opened       's/ || at == OPT_EGG_MOVES || / || /'
plant no-egg-line-wrong          's/S.note = NOTE_NO_EGG_MOVES;/S.note = NOTE_NOT_YET;/'
plant no-egg-sound               's/ui_play_select(); \/\* upstream means to answer with its line \*\//ui_play_error();/'
plant level-number-left          '/^static void draw_list/,/^}/s/r.origin_x = 1.0f;/r.origin_x = 0.0f;/'
plant level-number-always        's/if (e->level > 0) {$/if (e->level > -2) {/'
plant egg-unlit-is-lit           's/if (S.list_from == OPT_EGG_MOVES) st = e->lit ? TS_SETTINGS_VALUE : TS_SHADOW_TEXT;/if (S.list_from == OPT_EGG_MOVES) st = TS_SETTINGS_VALUE;/'
plant egg-headers-swapped        's/raw_or(e->kind == PDE_COMMON_HEADER ? "pokedexUiHandler:common" : "pokedexUiHandler:rare", "")/raw_or(e->kind == PDE_RARE_HEADER ? "pokedexUiHandler:common" : "pokedexUiHandler:rare", "")/'
plant egg-header-style           '/case PDE_RARE_HEADER:/,/break;/s/st = TS_MONEY_WINDOW;/st = TS_WINDOW;/'
plant icon-on-every-row          's/if (e->source > 1) { \/\*.*$/if (e->source >= 0) {/'
plant icon-never                 's/if (e->source > 1) { \/\*.*$/if (e->source > 99) {/'
plant note-line-missing          's/level_note(e, line, sizeof line);/line[0] = 0;/'
plant note-of-row-zero           's/if (row == S.list.cursor \&\& (S.list_from == OPT_LEVEL_MOVES/if (row == 0 \&\& (S.list_from == OPT_LEVEL_MOVES/'
plant note-cancel-wrong          's/raw_or("pokedexUiHandler:showLevelMoves", "")/raw_or("pokedexUiHandler:byLevelUpMove", "")/'
plant note-level-lost            '/^static void level_note/,/^}/s/snprintf(level, sizeof level, "%d", e->level);/snprintf(level, sizeof level, "0");/'
plant box-never                  's/if (move) draw_move_box(move);/if (move \&\& !move) draw_move_box(move);/'
plant box-of-the-first-row       '/^static const pr_move\* cursor_move/,/^}/s/S.entries\[S.list.scroll + S.list.cursor\]/S.entries[S.list.scroll]/'
plant box-figures-swapped        's/const int value\[3\] = {m->pp, m->power, m->accuracy};/const int value[3] = {m->pp, m->accuracy, m->power};/'
plant box-no-dashes              's/if (value\[i\] >= 0) snprintf/if (value[i] > -100) snprintf/'
plant box-type-wrong             's/gm_enum_lower(GM_E_POKEMON_TYPE, m->type, /gm_enum_lower(GM_E_POKEMON_TYPE, m->category, /'
plant box-category-wrong         's/gm_enum_lower(GM_E_MOVE_CATEGORY, m->category, /gm_enum_lower(GM_E_MOVE_CATEGORY, 0, /'
plant box-effect-missing         's/text_draw(TS_WINDOW, BOX_X + 12, 100, i18n_t(t, sizeof t, key, NULL), \&o);/;/'
plant box-effect-of-another      's/gm_enum_camel(GM_E_MOVE_ID, m->id, name, sizeof name)/gm_enum_camel(GM_E_MOVE_ID, m->id + 1, name, sizeof name)/'
# the TM list
plant tm-entry-not-opened        's/ || at == OPT_TM_MOVES) {/) {/'
plant tm-list-is-egg-list        's/: pdp_tm_moves(\&S.P, i18n_move_name, S.entries);/: pdp_egg_moves(\&S.P, S.entries);/'
plant no-tm-line-wrong           's/S.note = NOTE_NO_TMS;/S.note = NOTE_NOT_YET;/'
plant tm-icon-missing            's/img_draw_opts("images\/items", frame, x, (float)LIST_ROW_Y(row) + 2, \&o);/;/'
plant tm-icon-of-category        's/gm_enum_lower(GM_E_POKEMON_TYPE, pr_moves\[e->id\].type, /gm_enum_lower(GM_E_POKEMON_TYPE, pr_moves[e->id].category, /'
plant tm-name-over-icon          's/x += 20;$/;/'
plant tm-line-missing            's/if (S.list_from == OPT_TM_MOVES) tm_note(e->id, line, sizeof line);/if (S.list_from == OPT_TM_MOVES) line[0] = 0;/'
plant tm-number-unpadded         's/snprintf(num, sizeof num, "%03d", number);/snprintf(num, sizeof num, "%d", number);/'
plant tm-tier-next               's/raw_or(TIER\[tier\], NAME\[tier\])/raw_or(TIER[(tier + 1) % 6], NAME[tier])/'
# the hints and taps
plant every-hint-always          's/const bool on\[H_COUNT\] = {true, card \&\& S.P.v.can_shiny, card \&\& S.P.v.can_form, card \&\& S.P.v.can_gender};/const bool on[H_COUNT] = {true, card, card, card};/'
plant form-hint-from-shiny       's/card \&\& S.P.v.can_form, card/card \&\& S.P.v.can_shiny, card/'
plant hint-tap-wrong-button      's/return pp_input(s, B\[id\[h\]\]);/return pp_input(s, B[h]);/'
plant hint-past-the-end          's/if (h < 0) return false;/if (h < 0) return pp_input(s, BTN_CANCEL);/'
plant row-tap-off-by-one         's/const int row = (int)((y - (float)ROW_Y(0)) \/ ROW_H);/const int row = (int)((y - (float)ROW_Y(0) + 6) \/ ROW_H);/'
plant row-tap-same-row-sounds    's/if (row == S.P.v.menu_cursor) return false;/;/'
plant rows-wider                 '/ROW_Y(PDP_MENU)/s/x >= MENU_X + MENU_W ||/x >= MENU_X + MENU_W + 8 ||/'
plant list-rows-wider            '/LIST_ROW_Y(S.list.rows)/s/: MENU_X + MENU_W) ||/: MENU_X + MENU_W + 8) ||/'
# leaving
plant leave-repeats              's/^      S.left = true;/      S.left = false;/'
plant leave-silent               '/case BTN_CANCEL:/{n;s/ui_play_select();/;/}'
plant no-push                    's/^  ui_push(\&g_screen);/  ;/'
plant no-fade                    's/"pokedex-page", UI_FADE,/"pokedex-page", 0,/'
plant given-prefs-lost           's/pdp_open(\&S.P, a->sys, a->species, a->prefs);/pdp_open(\&S.P, a->sys, a->species, NULL);/'
# the biome and evolution lists, and the pages the evolution list opens
plant biomes-entry-not-opened     's/} else if (at == OPT_BIOMES || at == OPT_EVOLUTIONS) {/} else if (at == OPT_EVOLUTIONS) {/'
plant lists-swapped               's/const int n = at == OPT_BIOMES ? pdp_biomes(\&S.P, S.entries) : pdp_evolutions(\&S.P, S.entries);/const int n = at == OPT_BIOMES ? pdp_evolutions(\&S.P, S.entries) : pdp_biomes(\&S.P, S.entries);/'
plant nowhere-lines-swapped       's/S.note = at == OPT_BIOMES ? NOTE_NO_BIOMES : NOTE_NO_EVOLUTIONS;/S.note = at == OPT_BIOMES ? NOTE_NO_EVOLUTIONS : NOTE_NO_BIOMES;/'
plant opened-page-not-remembered  's/S.back\[S.n_back++\].prefs = S.P.saved;/S.back[S.n_back].prefs = S.P.saved;/'
plant opened-form-lost            's/^  prefs.form = e->source;/  ;/'
plant opening-silent              '/^static void open_species/,/^}/s/ui_play_select();/;/'
plant back-leaves                 's/if (S.n_back) { \/\* back to the page/if (0) { \/* back to the page/'
plant back-with-these-prefs       's/show_page(S.back\[S.n_back\].species, \&S.back\[S.n_back\].prefs);/show_page(S.back[S.n_back].species, \&S.P.saved);/'
plant sprite-kept-across-species  's/  S.spr_tried = false; \/\* another species.*/  ;/'
plant history-stops-when-full     's/if (S.n_back == PAGES_BACK) memmove.*/if (S.n_back == PAGES_BACK) return;/'
plant wide-lists-narrow           's/const float left = wide ? WIDE_X : MENU_X, width = wide ? WIDE_W : MENU_W;/const float left = MENU_X, width = MENU_W;/'
plant long-rows-never-shrink      's/if (w > room) o.font_px = (int)(FONT_PX \* room \/ w);/(void)w, (void)room;/'
plant evolution-rows-all-lit      's/        if (!e->lit) st = TS_SHADOW_TEXT;/        ;/'
plant list-headers-plain          '/case PDE_FORMS_HEADER:$/,/break;/s/st = TS_MONEY_WINDOW;/;/'
plant form-condition-missing      's/e->kind == PDE_PREVO || e->kind == PDE_EVO || e->kind == PDE_FORM)) {$/e->kind == PDE_PREVO || e->kind == PDE_EVO)) {/'
plant form-text-of-an-evolution   's/if (e->kind == PDE_FORM) pdt_form_text/if (0) pdt_form_text/'
plant scrolling-cursor-always     's/if (!S.list.scrolls || S.entries\[S.list.scroll + S.list.cursor\].kind == PDE_CANCEL) ui_cursor/ui_cursor/'
plant scrolling-a-refused         's/} else if (e->kind == PDE_CANCEL || S.list.scrolls) \/\*.*\*\//} else if (e->kind == PDE_CANCEL)/'
plant wide-taps-narrow            's/if (x < (wide ? WIDE_X : MENU_X) || x >= (wide ? WIDE_X + WIDE_W : MENU_X + MENU_W) ||/if (x < MENU_X || x >= MENU_X + MENU_W ||/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]

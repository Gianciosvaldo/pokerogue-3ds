#!/bin/sh
# The type icons on the battle info boxes and Settings' Type Icons switch: show type_icons_test can fail. Each plant changes one line of a copy of
# source/battle_view.c, rebuilds the test over it and runs it; every copy must fail (a non-zero exit).
# Usage: tests/type_icons_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/type-icons-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/battle_view.c" "$WORK/battle_view.c"
  sed -i "$EXPR" "$WORK/battle_view.c"
  n=$(diff "$HERE/../source/battle_view.c" "$WORK/battle_view.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" TI_SRC="$WORK/battle_view.c" TI_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-120)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
plant old-place                  's|"images/ui/text_images/%s/battle_ui/pbinfo_%s_type%s", i18n_language(), who, variant|"images/ui/%.0spbinfo_%s_type%s", i18n_language(), who, variant|'
plant language-ignored           's/i18n_language(), who, variant);/"en", who, variant);/'
plant no-english-fallback        's/  if (!img_frame(atlas, frame)) snprintf.*/  ;/'
plant fallback-always            's/  if (!img_frame(atlas, frame)) snprintf/  if (1) snprintf/'
plant fallback-loses-variant     's/battle_ui\/pbinfo_%s_type%s", who, variant);/battle_ui\/pbinfo_%s_type%s", who, "");/'
plant switch-ignored             's/  if (g_type_icons \&\& !g_type_icons()) return;/  ;/'
plant switch-inverted            's/  if (g_type_icons \&\& !g_type_icons()) return;/  if (g_type_icons \&\& g_type_icons()) return;/'
plant switch-none-crashes        's/  if (g_type_icons \&\& !g_type_icons()) return;/  if (!g_type_icons()) return;/'
plant setter-ignored             's/^void bv_set_type_icons(bool (\*shown)(void)) { g_type_icons = shown; }/void bv_set_type_icons(bool (*shown)(void)) { (void)shown; }/'
plant who-swapped                's/  const char\* who = player ? "player" : "enemy";/  const char* who = player ? "enemy" : "player";/'
plant second-never               's/  if (m->n_types > 1) draw_type_icon(who, "2", m->types\[1\], bx + x1, by + y2);/  ;/'
plant second-is-first            's/draw_type_icon(who, "2", m->types\[1\], bx + x1, by + y2);/draw_type_icon(who, "2", m->types[0], bx + x1, by + y2);/'
plant second-at-first-place      's/draw_type_icon(who, "2", m->types\[1\], bx + x1, by + y2);/draw_type_icon(who, "2", m->types[1], bx + x1, by + y1);/'
plant second-in-plain-atlas      's/draw_type_icon(who, "2", m->types\[1\]/draw_type_icon(who, "", m->types[1]/'
plant third-never                's/  if (m->n_types > 2) draw_type_icon.*/  ;/'
plant third-at-two               's/  if (m->n_types > 2) draw_type_icon/  if (m->n_types > 1) draw_type_icon/'
plant third-is-second            's/draw_type_icon(who, "", m->types\[2\], bx + x3, by + y3);/draw_type_icon(who, "", m->types[1], bx + x3, by + y3);/'
plant third-in-type1-atlas       's/draw_type_icon(who, "", m->types\[2\], bx + x3, by + y3);/draw_type_icon(who, "1", m->types[2], bx + x3, by + y3);/'
plant third-player-x             's/  float x3 = player ? -154 : 0,/  float x3 = player ? -139 : 0,/'
plant third-foe-x                's/  float x3 = player ? -154 : 0,/  float x3 = player ? -154 : -15,/'
plant third-y                    's/y3 = player ? -17 : -15.5f;/y3 = player ? -17 : -2.5f;/'
plant foe-x                      's/  float x1 = player ? -139 : -15,/  float x1 = player ? -139 : -14,/'
plant player-x                   's/  float x1 = player ? -139 : -15,/  float x1 = player ? -138 : -15,/'
plant foe-y1                     's/y1 = player ? -17 : -15.5f,/y1 = player ? -17 : -15,/'
plant player-y1                  's/y1 = player ? -17 : -15.5f,/y1 = player ? -16 : -15.5f,/'
plant foe-y2                     's/y2 = player ? -1 : -2.5f;/y2 = player ? -1 : -2;/'
plant player-y2                  's/y2 = player ? -1 : -2.5f;/y2 = player ? 0 : -2.5f;/'
plant mini-ignored               's/  if (player \&\& mini) {.*/  ;/'
plant mini-x                     's/  if (player \&\& mini) { x1 += 4;/  if (player \&\& mini) { x1 += 3;/'
plant mini-third-stays           's/y2 -= 8; x3 += 4; y3 -= 8; }/y2 -= 8; y3 -= 8; }/'
plant mini-third-y-stays         's/y2 -= 8; x3 += 4; y3 -= 8; }/y2 -= 8; x3 += 4; }/'
plant mini-second-y-stays        's/y1 -= 8; y2 -= 8; x3 += 4;/y1 -= 8; x3 += 4;/'
plant first-plain-for-two        's/m->n_types > 1 ? "1" : "", m->n_types > 0/"", m->n_types > 0/'
plant first-wide-for-one         's/m->n_types > 1 ? "1" : "", m->n_types > 0/"1", m->n_types > 0/'
plant first-is-second            's/m->n_types > 0 ? m->types\[0\] : -1,/m->n_types > 1 ? m->types[1] : m->types[0],/'
plant no-type-is-normal          's/m->n_types > 0 ? m->types\[0\] : -1,/m->types[0],/'
plant no-type-draws-nothing      's/  draw_type_icon(who, m->n_types > 1 ? "1" : "", m->n_types > 0 ? m->types\[0\] : -1, bx + x1, by + y1);/  if (m->n_types > 0) draw_type_icon(who, m->n_types > 1 ? "1" : "", m->types[0], bx + x1, by + y1);/'
plant frame-name-shifted         's/  gm_enum_lower(GM_E_POKEMON_TYPE, type, frame, sizeof frame);/  gm_enum_lower(GM_E_POKEMON_TYPE, type + 1, frame, sizeof frame);/'
plant origin-centred             's/  img_draw(atlas, frame, x, y, 0, 0);/  img_draw(atlas, frame, x, y, 0.5f, 0);/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

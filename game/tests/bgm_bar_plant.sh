#!/bin/sh
# The "Music: <track>" bar: show bgm_bar_test can fail. Each plant changes one line of a copy of source/bgm_bar.c, rebuilds the test with it and runs it;
# every copy must fail (a non-zero exit: the test's own, or the sanitizers').
# Usage: tests/bgm_bar_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/bgm-bar-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
cd "$HERE"
F=bgm_bar.c
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/$F" "$WORK/$F"
  sed -i "$EXPR" "$WORK/$F"
  n=$(diff "$HERE/../source/$F" "$WORK/$F" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" BGMBAR_SRC="$WORK/$F" BGMBAR_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
# the numbers
plant slide-ms                 's/^#define SLIDE_MS 500.0f/#define SLIDE_MS 400.0f/'
plant art-w                    's/^#define ART_W 118.0f/#define ART_W 120.0f/'
plant art-h                    's/^#define ART_H 31.0f/#define ART_H 30.0f/'
plant border-left              's/^#define B_LEFT 0.0f/#define B_LEFT 1.0f/'
plant border-right             's/^#define B_RIGHT 0.0f/#define B_RIGHT 1.0f/'
plant border-top               's/^#define B_TOP 10.0f/#define B_TOP 9.0f/'
plant border-bottom            's/^#define B_BOTTOM 10.0f/#define B_BOTTOM 11.0f/'
plant max-w                    's/^#define MAX_W 230.0f/#define MAX_W 231.0f/'
plant max-h                    's/^#define MAX_H 100.0f/#define MAX_H 99.0f/'
plant pad-w                    's/^#define PAD_W 23.0f/#define PAD_W 22.0f/'
plant pad-h                    's/^#define PAD_H 20.0f/#define PAD_H 21.0f/'
plant wrap-w                   's/^#define WRAP_W (920.0f \/ 6.0f)/#define WRAP_W (900.0f \/ 6.0f)/'
plant text-inset               's/^#define TEXT_INSET 10.0f/#define TEXT_INSET 9.0f/'
plant shown-x                  's/^#define SHOWN_X (-5.0f - 40.0f)/#define SHOWN_X (-5.0f)/'
plant shown-y                  's/^#define SHOWN_Y (-5.0f)/#define SHOWN_Y (0.0f)/'
plant font                     's/^#define FONT TS_BGM_BAR/#define FONT TS_BATTLE_INFO/'
# the measuring
plant measure-width-of-text    's/  B.w = (float)mui_text_width(FONT, B.wrapped) + PAD_W;/  B.w = (float)mui_text_width(FONT, text) + PAD_W;/'
plant measure-height-of-text   's/  B.h = mui_text_height(FONT, B.wrapped) + PAD_H;/  B.h = mui_text_height(FONT, text) + PAD_H;/'
plant measure-no-w-cap         's/  if (B.w > MAX_W) B.w = MAX_W;/  ;/'
plant measure-no-h-cap         's/  if (B.h > MAX_H) B.h = MAX_H;/  ;/'
plant measure-w-cap-one        's/  if (B.w > MAX_W) B.w = MAX_W;/  if (B.w >= MAX_W) B.w = MAX_W - 1;/'
plant measure-wrap-text        's/  mui_wrap(FONT, text, WRAP_W, B.wrapped, sizeof B.wrapped);/  snprintf(B.wrapped, sizeof B.wrapped, "%s", text);/'
plant measure-wrap-style       's/  mui_wrap(FONT, text, WRAP_W, B.wrapped, sizeof B.wrapped);/  mui_wrap(TS_MESSAGE, text, WRAP_W, B.wrapped, sizeof B.wrapped);/'
# the track
plant look-always              's/  if (!cur || !cur\[0\] || !strcmp(cur, B.track)) return;/  if (!cur || !cur[0]) return;/'
plant look-empty-forgets       's/  if (!cur || !cur\[0\] || !strcmp(cur, B.track)) return;/  if (!cur || !strcmp(cur, B.track)) return;/'
plant look-never               's/  if (!cur || !cur\[0\] || !strcmp(cur, B.track)) return;/  return;/'
plant look-no-copy             's/  snprintf(B.track, sizeof B.track, "%s", cur);/  B.track[0] = 0;/'
plant look-no-measure          '/snprintf(B.track, sizeof B.track, "%s", cur);/{n;s/  measure();/  ;/}'
# the slide
plant show-no-track-guard      's/  if (!B.track\[0\]) return;   \/\* toggleBgmBar: no text, no bar \*\//  ;/'
plant show-from-zero           's/  B.from = B.s;/  B.from = 0.0f;/'
plant show-to-swapped          's/  B.to = visible ? 1.0f : 0.0f;/  B.to = visible ? 0.0f : 1.0f;/'
plant show-no-restart          's/^  B.t = 0.0f;/  ;/'
plant show-always-measure      's/  if (visible) measure();  /  measure();  /'
plant show-never-measure       's/  if (visible) measure();  /  if (0) measure();  /'
plant show-no-look              '/^void bgmbar_show(bool visible) {/{n;s/  look();/  ;/}'
plant update-no-look            '/^void bgmbar_update(float dt) {/{n;s/  look();/  ;/}'
plant update-end-keeps         's/^    B.s = B.to;/    ;/'
plant update-linear            's/  B.s = B.from + (B.to - B.from) \* (-(cosf(3.14159265f \* u) - 1.0f) \/ 2.0f);   \/\* Sine.easeInOut \*\//  B.s = B.from + (B.to - B.from) * u;/'
plant update-ease-in-only      's/(-(cosf(3.14159265f \* u) - 1.0f) \/ 2.0f)/(1.0f - cosf(1.5707963f * u))/'
plant update-ease-out-only     's/(-(cosf(3.14159265f \* u) - 1.0f) \/ 2.0f)/sinf(1.5707963f * u)/'
plant update-no-time           's/^  B.t += dt;/  ;/'
plant active-at-rest           's/^bool bgmbar_active(void) { return B.s > 0.0f; }/bool bgmbar_active(void) { return B.s >= 0.0f; }/'
plant slide-value              's/^float bgmbar_slide(void) { return B.s; }/float bgmbar_slide(void) { return B.to; }/'
# the drawing
plant draw-bottom-screen       's/  if (!bgmbar_active() || !ui_space(UI_FIELD)) return;/  if (!bgmbar_active()) return;/'
plant draw-at-rest             's/  if (!bgmbar_active() || !ui_space(UI_FIELD)) return;/  if (!ui_space(UI_FIELD)) return;/'
plant draw-origin-x            's/  mui_set_origin(RR_TOP, 40, 30);  /  mui_set_origin(RR_TOP, 0, 30);  /'
plant draw-origin-y            's/  mui_set_origin(RR_TOP, 40, 30);  /  mui_set_origin(RR_TOP, 40, 0);  /'
plant draw-origin-screen       's/  mui_set_origin(RR_TOP, 40, 30);  /  mui_set_origin(RR_BOTTOM, 40, 30);  /'
plant draw-travel-no-overhang  's/  const float x = SHOWN_X - (B.w + 5.0f) \* (1.0f - B.s), y = SHOWN_Y;/  const float x = SHOWN_X - B.w * (1.0f - B.s), y = SHOWN_Y;/'
plant draw-travel-fixed        's/  const float x = SHOWN_X - (B.w + 5.0f) \* (1.0f - B.s), y = SHOWN_Y;/  const float x = SHOWN_X - 150.0f * (1.0f - B.s), y = SHOWN_Y;/'
plant draw-travel-reversed     's/  const float x = SHOWN_X - (B.w + 5.0f) \* (1.0f - B.s), y = SHOWN_Y;/  const float x = SHOWN_X - (B.w + 5.0f) * B.s, y = SHOWN_Y;/'
plant draw-art-key             's/mui_frame("ui\/bgm_bar", NULL)/mui_frame("ui\/achv_bar", NULL)/'
plant draw-no-art-fallback     's/^    mui_window(x, y, B.w, B.h);/    ;/'
plant draw-art-always-window   's/^  if (f)$/  if (0)/'
plant draw-nineslice-size      's/    mui_nineslice(f, ART_W, ART_H, x, y, B.w, B.h, B_LEFT, B_RIGHT, B_TOP, B_BOTTOM);/    mui_nineslice(f, ART_W, ART_H, x, y, B.h, B.w, B_LEFT, B_RIGHT, B_TOP, B_BOTTOM);/'
plant draw-nineslice-borders   's/B.w, B.h, B_LEFT, B_RIGHT, B_TOP, B_BOTTOM);/B.w, B.h, B_TOP, B_RIGHT, B_LEFT, B_BOTTOM);/'
plant draw-text-x              's/  mui_text_c(FONT, x + TEXT_INSET, y + TEXT_INSET, B.wrapped,/  mui_text_c(FONT, x, y + TEXT_INSET, B.wrapped,/'
plant draw-text-y              's/  mui_text_c(FONT, x + TEXT_INSET, y + TEXT_INSET, B.wrapped,/  mui_text_c(FONT, x + TEXT_INSET, y, B.wrapped,/'
plant draw-text-unwrapped      's/  mui_text_c(FONT, x + TEXT_INSET, y + TEXT_INSET, B.wrapped,/  mui_text_c(FONT, x + TEXT_INSET, y + TEXT_INSET, B.track,/'
plant draw-colours-swapped     's/mui_style_color(FONT, false), mui_style_color(FONT, true));/mui_style_color(FONT, true), mui_style_color(FONT, false));/'
plant draw-text-style          's/  mui_text_c(FONT, x + TEXT_INSET/  mui_text_c(TS_MESSAGE, x + TEXT_INSET/'
# the words
plant text-no-head             's/  snprintf(out, n, "%s%s", head, name);/  snprintf(out, n, "%s", name);/'
plant text-head-key            's/  i18n_t(head, sizeof head, "bgmName:music", NULL);/  i18n_t(head, sizeof head, "bgmName:missingEntries", NULL);/'
plant name-no-lookup           's/  if (i18n_exists(key)) {/  if (0) {/'
plant name-always-lookup       's/  if (i18n_exists(key)) {/  if (1) {/'
plant name-fallback-camel      's/    bgmbar_title(track, title, sizeof title);/    bgmbar_camel(track, title, sizeof title);/'
plant name-key-namespace       's/  snprintf(key, sizeof key, "bgmName:%s", camel);/  snprintf(key, sizeof key, "bgmNames:%s", camel);/'
plant name-key-title           's/  bgmbar_camel(track, camel, sizeof camel);/  bgmbar_title(track, camel, sizeof camel);/'
plant name-missing-key         's/"bgmName:missingEntries", "name", title, NULL);/"bgmName:missingEntries", "title", title, NULL);/'
# upstream's string helpers
plant split-digit-boundary     's/^static bool lower_or_digit(int c) { return (c >= .a. \&\& c <= .z.) || (c >= .0. \&\& c <= .9.); }/static bool lower_or_digit(int c) { return (c >= '"'"'a'"'"' \&\& c <= '"'"'z'"'"'); }/'
plant split-no-lower-upper     's/    if (i + 1 < len \&\& lower_or_digit(in\[i\]) \&\& upper(in\[i + 1\])) {/    if (0) {/'
plant split-lower-upper-two    's/      i += 2;/      i += 1;/'
plant split-upper-upper-lower  's/    if (i + 2 < n \&\& upper(a\[i\]) \&\& upper(a\[i + 1\]) \&\& lower(a\[i + 2\])) {/    if (0) {/'
plant split-uul-lower-only     's/\&\& upper(a\[i + 1\]) \&\& lower(a\[i + 2\])) {/\&\& upper(a[i + 1]) \&\& upper(a[i + 2])) {/'
plant split-uul-step           's/      i += 3;/      i += 2;/'
plant split-uul-no-separator   's/^      b\[m++\] = SEP;/      ;/'
plant split-lul-no-separator   's/^      a\[n++\] = SEP;/      ;/'
plant split-no-hyphen          's/    if (b\[i\] == .-. || b\[i\] == ._. || b\[i\] == . .) {/    if (b[i] == '"'"'_'"'"' || b[i] == '"'"' '"'"') {/'
plant split-no-underscore      's/    if (b\[i\] == .-. || b\[i\] == ._. || b\[i\] == . .) {/    if (b[i] == '"'"'-'"'"' || b[i] == '"'"' '"'"') {/'
plant split-slash-splits       's/    if (b\[i\] == .-. || b\[i\] == ._. || b\[i\] == . .) {/    if (b[i] == '"'"'-'"'"' || b[i] == '"'"'_'"'"' || b[i] == '"'"' '"'"' || b[i] == '"'"'\/'"'"') {/'
plant split-run-not-collapsed  's/      while (i < m \&\& (b\[i\] == .-. || b\[i\] == ._. || b\[i\] == . .)) i++;/      i++;/'
plant split-no-trim-start      's/  while (from < to \&\& c\[from\] == SEP) from++;/  ;/'
plant split-no-trim-end        's/  while (to > from \&\& c\[to - 1\] == SEP) to--;/  ;/'
plant case-camel-first         's/    case_word(words\[i\], i > 0);/    case_word(words[i], i == 0);/'
plant case-camel-all-upper     's/    case_word(words\[i\], i > 0);/    case_word(words[i], 1);/'
plant case-title-no-upper      's/    case_word(words\[i\], true);/    case_word(words[i], false);/'
plant case-rest-lower          's/(char)(i == 0 \&\& first_upper ? toupper((unsigned char)w\[i\]) : tolower((unsigned char)w\[i\]))/(char)(i == 0 \&\& first_upper ? toupper((unsigned char)w[i]) : w[i])/'
plant title-no-space           's/    if (i > 0 \&\& len + 1 < n) out\[len++\] = . .;/    if (0) len += 0;/'
plant camel-buffer-edge        '0,/len + 1 < n; j++/s//len + 1 <= n; j++/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

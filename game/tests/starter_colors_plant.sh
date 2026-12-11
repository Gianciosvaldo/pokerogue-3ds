#!/bin/sh
# The starters' candy tints: show starter_colors_test can fail. Each plant changes one line of a copy of source/starter_colors.c, rebuilds the test with it and
# runs it; every copy must fail (a non-zero exit: the test's own, the sanitizers' (leaks included), or the 30 s limit).
# Usage: tests/starter_colors_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/starter-colors-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
cd "$HERE"
F=starter_colors.c
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/$F" "$WORK/$F"
  sed -i "$EXPR" "$WORK/$F"
  n=$(diff "$HERE/../source/$F" "$WORK/$F" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" STARTERCOLORS_SRC="$WORK/$F" STARTERCOLORS_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; timeout 30 "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
# the colour
plant hex-longer-ok         's/if (n > 6) return 0;/if (n > 7) return 0;/'
plant hex-all-black         's/if (n > 6) return 0;/if (n > 5) return 0;/'
plant hex-bad-is-white      's/if (n > 6) return 0;/if (n > 6) return 0xFFFFFF;/'
plant hex-no-digit-test     's/^    if (!isxdigit((unsigned char)s\[i\])) return 0;/    ;/'
plant hex-bad-digit-white   's/^    if (!isxdigit((unsigned char)s\[i\])) return 0;/    if (!isxdigit((unsigned char)s[i])) return 0xFFFFFF;/'
plant hex-radix             's/return (uint32_t)strtoul(t, NULL, 16);/return (uint32_t)strtoul(t, NULL, 10);/'
plant hex-five-digits       's/memcpy(t, s, 6);/memcpy(t, s, 5);/'
# the reader
plant ws-not-skipped-by-eat '/^static bool eat/{n;s/skip_ws(c);/;/}'
plant ws-not-skipped-string '/^static bool read_string/{n;s/skip_ws(c);/;/}'
plant ws-spaces-only        's/while (c->p < c->end \&\& isspace((unsigned char)\*c->p)) c->p++;/while (c->p < c->end \&\& *c->p == '"' '"') c->p++;/'
plant ws-no-end-test        's/while (c->p < c->end \&\& isspace((unsigned char)\*c->p)) c->p++;/while (isspace((unsigned char)*c->p)) c->p++;/'
plant eat-no-end-test       's/if (c->p < c->end \&\& \*c->p == ch) {/if (*c->p == ch) {/'
plant eat-no-advance        's/^    c->p++;/    ;/'
plant string-no-end-test    's/if (c->p >= c->end || \*c->p != .". ) return false;/XX/;s/^  if (c->p >= c->end || \*c->p != '"'"'"'"'"') return false;/  if (*c->p != '"'"'"'"'"') return false;/'
plant string-escape         's/c->p += (\*c->p == .\\\\. \&\& c->p + 1 < c->end) ? 2 : 1;/c->p += 1;/'
plant string-no-advance     's/^  c->p++;$/  ;/'
plant string-from-quote     's/^  const char\* start = ++c->p;/  const char* start = c->p++;/'
plant string-length         's/^  \*n = (size_t)(c->p - start);/  *n = (size_t)(c->p - start) + 1;/'
plant parse-no-null-test    's/^  if (!json) return false;/  ;/'
plant parse-no-open         's/^  if (!eat(&c, .{.)) return false;/  ;/'
plant parse-no-colon        's/!read_string(&c, &key, &key_n) || !eat(&c, .:.) || !eat(&c, .\[.)/!read_string(\&c, \&key, \&key_n) || !eat(\&c, '"'"'['"'"')/'
plant parse-no-bracket      's/!read_string(&c, &key, &key_n) || !eat(&c, .:.) || !eat(&c, .\[.)/!read_string(\&c, \&key, \&key_n) || !eat(\&c, '"'"':'"'"')/'
plant parse-no-pair-comma   's/|| !eat(&c, .,.) || !read_string(&c, &b, &b_n)/|| !read_string(\&c, \&b, \&b_n)/'
plant parse-no-extras       's/^    while (eat(&c, .,.)) {/    while (0) {/'
plant parse-extra-test      's/^      if (!read_string(&c, &extra, &extra_n)) return false;/      ;/'
plant parse-no-close        's/^    if (!eat(&c, .\].)) return false;/    ;/'
plant parse-key-prefix      's/if (key_n == want_n \&\& !memcmp(key, want, want_n)) {/if (!memcmp(key, want, want_n)) {/'
plant parse-key-not-equal   's/if (key_n == want_n \&\& !memcmp(key, want, want_n)) {/if (key_n == want_n \&\& memcmp(key, want, want_n)) {/'
plant parse-want-padded     's/snprintf(want, sizeof want, "%d", species_id)/snprintf(want, sizeof want, "%02d", species_id)/'
plant parse-candy-from-b    's/^      \*candy = hex_color(a, a_n);/      *candy = hex_color(b, b_n);/'
plant parse-overlay-from-a  's/^      \*overlay = hex_color(b, b_n);/      *overlay = hex_color(a, a_n);/'
plant parse-no-next-comma   's/^    if (!eat(&c, .,.)) return false;   /    eat(\&c, '"'"','"'"');   /'
plant parse-writes-on-miss  's/^  const size_t want_n = /  *candy = 1; const size_t want_n = /'
# the lookup
plant lookup-file-name      's/pak_read("starter-colors.json", &len)/pak_read("starter_colors.json", \&len)/'
plant lookup-no-white       's/^  if (!ok) \*candy = \*overlay = WHITE;/  ;/'
plant lookup-white-candy-only 's/^  if (!ok) \*candy = \*overlay = WHITE;/  if (!ok) *candy = WHITE;/'
plant lookup-keeps-text     's/^  free(data);/  ;/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

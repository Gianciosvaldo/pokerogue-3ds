#!/bin/sh
# The words of upstream's own achievements: show up_achv_text_test can fail. Each plant changes one line of a copy of source/up_achv_text.c, rebuilds the test with it
# and runs it; every copy must fail (a non-zero exit: the test's own, or the sanitizers').
# Usage: tests/up_achv_text_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/up-achv-text-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
make -s -C "$HERE" build/ptx_core.a >/dev/null 2>&1 || { echo "the core library doesn't build"; exit 2; }
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/up_achv_text.c" "$WORK/up_achv_text.c"
  sed -i "$EXPR" "$WORK/up_achv_text.c"
  n=$(diff "$HERE/../source/up_achv_text.c" "$WORK/up_achv_text.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" UAT_SRC="$WORK/up_achv_text.c" UAT_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-120)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
plant commas-every-two             's/if (i > 0 \&\& (len - i) % 3 == 0 \&\& o < n - 1) out\[o++\] = /if (i > 0 \&\& (len - i) % 2 == 0 \&\& o < n - 1) out[o++] = /'
plant commas-none                  's/    if (i > 0 \&\& (len - i) % 3 == 0 \&\& o < n - 1) out\[o++\] = .,.;/    ;/'
plant index-past-the-end-ok        's/idx >= GC_UACHV_COUNT/idx > GC_UACHV_COUNT/'
plant index-before-the-start-ok    's/idx < 0 ||/idx < -1 ||/'
plant name-key                     's/"achv:%s.name"/"achv:%s.title"/'
plant money-key                    's/"achv:moneyAchv.description"/"achv:moneyAch.description"/'
plant money-arg                    's/"moneyAmount"/"amount"/'
plant ribbon-key                   's/"achv:ribbonAchv.description"/"achv:ribbonsAchv.description"/'
plant ribbon-arg                   's/"ribbonAmount"/"ribbons"/'
plant damage-key                   's/"achv:damageAchv.description"/"achv:damageAch.description"/'
plant damage-arg                   's/"damageAmount"/"damage"/'
plant heal-key                     's/"achv:healAchv.description"/"achv:healAch.description"/'
plant heal-arg                     's/"healAmount"/"amount"/'
plant heal-hp-arg                  's/, "HP", hp, NULL/, "hp", hp, NULL/'
plant heal-hp-key                  's/"pokemonInfo:stat.hpShortened"/"pokemonInfo:stat.hp"/'
plant heal-amount-plain            's/"healAmount", upachv_commas(n, sizeof n, d->amount), "HP"/"healAmount", "0", "HP"/'
plant level-key                    's/"achv:levelAchv.description"/"achv:levelAch.description"/'
plant level-arg                    's/"level", n, NULL/"lv", n, NULL/'
plant level-with-commas            's/      snprintf(n, sizeof n, "%u", (unsigned)d->amount);/      upachv_commas(n, sizeof n, d->amount);/'
plant mono-key                     's/"achv:monoType.description"/"achv:monoTypes.description"/'
plant mono-arg                     's/"type", i18n_type_name((int)d->amount)/"types", i18n_type_name((int)d->amount)/'
plant mono-type-off-by-one         's/i18n_type_name((int)d->amount)/i18n_type_name((int)d->amount + 1)/'
plant default-key                  's/"achv:%s.description"/"achv:%s.desc"/'
plant score-no-plus                's/"+%dpt"/"%dpt"/'
plant score-wrong-field            's/(int)d->score/(int)d->amount/'
plant icon-missing                 's/  o->icon = d->icon;/  o->icon = NULL;/'
plant tier-fixed                   's/  o->tier = gc_up_achv_tier(idx);/  o->tier = 0;/'
plant tier-of-the-next             's/  o->tier = gc_up_achv_tier(idx);/  o->tier = gc_up_achv_tier(idx + 1 < GC_UACHV_COUNT ? idx + 1 : idx);/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

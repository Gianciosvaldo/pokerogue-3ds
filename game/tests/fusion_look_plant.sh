#!/bin/sh
# An Infinite Fusion picture in battle: show fusion_look_test can fail. Each plant changes one line of a copy of source/battle_view.c or
# source/battle_anim.c, rebuilds the test over it and runs it; every copy must fail (a non-zero exit).
# Usage: tests/fusion_look_plant.sh   (from any folder; needs libjansson like the test)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/fusion-look-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; FILE=$2; EXPR=$3
  cp "$HERE/../source/battle_view.c" "$HERE/../source/battle_anim.c" "$WORK/"
  sed -i "$EXPR" "$WORK/$FILE"
  n=$(diff "$HERE/../source/$FILE" "$WORK/$FILE" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" FLK_VIEW="$WORK/battle_view.c" FLK_ANIM="$WORK/battle_anim.c" FLK_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-120)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
plant copy-not-mirrored    battle_anim.c 's/  c.sx \*= m->mirror ? -art : art;/  c.sx *= art;/'
plant copy-always-mirrored battle_anim.c 's/  c.sx \*= m->mirror ? -art : art;/  c.sx *= -art;/'
plant copy-too-wide        battle_anim.c 's/  c.sx \*= m->mirror ? -art : art;/  if (m->mirror) c.sx = -c.sx;/'
plant copy-too-tall        battle_anim.c 's/^  c.sy \*= art;/  (void)art;/'
plant mirror-not-told      battle_view.c 's/^    m->mirror = sd->sprite.mirror;/    m->mirror = false;/'
plant scale-not-told       battle_view.c 's/^    m->art = art_scale(sd);/    m->art = 1;/'
plant middle-of-the-zoomed battle_view.c 's/src_h : 40) \* drawn_scale(sd) \/ 2;/src_h : 40) * sd->scale \/ 2;/'
plant still-zoomed         battle_view.c 's/^  o.scale_x = o.scale_y = drawn_scale(sd);/  o.scale_x = o.scale_y = sd->scale;/'
plant feet-of-the-zoomed   battle_view.c 's/foot_gap(sd) \* drawn_scale(sd);$/foot_gap(sd) * sd->scale;/'
plant own-sprites-too      battle_view.c 's/return sd->sprite.design ? 1 /return 1 ? 1 /'
plant big-forms-too        battle_view.c 's/if(sd->sprite.design\&\&get_mon_scale(m)>1)/if(0)/'
plant falls-from-elsewhere battle_view.c 's/y - (f->src_h - sd->drop) \* art_scale(sd)/y - f->src_h + sd->drop/'
plant evolved-half-kept    battle_view.c 's/^        if (e->type == BEV_FORM_CHANGE \&\& e->mon) take_look(\&sd->mon, e->mon);/        (void)0;/'
echo "$total plants, $fails not caught"
[ "$fails" = 0 ]

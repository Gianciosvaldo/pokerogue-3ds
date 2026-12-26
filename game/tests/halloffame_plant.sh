#!/bin/sh
# The Hall of Fame: show its tests can fail. Each plant changes ONE line of a copy of one source file, rebuilds the test that covers it and runs it;
# every copy must exit 1:
#   source/halloffame_screen.c  -> halloffame_screen_test
#   source/halloffame.c         -> halloffame_test        (the file's byte format and its numbering)
#   source/halloffame_record.c  -> halloffame_test        (the entry made from a won run)
#   source/fusion_design.c      -> fusion_design_test     (the design written down at game over, read back, and shown)
# The plants run JOBS at a time (default: the number of cores); a halloffame_test build takes about a minute and a half of one core.
# Usage: game/tests/halloffame_plant.sh   (from any folder; ONLY='name|name' runs just those)
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/halloffame-plant}
JOBS=${JOBS:-$(nproc 2>/dev/null || echo 2)}
LIST=$WORK/list.txt

# one plant: "<kind>@@<name>@@<sed expression>" is line $2 of the list
if [ "${1:-}" = one ]; then
  I=$2
  LINE=$(sed -n "${I}p" "$LIST")
  KIND=${LINE%%@@*}; REST=${LINE#*@@}; NAME=${REST%%@@*}; EXPR=${REST#*@@}
  case $KIND in
    screen) SRC=halloffame_screen.c ;;
    model) SRC=halloffame.c ;;
    record) SRC=halloffame_record.c ;;
    design) SRC=fusion_design.c ;;
  esac
  D=$WORK/$I; mkdir -p "$D"
  cp "$HERE/../source/$SRC" "$D/$SRC"
  sed -i "$EXPR" "$D/$SRC"
  n=$(diff "$HERE/../source/$SRC" "$D/$SRC" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "2 $NAME: the change didn't apply ($n lines)" > "$WORK/result.$I"; exit 0; }
  case $KIND in
    screen) set -- HOFS_C="$D/$SRC" HOFS_OUT="$D/t"; ARGS="" ;;
    model) set -- HOF_C="$D/$SRC" HOF_OUT="$D/t"; ARGS="" ;;
    record) set -- HOF_REC_C="$D/$SRC" HOF_OUT="$D/t"; ARGS="" ;;
    design) set -- FDES_SRC="$D/$SRC" FDES_OUT="$D/t"; ARGS="$HERE/fixtures/ifpak.txt" ;;
  esac
  make -s -C "$HERE" "$@" "$D/t" >/dev/null 2>&1 || { echo "2 $NAME: the changed copy doesn't build" > "$WORK/result.$I"; exit 0; }
  st=0; (cd "$HERE" && "$D/t" $ARGS) >"$D/out.txt" 2>&1 || st=$?
  echo "$st $NAME: exit $st, $(tail -1 "$D/out.txt")" > "$WORK/result.$I"
  rm -f "$D/t"
  exit 0
fi

rm -rf "$WORK"; mkdir -p "$WORK"
cat > "$LIST" <<'PLANTS'
screen@@sprite-scale@@s/#define SPRITE_SCALE 1.0f/#define SPRITE_SCALE 1.5f/
screen@@dim-not-applied@@s/#define DIM RR_RGBA(255, 255, 255, 72)/#define DIM RR_RGBA(255, 255, 255, 255)/
screen@@design-not-kept@@s/  o->design_fixed = h->fused;/  o->design_fixed = false;/
screen@@design-tag-lost@@s/  o->design_tag = h->design;/  o->design_tag = 0;/
screen@@all-sprites-in-one-frame@@s/  if (S.loaded < S.np) { \/\* one Pokemon/  while (S.loaded < S.np) { \/* one Pokemon/
screen@@left-goes-newer@@s/if (S.n > 0) go_team(1); \/\* the one before (older) \*\//if (S.n > 0) go_team(-1);/
screen@@teams-do-not-wrap@@s/show_team((S.entry + step + S.n) % S.n);/show_team((S.entry + step + S.n) % (S.n + 1));/
screen@@one-team-no-error@@s/^    ui_play_error();/    ui_play_select();/
screen@@whole-team-has-a-cry@@s/  if (S.cur < 0 || S.cur >= S.np) return;/  if (S.cur >= S.np) return;/
screen@@b-leaves-again@@s/^      S.left = true;/      S.left = false;/
screen@@summary-wrong-pokemon@@s/  a.index = S.cur;/  a.index = 0;/
screen@@up-from-team-skips-last@@s/pick(b == BTN_DOWN ? (S.cur + 2) % (S.np + 1) - 1 : (S.cur + S.np + 1) % (S.np + 1) - 1);/pick(b == BTN_DOWN ? (S.cur + 2) % (S.np + 1) - 1 : (S.cur + S.np) % (S.np + 1) - 1);/
screen@@name-cut-inside-a-letter@@s/    while (len > 0 \&\& ((unsigned char)out\[len\] \& 0xC0) == 0x80) len--;.*/    ;/
screen@@date-format@@s/"%04d-%02d-%02d"/"%04d\/%02d\/%02d"/
screen@@hints-one-pixel-down@@s/#define HINT_Y 222/#define HINT_Y 223/
screen@@top-bar-number-off@@/^static void draw_top/,/^}/s/hof_number(S.entry)/hof_number(S.entry + 1)/
screen@@text-colour@@s/#define WHITE RR_RGBA(248, 248, 248, 255)/#define WHITE RR_RGBA(247, 248, 248, 255)/
screen@@columns-closer@@s/#define COL_GAP 130.0f/#define COL_GAP 120.0f/
screen@@one-row-feet@@s/#define FEET_ONE 156.0f/#define FEET_ONE 150.0f/
screen@@upper-row-drawn-last@@/^static void draw_top/,/^}/s/for (int i = 0; i < S.loaded; i++) {/for (int i = S.loaded - 1; i >= 0; i--) {/
screen@@hint-zone@@s/  if (y >= HINT_Y - 8) {/  if (y >= HINT_Y + 8) {/
screen@@team-count@@s/  S.n = hof_count();/  S.n = hof_count() + 1;/
screen@@sprites-freed-twice@@s/    if (S.has\[i\]) menu_sprite_free(&S.spr\[i\]);/    menu_sprite_free(\&S.spr[i]);/
screen@@summary-touch-offset@@s/summary_touch(x, y - 30);/summary_touch(x, y);/
screen@@a-on-team-opens-summary@@s/        if (S.cur < 0) {/        if (S.cur < -1) {/
screen@@row-height@@s/#define ROW_H 28/#define ROW_H 27/
screen@@no-fade@@s/static ui_screen g_screen = {"halloffame", UI_FADE,/static ui_screen g_screen = {"halloffame", 0,/
screen@@run-name-dropped@@s/  if (e->name\[0\]) snprintf(a, sizeof a, "%s %d   %s", w, e->wave, e->name);/  if (0) snprintf(a, sizeof a, "%s %d   %s", w, e->wave, e->name);/
screen@@whole-team-faded@@s/S.cur >= 0 \&\& S.cur != i ? DIM : FULL/S.cur != i ? DIM : FULL/
screen@@new-team-keeps-a-pick@@s/^  S.cur = -1;/  S.cur = 0;/
screen@@upper-row-reaches-the-bar@@s/  \*max_h = n > 3 \&\& upper ? FEET_TOP - (float)BAR_TOP_H : SPRITE_MAX_H;/  *max_h = SPRITE_MAX_H;/
screen@@picked-drawn-first@@s/if ((i == S.cur) != (pass == 1)) continue;/if ((i == S.cur) != (pass == 0)) continue;/
screen@@no-stand-in-icon@@s/      else menu_draw_icon_tinted(&S.mon\[i\], cx, feet, 0.5f, 1.0f, ICON_STAND_IN, tint);.*/      else ;/
screen@@stand-in-too-early@@s/    for (int i = 0; i < S.loaded; i++) {/    for (int i = 0; i < S.np; i++) {/
screen@@stand-in-size@@s/#define ICON_STAND_IN 2.0f.*/#define ICON_STAND_IN 1.5f/
model@@oldest-kept-too-few@@s/const int skip = total_n > HOF_LIMIT ? total_n - HOF_LIMIT : 0;/const int skip = total_n > HOF_LIMIT ? total_n - HOF_LIMIT + 1 : 0;/
model@@total-not-counted@@s/    g_total++;/    ;/
model@@unreadable-overwritten@@s/  if (st != HOF_OK) return false;/  if (0) return false;/
model@@trailing-bytes-accepted@@s/  if (r.i != r.n) return -1; \/\* nothing after the last entry \*\//  ;/
model@@oldest-first@@s/return i >= 0 \&\& i < g_n ? \&g_e\[g_n - 1 - i\] : NULL;/return i >= 0 \&\& i < g_n ? \&g_e[i] : NULL;/
model@@number-off-by-one@@s/(int)g_total - i : 0;/(int)g_total - i - 1 : 0;/
model@@design-not-written@@s/  w32(w, m->design);/  w32(w, 0);/
model@@mode-bits-kept@@s/  e->mode = (int)(m \& ~(MODE_BIZARRE | MODE_FUSION));/  e->mode = (int)m;/
model@@flags-unchecked@@s/  if (flags > 3u) r->bad = true;/  ;/
model@@announced-length-ignored@@s/  if (rhist_mon_get(r->p + r->i, n, \&m->mon) != n) r->bad = true;.*/  rhist_mon_get(r->p + r->i, n, \&m->mon);/
record@@party-order-ignored@@s/    int idx = run->party_order\[i\];/    int idx = i;/
record@@fusion-half-dropped@@s/      o->fusion_species = p->fusion_species;/      o->fusion_species = 0;/
record@@design-not-recorded@@s/    o->design = fdes_snapshot(&g_look);/    o->design = 0;/
record@@nickname-lost@@s/    mon_display_name(o->name, sizeof o->name, p->species, p->fusion_species, p->nickname);/    mon_display_name(o->name, sizeof o->name, p->species, p->fusion_species, "");/
record@@money-cap@@s/run->money > 9e15 ? (int64_t)9e15 :/run->money > 9e15 ? (int64_t)9e14 :/
record@@negative-money@@s/run->money <= 0 ? 0 :/run->money <= 0 ? 1 :/
design@@own-when-not-applicable-lost@@s/  if (!fdes_applies(m)) return TAG_OWN;/  if (0) return TAG_OWN;/
design@@snapshot-always-main@@s/  return d != FDES_OWN \&\& design_tag(m, d, \&tag) ? tag : TAG_OWN;/  return d != FDES_OWN \&\& design_tag(m, d, \&tag) ? 0 : TAG_OWN;/
design@@setting-off-ignored@@s/  if (!gset_fusion_sprites()) return FDES_OWN; \/\* the player asked.*/  ;/
design@@unknown-tag-is-main@@s/^  return FDES_GONE;$/  return 0;/
design@@own-snapshot-is-main@@s/  if (snap == TAG_OWN || !m->fusion || !m->fusion_species) return FDES_OWN;/  if (!m->fusion || !m->fusion_species) return FDES_OWN;/
design@@shown-ignores-the-recorded-design@@s/  if (!m->design_fixed) return now;/  if (1) return now;/
design@@shown-gone-is-not-the-current-choice@@s/  return then != FDES_GONE ? then : now;/  return then;/
PLANTS
# ONLY='name|name' runs just those plants
if [ -n "${ONLY:-}" ]; then grep -E "@@($ONLY)@@" "$LIST" > "$LIST.only"; mv "$LIST.only" "$LIST"; fi
total=$(wc -l < "$LIST")
seq 1 "$total" | xargs -P "$JOBS" -I{} env WORK="$WORK" sh "$0" one {}
fails=0; bad=0
i=1
while [ "$i" -le "$total" ]; do
  if [ -f "$WORK/result.$i" ]; then
    r=$(cat "$WORK/result.$i")
    st=${r%% *}
    echo "${r#* }"
    [ "$st" = 1 ] || fails=$((fails + 1))
  else
    echo "plant $i: no result"
    fails=$((fails + 1))
  fi
  i=$((i + 1))
done
echo "halloffame_plant: $total run, $fails not caught"
[ "$fails" = 0 ]

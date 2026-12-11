#!/bin/sh
# The Vouchers page: show voucher_text_test and vouchers_screen_test can fail. Each plant changes one line of a copy of source/voucher_text.c or
# source/vouchers_screen.c, rebuilds that file's test with it and runs it; every copy must fail (a non-zero exit: the test's own, or the sanitizers').
# Usage: tests/vouchers_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/vouchers-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
# plant NAME SED-EXPRESSION SOURCE-FILE MAKE-VARIABLE (VTX for voucher_text.c, VSC for vouchers_screen.c)
plant() {
  NAME=$1; EXPR=$2; F=$3; V=$4
  cp "$HERE/../source/$F" "$WORK/$F"
  sed -i "$EXPR" "$WORK/$F"
  n=$(diff "$HERE/../source/$F" "$WORK/$F" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" ${V}_SRC="$WORK/$F" ${V}_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
T=voucher_text.c
plant name-regular-for-plus      's/{"voucher:eggVoucher", "voucher:eggVoucherPlus", "voucher:eggVoucherPremium", "voucher:eggVoucherGold"}/{"voucher:eggVoucher", "voucher:eggVoucher", "voucher:eggVoucherPremium", "voucher:eggVoucherGold"}/' $T VTX
plant name-premium-gold-swapped  's/"voucher:eggVoucherPremium", "voucher:eggVoucherGold"};/"voucher:eggVoucherGold", "voucher:eggVoucherPremium"};/' $T VTX
plant icon-plus-coupon           's/{"coupon", "pair_of_tickets", "mystic_ticket", "golden_mystic_ticket"}/{"coupon", "coupon", "mystic_ticket", "golden_mystic_ticket"}/' $T VTX
plant icon-gold-mystic           's/"mystic_ticket", "golden_mystic_ticket"};/"mystic_ticket", "mystic_ticket"};/' $T VTX
plant icon-premium-gold-swapped  's/"mystic_ticket", "golden_mystic_ticket"};/"golden_mystic_ticket", "mystic_ticket"};/' $T VTX
plant index-negative-accepted    's/  if (!o || idx < 0 || idx >= gc_voucher_def_count) return false;/  if (!o || idx >= gc_voucher_def_count) return false;/' $T VTX
plant index-end-accepted         's/  if (!o || idx < 0 || idx >= gc_voucher_def_count) return false;/  if (!o || idx < 0 || idx > gc_voucher_def_count) return false;/' $T VTX
plant desc-no-bracket            's/  if (title\[0\]) snprintf(o->desc, sizeof o->desc, "%s  (%s)", head, title);.*/  if (title[0]) snprintf(o->desc, sizeof o->desc, "%s %s", head, title);/' $T VTX
plant desc-one-space             's/  if (title\[0\]) snprintf(o->desc, sizeof o->desc, "%s  (%s)", head, title);.*/  if (title[0]) snprintf(o->desc, sizeof o->desc, "%s (%s)", head, title);/' $T VTX
plant desc-title-first           's/  if (title\[0\]) snprintf(o->desc, sizeof o->desc, "%s  (%s)", head, title);.*/  if (title[0]) snprintf(o->desc, sizeof o->desc, "(%s)  %s", title, head);/' $T VTX
plant desc-key-changed           's/  i18n_t(head, sizeof head, "voucher:defeatTrainer", "trainerName", name, NULL);/  i18n_t(head, sizeof head, "voucher:defeat", "trainerName", name, NULL);/' $T VTX
plant desc-argument-renamed      's/"voucher:defeatTrainer", "trainerName", name, NULL);/"voucher:defeatTrainer", "name", name, NULL);/' $T VTX
plant desc-name-unresolved       's/  i18n_resolve(name, sizeof name, d->name);/  snprintf(name, sizeof name, "%s", d->name);/' $T VTX
plant desc-title-unresolved      's/  i18n_resolve(title, sizeof title, d->title);/  snprintf(title, sizeof title, "%s", d->title);/' $T VTX
plant classic-gets-defeat-text   's/  if (d->trainer_type < 0) {   \/\* the Classic victory voucher: the achievement.s own description \*\//  if (d->trainer_type < -1) {/' $T VTX
plant classic-desc-is-title      's/    snprintf(o->desc, sizeof o->desc, "%s", name);/    snprintf(o->desc, sizeof o->desc, "%s", d->title);/' $T VTX
S=vouchers_screen.c
plant rows-six                   's/^#define VISIBLE 7/#define VISIBLE 6/' $S VSC
plant rows-eight                 's/^#define VISIBLE 7/#define VISIBLE 8/' $S VSC
plant row-pitch                  's/^#define ROW_H 26/#define ROW_H 27/' $S VSC
plant list-start                 's/^#define LIST_Y 30/#define LIST_Y 31/' $S VSC
plant text-room-wider            's/^#define TEXT_RIGHT 252.0f.*/#define TEXT_RIGHT 300.0f/' $S VSC
plant text-x                     's/^#define TEXT_X 44.0f/#define TEXT_X 40.0f/' $S VSC
plant count-wrong                's/^static int count(void) { return gc_voucher_def_count; }/static int count(void) { return gc_voucher_def_count - 1; }/' $S VSC
plant unlocked-none              's/  for (int i = 0; i < count(); i++) n += gc_voucher_unlocked(V.args.sys, \&gc_voucher_defs\[i\]);/  for (int i = 1; i < count(); i++) n += gc_voucher_unlocked(V.args.sys, \&gc_voucher_defs[i]);/' $S VSC
plant select-no-sound            's/^  ui_play_select();/  ;/' $S VSC
plant scroll-up-missing          's/  if (i < V.scroll) V.scroll = i;/  ;/' $S VSC
plant scroll-down-late           's/  if (i >= V.scroll + VISIBLE) V.scroll = i - VISIBLE + 1;/  if (i > V.scroll + VISIBLE) V.scroll = i - VISIBLE;/' $S VSC
plant page-by-six                's/  const int i = V.sel + dir \* VISIBLE;/  const int i = V.sel + dir * (VISIBLE - 1);/' $S VSC
plant page-clamps-wrong          's/  select_to(i < 0 ? 0 : i >= count() ? count() - 1 : i);/  select_to(i < 0 ? count() - 1 : i >= count() ? 0 : i);/' $S VSC
plant up-no-wrap                 's/    case BTN_UP: select_to(V.sel == 0 ? count() - 1 : V.sel - 1); return true;/    case BTN_UP: select_to(V.sel - 1); return true;/' $S VSC
plant down-no-wrap               's/    case BTN_DOWN: select_to(V.sel == count() - 1 ? 0 : V.sel + 1); return true;/    case BTN_DOWN: select_to(V.sel + 1); return true;/' $S VSC
plant up-wraps-to-wrong-one      's/    case BTN_UP: select_to(V.sel == 0 ? count() - 1 : V.sel - 1); return true;/    case BTN_UP: select_to(V.sel == 0 ? count() - 2 : V.sel - 1); return true;/' $S VSC
plant left-right-swapped         's/    case BTN_LEFT: page(-1); return true;/    case BTN_LEFT: page(1); return true;/' $S VSC
plant action-taken               's/    default: return false;/    default: return true;/' $S VSC
plant b-does-not-pop             's/^      ui_pop();/      ;/' $S VSC
plant b-does-not-tell            's/      if (a.on_exit) a.on_exit(a.arg);/      ;/' $S VSC
plant b-no-sound                 's/^      ui_play_select();/      ;/' $S VSC
plant b-not-once                 's/^      V.left = true;/      V.left = false;/' $S VSC
plant tap-row-offset             's/    const float top = LIST_Y + 4 + i \* ROW_H;/    const float top = LIST_Y + 6 + i * ROW_H;/' $S VSC
plant tap-selects-first          's/^    select_to(V.scroll + i);/    select_to(V.scroll);/' $S VSC
plant tap-left-edge              's/    if (x < 4 || x >= 316 || y < top || y >= top + ROW_H) continue;/    if (x >= 316 || y < top || y >= top + ROW_H) continue;/' $S VSC
plant tap-right-edge             's/    if (x < 4 || x >= 316 || y < top || y >= top + ROW_H) continue;/    if (x < 4 || y < top || y >= top + ROW_H) continue;/' $S VSC
plant tap-hint-any               's/hint_at(TS_INSTRUCTIONS_TEXT, HINT_X, HINTS, 3, x) == 0 ? vs_input(s, BTN_CANCEL) : false/hint_at(TS_INSTRUCTIONS_TEXT, HINT_X, HINTS, 3, x) >= 0 ? vs_input(s, BTN_CANCEL) : false/' $S VSC
plant tap-hint-zone              's/  if (y >= HINT_Y - 8) return hint_at/  if (y >= HINT_Y + 8) return hint_at/' $S VSC
plant tick-missing               's/^  mui_tick(dt);.*/  (void)dt;/' $S VSC
plant icon-always-dark           's/  if (!gc_voucher_unlocked(V.args.sys, \&gc_voucher_defs\[idx\])) io.tint = RR_RGBA(0, 0, 0, 255);/  io.tint = RR_RGBA(0, 0, 0, 255);/' $S VSC
plant icon-never-dark            's/  if (!gc_voucher_unlocked(V.args.sys, \&gc_voucher_defs\[idx\])) io.tint = RR_RGBA(0, 0, 0, 255);/  ;/' $S VSC
plant icon-atlas                 's/  mui_image_ex("items", t.icon, x, y, \&io);/  mui_image_ex("item", t.icon, x, y, \&io);/' $S VSC
plant row-icon-scale             's/  draw_icon(idx, 22, y + 2, 0.5f);/  draw_icon(idx, 22, y + 2, 1.0f);/' $S VSC
plant top-icon-scale             's/  draw_icon(V.sel, 400 - TOP_PAD - 12 - icon, 30, 2.0f);/  draw_icon(V.sel, 400 - TOP_PAD - 12 - icon, 30, 1.0f);/' $S VSC
plant not-fitted                 's/^  fit(t.desc, sizeof t.desc, TS_WINDOW, TEXT_RIGHT - TEXT_X);/  ;/' $S VSC
plant done-not-dimmed            's/^  if (done) o.color = RR_RGBA(0x90, 0x90, 0x90, 255);/  ;/' $S VSC
plant done-shown-for-all         's/^  if (done) {$/  if (1) {/' $S VSC
plant name-under-row-missing     's/^  text_draw(TS_INSTRUCTIONS_TEXT, TEXT_X, y + 11, t.name, \&r);/  ;/' $S VSC
plant header-key                 's/  i18n_t(t, sizeof t, "voucher:vouchers", NULL);/  i18n_t(t, sizeof t, "voucher:locked", NULL);/' $S VSC
plant top-locked-key             's/  else i18n_t(st, sizeof st, "voucher:locked", NULL);/  else i18n_t(st, sizeof st, "voucher:vouchers", NULL);/' $S VSC
plant top-state-inverted         's/  if (done) snprintf(st, sizeof st, "Done");/  if (!done) snprintf(st, sizeof st, "Done");/' $S VSC
plant top-reads-first            's/  if (!voucher_text_of(V.sel, \&t)) return;/  if (!voucher_text_of(0, \&t)) return;/' $S VSC
plant not-an-overlay-pushed      's/^static ui_screen g_screen = {"vouchers", 0,/static ui_screen g_screen = {"vouchers", UI_OVERLAY,/' $S VSC
plant open-not-pushed            's/^  ui_push(\&g_screen);/  ;/' $S VSC
plant open-keeps-selection       's/^  memset(\&V, 0, sizeof V);/  ;/' $S VSC
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]

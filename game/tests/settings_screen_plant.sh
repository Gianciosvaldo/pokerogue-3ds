#!/bin/sh
# The Settings screen: show settings_screen_test can fail. Each plant changes one line of a copy of source/settings_screen.c, rebuilds the test with it and
# runs it; every copy must fail (a non-zero exit: the test's own, or the sanitizers').
# Usage: tests/settings_screen_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/settings-screen-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/settings_screen.c" "$WORK/settings_screen.c"
  sed -i "$EXPR" "$WORK/settings_screen.c"
  n=$(diff "$HERE/../source/settings_screen.c" "$WORK/settings_screen.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" SSC_SRC="$WORK/settings_screen.c" SSC_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-120)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/t"
}
plant speed-one-too-many         's/    case ROW_SPEED: return RSET_SPEED_TURBO - RSET_SPEED_SLOW + 1;/    case ROW_SPEED: return RSET_SPEED_TURBO - RSET_SPEED_SLOW + 2;/'
plant speed-one-too-few          's/    case ROW_SPEED: return RSET_SPEED_TURBO - RSET_SPEED_SLOW + 1;/    case ROW_SPEED: return RSET_SPEED_TURBO - RSET_SPEED_SLOW;/'
plant style-three-values         's/    case ROW_BATTLE_STYLE: return 2;/    case ROW_BATTLE_STYLE: return 3;/'
plant bar-five-values            's/    case ROW_EXP: return GSET_BAR_SKIP + 1;/    case ROW_EXP: return GSET_BAR_SKIP + 2;/'
plant bar-three-values           's/    case ROW_EXP: return GSET_BAR_SKIP + 1;/    case ROW_EXP: return GSET_BAR_SKIP;/'
plant anims-three-values         '0,/^    case ROW_ANIMS:$/s//    case ROW_ANIMS: return 3;/'
plant volume-twelve-values       's/    default: return GSET_VOLUME_MAX + 1;/    default: return GSET_VOLUME_MAX + 2;/'
plant volume-ten-values          's/    default: return GSET_VOLUME_MAX + 1;/    default: return GSET_VOLUME_MAX;/'
plant hp-row-edits-exp           's/    case ROW_HP: return \&S.v.hp_bar_speed;/    case ROW_HP: return \&S.v.exp_speed;/'
plant exp-row-edits-hp           's/    case ROW_EXP: return \&S.v.exp_speed;/    case ROW_EXP: return \&S.v.hp_bar_speed;/'
plant master-row-edits-music     's/    case ROW_MASTER: return \&S.v.master;/    case ROW_MASTER: return \&S.v.music;/'
plant music-row-edits-sound      's/    case ROW_MUSIC: return \&S.v.music;/    case ROW_MUSIC: return \&S.v.sound;/'
plant sound-row-edits-master     's/    case ROW_SOUND: return \&S.v.sound;/    case ROW_SOUND: return \&S.v.master;/'
plant style-row-edits-nothing    's/    case ROW_BATTLE_STYLE: return \&S.v.battle_style;/    case ROW_BATTLE_STYLE: return NULL;/'
plant anims-value-inverted       's/  if (row == ROW_ANIMS) return S.v.move_anims ? 0 : 1;.*/  if (row == ROW_ANIMS) return S.v.move_anims ? 1 : 0;/'
plant speed-index-off-by-one     's/  if (row == ROW_SPEED) return S.speed - RSET_SPEED_SLOW;/  if (row == ROW_SPEED) return S.speed - RSET_SPEED_SLOW + 1;/'
plant speed-set-off-by-one       's/    S.speed = RSET_SPEED_SLOW + idx;/    S.speed = RSET_SPEED_SLOW + idx + 1;/'
plant speed-clock-not-set        's/    ui_set_game_speed(rset_time_scale(S.speed));/    ;/'
plant anims-set-inverted         's/  if (row == ROW_ANIMS) S.v.move_anims = idx == 0;/  if (row == ROW_ANIMS) S.v.move_anims = idx == 1;/'
plant change-not-in-force        's/^  gset_set(&S.v);$/  ;/'
plant ends-wrap                  's/    if (!wrap) return false;/    ;/'
plant end-allowed-one-past       's/  if (next < 0 || next >= n) {/  if (next < 0 || next > n) {/'
plant low-end-open               's/  if (next < 0 || next >= n) {/  if (next < -1 || next >= n) {/'
plant up-skips-a-row             's/      S.cursor = (S.cursor + ROWS - 1) % ROWS;/      S.cursor = (S.cursor + ROWS - 2) % ROWS;/'
plant down-does-not-wrap         's/      S.cursor = (S.cursor + 1) % ROWS;/      S.cursor = S.cursor < ROWS - 1 ? S.cursor + 1 : S.cursor;/'
plant up-no-sound                's/^      S.cursor = (S.cursor + ROWS - 1) % ROWS;$/      S.cursor = (S.cursor + ROWS - 1) % ROWS; return true;/'
plant left-right-swapped         's/      if (step(S.cursor, b == BTN_RIGHT ? 1 : -1, false)) ui_play_select();.*/      if (step(S.cursor, b == BTN_RIGHT ? -1 : 1, false)) ui_play_select();/'
plant sound-on-no-change         's/      if (step(S.cursor, b == BTN_RIGHT ? 1 : -1, false)) ui_play_select();.*/      step(S.cursor, b == BTN_RIGHT ? 1 : -1, false); ui_play_select();/'
plant left-right-not-taken       's/      if (step(S.cursor, b == BTN_RIGHT ? 1 : -1, false)) ui_play_select();.*/      if (step(S.cursor, b == BTN_RIGHT ? 1 : -1, false)) { ui_play_select(); return true; } return false;/'
plant a-does-not-wrap            's/      step(S.cursor, 1, true);/      step(S.cursor, 1, false);/'
plant a-steps-back               's/      step(S.cursor, 1, true);/      step(S.cursor, -1, true);/'
plant b-always-saves-options     's/      if (!same_values(\&S.v, \&S.opened_v)) gset_save(\&S.v);.*/      gset_save(\&S.v);/'
plant b-never-saves-options      's/      if (!same_values(\&S.v, \&S.opened_v)) gset_save(\&S.v);.*/      ;/'
plant b-saves-when-unchanged     's/      if (!same_values(\&S.v, \&S.opened_v)) gset_save(\&S.v);.*/      if (same_values(\&S.v, \&S.opened_v)) gset_save(\&S.v);/'
plant b-always-saves-speed       's/      if (S.speed != S.opened_speed) {/      if (1) {/'
plant b-never-saves-speed        's/      if (S.speed != S.opened_speed) {/      if (0) {/'
plant speed-save-loses-mode      's/        rset_values r = rset_load();/        rset_values r = {.speed = RSET_SPEED_NORMAL, .mode = GAME_MODES_CLASSIC};/'
plant speed-save-keeps-old       's/        r.speed = S.speed;/        ;/'
plant speed-never-written        's/        rset_save(\&r);.*/        ;/'
plant b-does-not-pop             's/^      ui_pop();$/      ;/'
plant b-does-not-tell            's/      if (a.on_exit) a.on_exit(a.arg);/      ;/'
plant b-tells-twice              's/      if (a.on_exit) a.on_exit(a.arg);/      if (a.on_exit) { a.on_exit(a.arg); a.on_exit(a.arg); }/'
plant same-ignores-style         's/  return a->battle_style == b->battle_style \&\& a->hp_bar_speed == b->hp_bar_speed/  return a->hp_bar_speed == b->hp_bar_speed/'
plant same-ignores-hp            's/ \&\& a->hp_bar_speed == b->hp_bar_speed \&\& a->exp_speed == b->exp_speed/ \&\& a->exp_speed == b->exp_speed/'
plant same-ignores-exp           's/ \&\& a->exp_speed == b->exp_speed \&\& a->move_anims == b->move_anims/ \&\& a->move_anims == b->move_anims/'
plant same-ignores-anims         's/ \&\& a->move_anims == b->move_anims \&\& a->type_icons == b->type_icons \&\&$/ \&\& a->type_icons == b->type_icons \&\&/'
plant same-ignores-master        's/a->uninterrupted_bgm == b->uninterrupted_bgm \&\& a->master == b->master \&\& a->music/a->uninterrupted_bgm == b->uninterrupted_bgm \&\& a->music/'
plant same-ignores-music         's/ \&\& a->master == b->master \&\& a->music == b->music \&\& a->sound == b->sound;/ \&\& a->master == b->master \&\& a->sound == b->sound;/'
plant same-ignores-sound         's/ \&\& a->master == b->master \&\& a->music == b->music \&\& a->sound == b->sound;/ \&\& a->master == b->master \&\& a->music == b->music;/'
plant style-names-swapped        's/v == GSET_BATTLE_SWITCH ? "settings:switch" : "settings:set"/v == GSET_BATTLE_SWITCH ? "settings:set" : "settings:switch"/'
plant bar-names-shifted          's/^static const char\* const BAR_KEYS\[4\] = {"settings:normal", "settings:fast", "settings:faster", "settings:skip"};/static const char* const BAR_KEYS[4] = {"settings:normal", "settings:faster", "settings:fast", "settings:skip"};/'
plant anims-names-swapped        's/v == 0 ? "settings:on" : "settings:off"/v == 0 ? "settings:off" : "settings:on"/'
plant volume-steps-of-five       's/snprintf(out, (size_t)n, "%d", v \* 10);/snprintf(out, (size_t)n, "%d", v * 5);/'
plant mute-at-one                's/      if (v == 0) i18n_t(out, n, "settings:mute", NULL);/      if (v == 1) i18n_t(out, n, "settings:mute", NULL);/'
plant speed-name-shifted         's/    case ROW_SPEED: i18n_t(out, n, rset_speed_key(RSET_SPEED_SLOW + v), NULL); break;/    case ROW_SPEED: i18n_t(out, n, rset_speed_key(RSET_SPEED_SLOW + v + 1), NULL); break;/'
plant labels-bgm-sfx-swapped     's/"settings:masterVolume", "settings:bgmVolume", "settings:seVolume",$/"settings:masterVolume", "settings:seVolume", "settings:bgmVolume",/'
plant labels-hp-exp-swapped      's/^static const char\* const ROW_KEYS\[ROWS\] = {"settings:gameSpeed", "settings:battleStyle", "settings:hpBarSpeed", "settings:expGainsSpeed",/static const char* const ROW_KEYS[ROWS] = {"settings:gameSpeed", "settings:battleStyle", "settings:expGainsSpeed", "settings:hpBarSpeed",/'
plant no-background              's/  if (ui_space(UI_PHYS_BOTTOM)) rr_rect(0, 0, 320, 240, RR_RGBA(0x10, 0x10, 0x18, 255));/  ;/'
plant cursor-off-by-a-row        's/  ui_cursor(x + 12, y + 8 + S.cursor \* ROW_H + 8);/  ui_cursor(x + 12, y + 8 + (S.cursor + 1) * ROW_H + 8);/'
plant help-stuck-on-first        's/  text_draw(TS_WINDOW, 12, -39, HELP\[S.cursor\], \&help);/  text_draw(TS_WINDOW, 12, -39, HELP[0], \&help);/'
plant row-pitch-17               's/^#define ROW_H 15.0f/#define ROW_H 17.0f/'
plant values-left-aligned        's/^  right.origin_x = 1;/  right.origin_x = 0;/'
plant tap-row-off-by-one         's/  S.cursor = (int)((uy - top - 8) \/ ROW_H);/  S.cursor = (int)((uy - top) \/ ROW_H);/'
plant tap-below-rows-taken       's/uy >= top + 8 + ROWS \* ROW_H) return false;/uy >= top + 8 + (ROWS + 1) * ROW_H) return false;/'
plant tap-above-rows-taken       's/uy < top + 8 || uy >= top + 8 + ROWS/uy < top - 8 || uy >= top + 8 + ROWS/'
plant tap-left-taken             's/  if (x < left || x >= left + w || uy/  if (x >= left + w || uy/'
plant tap-right-taken            's/  if (x < left || x >= left + w || uy/  if (x < left || uy/'
plant tap-only-moves-cursor      's/  return ss_input(s, BTN_ACTION);/  return true;/'
plant open-forgets-values        's/  S.v = \*gset_get();/  gset_defaults(\&S.v);/'
plant open-no-baseline           's/  S.opened_v = S.v;/  memset(\&S.opened_v, 0, sizeof S.opened_v);/'
plant open-speed-normal          's/  S.speed = S.opened_speed = rset_speed_from_scale(ui_game_speed());/  S.speed = S.opened_speed = RSET_SPEED_NORMAL;/'
plant open-not-pushed            's/^  ui_push(\&g_screen);/  ;/'
plant not-an-overlay             's/{"settings", UI_OVERLAY,/{"settings", 0,/'
plant audio-three-values         's/^    case ROW_AUDIO:$/    case ROW_AUDIO: return 3;/'
plant locked-three-values        's/    case ROW_UNINTERRUPTED: return 2;/    case ROW_UNINTERRUPTED: return 3;/'
plant audio-row-edits-anims      's/  else if (row == ROW_AUDIO) S.v.audio = idx == 0;/  else if (row == ROW_AUDIO) S.v.move_anims = idx == 0;/'
plant audio-value-inverted       's/  if (row == ROW_AUDIO) return S.v.audio ? 0 : 1;/  if (row == ROW_AUDIO) return S.v.audio ? 1 : 0;/'
plant audio-set-inverted         's/  else if (row == ROW_AUDIO) S.v.audio = idx == 0;/  else if (row == ROW_AUDIO) S.v.audio = idx == 1;/'
plant locked-row-edits-audio     's/  else if (row == ROW_UNINTERRUPTED) S.v.uninterrupted_bgm = idx == 1;/  else if (row == ROW_UNINTERRUPTED) S.v.audio = idx == 1;/'
plant locked-value-inverted      's/  if (row == ROW_UNINTERRUPTED) return S.v.uninterrupted_bgm ? 1 : 0;.*/  if (row == ROW_UNINTERRUPTED) return S.v.uninterrupted_bgm ? 0 : 1;/'
plant locked-set-inverted        's/  else if (row == ROW_UNINTERRUPTED) S.v.uninterrupted_bgm = idx == 1;/  else if (row == ROW_UNINTERRUPTED) S.v.uninterrupted_bgm = idx == 0;/'
plant locked-text-inverted       's/    case ROW_UNINTERRUPTED: i18n_t(out, n, v == 0 ? "settings:off" : "settings:on", NULL); break;/    case ROW_UNINTERRUPTED: i18n_t(out, n, v == 0 ? "settings:on" : "settings:off", NULL); break;/'
plant same-ignores-audio         's/         a->audio == b->audio \&\& a->uninterrupted_bgm == b->uninterrupted_bgm \&\& a->master == b->master/         a->uninterrupted_bgm == b->uninterrupted_bgm \&\& a->master == b->master/'
plant same-ignores-locked        's/         a->audio == b->audio \&\& a->uninterrupted_bgm == b->uninterrupted_bgm \&\& a->master == b->master/         a->audio == b->audio \&\& a->master == b->master/'
plant types-three-values         '0,/^    case ROW_TYPES:$/s//    case ROW_TYPES: return 3;/'
plant types-value-inverted       's/  if (row == ROW_TYPES) return S.v.type_icons ? 0 : 1;/  if (row == ROW_TYPES) return S.v.type_icons ? 1 : 0;/'
plant types-set-inverted         's/  else if (row == ROW_TYPES) S.v.type_icons = idx == 0;/  else if (row == ROW_TYPES) S.v.type_icons = idx == 1;/'
plant types-row-edits-anims      's/  else if (row == ROW_TYPES) S.v.type_icons = idx == 0;/  else if (row == ROW_TYPES) S.v.move_anims = idx == 0;/'
plant same-ignores-types         's/ \&\& a->type_icons == b->type_icons \&\&$/ \&\&/'
plant types-help-is-audios       's/    "Off: the info boxes do not show the Pokemon.s types.",/    "Off: no music and no sound effects.",/'
plant types-label-swapped        's/"settings:typeIcons", "settings:enableAudio",/"settings:enableAudio", "settings:typeIcons",/'
plant window-gap-twelve          's/^#define LIST_GAP 4.0f/#define LIST_GAP 12.0f/'
plant rows-sixteen-px            's/^#define ROW_H 15.0f/#define ROW_H 16.0f/'
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]
